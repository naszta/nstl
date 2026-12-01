#include <nstl/json_escape.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <array>
#include <iterator>
#include <list>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace
{
std::string escape(const std::string_view input)
{
    std::string result;
    nstl::json::ranges::escape_json(input, std::back_inserter(result));
    return result;
}

std::string unescape_with_nlohmann(const std::string& escaped)
{
    return nlohmann::json::parse("\"" + escaped + "\"").get<std::string>();
}
} // namespace

static_assert(nstl::json::char_input_iterator<std::string::const_iterator>);
static_assert(nstl::json::char_input_iterator<const char*>);
static_assert(nstl::json::char_input_iterator<std::istreambuf_iterator<char>>);
static_assert(!nstl::json::char_input_iterator<std::wstring::const_iterator>);
static_assert(!nstl::json::char_input_iterator<std::vector<int>::const_iterator>);
static_assert(nstl::json::char_output_iterator<std::back_insert_iterator<std::string>>);
static_assert(nstl::json::char_output_iterator<char*>);
static_assert(nstl::json::char_output_iterator<std::ostream_iterator<char>>);

TEST(JsonEscape, Empty)
{
    EXPECT_EQ(escape(""), "");
}

TEST(JsonEscape, PlainTextUnchanged)
{
    const std::string_view plain{ "Hello, World! 0123456789 abc XYZ /{}[]:,'" };
    EXPECT_EQ(escape(plain), plain);
}

TEST(JsonEscape, ShortEscapes)
{
    EXPECT_EQ(escape("\""), "\\\"");
    EXPECT_EQ(escape("\\"), "\\\\");
    EXPECT_EQ(escape("\b"), "\\b");
    EXPECT_EQ(escape("\f"), "\\f");
    EXPECT_EQ(escape("\n"), "\\n");
    EXPECT_EQ(escape("\r"), "\\r");
    EXPECT_EQ(escape("\t"), "\\t");
}

TEST(JsonEscape, SolidusNotEscaped)
{
    EXPECT_EQ(escape("a/b"), "a/b");
}

TEST(JsonEscape, ControlCharactersAsUnicode)
{
    EXPECT_EQ(escape(std::string_view{ "\0", 1 }), "\\u0000");
    EXPECT_EQ(escape("\x01"), "\\u0001");
    EXPECT_EQ(escape("\x07"), "\\u0007");
    EXPECT_EQ(escape("\x0b"), "\\u000b");
    EXPECT_EQ(escape("\x0e"), "\\u000e");
    EXPECT_EQ(escape("\x1b"), "\\u001b");
    EXPECT_EQ(escape("\x1f"), "\\u001f");
}

TEST(JsonEscape, AllControlCharacters)
{
    for (int ch = 0; ch < 0x20; ++ch)
    {
        const char c = static_cast<char>(ch);
        const std::string escaped = escape(std::string_view{ &c, 1 });
        ASSERT_GE(escaped.size(), 2u) << "char " << ch;
        EXPECT_EQ(escaped[0], '\\') << "char " << ch;
        for (const char out : escaped)
        {
            EXPECT_GE(static_cast<unsigned char>(out), 0x20u) << "char " << ch;
        }
    }
}

TEST(JsonEscape, BoundaryCharactersUnchanged)
{
    EXPECT_EQ(escape(" "), " ");       // 0x20: first non-control character
    EXPECT_EQ(escape("~"), "~");       // 0x7e
    EXPECT_EQ(escape("\x7f"), "\x7f"); // DEL is allowed unescaped in JSON
}

TEST(JsonEscape, Utf8PassesThrough)
{
    const std::string_view utf8{ "\xc3\xa1rv\xc3\xadzt\xc5\xb1r\xc5\x91 \xe2\x82\xac \xf0\x9f\x98\x80" };
    EXPECT_EQ(escape(utf8), utf8);
}

TEST(JsonEscape, HighBytesNotTreatedAsControl)
{
    for (int ch = 0x80; ch <= 0xff; ++ch)
    {
        const char c = static_cast<char>(ch);
        EXPECT_EQ(escape(std::string_view{ &c, 1 }), std::string(1, c)) << "byte " << ch;
    }
}

TEST(JsonEscape, Mixed)
{
    EXPECT_EQ(escape("say \"hi\"\n\tpath: C:\\temp\x01!"),
              "say \\\"hi\\\"\\n\\tpath: C:\\\\temp\\u0001!");
}

TEST(JsonEscape, EmbeddedNull)
{
    const std::string_view input{ "a\0b", 3 };
    EXPECT_EQ(escape(input), "a\\u0000b");
}

TEST(JsonEscape, ReturnsAdvancedOutputIterator)
{
    const std::string_view input{ "a\"\x01" };
    std::array<char, 16> buffer{};
    char* const end = nstl::json::escape_json(input.begin(), input.end(), buffer.data());
    EXPECT_EQ(std::string_view(buffer.data(), static_cast<std::size_t>(end - buffer.data())), "a\\\"\\u0001");
}

TEST(JsonEscape, ReturnsSameIteratorForEmptyInput)
{
    const std::string_view input;
    std::array<char, 4> buffer{};
    char* const end = nstl::json::escape_json(input.begin(), input.end(), buffer.data());
    EXPECT_EQ(end, buffer.data());
}

TEST(JsonEscape, AppendsToExistingOutput)
{
    const std::string_view input{ "\n" };
    std::string result{ "prefix:" };
    nstl::json::escape_json(input.begin(), input.end(), std::back_inserter(result));
    EXPECT_EQ(result, "prefix:\\n");
}

TEST(JsonEscape, SinglePassInputIterator)
{
    std::istringstream in{ "x\"y\tz" };
    std::ostringstream out;
    nstl::json::escape_json(std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{},
                            std::ostream_iterator<char>{ out });
    EXPECT_EQ(out.str(), "x\\\"y\\tz");
}

TEST(JsonEscape, NonContiguousContainers)
{
    const std::list<char> input{ 'a', '\\', '\r' };
    std::vector<char> output;
    nstl::json::escape_json(input.begin(), input.end(), std::back_inserter(output));
    EXPECT_EQ(std::string(output.begin(), output.end()), "a\\\\\\r");
}

TEST(JsonEscape, RoundTripWithNlohmann)
{
    std::string all_bytes;
    for (int ch = 1; ch < 0x80; ++ch)
    {
        all_bytes.push_back(static_cast<char>(ch));
    }
    all_bytes.push_back('\0');

    const std::vector<std::string> samples{
        "",
        "plain",
        "\"quoted\"",
        "back\\slash",
        "\b\f\n\r\t",
        "\xc3\xa1rv\xc3\xadzt\xc5\xb1r\xc5\x91 \xf0\x9f\x98\x80",
        all_bytes,
    };

    for (const auto& sample : samples)
    {
        const std::string escaped = escape(sample);
        EXPECT_EQ(unescape_with_nlohmann(escaped), sample) << "escaped: " << escaped;
    }
}

TEST(JsonEscape, MatchesNlohmannDump)
{
    std::string all_ascii;
    for (int ch = 0; ch < 0x80; ++ch)
    {
        all_ascii.push_back(static_cast<char>(ch));
    }

    const std::string dumped = nlohmann::json(all_ascii).dump();
    EXPECT_EQ("\"" + escape(all_ascii) + "\"", dumped);
}
