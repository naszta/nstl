#include "fix_parser.hpp"
#include "exception.hpp"
#include "string.hpp"

#include <charconv>
#include <format>
#include <optional>

namespace nstl::fix
{
const char tag_delimter = '=';
constexpr char fix_delimier = '\01';

result<tag_item, error_type> parse_tag(const std::string_view data_)
{
    const auto pos = data_.find(tag_delimter);
    if (pos == std::string_view::npos) [[unlikely]]
    {
        return std::format("{} missing from tag ({})", tag_delimter, data_);
    }
    if (pos == 0) [[unlikely]]
    {
        return std::format("empty tag number, invalid tag value ({})", data_);
    }

    const auto endptr = data_.data() + pos;
    std::uint32_t tag_id = 0;
    const auto pres = std::from_chars(data_.data(), endptr, tag_id);
    if (pres.ptr != endptr || pres.ec != std::errc{}) [[unlikely]]
    {
        return std::format("{}'s tag id cannot be parsed as number", data_);
    }

    return std::make_pair(tag_id, data_.substr(pos + 1));
}

result<raw_items, error_type> parse_msg(std::span<const char> data_)
{
    return parse_msg(std::string_view{ data_.data(), data_.size() });
}

namespace
{
struct tag_visitor
{
    raw_items items;
    std::optional<error_type> error;

    bool operator()(tag_item&& vals_)
    {
        if (!error.has_value()) [[likely]]
        {
            items.push_back(std::move(vals_));
            return true;
        }
        return false;
    }

    bool operator()(error_type&& error_)
    {
        if (!error.has_value()) [[likely]]
        {
            error.emplace(std::move(error_));
        }
        return false;
    }
};
}

result<raw_items, error_type> parse_msg(const std::string_view data_)
{
    tag_visitor visitor;
    split_view_func(data_, fix_delimier,
                    [&visitor](const std::string_view item_) -> bool
                    {
                        return std::visit(visitor, parse_tag(item_));
                    });

    if (visitor.error.has_value()) [[unlikely]]
    {
        result<raw_items, error_type> res;
        res.emplace<error_type>(std::move(visitor.error.value()));
        return res;
    }
    else
    {
        result<raw_items, error_type> res;
        res.emplace<raw_items>(std::move(visitor.items));
        return res;
    }
}
} // namespace nstl::fix
