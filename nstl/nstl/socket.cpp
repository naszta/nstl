#include "socket.hpp"

#include <nstl/exception.hpp>
#include <nstl/logging.hpp>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mswsock.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#endif

#include <cstring>
#include <thread>
#include <utility>

namespace nstl::net
{
socket::socket() = default;

namespace
{
std::pair<int, int> prot_converter(const protocol prot_)
{
    switch (prot_)
    {
    case protocol::tcp:
        return std::make_pair(SOCK_STREAM, IPPROTO_TCP);
    case protocol::udp:
        return std::make_pair(SOCK_DGRAM, IPPROTO_UDP);
    default:
        NSTL2_THROW_EXCEPTION("unknown protocol");
    }
}
#ifdef _WIN32
using addr_len_t = int;
#else
using addr_len_t = socklen_t;
#endif
} // namespace

socket::socket(const IpClass family_, const protocol prot_)
{
    static_assert(AF_INET != 0, "AF_INET is 0");
    static_assert(AF_INET6 != 0, "AF_INET6 is 0");

    switch (family_)
    {
    case IpClass::Ipv4:
        _family = AF_INET;
        break;
    case IpClass::Ipv6:
        _family = AF_INET6;
        break;
    case IpClass::IpvAll:
    default:
        NSTL2_THROW_EXCEPTION("Unknown IP class");
    }

    const auto [sock_type, proto_type] = prot_converter(prot_);
    _fd = ::socket(_family, sock_type, proto_type);
    NSTL2_THROW_EXCEPTION_IF(_fd == invalid_socket, "socket is not valid");

    if (family_ == IpClass::Ipv6)
    {
        std::int32_t ivp6_only = 1;
        if (::setsockopt(_fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&ivp6_only), sizeof(ivp6_only)) <
            0)
        {
            NSTL_WARNING("IPV6_V6ONLY is not enabled for socket " << _fd);
        }
    }

    std::uint32_t buffer_size = 524288;
    if (::setsockopt(_fd, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buffer_size), sizeof(buffer_size)) != 0)
    {
        NSTL_WARNING("Buffer cannot be increased for socket " << _fd);
    }
}

socket::~socket() { this->reset(); }

socket::socket(socket&& other_) noexcept
    : _fd{ std::exchange(other_._fd, invalid_socket) }, _family{ std::exchange(other_._family, 0) }
{
}

socket& socket::operator=(socket&& other_) noexcept
{
    if (this != &other_)
    {
        this->reset();
        _fd = std::exchange(other_._fd, invalid_socket);
        _family = std::exchange(other_._family, 0);
    }
    return *this;
}

void socket::reset()
{
    if (_fd != invalid_socket)
    {
#ifdef _WIN32
        ::closesocket(_fd);
#else
        ::close(_fd);
#endif
        _fd = invalid_socket;
        _family = 0;
    }
}

std::uint16_t socket::bind()
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    NSTL2_THROW_EXCEPTION_IF(!this->bind(0, false), "bind failed on auto port selection");

    switch (_family)
    {
    case AF_INET:
    {
        struct sockaddr_in addr;
        std::memset(&addr, 0, sizeof(struct sockaddr_in));
        addr_len_t len = sizeof(struct sockaddr_in);
        NSTL2_THROW_EXCEPTION_IF(::getsockname(_fd, reinterpret_cast<struct sockaddr*>(&addr), &len) != 0,
                                 "socket address cannot be resolved");
        return ntohs(addr.sin_port);
    }
    case AF_INET6:
    {
        struct sockaddr_in6 addr;
        std::memset(&addr, 0, sizeof(struct sockaddr_in6));
        addr_len_t len = sizeof(struct sockaddr_in6);
        NSTL2_THROW_EXCEPTION_IF(::getsockname(_fd, reinterpret_cast<struct sockaddr*>(&addr), &len) != 0,
                                 "socket address cannot be resolved");
        return ntohs(addr.sin6_port);
    }
    default:
        NSTL2_THROW_EXCEPTION("Unsupported family: " << _family);
    }
}

