#pragma once
#include <cstdint>

inline uint32_t testTimeMs = 0;
inline bool testChargerPresent = false;
inline uint32_t millis() { return testTimeMs; }
inline constexpr int HIGH = 1;
inline int digitalRead(uint8_t) { return testChargerPresent ? HIGH : 0; }

struct TestSerial {
  template <typename... Args> void print(Args...) {}
  template <typename... Args> void println(Args...) {}
  template <typename... Args> void printf(Args...) {}
  void flush() {}
};
inline TestSerial Serial;
