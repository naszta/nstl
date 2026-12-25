#ifndef _NSTL_SOCKET
#define _NSTL_SOCKET 1

#include <nstl/ip_class.hpp>
#include <nstl/ip_tools.hpp>

#include <cstdint>
#include <chrono>
#include <limits>
#include <optional>
#include <span>

namespace nstl::net
{
#ifdef _WIN32
using SOCKET = std::uintptr_t;
constexpr SOCKET invalid_socket = ~SOCKET{ 0 };
#else
using SOCKET = int;
constexpr SOCKET invalid_socket = -1;
#endif

enum class protocol
{
    tcp,
    udp,
};

class socket
{
    SOCKET _fd{ invalid_socket };
    int _family{ 0 };
    bool _dual_stack{ false };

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
    bool valid() const { return _fd != invalid_socket && _family != 0; }

    std::uint16_t bind();
    bool bind(std::uint16_t port_, bool reuse_ = false);
    void disable_udp_conn_reset();

    void recv_timeout(std::chrono::milliseconds to_);

    bool sendto(const ipv4_addr& ip_, std::uint16_t port_, std::span<const char> data_);
    bool sendto(const ipv6_addr& ip_, std::uint16_t port_, std::span<const char> data_);
    bool sendto(const ip_addr_gen& ip_, std::uint16_t port_, std::span<const char> data_);
    std::uint32_t receive(std::span<char> data_, ip_addr_gen& sip_, std::uint16_t& sport_);
    std::optional<IpClass> family() const;

    operator SOCKET() const { return _fd; }
};

bool send_udp_packet(const net::ipv4_addr& ip_, std::uint16_t port_, std::span<const char> data_);
bool send_udp_packet(const net::ipv6_addr& ip_, std::uint16_t port_, std::span<const char> data_);
bool send_udp_packet(const net::ip_addr_gen& ip_, std::uint16_t port_, std::span<const char> data_);

} // namespace nstl::net

#endif
