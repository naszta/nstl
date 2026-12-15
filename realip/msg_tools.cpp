#include "msg_tools.hpp"

#include <nstl/exception.hpp>
#include <nstl/version.hpp>

#include <boost/endian/conversion.hpp>

#include <cstring>
#include <random>

// clang-format off
/*
Payload:
|                                                Request: total 128 bytes                                                                                       |
| fix 32 bit req. header | 32 byte random number | 8 byte unix epoch nanos |the rest filled with 0s                                                             |
|                      header      44 bytes                                |                  payload  84 bytes                                                 |

|                                                Response: total 128 bytes                                                                                      |
| fix 32 bit resp header | 32 byte random number | 8 byte unix epoch nanos | 1 byte: IP size in bytes 4/16 | 4 or 16 bytes IP address | the rest filled with 0s |
|                      header      44 bytes                                |            payload  84 bytes                                                       |
*/
// clang-format on

namespace nstl::realip
{
void msg_random(const std::span<char, msg_hdr_random> target_)
{
    thread_local std::random_device rd;

    for (size_t idx = 0; idx < target_.size(); idx += sizeof(std::random_device::result_type))
    {
        const auto value = rd();
        std::memcpy(target_.data() + idx, &value,
                    std::min(sizeof(std::random_device::result_type), target_.size() - idx));
    }
}

void msg_time(const std::span<char, msg_hdr_time> target_)
{
    const time_point now{ std::chrono::system_clock::now() };
    const std::int64_t value = boost::endian::native_to_big(now.time_since_epoch().count());
    std::memcpy(target_.data(), &value, msg_hdr_time);
}

void msg_os(char& tgt_) { tgt_ = os_char(); }

msg_type msg_payload(const bool new_)
{
    static_assert(request_space <= message_size, "Invalid request result buffer");
    static_assert(response_space <= message_size, "Invalid response result buffer");

    const auto hdr_payload = boost::endian::native_to_big(request_hdr_value);

    msg_type retval;
    std::memset(retval.data(), 0, retval.size());
    std::memcpy(retval.data(), &hdr_payload, msg_hdr_fixed);
    if (new_)
    {
        msg_random(std::span<char, msg_hdr_random>{ retval.data() + msg_hdr_fixed, msg_hdr_random });
        msg_time(std::span<char, msg_hdr_time>{ retval.data() + msg_hdr_fixed + msg_hdr_random, msg_hdr_time });
        msg_os(retval[msg_hdr_full_size]);
    }
    return retval;
}

std::string_view random_part(std::span<const char> src_)
{
    NSTL2_THROW_EXCEPTION_IF(src_.size() < msg_hdr_full_size, "message size must be at least " << msg_hdr_full_size);
    return std::string_view{ src_.data() + msg_hdr_fixed, msg_hdr_random };
}

time_point time_part(std::span<const char> src_)
{
    NSTL2_THROW_EXCEPTION_IF(src_.size() < msg_hdr_full_size, "message size must be at least " << msg_hdr_full_size);
    std::int64_t mono_time = 0;
    std::memcpy(&mono_time, src_.data() + msg_hdr_fixed + msg_hdr_random, msg_hdr_time);
    return time_point{ std::chrono::nanoseconds{ boost::endian::big_to_native(mono_time) } };
}

char os_part(std::span<const char> src_)
{
    NSTL2_THROW_EXCEPTION_IF(src_.size() < msg_hdr_full_size + 1,
                             "message size must be at least " << msg_hdr_full_size + 1);
    return src_[msg_hdr_full_size];
}
} // namespace nstl::realip
