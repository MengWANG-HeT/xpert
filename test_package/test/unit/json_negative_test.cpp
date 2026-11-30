#include <gtest/gtest.h>

#include <string>

#include "xpert/core/error.hpp"
#include "xpert/engine/bayes/json.hpp"

using xpert::bayes::Json;
using xpert::bayes::parse_json;
using xpert::bayes::serialize_json;

// JSON 解析器负向测试：覆盖所有非法输入的错误分支（提升覆盖率 + 验证健壮性）。

TEST(JsonNegative, EmptyInputFails) {
    EXPECT_FALSE(parse_json("").has_value());
}

TEST(JsonNegative, TrailingContentFails) {
    EXPECT_FALSE(parse_json("{}x").has_value());
    EXPECT_FALSE(parse_json("[] 1").has_value());
}

TEST(JsonNegative, IsolatedBraceFails) {
    EXPECT_FALSE(parse_json("}").has_value());
    EXPECT_FALSE(parse_json("]").has_value());
}

TEST(JsonNegative, UnclosedObjectFails) {
    EXPECT_FALSE(parse_json("{").has_value());
    EXPECT_FALSE(parse_json(R"({"a":1)").has_value());
}

TEST(JsonNegative, UnclosedArrayFails) {
    EXPECT_FALSE(parse_json("[").has_value());
    EXPECT_FALSE(parse_json("[1,2").has_value());
}

TEST(JsonNegative, UnquotedKeyFails) {
    EXPECT_FALSE(parse_json("{a:1}").has_value());
}

TEST(JsonNegative, MissingColonFails) {
    EXPECT_FALSE(parse_json(R"({"a" 1})").has_value());
}

TEST(JsonNegative, MissingCommaInObjectFails) {
    EXPECT_FALSE(parse_json(R"({"a":1 "b":2})").has_value());
}

TEST(JsonNegative, MissingCommaInArrayFails) {
    EXPECT_FALSE(parse_json("[1 2]").has_value());
}

TEST(JsonNegative, UnterminatedStringFails) {
    EXPECT_FALSE(parse_json(R"("abc)").has_value());
}

TEST(JsonNegative, BadEscapeFails) {
    EXPECT_FALSE(parse_json(R"("a\qb")").has_value());
}

TEST(JsonNegative, BadUnicodeEscapeFails) {
    EXPECT_FALSE(parse_json(R"("\u12")").has_value());
    EXPECT_FALSE(parse_json(R"("\uZZZZ")").has_value());
}

TEST(JsonNegative, IncompleteLiteralFails) {
    EXPECT_FALSE(parse_json("tru").has_value());
    EXPECT_FALSE(parse_json("fals").has_value());
    EXPECT_FALSE(parse_json("nul").has_value());
}

TEST(JsonNegative, BadNumberFails) {
    EXPECT_FALSE(parse_json("-").has_value());
    EXPECT_FALSE(parse_json("1.2.3").has_value());
}

TEST(JsonNegative, ValidEscapeRoundTrips) {
    const std::string in = R"("a\"b\\c\/d\b\f\n\r\t")";
    auto parsed = parse_json(in);
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed.value().kind, Json::Kind::Str);
}

TEST(JsonNegative, UnicodeEscapeRoundTrips) {
    // "\u4e2d" = 中
    auto parsed = parse_json(R"("\u4e2d")");
    ASSERT_TRUE(parsed.has_value());
    EXPECT_EQ(parsed.value().as_str, "中");
}
