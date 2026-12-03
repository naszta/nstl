#include "server.hpp"
#include "socket_tools.hpp"

#include <nstl/exception.hpp>
#include <nstl/ip_tools.hpp>
#include <nstl/logging.hpp>

#include <array>
#include <cstring>

#ifdef _WIN32
#include <ws2tcpip.h>
#include <io.h>
#else
#include <sys/socket.h>
#include <arpa/inet.h>
#endif

namespace nstl::realip
{
namespace
{
int ip_class_to_family(net::IpClass family_)
{
    switch (family_)
    {
    case net::IpClass::Ipv4:
        return AF_INET;
    case net::IpClass::Ipv6:
        return AF_INET6;
    case net::IpClass::IpvAll:
    default:
        NSTL2_THROW_EXCEPTION("IP class not supported");
    }
}
} // namespace

server_group::server_group(nstl::net::IpClass family_, std::uint16_t dport_)
    : _family{ ip_class_to_family(family_) }, _dport{ dport_ }, _sockfd{ ::socket(_family, SOCK_DGRAM, IPPROTO_UDP) }
{
    NSTL2_THROW_EXCEPTION_IF(_sockfd == INVALID_SOCKET, "IPv4 socket cannot be opened");
    bind_port(_sockfd, _dport, _family);
    _running = true;
    _worker = std::thread{ &server_group::recv, this };
}

server_group::~server_group()
{
    if (_running.exchange(false))
    {
        _worker.join();
    }
    closesocket(_sockfd);
    _sockfd = INVALID_SOCKET;
}

namespace
{
int create_response(char* target_, const sockaddr_storage& address, std::uint32_t payload_)
{
    std::memcpy(target_, &payload_, sizeof(std::uint32_t));
    target_ += sizeof(std::uint32_t);

    if (address.ss_family == AF_INET)
    {
        auto ptr = reinterpret_cast<const sockaddr_in*>(&address);
        std::memcpy(target_, &ptr->sin_addr, net::ipv4_size);
        return net::ipv4_size + sizeof(std::uint32_t);
    }
    if (address.ss_family == AF_INET6)
    {
        auto ptr = reinterpret_cast<const sockaddr_in6*>(&address);
        std::memcpy(target_, &ptr->sin6_addr, net::ipv6_size);
        return net::ipv6_size + sizeof(std::uint32_t);
    }

    return 0;
}
} // namespace

void server_group::recv()
{
    std::array<char, 1500> buffer;
    set_recv_timeout(_sockfd, std::chrono::milliseconds{ 300 });

    sockaddr_storage src_address;
    std::memset(&src_address, 0, sizeof(sockaddr_storage));

    while (_running)
    {
        socklen_t src_address_len = static_cast<socklen_t>(sizeof(sockaddr_storage));
        int n = ::recvfrom(_sockfd, buffer.data(), static_cast<int>(buffer.size()), 0,
                           reinterpret_cast<sockaddr*>(&src_address), &src_address_len);
        if (n < 0)
        {
            if (is_recv_timeout())
            {
                continue;
            }
            NSTL_ERROR("UDP socket receive error");
            return;
        }
        const auto expected_payload = ipv6_payload(src_address.ss_family);
        if (expected_payload == 0)
        {
            continue;
        }
        if (n != sizeof(expected_payload))
        {
            continue;
        }
        if (std::memcmp(&expected_payload, buffer.data(), sizeof(expected_payload)) != 0)
        {
            continue;
        }

        const int resp_size = create_response(buffer.data(), src_address, expected_payload);
        if (resp_size <= 0)
        {
            continue;
        }

        const auto sent_size = ::sendto(_sockfd, buffer.data(), resp_size, 0,
                                        reinterpret_cast<const sockaddr*>(&src_address), src_address_len);

        if (sent_size < 0)
        {
            NSTL_WARNING("UDP send failed");
        }

        std::memset(&src_address, 0, sizeof(sockaddr_storage));
    }
}

server::server(std::uint16_t port_)
{
    _ip4.emplace(net::IpClass::Ipv4, port_);
    _ip6.emplace(net::IpClass::Ipv6, port_);
}
} // namespace nstl::realip
