#ifndef _NSTL_JSON_ESCAPE
#define _NSTL_JSON_ESCAPE 1

#include <array>
#include <concepts>
#include <iterator>
#include <ranges>
#include <cstdio>

namespace nstl::json
{
template <typename I>
concept char_input_iterator =
    std::input_iterator<I> &&
    std::same_as<std::iter_value_t<I>, char>;

template <typename O>
concept char_output_iterator = std::output_iterator<O, char>;

template <class IterT, class OutIter>
    requires(char_input_iterator<IterT> && char_output_iterator<OutIter>)
auto escape_json(IterT beg_, IterT end_, OutIter out_) -> OutIter
{
    std::array<char, 16> buffer;

    for (; beg_ != end_; ++beg_)
    {
        const char ch = *beg_;

        switch (ch)
        {
        case '\"':
        {
            *out_ = '\\';
            ++out_;
            *out_ = '\"';
            ++out_;
            break;
        }
        case '\\':
        {
            *out_ = '\\';
            ++out_;
            *out_ = '\\';
            ++out_;
            break;
        }
        case '\b':
        {
            *out_ = '\\';
            ++out_;
            *out_ = 'b';
            ++out_;
            break;
        }
        case '\f':
        {
            *out_ = '\\';
            ++out_;
            *out_ = 'f';
            ++out_;
            break;
        }
        case '\n':
        {
            *out_ = '\\';
            ++out_;
            *out_ = 'n';
            ++out_;
            break;
        }
        case '\r':
        {
            *out_ = '\\';
            ++out_;
            *out_ = 'r';
            ++out_;
            break;
        }
        case '\t':
        {
            *out_ = '\\';
            ++out_;
            *out_ = 't';
            ++out_;
            break;
        }
        default:
            if (ch >= 0x00 && ch <= 0x1f)
            {
                std::snprintf(buffer.data(), buffer.size(), "u%04x", static_cast<int>(ch));
                *out_ = '\\';
                ++out_;

                for (size_t idx = 0; idx < buffer.size() && buffer[idx] != '\0'; ++idx)
                {
                    *out_ = buffer[idx];
                    ++out_;
                }
            }
            else
            {
                *out_ = ch;
                ++out_;
            }
        }
    }

    return out_;
}

namespace ranges
{
template <class RangeT>
concept char_input_range = std::ranges::range<RangeT> && ::nstl::json::char_input_iterator<std::ranges::iterator_t<RangeT>>;

template <class RangeType, class OutIter>
    requires(char_input_range<RangeType> && char_output_iterator<OutIter>)
auto escape_json(RangeType&& range_, OutIter out_) -> OutIter
{
    static_assert(std::is_lvalue_reference_v<RangeType>, "escape_json needs lvalue reference range");
    return ::nstl::json::escape_json(range_.begin(), range_.end(), std::forward<OutIter>(out_));
}
}

}

#endif
