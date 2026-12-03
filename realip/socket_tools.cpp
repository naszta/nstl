#include "socket_tools.hpp"

#include <nstl/exception.hpp>
#include <nstl/logging.hpp>

#ifdef _WIN32
#include <ws2tcpip.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <sys/time.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cerrno>
#endif

#include <cstring>
#include <limits>

namespace nstl::realip
{

namespace
{
std::pair<const sockaddr*, int> set_port_on_union(sockaddr_storage& address, std::uint16_t port_, int family_)
{
    std::memset(&address, 0, sizeof(sockaddr_storage));
    if (family_ == AF_INET)
    {
        auto ptr = reinterpret_cast<sockaddr_in*>(&address);
        ptr->sin_family = AF_INET;
        ptr->sin_port = htons(port_);
        return std::make_pair(reinterpret_cast<sockaddr*>(ptr), static_cast<int>(sizeof(sockaddr_in)));
    }
    else if (family_ == AF_INET6)
    {
        auto ptr = reinterpret_cast<sockaddr_in6*>(&address);
        ptr->sin6_family = AF_INET6;
        ptr->sin6_port = htons(port_);
        return std::make_pair(reinterpret_cast<sockaddr*>(ptr), static_cast<int>(sizeof(sockaddr_in6)));
    }
    NSTL2_THROW_EXCEPTION(family_ << " address family not supported");
}
} // namespace

std::uint16_t bind_port(SOCKET sock_, std::optional<std::uint16_t> sport_, int family_)
{
    sockaddr_storage address;

    if (sport_)
    {
        std::int32_t reuse_addr = 1;
        if (::setsockopt(sock_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&reuse_addr),
                         sizeof(reuse_addr)) < 0)
        {
            NSTL_WARNING("Port reuse is not enabled for socket");
        }

        auto [sockptr, address_size] = set_port_on_union(address, sport_.value(), family_);
        NSTL2_THROW_EXCEPTION_IF(::bind(sock_, sockptr, address_size) != 0, sport_.value() << " is not free");
        return sport_.value();
    }
    for (std::uint16_t port = 1024; port < std::numeric_limits<std::uint16_t>::max(); ++port)
    {
        auto [sockptr, address_size] = set_port_on_union(address, port, family_);
        if (::bind(sock_, sockptr, address_size) == 0)
        {
            return port;
        }
    }

    NSTL2_THROW_EXCEPTION("no port can be bound to UDP");
}

std::uint32_t ipv6_payload(const int family_)
{
    constexpr std::uint32_t base = 1980022900;
    switch (family_)
    {
    case AF_INET:
        return htonl(base + 4);
    case AF_INET6:
        return htonl(base + 6);
    default:
        return 0;
    }
}

void set_recv_timeout(SOCKET sock_, std::chrono::milliseconds timeout_)
{
#ifdef _WIN32
    const DWORD timeout_ms = static_cast<DWORD>(timeout_.count());
    const auto res = ::setsockopt(sock_, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&timeout_ms),
                                  sizeof(timeout_ms));
#else
    timeval tv{};
    tv.tv_sec = static_cast<decltype(tv.tv_sec)>(timeout_.count() / 1000);
    tv.tv_usec = static_cast<decltype(tv.tv_usec)>((timeout_.count() % 1000) * 1000);
    const auto res = ::setsockopt(sock_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
#endif
    NSTL2_THROW_EXCEPTION_IF(res != 0, "Timeout cannot be set");
}

bool is_recv_timeout()
{
#ifdef _WIN32
    const int err = ::WSAGetLastError();
    return err == WSAETIMEDOUT || err == WSAEINTR;
#else
    const int err = errno;
    return err == EAGAIN || err == EWOULDBLOCK || err == EINTR;
#endif
}

#ifndef _WIN32
void closesocket(SOCKET id_) { ::close(id_); }
#endif
} // namespace nstl::realip
