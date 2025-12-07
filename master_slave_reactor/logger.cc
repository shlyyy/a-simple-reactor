#include "logger.h"

namespace reactor {

std::shared_ptr<spdlog::logger> Logger::logger_ = nullptr;

void Logger::Init() {
    if (!logger_) {
        logger_ = spdlog::stdout_color_mt("reactor");
        spdlog::set_level(spdlog::level::info);
        logger_->info("Logger initialized");
    }
}

std::shared_ptr<spdlog::logger> Logger::Instance() {
    if (!logger_) {
        Init();
    }
    return logger_;
}

void Logger::SetLevel(spdlog::level::level_enum level) {
    Init();
    spdlog::set_level(level);
    logger_->set_level(level);
}

}  // namespace reactor
