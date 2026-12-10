#include "saver.hpp"

#include <nstl/exception.hpp>
#include <nstl/scope_exit.hpp>

#include <format>
#include <iterator>

namespace fs = std::filesystem;

namespace nstl::realip
{
struct saver_data_type
{
    saver::time_point server_time;
    net::ip_addr_gen ip_address;
    bool success{ false };
    saver::time_point client_time;
    char os_ch{ '\0' };

    std::ostream& to_stream(std::ostream& os_) const;
};

std::ostream& saver_data_type::to_stream(std::ostream& os_) const
{
    const auto latency = std::chrono::duration_cast<std::chrono::microseconds>(server_time - client_time);

    std::format_to(std::ostream_iterator<char>{ os_ }, "{:%FT%TZ}", server_time);
    os_ << ',';
    net::to_stream(os_, ip_address);
    os_ << ',';
    os_ << (success ? '1' : '0');
    os_ << ',';
    std::format_to(std::ostream_iterator<char>{ os_ }, "{:%FT%TZ}", client_time);
    os_ << ',';
    os_ << latency.count();
    os_ << ',';
    switch (os_ch)
    {
    case 'W':
        os_ << "Win";
        break;
    case 'L':
        os_ << "Linux";
        break;
    case 'M':
        os_ << "Mac";
        break;
    case 'O':
        os_ << "Other";
        break;
    default:
        os_ << "Unknown";
    }
    os_ << '\n';
    return os_;
}

void saver::worker(std::ofstream file_)
{
    data_type_ptr data;
    const auto final_flush = on_scope_exit([&file_]() { file_.flush(); });
    while (true)
    {
        _queue.pop(data);
        do
        {
            if (!data) [[unlikely]]
            {
                return;
            }
            data->to_stream(file_);
        } while (_queue.try_pop(data));
        file_.flush();
    }
}

saver::saver(const fs::path& path_)
{
    NSTL2_THROW_EXCEPTION_IF(path_.empty(), "Path must not be empty");
    const auto new_file = !fs::exists(path_);
    std::ofstream file{ path_, std::ios_base::out | std::ios_base::binary | std::ios_base::app };
    NSTL2_THROW_EXCEPTION_IF(!file.is_open(), path_ << " cannot be opened for write");
    if (new_file)
    {
        file << "srv_time,address,success,client_time,latency_us,os" << std::endl;
    }
    // no limit on file: we have limit on ticking rate
    // _queue.set_capacity(10000);
    _up = true;
    _runner = std::thread{ &saver::worker, this, std::move(file) };
}

saver::~saver() { this->stop(); }

bool saver::stop()
{
    if (_up.exchange(false))
    {
        _queue.emplace(nullptr);
        _runner.join();
        return true;
    }
    return false;
}

bool saver::push(const net::ipv4_addr& addr_, bool success_, time_point client_tp_, const char os_ch_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type_ptr ptr =
            std::make_shared<saver_data_type>(saver_data_type{ .server_time = std::chrono::system_clock::now(),
                                                               .ip_address = addr_,
                                                               .success = success_,
                                                               .client_time = client_tp_,
                                                               .os_ch = os_ch_ });
        return _queue.try_push(std::move(ptr));
    }
    return false;
}

bool saver::push(const net::ipv6_addr& addr_, bool success_, time_point client_tp_, const char os_ch_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type_ptr ptr =
            std::make_shared<saver_data_type>(saver_data_type{ .server_time = std::chrono::system_clock::now(),
                                                               .ip_address = addr_,
                                                               .success = success_,
                                                               .client_time = client_tp_,
                                                               .os_ch = os_ch_ });
        return _queue.try_push(std::move(ptr));
    }
    return false;
}

bool saver::push(const net::ip_addr_gen& addr_, bool success_, time_point client_tp_, const char os_ch_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type_ptr ptr =
            std::make_shared<saver_data_type>(saver_data_type{ .server_time = std::chrono::system_clock::now(),
                                                               .ip_address = addr_,
                                                               .success = success_,
                                                               .client_time = client_tp_,
                                                               .os_ch = os_ch_ });
        return _queue.try_push(std::move(ptr));
    }
    return false;
}
} // namespace nstl::realip
