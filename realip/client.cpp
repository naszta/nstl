#include "client.hpp"

#include <nstl/logging.hpp>
#include <nstl/dns_tools.hpp>
#include <nstl/exception.hpp>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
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
    net::IpClass family;

    void operator()(const net::ipv4_addr& ip_) const
    {
        if (family == net::IpClass::Ipv4 || family == net::IpClass::IpvAll)
        {
            ipv4.push_back(ip_);
        }
    }
    void operator()(const net::ipv6_addr& ip_) const
    {
        if (family == net::IpClass::Ipv6 || family == net::IpClass::IpvAll)
        {
            ipv6.push_back(ip_);
        }
    }
};

std::pair<std::vector<net::ipv4_addr>, std::vector<net::ipv6_addr>>
select_addresses(const std::vector<net::ip_addr_gen>& target_, const net::IpClass family_)
{
    std::vector<net::ipv4_addr> ipv4;
    std::vector<net::ipv6_addr> ipv6;

    const ip_collector collector{ .ipv4 = ipv4, .ipv6 = ipv6, .family = family_ };
    for (const auto& item : target_)
    {
        std::visit(collector, item);
    }
    return std::make_pair(std::move(ipv4), std::move(ipv6));
}

} // namespace

client_group::client_group(net::IpClass family_, const result_cb& result_, is_our_target checker_,
                           id_checker id_checker_, std::shared_ptr<std::atomic_int> workers_)
    : _family{ family_ }, _result{ result_ }, _checker{ std::move(checker_) }, _id_checker{ std::move(id_checker_) },
      _workers{ std::move(workers_) }, _fd{ _family, net::protocol::udp }
{
    NSTL2_THROW_EXCEPTION_IF(!_checker, "checker is not valid");
    NSTL2_THROW_EXCEPTION_IF(!_id_checker, "id checker is not valid");
    NSTL2_THROW_EXCEPTION_IF(!_fd.valid(), "socket cannot be opened");
    _sport = _fd.bind();
    _fd.disable_udp_conn_reset();
    _fd.recv_timeout(std::chrono::milliseconds{ 300 });

    _running = true;
    _worker = std::thread{ &client_group::recv, this };
}

client_group::~client_group()
{
    if (_running.exchange(false))
    {
        _worker.join();
    }
}

bool client_group::sendto(std::span<const char> data_, const net::ip_addr_gen& ip_, std::uint16_t port_)
{
    return _fd.sendto(ip_, port_, data_);
}

void client_group::recv()
{
    const auto resp_payload = htonl(response_hdr_value);

    std::vector<char> buffer;
    buffer.resize(max_udp_size);

    if (_workers) [[likely]]
    {
        _workers->fetch_add(1);
    }

    while (_running)
    {
        net::ip_addr_gen msg_address;
        std::uint16_t msg_port = 0;
        const auto msg_size = _fd.receive(buffer, msg_address, msg_port);
        if (msg_size == 0)
        {
            continue;
        }
        if (msg_size == net::socket::invalid) [[unlikely]]
        {
            _running = false;
            return;
        }

        if (!_checker(msg_address, msg_port))
        {
            continue;
        }

        if (message_size == msg_size)
        {
            if (std::memcmp(buffer.data(), &resp_payload, msg_hdr_fixed) != 0)
            {
                continue;
            }

            const auto rand_id = random_part(buffer);
            if (!_id_checker(rand_id))
            {
                continue;
            }

            const auto sent_time = time_part(buffer);
            const auto latency = std::chrono::system_clock::now() - sent_time;

            switch (buffer[msg_hdr_full_size])
            {
            case net::ipv4_size:
            {
                net::ipv4_addr address;
                std::memcpy(address.data(), buffer.data() + msg_hdr_full_size + 1, address.size());
                _result(address, latency);
                break;
            }
            case net::ipv6_size:
            {
                net::ipv6_addr address;
                std::memcpy(address.data(), buffer.data() + msg_hdr_full_size + 1, address.size());
                _result(address, latency);
                break;
            }
            default:
                continue;
            }
        }
    }
}

client::client(const std::vector<net::ip_addr_gen>& target_, std::uint16_t dport_, result_cb result_,
               net::IpClass family_)
    : _result{ std::move(result_) }, _dport{ dport_ }, _workers{ std::make_shared<std::atomic_int>(0) }
{
    NSTL2_THROW_EXCEPTION_IF(!_result, "result callback must be set");
    std::tie(_target4, _target6) = select_addresses(target_, family_);

    int expected = 0;
    if (!_target4.empty())
    {
        _ip4.emplace(
            net::IpClass::Ipv4, _result,
            [this](const net::ip_addr_gen& ip_, std::uint16_t port_) { return this->check_address(ip_, port_); },
            [this](const std::string_view id_) { return this->message_received(id_); }, _workers);
        ++expected;
    }
    if (!_target6.empty())
    {
        _ip6.emplace(
            net::IpClass::Ipv6, _result,
            [this](const net::ip_addr_gen& ip_, std::uint16_t port_) { return this->check_address(ip_, port_); },
            [this](const std::string_view id_) { return this->message_received(id_); }, _workers);
        ++expected;
    }

    NSTL2_THROW_EXCEPTION_IF(expected == 0, "No valid target IP address");

    while (_workers->load(std::memory_order::relaxed) < expected)
    {
        std::this_thread::yield();
    }
}

client::client(const std::string_view target_, std::uint16_t dport_, result_cb result_, net::IpClass family_)
    : client{ net::ips_name(target_, family_).value_or(std::vector<net::ip_addr_gen>{}), dport_, result_, family_ }
{
}

client::~client() = default;

bool client::send()
{
    const auto payload = msg_payload(true);
    const auto rid = random_part(payload);
    _ids.push(std::string{ rid.data(), rid.size() });

    bool retval = true;
    size_t one_success = 0;
    if (_ip4)
    {
        for (const auto& ip : _target4)
        {
            if (_ip4->sendto(payload, ip, _dport))
            {
                ++one_success;
            }
            else
            {
                retval = false;
            }
        }
    }
    if (_ip6)
    {
        for (const auto& ip : _target6)
        {
            if (_ip6->sendto(payload, ip, _dport))
            {
                ++one_success;
            }
            else
            {
                retval = false;
            }
        }
    }

    if (one_success == 0)
    {
        _ids.erase(rid);
    }
    return retval;
}

bool client::message_received(const std::string_view id_) { return _ids.erase(id_); }

namespace
{
struct target_visitor
{
    const std::vector<net::ipv4_addr>& target4;
    const std::vector<net::ipv6_addr>& target6;

    bool operator()(const net::ipv4_addr& ip_) const { return std::ranges::find(target4, ip_) != target4.end(); }
    bool operator()(const net::ipv6_addr& ip_) const { return std::ranges::find(target6, ip_) != target6.end(); }
};
} // namespace

bool client::check_address(const net::ip_addr_gen& ip_, std::uint16_t port_) const
{
    if (_dport == port_)
    {
        const target_visitor visitor{ .target4 = _target4, .target6 = _target6 };
        return std::visit(visitor, ip_);
    }
    return false;
}

size_t client::cleanup(const std::chrono::nanoseconds timeout_) { return _ids.erase(timeout_); }

} // namespace nstl::realip
