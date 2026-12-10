// Small JSON value type with an ordered object, a strict parser and a serializer.
// Used only at the HTTP boundary; domain classes never see JSON.
#pragma once

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace json {

class Value {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    using Array = std::vector<Value>;
    using Object = std::vector<std::pair<std::string, Value>>;

    Value() = default;
    Value(std::nullptr_t) {}
    Value(bool b) : type_(Type::Bool), bool_(b) {}
    Value(int n) : Value(static_cast<long long>(n)) {}
    Value(long n) : Value(static_cast<long long>(n)) {}
    Value(long long n) : type_(Type::Number), int_(n), double_(static_cast<double>(n)), isInteger_(true) {}
    Value(unsigned long n) : Value(static_cast<long long>(n)) {}
    Value(unsigned long long n) : Value(static_cast<long long>(n)) {}
    Value(double d);
    Value(const char* s) : type_(Type::String), string_(s) {}
    Value(std::string s) : type_(Type::String), string_(std::move(s)) {}
    Value(Array a) : type_(Type::Array), array_(std::move(a)) {}

    static Value array() { return Value(Array{}); }
    static Value object();

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isBool() const { return type_ == Type::Bool; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isArray() const { return type_ == Type::Array; }
    bool isObject() const { return type_ == Type::Object; }

    // Typed accessors throw std::invalid_argument on a type mismatch.
    bool asBool() const;
    long long asInt() const;  // accepts only integral numbers
    double asDouble() const;
    const std::string& asString() const;
    const Array& asArray() const;
    const Object& asObject() const;

    // Object helpers. set() replaces an existing key and returns *this for chaining.
    Value& set(const std::string& key, Value value);
    const Value* find(const std::string& key) const;
    const Value& operator[](const std::string& key) const;  // throws if the key is missing

    // Array helper.
    Value& push(Value value);

    std::string dump() const;

private:
    void dumpTo(std::string& out) const;

    Type type_ = Type::Null;
    bool bool_ = false;
    long long int_ = 0;
    double double_ = 0.0;
    bool isInteger_ = false;
    std::string string_;
    Array array_;
    Object object_;
};

// Parses a complete JSON document; throws std::invalid_argument on malformed input.
Value parse(const std::string& text);

}  // namespace json
