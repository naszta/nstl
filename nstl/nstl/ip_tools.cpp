#include "ip_tools.hpp"
#include "exception.hpp"

#include <boost/functional/hash.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <limits>
#include <ostream>
#include <random>
#include <tuple>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#endif

#include <cstring>

namespace nstl::net
{
namespace
{
size_t get_seed()
{
    static const size_t random_start = std::random_device{}();
    return random_start;
}

void and_buffer(uint8_t* __restrict dst_, const uint8_t* __restrict a_, const uint8_t* __restrict b_, const size_t n_)
{
    for (size_t i = 0; i < n_; ++i)
    {
        dst_[i] = a_[i] & b_[i];
    }
}

void and_in_place(uint8_t* dst_, const uint8_t* __restrict o_, const size_t n_)
{
    for (size_t i = 0; i < n_; ++i)
    {
        dst_[i] &= o_[i];
    }
}

using ipv4_span = std::span<std::uint8_t, ipv4_size>;
using ipv4_const_span = std::span<const std::uint8_t, ipv4_size>;
using ipv6_span = std::span<std::uint8_t, ipv6_size>;
using ipv6_const_span = std::span<const std::uint8_t, ipv6_size>;

template <size_t ip_size>
bool parse_ip_address_t(const std::string_view ip_, const std::span<std::uint8_t, ip_size> tgt_)
{
    static_assert(ip_size == ipv4_size || ip_size == ipv6_size, "Only 4 and 16 bytes IPs supported");
    constexpr size_t str_size = ip_size == ipv4_size ? INET_ADDRSTRLEN : INET6_ADDRSTRLEN;
    constexpr int ip_class = ip_size == ipv4_size ? AF_INET : AF_INET6;
    if (ip_.empty() || str_size <= ip_.size())
    {
        return false;
    }
    std::array<char, str_size> buffer;
    std::strncpy(buffer.data(), ip_.data(), ip_.size());
    buffer[ip_.size()] = '\0';
    return ::inet_pton(ip_class, buffer.data(), tgt_.data()) == 1;
}

template <size_t ip_size> void create_mask(const std::span<std::uint8_t, ip_size> tgt_, const std::uint32_t mask_)
{
    static_assert(ip_size == ipv4_size || ip_size == ipv6_size, "Only 4 and 16 bytes IPs supported");
    NSTL2_THROW_EXCEPTION_IF(ip_size * bits_in_byte < mask_, mask_ << " mask is invalid");
    std::uint8_t mask = static_cast<std::uint8_t>(mask_);

    std::memset(tgt_.data(), 0, tgt_.size());
    for (unsigned i = 0; i < ip_size && 0 < mask; ++i)
    {
        const std::uint8_t bits = bits_in_byte <= mask ? bits_in_byte : mask;
        tgt_[i] = static_cast<std::uint8_t>(0xFF << (bits_in_byte - bits));
        mask -= bits;
    }
}

constexpr auto invalid_mask = std::numeric_limits<std::uint32_t>::max();

std::uint32_t parse_mask(const std::string_view number_)
{
    std::uint32_t retval = 0;
    const auto endptr = number_.data() + number_.size();
    const auto res = std::from_chars(number_.data(), endptr, retval);
    if (res.ptr == endptr && res.ec == std::errc{}) [[likely]]
    {
        return retval;
    }
    return invalid_mask;
}

template <size_t ip_size>
std::optional<std::uint32_t> parse_range_t(const std::string_view text_, const std::span<std::uint8_t, ip_size> ip_,
                                           const std::span<std::uint8_t, ip_size> mask_)
{
    static_assert(ip_size == ipv4_size || ip_size == ipv6_size, "Only 4 and 16 bytes IPs supported");
    const auto pos = text_.find('/');
    const auto ip_part = text_.substr(0, pos);
    if (!parse_ip_address_t(ip_part, ip_))
    {
        return std::nullopt;
    }
    if (pos == std::string_view::npos)
    {
        return static_cast<std::uint32_t>(ip_size * bits_in_byte);
    }
    const auto mask_part = text_.substr(pos + 1);
    if (const std::uint32_t mask_num = parse_mask(mask_part); mask_num != invalid_mask)
    {
        if (ip_size * bits_in_byte < mask_num || std::numeric_limits<std::uint8_t>::max() < mask_num)
        {
            return std::nullopt;
        }
        return mask_num;
    }
    if (parse_ip_address_t(mask_part, mask_))
    {
        return invalid_mask;
    }
    return std::nullopt;
}

std::uint32_t mask_to_prefix(const std::span<const std::uint8_t> mask_)
{
    std::uint32_t prefix = 0;
    size_t idx = 0;

    for (; idx < mask_.size() && mask_[idx] == 0xFF; ++idx)
    {
        prefix += bits_in_byte;
    }

    if (idx < mask_.size())
    {
        const std::uint8_t b = mask_[idx];
        const int ones = std::countl_one(b);
        if (static_cast<std::uint8_t>(b << ones) != 0)
        {
            return invalid_mask;
        }

        prefix += static_cast<std::uint32_t>(ones);
        for (++idx; idx < mask_.size(); ++idx)
        {
            if (mask_[idx] != 0)
            {
                return invalid_mask;
            }
        }
    }

    return prefix;
}

template <size_t ip_size>
bool init_ip_mask(const std::span<std::uint8_t, ip_size> ip_, const std::span<const std::uint8_t, ip_size> mask_,
                  const bool init_)
{
    if (init_)
    {
        and_in_place(ip_.data(), mask_.data(), ip_size);
    }
    return init_;
}

template <size_t ip_size>
bool init_ip_mask(const std::span<std::uint8_t, ip_size> ip_, const std::uint32_t mask_, const bool init_)
{
    if (!init_)
    {
        return false;
    }
    std::array<std::uint8_t, ip_size> buffer;
    create_mask<ip_size>(buffer, mask_);
    return init_ip_mask<ip_size>(ip_, buffer, true);
}
} // namespace

ipv4_addr::ipv4_addr() { std::memset(_addr, 0, ipv4_size); }

ipv4_addr::ipv4_addr(const std::string_view ip_)
{
    NSTL2_THROW_EXCEPTION_IF(!parse_ip_address_t(ip_, ipv4_span{ _addr }), ip_ << " cannot be parsed as IPv4 address");
}

ipv4_addr::ipv4_addr(const sockaddr_in* src_)
{
    NSTL2_THROW_EXCEPTION_IF(!src_ || src_->sin_family != AF_INET, "Invalid sockaddr_in input");
    std::memcpy(_addr, &src_->sin_addr, ipv4_size);
}

ipv4_addr::ipv4_addr(std::span<const std::uint8_t, ipv4_size> addr_) { std::memcpy(_addr, addr_.data(), addr_.size()); }

ipv4_addr::~ipv4_addr() noexcept = default;

ipv4_addr::ipv4_addr(const ipv4_addr& other_) noexcept { std::memcpy(_addr, other_._addr, ipv4_size); }

ipv4_addr& ipv4_addr::operator=(const ipv4_addr& other_) noexcept
{
    if (this != &other_)
    {
        std::memcpy(_addr, other_._addr, ipv4_size);
    }
    return *this;
}

std::string ipv4_addr::to_string() const
{
    std::array<char, INET_ADDRSTRLEN> buffer;
    const char* ptr = ::inet_ntop(AF_INET, _addr, buffer.data(), buffer.size());
    NSTL2_THROW_EXCEPTION_IF(!ptr, "IP cannot converted to string");
    return std::string{ ptr, strnlen(ptr, buffer.size()) };
}

std::ostream& ipv4_addr::to_stream(std::ostream& os_) const
{
    std::array<char, INET_ADDRSTRLEN> buffer;
    const char* ptr = ::inet_ntop(AF_INET, _addr, buffer.data(), buffer.size());
    if (!ptr) [[unlikely]]
    {
        os_.setstate(std::ios_base::failbit);
        return os_;
    }
    os_.write(ptr, strnlen(ptr, buffer.size()));
    return os_;
}

size_t ipv4_addr::hash() const
{
    size_t start_seed = get_seed();
    boost::hash_range(start_seed, _addr, _addr + ipv4_size);
    return start_seed;
}

bool ipv4_addr::dump(sockaddr_in* tgt_, const std::uint16_t port_) const
{
    if (tgt_)
    {
        tgt_->sin_family = AF_INET;
        std::memcpy(&tgt_->sin_addr, _addr, ipv4_size);
        tgt_->sin_port = htons(port_);
        return true;
    }
    return false;
}

namespace
{
constexpr std::array<std::uint8_t, 12> ipv4_prefix{ 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                                                    0x00, 0x00, 0x00, 0x00, 0xFF, 0xFF };
}

bool ipv4_addr::dump(sockaddr_in6* tgt_, std::uint16_t port_) const
{
    if (tgt_)
    {
        std::uint8_t* target = reinterpret_cast<std::uint8_t*>(&tgt_->sin6_addr);
        tgt_->sin6_family = AF_INET6;
        std::memcpy(target, ipv4_prefix.data(), ipv4_prefix.size());
        std::memcpy(target + ipv4_prefix.size(), _addr, ipv4_size);
        tgt_->sin6_port = htons(port_);
        return true;
    }
    return false;
}

bool ipv4_addr::is_full() const
{
    constexpr std::array<std::uint8_t, ipv4_size> full_val{ 0xFF, 0xFF, 0xFF, 0xFF };
    return std::memcmp(_addr, full_val.data(), ipv4_size) == 0;
}

ipv4_addr create_ipv4_mask(const std::uint32_t mask_)
{
    std::array<std::uint8_t, ipv4_size> data;
    create_mask(ipv4_span{ data }, mask_);
    return ipv4_addr{ data };
}

std::optional<ipv4_addr> parse_ip4_address(const std::string_view ip_)
{
    std::array<std::uint8_t, ipv4_size> data;
    if (parse_ip_address_t(ip_, ipv4_span{ data }))
    {
        return ipv4_addr{ data };
    }
    return std::nullopt;
}

ipv4_addr operator&(const ipv4_addr& l_, const ipv4_addr& r_)
{
    ipv4_addr retval;
    and_buffer(retval.data(), l_.data(), r_.data(), ipv4_size);
    return retval;
}

bool operator==(const ipv4_addr& l_, const ipv4_addr& r_) { return std::memcmp(l_._addr, r_._addr, ipv4_size) == 0; }

bool operator<(const ipv4_addr& l_, const ipv4_addr& r_) { return std::memcmp(l_._addr, r_._addr, ipv4_size) < 0; }

std::ostream& operator<<(std::ostream& os_, const ipv4_addr& ip_) { return ip_.to_stream(os_); }

ipv4_range::ipv4_range() : ip{}, mask{ std::uint32_t{ 0 } } {}

ipv4_range::ipv4_range(const std::string_view range_, const bool init_) : mask{ std::uint32_t{ 0 } }, init{ init_ }
{
    std::array<std::uint8_t, ipv4_size> buffer;
    const auto res = parse_range_t(range_, ipv4_span{ ip._addr }, ipv4_span{ buffer });
    NSTL2_THROW_EXCEPTION_IF(!res, range_ << " is not valid IP range");
    if (res.value() == invalid_mask)
    {
        const auto mask_ip = mask.emplace<ipv4_addr>(buffer);
        init_ip_mask(ipv4_span{ ip._addr }, ipv4_const_span{ mask_ip._addr }, init_);
    }
    else
    {
        mask.emplace<std::uint32_t>(res.value());
        init_ip_mask(ipv4_span{ ip._addr }, res.value(), init_);
    }
}

ipv4_range::ipv4_range(const ipv4_addr& ip_, const std::uint32_t mask_, const bool init_)
    : ip{ ip_ }, mask{ mask_ }, init{ init_ }
{
    NSTL2_THROW_EXCEPTION_IF(maximum_mask_size < mask_, mask_ << " is not valid mask");
    init_ip_mask(ipv4_span{ ip._addr }, mask_, init_);
}

ipv4_range::ipv4_range(const ipv4_addr& ip_, const ipv4_addr& mask_, const bool init_)
    : ip{ ip_ }, mask{ mask_ }, init{ init_ }
{
    init_ip_mask(ipv4_span{ ip._addr }, ipv4_const_span{ mask_._addr }, init_);
}

namespace
{
struct mask_end_v4_visitor
{
    const ipv4_addr& ip;

