#ifndef _NSTL_STATS
#define _NSTL_STATS 1

#include <atomic>
#include <iosfwd>

namespace nstl::realip
{
class stats
{
    std::atomic_uint64_t _all{ 0 };
    std::atomic_uint64_t _success{ 0 };

public:
    stats() = default;
    void new_msg() { ++_all; }
    void done() { ++_success; }

    friend std::ostream& operator<<(std::ostream& os_, const stats& stats_);
};
} // namespace nstl::realip
#endif
