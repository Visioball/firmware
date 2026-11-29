#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using std::min;

struct FakeSerial {
    template <typename... Args> void print(Args...) {}
    template <typename... Args> void println(Args...) {}
    template <typename... Args> void printf(Args...) {}
    void flush() {}
};
inline FakeSerial Serial;

inline bool fakePsramFound = true;
inline bool psramFound() { return fakePsramFound; }
struct FakeEsp {
    size_t getFreePsram() const { return 0; }
};
inline FakeEsp ESP;
