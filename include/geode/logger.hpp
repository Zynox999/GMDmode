#pragma once

#include <string_view>

namespace geode {

enum class LogLevel {
    info,
    warning,
    error
};

class Logger {
public:
    static void write(LogLevel level, std::string_view message);
};

} // namespace geode
