#include "socket.hpp"

#include <nstl/exception.hpp>
#include <nstl/logging.hpp>

#ifdef _WIN32
#include <winsock2.h>
#include <mswsock.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#endif

#include <thread>
#include <utility>

namespace nstl::net
{
socket::socket() = default;

namespace
{
int prot_converter(const protocol prot_)
{
    switch (prot_)
    {
    case protocol::tcp:
        return IPPROTO_TCP;
    case protocol::udp:
        return IPPROTO_UDP;
    default:
        NSTL2_THROW_EXCEPTION("unknown protocol");
    }
}
} // namespace

socket::socket(const IpClass family_, const protocol prot_)
{
    switch (family_)
    {
    case IpClass::Ipv4:
        _family = AF_INET;
        _fd = ::socket(_family, SOCK_DGRAM, prot_converter(prot_));
        break;
    case IpClass::Ipv6:
    {
        _family = AF_INET6;
        _fd = ::socket(_family, SOCK_DGRAM, prot_converter(prot_));

        std::int32_t ivp6_only = 1;
        if (::setsockopt(_fd, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<const char*>(&ivp6_only), sizeof(ivp6_only)) <
            0)
        {
            NSTL_WARNING("IPV6_V6ONLY is not enabled for socket " << _fd);
        }
    }
    break;
    case IpClass::IpvAll:
    default:
        NSTL2_THROW_EXCEPTION("Unknown IP class");
    }

    std::uint32_t buffer_size = 524288;
    if (::setsockopt(_fd, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&buffer_size), sizeof(buffer_size)) != 0)
    {
        NSTL_WARNING("Buffer cannot be increased for socket " << _fd);
    }
}

socket::~socket() { this->reset(); }

socket::socket(socket&& other_) noexcept
    : _fd{ std::exchange(other_._fd, INVALID_SOCKET) }, _family{ std::exchange(other_._family, 0) }
{
}

socket& socket::operator=(socket&& other_) noexcept
{
    if (this != &other_)
    {
        this->reset();
        _fd = std::exchange(other_._fd, INVALID_SOCKET);
        _family = std::exchange(other_._family, 0);
    }
    return *this;
}

void socket::reset()
{
    if (_fd != INVALID_SOCKET)
    {
#ifdef _WIN32
        ::closesocket(_fd);
#else
        ::close(_fd);
#endif
        _fd = INVALID_SOCKET;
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
        socklen_t len = sizeof(struct sockaddr_in);
        NSTL2_THROW_EXCEPTION_IF(::getsockname(_fd, reinterpret_cast<struct sockaddr*>(&addr), &len) != 0,
                                 "socket address cannot be resolved");
        return ntohs(addr.sin_port);
    }
    case AF_INET6:
    {
        struct sockaddr_in6 addr;
        std::memset(&addr, 0, sizeof(struct sockaddr_in6));
        socklen_t len = sizeof(struct sockaddr_in6);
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
        return ::bind(_fd, reinterpret_cast<sockaddr*>(ptr), static_cast<int>(sizeof(sockaddr_in))) == 0;
    }
    else if (_family == AF_INET6)
    {
        auto ptr = reinterpret_cast<sockaddr_in6*>(&address);
        ptr->sin6_family = AF_INET6;
        ptr->sin6_port = htons(port_);
        return ::bind(_fd, reinterpret_cast<sockaddr*>(ptr), static_cast<int>(sizeof(sockaddr_in6))) == 0;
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

bool socket::sendto(std::span<const char> data_, const ip_addr_gen& ip_, std::uint16_t port_)
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    if (data_.empty())
    {
        return false;
    }
    sockaddr_storage address;
    const auto size = convert_to_native(ip_, port_, address);
    return 0 <=
           ::sendto(_fd, data_.data(), static_cast<int>(data_.size()), 0, reinterpret_cast<sockaddr*>(&address), size);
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
} // namespace

std::uint32_t socket::receive(std::span<char> data_, sockaddr_storage& src_)
{
    NSTL2_THROW_EXCEPTION_IF(!this->valid(), "Invalid socket cannot bound");
    std::memset(&src_, 0, sizeof(sockaddr_storage));

    socklen_t src_len = static_cast<socklen_t>(sizeof(sockaddr_storage));
    const auto rc =
        ::recvfrom(_fd, data_.data(), static_cast<int>(data_.size()), 0, reinterpret_cast<sockaddr*>(&src_), &src_len);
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
        std::this_thread::yield();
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

namespace
{
struct address_visitor
{
    sockaddr_storage* address;
    std::uint16_t port;

    int operator()(const ipv4_addr& ip_) const
    {
        auto ptr = reinterpret_cast<sockaddr_in*>(address);
        ptr->sin_family = AF_INET;
        ptr->sin_port = htons(port);
        std::memcpy(&ptr->sin_addr, ip_.data(), ip_.size());

        return static_cast<int>(sizeof(sockaddr_in));
    }

    int operator()(const ipv6_addr& ip_) const
    {
        auto ptr = reinterpret_cast<sockaddr_in6*>(address);
        ptr->sin6_family = AF_INET6;
        ptr->sin6_port = htons(port);
        std::memcpy(&ptr->sin6_addr, ip_.data(), ip_.size());
        return static_cast<int>(sizeof(sockaddr_in6));
    }
};
} // namespace

int convert_to_native(const ip_addr_gen& ip_, const std::uint16_t port_, sockaddr_storage& tgt_)
{
    std::memset(&tgt_, 0, sizeof(sockaddr_storage));
    const address_visitor visitor{ .address = &tgt_, .port = port_ };
    return std::visit(visitor, ip_);
}

bool convert_from_native(const sockaddr_storage& src_, ip_addr_gen& ip_, std::uint16_t& port_)
{
    switch (src_.ss_family)
    {
    case AF_INET:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in*>(&src_);
        port_ = ntohs(ptr->sin_port);
        auto& address = ip_.emplace<net::ipv4_addr>();
        std::memcpy(address.data(), &ptr->sin_addr, address.size());
        return true;
    }
    case AF_INET6:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in6*>(&src_);
        port_ = ntohs(ptr->sin6_port);
        auto& address = ip_.emplace<net::ipv6_addr>();
        std::memcpy(address.data(), &ptr->sin6_addr, address.size());
        return true;
    }
    default:
        return false;
    }
}
} // namespace nstl::net
