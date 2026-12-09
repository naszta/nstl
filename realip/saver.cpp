#include "saver.hpp"

#include <nstl/exception.hpp>

#include <format>
#include <iterator>

namespace fs = std::filesystem;

namespace nstl::realip
{
void saver::worker(std::ofstream file_)
{
    data_type data;

    while (true)
    {
        _queue.pop(data);
        if (data.has_value()) [[likely]]
        {
            const auto& item = data.value();

            std::format_to(std::ostream_iterator<char>{ file_ }, "{:%FT%TZ}", std::get<time_point>(item));
            file_ << ',';
            net::to_stream(file_, std::get<net::ip_addr_gen>(item));
            file_ << ',';
            file_ << (std::get<bool>(item) ? '1' : '0');
            file_ << '\n';
        }
        else
        {
            file_.flush();
            return;
        }
    }
}

saver::saver(const fs::path& path_)
{
    NSTL2_THROW_EXCEPTION_IF(path_.empty(), "Path must not be empty");
    const auto new_file = !fs::exists(path_);
    std::ofstream file{path_, std::ios_base::out | std::ios_base::binary | std::ios_base::app };
    NSTL2_THROW_EXCEPTION_IF(!file.is_open(), path_ << " cannot be opened for write");
    if (new_file)
    {
        file << "time,address,success" << std::endl;
    }
    _queue.set_capacity(10000);
    _up = true;
    _runner = std::thread{ &saver::worker, this, std::move(file) };
}

saver::~saver() { this->stop(); }

bool saver::stop()
{
    if (_up.exchange(false))
    {
        _queue.emplace(std::nullopt);
        _runner.join();
        return true;
    }
    return false;
}

bool saver::push(const net::ipv4_addr& addr_, bool success_)
{
    if (_up.load(std::memory_order::relaxed))[[likely]]
    {
        data_type data;
        data.emplace(std::chrono::system_clock::now(), addr_, success_);
        return _queue.try_push(std::move(data));
    }
    return false;
}

bool saver::push(const net::ipv6_addr& addr_, bool success_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type data;
        data.emplace(std::chrono::system_clock::now(), addr_, success_);
        return _queue.try_push(std::move(data));
    }
    return false;
}

bool saver::push(const net::ip_addr_gen& addr_, bool success_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type data;
        data.emplace(std::chrono::system_clock::now(), addr_, success_);
        return _queue.try_push(std::move(data));
    }
    return false;
}
}
