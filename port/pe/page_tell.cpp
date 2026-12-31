#include "page_tell.h"

#include "host_api.h"
#include "page_time.h"
#include "thread.h"
#include "win.h"

#ifndef VP_PAGE_MS
#define VP_PAGE_MS 200
#endif

namespace vp {
namespace pe {
namespace {

using ui::Cost;
using ui::Costs;

PageTime g_time;
CostMark g_pressed;
const Thread* g_page_thread;

CostMark mark_of(const Thread* t) {
    ui::cost_switch(ui::g_cost.now);
    return {real_us(), ui::g_cost_all, t ? t->cost : Costs{}};
}
void tell(const char* why, int w, int h, uint32_t before, const CostMark& from, const CostMark& to) {
    constexpr int kMost = VP_PAGE_MS ? 40 : 4000;
    static int told;
    const uint64_t us = to.at - from.at;
    if (us < uint64_t{VP_PAGE_MS} * 1000 || told == kMost) return;
    const double each = thread_us_per_tick() / 1000;
    const auto mine = [&](Cost c) { return static_cast<double>(to.mine.ticks[static_cast<int>(c)] - from.mine.ticks[static_cast<int>(c)]) * each; };
    double worked = 0, others = 0;
    for (int i = static_cast<int>(Cost::Mod); i <= static_cast<int>(Cost::Pack); i++) worked += mine(static_cast<Cost>(i)), others += static_cast<double>(to.all.ticks[i] - from.all.ticks[i]) * each;
    others -= worked;
    const double rest = static_cast<double>(us) / 1000 - worked - others;
    char ago[48] = "";
    if (before) snprintf(ago, sizeof ago, " (y %u ms antes, el boton)", before / 1000);
    told++, logf("[pe] pagina de %dx%d, %u ms %s%s: mod %.1f, figuras %.1f, letras %.1f, imagenes %.1f, abrirlas %.1f, comparar %.1f, comprimir %.1f; otros hilos %.1f; esperando turno %.1f",
                 w, h, static_cast<uint32_t>(us / 1000), why, ago, mine(Cost::Mod), mine(Cost::Shapes), mine(Cost::Letters), mine(Cost::Pictures), mine(Cost::Unpack), mine(Cost::Look), mine(Cost::Pack),
                 others, rest > 0 ? rest : 0.);
}

}

void page_pressed(const void* front) {
    g_pressed = mark_of(g_page_thread);
    g_time.pressed(front, g_pressed.at);
}
void page_stroke() {
    Thread* const me = thread_now();
    if (!me->stroke.at) me->stroke = mark_of(me);
}
bool page_painted(const void* window, int w, int h, bool up, bool changed) {
    Thread* const me = thread_now();
    const CostMark now = mark_of(me);
    const CostMark began = me->stroke.at ? me->stroke : now;
    me->stroke.at = 0;
    const PageTime::Answer a = g_time.painted(window, up, changed, began.at);
    if (a.why == PageTime::kOpening) tell("al abrirse", w, h, static_cast<uint32_t>(a.before), began, now);
    if (a.why == PageTime::kButton) tell("tras un boton", w, h, 0, me == g_page_thread ? g_pressed : began, now);
    g_page_thread = me;
    return a.why != PageTime::kNothing;
}

}
}
