#include "server.hpp"
#include "config.hpp"
#include "msg_tools.hpp"
#include "rate_limit.hpp"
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
                           std::shared_ptr<saver> saver_, std::shared_ptr<const config> config_)
    : _dport{ dport_ }, _stats{ std::move(stats_) }, _saver{ std::move(saver_) }, _config{ std::move(config_) },
      _fd{ family_, net::protocol::udp }
{
    NSTL2_THROW_EXCEPTION_IF(!_stats, "Stats must not be nullptr");
    NSTL2_THROW_EXCEPTION_IF(!_fd.valid(), "IPv4 socket cannot be opened");
    NSTL2_THROW_EXCEPTION_IF(!_fd.bind(_dport), dport_ << " bind failed");
    _fd.disable_udp_conn_reset();
    _fd.recv_timeout(std::chrono::milliseconds{ 300 });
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
size_t create_response(std::span<char> target_, const net::ip_addr_gen& address)
{
    static_assert(response_space <= message_size, "Invalid response buffer");
    const auto resp_payload = htonl(response_hdr_value);
    // change the fix part to response
    std::memcpy(target_.data(), &resp_payload, msg_hdr_fixed);
    // everything what is not header: null (so the random and time parts left remain)
    std::memset(target_.data() + msg_hdr_full_size, 0, message_size - msg_hdr_full_size);

    if (const auto ip4_ptr = std::get_if<net::ipv4_addr>(&address))
    {
        target_[msg_hdr_full_size] = static_cast<char>(ip4_ptr->size());
        std::memcpy(target_.data() + msg_hdr_full_size + 1, ip4_ptr->data(), ip4_ptr->size());
        return message_size;
    }
    if (const auto ip6_ptr = std::get_if<net::ipv6_addr>(&address))
    {
        target_[msg_hdr_full_size] = static_cast<char>(ip6_ptr->size());
        std::memcpy(target_.data() + msg_hdr_full_size + 1, ip6_ptr->data(), ip6_ptr->size());
        return message_size;
    }

    return 0;
}
} // namespace

void server_group::recv()
{
    const auto expected_payload = msg_payload(false);
    auto next_clean = rate_limit::mono_clock::now();

    std::optional<rate_limit> limiter;
    if (_config && 0 < _config->ticks && std::chrono::milliseconds::zero() < _config->tick_period)
    {
        limiter.emplace(_config->ticks, _config->tick_period);
        next_clean += _config->tick_period;
    }

    std::vector<char> buffer;
    buffer.resize(max_udp_size);

    while (_running)
    {
        if (limiter && next_clean < rate_limit::mono_clock::now())
        {
            limiter->clean();
            next_clean = rate_limit::mono_clock::now() + _config->tick_period;
        }

        net::ip_addr_gen destination;
        std::uint16_t dport = 0;
        const auto msg_size = _fd.receive(buffer, destination, dport);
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

        if (limiter && !limiter->event(destination))
        {
            continue;
        }

        const char ch_os = os_part(buffer);

        const auto resp_size = create_response(buffer, destination);
        if (resp_size == 0)
        {
            continue;
        }
        bool success = false;
        if (_fd.sendto(destination, dport, std::span<const char>{ buffer.data(), resp_size }))
        {
            _stats->done();
            success = true;
        }
        else
        {
            NSTL_WARNING_THROTTLED(std::chrono::seconds{ 10 }, "UDP send failed");
        }
        if (_saver)
        {
            _saver->push(destination, success, time_part(buffer), ch_os);
        }
    }
}

server::server(std::uint16_t port_, net::IpClass family_, std::shared_ptr<saver> saver_,
               std::shared_ptr<const config> config_)
    : _stats{ std::make_shared<stats>() }
{
    switch (family_)
    {
    case net::IpClass::Ipv4:
        _ip4.emplace(net::IpClass::Ipv4, port_, _stats, std::move(saver_), std::move(config_));
        break;
    case net::IpClass::Ipv6:
        _ip6.emplace(net::IpClass::Ipv6, port_, _stats, std::move(saver_), std::move(config_));
        break;
    case net::IpClass::IpvAll:
        _ip4.emplace(net::IpClass::Ipv4, port_, _stats, saver_, config_);
        _ip6.emplace(net::IpClass::Ipv6, port_, _stats, std::move(saver_), std::move(config_));
        break;
    default:
        NSTL2_THROW_EXCEPTION("Unknown IP class");
    }
}
} // namespace nstl::realip
