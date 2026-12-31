#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace vp {

inline char low_letter(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c; }

inline uint64_t name64(const char* name) {
    constexpr uint64_t c1 = 0x87C3'7B91'1142'53D5ull, c2 = 0x4CF5'AD43'2745'937Full;
    const auto turn = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    const auto mix = [](uint64_t k) {
        k = (k ^ k >> 33) * 0xFF51'AFD7'ED55'8CCDull, k = (k ^ k >> 33) * 0xC4CE'B9FE'1A85'EC53ull;
        return k ^ k >> 33;
    };
    const size_t n = strlen(name);
    uint64_t h1 = 0, h2 = 0;
    for (size_t at = 0;; at += 16) {
        char block[16] = {};
        const size_t left = n - at < 16 ? n - at : 16;
        for (size_t i = 0; i < left; i++) block[i] = low_letter(name[at + i]);
        uint64_t k[2];
        memcpy(k, block, sizeof k);
        h1 ^= turn(k[0] * c1, 31) * c2;
        if (left < 16) {
            h2 ^= turn(k[1] * c2, 33) * c1;
            break;
        }
        h1 = (turn(h1, 27) + h2) * 5 + 0x52DC'E729, h2 ^= turn(k[1] * c2, 33) * c1, h2 = (turn(h2, 31) + h1) * 5 + 0x3849'5AB5;
    }
    h1 ^= n, h2 ^= n, h1 += h2, h2 += h1, h1 = mix(h1), h2 = mix(h2);
    return h1 + h2;
}

inline uint32_t name32(const char* name) {
    uint32_t h = 0;
    for (; *name; name++) h += static_cast<uint8_t>(low_letter(*name)), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}

}
