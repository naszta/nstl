#include <gtest/gtest.h>

#include <nstl/dns_tools.hpp>
#include <nstl/env_var_raii.hpp>
#include <nstl/logging.hpp>

#include "client.hpp"
#include "server.hpp"
#include "rate_limit.hpp"

#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <sstream>

namespace
{
constexpr std::string_view target_host{ "localhost" };

class test_results
{
    std::mutex _lock;
    std::condition_variable _cond;
    std::vector<nstl::net::ip_addr_gen> _ips;
    bool _received{ false };

public:
    explicit test_results(std::vector<nstl::net::ip_addr_gen> ips_) : _ips{ std::move(ips_) } {}

    void operator()(const nstl::net::ipv4_addr& ip_)
    {
        std::unique_lock ul{ _lock };
        if (nstl::net::contains(_ips, ip_))
        {
            _received = true;
            ul.unlock();
            _cond.notify_all();
        }
    }
    void operator()(const nstl::net::ipv6_addr& ip_)
    {
        std::unique_lock ul{ _lock };
        if (nstl::net::contains(_ips, ip_))
        {
            _received = true;
            ul.unlock();
            _cond.notify_all();
        }
    }

    template <class Rep, class Period> bool wait_for(std::chrono::duration<Rep, Period> to_)
    {
        std::unique_lock ul{ _lock };
        return _cond.wait_for(ul, to_, [this]() { return _received; });
    }
};

constexpr std::uint16_t server_port{ 2048 };
} // namespace

TEST(RealIp, ClientTest)
{
    constexpr int num_of_retries = 3;
    constexpr std::chrono::seconds cycle_time{ 3 };

    try
    {
        auto ips_opt = nstl::net::ips_name(target_host, nstl::net::IpClass::Ipv4);
        ASSERT_TRUE(ips_opt.has_value()) << target_host << " query failed";
        ASSERT_FALSE(ips_opt->empty()) << target_host << " has no IP";
        const auto res = std::make_shared<test_results>(std::move(ips_opt.value()));

        nstl::realip::server basic_server{ nstl::net::IpClass::Ipv4, server_port };

        nstl::realip::client client{ target_host, server_port,
                                     [res](const nstl::net::ip_addr_gen& ip_, std::chrono::nanoseconds /*latency_*/)
                                     { std::visit(*res, ip_); }, nstl::net::IpClass::Ipv4 };

        for (int retries = 0; retries < num_of_retries; ++retries)
        {
            EXPECT_TRUE(client.send());
            if (res->wait_for(cycle_time))
            {
                return;
            }
        }
        ADD_FAILURE() << "no response from service in " << cycle_time.count() * cycle_time << " seconds";
    }
    catch (const std::exception& e)
    {
        ADD_FAILURE() << "exception: " << e.what();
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
        std::unique_lock ul{ _lock };
        _received = true;
        ul.unlock();
        _cond.notify_all();
    }

    template <class Rep, class Period> bool wait_for(std::chrono::duration<Rep, Period> to_)
    {
        std::unique_lock ul{ _lock };
        return _cond.wait_for(ul, to_, [this]() { return _received; });
    }
};
} // namespace

TEST(RealIp, RealClientTest)
{
    constexpr int num_of_retries = 3;
    constexpr std::chrono::seconds cycle_time{ 3 };

    const auto udp_server = nstl::get_env_var("NSTL_REALIP_SRV");
    if (udp_server.empty())
    {
        GTEST_SKIP() << "NSTL_REALIP_SRV environment variable not set";
    }
    const auto collector = std::make_shared<result_collector>();

    nstl::realip::client client{ udp_server, server_port,
                                 [collector](const nstl::net::ip_addr_gen& ip_, std::chrono::nanoseconds /* latency_ */)
                                 {
                                     const auto ipstr = nstl::net::gen_to_string(ip_);
                                     collector->result_arrived();
                                     NSTL_INFO("Real IP is: " << ipstr);
                                 },
                                 nstl::net::IpClass::Ipv4 };

    for (int retries = 0; retries < num_of_retries; ++retries)
    {
        EXPECT_TRUE(client.send());
        if (collector->wait_for(cycle_time))
        {
            return;
        }
    }
    ADD_FAILURE() << "no response from service in " << cycle_time.count() * cycle_time << " seconds";
}

TEST(RealIp, RealClientTestV6)
{
    constexpr int num_of_retries = 3;
    constexpr std::chrono::seconds cycle_time{ 3 };

    const auto udp_server = nstl::get_env_var("NSTL_REALIP_SRV_V6");
    if (udp_server.empty())
    {
        GTEST_SKIP() << "NSTL_REALIP_SRV environment variable not set";
    }
    const auto collector = std::make_shared<result_collector>();

    nstl::realip::client client{ udp_server, server_port,
                                 [collector](const nstl::net::ip_addr_gen& ip_, std::chrono::nanoseconds /* latency_ */)
                                 {
                                     const auto ipstr = nstl::net::gen_to_string(ip_);
                                     collector->result_arrived();
                                     NSTL_INFO("Real IP is: " << ipstr);
                                 },
                                 nstl::net::IpClass::Ipv6 };

    for (int retries = 0; retries < num_of_retries; ++retries)
    {
        EXPECT_TRUE(client.send());
        if (collector->wait_for(cycle_time))
        {
            return;
        }
    }
    ADD_FAILURE() << "no response from service in " << cycle_time.count() * cycle_time << " seconds";
}

TEST(RealIp, RateLimet)
{
    auto ips_opt = nstl::net::ips_name(target_host, nstl::net::IpClass::Ipv4);
    ASSERT_TRUE(ips_opt.has_value()) << target_host << " query failed";
    ASSERT_FALSE(ips_opt->empty()) << target_host << " has no IP";
    const nstl::net::ip_addr_gen address{ ips_opt->front() };

    nstl::realip::rate_limit limiting{ 2, std::chrono::hours{ 1 } };

    EXPECT_TRUE(limiting.event(address));
    EXPECT_TRUE(limiting.event(address));
    EXPECT_FALSE(limiting.event(address));
    EXPECT_FALSE(limiting.empty());
    EXPECT_TRUE(limiting.set_duration(std::chrono::milliseconds{ 1 }));
    std::this_thread::sleep_for(std::chrono::milliseconds{ 50 });
    EXPECT_EQ(limiting.clean(), 2U);
}
