#include "csv_escape.hpp"

#include <ostream>

namespace nstl::csv
{
std::ostream& write_field(std::ostream& os_, const std::string_view data_, const csv_parse_config& config_)
{
    const std::array<char, 5> spec_chars{ '\0', config_.escape, config_.coma, config_.quote, '\n' };
    ranges::csv_escape_field(data_, std::ostream_iterator<char>{ os_ }, spec_chars);
    return os_;
}

std::ostream& write_row(std::ostream& os_, const std::span<const std::string> row_, const csv_parse_config& config_)
{
    auto itr = row_.begin();
    if (itr == row_.end())
    {
        return os_;
    }
    write_field(os_, *itr, config_);
    while (++itr != row_.end())
    {
        os_.put(config_.coma);
        write_field(os_, *itr, config_);
    }
    return os_;
}
}
