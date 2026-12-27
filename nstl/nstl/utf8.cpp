#include "utf8.hpp"
#include "exception.hpp"

#ifdef _WIN32
#include <Windows.h>
#else
#include <iconv.h>
#endif

#include <limits>

namespace nstl
{
constexpr size_t max_size = std::numeric_limits<int>::max();

#ifdef _WIN32
size_t wide_to_utf8(const std::wstring_view view_, std::string& tgt_)
{
    NSTL2_THROW_EXCEPTION_IF(max_size < view_.size(), "maximum input size is " << max_size);
    if (view_.empty())
    {
        return 0;
    }
    const auto size = ::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, view_.data(), static_cast<int>(view_.size()),
                                            nullptr, 0, nullptr, nullptr);
    NSTL2_THROW_EXCEPTION_IF(size <= 0, "Failed to convert wide to UTF8");
    const auto pos = tgt_.size();
    tgt_.resize(pos + size, '\0');
    if (::WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, view_.data(), static_cast<int>(view_.size()),
                              tgt_.data() + pos, size, nullptr, nullptr) > 0) [[likely]]
    {
        return size;
    }
    tgt_.resize(pos);
    NSTL2_THROW_EXCEPTION("wstring_view failed to convert to string");
}

size_t utf8_to_wide(const std::string_view view_, std::wstring& tgt_)
{
    NSTL2_THROW_EXCEPTION_IF(max_size < view_.size(), "maximum input size is " << max_size);
    if (view_.empty())
    {
        return 0;
    }
    const auto size =
        ::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, view_.data(), static_cast<int>(view_.size()), nullptr, 0);
    NSTL2_THROW_EXCEPTION_IF(size <= 0, "Failed to convert UTF8 to wide");
    const auto pos = tgt_.size();
    tgt_.resize(pos + size, L'\0');
    if (::MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, view_.data(), static_cast<int>(view_.size()),
                              tgt_.data() + pos, size) > 0) [[likely]]
    {
        return size;
    }
    tgt_.resize(pos);
    NSTL2_THROW_EXCEPTION("string_view failed to convert to wstring");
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
    NSTL2_THROW_EXCEPTION_IF(max_size < view_.size(), "maximum input size is " << max_size);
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

    if (::iconv(cd, &in, &inleft, &outp, &outleft) < std::numeric_limits<size_t>::max()) [[likely]]
    {
        tgt.resize(tgt.size() - outleft);
        return tgt.size() - pos;
    }
    tgt.resize(pos);
    NSTL2_THROW_EXCEPTION("wchar_t to char conversion failed");
}

size_t utf8_to_wide(const std::string_view view_, std::wstring& tgt)
{
    NSTL2_THROW_EXCEPTION_IF(max_size < view_.size(), "maximum input size is " << max_size);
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

    if (::iconv(cd, &in, &inleft, &outp, &outleft) < std::numeric_limits<size_t>::max()) [[likely]]
    {
        const auto to_remove = outleft / sizeof(wchar_t);
        NSTL2_THROW_EXCEPTION_IF(tgt.size() < to_remove, "We have an issue");
        tgt.resize(tgt.size() - to_remove);

        return tgt.size() - pos;
    }
    tgt.resize(pos);
    NSTL2_THROW_EXCEPTION("char to wchar_t conversion failed");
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