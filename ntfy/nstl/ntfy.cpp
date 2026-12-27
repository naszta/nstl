#include "ntfy.hpp"

#include <nstl/exception.hpp>
#include <nstl/range_print.hpp>
#include <nstl/string.hpp>
#include <nstl/scope_exit.hpp>

#include <nlohmann/json.hpp>

#include <format>
#include <iostream>

#include <cstdlib>

#define STD_NTFY_SERVER "https://ntfy.sh"
#define NTFY_TOKEN "NTFY_TOKEN"

namespace nstl::ntfy
{
std::string ntfy::get_token()
{
    if (const char* tokptr = std::getenv(NTFY_TOKEN); tokptr && tokptr[0] != '\0')
    {
        return std::string{ tokptr };
    }
    return std::string{};
}

#define CHECK_RETURN(expression)      \
    do                                \
    {                                 \
        if (!expression) [[unlikely]] \
        {                             \
            return true;              \
        }                             \
    } while (false)

bool msg_config::set_config(nlohmann::json& target_) const
{
    const auto locprio = prio.value_or(priority::Default);
    if (locprio != priority::Default)
    {
        target_["priority"] = static_cast<std::uint32_t>(locprio);
    }
    if (markdown.value_or(false))
    {
        target_["markdown"] = true;
    }
    if (tags.has_value() && !tags->empty())
    {
        auto loctags = nlohmann::json::array();
        for (const auto& tag : tags.value())
        {
            loctags.push_back(tag);
        }
        target_["tags"] = std::move(loctags);
    }
    if (icon.has_value())
    {
        target_["icon"] = icon.value();
    }
    if (click.has_value())
    {
        target_["click"] = click.value();
    }
    return true;
}

void msg_config::clear()
{
    prio.reset();
    markdown.reset();
    tags.reset();
    icon.reset();
    click.reset();
}

void msg_config::load(const nlohmann::json& /*json_*/) { this->clear(); }

ntfy::ntfy(std::optional<std::string> token_, std::optional<std::string> url_)
    : _url{ std::move(url_).value_or(std::string{ STD_NTFY_SERVER }) },
      _token{ std::move(token_).value_or(get_token()) }
{
    _client.minimumBandwidth(std::chrono::seconds::zero(), 0);
}

ntfy::~ntfy() = default;

std::optional<std::string> ntfy::message(const std::string_view topic_, const std::string_view message_,
                                         const observer_ptr<const msg_config> cfg_)
{
    return this->message(topic_, std::string_view{}, message_, std::string_view{}, cfg_);
}

std::string ntfy::create_payload(const std::string_view topic_, const std::string_view title_,
                                 const std::string_view message_, const std::string_view uuid_,
                                 const observer_ptr<const msg_config> cfg_) const
{
    NSTL2_THROW_EXCEPTION_IF(topic_.empty(), "Topic must not be empty");

    auto target = nlohmann::json::object();
    target["topic"] = std::string{ topic_.data(), topic_.size() };

    if (cfg_)
    {
        NSTL2_THROW_EXCEPTION_IF(!cfg_->set_config(target), "config cannot be set");
    }

    if (!title_.empty())
    {
        target["title"] = std::string{ title_.data(), title_.size() };
    }
    if (!message_.empty())
    {
        target["message"] = std::string{ message_.data(), message_.size() };
    }
    if (!uuid_.empty())
    {
        target["sequence_id"] = std::string{ uuid_.data(), uuid_.size() };
    }

    return target.dump();
}

std::optional<std::string> ntfy::message(const std::string_view topic_, const std::string_view title_,
                                         const std::string_view message_, const observer_ptr<const msg_config> cfg_)
{
    return this->message(topic_, title_, message_, std::string_view{}, cfg_);
}

std::optional<std::string> ntfy::message(const std::string_view topic_, const std::string_view title_,
                                         const std::string_view message_, const std::string_view uuid_,
                                         const observer_ptr<const msg_config> cfg_)
{
    _client.reset();
    _client.reset_hdrs();

    const auto jsstr = this->create_payload(topic_, title_, message_, uuid_, cfg_);

    if (!_token.empty())
    {
        const auto authstr = std::format("Authorization: Bearer {}", _token);
        NSTL2_THROW_EXCEPTION_IF(!_client.add_header(authstr.c_str()), "header cannot be set");
    }

    const auto [res, text] = _client.post(_url.c_str(), jsstr);

    std::optional<std::string> result;
    if (http::is_http_success(res))
    {
        const auto jsmsg = nlohmann::json::parse(text);
        if (const auto iditr = jsmsg.find("id"); iditr != jsmsg.end()) [[likely]]
        {
            NSTL2_THROW_EXCEPTION_IF(!iditr->is_string(), "id missing from json response");
            result.emplace(iditr->get<nlohmann::json::string_t>());
        }
    }

    return result;
}

namespace
{
bool process_message(const nlohmann::json& json_, const msg_config& config_, const message_cb& msg_cb_)
{
    std::string_view id, topic, message, title;

    if (const auto iditr = json_.find("id"); iditr != json_.end())
    {
        CHECK_RETURN(iditr->is_string());
        id = iditr->get_ref<const nlohmann::json::string_t&>();
    }
    if (const auto iditr = json_.find("sequence_id"); iditr != json_.end())
    {
        CHECK_RETURN(iditr->is_string());
        id = iditr->get_ref<const nlohmann::json::string_t&>();
    }
    if (const auto topitr = json_.find("topic"); topitr != json_.end())
    {
        CHECK_RETURN(topitr->is_string());
        topic = topitr->get_ref<const nlohmann::json::string_t&>();
    }
    if (const auto msgitr = json_.find("message"); msgitr != json_.end())
    {
        CHECK_RETURN(msgitr->is_string());
        message = msgitr->get_ref<const nlohmann::json::string_t&>();
    }
    if (const auto tititr = json_.find("title"); tititr != json_.end())
    {
        CHECK_RETURN(tititr->is_string());
        title = tititr->get_ref<const nlohmann::json::string_t&>();
    }
    return msg_cb_(id, topic, title, message, config_);
}

// upper bound of one buffered (not yet newline terminated) event
constexpr size_t max_line_size = 1024 * 1024;

std::string_view parse_event(const nlohmann::json& json_)
{
    if (const auto evitr = json_.find("event"); evitr != json_.end() && evitr->is_string())
    {
        return evitr->get_ref<const nlohmann::json::string_t&>();
    }
    return std::string_view{};
}
} // namespace

bool ntfy::subscribe(const std::string_view topic_, const message_cb& msg_cb_, const duration timeout_,
                     const duration conn_timeout_, const bool verify_)
{
    NSTL2_THROW_EXCEPTION_IF(topic_.empty(), "Topic must not be empty");
    NSTL2_THROW_EXCEPTION_IF(!msg_cb_, "Callback must be set");
    _client.reset();
    _client.reset_hdrs();

    NSTL2_THROW_EXCEPTION_IF(!_client.add_header("Accept: application/json, text/event-stream"),
                             "header cannot be set");

    if (!_token.empty())
    {
        const auto authstr = std::format("Authorization: Bearer {}", _token);
        NSTL2_THROW_EXCEPTION_IF(!_client.add_header(authstr.c_str()), "header cannot be set");
    }

    const auto realurl = std::format("{}/{}/json", _url, topic_);

    msg_config config;
    const auto cleanup = on_scope_exit([this]() { _ready = false; });

    // returns true when the subscriber asked to stop
    const auto handle_line = [&](const std::string_view line_) -> bool
    {
        const auto rawmsg = trim_view(line_);
        if (rawmsg.empty())
        {
            return false;
        }

        const auto jsmsg = nlohmann::json::parse(rawmsg);
        const auto event = parse_event(jsmsg);
        if (event == "open")
        {
            _ready = true;
        }
        else if (event == "message")
        {
            config.load(jsmsg);
            return process_message(jsmsg, config, msg_cb_);
        }
        return false;
    };

    std::string pending;
    const auto [res, _] =
        _client.get(realurl.c_str(), timeout_, conn_timeout_, verify_,
                    [&](const std::string_view msg_) -> size_t
                    {
                        pending.append(msg_);
                        size_t start = 0;
                        for (auto nl = pending.find('\n'); nl != std::string::npos; nl = pending.find('\n', start))
                        {
                            const std::string_view line{ pending.data() + start, nl - start };
                            start = nl + 1;
                            if (handle_line(line))
                            {
                                return 0; // stop the transfer
                            }
                        }
                        pending.erase(0, start);
                        NSTL2_THROW_EXCEPTION_IF(max_line_size < pending.size(),
                                                 "ntfy event exceeds " << max_line_size << " bytes");
                        return msg_.size();
                    });

    return http::is_http_success(res) || res == http::Client::timeout_response_code;
}
} // namespace nstl::ntfy
