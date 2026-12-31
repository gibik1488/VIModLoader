#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct HitchReport {
    uint32_t count, ours;
    uint32_t worst_ms, mods_ms;
    const char* who;
    uint32_t who_ms;
};

class Hitches {
public:
    void note(const char* who, uint64_t us) {
        if (us > piece_) piece_ = us, who_ = who;
    }
    void frame(uint32_t passed, uint64_t took, uint64_t mods) {
        const uint64_t each = passed ? took / passed : 0;
        if (each && took < kStopped) judge(each, mods);
        piece_ = 0, who_ = nullptr;
    }
    bool report(uint64_t now, HitchReport* out) {
        if (since_ && now - since_ < kEach) return false;
        since_ = now;
        if (!sum_.count) return false;
        *out = sum_, sum_ = {};
        return true;
    }

private:
    static constexpr uint64_t kStopped = 1000000;
    static constexpr uint64_t kEach = 10000000;
    static constexpr int kSettled = 15;
    void judge(uint64_t each, uint64_t mods) {
        if (!usual_ || each < usual_ + usual_ / 2) {
            usual_ = usual_ ? (usual_ * 15 + each) / 16 : each, row_ = 0;
            return;
        }
        if (++row_ >= kSettled) {
            usual_ = each, row_ = 0;
            return;
        }
        sum_.count++, sum_.ours += mods >= (each - usual_) / 2 && mods * 4 > each;
        if (each / 1000 <= sum_.worst_ms) return;
        sum_.worst_ms = static_cast<uint32_t>(each / 1000), sum_.mods_ms = static_cast<uint32_t>(mods / 1000);
        sum_.who = who_, sum_.who_ms = static_cast<uint32_t>(piece_ / 1000);
    }
    uint64_t usual_ = 0, since_ = 0, piece_ = 0;
    const char* who_ = nullptr;
    int row_ = 0;
    HitchReport sum_{};
};

}
}
