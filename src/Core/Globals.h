#pragma once

#include <string>
#include <vector>
#include <format>
#include <iostream>

enum UpdateStatus {
    UPDATE_CONTINUE = 0,
    UPDATE_STOP,
    UPDATE_ERROR
};

// Registro de mensajes del motor (se muestran en la ventana Console y en la salida estandar).
// El motor es de un solo hilo, asi que no necesita sincronizacion.
class Logger {
public:
    static Logger& Get() {
        static Logger instance;
        return instance;
    }

    void AddLog(const std::string& message) {
        logs.push_back(message);
        std::cout << message << '\n';
    }

    void Clear() { logs.clear(); }
    const std::vector<std::string>& GetLogs() const { return logs; }

private:
    Logger() = default;
    std::vector<std::string> logs;
};

#define LOG(format_str, ...) \
    Logger::Get().AddLog(std::format(format_str, ##__VA_ARGS__))
