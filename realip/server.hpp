#ifndef _NSTL_REALIP_SERVER
#define _NSTL_REALIP_SERVER 1

#include <nstl/ip_class.hpp>
#include <nstl/socket.hpp>

#include <atomic>
#include <cstdint>
#include <memory>
#include <thread>
#include <optional>

namespace nstl::realip
{
class saver;
class stats;
struct config;

class server
{
    const std::uint16_t _dport{ 0 };
    const std::shared_ptr<stats> _stats;
    const std::shared_ptr<saver> _saver;
    const std::shared_ptr<const config> _config;
    net::socket _fd;
    std::thread _worker;
    std::atomic_bool _running{ false };

public:
    server(nstl::net::IpClass family_, std::uint16_t port_, std::shared_ptr<saver> saver_ = nullptr,
           std::shared_ptr<const config> config_ = nullptr);
    ~server();
    server(const server&) = delete;
    server& operator=(const server&) = delete;

    void recv();
    std::shared_ptr<const stats> get_stats() const { return _stats; }
};

} // namespace nstl::realip

#endif
