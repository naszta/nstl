#pragma once

#include <nstl/ip_tools.hpp>

#include "config.hpp"

#include <oneapi/tbb/concurrent_hash_map.h>

#include <boost/container/flat_set.hpp>

#include <atomic>
#include <chrono>
#include <functional>
#include <memory>
#include <span>
#include <thread>

namespace nstl::net
{
struct dns_config;
}

namespace nstl::ddns
{
using time_point = std::chrono::steady_clock::time_point;

using ip_addresses = boost::container::flat_set<net::ip_range_gen, net::range_less>;

using rule_applier =
    std::function<bool(const std::string& name_, const std::string& table_, const ip_addresses& addresses_)>;

class worker
{
    using time_point = std::chrono::steady_clock::time_point;

    enum class State
    {
        Ready,
        Pending,
    };
    struct names_item
    {
        bool check_item(const std::string& name_, const config& cfg_, const rule_applier& apply_,
                        observer_ptr<const net::dns_config> dns_cfg_ = nullptr, bool expired_ = false);
        ip_addresses addresses;
        ip_addresses other;
        State state{ State::Pending };
        time_point last_apply;
    };
    using named_addresses = tbb::concurrent_hash_map<std::string, names_item>;
    using checked_addresses = tbb::concurrent_hash_map<std::string, std::optional<ip_addresses>>;

    std::atomic_bool _enabled{ false };
    configs _configs;
    ntfy_configs _ntfies;
    rule_applier _applier;
    named_addresses _cache;
    checked_addresses _check_addresses;
    time_point _regular_log;
    std::shared_ptr<const net::dns_config> _cfg;

    std::thread _worker;

    void _check_items();
    void _logging();
    void _check_ntfy_item(const std::string& name_, const notify_cfg& cfg_);

public:
    worker(configs configs_, ntfy_configs ntfies_, custom_dns cdns_, bool dry_run_ = false);
    worker(configs configs_, ntfy_configs ntfies_, custom_dns cdns_, rule_applier applier_);
    ~worker();
    worker(const worker&) = delete;
    worker& operator=(const worker&) = delete;

    bool start(std::chrono::nanoseconds period_ = std::chrono::seconds{1});
    bool stop();
    bool is_running() const { return _enabled; }
};

} // namespace nstl::ddns
