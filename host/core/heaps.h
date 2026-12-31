#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

constexpr int kHeaps = 3;
constexpr size_t kBigBlock = 1 << 20;
constexpr size_t kMiddleBlock = 4096;
constexpr uint64_t kHeapLow = 128ull << 20, kHeapVeryLow = 48ull << 20;
constexpr uint64_t kHeapSpare = 64ull << 20;

struct HeapRoom { uint64_t size, free, least; };

void heaps_use(const uint64_t (&at)[kHeaps]);
bool heap_room(int which, HeapRoom* out);
bool heap_elsewhere(size_t n);
void* heap_take(size_t n);
bool heap_give(void* p);

}
