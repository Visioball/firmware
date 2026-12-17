#pragma once
#include <cstdint>

constexpr int HIGH = 1;
extern uint32_t fakeMillis;
extern int fakeCharger;
inline uint32_t millis() { return fakeMillis; }
inline int digitalRead(int) { return fakeCharger; }

struct FakeSerial {
    template <typename... Args> void print(Args...) {}
    template <typename... Args> void println(Args...) {}
    template <typename... Args> void printf(Args...) {}
    void flush() {}
};
extern FakeSerial Serial;
