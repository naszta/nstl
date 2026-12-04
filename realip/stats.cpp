#include "stats.hpp"

#include <ostream>

namespace nstl::realip
{
std::ostream& operator<<(std::ostream& os_, const stats& stats_)
{
    const auto success = stats_._success.load(std::memory_order::relaxed);
    const auto all = stats_._all.load(std::memory_order::relaxed);
    os_ << success << '/' << all;
    return os_;
}
} // namespace nstl::realip
