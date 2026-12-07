#pragma once

#include <cstdint>

inline uint32_t testTimeMs = 0;
inline uint32_t millis() { return testTimeMs; }
inline void delay(uint32_t ms) { testTimeMs += ms; }
