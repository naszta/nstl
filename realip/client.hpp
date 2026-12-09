#ifndef _NSTL_REALIP_CLIENT
#define _NSTL_REALIP_CLIENT 1

#include <nstl/socket.hpp>

#include "id_store.hpp"
#include "msg_tools.hpp"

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
// it should be thread safe
using result_cb = std::function<void(const net::ip_addr_gen& ip_, std::chrono::nanoseconds latency_)>;
using is_our_target = std::function<bool(const net::ip_addr_gen& ip_, std::uint16_t port_)>;
using id_checker = std::function<bool(std::string_view id_)>;

class client_group
{
    const net::IpClass _family{ net::IpClass::IpvAll };
    const result_cb& _result;
    const is_our_target _checker;
    const id_checker _id_checker;
    const std::shared_ptr<std::atomic_int> _workers;
    net::socket _fd;
    std::uint16_t _sport{ 0 };
    std::thread _worker;
    std::atomic_bool _running{ false };

public:
    client_group(net::IpClass family_, const result_cb& result_, is_our_target checker_, id_checker id_checker_,
                 std::shared_ptr<std::atomic_int> workers_);
    ~client_group();
    client_group(const client_group&) = delete;
    client_group& operator=(const client_group&) = delete;

    void recv();
    bool sendto(std::span<const char> data_, const net::ip_addr_gen& ip_, std::uint16_t port_);
};

class client
{
    const result_cb _result;
    const std::uint16_t _dport;
    const std::shared_ptr<std::atomic_int> _workers;
    id_store _ids;

    std::vector<net::ipv4_addr> _target4;
    std::vector<net::ipv6_addr> _target6;

    std::optional<client_group> _ip4;
    std::optional<client_group> _ip6;

public:
    client(std::string_view target_, std::uint16_t dport_, result_cb result_,
           net::IpClass family_ = net::IpClass::IpvAll);
    client(const std::vector<net::ip_addr_gen>& target_, std::uint16_t dport_, result_cb result_,
           net::IpClass family_ = net::IpClass::IpvAll);
    ~client();
    client(const client&) = delete;
    client& operator=(const client&) = delete;

    bool send();
    bool check_address(const net::ip_addr_gen& ip_, std::uint16_t port_) const;
    bool message_received(std::string_view id_);
    size_t cleanup(std::chrono::nanoseconds timeout_);
};
} // namespace nstl::realip

#endif
