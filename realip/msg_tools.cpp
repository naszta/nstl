#include "msg_tools.hpp"

#include <cstring>

#ifdef _WIN32
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#endif

#include <random>

// clang-format off
/*
Payload:
|                                                Request: total 128 bytes                                                        |
| fix 32 bit header | 32 byte random number | the rest filled with 0s                                                            |

|                                                Response: total 128 bytes                                                       |
| fix 32 bit header | 32 byte random number | 1 byte: IP size in bytes 4/16 | 4 or 16 bytes IP address | the rest filled with 0s |
*/
// clang-format on

namespace nstl::realip
{
void msg_random(std::span<char> target_)
{
    thread_local std::random_device rd;

    for (size_t idx = 0; idx < target_.size(); idx += sizeof(std::random_device::result_type))
    {
        const auto value = rd();
        std::memcpy(target_.data() + idx, &value,
                    std::min(sizeof(std::random_device::result_type), target_.size() - idx));
    }
}

msg_type msg_payload(const bool random_)
{
    static_assert(required_space <= message_size, "Invalid result buffer");

    const auto hdr_payload = htonl(request_hdr_value);

    msg_type retval;
    std::memset(retval.data(), 0, retval.size());
    std::memcpy(retval.data(), &hdr_payload, msg_hdr_fixed);
    if (random_)
    {
        msg_random(std::span{ retval.data() + msg_hdr_fixed, msg_hdr_random });
    }
    return retval;
}

std::string_view random_part(std::span<const char> src_)
{
    NSTL2_THROW_EXCEPTION_IF(src_.size() < msg_hdr_full_size, "message size must be at least " << msg_hdr_full_size);
    return std::string_view{ src_.data() + msg_hdr_fixed, msg_hdr_random };
}
} // namespace nstl::realip
