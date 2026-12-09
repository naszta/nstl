#ifndef _NSTL_REALIP_CONFIG
#define _NSTL_REALIP_CONFIG 1

#include <nstl/ip_class.hpp>

#include <nlohmann/json_fwd.hpp>

#include <chrono>
#include <filesystem>
#include <memory>
#include <string_view>
#include <string>
#include <cstdint>

namespace nstl::realip
{
struct config
{
    std::uint16_t port{ 0 };
    nstl::net::IpClass listen{ nstl::net::IpClass::Ipv4 };
    std::chrono::milliseconds log_period{ std::chrono::hours{1} };
    std::string data;
    std::int64_t ticks{0};
    std::chrono::milliseconds tick_period{ std::chrono::milliseconds::zero() };
};

std::shared_ptr<config> parse_from(const nlohmann::json& src_);
std::shared_ptr<config> parse_payload(std::string_view payload_);
std::shared_ptr<config> parse_file(const std::filesystem::path& path_);

nstl::net::IpClass parse_ip_family(std::string_view view_);
} // namespace nstl::realip

#endif
