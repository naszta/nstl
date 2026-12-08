#include "server.hpp"
#include "msg_tools.hpp"
#include "saver.hpp"
#include "stats.hpp"

#include <nstl/exception.hpp>
#include <nstl/ip_tools.hpp>
#include <nstl/logging.hpp>

#include <array>
#include <cstring>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#endif

namespace nstl::realip
{

server_group::server_group(nstl::net::IpClass family_, std::uint16_t dport_, std::shared_ptr<stats> stats_,
                           std::shared_ptr<saver> saver_)
    : _dport{ dport_ }, _stats{ std::move(stats_) }, _saver{std::move(saver_)}, _fd{ family_, net::protocol::udp }
{
    NSTL2_THROW_EXCEPTION_IF(!_stats, "Stats must not be nullptr");
    NSTL2_THROW_EXCEPTION_IF(!_fd.valid(), "IPv4 socket cannot be opened");
    NSTL2_THROW_EXCEPTION_IF(!_fd.bind(_dport), dport_ << " bind failed");
    _fd.disable_udp_conn_reset();
    _running = true;
    _worker = std::thread{ &server_group::recv, this };
}

server_group::~server_group()
{
    if (_running.exchange(false))
    {
        _worker.join();
    }
}

namespace
{
// target_ holds the validated request: keep its fixed header and random id, replace the rest with the response
size_t create_response(std::span<char> target_, const sockaddr_storage& address)
{
    static_assert(required_space <= message_size, "Invalid response buffer");
    const auto resp_payload = htonl(response_hdr_value);
    std::memcpy(target_.data(), &resp_payload, msg_hdr_fixed);
    std::memset(target_.data() + msg_hdr_full_size, 0, message_size - msg_hdr_full_size);

    if (address.ss_family == AF_INET)
    {
        target_[msg_hdr_full_size] = net::ipv4_size;
        auto ptr = reinterpret_cast<const sockaddr_in*>(&address);
        std::memcpy(target_.data() + msg_hdr_full_size + 1, &ptr->sin_addr, net::ipv4_size);
        return message_size;
    }
    if (address.ss_family == AF_INET6)
    {
        target_[msg_hdr_full_size] = net::ipv6_size;
        auto ptr = reinterpret_cast<const sockaddr_in6*>(&address);
        std::memcpy(target_.data() + msg_hdr_full_size + 1, &ptr->sin6_addr, net::ipv6_size);
        return message_size;
    }

    return 0;
}
} // namespace

void server_group::recv()
{
    const auto expected_payload = msg_payload(false);

    std::vector<char> buffer;
    buffer.resize(max_udp_size);
    sockaddr_storage address;

    _fd.recv_timeout(std::chrono::milliseconds{ 300 });

    while (_running)
    {
        const auto msg_size = _fd.receive(buffer, address);
        if (msg_size == 0)
        {
            continue;
        }
        if (msg_size == net::socket::invalid) [[unlikely]]
        {
            _running = false;
            return;
        }
        _stats->new_msg();

        if (msg_size != expected_payload.size())
        {
            continue;
        }
        if (std::memcmp(expected_payload.data(), buffer.data(), msg_hdr_fixed) != 0)
        {
            continue;
        }

        const auto resp_size = create_response(buffer, address);
        if (resp_size == 0)
        {
            continue;
        }
        net::ip_addr_gen destination;
        std::uint16_t dport = 0;

        if (!net::convert_from_native(address, destination, dport))
        {
            continue;
        }

        if (_saver)
        {
            _saver->push(destination);
        }

        if (_fd.sendto(std::span<const char>{ buffer.data(), resp_size }, destination, dport))
        {
            _stats->done();
        }
        else
        {
            NSTL_WARNING_THROTTLED(std::chrono::seconds{ 10 }, "UDP send failed");
        }
    }
}

server::server(std::uint16_t port_, net::IpClass family_, std::shared_ptr<saver> saver_) : _stats{ std::make_shared<stats>() }
{
    switch (family_)
    {
    case net::IpClass::Ipv4:
        _ip4.emplace(net::IpClass::Ipv4, port_, _stats, std::move(saver_));
        break;
    case net::IpClass::Ipv6:
        _ip6.emplace(net::IpClass::Ipv6, port_, _stats, std::move(saver_));
        break;
    case net::IpClass::IpvAll:
        _ip4.emplace(net::IpClass::Ipv4, port_, _stats, saver_);
        _ip6.emplace(net::IpClass::Ipv6, port_, _stats, std::move(saver_));
        break;
    default:
        NSTL2_THROW_EXCEPTION("Unknown IP class");
    }
}
} // namespace nstl::realip
