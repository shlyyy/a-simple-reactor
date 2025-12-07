#pragma once

#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/spdlog.h>

#include <cerrno>
#include <cstring>
#include <memory>

namespace reactor {

class Logger {
public:
    // Initialize the logger instance
    static void Init();

    // Get the logger instance (thread-safe)
    static std::shared_ptr<spdlog::logger> Instance();

    // Set log level
    static void SetLevel(spdlog::level::level_enum level);

    // Disable copy and move
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
    Logger(Logger&&) = delete;
    Logger& operator=(Logger&&) = delete;

private:
    Logger() = default;
    ~Logger() = default;

    static std::shared_ptr<spdlog::logger> logger_;
};

// Convenient logging macros
// Usage: LOG_INFO("message {}", arg);
#define LOG_TRACE(...) reactor::Logger::Instance()->trace(__VA_ARGS__)
#define LOG_DEBUG(...) reactor::Logger::Instance()->debug(__VA_ARGS__)
#define LOG_INFO(...) reactor::Logger::Instance()->info(__VA_ARGS__)
#define LOG_WARN(...) reactor::Logger::Instance()->warn(__VA_ARGS__)
#define LOG_ERROR(...) reactor::Logger::Instance()->error(__VA_ARGS__)
#define LOG_CRITICAL(...) reactor::Logger::Instance()->critical(__VA_ARGS__)

// Log error with errno information
// Usage: LOG_PERROR("operation failed");
#define LOG_PERROR(msg) reactor::Logger::Instance()->error("{}: {} ({})", msg, std::strerror(errno), errno)

}  // namespace reactor
