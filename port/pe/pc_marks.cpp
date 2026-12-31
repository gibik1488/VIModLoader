#include "pc_marks.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "../../host/core/native_bridge.h"
#include "../../host/core/tick.h"
#include "host_api.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "host_tables.h"
#include "pc_call.h"
#include "pc_far.h"
#include "pc_world.h"

namespace vp {
namespace pe {
namespace {

constexpr uint64_t kAddBlip = 0x09692FFDAAB262ACull, kRemoveBlip = 0xB8555AB50D3C3625ull, kHandover = 0xAE3B9966F92561B0ull;

template <class T> bool peek(uint64_t from, T* out) {
    if (from < 0x10000 || !host_readable(from, sizeof(T))) return false;
    memcpy(out, reinterpret_cast<const void*>(from), sizeof(T));
    return true;
}

struct Mark { uint8_t a[0x10]; int32_t number; uint8_t b[0x6C]; };
static_assert(offsetof(Mark, number) == 0x10 && sizeof(Mark) == 0x80, "ficha de una marca");
Mark* mark_add(Mark* out, const uint32_t* style, const float* at) {
    if (!out || !style || !at) return out;
    uint64_t place[2] = {};
    memcpy(place, at, 3 * sizeof *at);
    out->number = static_cast<int32_t>(pc_call(kAddBlip, *style, place[0], place[1]).a);
    return out;
}
void blip_remove(int32_t number) {
    alignas(8) int32_t cell[2] = {number, 0};
    if (number) pc_call(kRemoveBlip, reinterpret_cast<uint64_t>(cell));
}
void mark_drop(Mark* m) {
    if (m) blip_remove(m->number), m->number = 0;
}
void drop_of_script(uint32_t kind, int32_t number) {
    constexpr uint32_t kBlip = 0x10;
    if (kind == kBlip) blip_remove(number);
}

struct Prompts { uint64_t items; uint32_t size, capacity; uint64_t other[2], lives; uint32_t mask; };
static_assert(offsetof(Prompts, lives) == 0x20 && offsetof(Prompts, mask) == 0x28, "almacen de avisos de PS5");
uint64_t prompt_object(int32_t number) {
    constexpr uint64_t kObject = 0x18;
    const uint32_t n = static_cast<uint32_t>(number), i = n >> 8;
    uint64_t at = 0, object = 0;
    Prompts all;
    uint32_t lives;
    if (n + 1 < 2 || !VP_TABLE_PROMPTS || !peek(VP_TABLE_PROMPTS, &at) || !peek(at, &all) || i >= all.capacity || !peek(all.lives + uint64_t{i} * 4, &lives)) return 0;
    if ((all.mask & ~lives) || ((lives ^ n << 24) & 0x7F000000u)) return 0;
    return peek(all.items + uint64_t{i} * all.size + kObject, &object) ? object : 0;
}

uint64_t doors_of(uint32_t entity) { return VP_TABLE_CAR_DOORS ? reinterpret_cast<uint64_t (*)(uint32_t)>(VP_TABLE_CAR_DOORS)(entity) : 0; }

int32_t handover_reason(uint64_t giver, uint64_t taker) {
    WorldRef a, b;
    return pc_world_who(giver, &a) && pc_world_who(taker, &b) && static_cast<uint32_t>(pc_call(kHandover, a.a, a.b, b.a, b.b).a) != 0;
}

struct Thread { uint8_t a[0x344]; uint8_t state; uint8_t b[3]; uint32_t number; uint8_t c[0x2C]; uint64_t owner; uint8_t d[8]; uint64_t run; uint8_t e[0x70]; };
static_assert(offsetof(Thread, state) == 0x344 && offsetof(Thread, number) == 0x348 && offsetof(Thread, owner) == 0x378 && offsetof(Thread, run) == 0x388, "guion de PC");
struct Run { uint64_t table, thread; uint8_t rest[0x40]; };
struct Entry { uint64_t number, thread; };
uint64_t g_owner[8];
Thread g_thread;
Run g_run;
Entry g_entry;
struct { uint32_t count, pad; const Entry* list; } g_threads = {1, 0, &g_entry};
uint64_t script_owner() { return in_script() ? reinterpret_cast<uint64_t>(g_owner) : 0; }

void nothing(uint64_t) {}

}

void pc_marks_install() {
    constexpr uint32_t kPcLoadouts = 0xAA552A8, kPcIcons = 0x999A9C8, kPcThreads = 0x98C1840;
    constexpr uint32_t kOne = 1;
    g_thread.number = kOne, g_thread.owner = reinterpret_cast<uint64_t>(g_owner), g_thread.run = reinterpret_cast<uint64_t>(&g_run);
    g_run.thread = reinterpret_cast<uint64_t>(&g_thread);
    g_entry = {kOne, reinterpret_cast<uint64_t>(&g_thread)};
    pc_shown(kPcThreads, sizeof g_threads, reinterpret_cast<uint64_t>(&g_threads));
    if (VP_TABLE_LOADOUTS) pc_shown(kPcLoadouts, 10, VP_TABLE_LOADOUTS);
    if (VP_TABLE_ICONS) pc_shown(kPcIcons, 10, VP_TABLE_ICONS);
}
const PcFar* pc_marks_far() {
#define VP_FAR(rva, f) {rva, reinterpret_cast<uint64_t>(&Ms<&f>::call)}
    static const PcFar list[] = {
        VP_FAR(0x29E9930, mark_add), VP_FAR(0x58EF0B0, mark_drop), VP_FAR(0xBD3130, drop_of_script), VP_FAR(0x29E8D30, prompt_object),
        VP_FAR(0x4F1BF10, doors_of), VP_FAR(0x36C4870, handover_reason), VP_FAR(0xA54D90, script_owner), VP_FAR(0x4D9DAB0, nothing),
        {0, 0}};
    return list;
}

}
}
