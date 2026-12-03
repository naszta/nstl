#ifndef _NSTL_REALIP_SERVER
#define _NSTL_REALIP_SERVER 1

#include <nstl/dns_tools.hpp>

#include "fwd.hpp"

#include <atomic>
#include <cstdint>
#include <thread>
#include <optional>

namespace nstl::realip
{

class server_group
{
    const int _family{ 0 };
    const std::uint16_t _dport{ 0 };
    std::thread _worker;
    std::atomic_bool _running{ false };
    SOCKET _sockfd{ INVALID_SOCKET };

public:
    server_group(nstl::net::IpClass family_, std::uint16_t port_);
    ~server_group();
    server_group(const server_group&) = delete;
    server_group& operator=(const server_group&) = delete;

    void recv();
    SOCKET get() const { return _sockfd; }
};

class server
{
    std::optional<server_group> _ip4;
    std::optional<server_group> _ip6;

public:
    explicit server(std::uint16_t port_);
};

} // namespace nstl::realip

#endif
