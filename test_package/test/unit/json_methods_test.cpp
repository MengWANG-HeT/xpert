#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "xpert/api/xpert_api.h"
#include "xpert/engine/bayes/json.hpp"

using xpert::bayes::Json;

// 覆盖 json.hpp 的全部 header-only 方法 + version.c err_str 的剩余分支。

TEST(JsonMethods, IsNullArrayObjectNumber) {
    Json n = Json::null();
    EXPECT_TRUE(n.is_null());
    EXPECT_FALSE(n.is_array());
    EXPECT_FALSE(n.is_object());
    EXPECT_FALSE(n.is_number());

    Json a;
    a.kind = Json::Kind::Array;
    EXPECT_TRUE(a.is_array());
    EXPECT_FALSE(a.is_object());
    EXPECT_FALSE(a.is_number());

    Json o;
    o.kind = Json::Kind::Object;
    EXPECT_TRUE(o.is_object());

    Json i;
    i.kind = Json::Kind::Int;
    EXPECT_TRUE(i.is_number());

    Json f;
    f.kind = Json::Kind::Float;
    EXPECT_TRUE(f.is_number());
}

TEST(JsonMethods, ContainsAndAt) {
    Json o;
    o.kind = Json::Kind::Object;
    Json v;
    v.kind = Json::Kind::Int;
    v.as_int = 7;
    o.obj["key"] = v;

    EXPECT_TRUE(o.contains("key"));
    EXPECT_FALSE(o.contains("missing"));

    EXPECT_EQ(o.at("key").as_int, 7);
    EXPECT_TRUE(o.at("missing").is_null());  // 越界返回 null

    Json arr;
    arr.kind = Json::Kind::Array;
    Json v2;
    v2.kind = Json::Kind::Int;
    v2.as_int = 5;
    arr.arr.push_back(v2);
    EXPECT_EQ(arr.at(0).as_int, 5);
    EXPECT_TRUE(arr.at(9).is_null());  // 越界返回 null
}

TEST(JsonMethods, ValueWithDefault) {
    Json o;
    o.kind = Json::Kind::Object;
    Json v;
    v.kind = Json::Kind::Int;
    v.as_int = 3;
    o.obj["a"] = v;

    Json def;
    def.kind = Json::Kind::Int;
    def.as_int = 99;

    EXPECT_EQ(o.value("a", def).as_int, 3);   // 命中
    EXPECT_EQ(o.value("missing", def).as_int, 99);  // 用默认
}

TEST(JsonMethods, SizeAndEmpty) {
    Json arr;
    arr.kind = Json::Kind::Array;
    EXPECT_EQ(arr.size(), 0u);
    EXPECT_TRUE(arr.empty());
    arr.arr.push_back(Json{});
    EXPECT_EQ(arr.size(), 1u);
    EXPECT_FALSE(arr.empty());

    Json obj;
    obj.kind = Json::Kind::Object;
    EXPECT_EQ(obj.size(), 0u);
    EXPECT_TRUE(obj.empty());

    Json scalar;
    scalar.kind = Json::Kind::Int;
    EXPECT_EQ(scalar.size(), 0u);  // 非容器 size 为 0
    EXPECT_TRUE(scalar.empty());
}

TEST(JsonMethods, GetStringGetIntGetFloat) {
    Json s;
    s.kind = Json::Kind::Str;
    s.as_str = "x";
    EXPECT_EQ(s.get_string(), "x");

    Json n;
    n.kind = Json::Kind::Int;
    EXPECT_EQ(n.get_string(), "");  // 非 Str 返回空

    Json i;
    i.kind = Json::Kind::Int;
    i.as_int = 42;
    EXPECT_EQ(i.get_int(), 42);
    EXPECT_DOUBLE_EQ(i.get_float(), 42.0);  // Int → float

    Json f;
    f.kind = Json::Kind::Float;
    f.as_float = 3.5;
    EXPECT_EQ(f.get_int(), 3);  // Float → int 截断
    EXPECT_DOUBLE_EQ(f.get_float(), 3.5);

    Json b;
    b.kind = Json::Kind::Bool;
    b.as_bool = true;
    EXPECT_EQ(b.get_int(), 1);  // Bool → int
    Json b2;
    b2.kind = Json::Kind::Bool;
    b2.as_bool = false;
    EXPECT_EQ(b2.get_int(), 0);

    Json nil = Json::null();
    EXPECT_EQ(nil.get_int(), 0);    // null → 0
    EXPECT_DOUBLE_EQ(nil.get_float(), 0.0);

    Json i2;
    i2.kind = Json::Kind::Float;
    i2.as_float = 5.0;
    EXPECT_DOUBLE_EQ(i2.get_float(), 5.0);
}

TEST(JsonMethods, SerializeAllKinds) {
    Json o;
    o.kind = Json::Kind::Object;
    Json i;
    i.kind = Json::Kind::Int;
    i.as_int = 1;
    o.obj["a"] = i;
    Json f;
    f.kind = Json::Kind::Float;
    f.as_float = 1.5;
    o.obj["b"] = f;
    Json b;
    b.kind = Json::Kind::Bool;
    b.as_bool = true;
    o.obj["c"] = b;
    Json n = Json::null();
    o.obj["d"] = n;

    const std::string s = xpert::bayes::serialize_json(o);
    EXPECT_NE(s.find("\"a\":1"), std::string::npos);
    EXPECT_NE(s.find("\"c\":true"), std::string::npos);
    EXPECT_NE(s.find("\"d\":null"), std::string::npos);
}

// err_str 剩余 case（RANGE / STATE / MODEL_SHAPE）
TEST(ErrStrRemaining, AllCodes) {
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_RANGE), "out of range");
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_STATE), "invalid state");
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_MODEL_SHAPE), "model shape mismatch");
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_STATE_VERSION), "state version mismatch");
    EXPECT_STREQ(xpert_err_str(XPERT_ERR_FEEDBACK_INCONSISTENT), "inconsistent feedback");
}
