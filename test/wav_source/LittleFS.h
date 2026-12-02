#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

inline std::vector<uint8_t> fakeWav;

class File {
public:
    explicit File(bool exists = true) : exists(exists) {}
    explicit operator bool() const { return exists; }
    bool isDirectory() const { return false; }
    File openNextFile() const { return File(false); }
    const char *name() const { return "/test.wav"; }
    size_t size() const { return fakeWav.size(); }
    size_t read(uint8_t* output, size_t count) {
        count = std::min(count, fakeWav.size() - offset);
        std::memcpy(output, fakeWav.data() + offset, count);
        offset += count;
        return count;
    }
    void close() {}
private:
    bool exists;
    size_t offset = 0;
};

struct FakeLittleFS {
    File open(const char*, const char* = "r") { return File{}; }
};
inline FakeLittleFS LittleFS;