    ipv4_addr operator()(std::uint32_t mask_) const
    {
        const auto mask = create_ipv4_mask(mask_);
        return mask & ip;
    }

    ipv4_addr operator()(const ipv4_addr& mask_) const { return mask_ & ip; }
};
} // namespace

bool ipv4_range::contains(const ipv4_addr& ip_) const
{
    const auto part_ip = std::visit(mask_end_v4_visitor{ .ip = ip_ }, mask);
    if (init)
    {
        return part_ip == this->ip;
    }
    else
    {
        const auto local_ip = std::visit(mask_end_v4_visitor{ .ip = this->ip }, mask);
        return part_ip == local_ip;
    }
}

bool operator==(const ipv4_range& l_, const ipv4_range& r_) { return l_.ip == r_.ip && equal(l_.mask, r_.mask); }
bool operator<(const ipv4_range& l_, const ipv4_range& r_)
{
    return l_.ip < r_.ip || (l_.ip == r_.ip && less(l_.mask, r_.mask));
}

ipv6_addr::ipv6_addr() { std::memset(_addr, 0, ipv6_size); }

ipv6_addr::ipv6_addr(const std::string_view ip_)
{
    NSTL2_THROW_EXCEPTION_IF(!parse_ip_address_t(ip_, ipv6_span{ _addr }), ip_ << " cannot be parsed as IPv6 address");
}

ipv6_addr::ipv6_addr(const sockaddr_in6* src_)
{
    NSTL2_THROW_EXCEPTION_IF(!src_ || src_->sin6_family != AF_INET6, "Invalid sockaddr_in6 input");
    std::memcpy(_addr, &src_->sin6_addr, ipv6_size);
}

ipv6_addr::ipv6_addr(std::span<const std::uint8_t, ipv6_size> addr_) { std::memcpy(_addr, addr_.data(), addr_.size()); }

ipv6_addr::ipv6_addr(const ipv4_addr& addr_)
{
    std::memcpy(_addr, ipv4_prefix.data(), ipv4_prefix.size());
    std::memcpy(_addr + ipv4_prefix.size(), addr_.data(), addr_.size());
}

ipv6_addr::~ipv6_addr() noexcept = default;

ipv6_addr::ipv6_addr(const ipv6_addr& other_) noexcept { std::memcpy(_addr, other_._addr, ipv6_size); }

ipv6_addr& ipv6_addr::operator=(const ipv6_addr& other_) noexcept
{
    if (this != &other_)
    {
        std::memcpy(_addr, other_._addr, ipv6_size);
    }
    return *this;
}

std::optional<ipv4_addr> ipv6_addr::is_ipv4() const
{
    if (std::memcmp(_addr, ipv4_prefix.data(), ipv4_prefix.size()) == 0)
    {
        return ipv4_addr{ ipv4_const_span{ _addr + ipv4_prefix.size(), ipv4_size } };
    }
    return std::nullopt;
}

std::optional<ipv4_range> parse_ip4_range(const std::string_view range_)
{
    std::array<std::uint8_t, ipv4_size> ip, mask;
    const auto res = parse_range_t(range_, ipv4_span{ ip }, ipv4_span{ mask });
    if (res)
    {
        if (res.value() == invalid_mask)
        {
            return ipv4_range{ ipv4_addr{ ip }, ipv4_addr{ mask } };
        }
        else
        {
            return ipv4_range{ ipv4_addr{ ip }, res.value() };
        }
    }
    return std::nullopt;
}

std::string ipv6_addr::to_string() const
{
    std::array<char, INET6_ADDRSTRLEN> buffer;
    const char* ptr = ::inet_ntop(AF_INET6, _addr, buffer.data(), buffer.size());
    NSTL2_THROW_EXCEPTION_IF(!ptr, "IP cannot converted to string");
    return std::string{ ptr, strnlen(ptr, buffer.size()) };
}

std::ostream& ipv6_addr::to_stream(std::ostream& os_) const
{
    std::array<char, INET6_ADDRSTRLEN> buffer;
    const char* ptr = ::inet_ntop(AF_INET6, _addr, buffer.data(), buffer.size());
    if (!ptr) [[unlikely]]
    {
        os_.setstate(std::ios_base::failbit);
        return os_;
    }
    os_.write(ptr, strnlen(ptr, buffer.size()));
    return os_;
}

size_t ipv6_addr::hash() const
{
    size_t start_seed = get_seed();
    boost::hash_range(start_seed, _addr, _addr + ipv6_size);
    return start_seed;
}

bool ipv6_addr::dump(sockaddr_in6* tgt_, std::uint16_t port_) const
{
    if (tgt_)
    {
        tgt_->sin6_family = AF_INET6;
        std::memcpy(&tgt_->sin6_addr, _addr, ipv6_size);
        tgt_->sin6_port = htons(port_);
        return true;
    }
    return false;
}

bool ipv6_addr::is_full() const
{
    constexpr std::array<std::uint8_t, ipv6_size> full_val{ 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
                                                            0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
    return std::memcmp(_addr, full_val.data(), ipv6_size) == 0;
}

std::optional<ipv6_addr> parse_ip6_address(const std::string_view ip_)
{
    std::array<std::uint8_t, ipv6_size> data;
    if (parse_ip_address_t(ip_, ipv6_span{ data }))
    {
        return ipv6_addr{ data };
    }
    return std::nullopt;
}

ipv6_addr create_ipv6_mask(const std::uint32_t mask_)
{
    std::array<std::uint8_t, ipv6_size> data;
    create_mask(ipv6_span{ data }, mask_);
    return ipv6_addr{ data };
}

ipv6_addr operator&(const ipv6_addr& l_, const ipv6_addr& r_)
{
    ipv6_addr retval;
    and_buffer(retval.data(), l_.data(), r_.data(), ipv6_size);
    return retval;
}

bool operator==(const ipv6_addr& l_, const ipv6_addr& r_) { return std::memcmp(l_._addr, r_._addr, ipv6_size) == 0; }

bool operator<(const ipv6_addr& l_, const ipv6_addr& r_) { return std::memcmp(l_._addr, r_._addr, ipv6_size) < 0; }

std::ostream& operator<<(std::ostream& os_, const ipv6_addr& ip_) { return ip_.to_stream(os_); }

ipv6_range::ipv6_range() : ip{}, mask{ std::uint32_t{ 0 } } {}

ipv6_range::ipv6_range(const std::string_view range_, bool init_) : init{ init_ }
{
    std::array<std::uint8_t, ipv6_size> buffer;
    const auto res = parse_range_t(range_, ipv6_span{ ip._addr }, ipv6_span{ buffer });
    NSTL2_THROW_EXCEPTION_IF(!res, range_ << " is not valid IP range");
    if (res.value() == invalid_mask)
    {
        const auto& mask_ip = mask.emplace<ipv6_addr>(buffer);
        init_ip_mask(ipv6_span{ ip._addr }, ipv6_const_span{ mask_ip._addr }, init_);
    }
    else
    {
        mask.emplace<std::uint32_t>(res.value());
        init_ip_mask(ipv6_span{ ip._addr }, res.value(), init_);
    }
}

ipv6_range::ipv6_range(const ipv6_addr& ip_, const std::uint32_t mask_, bool init_)
    : ip{ ip_ }, mask{ mask_ }, init{ init_ }
{
    NSTL2_THROW_EXCEPTION_IF(maximum_mask_size < mask_, mask_ << " is not valid mask");
    init_ip_mask(ipv6_span{ ip._addr }, mask_, init_);
}
ipv6_range::ipv6_range(const ipv6_addr& ip_, const ipv6_addr& mask_, bool init_)
    : ip{ ip_ }, mask{ mask_ }, init{ init_ }
{
    init_ip_mask(ipv6_span{ ip._addr }, ipv6_const_span{ mask_._addr }, init_);
}

namespace
{
struct mask_end_v6_visitor
{
    const ipv6_addr& ip;

    ipv6_addr operator()(std::uint32_t mask_) const
    {
        const auto mask = create_ipv6_mask(mask_);
        return mask & ip;
    }

    ipv6_addr operator()(const ipv6_addr& mask_) const { return mask_ & ip; }
};
} // namespace

bool ipv6_range::contains(const ipv6_addr& ip_) const
{
    const auto part_ip = std::visit(mask_end_v6_visitor{ .ip = ip_ }, mask);
    if (init)
    {
        return part_ip == this->ip;
    }
    else
    {
        const auto local_ip = std::visit(mask_end_v6_visitor{ .ip = this->ip }, mask);
        return part_ip == local_ip;
    }
}

bool operator==(const ipv6_range& l_, const ipv6_range& r_) { return l_.ip == r_.ip && equal(l_.mask, r_.mask); }
bool operator<(const ipv6_range& l_, const ipv6_range& r_)
{
    return l_.ip < r_.ip || (l_.ip == r_.ip && less(l_.mask, r_.mask));
}

std::optional<ipv6_range> parse_ip6_range(const std::string_view range_)
{
    std::array<std::uint8_t, ipv6_size> ip, mask;
    const auto res = parse_range_t(range_, ipv6_span{ ip }, ipv6_span{ mask });
    if (res)
    {
        if (res.value() == invalid_mask)
        {
            return ipv6_range{ ipv6_addr{ ip }, ipv6_addr{ mask } };
        }
        else
        {
            return ipv6_range{ ipv6_addr{ ip }, res.value() };
        }
    }
    return std::nullopt;
}

namespace
{
struct ip_os_visitor
{
    std::ostream& oss;
    std::ostream& operator()(const ipv4_addr& ip_) const { return ip_.to_stream(oss); }
    std::ostream& operator()(const ipv6_addr& ip_) const { return ip_.to_stream(oss); }
};

struct ip_string_visitor
{
    std::string operator()(const ipv4_addr& ip_) const { return ip_.to_string(); }
    std::string operator()(const ipv6_addr& ip_) const { return ip_.to_string(); }
};
} // namespace

std::ostream& operator<<(std::ostream& os_, const ip_addr_gen& ip_)
{
    const ip_os_visitor visitor{ .oss = os_ };
    return std::visit(visitor, ip_);
}

std::string gen_to_string(const ip_addr_gen& ip_) { return std::visit(ip_string_visitor{}, ip_); }

std::variant<std::monostate, ipv4_addr, ipv6_addr> parse_ip_address(const std::string_view ip_)
{
    constexpr size_t str_size = INET6_ADDRSTRLEN;
    if (str_size <= ip_.size())
    {
        return std::monostate{};
    }
    std::array<char, str_size> buffer;
    std::strncpy(buffer.data(), ip_.data(), ip_.size());
    buffer[ip_.size()] = '\0';

    std::array<std::uint8_t, ipv6_size> target6;
    if (::inet_pton(AF_INET6, buffer.data(), target6.data()) == 1)
    {
        return ipv6_addr{ target6 };
    }

    std::array<std::uint8_t, ipv4_size> target4;
    if (::inet_pton(AF_INET, buffer.data(), target4.data()) == 1)
    {
        return ipv4_addr{ target4 };
    }

    return std::monostate{};
}

namespace
{
struct parse_range_visitor
{
    const std::string_view mask_part;

    std::variant<std::monostate, ipv4_range, ipv6_range> operator()(const std::monostate&) const
    {
        return std::monostate{};
    }
    std::variant<std::monostate, ipv4_range, ipv6_range> operator()(const ipv4_addr& ip_) const
    {
        if (mask_part.empty())
        {
            return ipv4_range{ ip_, ipv4_range::maximum_mask_size };
        }
        else if (const auto num = parse_mask(mask_part); num != invalid_mask)
        {
            if (ipv4_range::maximum_mask_size < num)
            {
                return std::monostate{};
            }
            return ipv4_range{ ip_, num };
        }
        else if (const auto mask_ip = parse_ip4_address(mask_part))
        {
            return ipv4_range{ ip_, mask_ip.value() };
        }
        return std::monostate{};
    }
    std::variant<std::monostate, ipv4_range, ipv6_range> operator()(const ipv6_addr& ip_) const
    {
        if (mask_part.empty())
        {
            return ipv6_range{ ip_, ipv6_range::maximum_mask_size };
        }
        else if (const auto num = parse_mask(mask_part); num != invalid_mask)
        {
            if (ipv6_range::maximum_mask_size < num)
            {
                return std::monostate{};
            }
            return ipv6_range{ ip_, num };
        }
        else if (const auto mask_ip = parse_ip6_address(mask_part))
        {
            return ipv6_range{ ip_, mask_ip.value() };
        }
        return std::monostate{};
    }
};
} // namespace

std::variant<std::monostate, ipv4_range, ipv6_range> parse_ip_range(const std::string_view range_)
{
    const auto pos = range_.find('/');
    const auto mask_part = pos == std::string_view::npos ? std::string_view{} : range_.substr(pos + 1);
    const auto ip_address = parse_ip_address(range_.substr(0, pos));

    return std::visit(parse_range_visitor{ .mask_part = mask_part }, ip_address);
}

std::variant<std::monostate, ipv4_addr, ipv6_addr> copy_address(const sockaddr_storage& source_)
{
    switch (source_.ss_family)
    {
    case AF_INET:
        return ipv4_addr{ reinterpret_cast<const sockaddr_in*>(&source_) };

    case AF_INET6:
    {
        ipv6_addr ip6{ reinterpret_cast<const sockaddr_in6*>(&source_) };
        if (auto ip4 = ip6.is_ipv4())
        {
            return ip4.value();
        }
        return ip6;
    }

    default:
        return std::monostate{};
    }
}

bool copy_address(const sockaddr_storage& source_, ip_addr_gen& sip_, std::uint16_t& sport_)
{
    switch (source_.ss_family)
    {
    case AF_INET:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in*>(&source_);
        sip_.emplace<ipv4_addr>(ptr);
        sport_ = ntohs(ptr->sin_port);
        return true;
    }
    case AF_INET6:
    {
        const auto ptr = reinterpret_cast<const sockaddr_in6*>(&source_);
        const ipv6_addr ip6{ ptr };
        if (auto ip4 = ip6.is_ipv4())
        {
            sip_ = *ip4;
        }
        else
        {
            sip_ = ip6;
        }
        sport_ = ntohs(ptr->sin6_port);
        return true;
    }
    default:
        return false;
    }
}

namespace
{
struct ip4_visitor
{
    const ipv4_addr& address;
    bool operator()(const ipv4_addr& ip_) const { return address == ip_; }
    bool operator()(const ipv6_addr&) const { return false; }
};
} // namespace

bool contains(const std::span<const ip_addr_gen> ips_, const ipv4_addr& ip_)
{
    const ip4_visitor visitor{ .address = ip_ };
    return std::ranges::find_if(ips_, [&visitor](const ip_addr_gen& gen_) { return std::visit(visitor, gen_); }) !=
           ips_.end();
}

namespace
{
struct ip6_visitor
{
    const ipv6_addr& address;
    bool operator()(const ipv4_addr&) const { return false; }
    bool operator()(const ipv6_addr& ip_) const { return address == ip_; }
};
} // namespace

bool contains(const std::span<const ip_addr_gen> ips_, const ipv6_addr& ip_)
{
    const ip6_visitor visitor{ .address = ip_ };
    return std::ranges::find_if(ips_, [&visitor](const ip_addr_gen& gen_) { return std::visit(visitor, gen_); }) !=
           ips_.end();
}

namespace
{
struct ip_gen_visitor
{
    const std::span<const ip_addr_gen> ips;

