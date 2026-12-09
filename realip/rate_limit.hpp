#ifndef _NSTL_RATE_LIMIT
#define _NSTL_RATE_LIMIT 1

#include <nstl/ip_tools.hpp>

#include <boost/container/flat_set.hpp>
#include <unordered_map>

#include <chrono>

namespace nstl::realip
{
struct ip_hash_compare
{
    std::size_t operator()(const net::ipv4_addr& val_) const;
    std::size_t operator()(const net::ipv6_addr& val_) const;
    std::size_t operator()(const net::ip_addr_gen& val_) const;
};

class rate_limit
{
public:
    using duration = std::chrono::milliseconds;
    using mono_clock = std::chrono::steady_clock;
    using time_point = mono_clock::time_point;
    using value_type = boost::container::flat_set<time_point, std::less<>>;

private:
    using store4_type = std::unordered_map<net::ipv4_addr, value_type, ip_hash_compare>;
    using store6_type = std::unordered_map<net::ipv6_addr, value_type, ip_hash_compare>;

    const std::ptrdiff_t _ticks{ 0 };
    const net::ipv6_addr _basic_mask;

    duration _duration{ duration::zero() };
    store4_type _store4;
    store6_type _store6;

    bool _handle_value(value_type& value_, bool new_) const;

public:
    rate_limit(std::ptrdiff_t ticks_, duration duration_);
    ~rate_limit();

    rate_limit(const rate_limit&) = delete;
    rate_limit& operator=(const rate_limit&) = delete;

    bool event(const net::ipv4_addr& addr_);
    bool event(const net::ipv6_addr& addr_);
    bool event(const net::ip_addr_gen& addr_);
    bool empty() const;
    size_t clean();
    template <class Rep, class Period>
    bool set_duration(std::chrono::duration<Rep, Period> dur_)
    {
        const auto new_dur = std::chrono::duration_cast<duration>(dur_);
        if (duration::zero() < new_dur)
        {
            this->_duration = new_dur;
            return true;
        }
        return false;
    }
};
} // namespace nstl::realip

#endif
