#ifndef _NSTL_TELEMETRY
#define _NSTL_TELEMETRY 1

#include <nstl/ip_tools.hpp>

#include <span>
#include <cstdint>

namespace nstl
{
int send_udp_packet(const net::ipv4_addr& ip_, std::uint16_t port_, std::span<const char> data_);
int send_udp_packet(const net::ipv6_addr& ip_, std::uint16_t port_, std::span<const char> data_);
int send_udp_packet(const net::ip_addr_gen& ip_, std::uint16_t port_, std::span<const char> data_);

int send_telemetry();
} // namespace nstl

#endif
