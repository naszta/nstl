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
class rate_limit;

class server_group
{
    const std::uint16_t _dport{ 0 };
    const std::shared_ptr<stats> _stats;
    const std::shared_ptr<saver> _saver;
    const std::shared_ptr<rate_limit> _rate_limt;
    net::socket _fd;
    std::thread _worker;
    std::atomic_bool _running{ false };

public:
    server_group(nstl::net::IpClass family_, std::uint16_t port_, std::shared_ptr<stats> stats_,
                 std::shared_ptr<saver> saver_, std::shared_ptr<rate_limit> rate_limt_);
    ~server_group();
    server_group(const server_group&) = delete;
    server_group& operator=(const server_group&) = delete;

    void recv();
};

class server
{
    std::shared_ptr<stats> _stats;
    std::optional<server_group> _ip4;
    std::optional<server_group> _ip6;

public:
    explicit server(std::uint16_t port_, net::IpClass family_ = net::IpClass::IpvAll,
                    std::shared_ptr<saver> saver_ = nullptr, std::shared_ptr<rate_limit> rate_limt_ = nullptr);
    std::shared_ptr<const stats> get_stats() const { return _stats; }
};

} // namespace nstl::realip

#endif
