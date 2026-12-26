#include <gtest/gtest.h>

#include <nstl/utf8.hpp>

#include <sstream>
#include <string>
#include <string_view>

namespace
{
struct sample
{
    const char* name;
    std::string_view utf8;
    std::wstring_view wide;
};

// UTF-8 is spelled out in bytes, so the tests do not depend on the source / execution character set.
// Literals are split where the next character would be parsed as part of the hex escape.
constexpr sample samples[] = {
    { "ascii", "Hello, World!", L"Hello, World!" },
    { "control characters", "\t\r\n\x7F", L"\t\r\n\x7F" },
    { "first 2 bytes", "\xC2\x80", L"\x0080" },
    { "last 2 bytes", "\xDF\xBF", L"\x07FF" },
    { "first 3 bytes", "\xE0\xA0\x80", L"\x0800" },
    { "before surrogates", "\xED\x9F\xBF", L"\xD7FF" },
    { "after surrogates", "\xEE\x80\x80", L"\xE000" },
    { "first 4 bytes", "\xF0\x90\x80\x80", L"\U00010000" },
    { "last code point", "\xF4\x8F\xBF\xBF", L"\U0010FFFF" },
    { "hungarian", "\xC3\xA1rv\xC3\xADzt\xC5\xB1r\xC5\x91", L"\u00E1rv\u00EDzt\u0171r\u0151" },
    { "euro", "10 \xE2\x82\xAC", L"10 \u20AC" },
    { "japanese", "\xE6\x97\xA5\xE6\x9C\xAC", L"\u65E5\u672C" },
    { "emoji", "a\xF0\x9F\x98\x80z", L"a\U0001F600z" },
    { "embedded null", std::string_view{ "a\0b", 3 }, std::wstring_view{ L"a\0b", 3 } },
};
} // namespace

TEST(Utf8, WideToUtf8)
{
    for (const auto& item : samples)
    {
        SCOPED_TRACE(item.name);
        EXPECT_EQ(nstl::wide_to_utf8(item.wide), item.utf8);
    }
}

TEST(Utf8, Utf8ToWide)
{
    for (const auto& item : samples)
    {
        SCOPED_TRACE(item.name);
        EXPECT_TRUE(nstl::utf8_to_wide(item.utf8) == item.wide);
    }
}

TEST(Utf8, Empty)
{
    EXPECT_TRUE(nstl::wide_to_utf8(std::wstring_view{}).empty());
    EXPECT_TRUE(nstl::utf8_to_wide(std::string_view{}).empty());

    std::string utf8{ "keep" };
    EXPECT_EQ(nstl::wide_to_utf8(std::wstring_view{}, utf8), 0u);
    EXPECT_EQ(utf8, "keep");

    std::wstring wide{ L"keep" };
    EXPECT_EQ(nstl::utf8_to_wide(std::string_view{}, wide), 0u);
    EXPECT_TRUE(wide == L"keep");
}

TEST(Utf8, AppendsToString)
{
    for (const auto& item : samples)
    {
        SCOPED_TRACE(item.name);

        std::string utf8{ "prefix" };
        EXPECT_EQ(nstl::wide_to_utf8(item.wide, utf8), item.utf8.size());
        EXPECT_EQ(utf8, "prefix" + std::string{ item.utf8 });

        std::wstring wide{ L"prefix" };
        EXPECT_EQ(nstl::utf8_to_wide(item.utf8, wide), item.wide.size());
        EXPECT_TRUE(wide == L"prefix" + std::wstring{ item.wide });
    }
}

TEST(Utf8, Streams)
{
    for (const auto& item : samples)
    {
        SCOPED_TRACE(item.name);

        std::ostringstream utf8;
        EXPECT_EQ(&nstl::wide_to_utf8(item.wide, utf8), &utf8);
        utf8 << '|';
        EXPECT_EQ(utf8.str(), std::string{ item.utf8 } + '|');

        std::wostringstream wide;
        EXPECT_EQ(&nstl::utf8_to_wide(item.utf8, wide), &wide);
        wide << L'|';
        EXPECT_TRUE(wide.str() == std::wstring{ item.wide } + L'|');
    }
}

TEST(Utf8, ViewIsNotNullTerminated)
{
    EXPECT_EQ(nstl::wide_to_utf8(std::wstring_view{ L"abcdef" }.substr(1, 3)), "bcd");
    EXPECT_TRUE(nstl::utf8_to_wide(std::string_view{ "abcdef" }.substr(1, 3)) == L"bcd");
}

TEST(Utf8, LongRoundTrip)
{
    std::string utf8;
    std::wstring wide;
    for (int i = 0; i < 10'000; ++i)
    {
        utf8 += "a\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80";
        wide += L"a\u00E9\u20AC\U0001F600";
    }
    EXPECT_TRUE(nstl::utf8_to_wide(utf8) == wide);
    EXPECT_TRUE(nstl::wide_to_utf8(wide) == utf8);
}

// Windows replaces invalid sequences with U+FFFD, iconv reports them.
TEST(Utf8, InvalidUtf8)
{
    constexpr std::string_view invalids[] = {
        "a\x80z",        // unexpected continuation byte
        "a\xC3",         // truncated 2 bytes sequence
        "a\xE2\x82",     // truncated 3 bytes sequence
        "a\xF0\x9F\x98", // truncated 4 bytes sequence
        "a\xC3(",        // missing continuation byte
        "a\xC0\xAF",     // overlong encoding
        "a\xFFz",        // never valid byte
    };
    for (const auto& item : invalids)
    {
        SCOPED_TRACE(testing::PrintToString(item));
#ifdef _WIN32
        EXPECT_NE(nstl::utf8_to_wide(item).find(L'\xFFFD'), std::wstring::npos);
#else
        EXPECT_ANY_THROW(nstl::utf8_to_wide(item));
#endif
        // the (cached) converter has to remain usable
        EXPECT_TRUE(nstl::utf8_to_wide("\xC3\xA9") == L"\u00E9");
    }
}

TEST(Utf8, InvalidWide)
{
    const std::wstring invalid{ L'a', static_cast<wchar_t>(0xD800), L'z' }; // unpaired surrogate
#ifdef _WIN32
    EXPECT_EQ(nstl::wide_to_utf8(invalid), "a\xEF\xBF\xBDz");
#else
    EXPECT_ANY_THROW(nstl::wide_to_utf8(invalid));
#endif
    // the (cached) converter has to remain usable
    EXPECT_EQ(nstl::wide_to_utf8(L"\u00E9"), "\xC3\xA9");
}
