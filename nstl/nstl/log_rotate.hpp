#ifndef _NSTL_LOG_ROTATE
#define _NSTL_LOG_ROTATE 1

#include <cstdint>
#include <filesystem>
#include <limits>

namespace nstl
{
bool log_rotate(const std::filesystem::path& file_, std::uint32_t max_files_ = std::numeric_limits<std::uint32_t>::max());
}

#endif
