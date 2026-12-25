#include "worker.hpp"
#include "firewall.hpp"

#include <nstl/dns_tools.hpp>
#include <nstl/exception.hpp>
#include <nstl/logging.hpp>

#include <format>
#include <sstream>

namespace nstl::ddns
{
namespace
{
std::shared_ptr<firewall_base> firewall_factory(const bool dry_run_)
{
    if (dry_run_)
    {
        return std::make_shared<firewall_logonly>();
    }
    else
    {
        return std::make_shared<firewall>();
    }
}

rule_applier applier_factory(const bool dry_run_)
{
    auto ptr = firewall_factory(dry_run_);
    NSTL2_THROW_EXCEPTION_IF(!ptr || !ptr->valid(), "NFT target is not valid");
    return [ptr = std::move(ptr)](const std::string& name_, const std::string& table_,
                                  const ip_addresses& addresses_) -> bool
    { return ptr->execute(name_, table_, addresses_); };
}
} // namespace

worker::worker(configs configs_, ntfy_configs ntfies_, custom_dns cdns_, const bool dry_run_)
    : worker{ std::move(configs_), std::move(ntfies_), std::move(cdns_), applier_factory(dry_run_) }
{
}

worker::worker(configs configs_, ntfy_configs ntfies_, custom_dns cdns_, rule_applier applier_)
    : _configs{ std::move(configs_) }, _ntfies{ std::move(ntfies_) }, _applier{ std::move(applier_) }, _cache{ 64 },
      _regular_log{ std::chrono::steady_clock::now() }
{
    if (!cdns_.empty())
    {
        _cfg = std::make_shared<net::dns_config>(std::move(cdns_));
    }

    NSTL2_THROW_EXCEPTION_IF(!_applier, "rule applier is empty");
}

worker::~worker() { this->stop(); }

bool worker::names_item::check_item(const std::string& name_, const config& cfg_, const rule_applier& apply_,
                                    observer_ptr<const net::dns_config> dns_cfg_, const bool expired_)
{
    try
    {
        other.clear();
        for (const auto& name : cfg_.ddns_names)
        {
            if (const auto ip_addresses = nstl::net::ips_name(name, cfg_.ip_class, dns_cfg_))
            {
                for (const auto& item : ip_addresses.value())
                {
                    other.insert(cfg_.apply_mask(item));
                }
            }
        }
    }
    catch (const std::exception& exc)
    {
        state = State::Pending;
        NSTL_ERROR("DDNS failed to process: " << exc.what());
        return false;
    }

    const bool has_change = expired_ || other != addresses;
    if (!has_change && state == State::Ready)
    {
        const auto addr_str = ranges_to_string(addresses);
        NSTL_DEBUG(name_ << ": addresses has't been changed [" << addr_str << "]");
        return false;
    }
    if (has_change)
    {
        state = State::Pending;
        other.swap(addresses);
    }

    const auto othr_str = ranges_to_string(other);
    const auto addr_str = ranges_to_string(addresses);

    NSTL_INFO(name_ << ": addresses updated from [" << othr_str << "] to [" << addr_str << "]"
                    << (expired_ ? " expired" : ""));
    if (apply_(name_, cfg_.table, addresses))
    {
        state = State::Ready;
        last_apply = std::chrono::steady_clock::now();
        return true;
    }
    return false;
}

void worker::_check_items()
{
    const auto now = std::chrono::steady_clock::now();
    for (const auto& [name, config] : _configs)
    {
        if (config.enabled)
        {
            named_addresses::accessor accessor;
            _cache.insert(accessor, name);
            const bool expired =
                std::chrono::milliseconds::zero() < config.period && config.period < now - accessor->second.last_apply;
            accessor->second.check_item(name, config, _applier, _cfg, expired);
        }
    }

    for (const auto& [name, ntfy] : _ntfies)
    {
        this->_check_ntfy_item(name, ntfy);
    }
}

void worker::_check_ntfy_item(const std::string& name_, const notify_cfg& cfg_)
{
    std::optional<std::vector<net::ip_addr_gen>> resolved;
    try
    {
        resolved = nstl::net::ips_name(name_, cfg_.ip_class, _cfg);
    }
    catch (const std::exception& exc_)
    {
        NSTL_ERROR(name_ << " cannot be resolved: " << exc_.what());
        return;
    }
    std::optional<ip_addresses> items;
    if (resolved)
    {
        items.emplace();
        cfg_.apply(resolved.value(), [&items](const net::ip_range_gen& range_) { items->insert(range_); });
    }

    checked_addresses::accessor accessor;
    if (_check_addresses.insert(accessor, name_))
    {
        const auto items_str = items.has_value() ? ranges_to_string(items.value()) : std::string{};
        NSTL_INFO("DNS_CHECK: " << name_ << " registered as [" << items_str << ']');
        accessor->second = std::move(items);
    }
    else if (!items.has_value())
    {
        return;
    }
    else if (!accessor->second.has_value())
    {
        accessor->second = std::move(items);
        return;
    }
    else if (accessor->second != items)
    {
        const auto current_str = ranges_to_string(accessor->second.value());
        const auto items_str = ranges_to_string(items.value());
        NSTL_INFO("DNS_CHECK: " << name_ << " changed from [" << current_str << "] to [" << items_str << ']');
        try
        {
            cfg_.notify(name_, accessor->second.value(), items.value());
        }
        catch (const std::exception& exc_)
        {
            NSTL_ERROR("Failed to notify: " << exc_.what());
        }
        accessor->second = std::move(items);
    }
    NSTL_DEBUG("DNS_CHECK: " << name_ << ": addresses has't been changed");
    NSTL_INFO_THROTTLED(std::chrono::hours{ 1 }, "DNS_CHECK: " << name_ << " checked. This is the hourly control log");
}

void worker::_logging()
{
    const auto now = std::chrono::steady_clock::now();
    if (now - _regular_log < std::chrono::hours{ 1 }) [[likely]]
    {
        return;
    }
    _regular_log = now;
    for (const auto& [name, _] : _configs)
    {
        named_addresses::const_accessor accessor;
        if (_cache.find(accessor, name))
        {
            const auto addr_str = ranges_to_string(accessor->second.addresses);
            NSTL_INFO("Current state: " << name << " values: [" << addr_str << ']');
        }
    }
}

bool worker::start(const std::chrono::nanoseconds period_)
{
    NSTL2_THROW_EXCEPTION_IF(period_ <= std::chrono::nanoseconds::zero(), "Period cannot be equal or less than 0 ns");
    if (!_enabled.exchange(true))
    {
        _worker = std::thread{ [this, period_]()
                               {
                                   while (_enabled)
                                   {
                                       this->_check_items();
                                       this->_logging();
                                       std::this_thread::sleep_for(period_);
                                   }
                               } };
        return true;
    }
    return false;
}

bool worker::stop()
{
    if (_enabled.exchange(false))
    {
        _worker.join();
        return true;
    }
    return false;
}
} // namespace nstl::ddns
