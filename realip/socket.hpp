#ifndef _NSTL_SOCKET
#define _NSTL_SOCKET 1

#include <nstl/ip_class.hpp>
#include <nstl/ip_tools.hpp>

#include <cstdint>
#include <chrono>
#include <optional>
#include <span>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#define SOCKET int
#define INVALID_SOCKET -1
#endif

namespace nstl::net
{
enum class protocol
{
    tcp,
    udp,
};

class socket
{
    SOCKET _fd{ INVALID_SOCKET };
    int _family{ 0 };

public:
    static constexpr std::uint32_t invalid = std::numeric_limits<std::uint32_t>::max();

    socket();
    socket(IpClass family_, protocol prot_);
    ~socket();
    socket(const socket&) = delete;
    socket& operator=(const socket&) = delete;
    socket(socket&&) noexcept;
    socket& operator=(socket&&) noexcept;
    void reset();
    bool valid() const { return _fd != INVALID_SOCKET && _family != 0; }

    std::uint16_t bind();
    bool bind(std::uint16_t port_, bool reuse_ = false);
    void disable_udp_conn_reset();

    void recv_timeout(std::chrono::milliseconds to_);

    bool sendto(std::span<const char> data_, const ip_addr_gen& ip_, std::uint16_t port_);
    std::uint32_t receive(std::span<char> data_, sockaddr_storage& src_);
    std::optional<IpClass> family() const;

    operator SOCKET() const { return _fd; }
};

int convert_to_native(const ip_addr_gen& ip_, std::uint16_t port_, sockaddr_storage& tgt_);
bool convert_from_native(const sockaddr_storage& src_, ip_addr_gen& ip_, std::uint16_t& port_);

} // namespace nstl::net

#endif
