#include "worker.hpp"

#include <nstl/dns_tools.hpp>
#include <nstl/exception.hpp>

#include <gtest/gtest.h>

#include <netinet/in.h>
#include <arpa/nameser.h>
#include <netdb.h>
#include <resolv.h>

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <functional>
#include <mutex>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace std::chrono_literals;

namespace
{
constexpr int answer = 0;
// answer, or the h_errno value the fake resolver fails with: names starting with 'b' use the second one
std::atomic_int result_a{ answer };
std::atomic_int result_b{ answer };
std::atomic_int queries{ 0 };

// "a" IN A 203.0.113.7
constexpr std::array<unsigned char, 35> response{ 0, 1,    0x81, 0x80, 0, 1, 0, 1, 0, 0, 0, 0,  1, 'a', 0,   0, 1,   0,
                                                  1, 0xc0, 12,   0,    1, 0, 1, 0, 0, 0, 60, 0, 4, 203, 0, 113, 7 };
} // namespace

// Replaces the system resolver in this executable
extern "C" int res_nquery(res_state state_, const char* name_, int, int, unsigned char* answer_, int size_) noexcept(
    noexcept(res_nquery(std::declval<res_state>(), nullptr, 0, 0, nullptr, 0)))
{
    ++queries;
    const int result = name_[0] == 'b' ? result_b : result_a;
    if (result != answer || size_ < static_cast<int>(response.size()))
    {
        state_->res_h_errno = result;
        return -1;
    }
    std::memcpy(answer_, response.data(), response.size());
    return static_cast<int>(response.size());
}

namespace
{
class ResolverFailure : public testing::Test
{
    std::mutex _mutex;
    std::vector<std::size_t> _applied;

protected:
    void SetUp() override
    {
        result_a = answer;
        result_b = answer;
        queries = 0;
    }

    // number of addresses in each applied rule set
    std::vector<std::size_t> applied()
    {
        const std::lock_guard lock{ _mutex };
        return _applied;
    }

    nstl::ddns::rule_applier applier()
    {
        return [this](const std::string&, const std::string&, const nstl::ddns::ip_addresses& addresses_)
        {
            const std::lock_guard lock{ _mutex };
            _applied.push_back(addresses_.size());
            return true;
        };
    }

    static nstl::ddns::configs make_configs(nstl::ddns::ddns_names_t names_)
    {
        nstl::ddns::config cfg;
        cfg.table = "inet filter";
        cfg.ddns_names = std::move(names_);
        nstl::ddns::configs retval;
        retval.emplace("home", std::move(cfg));
        return retval;
    }

    static bool wait_for(const std::function<bool()>& done_)
    {
        const auto deadline = std::chrono::steady_clock::now() + 10s;
        while (!done_())
        {
            if (deadline < std::chrono::steady_clock::now())
            {
                return false;
            }
            std::this_thread::sleep_for(1ms);
        }
        return true;
    }

    static bool wait_more_queries()
    {
        const int target = queries + 10;
        return wait_for([target] { return target <= queries; });
    }
};
} // namespace

TEST_F(ResolverFailure, MissingNameIsNulloptFailureThrows)
{
    EXPECT_TRUE(nstl::net::ips_name("a", nstl::net::IpClass::Ipv4).has_value());
    for (const int code : { HOST_NOT_FOUND, NO_DATA })
    {
        result_a = code;
        EXPECT_FALSE(nstl::net::ips_name("a").has_value()) << code;
        EXPECT_FALSE(nstl::net::mx_name("a").has_value()) << code;
    }
    for (const int code : { TRY_AGAIN, NO_RECOVERY })
    {
        result_a = code;
        EXPECT_THROW(nstl::net::ips_name("a"), nstl::exception) << code;
        EXPECT_THROW(nstl::net::mx_name("a"), nstl::exception) << code;
    }
}

TEST_F(ResolverFailure, FailureKeepsAddressesMissingNameRemovesThem)
{
    nstl::ddns::worker worker{ make_configs({ "a" }), {}, {}, applier() };
    worker.start(1ms);
    ASSERT_TRUE(wait_for([this] { return !applied().empty(); }));

    result_a = TRY_AGAIN;
    ASSERT_TRUE(wait_more_queries());
    EXPECT_EQ(applied(), std::vector<std::size_t>{ 1 });

    result_a = HOST_NOT_FOUND;
    EXPECT_TRUE(wait_for([this] { return applied().back() == 0; }));
    worker.stop();
}

TEST_F(ResolverFailure, OneFailingNameKeepsAllAddresses)
{
    nstl::ddns::worker worker{ make_configs({ "a", "b" }), {}, {}, applier() };
    worker.start(1ms);
    ASSERT_TRUE(wait_for([this] { return !applied().empty(); }));

    result_a = HOST_NOT_FOUND;
    result_b = TRY_AGAIN;
    ASSERT_TRUE(wait_more_queries());
    worker.stop();
    for (const auto size : applied())
    {
        EXPECT_EQ(size, 1u);
    }
}

TEST_F(ResolverFailure, NotifyCheckSurvivesFailure)
{
    result_a = TRY_AGAIN;
    nstl::ddns::ntfy_configs notifies;
    notifies.emplace("a", nstl::ddns::notify_cfg{});
    nstl::ddns::worker worker{ {}, std::move(notifies), {}, applier() };
    worker.start(1ms);
    EXPECT_TRUE(wait_more_queries());
    worker.stop();
}
