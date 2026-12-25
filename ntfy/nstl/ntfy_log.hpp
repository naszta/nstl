#ifndef _NSTL_NTFY_LOG
#define _NSTL_NTFY_LOG 1

#include <nstl/notifier.hpp>
#include <nstl/ntfy.hpp>

#include <nlohmann/json_fwd.hpp>

#include <optional>
#include <string>

namespace nstl::ntfy
{
priority from_log_level(log::level::values level);

class ntfy_log : public one_thread_notifier
{
    std::optional<ntfy> _client;
    std::string _topic;
    std::string _title;

    void safe_event(log::level::values level, std::string_view line) noexcept override;

public:
    ntfy_log(std::string topic_, std::string title_, log::level::values level_ = log::level::values::Warning);
    ntfy_log(std::string topic_, std::string title_, std::string token_,
             log::level::values level_ = log::level::values::Warning);
    explicit ntfy_log(const nlohmann::json& config_);
    ~ntfy_log() override;
};
} // namespace nstl::ntfy

#endif
