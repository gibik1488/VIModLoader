#include "pc_ahead.h"

#include <stddef.h>

#include "../../host/core/native_call.h"
#include "../../host/core/watch.h"
#include "abi.h"
#include "pc_natives.h"
#include "thread.h"

namespace vp {
bool is_own_ctx(const void* ctx);
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

constexpr int kHooks = 6;
constexpr uint8_t kFirst = 0x56;
constexpr uint32_t kWaitMs = 100;
constexpr uint64_t kMostBytes = 16;
struct Hook { uint32_t rva; uint64_t which, native; bool told; uint32_t missed; };
Hook g_hooks[kHooks] = {{0x3C0C030, 0, 0, false, 0}, {0x3C0ED20, 0, 0, false, 0}, {0x3C0FA70, 0, 0, false, 0},
                        {0x3C17B00, 0, 0, false, 0}, {0x3E82F40, 0, 0, false, 0}, {0x3E8A3F0, 0, 0, false, 0}};
struct Ask { int hook; NativeCtx* ctx; bool ran; };
Ask* g_ask;
uint64_t g_image;
static_assert(offsetof(NativeCtx, argc) == offsetof(PcNativeContext, argc), "el contexto es el mismo en los dos juegos");

bool changed(const Hook& h) { return g_image && *reinterpret_cast<const volatile uint8_t*>(g_image + h.rva) != kFirst; }
void really(const Hook& h, NativeCtx* ctx) {
    if (const uint64_t original = watch_original(h.native)) reinterpret_cast<void (*)(NativeCtx*)>(original)(ctx);
}
void to_mod(void* p) {
    Ask& a = *static_cast<Ask*>(p);
    g_ask = &a;
    reinterpret_cast<MsFn<void, NativeCtx*>>(g_image + g_hooks[a.hook].rva)(a.ctx);
    g_ask = nullptr;
}
template <int I> void on_native(NativeCtx* ctx) {
    Hook& h = g_hooks[I];
    if (is_own_ctx(ctx) || !changed(h)) return really(h, ctx);
    Ask a = {I, ctx, false};
    if (thread_visit(kWaitMs, &to_mod, &a)) return;
    if (g_ask == &a) g_ask = nullptr;
    if (h.missed++ == 0) logf("[pe] +%#x: el mod no ha podido atender un native", h.rva);
    if (!a.ran) really(h, ctx);
}
template <int I> void before(PcNativeContext* c) {
    Hook& h = g_hooks[I];
    if (g_ask && g_ask->hook == I && reinterpret_cast<PcNativeContext*>(g_ask->ctx) == c) return g_ask->ran = true, really(h, g_ask->ctx);
    if (g_ask && g_ask->hook == I) g_ask->ran = true;
    reinterpret_cast<MsFn<void, PcNativeContext*, uint64_t>>(pc_native_gate())(c, h.which);
}
constexpr void (*kOn[kHooks])(NativeCtx*) = {&on_native<0>, &on_native<1>, &on_native<2>, &on_native<3>, &on_native<4>, &on_native<5>};

void take_over(int i) {
    Hook& h = g_hooks[i];
    if (h.told || !changed(h)) return;
    const uint64_t id = pc_native_id(h.which);
    if (!h.native) h.native = watch_address_of(id);
    const WatchState s = h.native ? watch_native(id, reinterpret_cast<uint64_t>(kOn[i])) : kWatchFailed;
    if (s == kWatchWanted) return;
    h.told = true;
    logf("[pe] un mod se pone delante del native %016llx (+%#x): %s", static_cast<unsigned long long>(id), h.rva, s == kWatchOn ? "hecho" : "no se puede");
}

}

void pc_ahead_install(uint64_t image) {
    g_image = image;
    for (Hook& h : g_hooks) h.told = !pc_native_at(h.rva, &h.which);
}
uint64_t pc_ahead_call(PcCall which) {
    static const uint64_t kBefore[kHooks] = {
        reinterpret_cast<uint64_t>(&Ms<&before<0>>::call), reinterpret_cast<uint64_t>(&Ms<&before<1>>::call), reinterpret_cast<uint64_t>(&Ms<&before<2>>::call),
        reinterpret_cast<uint64_t>(&Ms<&before<3>>::call), reinterpret_cast<uint64_t>(&Ms<&before<4>>::call), reinterpret_cast<uint64_t>(&Ms<&before<5>>::call)};
    const int i = static_cast<int>(which) - static_cast<int>(PcCall::Ahead0);
    return i >= 0 && i < kHooks ? kBefore[i] : 0;
}
bool pc_ahead_opens(uint64_t at, uint64_t n) {
    for (const Hook& h : g_hooks)
        if (g_image && at == g_image + h.rva && n <= kMostBytes) return true;
    return false;
}
void pc_ahead_frame() {
    for (int i = 0; i < kHooks; i++) take_over(i);
}

}
}
