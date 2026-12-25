#include "ntfy_log.hpp"

#include <nstl/exception.hpp>
#include <nstl/logging.hpp>

#include <nlohmann/json.hpp>

#include <iostream>

namespace nstl::ntfy
{
priority from_log_level(const log::level::values level)
{
    switch (level)
    {
    case log::level::Debug:
        return priority::Low;
    case log::level::Info:
    case log::level::Warning:
        return priority::Default;
    case log::level::Error:
        return priority::High;
    case log::level::Terminate:
        return priority::Urgent;
    default:
        NSTL2_THROW_EXCEPTION("unknown log level");
    }
}

void ntfy_log::safe_event(const log::level::values level, const std::string_view line) noexcept
{
    msg_config config;
    config.prio.emplace(from_log_level(level));

    try
    {
        if (const auto mid = _client->message(_topic, _title, line, make_observer(&config)))
        {
            NSTL_DEBUG("event sent: " << mid.value());
        }
        else
        {
            std::cerr << "notification failed to send (" << log::level::name(level) << "): " << line << std::endl;
        }
    }
    catch (const std::exception& exc_)
    {
        std::cerr << "exception on notification: " << exc_.what() << std::endl;
    }
}

ntfy_log::ntfy_log(std::string topic_, std::string title_, const log::level::values level_)
    : ntfy_log{ std::move(topic_), std::move(title_), std::string{}, level_ }
{
}

ntfy_log::ntfy_log(std::string topic_, std::string title_, std::string token_, const log::level::values level_)
    : one_thread_notifier{ level_ },
      _client{ token_.empty() ? std::optional<std::string>{} : std::optional<std::string>{ std::move(token_) } },
      _topic{ std::move(topic_) }, _title{ std::move(title_) }
{
}

namespace
{
std::string get_string(const nlohmann::json& config_, const std::string_view name_)
{
    const auto valitr = config_.find(name_);
    NSTL2_THROW_EXCEPTION_IF(valitr == config_.end(), name_ << " does not exist in config");
    NSTL2_THROW_EXCEPTION_IF(!valitr->is_string(), name_ << " is not string");
    return valitr->get<nlohmann::json::string_t>();
}

std::optional<std::string> get_string_opt(const nlohmann::json& config_, const std::string_view name_)
{
    if (const auto valitr = config_.find(name_); valitr != config_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!valitr->is_string(), name_ << " is not string");
        return valitr->get<nlohmann::json::string_t>();
    }
    return std::nullopt;
}

std::string_view get_view(const nlohmann::json& config_, const std::string_view name_)
{
    if (const auto valitr = config_.find(name_); valitr != config_.end())
    {
        NSTL2_THROW_EXCEPTION_IF(!valitr->is_string(), name_ << " is not string");
        return valitr->get_ref<const nlohmann::json::string_t&>();
    }
    return std::string_view{};
}
} // namespace

ntfy_log::ntfy_log(const nlohmann::json& config_) : one_thread_notifier{ log::level::values::Warning, std::defer_lock }
{
    NSTL2_THROW_EXCEPTION_IF(!config_.is_object(), "config expected to be object");
    _topic = get_string(config_, "topic");
    _title = get_string(config_, "title");

    if (const auto level_view = get_view(config_, "threshold"); !level_view.empty())
    {
        _level = log::level::parseLevel(level_view);
    }
    _client.emplace(get_string_opt(config_, "token"), get_string_opt(config_, "url"));
    NSTL2_THROW_EXCEPTION_IF(!this->start(), "Starting notifier failed");
}

ntfy_log::~ntfy_log()
{
    // kill the thread before the client
    this->stop();
}
} // namespace nstl::ntfy
