#include "telemetry.hpp"
#include "dns_tools.hpp"
#include "scope_exit.hpp"
#include "version.hpp"

#ifdef _WIN32
#include <winsock2.h>
#include <mswsock.h>
#include <Ws2tcpip.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#include <unistd.h>

#define INVALID_SOCKET -1
#endif

#include <algorithm>
#include <tuple>

#include <cstdint>
#include <cstring>

namespace nstl
{
namespace
{
constexpr std::uint16_t dport = 4096;
constexpr std::string_view target_fqdn{ "telemetry.naszta.london" };

using tuple_sockaddr = std::tuple<sockaddr_in6, sockaddr_in>;

template <size_t ip_size>
int send_udp_packet_t(const net::ip_addr_base<ip_size>& ip_, const std::uint16_t port_,
                      const std::span<const char> data_)
{
    static_assert(ip_size == net::ipv4_size || ip_size == net::ipv6_size, "IP address either 4 or 16 bytes long");
    constexpr int is_ipv4 = ip_size == net::ipv4_size ? 1 : 0;
    using addr_type = decltype(std::get<is_ipv4>(tuple_sockaddr{}));

    constexpr auto family = is_ipv4 ? AF_INET : AF_INET6;
#ifdef _WIN32
    constexpr int addr_size = sizeof(addr_type);
#else
    constexpr socklen_t addr_size = sizeof(addr_type);
#endif

    if (data_.empty())
    {
        return __LINE__;
    }

    const auto fd = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
    if (fd == INVALID_SOCKET) [[unlikely]]
    {
        return __LINE__;
    }
    const auto cleanup = on_scope_exit(
        [fd]()
        {
#ifdef _WIN32
            ::closesocket(fd);
#else
            ::close(fd);
#endif
        });

    addr_type src_addr{}, dest_addr{};
    std::memset(&src_addr, 0, addr_size);
    std::memset(&dest_addr, 0, addr_size);
    if constexpr (is_ipv4 == 1)
    {
        src_addr.sin_family = family;
        dest_addr.sin_family = family;
        dest_addr.sin_port = htons(port_);
        std::memcpy(&dest_addr.sin_addr, ip_.data(), ip_.size());
    }
    else
    {
        src_addr.sin6_family = family;
        dest_addr.sin6_family = family;
        dest_addr.sin6_port = htons(port_);
        std::memcpy(&dest_addr.sin6_addr, ip_.data(), ip_.size());
    }

    if (::bind(fd, reinterpret_cast<sockaddr*>(&src_addr), addr_size) != 0)
    {
        return __LINE__;
    }

    return ::sendto(fd, data_.data(), static_cast<int>(data_.size()), 0, reinterpret_cast<sockaddr*>(&dest_addr),
                    addr_size) > 0
               ? 0
               : __LINE__;
}

struct ip_visitor
{
    int retval{ 0 };
    bool operator()(const net::ipv4_addr& ip_)
    {
        const auto ver = long_version();
        retval = send_udp_packet(ip_, dport, ver);
        return true;
    }
    bool operator()(const net::ipv6_addr&) { return false; }
};
} // namespace

int send_udp_packet(const net::ipv4_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    return send_udp_packet_t(ip_, port_, data_);
}

int send_udp_packet(const net::ipv6_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    return send_udp_packet_t(ip_, port_, data_);
}

int send_udp_packet(const net::ip_addr_gen& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    if (const auto ip4_ptr = std::get_if<net::ipv4_addr>(&ip_))
    {
        return send_udp_packet_t(*ip4_ptr, port_, data_);
    }
    if (const auto ip6_ptr = std::get_if<net::ipv6_addr>(&ip_))
    {
        return send_udp_packet_t(*ip6_ptr, port_, data_);
    }
    return __LINE__;
}

int send_telemetry()
{
    const auto ipaddrs = net::ips_name_libc(target_fqdn, net::IpClass::Ipv4);
    if (!ipaddrs.has_value())
    {
        return __LINE__;
    }

    ip_visitor visitor;

    if (std::ranges::find_if(ipaddrs.value(), [&visitor](const net::ip_addr_gen& ip_)
                             { return std::visit(visitor, ip_); }) == ipaddrs->end())
    {
        return __LINE__;
    }
    return visitor.retval;
}
} // namespace nstl
