#pragma once

#include <Arduino.h>
#include <atomic>

namespace SerialLogging {
inline std::atomic<bool>& state() {
    static std::atomic<bool> enabled{true};
    return enabled;
}

inline bool enabled() {
    return state().load(std::memory_order_relaxed);
}

inline void setEnabled(bool value) {
    state().store(value, std::memory_order_relaxed);
}

inline void finishStartup() {
    if (enabled()) {
        Serial.println("[SYSTEM] Startup complete; serial logging off. Send L to toggle.");
        Serial.flush();
    }
    setEnabled(false);
}

inline bool handleCommand(char command) {
    if (command != 'l' && command != 'L') return false;
    const bool next = !enabled();
    setEnabled(next);
    Serial.printf("[CMD] Serial logging: %s\n", next ? "ON" : "OFF");
    return true;
}
}

#define LOG_PRINT(...) do { if (SerialLogging::enabled()) Serial.print(__VA_ARGS__); } while (0)
#define LOG_PRINTLN(...) do { if (SerialLogging::enabled()) Serial.println(__VA_ARGS__); } while (0)
#define LOG_PRINTF(...) do { if (SerialLogging::enabled()) Serial.printf(__VA_ARGS__); } while (0)
#define LOG_FLUSH() do { if (SerialLogging::enabled()) Serial.flush(); } while (0)
