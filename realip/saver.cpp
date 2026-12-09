#include "saver.hpp"

#include <nstl/exception.hpp>
#include <nstl/scope_exit.hpp>

#include <format>
#include <iterator>

namespace fs = std::filesystem;

namespace nstl::realip
{
namespace
{
std::ostream& to_stream(std::ostream& os_, const saver::data_type& data_)
{
    std::format_to(std::ostream_iterator<char>{ os_ }, "{:%FT%TZ}", std::get<saver::time_point>(data_));
    os_ << ',';
    net::to_stream(os_, std::get<net::ip_addr_gen>(data_));
    os_ << ',';
    os_ << (std::get<bool>(data_) ? '1' : '0');
    os_ << '\n';
    return os_;
}
}

void saver::worker(std::ofstream file_)
{
    data_type_opt data;
    const auto final_flush = on_scope_exit([&file_]() { file_.flush(); });
    while (true)
    {
        _queue.pop(data);
        do
        {
            if (!data.has_value())[[unlikely]]
            {
                return;
            }
            to_stream(file_, data.value());
        }
        while (_queue.try_pop(data));
        file_.flush();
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
        data_type data{ std::chrono::system_clock::now(), addr_, success_ };
        return _queue.try_emplace(std::move(data));
    }
    return false;
}

bool saver::push(const net::ipv6_addr& addr_, bool success_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type data{ std::chrono::system_clock::now(), addr_, success_ };
        return _queue.try_emplace(std::move(data));
    }
    return false;
}

bool saver::push(const net::ip_addr_gen& addr_, bool success_)
{
    if (_up.load(std::memory_order::relaxed)) [[likely]]
    {
        data_type data{ std::chrono::system_clock::now(), addr_, success_ };
        return _queue.try_emplace(std::move(data));
    }
    return false;
}
}
