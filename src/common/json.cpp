#include "common/json.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace json {

namespace {

constexpr int kMaxDepth = 64;

std::invalid_argument typeError(const char* expected) {
    return std::invalid_argument(std::string("Expected a JSON ") + expected);
}

void appendUtf8(std::string& out, unsigned codePoint) {
    if (codePoint < 0x80) {
        out += static_cast<char>(codePoint);
    } else if (codePoint < 0x800) {
        out += static_cast<char>(0xC0 | (codePoint >> 6));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else if (codePoint < 0x10000) {
        out += static_cast<char>(0xE0 | (codePoint >> 12));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (codePoint >> 18));
        out += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (codePoint & 0x3F));
    }
}

void dumpString(std::string& out, const std::string& s) {
    out += '"';
    for (const unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof buffer, "\\u%04x", c);
                    out += buffer;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

class Parser {
public:
    explicit Parser(const std::string& text) : text_(text) {}

    Value parseDocument() {
        Value value = parseValue(0);
        skipWhitespace();
        if (pos_ != text_.size()) fail("unexpected trailing characters");
        return value;
    }

private:
    [[noreturn]] void fail(const std::string& what) const {
        throw std::invalid_argument("Invalid JSON at offset " + std::to_string(pos_) + ": " + what);
    }

    void skipWhitespace() {
        while (pos_ < text_.size() &&
               (text_[pos_] == ' ' || text_[pos_] == '\n' || text_[pos_] == '\r' || text_[pos_] == '\t'))
            ++pos_;
    }

    bool consume(char expected) {
        skipWhitespace();
        if (pos_ < text_.size() && text_[pos_] == expected) {
            ++pos_;
            return true;
        }
        return false;
    }

    void expect(char expected) {
        if (!consume(expected)) fail(std::string("expected '") + expected + "'");
    }

    bool matchLiteral(const char* literal) {
        const std::string word(literal);
        if (text_.compare(pos_, word.size(), word) == 0) {
            pos_ += word.size();
            return true;
        }
        return false;
    }

    Value parseValue(int depth) {
        if (depth > kMaxDepth) fail("nesting too deep");
        skipWhitespace();
        if (pos_ >= text_.size()) fail("unexpected end of input");
        const char c = text_[pos_];
        if (c == '{') return parseObject(depth);
        if (c == '[') return parseArray(depth);
        if (c == '"') return Value(parseString());
        if (c == '-' || (c >= '0' && c <= '9')) return parseNumber();
        if (matchLiteral("true")) return Value(true);
        if (matchLiteral("false")) return Value(false);
        if (matchLiteral("null")) return Value(nullptr);
        fail("unexpected character");
    }

    Value parseObject(int depth) {
        expect('{');
        Value object = Value::object();
        if (consume('}')) return object;
        do {
            skipWhitespace();
            if (pos_ >= text_.size() || text_[pos_] != '"') fail("expected a string key");
            std::string key = parseString();
            expect(':');
            object.set(key, parseValue(depth + 1));
        } while (consume(','));
        expect('}');
        return object;
    }

    Value parseArray(int depth) {
        expect('[');
        Value array = Value::array();
        if (consume(']')) return array;
        do {
            array.push(parseValue(depth + 1));
        } while (consume(','));
        expect(']');
        return array;
    }

    unsigned parseHex4() {
        if (pos_ + 4 > text_.size()) fail("truncated \\u escape");
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            const char h = text_[pos_++];
            value <<= 4;
            if (h >= '0' && h <= '9') value |= static_cast<unsigned>(h - '0');
            else if (h >= 'a' && h <= 'f') value |= static_cast<unsigned>(h - 'a' + 10);
            else if (h >= 'A' && h <= 'F') value |= static_cast<unsigned>(h - 'A' + 10);
            else fail("invalid hex digit in \\u escape");
        }
        return value;
    }

    std::string parseString() {
        ++pos_;  // opening quote
        std::string out;
        while (true) {
            if (pos_ >= text_.size()) fail("unterminated string");
            const unsigned char c = static_cast<unsigned char>(text_[pos_++]);
            if (c == '"') return out;
            if (c < 0x20) fail("control character in string");
            if (c != '\\') {
                out += static_cast<char>(c);
                continue;
            }
            if (pos_ >= text_.size()) fail("unterminated escape");
            const char e = text_[pos_++];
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
                    unsigned codePoint = parseHex4();
                    if (codePoint >= 0xD800 && codePoint <= 0xDBFF) {
                        if (!matchLiteral("\\u")) fail("unpaired surrogate");
                        const unsigned low = parseHex4();
                        if (low < 0xDC00 || low > 0xDFFF) fail("invalid low surrogate");
                        codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (low - 0xDC00);
                    } else if (codePoint >= 0xDC00 && codePoint <= 0xDFFF) {
                        fail("unpaired surrogate");
                    }
                    appendUtf8(out, codePoint);
                    break;
                }
                default: fail("invalid escape");
            }
        }
    }

    Value parseNumber() {
        const std::size_t start = pos_;
        bool integral = true;
        if (text_[pos_] == '-') ++pos_;
        auto digits = [&] {
            const std::size_t first = pos_;
            while (pos_ < text_.size() && text_[pos_] >= '0' && text_[pos_] <= '9') ++pos_;
            if (pos_ == first) fail("expected digits");
        };
        digits();
        if (pos_ < text_.size() && text_[pos_] == '.') {
            integral = false;
            ++pos_;
            digits();
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E')) {
            integral = false;
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-')) ++pos_;
            digits();
        }
        const std::string token = text_.substr(start, pos_ - start);
        if (integral) {
            try {
                return Value(std::stoll(token));
            } catch (const std::out_of_range&) {
                // Too large for an integer: fall through to double.
            }
        }
        return Value(std::stod(token));
    }

    const std::string& text_;
    std::size_t pos_ = 0;
};

}  // namespace

