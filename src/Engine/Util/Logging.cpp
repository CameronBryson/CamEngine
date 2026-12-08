#include "pch.hpp"
#include "Logging.hpp"
#include <array>
#include <cstdio>
#include <filesystem>
#include <utility>

namespace logging {

// Global loggers
std::shared_ptr<spdlog::logger> gEngineLogger;
std::shared_ptr<spdlog::logger> gGraphicsLogger;
std::shared_ptr<spdlog::logger> gResourceLogger;

namespace {

using StartupLoggers = std::array<std::shared_ptr<spdlog::logger>, 3>;
std::filesystem::path logDirectory;

template <typename Sink, typename... Args>
void attachFileSink(const StartupLoggers& loggers, const std::filesystem::path& path, Args&&... args) {
    try {
        auto sink = std::make_shared<Sink>(path.string(), std::forward<Args>(args)...);
        sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%l] [%n] %v");
        for (const auto& logger : loggers) {
            logger->sinks().push_back(sink);
        }
    }
    catch (const spdlog::spdlog_ex& e) {
        std::fprintf(stderr, "Logging: could not open '%s': %s\n", path.string().c_str(), e.what());
    }
}

} // namespace

bool init(const std::filesystem::path& directory, LogLevel level) {
    if (gEngineLogger) {
        return true;
    }

    StartupLoggers loggers;
    std::size_t registered = 0;
    try {
        auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
        console_sink->set_pattern("[%Y-%m-%d %H:%M:%S.%e] [%^%l%$] [%n] %v");

        loggers = {
            std::make_shared<spdlog::logger>("engine", console_sink),
            std::make_shared<spdlog::logger>("graphics", console_sink),
            std::make_shared<spdlog::logger>("resource", console_sink)
        };
        for (const auto& logger : loggers) {
            logger->sinks().reserve(3);
            spdlog::register_logger(logger);
            ++registered;
        }

        // spdlog::shutdown removes the default logger along with the named loggers.
        if (!spdlog::default_logger()) {
            spdlog::set_default_logger(std::make_shared<spdlog::logger>("", console_sink));
        }
        setGlobalLevel(level);
        spdlog::flush_on(spdlog::level::err);
        loadEnvLevels();

        logDirectory = directory;
        if (!logDirectory.empty()) {
            std::error_code directory_error;
            std::filesystem::create_directories(logDirectory, directory_error);
            if (directory_error) {
                std::fprintf(stderr, "Logging: could not prepare '%s': %s\n",
                             logDirectory.string().c_str(), directory_error.message().c_str());
            }
            else {
                attachFileSink<spdlog::sinks::basic_file_sink_mt>(loggers, logDirectory / "engine.log", true);
                attachFileSink<spdlog::sinks::rotating_file_sink_mt>(loggers, logDirectory / "engine_rotating.log",
                                                                   5 * 1024 * 1024, 3);
            }
        }
    }
    catch (const std::exception& e) {
        logDirectory.clear();
        while (registered != 0) {
            spdlog::drop(loggers[--registered]->name());
        }
        std::fprintf(stderr, "Error initializing logging system: %s\n", e.what());
        return false;
    }

    gEngineLogger = std::move(loggers[0]);
    gGraphicsLogger = std::move(loggers[1]);
    gResourceLogger = std::move(loggers[2]);
    LOG_INFO(gEngineLogger, "Logging system initialized");
    return true;
}

void setGlobalLevel(LogLevel level) {
    spdlog::set_level(static_cast<spdlog::level::level_enum>(level));
}

void setLoggerLevel(const std::string& loggerName, LogLevel level) {
	if (const auto logger = spdlog::get(loggerName)) {
        logger->set_level(static_cast<spdlog::level::level_enum>(level));
    }
}

LogLevel getGlobalLevel() {
    const auto logger = spdlog::default_logger();
    return logger ? static_cast<LogLevel>(logger->level()) : LogLevel::Off;
}

LogLevel getLoggerLevel(const std::string& loggerName) {
	if (const auto logger = spdlog::get(loggerName)) {
        return static_cast<LogLevel>(logger->level());
    }
    return LogLevel::Off;
}

void loadEnvLevels() {
    try {
        spdlog::cfg::load_env_levels();
    }
    catch (const std::exception& e) {
        std::fprintf(stderr, "Logging: could not load SPDLOG_LEVEL: %s\n", e.what());
    }
}

std::shared_ptr<spdlog::logger> createRotatingLogger(
    const std::string& name, 
    const std::string& filename, 
    size_t max_size, 
    size_t max_files) 
{
    try {
        auto logger = spdlog::rotating_logger_mt(name, filename, max_size, max_files);
        LOG_DEBUG(gEngineLogger, "Created rotating logger '{}' to file {}", name, filename);
        return logger;
    }
    catch (const std::exception& e) {
        LOG_ERROR(gEngineLogger, "Failed to create rotating logger '{}': {}", name, e.what());
        return nullptr;
    }
}

void flushAll() {
    spdlog::apply_all([](const std::shared_ptr<spdlog::logger>& l) { l->flush(); });
}

void shutdown() {
    if (!gEngineLogger) {
        return;
    }
    LOG_INFO(gEngineLogger, "Shutting down logging system");
    flushAll();
    spdlog::shutdown();
    gResourceLogger.reset();
    gGraphicsLogger.reset();
    gEngineLogger.reset();
    logDirectory.clear();
}

std::shared_ptr<spdlog::logger> getLogger(const std::string& name) {
    auto logger = spdlog::get(name);
    if (!logger) {
        // Create a new logger if it doesn't exist
        logger = std::make_shared<spdlog::logger>(name, std::make_shared<spdlog::sinks::stdout_color_sink_mt>());
        if (!logDirectory.empty()) {
            logger->sinks().push_back(std::make_shared<spdlog::sinks::basic_file_sink_mt>(
                (logDirectory / (name + ".log")).string(), true));
        }
        spdlog::register_logger(logger);
        LOG_DEBUG(gEngineLogger, "Created new logger: {}", name);
    }
    return logger;
}

} // namespace logging