    bool operator()(const nstl::net::ipv4_addr& ip_) const { return contains(ips, ip_); }
    bool operator()(const nstl::net::ipv6_addr& ip_) const { return contains(ips, ip_); }
};
} // namespace

bool contains(std::span<const ip_addr_gen> ips_, const ip_addr_gen& ip_)
{
    return std::visit(ip_gen_visitor{ .ips = ips_ }, ip_);
}

namespace
{
template <std::uint32_t max_mask> struct mask_os_visitor
{
    std::ostream& os;
    bool number;

    std::ostream& operator()(const std::uint32_t mask_) const
    {
        if (mask_ < max_mask)
        {
            os << '/' << mask_;
        }
        return os;
    }

    template <class ipv_addr_t>
    std::enable_if_t<std::is_same_v<ipv_addr_t, ipv4_addr> || std::is_same_v<ipv_addr_t, ipv6_addr>, std::ostream&>
    operator()(const ipv_addr_t& mask_) const
    {
        if (mask_.is_full())
        {
            return os;
        }
        if (number)
        {
            if (const auto mask_value = mask_to_prefix(mask_); mask_value != invalid_mask)
            {
                os << '/' << mask_value;
                return os;
            }
        }

        os << '/' << mask_;
        return os;
    }
};
} // namespace

std::ostream& to_stream(std::ostream& os_, const ipv4_range& range_, const bool mask_)
{
    os_ << range_.ip;
    return std::visit(mask_os_visitor<ipv4_range::maximum_mask_size>{ .os = os_, .number = mask_ }, range_.mask);
}

std::ostream& to_stream(std::ostream& os_, const ipv6_range& range_, const bool mask_)
{
    os_ << range_.ip;
    return std::visit(mask_os_visitor<ipv6_range::maximum_mask_size>{ .os = os_, .number = mask_ }, range_.mask);
}

namespace
{
struct range_os_visitor
{
    std::ostream& os;
    bool mask;

