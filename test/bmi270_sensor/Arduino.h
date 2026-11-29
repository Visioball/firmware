#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

constexpr float DEG_TO_RAD = 0.01745329252f;
constexpr float RAD_TO_DEG = 57.295779513f;
constexpr int OUTPUT = 1;
constexpr int HIGH = 1;
inline void pinMode(int, int) {}
inline void digitalWrite(int, int) {}
inline void delay(unsigned long) {}
inline uint32_t millis() { return 100; }

struct FakeSerial {
    template <typename... Args> void print(Args...) {}
    template <typename... Args> void println(Args...) {}
    template <typename... Args> void printf(Args...) {}
    void flush() {}
};
inline FakeSerial Serial;
