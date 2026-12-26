#ifndef _NSTL_UTF8
#define _NSTL_UTF8

#include <iosfwd>
#include <string>
#include <string_view>

namespace nstl
{
size_t wide_to_utf8(std::wstring_view view_, std::string& tgt);
std::string wide_to_utf8(std::wstring_view view_);
std::ostream& wide_to_utf8(std::wstring_view view_, std::ostream& tgt);

size_t utf8_to_wide(std::string_view view_, std::wstring& tgt);
std::wstring utf8_to_wide(std::string_view view_);
std::wostream& utf8_to_wide(std::string_view view_, std::wostream& tgt);
} // namespace nstl

#endif