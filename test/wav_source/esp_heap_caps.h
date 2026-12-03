#pragma once

#include <cstddef>
#include <cstdlib>
#include <cstdint>

constexpr uint32_t MALLOC_CAP_SPIRAM = 1;
constexpr uint32_t MALLOC_CAP_8BIT = 2;
constexpr uint32_t MALLOC_CAP_INTERNAL = 4;
inline size_t fakePsramFree = 0;
inline size_t fakePsramLargest = 0;
inline size_t heap_caps_get_free_size(uint32_t) { return fakePsramFree; }
inline size_t heap_caps_get_largest_free_block(uint32_t) { return fakePsramLargest; }
inline void* heap_caps_malloc(size_t size, uint32_t) { return std::malloc(size); }
