#include "thread.h"
#include "vicehook.h"

#include <stdlib.h>
#include <string.h>

#include "../../host/core/game_clock.h"
#include "../../host/core/native_bridge.h"
#include "../../host/core/tick.h"
#include "host_api.h"
#include "../win32/pcimage.h"
#include "gone.h"
#include "hitch.h"
#include "pc_ahead.h"
#include "pc_menu.h"
#include "pc_places.h"
#include "pc_pose.h"
#include "pc_tuning.h"
#include "pc_weather.h"
#include "pc_people.h"
#include "pc_script.h"
#include "pc_tick.h"
#include "pc_world.h"
#include "turn.h"
#include "win.h"
#include "win_gdi.h"

extern "C" int gettimeofday(void* tv, void* zone);
extern "C" void vp_fiber_switch(void** save_sp, void* new_sp);

namespace vp {
namespace pe {
namespace {

constexpr uint32_t kDetach = 3, kAttach = 2;

Thread* g_threads[kThreads];
Thread* g_now;
Sysarch g_sysarch;
const Image* g_images[kTlsModules];
int g_image_count;
Thread* g_waiting[kThreads];
int g_first, g_waiting_count;
uint32_t g_skipped;
int g_skips;
struct Slot { const void* code; Thread* thread; int held; };
Slot g_slots[kMaxScripts];
constexpr int kSkipsAFrame = 8;

uint64_t g_entered;
Turn g_turn;
FrameShare g_share;
Thread* g_painter;

uint64_t g_tick_from, g_us_from, g_all_ticks, g_all_us;
uint64_t g_rest_at;
}
uint64_t real_us() {
    int64_t tv[2] = {};
    gettimeofday(tv, nullptr);
    return static_cast<uint64_t>(tv[0]) * 1000000 + static_cast<uint32_t>(tv[1]);
}
namespace {

bool set_gs(Teb* teb) {
    constexpr int kGet = 130, kSet = 131;
    uint64_t want = reinterpret_cast<uint64_t>(teb), now = 0;
    return g_sysarch && g_sysarch(kSet, &want) == 0 && g_sysarch(kGet, &now) == 0 && now == want;
}

bool give_tls(Thread* t, int module) {
    const Image& m = *g_images[module];
    uint8_t* const block = static_cast<uint8_t*>(malloc(m.tls_size + m.tls_zero + 16));
    if (!block) return false;
    memcpy(block, m.tls_data, m.tls_size);
    memset(block + m.tls_size, 0, m.tls_zero);
    t->tls[tls_slot(module)] = block;
    return true;
}

}
struct UnicodeText { uint16_t size, room; const wchar_t* text; };
struct ProcessParameters {
    uint32_t room, size, flags, debug;
    uint64_t console[2], streams[3];
    UnicodeText folder;
    uint64_t folder_handle;
    UnicodeText libraries, image, command;
    uint8_t rest[0x440 - 0x80];
};
static_assert(offsetof(ProcessParameters, image) == 0x60 && sizeof(ProcessParameters) == 0x440, "RTL_USER_PROCESS_PARAMETERS");
struct ModuleList { uint32_t size, ready; uint64_t session; void* lists[6]; uint8_t rest[0x18]; };
struct Peb {
    uint8_t flags[8];
    uint64_t mutant;
    const void* image;
    ModuleList* modules;
    ProcessParameters* parameters;
    uint8_t rest[0x118 - 0x28];
    uint32_t major, minor;
    uint16_t build, service;
    uint32_t platform;
    uint8_t end[0x7d0 - 0x128];
};
static_assert(offsetof(Peb, parameters) == 0x20 && offsetof(Peb, major) == 0x118 && sizeof(Peb) == 0x7d0, "PEB");
namespace {

Peb* process_block() {
    static ProcessParameters parameters;
    static ModuleList modules;
    static Peb peb;
    if (peb.parameters) return &peb;
    static const wchar_t kGame[] = L"game.exe";
    const UnicodeText game = {sizeof kGame - sizeof *kGame, sizeof kGame, kGame};
    parameters.room = parameters.size = sizeof parameters, parameters.flags = 1;
    parameters.image = parameters.command = game;
    modules.size = 0x58, modules.ready = 1;
    for (int i = 0; i < 6; i++) modules.lists[i] = &modules.lists[i & ~1];
    peb.image = reinterpret_cast<const void*>(pc_base()), peb.modules = &modules, peb.parameters = &parameters;
    peb.major = 10, peb.build = 19045, peb.platform = 2;
    return &peb;
}

Thread* make_thread() {
    for (int i = 0; i < kThreads; i++) {
        Thread*& t = g_threads[i];
        if (t && t->used) continue;
        if (!t) t = static_cast<Thread*>(malloc(sizeof(Thread)));
        if (!t) return nullptr;
        memset(t, 0, sizeof *t);
        t->used = true;
        t->id = 0x1000 + 4 * static_cast<uint32_t>(i);
        t->teb.self = reinterpret_cast<uint64_t>(&t->teb);
        t->teb.process_id = kProcessId;
        t->teb.thread_id = t->id;
        t->teb.stack_base = ~0ull;
        t->teb.tls = t->tls;
        t->teb.peb = process_block();
        for (int m = 0; m < g_image_count; m++)
            if (!give_tls(t, m)) return nullptr;
        return t;
    }
    return nullptr;
}

void tell_images(uint32_t reason) {
    for (int m = 0; m < g_image_count; m++)
        for (void* const* f = g_images[m]->tls_callbacks; f && *f; f++)
            reinterpret_cast<MsFn<void, void*, uint32_t, void*>>(*f)(g_images[m]->base, reason, nullptr);
}

void free_tls(Thread* t) {
    for (int m = 0; m < kTlsModules; m++) free(t->tls[tls_slot(m)]), t->tls[tls_slot(m)] = nullptr;
}

void finish(Thread* t) {
    t->locks++, tell_images(kDetach), t->locks--;
    free_tls(t);
    t->done = true;
    if (t->closed) t->used = false;
}

void count_from(Thread* t, ui::Cost at) {
    ui::g_cost.mine = &t->cost, ui::cost_switch(at);
    g_tick_from = ui::cost_ticks(), g_us_from = real_us();
}
ui::Cost count_stops() {
    const ui::Cost was = ui::cost_switch(ui::Cost::Out);
    if (ui::g_cost.mine) g_all_ticks += ui::cost_ticks() - g_tick_from, g_all_us += real_us() - g_us_from;
    ui::g_cost.mine = nullptr, g_rest_at = 0;
    return was == ui::Cost::Out ? ui::Cost::Mod : was;
}

void* g_back[kThreads][5];
int slot_of(const Thread* t) { return static_cast<int>(t->id - 0x1000) / 4; }

bool loads(const Thread* t) { return g_painter && t != g_painter && t != thread_game() && window_in_charge(); }
void set_rest(const Thread* me) {
    const double each = thread_us_per_tick();
    g_rest_at = 0;
    if (!loads(me) || each <= 0) return;
    g_share.frame(host_ms(), real_us());
    g_rest_at = g_tick_from + static_cast<uint64_t>(g_share.load_us() / each);
}

void run_thread() {
    if (g_waiting_count == 0) return;
    Thread* const t = g_waiting[g_first];
    g_first = (g_first + 1) % kThreads;
    g_waiting_count--;
    if (!thread_enter(t)) return;
    if (const int slot = script_slot(); slot >= 0) g_slots[slot] = {reinterpret_cast<const void*>(t->start), t, 0};
    count_from(t, ui::Cost::Mod);
    set_rest(t);
    if (!__builtin_setjmp(g_back[slot_of(t)])) {
        t->locks = 1, tell_images(kAttach), t->locks = 0;
        t->exit_code = t->start(t->arg);
    }
    finish(thread_now());
    if (const int slot = script_slot(); slot >= 0) g_slots[slot] = {};
    count_stops();
}

bool starting(const Thread* t) {
    return t && t != g_threads[0] && t->used && !t->done && !module_has_script(reinterpret_cast<const void*>(t->start));
}
bool skip_wait(const Thread* me, bool yielded) {
    if (g_skipped >= kSkipMost || g_waiting_count > 0 || !starting(me)) return false;
    const uint32_t now = clock_ms(), mine = me->until - now;
    if (static_cast<int32_t>(mine) <= 0) return false;
    for (const Thread* t : g_threads) {
        if (t == me || !starting(t)) continue;
        if (!yielded || !t->waits || (t->limited && static_cast<int32_t>(t->until - me->until) < 0)) return false;
    }
    if (!yielded && g_skips >= kSkipsAFrame) return false;
    g_skips = yielded ? 1 : g_skips + 1;
    g_skipped += mine;
    return true;
}

Thread* g_visitor;
uint8_t* g_visit_stack;
constexpr size_t kVisitStack = 512 * 1024;
struct Visit { void (*work)(void*); void* user; bool done; void *back, *stack; } g_visit;
bool visiting() { return g_visitor && g_now == g_visitor; }
[[noreturn]] void visit_ends(bool done) {
    g_visit.done = done;
    vp_fiber_switch(&g_visit.stack, g_visit.back);
    __builtin_trap();
}
[[noreturn]] void visit_body() {
    g_visit.work(g_visit.user);
    visit_ends(true);
}
void visit(void*) {
    if (!g_visitor && (g_visitor = make_thread())) g_visitor->done = true;
    if (!g_visit_stack) g_visit_stack = static_cast<uint8_t*>(malloc(kVisitStack));
    uint64_t before = 0;
    if (!g_visitor || !g_visit_stack || !g_sysarch || g_sysarch(130, &before)) return;
    Thread* const had = g_now;
    const uint64_t entered = g_entered;
    if (thread_enter(g_visitor)) {
        constexpr int kSaved = 6;
        uint64_t* sp = reinterpret_cast<uint64_t*>((reinterpret_cast<uint64_t>(g_visit_stack) + kVisitStack) & ~uint64_t{15});
        *--sp = 0, *--sp = reinterpret_cast<uint64_t>(&visit_body);
        for (int i = 0; i < kSaved; i++) *--sp = 0;
        vp_fiber_switch(&g_visit.back, sp);
        g_sysarch(131, &before);
    }
    g_now = had, g_entered = entered;
}

uint32_t real_ms() { return static_cast<uint32_t>(real_us() / 1000); }

}

uint32_t clock_ms() { return host_ms() + g_skipped; }
uint32_t clock_skipped_ms() { return g_skipped; }
uint64_t clock_fine_us() {
    static FrameClock clock;
    return clock.now(uint64_t{host_ms()} * 1000, g_entered, real_us()) + uint64_t{g_skipped} * 1000;
}

void threads_install(Sysarch sysarch) { g_sysarch = sysarch; }

Thread* thread_game() {
    if (!g_threads[0]) make_thread();
    return g_threads[0];
}
Thread* thread_now() { return g_now ? g_now : thread_game(); }

bool threads_add_image(const Image* image) {
    if (!image->tls_index) return true;
    if (g_image_count == kTlsModules) return false;
    *image->tls_index = static_cast<uint32_t>(tls_slot(g_image_count));
    g_images[g_image_count++] = image;
    for (Thread* t : g_threads)
        if (t && t->used && !give_tls(t, g_image_count - 1)) return false;
    return true;
}

bool threads_image_changed(const Image* image) {
    for (int m = 0; m < g_image_count; m++) {
        if (g_images[m] != image) continue;
        if (image->tls_index) *image->tls_index = static_cast<uint32_t>(tls_slot(m));
        for (Thread* t : g_threads) {
            if (!t || !t->used) continue;
            free(t->tls[tls_slot(m)]), t->tls[tls_slot(m)] = nullptr;
            if (image->base && !give_tls(t, m)) return false;
        }
        return true;
    }
    return threads_add_image(image);
}

void slot_runs(const void* code) {
    const int slot = script_slot();
    if (slot >= 0) g_slots[slot].code = code;
}
void slot_held(int more) {
    const int slot = script_slot();
    if (slot >= 0) g_slots[slot].held += more;
}
bool threads_stop(const Gone& g) {
    for (int i = 0; i < kMaxScripts; i++)
        if (g_slots[i].code && g.holds(g_slots[i].code) && (g_slots[i].held || script_in_host(i))) return false;
    int scripts = 0, threads = 0;
    for (int i = 0; i < kMaxScripts; i++) {
        Slot& s = g_slots[i];
        if (!s.code || !g.holds(s.code) || !script_stop(i)) continue;
        Thread* const t = s.thread;
        s = {}, t ? threads++ : scripts++;
        if (!t) continue;
        once_lost(t), sync_forget(t), free_tls(t);
        if (g_painter == t) g_painter = nullptr;
        t->locks = 0, t->waits = false, t->done = true;
        if (t->closed) t->used = false;
    }
    logf("[pe] parados: guiones %d, hilos %d", scripts, threads);
    return true;
}

bool thread_enter(Thread* t) {
    if (!t || !set_gs(&t->teb)) return false;
    g_now = t;
    g_entered = real_us();
    return true;
}

bool thread_stack(uint64_t* low, uint64_t* high) {
    if (!visiting()) return false;
    *low = reinterpret_cast<uint64_t>(g_visit_stack), *high = *low + kVisitStack;
    return true;
}

Thread* thread_create(MsFn<uint32_t, void*> start, void* arg) {
    if (g_waiting_count == kThreads) return nullptr;
    thread_game();
    Thread* const t = make_thread();
    if (!t) return nullptr;
    t->start = start;
    t->arg = arg;
    g_waiting[(g_first + g_waiting_count++) % kThreads] = t;
    if (host_start_script(&run_thread, true)) return t;
    g_waiting_count--;
    free_tls(t);
    t->used = false;
    return nullptr;
}

void thread_exit(uint32_t code) {
    Thread* const me = thread_now();
    if (me == thread_game())
        for (;;) thread_yield(0);
    me->exit_code = code;
    __builtin_longjmp(g_back[slot_of(me)], 1);
}

static bool painting() {
    constexpr uint64_t kMost = 1000000;
    return g_painter->used && g_painter->stroke.at && !g_painter->waits && real_us() - g_painter->stroke.at < kMost;
}
static bool stand_aside(const Thread* me) {
    for (int held = 0; me->heavy && loads(me); held++) {
        g_share.frame(host_ms(), real_us());
        if (!g_share.holds(painting(), held)) return true;
        if (!host_wait(0)) return false;
    }
    return true;
}
void thread_rest() {
    if (!g_rest_at || ui::cost_ticks() < g_rest_at || visiting()) return;
    const Thread* const me = thread_now();
    if (me->locks <= 0 && me != thread_game()) thread_yield(0);
}
void thread_locks(int more) {
    Thread* const me = thread_now();
    me->locks = me->locks + more > 0 ? me->locks + more : 0;
}
uint32_t thread_turn_us() {
    const bool in_charge = window_in_charge();
    const uint32_t turn = g_turn.us(in_charge, input_waiting());
    if (!in_charge || !g_painter) return turn;
    g_share.frame(host_ms(), real_us());
    return g_share.us(turn, thread_now() == g_painter);
}
double thread_us_per_tick() { return g_all_ticks ? static_cast<double>(g_all_us) / static_cast<double>(g_all_ticks) : 0; }
void thread_paints() { g_painter = thread_now(); }
void thread_breathe() {
    if (visiting() || thread_now() == thread_game() || real_us() - g_entered <= thread_turn_us()) return;
    const uint64_t from = g_entered;
    const bool in_charge = window_in_charge();
    if (thread_yield(0) && !in_charge) g_turn.frame(g_entered - from);
}

static bool back_from(Thread* me, bool waited, ui::Cost was) {
    pc_script_frame();
    pc_world_frame();
    pc_people_frame();
    pc_places_frame();
    pc_tuning_frame();
    pc_weather_frame();
    pc_menu_frame();
    pc_pose_frame();
    pc_ahead_frame();
    pc_tick_frame();
    vicehook_frame();
    const bool in = thread_enter(me);
    count_from(me, was);
    set_rest(me);
    return in && waited;
}
static void tell_share(const BridgeTurn& t, uint64_t us) {
    constexpr uint64_t kWindow = 10000000;
    constexpr int kMost = 12, kPart = 4;
    static uint64_t since, mine, natives, calls, slowest, slowest_id;
    static int told;
    const uint64_t now = real_us();
    const auto part = [&](uint64_t ticks) { return t.since ? static_cast<uint64_t>(static_cast<double>(us) * static_cast<double>(ticks) / static_cast<double>(t.since)) : 0; };
    mine += us, natives += part(t.ticks), calls += t.calls;
    if (part(t.slow_ticks) > slowest) slowest = part(t.slow_ticks), slowest_id = t.slow_id;
    if (since && now - since < kWindow) return;
    if (since && told < kMost && mine * kPart > now - since)
        told++, logf("[pe] los mods ocupan el %u %% del tiempo: suyo %u ms por segundo, natives %u ms (%u por segundo); el mas caro de una vez, %016llx, %u us", static_cast<uint32_t>(mine * 100 / (now - since)),
                     static_cast<uint32_t>((mine > natives ? mine - natives : 0) * 1000 / (now - since)), static_cast<uint32_t>(natives * 1000 / (now - since)),
                     static_cast<uint32_t>(calls * 1000000 / (now - since)), static_cast<unsigned long long>(slowest_id), static_cast<uint32_t>(slowest));
    since = now, mine = natives = calls = slowest = slowest_id = 0;
}
static void tell_turns() {
    constexpr uint32_t kEach = 600;
    constexpr int kMost = 12;
    static ClockStats was;
    static uint64_t waited_was;
    static int told;
    const ClockStats now = clock_stats();
    if (told == kMost || now.turns - was.turns < kEach) return;
    const uint64_t waited = tick_stats().waited;
    told++, logf("[pe] turnos de los mods: %u fotogramas; en %u faltaba su guion y lo ha suplido otro, en %u se ha esperado al dibujo, y %u se han perdido", now.turns - was.turns + now.missed - was.missed, now.stood - was.stood, static_cast<uint32_t>(waited - waited_was), now.missed - was.missed);
    was = now, waited_was = waited;
}
static Hitches g_hitches;
static void tell_hitches() {
    constexpr int kMost = 60;
    static uint64_t seen, began, first_us, first_ticks;
    static uint32_t counted;
    static int told;
    if (told == kMost || seen == frame() || host_in_pause()) return;
    const TickStats now = tick_stats();
    const ClockStats clock = clock_stats();
    const uint64_t us = real_us(), ticks = __builtin_ia32_rdtsc();
    const uint32_t count = clock.turns + clock.missed;
    if (!first_us) first_us = us, first_ticks = ticks;
    const double each = ticks > first_ticks ? static_cast<double>(us - first_us) / static_cast<double>(ticks - first_ticks) : 0;
    if (seen + 1 == frame()) g_hitches.frame(count - counted, static_cast<uint64_t>(static_cast<double>(now.began - began) * each), static_cast<uint64_t>(static_cast<double>(now.took) * each));
    seen = frame(), began = now.began, counted = count;
    HitchReport r;
    if (!g_hitches.report(us, &r)) return;
    told++, logf("[pe] tirones en 10 s: %u, y %u por los mods; el peor, un fotograma de %u ms, con %u ms de mods; lo mas largo, %s, %u ms", r.count, r.ours, r.worst_ms, r.mods_ms, r.who ? r.who : "nadie", r.who_ms);
}
void thread_worked(const char* who, uint64_t us) { tell_hitches(), g_hitches.note(who, us); }
static void note_turn(uint64_t us) {
    constexpr uint64_t kWorth = 5000;
    const int slot = us >= kWorth ? script_slot() : -1;
    const Module* const mod = slot >= 0 && g_slots[slot].code ? module_at(g_slots[slot].code) : nullptr;
    if (mod) g_hitches.note(mod->name, us);
}
static void tell_long_turn() {
    constexpr uint64_t kLong = 500000;
    static int told;
    const BridgeTurn t = bridge_turn();
    const uint64_t us = real_us() - g_entered;
    tell_share(t, us);
    tell_turns();
    tell_hitches();
    note_turn(us);
    if (us < kLong || !t.since || told == 20) return;
    told++;
    const auto ms = [&](uint64_t ticks) { return static_cast<uint32_t>(static_cast<double>(us) * static_cast<double>(ticks) / static_cast<double>(t.since) / 1000); };
    logf("[pe] el mod ha parado el juego %u ms: %u natives, %u ms; el que mas, %016llx, %u veces, %u ms", static_cast<uint32_t>(us / 1000), t.calls, ms(t.ticks),
         static_cast<unsigned long long>(t.slow_id), t.slow_calls, ms(t.slow_ticks));
    logf("[pe] fuera de los natives: textos %u ms (%u veces), preguntas de memoria %u ms (%u), fallos atendidos %u ms (%u); lo mas sin un native, %u ms, entre %016llx y %016llx",
         ms(t.cost[kCostText].ticks), t.cost[kCostText].calls, ms(t.cost[kCostQuery].ticks), t.cost[kCostQuery].calls, ms(t.cost[kCostFault].ticks), t.cost[kCostFault].calls,
         ms(t.gap_ticks), static_cast<unsigned long long>(t.gap_from), static_cast<unsigned long long>(t.gap_to));
}
bool thread_yield(uint32_t ms) {
    if (visiting()) visit_ends(false);
    Thread* const me = thread_now();
    tell_long_turn();
    pc_world_leave();
    const uint64_t worked = real_us() - g_entered;
    if (me != g_painter && me != thread_game()) g_share.frame(host_ms(), real_us()), g_share.worked(worked);
    me->heavy = worked >= FrameShare::kHeavy;
    const ui::Cost was = count_stops();
    const bool waited = host_wait(ms) && stand_aside(me);
    return back_from(me, waited, was);
}

bool thread_visit(uint32_t wait_ms, void (*work)(void*), void* user) {
    struct Ask { void (*work)(void*); void* user; bool done; } ask = {work, user, false};
    const auto go = [](void* p) {
        Ask& a = *static_cast<Ask*>(p);
        g_visit = {a.work, a.user, false, nullptr, nullptr};
        visit(nullptr);
        a.done = g_visit.done;
    };
    return host_borrow_turn(&real_ms, wait_ms, go, &ask) && ask.done;
}

bool thread_wait(bool (*ready)(void*), void* user, uint32_t ms) {
    Thread* const me = thread_now();
    const uint32_t from = clock_ms();
    bool yielded = false;
    for (;;) {
        if (ready(user)) return true;
        if (ms != kForever && clock_ms() - from >= ms) return false;
        me->waits = true, me->limited = ms != kForever, me->until = from + ms;
        const bool skipped = me->limited && skip_wait(me, yielded);
        const bool waited = skipped || thread_yield(0);
        me->waits = false;
        if (!waited) return false;
        yielded = !skipped;
    }
}

bool thread_pause(bool (*ready)(void*), void* user, uint32_t ms) {
    Thread* const me = thread_now();
    if (ready(user)) return true;
    if (visiting()) visit_ends(false);
    const uint64_t used = real_us() - g_entered;
    if (me != thread_game() && used < thread_turn_us() / 2 && me->nap.paid(ms)) {
        const ui::Cost was = count_stops();
        const bool waited = host_wait_turn();
        back_from(me, waited, was);
        g_entered -= used;
        return ready(user);
    }
    const uint32_t from = clock_ms();
    const bool came = thread_wait(ready, user, ms);
    me->nap.slept(ms, clock_ms() - from);
    return came;
}

}
}
