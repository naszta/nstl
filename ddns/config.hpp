#pragma once

#include <nstl/ip_tools.hpp>
#include <nstl/dns_tools.hpp>

#include <nlohmann/json_fwd.hpp>

#include <boost/container/flat_map.hpp>
#include <boost/container/flat_set.hpp>

#include <filesystem>
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace nstl::ddns
{
using custom_dns = std::vector<net::ip_addr_gen>;
using ddns_names_t = boost::container::flat_set<std::string, std::less<>>;

struct config
{
    config();
    explicit config(const nlohmann::json& src_);
    void reset();
    bool valid() const;

    net::ip_range_gen apply_mask(const net::ip_addr_gen& ip_) const;

    bool enabled{ true };
    std::string table;
    net::IpClass ip_class{ net::IpClass::Ipv4 };
    ddns_names_t ddns_names;
    std::optional<std::uint32_t> range;
    std::chrono::milliseconds period{ std::chrono::milliseconds::zero() };
};

struct notify_cfg
{
    notify_cfg();
    explicit notify_cfg(const nlohmann::json& src_);
    void reset();
    bool valid() const;

    void apply(const std::vector<net::ip_addr_gen>& values_,
        const std::function<void(const net::ip_range_gen& range_)>& func_) const;

    void notify(const std::string& name_, std::span<const net::ip_range_gen> from_,
                std::span<const net::ip_range_gen> to_) const;

    std::string title;
    std::string body;
    std::string token;
    std::string topic;
    net::IpClass ip_class{ net::IpClass::IpvAll };
    std::optional<std::uint32_t> range4;
    std::optional<std::uint32_t> range6;
};

using configs = boost::container::flat_map<std::string, config, std::less<>>;
using ntfy_configs = boost::container::flat_map<std::string, notify_cfg, std::less<>>;

std::tuple<configs, ntfy_configs, custom_dns> parse_file(const std::filesystem::path& filepath_);
std::tuple<configs, ntfy_configs, custom_dns> parse_payload(std::string_view payload_);
std::tuple<configs, ntfy_configs, custom_dns> parse_payload(const nlohmann::json& src_);

} // namespace nstl::ddns
