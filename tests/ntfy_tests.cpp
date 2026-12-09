#include <gtest/gtest.h>

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

#include <nstl/dns_tools.hpp>
#include <nstl/env_var_raii.hpp>
#include <nstl/ntfy.hpp>
#include <nstl/version.hpp>

#include <atomic>
#include <format>
#include <memory>
#include <thread>

namespace
{
class value_checker
{
    std::string _uuid;
    mutable std::atomic_bool _success{ false };

public:
    explicit value_checker(std::string uuid_) : _uuid{ std::move(uuid_) } {}

    bool received_value(const std::string_view title_) const
    {
        if (title_.ends_with(_uuid))
        {
            _success.store(true);
            return true;
        }
        return false;
    }

    bool success() const { return _success; }
};

std::string get_uuid()
{
    boost::uuids::random_generator gen;
    const auto id = gen();
    return boost::uuids::to_string(id);
}

} // namespace

TEST(Ntfy, Test)
{
    auto token = nstl::ntfy::ntfy::get_token();
    if (token.empty())
    {
        GTEST_SKIP();
    }

    const auto uuid = get_uuid();
    constexpr const std::string_view topic{ "nasztadev" };
    const auto collector = std::make_shared<value_checker>(uuid);
    const auto reader = std::make_shared<nstl::ntfy::ntfy>(std::move(token));
    std::thread listener{ [collector, reader, topic]()
                          {
                              reader->subscribe(
                                  topic,
                                  [collector, topic](const std::string_view id_,
                                                     const std::string_view topic_,
                                                     const std::string_view /*title_*/,
                                                     const std::string_view /*message*/,
                                                     const nstl::ntfy::msg_config&)
                                  {
                                      if (topic_ == topic)
                                      {
                                          return collector->received_value(id_);
                                      }
                                      return false;
                                  },
                                  std::chrono::seconds{ 60 });
                          } };

    while (!reader->is_ready())
    {
        std::this_thread::yield();
    }

    std::optional<nstl::ntfy::ntfy> client;
    client.emplace();
    const auto host = nstl::net::hostname();
    const auto environment = nstl::get_env_var("NSTL_ENVIRONMENT", "Local unittest");
    const auto github_pr = nstl::get_env_var("GITHUB_PR_NUMBER");
    const auto message = std::format("Version: {} {} {} {}", nstl::version(), host, uuid, environment);
    const auto title = github_pr.empty() ? std::string{ "nstl unitest" } : std::format("nstl unitest: PR {}", github_pr);

    auto msgid = client->message(topic, title, message, uuid);
    ASSERT_TRUE(msgid.has_value());
    client.reset();
    listener.join();

    EXPECT_TRUE(collector->success());
}
