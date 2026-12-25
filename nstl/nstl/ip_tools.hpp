#ifndef _NSTL_IP_TOOLS
#define _NSTL_IP_TOOLS 1

#include <iosfwd>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>

#include <cstdint>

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
    std::uint8_t _addr[ipv4_size];

public:
    ipv4_addr();
    explicit ipv4_addr(std::string_view ip_);
    explicit ipv4_addr(const sockaddr_in* src_);
    explicit ipv4_addr(std::span<const std::uint8_t, ipv4_size> addr_);

    ~ipv4_addr() noexcept;
    ipv4_addr(const ipv4_addr& other_) noexcept;
    ipv4_addr& operator=(const ipv4_addr& other_) noexcept;

    std::uint8_t* data() { return _addr; }
    const std::uint8_t* data() const { return _addr; }
    constexpr size_t size() const { return ipv4_size; }
    constexpr bool empty() const { return false; }
    constexpr std::uint8_t* begin() { return _addr; }
    constexpr std::uint8_t* end() { return _addr + ipv4_size; }
    constexpr const std::uint8_t* cbegin() const { return _addr; }
    constexpr const std::uint8_t* cend() const { return _addr + ipv4_size; }
    constexpr const std::uint8_t* begin() const { return this->cbegin(); }
    constexpr const std::uint8_t* end() const { return this->cend(); }

    std::string to_string() const;
    std::ostream& to_stream(std::ostream& os_) const;

    size_t hash() const;
    bool dump(sockaddr_in* tgt_, std::uint16_t port_ = 0) const;
    bool dump(sockaddr_in6* tgt_, std::uint16_t port_ = 0) const;

    bool is_full() const;

    friend ipv4_addr operator&(const ipv4_addr& l_, const ipv4_addr& r_);
    friend bool operator==(const ipv4_addr& l_, const ipv4_addr& r_);
    friend bool operator<(const ipv4_addr& l_, const ipv4_addr& r_);
};

ipv4_addr create_ipv4_mask(const std::uint32_t mask_);
std::optional<ipv4_addr> parse_ip4_address(std::string_view ip_);
std::ostream& operator<<(std::ostream& os_, const ipv4_addr& ip_);

using ipv4_mask_type = std::variant<std::uint32_t, ipv4_addr>;
struct ipv4_range
{
    static constexpr std::uint32_t maximum_mask_size = bits_in_byte * ipv4_size;

    ipv4_range();
    explicit ipv4_range(std::string_view range_, bool init_ = true);
    ipv4_range(const ipv4_addr& ip_, std::uint32_t mask_, bool init_ = true);
    ipv4_range(const ipv4_addr& ip_, const ipv4_addr& mask_, bool init_ = true);
    ipv4_addr ip;
    ipv4_mask_type mask;
    bool init{ true };
    bool contains(const ipv4_addr& ip_) const;
};
bool operator==(const ipv4_range& l_, const ipv4_range& r_);
bool operator<(const ipv4_range& l_, const ipv4_range& r_);
std::optional<ipv4_range> parse_ip4_range(std::string_view range_);

class ipv6_addr
{
    friend struct ipv6_range;
    std::uint8_t _addr[ipv6_size];

public:
    ipv6_addr();
    explicit ipv6_addr(std::string_view ip_);
    explicit ipv6_addr(const sockaddr_in6* src_);
    explicit ipv6_addr(const ipv4_addr& addr_);
    explicit ipv6_addr(std::span<const std::uint8_t, ipv6_size> addr_);

    ~ipv6_addr() noexcept;
    ipv6_addr(const ipv6_addr& other_) noexcept;
    ipv6_addr& operator=(const ipv6_addr& other_) noexcept;

    std::uint8_t* data() { return _addr; }
    const std::uint8_t* data() const { return _addr; }
    constexpr size_t size() const { return ipv6_size; }
    constexpr bool empty() const { return false; }
    constexpr std::uint8_t* begin() { return _addr; }
    constexpr std::uint8_t* end() { return _addr + ipv6_size; }
    constexpr const std::uint8_t* cbegin() const { return _addr; }
    constexpr const std::uint8_t* cend() const { return _addr + ipv6_size; }
    constexpr const std::uint8_t* begin() const { return this->cbegin(); }
    constexpr const std::uint8_t* end() const { return this->cend(); }

