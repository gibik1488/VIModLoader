#pragma once
#include <stdint.h>
#include <string.h>

namespace vp {

inline uint64_t name64(const char* name) {
    constexpr uint64_t c1 = 0x87C3'7B91'1142'53D5ull, c2 = 0x4CF5'AD43'2745'937Full;
    const auto turn = [](uint64_t x, int r) { return x << r | x >> (64 - r); };
    const auto mix = [](uint64_t k) {
        k = (k ^ k >> 33) * 0xFF51'AFD7'ED55'8CCDull, k = (k ^ k >> 33) * 0xC4CE'B9FE'1A85'EC53ull;
        return k ^ k >> 33;
    };
    const size_t n = strlen(name), whole = n & ~size_t{15};
    const auto word = [&](size_t from, size_t to) {
        uint64_t v = 0;
        for (size_t i = from; i < to && i < n; i++) {
            const char c = name[i];
            v |= static_cast<uint64_t>(static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c + 32 : c == '\\' ? '/' : c)) << 8 * (i - from);
        }
        return v;
    };
    uint64_t a = 0, b = 0;
    for (size_t i = 0; i < whole; i += 16) {
        a ^= turn(word(i, i + 8) * c1, 31) * c2, a = (turn(a, 27) + b) * 5 + 0x52DC'E729;
        b ^= turn(word(i + 8, i + 16) * c2, 33) * c1, b = (turn(b, 31) + a) * 5 + 0x3849'5AB5;
    }
    b ^= turn(word(whole + 8, whole + 16) * c2, 33) * c1, a ^= turn(word(whole, whole + 8) * c1, 31) * c2;
    a ^= n, b ^= n, a += b, b += a;
    a = mix(a), b = mix(b);
    return a + b;
}

}
