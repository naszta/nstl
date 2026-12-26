#include "utf8.hpp"
#include "exception.hpp"

#ifdef _WIN32
#include <Windows.h>
#else
#include <iconv.h>
#include <limits>
#endif

namespace nstl
{
#ifdef _WIN32
size_t wide_to_utf8(const std::wstring_view view_, std::string& tgt_)
{
    if (view_.empty())
    {
        return 0;
    }
    const auto size =
        ::WideCharToMultiByte(CP_UTF8, 0, view_.data(), static_cast<int>(view_.size()), nullptr, 0, nullptr, nullptr);
    NSTL2_THROW_EXCEPTION_IF(size < 0, "Failed to convert wide to UTF8");
    const auto pos = tgt_.size();
    tgt_.resize(pos + size, '\0');
    NSTL2_THROW_EXCEPTION_IF(::WideCharToMultiByte(CP_UTF8, 0, view_.data(), static_cast<int>(view_.size()),
                                                   tgt_.data() + pos, size, nullptr, nullptr) <= 0,
                             "wstring_view failed to convert to string");
    return size;
}

size_t utf8_to_wide(const std::string_view view_, std::wstring& tgt_)
{
    if (view_.empty())
    {
        return 0;
    }
    const auto size = ::MultiByteToWideChar(CP_UTF8, 0, view_.data(), static_cast<int>(view_.size()), nullptr, 0);
    NSTL2_THROW_EXCEPTION_IF(size < 0, "Failed to convert UTF8 to wide (val: " << view_ << '\"');
    const auto pos = tgt_.size();
    tgt_.resize(pos + size, L'\0');
    NSTL2_THROW_EXCEPTION_IF(
        ::MultiByteToWideChar(CP_UTF8, 0, view_.data(), static_cast<int>(view_.size()), tgt_.data() + pos, size) <= 0,
        "string_view failed to convert to wstring");
    return size;
}
#else
namespace
{
static const auto invalid = reinterpret_cast<iconv_t>(-1);

#ifdef __APPLE__
#define WIDE_NAME "UTF-32LE"
#else
#define WIDE_NAME "WCHAR_T"
#endif

class iconv_to_utf8
{
    iconv_t _cd;

    iconv_to_utf8() : _cd{ ::iconv_open("UTF-8", WIDE_NAME) }
    {
        NSTL2_THROW_EXCEPTION_IF(_cd == invalid, "iconv_open failed");
    }
    ~iconv_to_utf8() { ::iconv_close(_cd); }

public:
    static iconv_t instance()
    {
        thread_local iconv_to_utf8 ins;
        return ins._cd;
    }
};

class iconv_to_wide
{
    iconv_t _cd;

    iconv_to_wide() : _cd{ ::iconv_open(WIDE_NAME, "UTF-8") }
    {
        NSTL2_THROW_EXCEPTION_IF(_cd == invalid, "iconv_open failed");
    }
    ~iconv_to_wide() { ::iconv_close(_cd); }

public:
    static iconv_t instance()
    {
        thread_local iconv_to_wide ins;
        return ins._cd;
    }
};
} // namespace

size_t wide_to_utf8(const std::wstring_view view_, std::string& tgt)
{
    constexpr size_t max_utf8_size = 4;
    if (view_.empty())
    {
        return 0;
    }
    const auto cd = iconv_to_utf8::instance();

    char* in = const_cast<char*>(reinterpret_cast<const char*>(view_.data()));
    std::size_t inleft = view_.size() * sizeof(wchar_t);

    const auto pos = tgt.size();

    tgt.resize(pos + view_.size() * max_utf8_size, '\0');
    char* outp = tgt.data() + pos;
    std::size_t outleft = view_.size() * max_utf8_size;

    NSTL2_THROW_EXCEPTION_IF(::iconv(cd, &in, &inleft, &outp, &outleft) == std::numeric_limits<size_t>::max(),
                             "wchar_t to char conversion failed");

    tgt.resize(tgt.size() - outleft);

    return tgt.size() - pos;
}
size_t utf8_to_wide(const std::string_view view_, std::wstring& tgt)
{
    if (view_.empty())
    {
        return 0;
    }
    const auto cd = iconv_to_wide::instance();
    char* in = const_cast<char*>(view_.data());
    std::size_t inleft = view_.size();

    const auto pos = tgt.size();
    tgt.resize(tgt.size() + view_.size(), L'\0');

    char* outp = reinterpret_cast<char*>(tgt.data() + pos);
    std::size_t outleft = view_.size() * sizeof(wchar_t);

    NSTL2_THROW_EXCEPTION_IF(::iconv(cd, &in, &inleft, &outp, &outleft) == std::numeric_limits<size_t>::max(),
                             view_ << " cannot be converted");
    const auto to_remove = outleft / sizeof(wchar_t);
    NSTL2_THROW_EXCEPTION_IF(tgt.size() < to_remove, "We have an issue");
    tgt.resize(tgt.size() - to_remove);

    return tgt.size() - pos;
}
#endif

std::wostream& utf8_to_wide(const std::string_view view_, std::wostream& tgt)
{
    const auto value = utf8_to_wide(view_);
    tgt << value;
    return tgt;
}

std::ostream& wide_to_utf8(const std::wstring_view view_, std::ostream& tgt)
{
    const auto value = wide_to_utf8(view_);
    tgt << value;
    return tgt;
}

std::string wide_to_utf8(const std::wstring_view view_)
{
    std::string value;
    wide_to_utf8(view_, value);
    return value;
}

std::wstring utf8_to_wide(const std::string_view view_)
{
    std::wstring value;
    utf8_to_wide(view_, value);
    return value;
}
} // namespace nstl