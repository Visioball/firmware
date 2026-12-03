#pragma once

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <string>

class FakeSerial {
public:
    std::string output;
    int flushCount = 0;

    void print(const char* value) { output += value; }
    void println(const char* value) { output += value; output += '\n'; }
    void println() { output += '\n'; }
    void printf(const char* format, ...) {
        char buffer[128];
        va_list args;
        va_start(args, format);
        std::vsnprintf(buffer, sizeof(buffer), format, args);
        va_end(args);
        output += buffer;
    }
    void flush() { ++flushCount; }
};

inline FakeSerial Serial;