    std::ostream& operator()(const ipv4_range& range_) const { return to_stream(os, range_, mask); }
    std::ostream& operator()(const ipv6_range& range_) const { return to_stream(os, range_, mask); }
};
} // namespace

std::ostream& gen_to_stream(std::ostream& os_, const ip_range_gen& range_, const bool mask_)
{
    return std::visit(range_os_visitor{ .os = os_, .mask = mask_ }, range_);
}

bool range_less::operator()(const ipv4_range& l_, const ipv4_range& r_) const { return l_ < r_; }
bool range_less::operator()(const ipv6_range& l_, const ipv6_range& r_) const { return l_ < r_; }
bool range_less::operator()(const ip_range_gen& l_, const ip_range_gen& r_) const { return std::visit(*this, l_, r_); }
bool range_less::operator()(const ipv4_range&, const ipv6_range&) const { return true; }
bool range_less::operator()(const ipv6_range&, const ipv4_range&) const { return false; }

namespace
{
struct ipv6_mask_equal
{
    const ipv6_addr& ip;

    bool operator()(const std::uint32_t mask_) const
    {
        const auto mask_ip = create_ipv6_mask(mask_);
        return mask_ip == ip;
    }

    bool operator()(const ipv6_addr& mask_) const { return ip == mask_; }
};
} // namespace

bool operator==(const ipv6_mask_type& l_, const ipv6_addr& r_) { return std::visit(ipv6_mask_equal{ .ip = r_ }, l_); }

bool operator==(const ipv6_addr& l_, const ipv6_mask_type& r_) { return std::visit(ipv6_mask_equal{ .ip = l_ }, r_); }

namespace
{
struct ipv4_mask_equal
{
    const ipv4_addr& ip;

