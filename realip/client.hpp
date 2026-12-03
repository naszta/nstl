#ifndef _NSTL_REALIP_CLIENT
#define _NSTL_REALIP_CLIENT 1

#include "fwd.hpp"

#include <nstl/ip_tools.hpp>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>
#include <thread>

namespace nstl::realip
{
using result_cb = std::function<void(const net::ip_addr_gen& ip_)>;

class client_group
{
    const int _family{ 0 };
    const result_cb& _result;
    std::shared_ptr<std::atomic_int> _workers;
    SOCKET _sockfd{ INVALID_SOCKET };
    std::uint16_t _sport{ 0 };
    std::thread _worker;
    std::atomic_bool _running{ false };

public:
    client_group(int family_, std::optional<std::uint16_t> sport_,
        const result_cb& result_,
        std::shared_ptr<std::atomic_int> workers_);
    ~client_group();
    client_group(const client_group&) = delete;
    client_group& operator=(const client_group&) = delete;

    void recv();
    SOCKET get() const { return _sockfd; }
};

class client
{
    const result_cb _result;
    const std::uint16_t _dport;
    const std::shared_ptr<std::atomic_int> _workers;
    std::vector<net::ipv4_addr> _target4;
    std::vector<net::ipv6_addr> _target6;

    std::optional<client_group> _ip4;
    std::optional<client_group> _ip6;

public:
    client(std::string_view target_, result_cb result_, std::uint16_t dport_,
        std::optional<std::uint16_t> sport4_ = std::nullopt,
        std::optional<std::uint16_t> sport6_ = std::nullopt);
    client(const std::vector<net::ip_addr_gen>& target_, result_cb result_, std::uint16_t dport_,
           std::optional<std::uint16_t> sport4_ = std::nullopt, std::optional<std::uint16_t> sport6_ = std::nullopt);
    ~client();
    client(const client&) = delete;
    client& operator=(const client&) = delete;

    bool send();
};
}

#endif
