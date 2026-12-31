#include "native_watch.h"

#include <string.h>

#include "gone.h"
#include "host_api.h"
#include "thread.h"

extern "C" int nativeWatch(uint64_t id, void (*watcher)(uint64_t, const uint64_t*, int, const uint64_t*));

namespace vp {
namespace pe {
namespace {
constexpr int kWatchers = 16, kPerNative = 4;
constexpr uint32_t kNotices = 128, kArgs = 16, kReturns = 4;
constexpr int kPointers = 3;
constexpr uint32_t kPointed = 64;
constexpr uint64_t kLowest = 1ull << 32;

struct Watching { uint64_t id; WatcherFn fn; };
struct Pointed { uint32_t arg, size; alignas(8) uint8_t bytes[kPointed]; };
struct Notice { uint64_t id, args[kArgs], ret[kReturns]; int argc, pointers; Pointed at[kPointers]; };

Watching g_watching[kWatchers];
int g_count;
Notice g_notices[kNotices];
uint32_t g_first, g_next, g_lost;
bool g_told, g_lock;
HostRegion g_region;
uint32_t g_region_at;

struct Guard {
    static constexpr int kSpins = 1 << 12;
    bool held = false;
    Guard() { for (int i = 0; i < kSpins && !held; i++) held = !__atomic_exchange_n(&g_lock, true, __ATOMIC_ACQUIRE); }
    ~Guard() { if (held) __atomic_store_n(&g_lock, false, __ATOMIC_RELEASE); }
};

uint32_t room_at(uint64_t p) {
    if (p < kLowest || p >> 47 || p % 4) return 0;
    const uint32_t now = host_ms();
    if (now != g_region_at || p < g_region.begin || p >= g_region.end) g_region = host_region_now(p), g_region_at = now;
    if (!g_region.exists || !g_region.readable || p < g_region.begin || p >= g_region.end) return 0;
    const uint64_t left = g_region.end - p;
    return left < kPointed ? static_cast<uint32_t>(left) : kPointed;
}
}

void native_watch_heard(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret) {
    const Guard guard;
    if (!guard.held || g_next - g_first == kNotices) return void(__atomic_add_fetch(&g_lost, 1, __ATOMIC_RELAXED));
    Notice& n = g_notices[g_next % kNotices];
    n.id = id, n.pointers = 0;
    n.argc = argc < 0 ? 0 : argc < static_cast<int>(kArgs) ? argc : static_cast<int>(kArgs);
    if (n.argc) memcpy(n.args, args, static_cast<size_t>(n.argc) * 8);
    ret ? static_cast<void>(memcpy(n.ret, ret, sizeof n.ret)) : static_cast<void>(memset(n.ret, 0, sizeof n.ret));
    for (int i = 0; i < n.argc && n.pointers < kPointers; i++) {
        const uint32_t size = room_at(n.args[i]);
        if (!size) continue;
        Pointed& to = n.at[n.pointers++];
        to.arg = static_cast<uint32_t>(i), to.size = size;
        memcpy(to.bytes, reinterpret_cast<const void*>(n.args[i]), size);
        if (size < kPointed) memset(to.bytes + size, 0, kPointed - size);
    }
    g_next++;
}

int native_watch(uint64_t id, WatcherFn fn) {
    if (!fn) return 0;
    int same = 0;
    for (int i = 0; i < g_count; i++) {
        if (g_watching[i].id == id && g_watching[i].fn == fn) return 1;
        same += g_watching[i].id == id;
    }
    if (g_count == kWatchers || same == kPerNative || !::nativeWatch(id, &native_watch_heard)) return 0;
    g_watching[g_count++] = {id, fn};
    return 1;
}

void native_watch_frame() {
    if (!g_count) return;
    static Notice now;
    for (uint32_t i = 0; i < kNotices; i++) {
        {
            const Guard guard;
            if (!guard.held || g_first == g_next) break;
            now = g_notices[g_first++ % kNotices];
        }
        for (int p = 0; p < now.pointers; p++) now.args[now.at[p].arg] = reinterpret_cast<uint64_t>(now.at[p].bytes);
        for (int w = 0; w < g_count; w++)
            if (g_watching[w].id == now.id && thread_enter(thread_game())) g_watching[w].fn(now.id, now.args, now.argc, now.ret);
    }
    if (!g_told && __atomic_load_n(&g_lost, __ATOMIC_RELAXED)) g_told = true, host_log("[pe] nativeWatch: el juego llama demasiado a ese native, y se pierden avisos");
}

void native_watch_forget(const Gone& g) {
    int kept = 0;
    for (int i = 0; i < g_count; i++)
        if (!g.holds(reinterpret_cast<const void*>(g_watching[i].fn))) g_watching[kept++] = g_watching[i];
    g_count = kept;
}
void native_watch_reset() { g_count = 0, g_first = g_next = g_lost = 0, g_told = g_lock = false, g_region = {}, g_region_at = 0; }

}
}
