#pragma once

// Minimal zero-dependency RFC 8259 JSON parser for internal core use (size and nesting bounded).

#include <cctype>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace psynet_ui::detail {

struct JsonValue {
    enum class Kind { Null, Bool, Number, String, Array, Object };

    Kind kind = Kind::Null;
    bool boolean = false;
    double number = 0.0;
    bool is_integer = false;
    std::string text;
    std::vector<JsonValue> array;
    std::vector<std::pair<std::string, JsonValue>> object;

    const JsonValue* find(const std::string& key) const {
        if (kind != Kind::Object) return nullptr;
        for (const auto& entry : object) {
            if (entry.first == key) return &entry.second;
        }
        return nullptr;
    }
};

class JsonParser {
public:
    JsonParser(const std::string& input, int max_depth) : input_(input), max_depth_(max_depth) {}

    bool parse(JsonValue& out, std::string& error) {
        skip_ws();
        if (!parse_value(out, 0, error)) return false;
        skip_ws();
        if (pos_ != input_.size()) {
            error = "unexpected trailing characters at byte " + std::to_string(pos_);
            return false;
        }
        return true;
    }

private:
    void skip_ws() {
        while (pos_ < input_.size()) {
            const char c = input_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
            else break;
        }
    }

    bool parse_value(JsonValue& out, int depth, std::string& error) {
        if (depth > max_depth_) {
            error = "nesting depth exceeds limit of " + std::to_string(max_depth_);
            return false;
        }
        if (pos_ >= input_.size()) {
            error = "unexpected end of input";
            return false;
        }
        const char c = input_[pos_];
        if (c == '{') return parse_object(out, depth + 1, error);
        if (c == '[') return parse_array(out, depth + 1, error);
        if (c == '"') {
            out.kind = JsonValue::Kind::String;
            return parse_string(out.text, error);
        }
        if (c == 't') return parse_literal("true", JsonValue::Kind::Bool, true, out, error);
        if (c == 'f') return parse_literal("false", JsonValue::Kind::Bool, false, out, error);
        if (c == 'n') return parse_literal("null", JsonValue::Kind::Null, false, out, error);
        if (c == '-' || (c >= '0' && c <= '9')) return parse_number(out, error);
        error = "unexpected character at byte " + std::to_string(pos_);
        return false;
    }

    bool parse_literal(const char* lit, JsonValue::Kind kind, bool bval, JsonValue& out, std::string& error) {
        std::size_t i = 0;
        while (lit[i] != '\0') {
            if (pos_ + i >= input_.size() || input_[pos_ + i] != lit[i]) {
                error = std::string("expected ") + lit + " at byte " + std::to_string(pos_);
                return false;
            }
            ++i;
        }
        pos_ += i;
        out.kind = kind;
        out.boolean = bval;
        return true;
    }

    static bool hex_value(char c, std::uint32_t& out) {
        if (c >= '0' && c <= '9') {
            out = static_cast<std::uint32_t>(c - '0');
            return true;
        }
        if (c >= 'a' && c <= 'f') {
            out = static_cast<std::uint32_t>(10 + (c - 'a'));
            return true;
        }
        if (c >= 'A' && c <= 'F') {
            out = static_cast<std::uint32_t>(10 + (c - 'A'));
            return true;
        }
        return false;
    }

    bool parse_hex4(std::uint32_t& out, std::string& error) {
        if (pos_ + 4 > input_.size()) {
            error = "truncated unicode escape";
            return false;
        }
        std::uint32_t val = 0;
        for (int i = 0; i < 4; ++i) {
            std::uint32_t nib = 0;
            if (!hex_value(input_[pos_++], nib)) {
                error = "invalid hex digit in unicode escape";
                return false;
            }
            val = (val << 4) | nib;
        }
        out = val;
        return true;
    }

