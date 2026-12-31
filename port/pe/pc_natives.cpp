#include "pc_natives.h"

#include <stddef.h>
#include <string.h>

#include "abi.h"
#include "host_pc_natives.h"
#include "pc_people.h"
#include "pc_text.h"

extern "C" {
}

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

static_assert(offsetof(PcNativeContext, argc) == 0x10 && offsetof(PcNativeContext, room) == 0x14, "contexto de PC");
constexpr uint32_t kMostArgs = 16, kMostResults = 16, kResults = 2;
PcNativeStats g_stats;
uint64_t g_often;

void run(const PcNativeContext* c, uint64_t which) {
    if (!c || !c->ret || (c->argc && !c->args)) return;
    const uint64_t id = vp_pc_native_id[which];
    const uint32_t argc = c->argc ? c->argc : c->args ? vp_pc_native_args[which] : 0;
    if (argc > kMostArgs) {
        if (g_stats.refused++ == 0) logf("[pe] un native con %u argumentos: no caben", argc);
        return;
    }
    g_stats.calls++;
    uint64_t cells[kMostArgs];
    if (argc) memcpy(cells, c->args, argc * sizeof *cells);
    if (!pc_people_type(id, cells, argc)) return;
    text_init(id);
    for (uint32_t i = 0; i < argc; i++) text_push(cells[i]);
    const uint64_t* const r = text_call();
    if (r) pc_people_made(id, r[0]);
    const uint32_t room = c->room ? c->room : kResults;
    if (r) memcpy(c->ret, r, (room < kMostResults ? room : kMostResults) * sizeof *r);
}

void often(const PcNativeContext* c) { run(c, g_often); }

}

bool pc_native_at(uint32_t rva, uint64_t* which) {
    int lo = 0, hi = vp_pc_native_count;
    while (lo < hi) {
        const int mid = (lo + hi) / 2;
        if (vp_pc_native_rva[mid] < rva) lo = mid + 1;
        else hi = mid;
    }
    if (lo == vp_pc_native_count || vp_pc_native_rva[lo] != rva) return false;
    *which = static_cast<uint64_t>(lo);
    return true;
}
uint64_t pc_native_id(uint64_t which) { return vp_pc_native_id[which]; }
uint64_t pc_native_gate() { return reinterpret_cast<uint64_t>(&Ms<&run>::call); }
uint64_t pc_native_often(uint32_t rva) { return pc_native_at(rva, &g_often) ? reinterpret_cast<uint64_t>(&Ms<&often>::call) : 0; }
PcNativeStats pc_native_stats() { return g_stats; }

}
}
