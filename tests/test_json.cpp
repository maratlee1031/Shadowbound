#include <string>

#include "TestFramework.h"
#include "util/Json.h"

using sd::JsonError;
using sd::JsonValue;

TEST("json: scalars, arrays and objects") {
    const JsonValue v = JsonValue::parse(R"({ "a": 1.5, "b": [true, false, null], "c": { "d": "x" }, "e": -2e2 })");
    CHECK(v.isObject());
    CHECK_NEAR(v.at("a").asNumber(), 1.5, 1e-12);
    CHECK_EQ(v.at("b").asArray().size(), 3u);
    CHECK(v.at("b").asArray()[0].asBool());
    CHECK(v.at("b").asArray()[2].isNull());
    CHECK_EQ(v.at("c").at("d").asString(), std::string("x"));
    CHECK_NEAR(v.at("e").asNumber(), -200.0, 1e-12);
}

TEST("json: keys keep file order") {
    const JsonValue v = JsonValue::parse(R"({"z":1,"a":2,"m":3})");
    CHECK_EQ(v.keys().size(), 3u);
    CHECK_EQ(v.keys()[0], std::string("z"));
    CHECK_EQ(v.keys()[2], std::string("m"));
    CHECK_NEAR(v.valueAt(1).asNumber(), 2.0, 1e-12);
}

TEST("json: string escapes and unicode") {
    const JsonValue v = JsonValue::parse(R"(["a\"b\\c\n", "刺拳", "😀", "直拳"])");
    CHECK_EQ(v.asArray()[0].asString(), std::string("a\"b\\c\n"));
    CHECK_EQ(v.asArray()[1].asString(), std::string("刺拳"));
    CHECK_EQ(v.asArray()[2].asString(), std::string("\xF0\x9F\x98\x80"));
    CHECK_EQ(v.asArray()[3].asString(), std::string("直拳"));
}

TEST("json: defaults for missing members") {
    const JsonValue v = JsonValue::parse(R"({"x": 2})");
    CHECK_NEAR(v.number("x", 9), 2.0, 1e-12);
    CHECK_NEAR(v.number("y", 9), 9.0, 1e-12);
    CHECK_EQ(v.string("s", "dflt"), std::string("dflt"));
    CHECK(v.boolean("b", true));
}

TEST("json: malformed input reports line and column") {
    try {
        JsonValue::parse("{\n  \"a\": 1,\n  \"b\": tru\n}");
        test::fail(__FILE__, __LINE__, "expected JsonError");
    } catch (const JsonError& e) {
        CHECK(std::string(e.what()).find("line 3") != std::string::npos);
    }
    CHECK_THROWS(JsonValue::parse("[1, 2,]"), JsonError);
    CHECK_THROWS(JsonValue::parse("{\"a\":1,\"a\":2}"), JsonError);
    CHECK_THROWS(JsonValue::parse("01"), JsonError);
    CHECK_THROWS(JsonValue::parse("\"unterminated"), JsonError);
    CHECK_THROWS(JsonValue::parse("[1] 2"), JsonError);
}

TEST("json: wrong type and missing key throw") {
    const JsonValue v = JsonValue::parse(R"({"a": "text"})");
    CHECK_THROWS(v.at("a").asNumber(), JsonError);
    CHECK_THROWS(v.at("missing"), JsonError);
}