    bool operator()(const std::uint32_t mask_) const
    {
        const auto mask_ip = create_ipv4_mask(mask_);
        return mask_ip == ip;
    }

    bool operator()(const ipv4_addr& mask_) const { return ip == mask_; }
};
} // namespace

bool operator==(const ipv4_mask_type& l_, const ipv4_addr& r_) { return std::visit(ipv4_mask_equal{ .ip = r_ }, l_); }
bool operator==(const ipv4_addr& l_, const ipv4_mask_type& r_) { return std::visit(ipv4_mask_equal{ .ip = l_ }, r_); }

namespace
{
template <class OperT> struct ip_mask_compare
{
    OperT oper;

    // common
    bool operator()(const std::uint32_t l_, const std::uint32_t r_) const { return oper(l_, r_); }
    // IPv4
    bool operator()(const std::uint32_t l_, const ipv4_addr& r_) const
    {
        const auto mask_ip = create_ipv4_mask(l_);
        return oper(mask_ip, r_);
    }
    bool operator()(const ipv4_addr& l_, const std::uint32_t r_) const
    {
        const auto mask_ip = create_ipv4_mask(r_);
        return oper(l_, mask_ip);
    }
    bool operator()(const ipv4_addr& l_, const ipv4_addr& r_) const { return oper(l_, r_); }
    // IPv6
    bool operator()(const std::uint32_t l_, const ipv6_addr& r_) const
    {
        const auto mask_ip = create_ipv6_mask(l_);
        return oper(mask_ip, r_);
    }
    bool operator()(const ipv6_addr& l_, const std::uint32_t r_) const
    {
        const auto mask_ip = create_ipv6_mask(r_);
        return oper(l_, mask_ip);
    }
    bool operator()(const ipv6_addr& l_, const ipv6_addr& r_) const { return oper(l_, r_); }
};
} // namespace

bool equal(const ipv4_mask_type& l_, const ipv4_mask_type& r_)
{
    return std::visit(ip_mask_compare<std::equal_to<>>{}, l_, r_);
}

bool equal(const ipv6_mask_type& l_, const ipv6_mask_type& r_)
{
    return std::visit(ip_mask_compare<std::equal_to<>>{}, l_, r_);
}

bool less(const ipv4_mask_type& l_, const ipv4_mask_type& r_)
{
    return std::visit(ip_mask_compare<std::less<>>{}, l_, r_);
}

bool less(const ipv6_mask_type& l_, const ipv6_mask_type& r_)
{
    return std::visit(ip_mask_compare<std::less<>>{}, l_, r_);
}

} // namespace nstl::net
