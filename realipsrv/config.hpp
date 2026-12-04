#ifndef _NSTL_REALIP_CONFIG
#define _NSTL_REALIP_CONFIG 1

#include <nstl/ip_class.hpp>

#include <nlohmann/json_fwd.hpp>

#include <filesystem>
#include <string_view>
#include <cstdint>

namespace nstl::realip
{
struct config
{
    std::uint16_t port{ 0 };
    nstl::net::IpClass listen{ nstl::net::IpClass::Ipv4 };
};

config parse_from(const nlohmann::json& src_);
config parse_payload(std::string_view payload_);
config parse_file(const std::filesystem::path& path_);

nstl::net::IpClass parse_ip_family(std::string_view view_);
} // namespace nstl::realip

#endif
