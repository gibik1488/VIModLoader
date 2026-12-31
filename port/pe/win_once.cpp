#include "../../host/core/tick.h"
#include "gone.h"
#include "win.h"

namespace vp {
namespace pe {
namespace {

constexpr uint64_t kDoing = 1, kDone = 2, kHow = 3;
constexpr uint32_t kCheckOnly = 1, kAsync = 2, kFailed = 4, kErrGenFailure = 31;
bool settled(void* at) { return (*static_cast<volatile uint64_t*>(at) & kHow) != kDoing; }

int InitOnceBeginInitialize(uint64_t* once, uint32_t flags, int* pending, void** context) {
    if (!once || !pending || flags & ~(kCheckOnly | kAsync) || flags == (kCheckOnly | kAsync)) return answer(false, kErrBadParameter);
    *pending = 0;
    if (!flags && !settled(once) && !thread_wait(&settled, once, kForever)) return answer(false, kErrAccess);
    if ((*once & kHow) == kDone) {
        if (context) *context = reinterpret_cast<void*>(*once & ~kHow);
        return 1;
    }
    if (flags & kCheckOnly) return answer(false, kErrGenFailure);
    if (!(flags & kAsync)) *once = kDoing;
    return *pending = 1;
}
int InitOnceComplete(uint64_t* once, uint32_t flags, void* context) {
    const uint64_t data = reinterpret_cast<uint64_t>(context);
    const bool async = flags & kAsync, failed = flags & kFailed;
    if (!once || flags & ~(kAsync | kFailed) || (async && failed) || data & kHow || (failed && data)) return answer(false, kErrBadParameter);
    if ((*once & kHow) != (async ? 0 : kDoing)) return answer(false, kErrGenFailure);
    *once = failed ? 0 : data | kDone;
    return 1;
}
int InitOnceExecuteOnce(uint64_t* once, MsFn<int, uint64_t*, void*, void**> fn, void* given, void** context) {
    int pending = 0;
    if (!fn) return answer(false, kErrBadParameter);
    if (!InitOnceBeginInitialize(once, 0, &pending, context)) return 0;
    if (!pending) return 1;
    void* made = nullptr;
    const bool ok = fn(once, given, &made) && !(reinterpret_cast<uint64_t>(made) & kHow);
    InitOnceComplete(once, ok ? 0 : kFailed, ok ? made : nullptr);
    if (ok && context) *context = made;
    return ok;
}

struct Work { MsFn<void, void*, void*> fn; void* user; };
constexpr int kLine = 64, kWorkers = 3;
Work g_line[kLine];
int g_first, g_waiting, g_workers;
VP_MS uint32_t worker(void*) {
    while (g_waiting) {
        const Work w = g_line[g_first];
        g_first = (g_first + 1) % kLine, g_waiting--;
        slot_runs(reinterpret_cast<const void*>(w.fn));
        w.fn(nullptr, w.user);
        slot_runs(nullptr);
        thread_breathe();
    }
    g_workers--;
    thread_now()->closed = true;
    return 0;
}
int TrySubmitThreadpoolCallback(MsFn<void, void*, void*> fn, void* user, void*) {
    if (!fn) return answer(false, kErrBadParameter);
    if (g_waiting == kLine) return answer(false, kErrNoMemory);
    g_line[(g_first + g_waiting++) % kLine] = {fn, user};
    if (g_workers < kWorkers && thread_create(&worker, nullptr)) g_workers++;
    if (g_workers) return 1;
    return g_waiting--, answer(false, kErrNoMemory);
}

void GetCurrentThreadStackLimits(uint64_t* low, uint64_t* high) {
    if (thread_stack(low, high) || script_stack(low, high)) return;
    constexpr uint64_t kPage = 0x1000, kBelow = 0x8000, kAbove = 0x1000;
    const uint64_t here = reinterpret_cast<uint64_t>(__builtin_frame_address(0)) & ~(kPage - 1);
    *low = here - kBelow, *high = here + kAbove;
}

const Row kRows[] = {VP_ROW(InitOnceBeginInitialize), VP_ROW(InitOnceComplete), VP_ROW(InitOnceExecuteOnce), VP_ROW(TrySubmitThreadpoolCallback), VP_ROW(GetCurrentThreadStackLimits)};
const Table kTable = table_of(kRows);

}

const Table* once_table() { return &kTable; }
void once_forget(const Gone& g) {
    int kept = 0;
    for (int i = 0; i < g_waiting; i++) {
        const Work w = g_line[(g_first + i) % kLine];
        if (!g.holds(reinterpret_cast<const void*>(w.fn))) g_line[(g_first + kept++) % kLine] = w;
    }
    g_waiting = kept;
}
void once_lost(const Thread* t) {
    if (t->start != &worker) return;
    g_workers--;
    const_cast<Thread*>(t)->closed = true;
}

}
}
