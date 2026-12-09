#include "rate_limit.hpp"

#include <nstl/exception.hpp>

#include <boost/functional/hash.hpp>

#include <random>

namespace nstl::realip
{
namespace
{
constexpr size_t max_ips = 1000000;

size_t get_seed()
{
    static const size_t random_start = std::random_device{}();
    return random_start;
}
} // namespace

std::size_t ip_hash_compare::operator()(const net::ipv4_addr& ip_) const
{
    size_t start_seed = get_seed();
    boost::hash_range(start_seed, ip_.begin(), ip_.end());
    return start_seed;
}

std::size_t ip_hash_compare::operator()(const net::ipv6_addr& ip_) const
{
    size_t start_seed = get_seed();
    boost::hash_range(start_seed, ip_.begin(), ip_.end());
    return start_seed;
}

std::size_t ip_hash_compare::operator()(const net::ip_addr_gen& ip_) const { return std::visit(*this, ip_); }

bool rate_limit::_handle_value(value_type& value_, const bool new_) const
{
    const auto now = rate_limit::mono_clock::now();
    if (new_)
    {
        value_.emplace_hint(value_.end(), now);
        return true;
    }
    value_.erase(value_.begin(), value_.upper_bound(now - _duration));
    if (_ticks <= static_cast<std::ptrdiff_t>(value_.size()))
    {
        return false;
    }
    value_.emplace_hint(value_.end(), now);
    return true;
}

rate_limit::rate_limit(std::ptrdiff_t ticks_, duration duration_)
    : _ticks{ ticks_ }, _basic_mask{ net::create_ipv6_mask(64) }, _duration{ duration_ }
{
    NSTL2_THROW_EXCEPTION_IF(_ticks <= 0, "ticks must be greater than 0");
    NSTL2_THROW_EXCEPTION_IF(_duration <= duration::zero(), "duration must be greater than 0");
}

rate_limit::~rate_limit() = default;

bool rate_limit::event(const net::ipv4_addr& addr_)
{
    const auto [itr, inserted] = _store4.try_emplace(addr_);
    if (inserted && max_ips < _store4.size())
    {
        _store4.erase(itr);
        return false;
    }
    return _handle_value(itr->second, inserted);
}

bool rate_limit::event(const net::ipv6_addr& addr_)
{
    net::ipv6_addr real_address;
    net::and_arrays(addr_, _basic_mask, real_address);
    const auto [itr, inserted] = _store6.try_emplace(real_address);
    if (inserted && max_ips < _store6.size())
    {
        _store6.erase(itr);
        return false;
    }
    return _handle_value(itr->second, inserted);
}

bool rate_limit::event(const net::ip_addr_gen& addr_)
{
    if (const auto ip4ptr = std::get_if<net::ipv4_addr>(&addr_))
    {
        return this->event(*ip4ptr);
    }
    if (const auto ip6ptr = std::get_if<net::ipv6_addr>(&addr_))
    {
        return this->event(*ip6ptr);
    }
    return false;
}

bool rate_limit::empty() const { return _store4.empty() && _store6.empty(); }

namespace
{
std::pair<size_t, bool> clean_up_value(rate_limit::value_type& value_, const rate_limit::time_point& from_)
{
    const auto itr = value_.upper_bound(from_);
    if (itr == value_.end())
    {
        return std::make_pair(value_.size(), true);
    }
    else
    {
        const auto removed = std::distance(value_.begin(), itr);
        value_.erase(value_.begin(), itr);
        return std::make_pair(static_cast<size_t>(removed), false);
    }
}

template <class KeyT>
size_t clean_up(std::unordered_map<KeyT, rate_limit::value_type, ip_hash_compare>& data_, const rate_limit::time_point& from_)
{
    size_t retval = 0;
    for (auto itr = data_.begin(); itr != data_.end();)
    {
        const auto [items, deleted] = clean_up_value(itr->second, from_);
        retval += items;
        if (deleted)
        {
            itr = data_.erase(itr);
        }
        else
        {
            ++itr;
        }
    }
    return retval;
}
}

size_t rate_limit::clean() {
    const auto now = rate_limit::mono_clock::now();
    const auto from = now - _duration;
    return clean_up(_store4, from) + clean_up(_store6, from);
}
}
