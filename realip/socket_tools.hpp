#ifndef _NSTL_REALIP_SOCKET_TOOLS
#define _NSTL_REALIP_SOCKET_TOOLS 1

#include "fwd.hpp"

#include <chrono>
#include <cstdint>
#include <optional>

namespace nstl::realip
{
std::uint16_t bind_port(SOCKET sock_, std::optional<std::uint16_t> sport_, int family_);
#ifndef _WIN32
void closesocket(SOCKET id_);
#endif
std::uint32_t ipv6_payload(int family_);
void set_recv_timeout(SOCKET sock_, std::chrono::milliseconds timeout_);
// true when the last failed receive call was a timeout/interruption (retry), false for real errors
bool is_recv_timeout();
} // namespace nstl::realip

#endif
