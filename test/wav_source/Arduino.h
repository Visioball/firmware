#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using std::min;
#define constrain(value, low, high) ((value) < (low) ? (low) : ((value) > (high) ? (high) : (value)))

inline long random(long) { return 0; }
inline long random(long minimum, long) { return minimum; }

class String {
public:
    String(const char *text) : value(text) {}
    bool endsWith(const char *suffix) const {
        const std::string end(suffix);
        return value.size() >= end.size() &&
               value.compare(value.size() - end.size(), end.size(), end) == 0;
    }
    bool startsWith(const char *prefix) const { return value.rfind(prefix, 0) == 0; }
    String substring(size_t start) const { return String(value.substr(start).c_str()); }
    void remove(size_t start) { value.erase(start); }
    size_t length() const { return value.size(); }
    const char *c_str() const { return value.c_str(); }
    friend String operator+(const char *prefix, const String &text) {
        return String((std::string(prefix) + text.value).c_str());
    }
private:
    std::string value;
};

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
