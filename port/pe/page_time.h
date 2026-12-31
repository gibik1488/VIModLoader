#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

class PageTime {
public:
    enum Why : uint8_t { kNothing, kButton, kOpening };
    struct Answer { Why why; uint64_t from, before; };

    void pressed(const void* front, uint64_t now) { on_ = front, at_ = now, waiting_ = front != nullptr; }
    Answer painted(const void* window, bool up, bool changed, uint64_t began) {
        if (!up) return {kOpening, began, at_ && began >= at_ && began - at_ < kMost ? began - at_ : 0};
        if (!waiting_ || window != on_ || began < at_ || !changed) return {kNothing, 0, 0};
        waiting_ = false;
        return {began - at_ < kMost ? kButton : kNothing, at_, 0};
    }

private:
    static constexpr uint64_t kMost = 1000000;
    const void* on_ = nullptr;
    uint64_t at_ = 0;
    bool waiting_ = false;
};

}
}
