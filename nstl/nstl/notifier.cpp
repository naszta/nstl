#include "notifier.hpp"
#include "scope_exit.hpp"

#include <cassert>

namespace nstl
{
notifier::notifier(const log::level::values level_) : _level{ level_ } {}
notifier::~notifier() = default;

bool one_thread_notifier::stop()
{
    if (_up.exchange(false))
    {
        _queue.emplace(std::nullopt);
        _runner.join();
        return true;
    }
    return false;
}

bool one_thread_notifier::start()
{
    if (!_up.exchange(true))
    {
        _runner = std::thread{ &one_thread_notifier::worker, this };
        return true;
    }
    return false;
}

bool one_thread_notifier::is_up() const { return _up; }

one_thread_notifier::one_thread_notifier(const log::level::values level_) : notifier{ level_ } { this->start(); }

one_thread_notifier::one_thread_notifier(log::level::values level_, std::defer_lock_t) : notifier{ level_ } {}

one_thread_notifier::~one_thread_notifier() { assert(!_up && "derived classes must call stop() in its destructor"); }

void one_thread_notifier::worker()
{
    const auto cleanup = on_scope_exit([this]() { _up.store(false); });
    data_type data;

    while (true)
    {
        _queue.pop(data);
        if (data.has_value()) [[likely]]
        {
            this->safe_event(data->first, data->second);
        }
        else
        {
            return;
        }
    }
}

bool one_thread_notifier::event(const log::level::values level, const std::string_view line)
{
    if (level < _level)
    {
        return true;
    }
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        return _queue.try_emplace(std::make_pair(level, std::string{ line.data(), line.size() }));
    }
    return false;
}
} // namespace nstl
