#ifndef _NSTL_REALIP_SOCKET_TOOLS
#define _NSTL_REALIP_SOCKET_TOOLS 1

#include <nstl/ip_tools.hpp>

#include <cstdint>
#include <array>
#include <span>
#include <string_view>
#include <vector>

namespace nstl::realip
{
constexpr std::uint32_t request_hdr_value = 19800229;
constexpr std::uint32_t response_hdr_value = 19780629;

constexpr size_t max_udp_size = 65536;

constexpr size_t msg_hdr_fixed = sizeof(std::uint32_t);
constexpr size_t msg_hdr_random = 32;
constexpr size_t msg_hdr_full_size = msg_hdr_fixed + msg_hdr_random;
constexpr size_t required_space = msg_hdr_full_size + std::max(net::ipv4_size, net::ipv6_size) + 1;
constexpr size_t message_size = 128;

void msg_random(std::span<char> target_);
using msg_type = std::array<char, message_size>;
msg_type msg_payload(bool random_);

std::string_view random_part(std::span<const char> src_);
} // namespace nstl::realip

#endif
