#include "config.hpp"
#include "firewall.hpp"

#include <nstl/logging.hpp>
#include <nstl/exception.hpp>
#include <nstl/ntfy.hpp>

#include <nlohmann/json.hpp>

#include <boost/algorithm/string.hpp>

#include <fstream>
#include <type_traits>

namespace nstl::ddns
{
namespace
{
bool load_string_opt(const nlohmann::json& val_, const std::string_view key_, std::string& tgt_)
{
    if (const auto itr = val_.find(key_); itr != val_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!itr->is_string(), key_ << " expected to be string");
        tgt_ = itr->get<nlohmann::json::string_t>();
        return true;
    }
    return false;
}

net::IpClass parse_ip_class(const nlohmann::json& val_)
{
    if (val_.is_string())
    {
        const auto& value = val_.get_ref<const nlohmann::json::string_t&>();
        if (value == "ip4")
        {
            return nstl::net::IpClass::Ipv4;
        }
        else if (value == "ip6")
        {
            return nstl::net::IpClass::Ipv6;
        }
        else if (value == "all")
        {
            return nstl::net::IpClass::IpvAll;
        }
        else
        {
            NSTL2_THROW_EXCEPTION(value << " is invalid IP class value");
        }
    }
    else if (val_.is_number_unsigned())
    {
        const auto value = val_.get<nlohmann::json::number_unsigned_t>();
        if (value == 4)
        {
            return net::IpClass::Ipv4;
        }
        else if (value == 6)
        {
            return net::IpClass::Ipv6;
        }
        else
        {
            NSTL2_THROW_EXCEPTION(value << " is invalid IP class value");
        }
    }
    else
    {
        NSTL2_THROW_EXCEPTION("type expected to be string or integer");
    }
}

std::optional<std::uint32_t> parse_range_opt(const nlohmann::json& src_, const std::string_view key_,
                                             const net::IpClass ip_class_)
{
    if (const auto ritr = src_.find(key_); ritr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!ritr->is_number_unsigned(), key_ << " expected to be unsigned integer");
        const auto mask_val = ritr->get<nlohmann::json::number_unsigned_t>();
        switch (ip_class_)
        {
        case net::IpClass::Ipv4:
            NSTL2_THROW_EXCEPTION_IF(net::ipv4_size * net::bits_in_byte < mask_val,
                                     mask_val << " is not valid mask for IPv4");
            return static_cast<std::uint32_t>(mask_val);
        case net::IpClass::Ipv6:
            NSTL2_THROW_EXCEPTION_IF(net::ipv6_size * net::bits_in_byte < mask_val,
                                     mask_val << " is not valid mask for IPv6");
            return static_cast<std::uint32_t>(mask_val);
        case net::IpClass::IpvAll:
        default:
            NSTL2_THROW_EXCEPTION("Invalid IP class");
        }
    }
    return std::nullopt;
}
} // namespace

config::config() = default;

