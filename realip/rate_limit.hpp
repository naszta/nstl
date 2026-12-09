#ifndef _NSTL_RATE_LIMIT
#define _NSTL_RATE_LIMIT 1

#include <nstl/ip_tools.hpp>

#include <oneapi/tbb/concurrent_hash_map.h>

#include <boost/container/flat_set.hpp>

#include <chrono>

namespace nstl::realip
{
struct tbb_hash_compare
{
    std::size_t hash(const net::ip_addr_gen& val_) const;
    bool equal(const net::ip_addr_gen& l_, const net::ip_addr_gen& r_) const;
};

class rate_limit
{
    using mono_clock = std::chrono::steady_clock;
    using time_point = mono_clock::time_point;
    using value_type = boost::container::flat_set<time_point, std::less<>>;
    using store_type = tbb::concurrent_hash_map<net::ip_addr_gen, value_type, tbb_hash_compare>;

    const std::ptrdiff_t _ticks{ 0 };
    const std::chrono::milliseconds _duration{ std::chrono::milliseconds::zero() };

    store_type _store;

public:
    rate_limit(std::ptrdiff_t ticks_, std::chrono::milliseconds duration_);
    ~rate_limit();

    rate_limit(const rate_limit&) = delete;
    rate_limit& operator=(const rate_limit&) = delete;

    bool event(const net::ip_addr_gen& addr_);
    bool empty() const;
    size_t clean();
};
} // namespace nstl::realip

#endif
