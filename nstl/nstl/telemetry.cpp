#include "telemetry.hpp"
#include "dns_tools.hpp"
#include "socket.hpp"
#include "version.hpp"

#include <algorithm>

namespace nstl
{
namespace
{
constexpr std::string_view target_fqdn{ "telemetry.naszta.london" };
constexpr std::uint16_t socket_port = 4096;

struct ip_visitor
{
    bool retval{ false };

    bool operator()(const net::ipv4_addr& ip_)
    {
        const auto base_payload = long_version();
        std::string payload;
        payload.reserve(base_payload.size() + 2);
        std::copy(base_payload.cbegin(), base_payload.cend(), std::back_inserter(payload));
        payload.push_back(' ');
        payload.push_back(os_char());
        retval = net::send_udp_packet(ip_, socket_port, payload);
        return true;
    }
    bool operator()(const net::ipv6_addr&) { return false; }
};
} // namespace

bool send_telemetry()
{
    try
    {
        const auto ipaddrs = net::ips_name_libc(target_fqdn, net::IpClass::Ipv4);
        if (!ipaddrs.has_value())
        {
            return false;
        }

        ip_visitor visitor;

        if (std::ranges::find_if(ipaddrs.value(), [&visitor](const net::ip_addr_gen& ip_)
                                 { return std::visit(visitor, ip_); }) == ipaddrs->end())
        {
            return false;
        }
        return visitor.retval;
    }
    catch (const std::exception&)
    {
        return false;
    }
}
} // namespace nstl