    static void append_utf8(std::string& dst, std::uint32_t cp) {
        if (cp <= 0x7Fu) {
            dst.push_back(static_cast<char>(cp));
        } else if (cp <= 0x7FFu) {
            dst.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            dst.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp <= 0xFFFFu) {
            dst.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            dst.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            dst.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            dst.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            dst.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            dst.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            dst.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }

    bool parse_string(std::string& out, std::string& error) {
        out.clear();
        if (pos_ >= input_.size() || input_[pos_] != '"') {
            error = "expected '\"'";
            return false;
        }
        ++pos_;
        while (pos_ < input_.size()) {
            const unsigned char uc = static_cast<unsigned char>(input_[pos_++]);
            if (uc == '"') return true;
            if (uc < 0x20u) {
                error = "unescaped control character in string";
                return false;
            }
            if (uc != '\\') {
                out.push_back(static_cast<char>(uc));
                continue;
            }
            if (pos_ >= input_.size()) {
                error = "unterminated escape sequence";
                return false;
            }
            const char esc = input_[pos_++];
            switch (esc) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                std::uint32_t cp = 0;
                if (!parse_hex4(cp, error)) return false;
                if (cp >= 0xD800u && cp <= 0xDBFFu) {
                    if (pos_ + 2 <= input_.size() && input_[pos_] == '\\' && input_[pos_ + 1] == 'u') {
                        pos_ += 2;
                        std::uint32_t low = 0;
                        if (!parse_hex4(low, error)) return false;
                        if (low >= 0xDC00u && low <= 0xDFFFu) {
                            cp = 0x10000u + (((cp - 0xD800u) << 10) | (low - 0xDC00u));
                        } else {
                            cp = 0xFFFDu;
                        }
                    } else {
                        cp = 0xFFFDu;
                    }
                } else if (cp >= 0xDC00u && cp <= 0xDFFFu) {
                    cp = 0xFFFDu;
                }
                append_utf8(out, cp);
                break;
            }
            default:
                error = "invalid escape sequence";
                return false;
            }
        }
        error = "unterminated string";
        return false;
    }

    bool parse_number(JsonValue& out, std::string& error) {
        const std::size_t start = pos_;
        bool integer = true;
        if (input_[pos_] == '-') ++pos_;
        if (pos_ >= input_.size()) {
            error = "invalid number";
            return false;
        }
        if (input_[pos_] == '0') {
            ++pos_;
        } else if (input_[pos_] >= '1' && input_[pos_] <= '9') {
            while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') ++pos_;
        } else {
            error = "invalid number";
            return false;
        }
        if (pos_ < input_.size() && input_[pos_] == '.') {
            integer = false;
            ++pos_;
            if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
                error = "invalid fractional number";
                return false;
            }
            while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') ++pos_;
        }
        if (pos_ < input_.size() && (input_[pos_] == 'e' || input_[pos_] == 'E')) {
            integer = false;
            ++pos_;
            if (pos_ < input_.size() && (input_[pos_] == '+' || input_[pos_] == '-')) ++pos_;
            if (pos_ >= input_.size() || input_[pos_] < '0' || input_[pos_] > '9') {
                error = "invalid exponent in number";
                return false;
            }
            while (pos_ < input_.size() && input_[pos_] >= '0' && input_[pos_] <= '9') ++pos_;
        }
        const std::string token = input_.substr(start, pos_ - start);
        char* end_ptr = nullptr;
        const double value = std::strtod(token.c_str(), &end_ptr);
        if (!end_ptr || *end_ptr != '\0' || !std::isfinite(value)) {
            error = "number out of range";
            return false;
        }
        out.kind = JsonValue::Kind::Number;
        out.number = value;
        out.is_integer = integer;
        return true;
    }

    bool parse_array(JsonValue& out, int depth, std::string& error) {
        if (depth > max_depth_) {
            error = "nesting depth exceeds limit of " + std::to_string(max_depth_);
            return false;
        }
        out.kind = JsonValue::Kind::Array;
        ++pos_;
        skip_ws();
        if (pos_ < input_.size() && input_[pos_] == ']') {
            ++pos_;
            return true;
        }
        while (pos_ < input_.size()) {
            JsonValue elem;
            if (!parse_value(elem, depth, error)) return false;
            out.array.push_back(std::move(elem));
            skip_ws();
            if (pos_ >= input_.size()) break;
            if (input_[pos_] == ']') {
                ++pos_;
                return true;
            }
            if (input_[pos_] != ',') {
                error = "expected ',' or ']' in array";
                return false;
            }
            ++pos_;
            skip_ws();
        }
        error = "unterminated array";
        return false;
    }

    bool parse_object(JsonValue& out, int depth, std::string& error) {
        if (depth > max_depth_) {
            error = "nesting depth exceeds limit of " + std::to_string(max_depth_);
            return false;
        }
        out.kind = JsonValue::Kind::Object;
        ++pos_;
        skip_ws();
        if (pos_ < input_.size() && input_[pos_] == '}') {
            ++pos_;
            return true;
        }
        while (pos_ < input_.size()) {
            if (input_[pos_] != '"') {
                error = "expected string key in object";
                return false;
            }
            std::string key;
            if (!parse_string(key, error)) return false;
            skip_ws();
            if (pos_ >= input_.size() || input_[pos_] != ':') {
                error = "expected ':' after object key";
                return false;
            }
            ++pos_;
            skip_ws();
            JsonValue val;
            if (!parse_value(val, depth, error)) return false;
            out.object.emplace_back(std::move(key), std::move(val));
            skip_ws();
            if (pos_ >= input_.size()) break;
            if (input_[pos_] == '}') {
                ++pos_;
                return true;
            }
            if (input_[pos_] != ',') {
                error = "expected ',' or '}' in object";
                return false;
            }
            ++pos_;
            skip_ws();
        }
        error = "unterminated object";
        return false;
    }

    const std::string& input_;
    std::size_t pos_ = 0;
    int max_depth_ = 16;
};

} // namespace psynet_ui::detail
