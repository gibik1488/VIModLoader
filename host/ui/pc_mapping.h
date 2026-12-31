#pragma once
#include "pad.h"

namespace vp {

// The optional layer adds state only for the five advertised virtual keys.
// It never takes pad buttons or sends synthetic events to the game.
class PcMapping {
    uint32_t held_ = 0;
public:
    static constexpr uint32_t button(uint32_t vk) {
        switch (vk) {
        case 0x73: return kPadUp;     // F4
        case 0x74: return kPadRight;  // F5
        case 0x2d: return kPadDown;   // Insert
        case 'H':  return kPadLeft;
        case 'E':  return kPadCross;
        default:   return 0;
        }
    }

    int state(uint32_t key, uint32_t pad) {
        const uint32_t bit = button(key);
        if (!bit) return 0;
        if (!(pad & kPadL1) || !(pad & bit)) {
            __atomic_fetch_and(&held_, ~bit, __ATOMIC_RELAXED);
            return 0;
        }
        // The high bit means held. Report the low bit once per press.
        const uint32_t before = __atomic_fetch_or(&held_, bit, __ATOMIC_RELAXED);
        return (before & bit) ? 0x8000 : 0x8001;
    }
};

}
