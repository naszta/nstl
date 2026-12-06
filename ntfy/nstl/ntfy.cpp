#include "ntfy.hpp"

#include <nstl/exception.hpp>
#include <nstl/string.hpp>

#include <nlohmann/json.hpp>

#include <format>
#include <iostream>

#include <cstdlib>

#define STD_NTFY_SERVER "https://ntfy.sh"
#define NTFY_TOKEN "NTFY_TOKEN"

namespace nstl::ntfy
{
namespace
{
std::string get_token()
{
    if (const char* tokptr = std::getenv(NTFY_TOKEN); tokptr && tokptr[0] != '\0')
    {
        return std::string{ tokptr };
    }
    return std::string{};
}
} // namespace

#define CHECK_RETURN(expression)      \
    do                                \
    {                                 \
        if (!expression) [[unlikely]] \
        {                             \
            return false;             \
        }                             \
    } while (false)

namespace
{
bool add_link(const std::optional<std::string>& url_, const std::string_view name_, nstl::http::Client& client_)
{
    if (!url_ || url_->empty())
    {
        return true;
    }
    NSTL2_THROW_EXCEPTION_IF(!url::is_valid_url(url_.value()), url_.value() << " is not valid URL");
    const auto linkstr = std::format("{}: {}", name_, url_.value());
    CHECK_RETURN(client_.add_header(linkstr.c_str()));
    return true;
}
} // namespace

bool msg_config::set_headers(nstl::http::Client& client_) const
{
    if (prio)
    {
        const auto priostr = std::format("Priority: {}", static_cast<std::underlying_type_t<priority>>(prio.value()));
        CHECK_RETURN(client_.add_header(priostr.c_str()));
    }
    if (markdown.value_or(false))
    {
        CHECK_RETURN(client_.add_header("Markdown: yes"));
    }
    if (tags.has_value() && !tags->empty())
    {
        std::ostringstream oss;
        oss << "Tags: ";
        auto citr = tags->cbegin();
        client_.url_encode(oss, *citr);
        while (++citr != tags->cend())
        {
            oss << ',';
            client_.url_encode(oss, *citr);
        }
        const auto strtags = oss.str();
        CHECK_RETURN(client_.add_header(strtags.c_str()));
    }

    CHECK_RETURN(add_link(icon, "Icon", client_));
    CHECK_RETURN(add_link(click, "Click", client_));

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

ntfy::ntfy() : ntfy{ STD_NTFY_SERVER, get_token() } {}

ntfy::ntfy(std::string token_) : ntfy{ STD_NTFY_SERVER, std::move(token_) } {}

ntfy::ntfy(std::string url_, std::string token_) : _url{ std::move(url_) }, _token{ std::move(token_) }
{
    _client.minimumBandwidth(std::chrono::seconds::zero(), 0);
}

ntfy::~ntfy() = default;

std::optional<std::string> ntfy::message(const std::string_view topic_, const std::string_view message_,
                                         const observer_ptr<const msg_config> cfg_)
{
    return this->message(topic_, std::string_view{}, message_, cfg_);
}

std::optional<std::string> ntfy::message(const std::string_view topic_, const std::string_view title_,
                                         const std::string_view message_, const observer_ptr<const msg_config> cfg_)
{
    NSTL2_THROW_EXCEPTION_IF(topic_.empty(), "Topic must not be empty");
    _client.reset();
    _client.reset_hdrs();

    if (cfg_)
    {
        NSTL2_THROW_EXCEPTION_IF(!cfg_->set_headers(_client), "header cannot be set");
    }

    if (!_token.empty())
    {
        const auto authstr = std::format("Authorization: Bearer {}", _token);
        NSTL2_THROW_EXCEPTION_IF(!_client.add_header(authstr.c_str()), "header cannot be set");
    }
    if (!title_.empty())
    {
        const auto titlestr = std::format("Title: {}", title_);
        NSTL2_THROW_EXCEPTION_IF(!_client.add_header(titlestr.c_str()), "header cannot be set");
    }
    const auto realurl = std::format("{}/{}", _url, topic_);

    const auto [res, text] = _client.post(realurl.c_str(), message_);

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

    const auto [res, _] = _client.get(realurl.c_str(), timeout_, conn_timeout_, verify_,
                                      [&](const std::string_view msg_) -> size_t
                                      {
                                          const auto rawmsg = trim_view(msg_);
                                          if (rawmsg.empty())
                                          {
                                              return msg_.size();
                                          }

                                          const auto jsmsg = nlohmann::json::parse(rawmsg);
                                          const auto event = parse_event(jsmsg);
                                          if (event == "open")
                                          {
                                              _ready = true;
                                              return msg_.size();
                                          }
                                          else if (event == "message")
                                          {
                                              config.load(jsmsg);
                                              if (process_message(jsmsg, config, msg_cb_))
                                              {
                                                  return 0;
                                              }
                                          }
                                          return msg_.size();
                                      });

    _ready = false;
    return http::is_http_success(res) || res == http::Client::timeout_response_code;
}
} // namespace nstl::ntfy
