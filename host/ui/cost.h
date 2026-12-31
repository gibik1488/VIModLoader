#pragma once
#include <stdint.h>

namespace vp {
namespace ui {

enum class Cost : uint8_t {
    Out,
    Mod,
    Shapes, Letters, Pictures, Unpack,
    Look, Pack,
    Upload,
    kCount
};
constexpr int kCosts = static_cast<int>(Cost::kCount);

inline uint64_t cost_ticks() {
#ifdef __x86_64__
    return __builtin_ia32_rdtsc();
#else
    return 0;
#endif
}
struct Costs { uint64_t ticks[kCosts]; };
inline Costs g_cost_all;
inline struct CostClock { Costs* mine; uint64_t at; Cost now; } g_cost;

inline Cost cost_switch(Cost to) {
    const uint64_t at = cost_ticks();
    CostClock& c = g_cost;
    g_cost_all.ticks[static_cast<int>(c.now)] += at - c.at;
    if (c.mine) c.mine->ticks[static_cast<int>(c.now)] += at - c.at;
    const Cost before = c.now;
    return c.at = at, c.now = to, before;
}

class CostIn {
public:
    explicit CostIn(Cost to) : before_(cost_switch(to)) {}
    ~CostIn() { cost_switch(before_); }
    CostIn(const CostIn&) = delete;
    CostIn& operator=(const CostIn&) = delete;

private:
    Cost before_;
};

}
}
