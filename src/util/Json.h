#pragma once

#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace sd {

// Thrown for malformed JSON text (with line:column) and for type mismatches when reading values.
class JsonError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// An immutable parsed JSON value. Objects keep their keys in file order.
class JsonValue {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    JsonValue() = default;

    // Parses a complete JSON document. Throws JsonError("line L, column C: ...") on bad input.
    static JsonValue parse(std::string_view text);

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    bool asBool() const;
    double asNumber() const;
    const std::string& asString() const;
    const std::vector<JsonValue>& asArray() const;   // array items

    // Object access
    const JsonValue* find(std::string_view key) const;   // nullptr when missing
    const JsonValue& at(std::string_view key) const;     // throws JsonError when missing
    bool has(std::string_view key) const { return find(key) != nullptr; }
    const std::vector<std::string>& keys() const;
    const JsonValue& valueAt(std::size_t index) const;   // value of keys()[index]

    // Optional object members with a fallback
    double number(std::string_view key, double fallback) const;
    std::string string(std::string_view key, const std::string& fallback) const;
    bool boolean(std::string_view key, bool fallback) const;

private:
    friend class JsonParser;

    [[noreturn]] void typeError(const char* expected) const;

    Type type_ = Type::Null;
    bool bool_ = false;
    double number_ = 0.0;
    std::string string_;
    std::vector<JsonValue> items_;   // array items, or object values (parallel to keys_)
    std::vector<std::string> keys_;  // object keys
};

const char* toString(JsonValue::Type type);

}  // namespace sd