bool socket::bind(std::uint16_t port_, const bool reuse_)
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    if (reuse_)
    {
        std::int32_t reuse_addr = 1;
        if (::setsockopt(_fd, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse_addr),
                         sizeof(reuse_addr)) < 0)
        {
            NSTL_WARNING("Port reuse is not enabled for socket " << _fd);
        }
    }
#ifdef _WIN32
    else
    {
        std::int32_t exclusive_port = 1;
        if (::setsockopt(_fd, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&exclusive_port),
                         sizeof(exclusive_port)) < 0)
        {
            NSTL_WARNING("Exclusive port not enabled for socket " << _fd);
        }
    }
#endif
    sockaddr_storage address;
    std::memset(&address, 0, sizeof(sockaddr_storage));

    if (_family == AF_INET)
    {
        auto ptr = reinterpret_cast<sockaddr_in*>(&address);
        ptr->sin_family = AF_INET;
        ptr->sin_port = htons(port_);
        return ::bind(_fd, reinterpret_cast<sockaddr*>(ptr), static_cast<addr_len_t>(sizeof(sockaddr_in))) == 0;
    }
    else if (_family == AF_INET6)
    {
        auto ptr = reinterpret_cast<sockaddr_in6*>(&address);
        ptr->sin6_family = AF_INET6;
        ptr->sin6_port = htons(port_);
        return ::bind(_fd, reinterpret_cast<sockaddr*>(ptr), static_cast<addr_len_t>(sizeof(sockaddr_in6))) == 0;
    }
    return false;
}

void socket::recv_timeout(std::chrono::milliseconds to_)
{
    NSTL2_THROW_EXCEPTION_IF(to_ <= std::chrono::milliseconds::zero(), "Timeout must be positive");
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
#ifdef _WIN32
    const DWORD timeout_ms = static_cast<DWORD>(to_.count());
    const auto res =
        ::setsockopt(_fd, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms), sizeof(timeout_ms));
#else
    const auto seconds = date::floor<std::chrono::seconds>(to_);
    const auto subseconds = std::chrono::duration_cast<std::chrono::microseconds>(to_ - seconds);

    timeval tv{};
    tv.tv_sec = seconds.count();
    tv.tv_usec = subseconds.count();
    const auto res = ::setsockopt(_fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
    NSTL2_THROW_EXCEPTION_IF(res != 0, "Timeout cannot be set");
}

bool socket::sendto(const ipv4_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    NSTL2_THROW_EXCEPTION_IF(_family != AF_INET, "socket is IPv6, target addres is IPv4");
    if (data_.empty())
    {
        return false;
    }
    sockaddr_in destination;
    std::memset(&destination, 0, sizeof(sockaddr_in));
    destination.sin_family = AF_INET;
    destination.sin_port = htons(port_);
    std::memcpy(&destination.sin_addr, ip_.data(), ip_.size());
    return 0 <= ::sendto(_fd, data_.data(), static_cast<addr_len_t>(data_.size()), 0,
                         reinterpret_cast<sockaddr*>(&destination), static_cast<addr_len_t>(sizeof(sockaddr_in)));
}

bool socket::sendto(const ipv6_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    NSTL2_THROW_EXCEPTION_IF(_family != AF_INET6, "socket is IPv6, target addres is IPv4");
    if (data_.empty())
    {
        return false;
    }
    sockaddr_in6 destination;
    std::memset(&destination, 0, sizeof(sockaddr_in6));
    destination.sin6_family = AF_INET6;
    destination.sin6_port = htons(port_);
    std::memcpy(&destination.sin6_addr, ip_.data(), ip_.size());
    return 0 <= ::sendto(_fd, data_.data(), static_cast<addr_len_t>(data_.size()), 0,
                         reinterpret_cast<sockaddr*>(&destination), static_cast<addr_len_t>(sizeof(sockaddr_in6)));
}

bool socket::sendto(const ip_addr_gen& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    if (const auto ip4_ptr = std::get_if<ipv4_addr>(&ip_))
    {
        return this->sendto(*ip4_ptr, port_, data_);
    }
    else if (const auto ip6_ptr = std::get_if<ipv6_addr>(&ip_))
    {
        return this->sendto(*ip6_ptr, port_, data_);
    }
    return false;
}

