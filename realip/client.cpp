#include "client.hpp"
#include "socket_tools.hpp"

#include <nstl/logging.hpp>
#include <nstl/dns_tools.hpp>
#include <nstl/exception.hpp>

#ifdef _WIN32
#include <ws2tcpip.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#endif

#include <algorithm>
#include <array>
#include <cstring>

namespace nstl::realip
{
namespace
{
struct ip_collector
{
    std::vector<net::ipv4_addr>& ipv4;
    std::vector<net::ipv6_addr>& ipv6;

    void operator()(const net::ipv4_addr& ip_) const { ipv4.push_back(ip_); }
    void operator()(const net::ipv6_addr& ip_) const { ipv6.push_back(ip_); }
};

std::pair<std::vector<net::ipv4_addr>, std::vector<net::ipv6_addr>>
select_addresses(const std::vector<net::ip_addr_gen>& target_)
{
    std::vector<net::ipv4_addr> ipv4;
    std::vector<net::ipv6_addr> ipv6;

    const ip_collector collector{ .ipv4 = ipv4, .ipv6 = ipv6 };
    for (const auto& item : target_)
    {
        std::visit(collector, item);
    }
    return std::make_pair(std::move(ipv4), std::move(ipv6));
}

} // namespace

client_group::client_group(const int family_, std::optional<std::uint16_t> sport_, const result_cb& result_,
                           std::shared_ptr<std::atomic_int> workers_)
    : _family{ family_ }, _result{ result_ }, _workers{ std::move(workers_) },
      _sockfd{ ::socket(family_, SOCK_DGRAM, IPPROTO_UDP) }
{
    NSTL2_THROW_EXCEPTION_IF(_sockfd == INVALID_SOCKET, "IPv4 socket cannot be opened");
    _sport = bind_port(_sockfd, sport_, family_);
    _running = true;
    _worker = std::thread{ &client_group::recv, this };
}

client_group::~client_group()
{
    if (_running.exchange(false))
    {
        _worker.join();
    }
    closesocket(_sockfd);
    _sockfd = INVALID_SOCKET;
}

void client_group::recv()
{
    const auto expected_payload = ipv6_payload(_family);
    const auto exp_size = (_family == AF_INET ? net::ipv4_size : net::ipv6_size) + sizeof(expected_payload);

    std::array<char, 1500> buffer;
    set_recv_timeout(_sockfd, std::chrono::milliseconds{ 300 });

    if (_workers) [[likely]]
    {
        _workers->fetch_add(1);
    }
    while (_running)
    {
        const int n = ::recvfrom(_sockfd, buffer.data(), static_cast<int>(buffer.size()), 0, nullptr, nullptr);
        if (n < 0)
        {
            if (is_recv_timeout())
            {
                continue;
            }
            NSTL_ERROR("UDP socket receive error");
            return;
        }

        if (exp_size == static_cast<size_t>(n))
        {
            if (std::memcmp(buffer.data(), &expected_payload, sizeof(expected_payload)) != 0)
            {
                continue;
            }
            if (_family == AF_INET)
            {
                net::ipv4_addr address;
                std::memcpy(address.data(), buffer.data() + sizeof(expected_payload), address.size());
                _result(address);
            }
            else if (_family == AF_INET6)
            {
                net::ipv6_addr address;
                std::memcpy(address.data(), buffer.data() + sizeof(expected_payload), address.size());
                _result(address);
            }
        }
    }
}

client::client(const std::vector<net::ip_addr_gen>& target_, result_cb result_, std::uint16_t dport_,
               std::optional<std::uint16_t> sport4_, std::optional<std::uint16_t> sport6_)
    : _result{ std::move(result_) }, _dport{ dport_ }, _workers{ std::make_shared<std::atomic_int>(0) }
{
    NSTL2_THROW_EXCEPTION_IF(!_result, "result callback must be set");
    std::tie(_target4, _target6) = select_addresses(target_);

    int expected = 0;
    if (!_target4.empty())
    {
        _ip4.emplace(AF_INET, sport4_, _result, _workers);
        ++expected;
    }
    if (!_target6.empty())
    {
        _ip6.emplace(AF_INET6, sport6_, _result, _workers);
        ++expected;
    }

    NSTL2_THROW_EXCEPTION_IF(expected == 0, "No valid target IP address");

    while (_workers->load(std::memory_order::relaxed) < expected)
    {
        std::this_thread::yield();
    }
}

client::client(const std::string_view target_, result_cb result_, std::uint16_t dport_,
               std::optional<std::uint16_t> sport4_, std::optional<std::uint16_t> sport6_)
    : client{ net::ips_name(target_).value_or(std::vector<net::ip_addr_gen>{}), result_, dport_, sport4_, sport6_ }
{
}

client::~client() = default;

namespace
{
bool ip_visit(SOCKET sockfn, std::uint16_t port_, const net::ipv4_addr& ip_)
{
    if (sockfn == INVALID_SOCKET) [[unlikely]]
    {
        return false;
    }
    const auto payload = ipv6_payload(AF_INET);

    sockaddr_in target;
    std::memset(&target, 0, sizeof(target));
    target.sin_family = AF_INET;
    target.sin_port = htons(port_);
    std::memcpy(&target.sin_addr, ip_.data(), ip_.size());

    auto res = ::sendto(sockfn, reinterpret_cast<const char*>(&payload), sizeof(payload), 0,
                        reinterpret_cast<const sockaddr*>(&target), sizeof(target));
    return 0 < res;
}

bool ip_visit(SOCKET sockfn, std::uint16_t port_, const net::ipv6_addr& ip_)
{
    if (sockfn == INVALID_SOCKET) [[unlikely]]
    {
        return false;
    }
    const auto payload = ipv6_payload(AF_INET6);
    sockaddr_in6 target;
    std::memset(&target, 0, sizeof(target));
    target.sin6_family = AF_INET6;
    target.sin6_port = htons(port_);
    std::memcpy(&target.sin6_addr, ip_.data(), ip_.size());

    auto res = ::sendto(sockfn, reinterpret_cast<const char*>(&payload), sizeof(payload), 0,
                        reinterpret_cast<const sockaddr*>(&target), sizeof(target));
    return 0 < res;
}
} // namespace

bool client::send()
{
    bool retval = true;
    for (const auto& ip : _target4)
    {
        if (!ip_visit(_ip4 ? _ip4->get() : INVALID_SOCKET, _dport, ip))
        {
            retval = false;
        }
    }

    for (const auto& ip : _target6)
    {
        if (!ip_visit(_ip6 ? _ip6->get() : INVALID_SOCKET, _dport, ip))
        {
            retval = false;
        }
    }

    return retval;
}
} // namespace nstl::realip
