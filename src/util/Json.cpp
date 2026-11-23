#include "util/Json.h"

#include <cstdlib>
#include <string>

namespace sd {

const char* toString(JsonValue::Type type) {
    switch (type) {
        case JsonValue::Type::Null: return "null";
        case JsonValue::Type::Bool: return "boolean";
        case JsonValue::Type::Number: return "number";
        case JsonValue::Type::String: return "string";
        case JsonValue::Type::Array: return "array";
        case JsonValue::Type::Object: return "object";
    }
    return "?";
}

// Recursive-descent parser for RFC 8259 JSON.
class JsonParser {
public:
    explicit JsonParser(std::string_view text) : s_(text) {}

    JsonValue parseDocument() {
        skipSpace();
        JsonValue v = parseValue(0);
        skipSpace();
        if (pos_ != s_.size()) fail("unexpected text after the JSON value");
        return v;
    }

private:
    static constexpr int kMaxDepth = 200;

    [[noreturn]] void fail(const std::string& message) const {
        int line = 1, column = 1;
        for (std::size_t i = 0; i < pos_ && i < s_.size(); ++i) {
            if (s_[i] == '\n') { ++line; column = 1; } else { ++column; }
        }
        throw JsonError("line " + std::to_string(line) + ", column " + std::to_string(column) + ": " + message);
    }

    bool atEnd() const { return pos_ >= s_.size(); }
    char peek() const { return atEnd() ? '\0' : s_[pos_]; }

    void skipSpace() {
        while (!atEnd() && (s_[pos_] == ' ' || s_[pos_] == '\t' || s_[pos_] == '\n' || s_[pos_] == '\r')) ++pos_;
    }

    void expect(char c) {
        if (peek() != c) fail(std::string("expected '") + c + "'");
        ++pos_;
    }

    void expectWord(std::string_view word) {
        if (s_.substr(pos_, word.size()) != word) fail("invalid literal");
        pos_ += word.size();
    }

    JsonValue parseValue(int depth) {
        if (depth > kMaxDepth) fail("nesting is too deep");
        JsonValue v;
        switch (peek()) {
            case '{': parseObject(v, depth); break;
            case '[': parseArray(v, depth); break;
            case '"': v.type_ = JsonValue::Type::String; v.string_ = parseString(); break;
            case 't': expectWord("true"); v.type_ = JsonValue::Type::Bool; v.bool_ = true; break;
            case 'f': expectWord("false"); v.type_ = JsonValue::Type::Bool; v.bool_ = false; break;
            case 'n': expectWord("null"); break;
            default:
                if (peek() == '-' || (peek() >= '0' && peek() <= '9')) {
                    v.type_ = JsonValue::Type::Number;
                    v.number_ = parseNumber();
                } else {
                    fail(atEnd() ? "unexpected end of input" : "unexpected character");
                }
        }
        return v;
    }

    void parseObject(JsonValue& v, int depth) {
        v.type_ = JsonValue::Type::Object;
        expect('{');
        skipSpace();
        if (peek() == '}') { ++pos_; return; }
        for (;;) {
            skipSpace();
            if (peek() != '"') fail("expected a string key");
            std::string key = parseString();
            for (const auto& k : v.keys_) {
                if (k == key) fail("duplicate key \"" + key + "\"");
            }
            skipSpace();
            expect(':');
            skipSpace();
            v.keys_.push_back(std::move(key));
            v.items_.push_back(parseValue(depth + 1));
            skipSpace();
            if (peek() == ',') { ++pos_; continue; }
            expect('}');
            return;
        }
    }

    void parseArray(JsonValue& v, int depth) {
        v.type_ = JsonValue::Type::Array;
        expect('[');
        skipSpace();
        if (peek() == ']') { ++pos_; return; }
        for (;;) {
            skipSpace();
            v.items_.push_back(parseValue(depth + 1));
            skipSpace();
            if (peek() == ',') { ++pos_; continue; }
            expect(']');
            return;
        }
    }

