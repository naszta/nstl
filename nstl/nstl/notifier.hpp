#ifndef _NSTL_NOTIFIER
#define _NSTL_NOTIFIER

#include <nstl/logging.hpp>

#include <oneapi/tbb/concurrent_queue.h>

#include <atomic>
#include <memory>
#include <optional>
#include <thread>

namespace nstl
{
class notifier : public std::enable_shared_from_this<notifier>
{
protected:
    log::level::values _level{ log::level::values::Warning };

public:
    explicit notifier(log::level::values level_ = log::level::values::Warning);
    virtual ~notifier();
    notifier(const notifier&) = delete;
    notifier& operator=(const notifier&) = delete;

    virtual bool event(log::level::values level, std::string_view line) = 0;
};

class one_thread_notifier : public notifier
{
    using data_type = std::optional<std::pair<log::level::values, std::string>>;
    using store_type = tbb::concurrent_bounded_queue<data_type>;

    std::atomic_bool _up{ false };
    store_type _queue;
    std::thread _runner;

    virtual void safe_event(log::level::values level, std::string_view line) noexcept = 0;

    void worker();

protected:
    bool stop();
    bool start();
    one_thread_notifier(log::level::values level_, std::defer_lock_t);

public:
    explicit one_thread_notifier(log::level::values level_ = log::level::values::Warning);
    // derived classes must call stop() in destructor
    ~one_thread_notifier() override;

    bool event(log::level::values level, std::string_view line) override;
    bool is_up() const;
};

} // namespace nstl

#endif
