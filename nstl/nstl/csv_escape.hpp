#ifndef _NSTL_CSV_ESCAPE
#define _NSTL_CSV_ESCAPE 1

#include <nstl/csv_common.hpp>
#include <nstl/exception.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <iosfwd>
#include <iterator>
#include <ranges>
#include <span>
#include <type_traits>

namespace nstl::csv
{
template <typename I>
concept char_bidir_iterator = std::bidirectional_iterator<I> && std::same_as<std::iter_value_t<I>, char>;

template <typename O>
concept char_output_iterator = std::output_iterator<O, char>;

constexpr size_t special_chars_size = 5;
static constexpr std::array<char, special_chars_size> special_chars{ '\0', default_escape, default_coma, default_quote,
                                                                     '\n' };

enum class field_result
{
    raw,
    encode,
    invalid
};

/*
 * special_chars indexes:
 * - 0: \0 - invalid csv
 * - 1: escape character; \\ by default
 * - 2: coma character; , by default
 * - 3: quote character; \" by default
 * - 4: new line character: \n by default
 */

template <class IterT>
    requires(char_bidir_iterator<IterT>)
field_result csv_check_field(IterT beg_, IterT end_,
                             const std::span<const char, special_chars_size> special_chars_ = special_chars)
{
    const auto spec_itr = std::find_first_of(beg_, end_, special_chars_.begin(), special_chars_.end());
    if (spec_itr == end_)
    {
        return field_result::raw;
    }
    const auto inv_itr = std::find(spec_itr, end_, special_chars_.front());
    if (inv_itr == end_)
    {
        return field_result::encode;
    }
    return field_result::invalid;
}

template <class IterT, class OutT>
    requires(char_bidir_iterator<IterT> && char_output_iterator<OutT>)
OutT csv_escape_field(IterT beg_, IterT end_, OutT out_,
                      const std::span<const char, special_chars_size> special_chars_ = special_chars)
{
    if (beg_ == end_)
    {
        return out_;
    }

    const auto result = csv_check_field(beg_, end_, special_chars_);
    NSTL2_THROW_EXCEPTION_IF(result == field_result::invalid, "\\0 cannot be escaped");
    if (result == field_result::raw)
    {
        return std::copy(beg_, end_, out_);
    }

    const char escape = special_chars_[1];
    const char quote = special_chars_[3];
    const char new_line = special_chars_[4];

    *out_ = quote;
    ++out_;

    for (auto itr = beg_; itr != end_; ++itr)
    {
        const char ch = *itr;
        if (ch == escape || ch == quote)
        {
            *out_ = escape;
            ++out_;
            *out_ = ch;
            ++out_;
        }
        else if (ch == new_line)
        {
            *out_ = escape;
            ++out_;
            *out_ = 'n';
            ++out_;
        }
        else
        {
            *out_ = ch;
            ++out_;
        }
    }

    *out_ = quote;
    ++out_;

    return out_;
}

namespace ranges
{
template <class RangeT>
concept char_bidir_range =
    std::ranges::range<RangeT> && ::nstl::csv::char_bidir_iterator<std::ranges::iterator_t<RangeT>>;

template <class RangeType, class OutIter>
    requires(char_bidir_range<RangeType> && char_output_iterator<OutIter>)
auto csv_escape_field(RangeType&& range_, OutIter out_,
                      const std::span<const char, special_chars_size> special_chars_ = special_chars) -> OutIter
{
    static_assert(std::is_lvalue_reference_v<RangeType>, "csv_escape_field needs lvalue reference range");
    return ::nstl::csv::csv_escape_field(range_.begin(), range_.end(), std::forward<OutIter>(out_), special_chars_);
}
} // namespace ranges

std::ostream& write_field(std::ostream& os_, std::string_view data_,
                          const csv_parse_config& config_ = csv_parse_config{});
std::ostream& write_row(std::ostream& os_, std::span<const std::string> row_,
                        const csv_parse_config& config_ = csv_parse_config{});
} // namespace nstl::csv

#endif
