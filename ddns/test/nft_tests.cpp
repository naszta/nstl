#include "firewall.hpp"

#include <nstl/temp_dir.hpp>

#include <gtest/gtest.h>

#include <fstream>
#include <memory>
#include <sstream>
#include <string>

using nstl::ddns::firewall_base;
using nstl::ddns::firewall_file;
using nstl::ddns::firewall_logonly;

namespace
{
std::string read_all(const std::filesystem::path& path_)
{
    std::ifstream in{ path_, std::ios_base::binary };
    std::ostringstream oss;
    oss << in.rdbuf();
    return oss.str();
}

std::vector<nstl::net::ip_range_gen> default_range()
{
    const auto ip_addr = nstl::net::parse_ip4_range("10.0.0.1/32");
    std::vector<nstl::net::ip_range_gen> retval;
    if (ip_addr.has_value())
    {
        retval.emplace_back(ip_addr.value());
    }
    return retval;
}
} // namespace

TEST(DdnsNft, LogOnly)
{
    const auto range = default_range();

    firewall_logonly target;
    EXPECT_TRUE(target.valid());
    EXPECT_TRUE(target.execute("home", "inet filter", range));
    EXPECT_TRUE(target.valid());
}

TEST(DdnsNft, LogOnlyViaBase)
{
    const auto range = default_range();
    std::unique_ptr<firewall_base> target = std::make_unique<firewall_logonly>();
    EXPECT_TRUE(target->valid());
    EXPECT_TRUE(target->execute("home", "inet filter", range));
}

TEST(DdnsNft, FileWritesCommands)
{
    const auto range = default_range();
    const nstl::temp_dir dir;
    const auto path = dir / "nft.txt";
    {
        firewall_file target{ path };
        ASSERT_TRUE(target.valid());
        EXPECT_TRUE(target.execute("home", "inet filter", range));
    }
    EXPECT_EQ(read_all(path), "flush set inet filter home\nadd element inet filter home { 10.0.0.1 }\n");
}

TEST(DdnsNft, FileAppends)
{
    const auto range = default_range();
    const nstl::temp_dir dir;
    const auto path = dir / "nft.txt";
    {
        firewall_file target{ path };
        EXPECT_TRUE(target.execute("home", "inet filter", range));
    }
    {
        firewall_file target{ path };
        EXPECT_TRUE(target.execute("home", "inet filter", range));
    }
    EXPECT_EQ(read_all(path), "flush set inet filter home\nadd element inet filter home { 10.0.0.1 }\nflush set inet filter home\nadd element inet filter home { 10.0.0.1 }\n");
}