Value::Value(double d) : type_(Type::Number), double_(d) {
    if (std::isfinite(d) && std::trunc(d) == d && std::fabs(d) < 9.0e15) {
        isInteger_ = true;
        int_ = static_cast<long long>(d);
    }
}

Value Value::object() {
    Value value;
    value.type_ = Type::Object;
    return value;
}

bool Value::asBool() const {
    if (type_ != Type::Bool) throw typeError("boolean");
    return bool_;
}

long long Value::asInt() const {
    if (type_ != Type::Number || !isInteger_) throw typeError("whole number");
    return int_;
}

double Value::asDouble() const {
    if (type_ != Type::Number) throw typeError("number");
    return double_;
}

const std::string& Value::asString() const {
    if (type_ != Type::String) throw typeError("string");
    return string_;
}

const Value::Array& Value::asArray() const {
    if (type_ != Type::Array) throw typeError("array");
    return array_;
}

const Value::Object& Value::asObject() const {
    if (type_ != Type::Object) throw typeError("object");
    return object_;
}

Value& Value::set(const std::string& key, Value value) {
    if (type_ != Type::Object) throw typeError("object");
    for (auto& [existing, slot] : object_) {
        if (existing == key) {
            slot = std::move(value);
            return *this;
        }
    }
    object_.emplace_back(key, std::move(value));
    return *this;
}

const Value* Value::find(const std::string& key) const {
    if (type_ != Type::Object) return nullptr;
    for (const auto& [existing, slot] : object_)
        if (existing == key) return &slot;
    return nullptr;
}

const Value& Value::operator[](const std::string& key) const {
    const Value* found = find(key);
    if (!found) throw std::invalid_argument("Missing field '" + key + "'");
    return *found;
}

Value& Value::push(Value value) {
    if (type_ != Type::Array) throw typeError("array");
    array_.push_back(std::move(value));
    return *this;
}

std::string Value::dump() const {
    std::string out;
    dumpTo(out);
    return out;
}

void Value::dumpTo(std::string& out) const {
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += bool_ ? "true" : "false"; break;
        case Type::Number:
            if (isInteger_) {
                out += std::to_string(int_);
            } else if (!std::isfinite(double_)) {
                out += "null";
            } else {
                char buffer[32];
                std::snprintf(buffer, sizeof buffer, "%.17g", double_);
                out += buffer;
            }
            break;
        case Type::String: dumpString(out, string_); break;
        case Type::Array: {
            out += '[';
            for (std::size_t i = 0; i < array_.size(); ++i) {
                if (i) out += ',';
                array_[i].dumpTo(out);
            }
            out += ']';
            break;
        }
        case Type::Object: {
            out += '{';
            for (std::size_t i = 0; i < object_.size(); ++i) {
                if (i) out += ',';
                dumpString(out, object_[i].first);
                out += ':';
                object_[i].second.dumpTo(out);
            }
            out += '}';
            break;
        }
    }
}

Value parse(const std::string& text) {
    return Parser(text).parseDocument();
}

}  // namespace json