config::config(const nlohmann::json& src_)
{
    NSTL2_THROW_EXCEPTION_IF(!src_.is_object(), "json expected to be object");
    // table
    if (const auto titr = src_.find("table"); titr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!titr->is_string(), "table expected to be string");
        this->table = titr->get<nlohmann::json::string_t>();
    }
    // ip class
    if (const auto citr = src_.find("type"); citr != src_.end())
    {
        this->ip_class = parse_ip_class(*citr);
        NSTL2_THROW_EXCEPTION_IF(this->ip_class == net::IpClass::IpvAll, "IpvAll not supported here");
    }
    // ddns_names
    if (const auto ditr = src_.find("ddns"); ditr != src_.end())
    {
        if (ditr->is_string())
        {
            this->ddns_names.reserve(1);
            auto ddns_name = ditr->get<nlohmann::json::string_t>();
            NSTL2_THROW_EXCEPTION_IF(ddns_name.empty(), "Empty DDNS name in confg");
            this->ddns_names.emplace(std::move(ddns_name));
        }
        else if (ditr->is_array())
        {
            this->ddns_names.reserve(ditr->size());
            for (const auto& item : *ditr)
            {
                NSTL2_THROW_EXCEPTION_IF(!item.is_string(), "all ddns items expected to be string");
                auto ddns_name = item.get<nlohmann::json::string_t>();
                NSTL2_THROW_EXCEPTION_IF(ddns_name.empty(), "Empty DDNS name in confg");
                const auto helper = this->ddns_names.emplace(std::move(ddns_name));
                if (!helper.second)
                {
                    NSTL_WARNING(*helper.first << " duplicated");
                }
            }
        }
        else
        {
            NSTL2_THROW_EXCEPTION("ddns expected to be string or string array");
        }
    }
    // range
    this->range = parse_range_opt(src_, "range", this->ip_class);
    // enabled
    if (const auto eitr = src_.find("enabled"); eitr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!eitr->is_boolean(), "enabled expected to be boolean");
        this->enabled = eitr->get<bool>();
    }
    // period
    if (const auto pitr = src_.find("period"); pitr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!pitr->is_number_integer(), "period expected to be integer");
        this->period = std::chrono::milliseconds{ pitr->get<nlohmann::json::number_integer_t>() };
    }
}

void config::reset()
{
    this->enabled = true;
    this->table.clear();
    this->ip_class = nstl::net::IpClass::Ipv4;
    this->ddns_names.clear();
    this->range.reset();
}

bool config::valid() const { return !this->table.empty() && !this->ddns_names.empty(); }

notify_cfg::notify_cfg() = default;

notify_cfg::notify_cfg(const nlohmann::json& src_)
{
    NSTL2_THROW_EXCEPTION_IF(!src_.is_object(), "json expected to be object");
    load_string_opt(src_, "title", this->title);
    load_string_opt(src_, "body", this->body);
    load_string_opt(src_, "token", this->token);
    load_string_opt(src_, "topic", this->topic);
    if (const auto citr = src_.find("type"); citr != src_.end())
    {
        this->ip_class = parse_ip_class(*citr);
    }
    this->range4 = parse_range_opt(src_, "range4", net::IpClass::Ipv4);
    this->range6 = parse_range_opt(src_, "range6", net::IpClass::Ipv6);
}

void notify_cfg::reset()
{
    this->title.clear();
    this->body.clear();
    this->token.clear();
    this->topic.clear();
    this->ip_class = net::IpClass::IpvAll;
    this->range4.reset();
    this->range6.reset();
}

bool notify_cfg::valid() const { return !this->title.empty() && !this->body.empty() && !this->topic.empty(); }

std::tuple<configs, ntfy_configs, custom_dns> parse_file(const std::filesystem::path& filepath_)
{
    std::ifstream file{ filepath_ };
    const auto payload = nlohmann::json::parse(file);
    return parse_payload(payload);
}

std::tuple<configs, ntfy_configs, custom_dns> parse_payload(std::string_view payload_)
{
    const auto payload = nlohmann::json::parse(payload_);
    return parse_payload(payload);
}

namespace
{

struct ip_push_visitor
{
    custom_dns& target;

    explicit ip_push_visitor(custom_dns& target_) : target{ target_ } {}

    void operator()(const std::monostate&) const { NSTL2_THROW_EXCEPTION("dns contains invalid IP address"); }

    void operator()(const net::ipv4_addr& ip_) const { target.push_back(ip_); }

    void operator()(const net::ipv6_addr& ip_) const { target.push_back(ip_); }
};
} // namespace

