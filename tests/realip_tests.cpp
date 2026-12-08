#include <gtest/gtest.h>

#include <nstl/env_var_raii.hpp>
#include <nstl/logging.hpp>

#include "client.hpp"
#include "server.hpp"

#include <condition_variable>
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

constexpr std::uint16_t server_port{ 2048 };
} // namespace

TEST(RealIp, ClientTest)
{
    try
    {
        nstl::realip::server basic_server{ server_port, nstl::net::IpClass::Ipv4 };

        const auto res = std::make_shared<test_results>();

        nstl::realip::client client{ "localhost", server_port,
            [res](const nstl::net::ip_addr_gen& ip_){ std::visit(*res, ip_); },
            nstl::net::IpClass::Ipv4 };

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

namespace
{
class result_collector
{
    bool _received{ false };
    std::mutex _lock;
    std::condition_variable _cond;

public:
    void result_arrived()
    {
        std::unique_lock ul{_lock};
        _received = true;
        ul.unlock();
        _cond.notify_all();
    }

    template <class Rep, class Period>
    bool wait_for(std::chrono::duration<Rep, Period> to_)
    {
        std::unique_lock ul{ _lock };
        return _cond.wait_for(ul, to_, [this]() { return _received; });
    }
};
}

TEST(RealIp, RealClientTest)
{
    const auto udp_server = nstl::get_env_var("NSTL_REALIP_SRV");
    if (udp_server.empty())
    {
        GTEST_SKIP() << "NSTL_REALIP_SRV environment variable not set";
    }
    const auto collector = std::make_shared<result_collector>();

    nstl::realip::client client{ udp_server, server_port,
        [collector](const nstl::net::ip_addr_gen& ip_)
        {
            const auto ipstr = nstl::net::to_string(ip_);
            collector->result_arrived();
            NSTL_INFO("Real IP is: " << ipstr);
        },
        nstl::net::IpClass::Ipv4 };

    EXPECT_TRUE(client.send());
    EXPECT_TRUE(collector->wait_for(std::chrono::seconds{ 5 }));
}
