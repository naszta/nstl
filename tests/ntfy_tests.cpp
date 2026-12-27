#include <gtest/gtest.h>

#include <boost/uuid/uuid.hpp>
#include <boost/uuid/uuid_generators.hpp>
#include <boost/uuid/uuid_io.hpp>

#include <nstl/dns_tools.hpp>
#include <nstl/env_var_raii.hpp>
#include <nstl/ntfy.hpp>
#include <nstl/temp_dir.hpp>
#include <nstl/version.hpp>

#include <atomic>
#include <filesystem>
#include <fstream>
#include <format>
#include <memory>
#include <thread>
#include <vector>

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

namespace
{
// serves a canned ntfy JSON stream through curl's file:// protocol: no network needed
class stream_fixture
{
    nstl::temp_dir _dir;

public:
    static constexpr std::string_view topic{ "topic" };

    explicit stream_fixture(const std::string_view content_)
    {
        std::filesystem::create_directories(_dir.path() / topic);
        std::ofstream file{ _dir.path() / topic / "json", std::ios_base::binary };
        file << content_;
    }

    std::string url() const
    {
        const auto path = _dir.path().generic_string();
        return path.starts_with('/') ? "file://" + path : "file:///" + path;
    }
};

std::string message_line(const std::string_view id_, const std::string_view message_)
{
    return std::format(R"({{"id":"{}","event":"message","topic":"topic","message":"{}"}})", id_, message_) + "\n";
}

struct received
{
    std::string id;
    size_t message_size{ 0 };
};
} // namespace

TEST(NtfyStream, BatchedAndSplitEvents)
{
    // several events per curl chunk, and one event (100 kB) split across many chunks
    const std::string big(100 * 1024, 'x');
    const auto content = std::string{ R"({"event":"open","topic":"topic"})" "\n" R"({"event":"keepalive"})" "\n" } +
                         message_line("a", "first") + message_line("b", big) + "\n" + message_line("c", "last");
    const stream_fixture fixture{ content };

    std::vector<received> got;
    nstl::ntfy::ntfy reader{ std::string{}, fixture.url() };
    EXPECT_NO_THROW(reader.subscribe(
        stream_fixture::topic,
        [&got](const std::string_view id_, std::string_view, std::string_view, const std::string_view message_,
               const nstl::ntfy::msg_config&)
        {
            got.push_back({ std::string{ id_ }, message_.size() });
            return false;
        },
        std::chrono::seconds{ 5 }));

    ASSERT_EQ(got.size(), 3u);
    EXPECT_EQ(got[0].id, "a");
    EXPECT_EQ(got[1].id, "b");
    EXPECT_EQ(got[1].message_size, big.size());
    EXPECT_EQ(got[2].id, "c");
}

TEST(NtfyStream, CallbackStopsTransfer)
{
    const stream_fixture fixture{ message_line("a", "1") + message_line("b", "2") + message_line("c", "3") };

    std::vector<std::string> got;
    nstl::ntfy::ntfy reader{ std::string{}, fixture.url() };
    reader.subscribe(
        stream_fixture::topic,
        [&got](const std::string_view id_, std::string_view, std::string_view, std::string_view,
               const nstl::ntfy::msg_config&)
        {
            got.emplace_back(id_);
            return got.size() == 2;
        },
        std::chrono::seconds{ 5 });

    EXPECT_EQ(got, (std::vector<std::string>{ "a", "b" }));
}

TEST(NtfyStream, MalformedEventThrowsInsteadOfCrashing)
{
    const stream_fixture fixture{ message_line("a", "1") + "{not json\n" + message_line("b", "2") };

    std::vector<std::string> got;
    nstl::ntfy::ntfy reader{ std::string{}, fixture.url() };
    EXPECT_THROW(reader.subscribe(
                     stream_fixture::topic,
                     [&got](const std::string_view id_, std::string_view, std::string_view, std::string_view,
                            const nstl::ntfy::msg_config&)
                     {
                         got.emplace_back(id_);
                         return false;
                     },
                     std::chrono::seconds{ 5 }),
                 std::exception);
    EXPECT_EQ(got, (std::vector<std::string>{ "a" }));
}
