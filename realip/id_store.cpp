#include "id_store.hpp"

#include <mutex>

namespace nstl::realip
{
id_store::id_store() = default;
id_store::~id_store() = default;

id_store::id_store(const id_store& other_)
{
    std::shared_lock sl{ other_._lock };
    _data = other_._data;
}

id_store& id_store::operator=(const id_store& other_)
{
    if (this != &other_)
    {
        std::shared_lock sl{ other_._lock, std::defer_lock };
        std::unique_lock ul{ _lock, std::defer_lock };
        std::lock(sl, ul);
        _data = other_._data;
    }
    return *this;
}

id_store::id_store(id_store&& other_) noexcept
{
    std::lock_guard lg{ other_._lock };
    _data.swap(other_._data);
}

id_store& id_store::operator=(id_store&& other_) noexcept
{
    if (this != &other_)
    {
        std::scoped_lock sl{ _lock, other_._lock };
        _data = std::move(other_._data);
    }
    return *this;
}

bool id_store::push(std::string val_)
{
    std::lock_guard lg{ _lock };
    return _data.try_emplace(std::move(val_), std::chrono::steady_clock::now()).second;
}

bool id_store::empty() const
{
    std::shared_lock sl{ _lock };
    return _data.empty();
}

bool id_store::contains(const std::string_view view_) const
{
    std::shared_lock sl{ _lock };
    return _data.contains(view_);
}

bool id_store::erase(const std::string_view view_)
{
    std::lock_guard lg{ _lock };
    if (const auto itr = _data.find(view_); itr != _data.end())
    {
        _data.erase(itr);
        return true;
    }
    return false;
}

size_t id_store::erase(const std::chrono::nanoseconds duration_)
{
    if (duration_ <= std::chrono::nanoseconds::zero())
    {
        return 0;
    }
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard lg{ _lock };
    size_t removed = 0;

    for (auto itr = _data.cbegin(); itr != _data.cend();)
    {
        if (duration_ < now - itr->second)
        {
            itr = _data.erase(itr);
            ++removed;
        }
        else
        {
            ++itr;
        }
    }

    return removed;
}

} // namespace nstl::realip