#pragma once

#include <string>
#include <vector>
#include <mutex>
#include <fmt/format.h>

enum UpdateStatus {
    UPDATE_CONTINUE = 0,
    UPDATE_STOP,
    UPDATE_ERROR
};

class Logger {
public:
    static Logger& Get() {
        static Logger instance;
        return instance;
    }

    void AddLog(const std::string& message) {
        std::lock_guard<std::mutex> lock(mutex_);
        logs_.push_back(message);
        fmt::print("{}\n", message);
        fflush(stdout);
    }

    void Clear() {
        std::lock_guard<std::mutex> lock(mutex_);
        logs_.clear();
    }

    std::vector<std::string> GetLogs() {
        std::lock_guard<std::mutex> lock(mutex_);
        return logs_;
    }

private:
    Logger() = default;
    std::mutex mutex_;
    std::vector<std::string> logs_;
};

#define LOG(format_str, ...) \
    Logger::Get().AddLog(fmt::format(format_str, ##__VA_ARGS__))
