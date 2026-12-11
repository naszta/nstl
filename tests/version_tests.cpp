#include <nstl/version.hpp>
#ifdef NSTL_USE_TELEMETRY
#include <nstl/telemetry.hpp>
#endif

#include <gtest/gtest.h>

#include <regex>

TEST(VersionTest, ContentCheck)
{
    using results_type = std::match_results<std::string_view::const_iterator>;

    const std::regex version_check{ "^(\\d+)\\.(\\d+)\\.(\\w+)$" };
    const auto version = nstl::version();

    results_type results;
    EXPECT_TRUE(std::regex_match(version.begin(), version.end(), results, version_check))
        << version << " is not proper version string";
    ASSERT_EQ(results.size(), 4U);
    const auto& build_ver = results[3];
    EXPECT_NE(build_ver.compare("0"), 0) << "cmake build generation failed";
}

TEST(Telemetry, BasicTest)
{
#ifdef NSTL_USE_TELEMETRY
    EXPECT_TRUE(nstl::send_telemetry());
#else
    GTEST_SKIP();
#endif
}

#if defined(_WIN32) && !defined(WIN32_LEAN_AND_MEAN)
static_assert(false, "WIN32_LEAN_AND_MEAN should be defined");
#endif