std::tuple<configs, ntfy_configs, custom_dns> parse_payload(const nlohmann::json& src_)
{
    NSTL2_THROW_EXCEPTION_IF(!src_.is_object(), "json expected to be object");
    configs items;
    ntfy_configs notifies;
    custom_dns servers;

    if (const auto ditr = src_.find("dns"); ditr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!ditr->is_array(), "dns expected to be array");
        const ip_push_visitor visitor{ servers };

        for (auto sitr = ditr->cbegin(); sitr != ditr->cend(); ++sitr)
        {
            NSTL2_THROW_EXCEPTION_IF(!sitr->is_string(), "dns items expected to be string");
            const auto ip_opt = net::parse_ip_address(sitr->get_ref<const std::string&>());
            std::visit(visitor, ip_opt);
        }
    }

    if (const auto iitr = src_.find("items"); iitr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!iitr->is_object(), "items expected to be object");
        items.reserve(iitr->size());
        for (auto itr = iitr->begin(); itr != iitr->end(); ++itr)
        {
            const auto helper = items.try_emplace(itr.key(), itr.value());
            NSTL2_THROW_EXCEPTION_IF(!helper.second, itr.key() << " duplicated");
            NSTL2_THROW_EXCEPTION_IF(!helper.first->second.valid(), itr.key() << " is not valid");
        }
    }

    if (const auto nitr = src_.find("notify"); nitr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!nitr->is_object(), "notify expected to be object");
        items.reserve(nitr->size());
        for (auto itr = nitr->begin(); itr != nitr->end(); ++itr)
        {
            const auto helper = notifies.try_emplace(itr.key(), itr.value());
            NSTL2_THROW_EXCEPTION_IF(!helper.second, itr.key() << " duplicated");
            NSTL2_THROW_EXCEPTION_IF(!helper.first->second.valid(), itr.key() << " is not valid");
        }
    }

    return std::make_tuple(std::move(items), std::move(notifies), std::move(servers));
}

namespace
{
struct ip_visitor
{
    const std::optional<std::uint32_t>& range;
    net::IpClass ip_class;

    // mo mask
    net::ip_range_gen operator()(const net::ipv4_addr& ip_) const
    {
        NSTL2_THROW_EXCEPTION_IF(ip_class != net::IpClass::Ipv4, "IPv6 expected on this path");
        const auto mask = range.value_or(net::ipv4_size * net::bits_in_byte);
        return net::ipv4_range{ ip_, mask };
    }
    net::ip_range_gen operator()(const net::ipv6_addr& ip_) const
    {
        NSTL2_THROW_EXCEPTION_IF(ip_class != net::IpClass::Ipv6, "IPv4 expected on this path");
        const auto mask = range.value_or(net::ipv6_size * net::bits_in_byte);
        return net::ipv6_range{ ip_, mask };
    }
};
} // namespace

net::ip_range_gen config::apply_mask(const net::ip_addr_gen& ip_) const
{
    return std::visit(ip_visitor{ .range = this->range, .ip_class = this->ip_class }, ip_);
}

namespace
{
struct range_visitor
{
    const notify_cfg* cfg;

    net::ip_range_gen operator()(const net::ipv4_addr& ip_) const
    {
        return net::ipv4_range{ ip_, cfg->range4.value_or(net::ipv4_range::maximum_mask_size) };
    }

    net::ip_range_gen operator()(const net::ipv6_addr& ip_) const
    {
        return net::ipv6_range{ ip_, cfg->range6.value_or(net::ipv6_range::maximum_mask_size) };
    }
};
} // namespace

void notify_cfg::apply(const std::vector<net::ip_addr_gen>& values_,
                       const std::function<void(const net::ip_range_gen& range_)>& func_) const
{
    NSTL2_THROW_EXCEPTION_IF(!func_, "function must be set");
    for (const auto& item : values_)
    {
        const auto ip_range = std::visit(range_visitor{ .cfg = this }, item);
        func_(ip_range);
    }
}

void notify_cfg::notify(const std::string& name_, const std::span<const net::ip_range_gen> from_,
                        const std::span<const net::ip_range_gen> to_) const
{
    const auto from_str = ranges_to_string(from_);
    const auto to_str = ranges_to_string(to_);
    auto message = boost::replace_all_copy(body, "{name}", name_);

    boost::replace_all(message, "{from}", from_str);
    boost::replace_all(message, "{to}", to_str);

    ntfy::ntfy target{ token };
    target.message(topic, title, message);
}

} // namespace nstl::ddns
