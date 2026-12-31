#pragma once
#include <stdint.h>
#include <string.h>

namespace vp {
namespace ui {

constexpr uint8_t kBc3White[8] = {0xff, 0xff, 0xff, 0xff, 0, 0, 0, 0};
constexpr uint8_t kBc3Levels[8] = {255, 0, 219, 182, 146, 109, 73, 36};

inline void bc3_block(const uint8_t alpha[16], uint8_t out[16]) {
    uint64_t bits = 0;
    for (int i = 0; i < 16; i++) {
        int best = 0, off = 256;
        for (int k = 0; k < 8; k++) {
            const int d = kBc3Levels[k] > alpha[i] ? kBc3Levels[k] - alpha[i] : alpha[i] - kBc3Levels[k];
            if (d < off) best = k, off = d;
        }
        bits |= static_cast<uint64_t>(best) << (3 * i);
    }
    out[0] = 255, out[1] = 0;
    memcpy(out + 2, &bits, 6);
    memcpy(out + 8, kBc3White, sizeof kBc3White);
}
inline uint8_t bc3_alpha(const uint8_t* block, int x, int y) {
    uint64_t bits = 0;
    memcpy(&bits, block + 2, 6);
    const int k = static_cast<int>(bits >> (3 * (y * 4 + x)) & 7);
    return static_cast<uint8_t>(k == 0 ? 255 : k == 1 ? 0 : (8 - k) * 255 / 7);
}

}
}
