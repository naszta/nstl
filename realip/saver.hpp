#ifndef _NSTL_REALIP_SAVER
#define _NSTL_REALIP_SAVER 1

#include <nstl/ip_tools.hpp>

#include <oneapi/tbb/concurrent_queue.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <optional>
#include <thread>
#include <tuple>

namespace nstl::realip
{
class saver
{
public:
    using duration = std::chrono::nanoseconds;
    using time_point = std::chrono::sys_time<duration>;
    using data_type = std::tuple<time_point, net::ip_addr_gen, bool>;
    using data_type_opt = std::optional<data_type>;
    using store_type = tbb::concurrent_bounded_queue<data_type_opt>;

private:
    std::atomic_bool _up{ false };
    std::thread _runner;
    store_type _queue;

    void worker(std::ofstream file_);

    bool stop();

public:
    explicit saver(const std::filesystem::path& path_);
    ~saver();
    saver(const saver&) = delete;
    saver& operator=(const saver&) = delete;

    bool push(const net::ipv4_addr& addr_, bool success_);
    bool push(const net::ipv6_addr& addr_, bool success_);
    bool push(const net::ip_addr_gen& addr_, bool success_);
};
}

#endif
