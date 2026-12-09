#include "config.hpp"

#include <nstl/exception.hpp>

#include <nlohmann/json.hpp>

#include <fstream>
#include <limits>

namespace nstl::realip
{

std::shared_ptr<config> parse_from(const nlohmann::json& src_)
{
    auto retval = std::make_shared<config>();
    if (const auto pitr = src_.find("port"); pitr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!pitr->is_number_unsigned(), "port expected to be unsigned short");
        const auto port_val = pitr->get<nlohmann::json::number_unsigned_t>();
        NSTL2_THROW_EXCEPTION_IF(std::numeric_limits<std::uint16_t>::max() < port_val,
                                 port_val << " is to big to be a port");
        retval->port = static_cast<std::uint16_t>(port_val);
    }
    else
    {
        NSTL2_THROW_EXCEPTION("port is mandatory");
    }

    if (const auto sitr = src_.find("listen"); sitr != src_.end())
    {
        if (sitr->is_string())
        {
            const auto& view = sitr->get_ref<const nlohmann::json::string_t&>();
            retval->listen = parse_ip_family(view);
        }
        else if (sitr->is_number_unsigned())
        {
            const auto listen_val = sitr->get<nlohmann::json::number_unsigned_t>();
            switch (listen_val)
            {
            case 4:
                retval->listen = net::IpClass::Ipv4;
                break;
            case 6:
                retval->listen = net::IpClass::Ipv6;
                break;
            default:
                NSTL2_THROW_EXCEPTION("IPv" << listen_val << " is not a valid listen protocol");
            }
        }
        else
        {
            NSTL2_THROW_EXCEPTION("listen is string or integer");
        }
    }

    if (const auto litr = src_.find("log_period"); litr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!litr->is_number_integer(), "log_period expected to be unsigned integer");
        retval->log_period = std::chrono::milliseconds{ litr->get<nlohmann::json::number_integer_t>() };
        NSTL2_THROW_EXCEPTION_IF(retval->log_period <= std::chrono::milliseconds::zero(), "Log period must be positive duration");
    }

    if (const auto ditr = src_.find("data"); ditr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!ditr->is_string(), "data expected to be string");
        retval->data = ditr->get<nlohmann::json::string_t>();
    }

    if (const auto titr = src_.find("ticks"); titr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!titr->is_number_integer(), "ticks expected to be unsigned integer");
        retval->ticks = titr->get<nlohmann::json::number_integer_t>();
        NSTL2_THROW_EXCEPTION_IF(retval->ticks < 0, "ticks must be non negative duration");
    }

    if (const auto titr = src_.find("tick_period"); titr != src_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!titr->is_number_integer(), "tick_period expected to be unsigned integer");
        retval->tick_period = std::chrono::milliseconds{ titr->get<nlohmann::json::number_integer_t>() };
        NSTL2_THROW_EXCEPTION_IF(retval->tick_period < std::chrono::milliseconds::zero(),
                                 "tick period must be non negative duration");
    }

    return retval;
}

std::shared_ptr<config> parse_payload(const std::string_view payload_)
{
    const auto jsval = nlohmann::json::parse(payload_);
    return parse_from(jsval);
}

std::shared_ptr<config> parse_file(const std::filesystem::path& path_)
{
    std::ifstream file{ path_ };
    const auto jsval = nlohmann::json::parse(file);
    return parse_from(jsval);
}

net::IpClass parse_ip_family(const std::string_view view_)
{
    if (view_ == "4")
    {
        return net::IpClass::Ipv4;
    }
    if (view_ == "6")
    {
        return net::IpClass::Ipv6;
    }
    if (view_ == "all")
    {
        return net::IpClass::IpvAll;
    }
    NSTL2_THROW_EXCEPTION(view_ << " is not valid IP family");
}
} // namespace nstl::realip
