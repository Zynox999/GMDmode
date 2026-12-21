#include "geode/logger.hpp"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>

namespace geode {

void Logger::write(LogLevel level, std::string_view message) {
    static std::mutex output_mutex;
    const auto now = std::chrono::system_clock::now();
    const auto time = std::chrono::system_clock::to_time_t(now);

    const char* label = "INFO";
    if (level == LogLevel::warning) label = "WARN";
    if (level == LogLevel::error) label = "ERROR";

    std::lock_guard<std::mutex> lock(output_mutex);
    std::tm local_time{};
#ifdef _WIN32
    localtime_s(&local_time, &time);
#else
    localtime_r(&time, &local_time);
#endif
    std::cout << '[' << std::put_time(&local_time, "%H:%M:%S")
              << "] [" << label << "] " << message << '\n';
}

} // namespace geode
