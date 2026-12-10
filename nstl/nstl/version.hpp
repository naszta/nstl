#ifndef _NSTL_VERSION_HPP
#define _NSTL_VERSION_HPP 1

#include <string_view>

namespace nstl
{
std::string_view version();
std::string_view long_version();
constexpr char os_char()
{
#ifdef _WIN32
    return 'W';
#elif defined(__linux__)
    return 'L';
#elif defined(__APPLE__)
    return 'M';
#else
    return 'O';
#endif
}
} // namespace nstl

#endif
