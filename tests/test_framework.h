// Minimal test harness: TEST registers a case, CHECK* macros throw on failure.
#pragma once

#include <functional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace testing {

struct TestCase {
    std::string name;
    std::function<void()> body;
};

std::vector<TestCase>& registry();

struct Registrar {
    Registrar(const char* name, std::function<void()> body) {
        registry().push_back({name, std::move(body)});
    }
};

class Failure : public std::runtime_error {
public:
    Failure(const char* file, int line, const std::string& message)
        : std::runtime_error(std::string(file) + ":" + std::to_string(line) + ": " + message) {}
};

}  // namespace testing

#define TEST(name)                                                      \
    static void name();                                                 \
    static testing::Registrar name##_registrar(#name, name);            \
    static void name()

#define CHECK(cond)                                                     \
    do {                                                                \
        if (!(cond)) throw testing::Failure(__FILE__, __LINE__, "CHECK(" #cond ")"); \
    } while (0)

#define CHECK_EQ(actual, expected)                                      \
    do {                                                                \
        const auto check_a_ = (actual);                                \
        const auto check_e_ = (expected);                              \
        if (!(check_a_ == check_e_)) {                                  \
            std::ostringstream check_out_;                              \
            check_out_ << "CHECK_EQ(" #actual ", " #expected "): got [" \
                       << check_a_ << "], expected [" << check_e_ << "]"; \
            throw testing::Failure(__FILE__, __LINE__, check_out_.str()); \
        }                                                               \
    } while (0)

#define CHECK_THROWS(ExceptionType, expr)                               \
    do {                                                                \
        bool check_thrown_ = false;                                     \
        try {                                                           \
            (void)(expr);                                               \
        } catch (const ExceptionType&) {                                \
            check_thrown_ = true;                                       \
        }                                                               \
        if (!check_thrown_)                                             \
            throw testing::Failure(__FILE__, __LINE__,                  \
                                   "CHECK_THROWS(" #ExceptionType ", " #expr ") did not throw"); \
    } while (0)