    double parseNumber() {
        const std::size_t start = pos_;
        if (peek() == '-') ++pos_;
        if (peek() == '0') {
            ++pos_;
        } else if (peek() >= '1' && peek() <= '9') {
            while (peek() >= '0' && peek() <= '9') ++pos_;
        } else {
            fail("invalid number");
        }
        if (peek() == '.') {
            ++pos_;
            if (!(peek() >= '0' && peek() <= '9')) fail("invalid number");
            while (peek() >= '0' && peek() <= '9') ++pos_;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++pos_;
            if (peek() == '+' || peek() == '-') ++pos_;
            if (!(peek() >= '0' && peek() <= '9')) fail("invalid number");
            while (peek() >= '0' && peek() <= '9') ++pos_;
        }
        const std::string token(s_.substr(start, pos_ - start));
        return std::strtod(token.c_str(), nullptr);
    }

    unsigned parseHex4() {
        unsigned code = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = peek();
            code <<= 4;
            if (c >= '0' && c <= '9') code |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') code |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') code |= static_cast<unsigned>(c - 'A' + 10);
            else fail("invalid \\u escape");
            ++pos_;
        }
        return code;
    }

    static void appendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out += static_cast<char>(cp);
        } else if (cp < 0x800) {
            out += static_cast<char>(0xC0 | (cp >> 6));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else if (cp < 0x10000) {
            out += static_cast<char>(0xE0 | (cp >> 12));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        } else {
            out += static_cast<char>(0xF0 | (cp >> 18));
            out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
            out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
            out += static_cast<char>(0x80 | (cp & 0x3F));
        }
    }

    std::string parseString() {
        expect('"');
        std::string out;
        for (;;) {
            if (atEnd()) fail("unterminated string");
            const char c = s_[pos_++];
            if (c == '"') return out;
            if (static_cast<unsigned char>(c) < 0x20) fail("control character in string");
            if (c != '\\') { out += c; continue; }
            const char e = peek();
            ++pos_;
            switch (e) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned cp = parseHex4();
                    if (cp >= 0xD800 && cp <= 0xDBFF) {   // surrogate pair
                        if (s_.substr(pos_, 2) != "\\u") fail("unpaired surrogate");
                        pos_ += 2;
                        const unsigned low = parseHex4();
                        if (low < 0xDC00 || low > 0xDFFF) fail("unpaired surrogate");
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (low - 0xDC00);
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        fail("unpaired surrogate");
                    }
                    appendUtf8(out, cp);
                    break;
                }
                default: fail("invalid escape");
            }
        }
    }

    std::string_view s_;
    std::size_t pos_ = 0;
};

JsonValue JsonValue::parse(std::string_view text) {
    // skip a UTF-8 byte order mark
    if (text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF &&
        static_cast<unsigned char>(text[1]) == 0xBB && static_cast<unsigned char>(text[2]) == 0xBF) {
        text.remove_prefix(3);
    }
    return JsonParser(text).parseDocument();
}

void JsonValue::typeError(const char* expected) const {
    throw JsonError(std::string("expected ") + expected + " but found " + toString(type_));
}

bool JsonValue::asBool() const {
    if (type_ != Type::Bool) typeError("boolean");
    return bool_;
}

double JsonValue::asNumber() const {
    if (type_ != Type::Number) typeError("number");
    return number_;
}

const std::string& JsonValue::asString() const {
    if (type_ != Type::String) typeError("string");
    return string_;
}

const std::vector<JsonValue>& JsonValue::asArray() const {
    if (type_ != Type::Array) typeError("array");
    return items_;
}

const JsonValue* JsonValue::find(std::string_view key) const {
    if (type_ != Type::Object) typeError("object");
    for (std::size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i] == key) return &items_[i];
    }
    return nullptr;
}

const JsonValue& JsonValue::at(std::string_view key) const {
    const JsonValue* v = find(key);
    if (!v) throw JsonError("missing \"" + std::string(key) + "\"");
    return *v;
}

const std::vector<std::string>& JsonValue::keys() const {
    if (type_ != Type::Object) typeError("object");
    return keys_;
}

const JsonValue& JsonValue::valueAt(std::size_t index) const {
    if (type_ != Type::Object) typeError("object");
    return items_.at(index);
}

double JsonValue::number(std::string_view key, double fallback) const {
    const JsonValue* v = find(key);
    return v ? v->asNumber() : fallback;
}

std::string JsonValue::string(std::string_view key, const std::string& fallback) const {
    const JsonValue* v = find(key);
    return v ? v->asString() : fallback;
}

bool JsonValue::boolean(std::string_view key, bool fallback) const {
    const JsonValue* v = find(key);
    return v ? v->asBool() : fallback;
}

}  // namespace sd
