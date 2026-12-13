#ifndef _NSTL_FIX_PARSER
#define _NSTL_FIX_PARSER 1

#include <concepts>
#include <type_traits>

#include <cstdint>
#include <string_view>
#include <span>
#include <utility>
#include <string>
#include <variant>
#include <vector>

namespace nstl::fix
{
template <class Type, class CharT, class Traits = std::char_traits<CharT>>
concept printable = requires(std::basic_ostream<CharT, Traits>& os, const Type& value) {
    { os << value } -> std::convertible_to<std::basic_ostream<CharT, Traits>&>;
};

template <class Res, class Err>
    requires(printable<Err, char>)
using result = std::variant<Res, Err>;

using tag_item = std::pair<std::uint32_t, std::string_view>;
using raw_items = std::vector<tag_item>;
using error_type = std::string;

result<tag_item, error_type> parse_tag(std::string_view data_);
result<raw_items, error_type> parse_msg(std::span<const char> data_);
result<raw_items, error_type> parse_msg(std::string_view data_);
}

#endif
