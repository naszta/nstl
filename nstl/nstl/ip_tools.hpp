#ifndef _NSTL_IP_TOOLS
#define _NSTL_IP_TOOLS 1

#include <nstl/exception.hpp>

#include <array>
#include <iosfwd>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

extern "C"
{
    struct sockaddr_in;
    struct sockaddr_in6;
    struct sockaddr_storage;
}

namespace nstl::net
{
constexpr const size_t bits_in_byte = 8;
constexpr const size_t ipv4_size = 4;
constexpr const size_t ipv6_size = 16;

class ipv4_addr
{
    friend struct ipv4_range;
    std::array<std::uint8_t, ipv4_size> _addr;

public:
    using raw = std::array<std::uint8_t, ipv4_size>;

    ipv4_addr();
    explicit ipv4_addr(std::string_view ip_);
    explicit ipv4_addr(const sockaddr_in* src_);
    constexpr explicit ipv4_addr(raw addr_) : _addr{ addr_ } {}

    std::uint8_t* data() { return _addr.data(); }
    const std::uint8_t* data() const { return _addr.data(); }
    constexpr size_t size() const { return _addr.size(); }
    constexpr bool empty() const { return _addr.empty(); }

    std::string to_string() const;
    std::ostream& to_stream(std::ostream& os_) const;

    size_t hash() const;
    bool dump(sockaddr_in* tgt_, std::uint16_t port_ = 0) const;

    friend ipv4_addr operator&(const ipv4_addr& l_, const ipv4_addr& r_);
    friend bool operator==(const ipv4_addr& l_, const ipv4_addr& r_);
    friend bool operator<(const ipv4_addr& l_, const ipv4_addr& r_);
};

ipv4_addr create_ipv4_mask(const std::uint8_t mask_);
std::optional<ipv4_addr> parse_ip4_address(std::string_view ip_);
std::ostream& operator<<(std::ostream& os_, const ipv4_addr& ip_);

struct ipv4_range
{
    ipv4_range() = default;
    explicit ipv4_range(std::string_view range_);
    constexpr ipv4_range(ipv4_addr ip_, ipv4_addr mask_) : ip{ ip_ }, mask{ mask_ } {}
    ipv4_addr ip;
    ipv4_addr mask;
    bool contains(const ipv4_addr& ip_) const;
};
bool operator==(const ipv4_range& l_, const ipv4_range& r_);
std::optional<ipv4_range> parse_ip4_range(std::string_view range_);

class ipv6_addr
{
    friend struct ipv6_range;
    std::array<std::uint8_t, ipv6_size> _addr;

public:
    using raw = std::array<std::uint8_t, ipv6_size>;

    ipv6_addr();
    explicit ipv6_addr(std::string_view ip_);
    explicit ipv6_addr(const sockaddr_in6* src_);
    explicit ipv6_addr(const ipv4_addr& addr_);
    constexpr explicit ipv6_addr(raw addr_) : _addr{ addr_ } {}

    std::uint8_t* data() { return _addr.data(); }
    const std::uint8_t* data() const { return _addr.data(); }
    constexpr size_t size() const { return _addr.size(); }
    constexpr bool empty() const { return _addr.empty(); }

    std::string to_string() const;
    std::ostream& to_stream(std::ostream& os_) const;

    size_t hash() const;
    bool dump(sockaddr_in6* tgt_, std::uint16_t port_ = 0) const;

    std::optional<ipv4_addr> is_ipv4() const;

    friend ipv6_addr operator&(const ipv6_addr& l_, const ipv6_addr& r_);
    friend bool operator==(const ipv6_addr& l_, const ipv6_addr& r_);
    friend bool operator<(const ipv6_addr& l_, const ipv6_addr& r_);
};

ipv6_addr create_ipv6_mask(const std::uint8_t mask_);
std::optional<ipv6_addr> parse_ip6_address(std::string_view ip_);
std::ostream& operator<<(std::ostream& os_, const ipv6_addr& ip_);

struct ipv6_range
{
    ipv6_range() = default;
    explicit ipv6_range(std::string_view range_);
    constexpr ipv6_range(ipv6_addr ip_, ipv6_addr mask_) : ip{ ip_ }, mask{ mask_ } {}
    ipv6_addr ip;
    ipv6_addr mask;
    bool contains(const ipv6_addr& ip_) const;
};

bool operator==(const ipv6_range& l_, const ipv6_range& r_);
std::optional<ipv6_range> parse_ip6_range(std::string_view range_);

using ip_addr_gen = std::variant<ipv4_addr, ipv6_addr>;
std::ostream& operator<<(std::ostream& os_, const ip_addr_gen& ip_);
std::string gen_to_string(const ip_addr_gen& ip_);
std::variant<std::monostate, ipv4_addr, ipv6_addr> parse_ip_address(std::string_view ip_);

std::variant<std::monostate, ipv4_addr, ipv6_addr> copy_address(const sockaddr_storage& source_);
bool copy_address(const sockaddr_storage& source_, ip_addr_gen& sip_, std::uint16_t& sport_);
} // namespace nstl::net

namespace std
{
template <> struct hash<::nstl::net::ipv4_addr>
{
    size_t operator()(const ::nstl::net::ipv4_addr& ip_) const { return ip_.hash(); }
};

template <> struct hash<::nstl::net::ipv6_addr>
{
    size_t operator()(const ::nstl::net::ipv6_addr& ip_) const { return ip_.hash(); }
};
} // namespace std

#endif
