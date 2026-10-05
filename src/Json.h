#pragma once

#include <cctype>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

// Small bounded JSON reader for the local DevTools responses. No external runtime.
namespace json {
struct Value {
    enum class Type { Null, Boolean, Number, String, Array, Object };
    Type type = Type::Null;
    std::string text;
    std::vector<Value> items;
    std::map<std::string, Value> fields;
    const Value& operator[](const std::string& key) const {
        static const Value missing;
        auto it = fields.find(key);
        return it == fields.end() ? missing : it->second;
    }
};

class Reader {
    const std::string& input;
    size_t pos = 0;
    [[noreturn]] void fail() const { throw std::runtime_error("Invalid DevTools JSON response."); }
    void space() { while (pos < input.size() && (input[pos] == ' ' || input[pos] == '\n' || input[pos] == '\r' || input[pos] == '\t')) ++pos; }
    bool take(char c) { space(); if (pos < input.size() && input[pos] == c) { ++pos; return true; } return false; }
    unsigned hex() {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            if (pos >= input.size()) fail();
            char c = input[pos++];
            unsigned digit = c >= '0' && c <= '9' ? c-'0' : c >= 'a' && c <= 'f' ? c-'a'+10 : c >= 'A' && c <= 'F' ? c-'A'+10 : 16;
            if (digit == 16) fail();
            value = (value << 4) | digit;
        }
        return value;
    }
    static void utf8(std::string& out, unsigned cp) {
        if (cp < 0x80) out += static_cast<char>(cp);
        else if (cp < 0x800) { out += static_cast<char>(0xc0 | (cp >> 6)); out += static_cast<char>(0x80 | (cp & 63)); }
        else if (cp < 0x10000) { out += static_cast<char>(0xe0 | (cp >> 12)); out += static_cast<char>(0x80 | ((cp >> 6) & 63)); out += static_cast<char>(0x80 | (cp & 63)); }
        else { out += static_cast<char>(0xf0 | (cp >> 18)); out += static_cast<char>(0x80 | ((cp >> 12) & 63)); out += static_cast<char>(0x80 | ((cp >> 6) & 63)); out += static_cast<char>(0x80 | (cp & 63)); }
    }
    std::string string() {
        if (!take('"')) fail();
        std::string out;
        while (pos < input.size()) {
            unsigned char c = input[pos++];
            if (c == '"') return out;
            if (c < 32) fail();
            if (c != '\\') { out += static_cast<char>(c); continue; }
            if (pos >= input.size()) fail();
            switch (input[pos++]) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                case 'u': {
                    unsigned cp = hex();
                    if (cp >= 0xd800 && cp <= 0xdbff) {
                        if (input.compare(pos, 2, "\\u") != 0) fail();
                        pos += 2;
                        unsigned low = hex();
                        if (low < 0xdc00 || low > 0xdfff) fail();
                        cp = 0x10000 + ((cp-0xd800) << 10) + low-0xdc00;
                    } else if (cp >= 0xdc00 && cp <= 0xdfff) fail();
                    utf8(out, cp);
                    break;
                }
                default: fail();
            }
        }
        fail();
    }
    Value value(unsigned depth) {
        if (depth > 32) fail();
        space();
        if (pos >= input.size()) fail();
        Value result;
        if (input[pos] == '"') { result.type = Value::Type::String; result.text = string(); return result; }
        if (take('{')) {
            result.type = Value::Type::Object;
            if (take('}')) return result;
            do { auto key = string(); if (!take(':')) fail(); if (!result.fields.emplace(key, value(depth+1)).second) fail(); } while (take(','));
            if (!take('}')) fail();
            return result;
        }
        if (take('[')) {
            result.type = Value::Type::Array;
            if (take(']')) return result;
            do { result.items.push_back(value(depth+1)); } while (take(','));
            if (!take(']')) fail();
            return result;
        }
        for (const char* literal : {"true", "false", "null"}) {
            std::string token(literal);
            if (input.compare(pos, token.size(), token) == 0) { pos += token.size(); result.type = token == "null" ? Value::Type::Null : Value::Type::Boolean; result.text = token; return result; }
        }
        size_t start = pos;
        if (input[pos] == '-') ++pos;
        auto digit = [&] { return pos < input.size() && input[pos] >= '0' && input[pos] <= '9'; };
        if (!digit()) fail();
        if (input[pos] == '0') ++pos; else while (digit()) ++pos;
        if (pos < input.size() && input[pos] == '.') { ++pos; if (!digit()) fail(); while (digit()) ++pos; }
        if (pos < input.size() && (input[pos] == 'e' || input[pos] == 'E')) {
            ++pos; if (pos < input.size() && (input[pos] == '+' || input[pos] == '-')) ++pos;
            if (!digit()) fail(); while (digit()) ++pos;
        }
        result.type = Value::Type::Number;
        result.text = input.substr(start, pos-start);
        return result;
    }
public:
    explicit Reader(const std::string& text) : input(text) {}
    Value read() { if (input.size() > 1024*1024) fail(); auto result = value(0); space(); if (pos != input.size()) fail(); return result; }
};
inline Value parse(const std::string& text) { return Reader(text).read(); }
inline std::string quote(const std::string& text) {
    std::string out = "\"";
    constexpr char hex[] = "0123456789abcdef";
    for (unsigned char c : text) {
        if (c == '"' || c == '\\') { out += '\\'; out += static_cast<char>(c); }
        else if (c < 32) { out += "\\u00"; out += hex[c >> 4]; out += hex[c & 15]; }
        else out += static_cast<char>(c);
    }
    return out + '"';
}
}
