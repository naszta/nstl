#include "firewall.hpp"
#include "config.hpp"

#include <nstl/logging.hpp>

#ifdef __linux__
#include <nftables/libnftables.h>
#endif

#include <format>

namespace nstl::ddns
{
namespace
{
std::string create_flush(const std::string& name_, const std::string& table_)
{
    return std::format("flush set {} {}", table_, name_);
}

std::ostream& create_element(std::ostream& os_, const std::string& name_, const std::string& table_,
                           const std::span<const net::ip_range_gen> ip_ranges_)
{
    if (ip_ranges_.empty()) [[unlikely]]
    {
        return os_;
    }

    os_ << "add element " << table_ << ' ' << name_ << " { ";
    ranges_to_stream(os_, ip_ranges_);
    os_ << " }";

    return os_;
}

std::string create_element(const std::string& name_, const std::string& table_,
                           std::span<const net::ip_range_gen> ip_ranges_)
{
    std::ostringstream ip_command;
    create_element(ip_command, name_, table_, ip_ranges_);
    return ip_command.str();
}
} // namespace


std::ostream& ranges_to_stream(std::ostream& os_, const std::span<const net::ip_range_gen> ip_ranges_)
{
    if (ip_ranges_.empty())
    {
        return os_;
    }

    auto itr = ip_ranges_.begin();
    net::gen_to_stream(os_, *itr, true);
    while (++itr != ip_ranges_.end())
    {
        os_ << ", ";
        net::gen_to_stream(os_, *itr, true);
    }
    return os_;
}

std::string ranges_to_string(std::span<const net::ip_range_gen> ip_ranges_)
{
    std::ostringstream oss;
    ranges_to_stream(oss, ip_ranges_);
    return oss.str();
}

firewall_base::firewall_base() = default;
firewall_base::~firewall_base() = default;

#ifdef __linux__
firewall::firewall() : _ptr{ ::nft_ctx_new(0) } {}

firewall::~firewall()
{
    if (_ptr)
    {
        nft_ctx_free(_ptr);
        _ptr = nullptr;
    }
}

bool firewall::nft_execute(const char* command_)
{
    if (!command_ || command_[0] == '\0') [[unlikely]]
    {
        return false;
    }
    if (0 <= ::nft_run_cmd_from_buffer(_ptr, command_))
    {
        NSTL_INFO("nft executed: " << command_);
        return true;
    }
    else
    {
        NSTL_ERROR("nft execution failed: " << command_);
        return false;
    }
}

bool firewall::execute(const std::string& name_, const std::string& table_,
                       std::span<const net::ip_range_gen> ip_ranges_)
{
    const auto flush = create_flush(name_, table_);
    if (!this->nft_execute(flush.c_str()))
    {
        return false;
    }
    if (ip_ranges_.empty())
    {
        return true;
    }
    const auto element = create_element(name_, table_, ip_ranges_);
    return this->nft_execute(element.c_str());
}

bool firewall::valid() const { return !!_ptr; }
#endif

firewall_file::firewall_file(const std::filesystem::path& tgt_)
    : _file{ tgt_, std::ios_base::out | std::ios_base::binary | std::ios_base::app }
{
}

firewall_file::~firewall_file() = default;

bool firewall_file::execute(const std::string& name_, const std::string& table_,
                            const std::span<const net::ip_range_gen> ip_ranges_)
{
    const auto flush = create_flush(name_, table_);
    _file << flush << '\n';
    if (ip_ranges_.empty()) [[unlikely]]
    {
        return false;
    }
    create_element(_file, name_, table_, ip_ranges_) << '\n';
    return _file.good();
}

bool firewall_file::valid() const { return _file.good(); }

firewall_logonly::firewall_logonly() = default;
firewall_logonly::~firewall_logonly() = default;

bool firewall_logonly::execute(const std::string& name_, const std::string& table_,
                               const std::span<const net::ip_range_gen> ip_ranges_)
{
    const auto log_idx = ++_idx;
    const auto flush = create_flush(name_, table_);
    NSTL_INFO(log_idx << ": nft executed: " << flush);
    if (!ip_ranges_.empty())
    {
        const auto element = create_element(name_, table_, ip_ranges_);
        NSTL_INFO(log_idx << ": nft executed: " << element);
    }
    return true;
}

bool firewall_logonly::valid() const { return true; }

} // namespace nstl::ddns
