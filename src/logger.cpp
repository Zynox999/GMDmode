#include "geode/logger.hpp"

#include <chrono>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>

namespace geode {
namespace {

std::mutex& logger_mutex() {
    static std::mutex mutex;
    return mutex;
}

std::vector<std::string>& log_entries() {
    static std::vector<std::string> entries;
    return entries;
}

std::filesystem::path& log_path() {
    static std::filesystem::path path;
    return path;
}

const char* level_name(LogLevel level) {
    switch (level) {
    case LogLevel::warning: return "WARN";
    case LogLevel::error: return "ERROR";
    default: return "INFO";
    }
}

std::string timestamp_now() {
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm local_time{};
#ifdef _WIN32
    localtime_s(&local_time, &time);
#else
    localtime_r(&time, &local_time);
#endif
    std::ostringstream output;
    output << std::put_time(&local_time, "%Y-%m-%d %H:%M:%S");
    return output.str();
}

} // namespace

void Logger::write(LogLevel level, std::string_view message) {
    const std::string line = "[" + timestamp_now() + "] [" +
        level_name(level) + "] " + std::string(message);

    std::lock_guard<std::mutex> lock(logger_mutex());
    log_entries().push_back(line);
    std::cout << line << '\n';

    if (!log_path().empty()) {
        std::ofstream output(log_path(), std::ios::app);
        if (output) output << line << '\n';
    }
}

bool Logger::set_file(const std::filesystem::path& path) {
    std::lock_guard<std::mutex> lock(logger_mutex());
    std::error_code error;
    if (!path.parent_path().empty()) {
        std::filesystem::create_directories(path.parent_path(), error);
        if (error) return false;
    }

    std::ofstream output(path, std::ios::app);
    if (!output) return false;
    log_path() = path;
    return true;
}

std::vector<std::string> Logger::entries() {
    std::lock_guard<std::mutex> lock(logger_mutex());
    return log_entries();
}

bool Logger::clear() {
    std::lock_guard<std::mutex> lock(logger_mutex());
    log_entries().clear();
    if (log_path().empty()) return true;

    std::ofstream output(log_path(), std::ios::trunc);
    return static_cast<bool>(output);
}

} // namespace geode
