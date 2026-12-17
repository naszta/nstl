#pragma once

#include <nstl/ip_tools.hpp>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <span>

extern "C"
{
    struct nft_ctx;
}

namespace nstl::ddns
{
std::ostream& ranges_to_stream(std::ostream& os_, std::span<const net::ip_range_gen> ip_ranges_);
std::string ranges_to_string(std::span<const net::ip_range_gen> ip_ranges_);

struct config;

class firewall_base
{
public:
    firewall_base();
    virtual ~firewall_base();
    firewall_base(const firewall_base&) = delete;
    firewall_base& operator=(const firewall_base&) = delete;

    virtual bool execute(const std::string& name_, const std::string& table_,
                         std::span<const net::ip_range_gen> ip_ranges_) = 0;
    virtual bool valid() const = 0;
};

class firewall_file : public firewall_base
{
    std::ofstream _file;

public:
    explicit firewall_file(const std::filesystem::path& tgt_);
    ~firewall_file() override;

    bool execute(const std::string& name_, const std::string& table_,
                 std::span<const net::ip_range_gen> ip_ranges_) override;
    bool valid() const override;
};

class firewall_logonly : public firewall_base
{
    std::atomic_uint64_t _idx{ 0 };

public:
    firewall_logonly();
    ~firewall_logonly() override;

    bool execute(const std::string& name_, const std::string& table_,
                 std::span<const net::ip_range_gen> ip_ranges_) override;
    bool valid() const override;
};

#ifdef __linux__
class firewall : public firewall_base
{
    nft_ctx* _ptr{ nullptr };

    bool nft_execute(const char* command_);

public:
    firewall();
    ~firewall() override;

    bool execute(const std::string& name_, const std::string& table_,
                 std::span<const net::ip_range_gen> ip_ranges_) override;
    bool valid() const override;
};
#else
using firewall = firewall_logonly;
#endif

} // namespace nstl::ddns
