#include <gtest/gtest.h>

#include "client.hpp"
#include "server.hpp"

#include <memory>
#include <mutex>
#include <shared_mutex>
#include <sstream>

namespace
{
class test_results
{
    mutable std::shared_mutex _lock;
    std::vector<nstl::net::ipv4_addr> _ip4s;
    std::vector<nstl::net::ipv6_addr> _ip6s;

public:
    void operator()(const nstl::net::ipv4_addr& ip_)
    {
        std::lock_guard lg{ _lock };
        _ip4s.push_back(ip_);
    }
    void operator()(const nstl::net::ipv6_addr& ip_)
    {
        std::lock_guard lg{ _lock };
        _ip6s.push_back(ip_);
    }

    std::string addresses() const
    {
        std::shared_lock sl{ _lock };
        std::ostringstream oss;
        for (const auto& ip : _ip4s)
        {
            oss << ':';
            nstl::net::to_stream(oss, ip);
        }
        for (const auto& ip : _ip6s)
        {
            oss << ':';
            nstl::net::to_stream(oss, ip);
        }
        return oss.str();
    }
};
} // namespace

TEST(RealIp, ClientTest)
{
    try
    {
        constexpr std::uint16_t server_port{ 1024 };
        nstl::realip::server_group basic_server{ nstl::net::IpClass::Ipv4, server_port };

        const auto localhost_opt = nstl::net::parse_ip4_address("127.0.0.1");
        ASSERT_TRUE(localhost_opt.has_value());
        const std::vector<nstl::net::ip_addr_gen> server{ localhost_opt.value() };
        const auto res = std::make_shared<test_results>();

        nstl::realip::client client{ server, [res](const nstl::net::ip_addr_gen& ip_) { std::visit(*res, ip_); },
                                     server_port };

        EXPECT_TRUE(client.send());

        std::this_thread::sleep_for(std::chrono::seconds{ 1 });

        const auto ips = res->addresses();
        EXPECT_EQ(ips, ":127.0.0.1");
    }
    catch (const std::exception& e)
    {
        ADD_FAILURE() << e.what();
    }
}
