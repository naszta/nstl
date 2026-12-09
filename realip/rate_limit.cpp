#include "rate_limit.hpp"

#include <nstl/exception.hpp>

#include <boost/functional/hash.hpp>

namespace nstl::realip
{
namespace
{
struct array_hash
{
	template <size_t ip_size>
	size_t operator()(const net::ip_addr_base<ip_size>& ip_) const
	{
        return boost::hash_range(ip_.begin(), ip_.end());
	}
};
}

std::size_t tbb_hash_compare::hash(const net::ip_addr_gen& val_) const { return std::visit(array_hash{}, val_); }

bool tbb_hash_compare::equal(const net::ip_addr_gen& l_, const net::ip_addr_gen& r_) const { return l_ == r_; }

rate_limit::rate_limit(std::ptrdiff_t ticks_, std::chrono::milliseconds duration_)
    : _ticks{ ticks_ }, _duration{ duration_ }
{
    NSTL2_THROW_EXCEPTION_IF(_ticks <= 0, "ticks must be greater than 0");
    NSTL2_THROW_EXCEPTION_IF(_duration <= std::chrono::milliseconds::zero(), "duration must be greater than 0");
}

rate_limit::~rate_limit() = default;

bool rate_limit::event(const net::ip_addr_gen& addr_)
{
	const auto now = mono_clock::now();
	store_type::accessor accessor;
    if (_store.insert(accessor, addr_))
	{
        accessor->second.emplace_hint(accessor->second.end(), now);
        return true;
	}
    const auto from = now - _duration;
	const auto itr = accessor->second.upper_bound(from);
    const auto count = std::distance(itr, accessor->second.end());
    if (_ticks <= count)
    {
        return false;
    }
    accessor->second.emplace_hint(accessor->second.end(), now);
    return true;
}

bool rate_limit::empty() const { return _store.empty(); }

size_t rate_limit::clean()
{
    std::vector<net::ip_addr_gen> keys;
    keys.reserve(_store.size());
    for (const auto& [ip, _] : _store)
    {
        keys.push_back(ip);
    }

	const auto now = mono_clock::now();
    const auto from = now - _duration;

    size_t retval = 0;

    for (const auto& ip : keys)
    {
        store_type::accessor accessor;
        if (_store.find(accessor, ip))
        {
            const auto itr = accessor->second.upper_bound(from);
            if (itr == accessor->second.end())
            {
                retval += accessor->second.size();
                _store.erase(accessor);
                continue;
            }
            retval += std::distance(accessor->second.begin(), itr);
            accessor->second.erase(accessor->second.begin(), itr);
        }
    }
    return retval;
}
}
