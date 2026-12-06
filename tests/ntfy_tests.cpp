#include <gtest/gtest.h>

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

#include <nstl/dns_tools.hpp>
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
} // namespace

TEST(Ntfy, Test)
{
    const auto uuid = boost::uuids::to_string(boost::uuids::random_generator{}());
    constexpr const std::string_view topic{ "nasztadev" };
    const auto collector = std::make_shared<value_checker>(uuid);
    const auto reader = std::make_shared<nstl::ntfy::ntfy>();
    std::thread listener{ [collector, reader, topic]()
                          {
                              reader->subscribe(
                                  topic,
                                  [collector, topic](std::string_view /*id*/, const std::string_view topic_,
                                                     const std::string_view title_, std::string_view /*message*/,
                                                     const nstl::ntfy::msg_config&)
                                  {
                                      if (topic_ == topic)
                                      {
                                          return collector->received_value(title_);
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
    const auto title = std::format("test id: {}", uuid);
    const auto host = nstl::net::hostname();
    const auto fqdn = nstl::net::canonical_name(host);

    const auto message = std::format("Version: {} on {} ({})", nstl::version(), host, fqdn.value_or(host));
    auto msgid = client->message(topic, title, message);
    ASSERT_TRUE(msgid.has_value());
    client.reset();
    listener.join();

    EXPECT_TRUE(collector->success());
}