    std::string to_string() const;
    std::ostream& to_stream(std::ostream& os_) const;

    size_t hash() const;
    bool dump(sockaddr_in6* tgt_, std::uint16_t port_ = 0) const;

    bool is_full() const;

    std::optional<ipv4_addr> is_ipv4() const;

    friend ipv6_addr operator&(const ipv6_addr& l_, const ipv6_addr& r_);
    friend bool operator==(const ipv6_addr& l_, const ipv6_addr& r_);
    friend bool operator<(const ipv6_addr& l_, const ipv6_addr& r_);
};

ipv6_addr create_ipv6_mask(const std::uint32_t mask_);
std::optional<ipv6_addr> parse_ip6_address(std::string_view ip_);
std::ostream& operator<<(std::ostream& os_, const ipv6_addr& ip_);

using ipv6_mask_type = std::variant<std::uint32_t, ipv6_addr>;
struct ipv6_range
{
    static constexpr std::uint32_t maximum_mask_size = bits_in_byte * ipv6_size;

    ipv6_range();
    explicit ipv6_range(std::string_view range_, bool init_ = true);
    ipv6_range(const ipv6_addr& ip_, std::uint32_t mask_, bool init_ = true);
    ipv6_range(const ipv6_addr& ip_, const ipv6_addr& mask_, bool init_ = true);

    ipv6_addr ip;
    ipv6_mask_type mask;
    bool init{ true };

    bool contains(const ipv6_addr& ip_) const;
};

bool operator==(const ipv6_range& l_, const ipv6_range& r_);
bool operator<(const ipv6_range& l_, const ipv6_range& r_);
std::optional<ipv6_range> parse_ip6_range(std::string_view range_);

using ip_addr_gen = std::variant<ipv4_addr, ipv6_addr>;
std::ostream& operator<<(std::ostream& os_, const ip_addr_gen& ip_);
std::string gen_to_string(const ip_addr_gen& ip_);
std::variant<std::monostate, ipv4_addr, ipv6_addr> parse_ip_address(std::string_view ip_);
std::variant<std::monostate, ipv4_range, ipv6_range> parse_ip_range(std::string_view range_);

std::variant<std::monostate, ipv4_addr, ipv6_addr> copy_address(const sockaddr_storage& source_);
bool copy_address(const sockaddr_storage& source_, ip_addr_gen& sip_, std::uint16_t& sport_);

bool contains(std::span<const ip_addr_gen> ips_, const ipv4_addr& ip_);
bool contains(std::span<const ip_addr_gen> ips_, const ipv6_addr& ip_);
bool contains(std::span<const ip_addr_gen> ips_, const ip_addr_gen& ip_);

using ip_range_gen = std::variant<ipv4_range, ipv6_range>;
std::ostream& to_stream(std::ostream& os_, const ipv4_range& range_, bool mask_ = false);
std::ostream& to_stream(std::ostream& os_, const ipv6_range& range_, bool mask_ = false);
std::ostream& gen_to_stream(std::ostream& os_, const ip_range_gen& range_, bool mask_ = false);

struct range_less
{
    bool operator()(const ipv4_range& l_, const ipv4_range& r_) const;
    bool operator()(const ipv6_range& l_, const ipv6_range& r_) const;
    bool operator()(const ip_range_gen& l_, const ip_range_gen& r_) const;
    bool operator()(const ipv4_range& l_, const ipv6_range& r_) const;
    bool operator()(const ipv6_range& l_, const ipv4_range& r_) const;
};

bool operator==(const ipv6_mask_type& l_, const ipv6_addr& r_);
bool operator==(const ipv6_addr& l_, const ipv6_mask_type& r_);
bool operator==(const ipv4_mask_type& l_, const ipv4_addr& r_);
bool operator==(const ipv4_addr& l_, const ipv4_mask_type& r_);

bool equal(const ipv4_mask_type& l_, const ipv4_mask_type& r_);
bool equal(const ipv6_mask_type& l_, const ipv6_mask_type& r_);

bool less(const ipv4_mask_type& l_, const ipv4_mask_type& r_);
bool less(const ipv6_mask_type& l_, const ipv6_mask_type& r_);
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
