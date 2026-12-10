// Wall-clock timestamps for records and logs (local time).
#pragma once

#include <ctime>
#include <string>

namespace clockutil {

inline std::string format(const char* pattern) {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    char buffer[32];
    std::strftime(buffer, sizeof buffer, pattern, &local);
    return buffer;
}

inline std::string timestamp() { return format("%Y-%m-%d %H:%M:%S"); }
inline std::string timeOfDay() { return format("%H:%M:%S"); }

}  // namespace clockutil
