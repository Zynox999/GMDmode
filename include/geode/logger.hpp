#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace geode {

enum class LogLevel {
    info,
    warning,
    error
};

class Logger {
public:
    static void write(LogLevel level, std::string_view message);
    static bool set_file(const std::filesystem::path& path);
    static std::vector<std::string> entries();
    static bool clear();
};

} // namespace geode
