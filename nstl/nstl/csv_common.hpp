#ifndef _NSTL_CSV_COMMON
#define _NSTL_CSV_COMMON 1

namespace nstl::csv
{
constexpr char default_escape = '\\';
constexpr char default_coma = ',';
constexpr char default_quote = '\"';

struct csv_parse_config
{
    bool parse_headers{ true };
    bool skip_empty_lines{ true };
    bool check_columns_size{ true };
    char comment{ '#' }; // '\0' means no commenting in csv
    char escape{ default_escape };
    char coma{ default_coma };
    char quote{ default_quote };
};

} // namespace nstl::csv

#endif