namespace
{
int socket_error_code()
{
#ifdef _WIN32
    return ::WSAGetLastError();
#else
    return errno;
#endif
}

bool is_recv_timeout(const int code_)
{
#ifdef _WIN32
    return code_ == WSAETIMEDOUT || code_ == WSAEINTR;
#else
    return code_ == EAGAIN || code_ == EWOULDBLOCK || code_ == EINTR;
#endif
}

bool is_socket_broken(const int code_)
{
#ifdef _WIN32
    return code_ == WSAENOTSOCK || code_ == WSAEINVAL || code_ == WSANOTINITIALISED;
#else
    return code_ == EBADF || code_ == ENOTSOCK;
#endif
}

bool copy_address(const sockaddr_storage& source_, ip_addr_gen& sip_, std::uint16_t& sport_)
{
    switch (source_.ss_family)
    {
    case AF_INET:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in*>(&source_);
        auto& target = sip_.emplace<ipv4_addr>();
        sport_ = ntohs(ptr->sin_port);
        std::memcpy(target.data(), &ptr->sin_addr, target.size());
        return true;
    }
    case AF_INET6:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in6*>(&source_);
        auto& target = sip_.emplace<ipv6_addr>();
        sport_ = ntohs(ptr->sin6_port);
        std::memcpy(target.data(), &ptr->sin6_addr, target.size());
        return true;
    }
    default:
        return false;
    }
}
} // namespace

std::uint32_t socket::receive(std::span<char> data_, ip_addr_gen& sip_, std::uint16_t& sport_)
{
    constexpr std::chrono::milliseconds no_full_cpu{2};
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");

    sockaddr_storage src_addr;
    addr_len_t src_len = static_cast<addr_len_t>(sizeof(src_addr));
    std::memset(&src_addr, 0, sizeof(src_addr));
    const auto rc = ::recvfrom(_fd, data_.data(), static_cast<addr_len_t>(data_.size()), 0,
                               reinterpret_cast<sockaddr*>(&src_addr), &src_len);

    if (rc < 0)
    {
        const int code = socket_error_code();
        if (is_recv_timeout(code))
        {
            return 0;
        }
        if (is_socket_broken(code)) [[unlikely]]
        {
            NSTL_TERMINATE("socket broken");
            return invalid;
        }
        NSTL_WARNING_THROTTLED(std::chrono::seconds{ 10 }, "Invalid UDP packet");
        std::this_thread::sleep_for(no_full_cpu);
        return 0;
    }
    if (!copy_address(src_addr, sip_, sport_))
    {
        return 0;
    }
    return static_cast<std::uint32_t>(rc);
}

void socket::disable_udp_conn_reset()
{
#ifdef _WIN32
    BOOL bNewBehavior = FALSE;
    DWORD dwBytesReturned = 0;
    if (WSAIoctl(_fd, SIO_UDP_CONNRESET, &bNewBehavior, sizeof(bNewBehavior), NULL, 0, &dwBytesReturned, NULL, NULL) !=
        0)
    {
        NSTL_WARNING("SIO_UDP_CONNRESET cannot be set");
    }
#endif
}

std::optional<IpClass> socket::family() const
{
    switch (_family)
    {
    case AF_INET:
        return IpClass::Ipv4;
    case AF_INET6:
        return IpClass::Ipv6;
    default:
        return std::nullopt;
    }
}

bool send_udp_packet(const net::ipv4_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    socket fd{ IpClass::Ipv4, protocol::udp };
    fd.bind();
    return fd.sendto(ip_, port_, data_);
}

bool send_udp_packet(const net::ipv6_addr& ip_, const std::uint16_t port_, const std::span<const char> data_)
{
    socket fd{ IpClass::Ipv6, protocol::udp };
    fd.bind();
    return fd.sendto(ip_, port_, data_);
}

bool send_udp_packet(const net::ip_addr_gen& ip_, std::uint16_t port_, std::span<const char> data_)
{
    if (const auto ip4_ptr = std::get_if<ipv4_addr>(&ip_))
    {
        return send_udp_packet(*ip4_ptr, port_, data_);
    }
    else if (const auto ip6_ptr = std::get_if<ipv6_addr>(&ip_))
    {
        return send_udp_packet(*ip6_ptr, port_, data_);
    }
    return false;
}
} // namespace nstl::net
