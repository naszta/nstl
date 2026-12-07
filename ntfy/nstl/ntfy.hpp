#ifndef _NSTL_NTFY
#define _NSTL_NTFY 1

#include <nstl/http_client.hpp>
#include <nstl/memory.hpp>

#include <nlohmann/json_fwd.hpp>

#include <atomic>
#include <cstdint>
#include <chrono>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace nstl::ntfy
{
enum class priority : std::uint32_t
{
    Urgent = 5,
    High = 4,
    Default = 3,
    Low = 2,
    Min = 1,
};

struct msg_config
{
    std::optional<priority> prio;
    std::optional<bool> markdown;
    std::optional<std::vector<std::string>> tags;
    std::optional<std::string> icon;
    std::optional<std::string> click;

    bool set_config(nlohmann::json& target_) const;
    void clear();
    void load(const nlohmann::json& json_);
};

using message_cb = std::function<bool(std::string_view id_, std::string_view topic_, std::string_view title_,
                                      std::string_view message_, const msg_config& cfg_)>;

class ntfy
{
    nstl::http::Client _client;
    std::string _url;
    std::string _token;
    std::atomic_bool _ready{ false };

public:
    using duration = nstl::http::Client::duration;
    static constexpr duration default_timeout{ nstl::http::Client::default_timeout };

    // get token from environment variable
    static std::string get_token();

    explicit ntfy(std::optional<std::string> token_ = std::nullopt, std::optional<std::string> url_ = std::nullopt);
    ~ntfy();

    ntfy(const ntfy&) = delete;
    ntfy& operator=(const ntfy&) = delete;

    std::optional<std::string> message(std::string_view topic_, std::string_view message_,
                                       observer_ptr<const msg_config> cfg_ = nullptr);
    std::optional<std::string> message(std::string_view topic_, std::string_view title_, std::string_view message_,
                                       observer_ptr<const msg_config> cfg_ = nullptr);
    std::optional<std::string> message(std::string_view topic_, std::string_view title_, std::string_view message_, std::string_view uuid_,
                                       observer_ptr<const msg_config> cfg_ = nullptr);

    std::string create_payload(std::string_view topic_, std::string_view title_, std::string_view message_,
                               std::string_view uuid_, observer_ptr<const msg_config> cfg_) const;

    bool subscribe(std::string_view topic_, const message_cb& msg_cb_, duration timeout_ = duration::max(),
                   duration conn_timeout_ = default_timeout, bool verify_ = true);

    bool is_ready() const { return _ready.load(std::memory_order::relaxed); }
};
} // namespace nstl::ntfy

#endif
