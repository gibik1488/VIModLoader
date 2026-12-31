// Standalone test. No console, controller or game required.
#include "../host/ui/pc_mapping.h"
#include <cassert>

int main() {
    using namespace vp;
    PcMapping keys;
    const struct { uint32_t key, button; } bindings[] = {
        {0x73, kPadUp}, {0x74, kPadRight}, {0x2d, kPadDown}, {'H', kPadLeft}, {'E', kPadCross}
    };
    for (auto binding : bindings) {
        const auto key = binding.key;
        const auto buttons = kPadL1 | binding.button;
        assert(keys.state(key, 0) == 0);
        assert(keys.state(key, kPadL1) == 0);
        assert(keys.state(key, binding.button) == 0);
        assert(keys.state(key, buttons) == 0x8001);
        assert(keys.state(key, buttons) == 0x8000);
        assert(keys.state(key, buttons | kPadR1) == 0x8000);
        assert(keys.state(key, binding.button) == 0);
        assert(keys.state(key, buttons) == 0x8001);
        assert(keys.state(key, kPadL1) == 0);
        for (auto other : bindings)
            if (other.key != key) assert(keys.state(other.key, buttons) == 0);
    }
    assert(keys.state('X', ~0u) == 0);
    assert(keys.state(0x70, ~0u) == 0);
    assert(keys.state('E', kPadCross | kPadL1 | kPadLeft) == 0x8001);
    assert(keys.state('H', kPadCross | kPadL1 | kPadLeft) == 0x8001);
}
