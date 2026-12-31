#include "label_tables.h"

#include <stdio.h>
#include <string.h>

#include "../rt/host_api.h"

namespace vp {
namespace pe {
namespace {

constexpr uint64_t kBase = 0x08, kSlots = 0x38, kStep = 0x40, kCount = 0x44, kThere = 0x58, kTables = 0xF8, kLoaded = 0x114, kList = 0x118, kLock = 0x130,
                   kKinds = 0x160, kKindRows = 0x168, kKindMask = 0x170;
constexpr uint32_t kIndex = 0x3FFFFF, kNoHandle = 0x0FFFFFFF;
constexpr uint32_t kMaps = 1024, kChanges = 2048, kMostGroups = 1u << 16, kMostList = 4096, kMostStep = 4096;
constexpr uint8_t kFree = 0x80;
constexpr uint32_t kSeats = 16;
constexpr int kLookedEachFrame = 4;

struct Group { uint8_t mark[kSeats]; struct { uint32_t hash, unused; uint64_t entry; } seat[kSeats]; };
static_assert(sizeof(Group) == 0x110, "un grupo del juego");
struct KindGroup { uint8_t mark[kSeats]; struct { uint32_t hash, unused; uint64_t options; uint16_t count, unused2[3]; } seat[kSeats]; };
static_assert(sizeof(KindGroup) == 0x190, "un grupo del juego");

struct Map { uint64_t at; Group* groups; uint32_t count; bool good; };
struct Change { uint32_t hash; uint8_t was; uint8_t* mark; uint64_t* place; uint64_t theirs, ours, map; };

TextStore g_store;
void (*g_log)(const char*);
Map g_maps[kMaps];
uint32_t g_map_count, g_mask;
uint64_t g_print;
Change g_changes[kChanges];
uint32_t g_change_count, g_next_look;
bool g_refused, g_told, g_changed;

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }

struct Hold {
    Hold() { reinterpret_cast<void (*)(uint64_t)>(g_store.take)(g_store.at + kLock); }
    ~Hold() { reinterpret_cast<void (*)(uint64_t)>(g_store.leave)(g_store.at + kLock); }
    Hold(const Hold&) = delete;
    Hold& operator=(const Hold&) = delete;
};

void refuse(const char* why) {
    if (!g_refused && g_log) g_log(why);
    g_refused = true;
}

struct Seen { uint64_t print; uint32_t count; bool odd; };
template <class Each> Seen walk(Each each) {
    Seen seen = {0, 0, false};
    const uint32_t loaded = at<uint32_t>(g_store.at + kLoaded), count = at<uint32_t>(g_store.at + kCount), step = at<uint32_t>(g_store.at + kStep),
                   base = at<uint32_t>(g_store.at + kBase) & kIndex;
    const uint64_t list = at<uint64_t>(g_store.at + kList), tables = at<uint64_t>(g_store.at + kTables), slots = at<uint64_t>(g_store.at + kSlots),
                   there = at<uint64_t>(g_store.at + kThere);
    if (!loaded) return seen;
    if (loaded > kMostList || !count || count > kIndex || step < sizeof(uint64_t) || step > kMostStep || !pointer(list) || !pointer(tables) || !pointer(slots) || !pointer(there)) {
        seen.odd = true;
        return seen;
    }
    for (uint32_t i = 0; i < loaded; i++) {
        const uint64_t table = at<uint64_t>(tables + (at<uint64_t>(list + i * 8ull) >> 32) * 8);
        if (!pointer(table)) continue;
        const uint32_t files = at<uint32_t>(table + 4);
        const uint64_t names = at<uint64_t>(table + 8);
        if (!files || files > kMostList || !pointer(names)) continue;
        for (uint32_t k = 0; k < files; k++) {
            const uint32_t handle = at<uint32_t>(names + k * 8ull + 4), n = (handle - base) & kIndex;
            if ((handle & kNoHandle) == kNoHandle || n >= count || !(at<uint8_t>(there + n / 8) >> (n % 8) & 1)) continue;
            const uint64_t row = at<uint64_t>(slots + uint64_t{n} * step), map = pointer(row) ? at<uint64_t>(row) : 0;
            if (!pointer(map)) continue;
            const uint32_t groups = at<uint32_t>(map);
            const uint64_t first = at<uint64_t>(map + 8);
            if (!groups || !pointer(first)) continue;
            seen.count++, seen.print += (map ^ first << 7 ^ groups) * 0x9E3779B97F4A7C15ull;
            each(Map{map, reinterpret_cast<Group*>(first), groups, false});
        }
    }
    return seen;
}

bool good(const Map& m) {
    if (m.count > kMostGroups || (m.count & (m.count - 1)) || !host_readable(reinterpret_cast<uint64_t>(m.groups), uint64_t{m.count} * sizeof(Group))) return false;
    bool open = false;
    int used = 0;
    for (uint32_t g = 0; g < m.count && (!open || !used); g++)
        for (uint32_t s = 0; s < kSeats; s++) {
            const uint8_t mark = m.groups[g].mark[s];
            open |= mark == kFree;
            if (mark < kFree && (used++, (m.groups[g].seat[s].hash & 0x7F) != mark)) return false;
        }
    return open;
}

uint64_t* find(const Map& m, uint32_t hash) {
    for (uint32_t n = 0, g = hash >> 7 & (m.count - 1); n < m.count; n++, g = (g + 1) & (m.count - 1)) {
        bool last = false;
        for (uint32_t s = 0; s < kSeats; s++) {
            if (m.groups[g].mark[s] == (hash & 0x7F) && m.groups[g].seat[s].hash == hash) return &m.groups[g].seat[s].entry;
            last |= m.groups[g].mark[s] == kFree;
        }
        if (last) return nullptr;
    }
    return nullptr;
}

uint32_t real_hash(uint32_t hash) {
    const uint32_t count = at<uint32_t>(g_store.at + kKinds), mask = at<uint32_t>(g_store.at + kKindMask);
    const auto* const groups = at<const KindGroup*>(g_store.at + kKindRows);
    if (!count || count > kMostGroups || (count & (count - 1)) || !pointer(reinterpret_cast<uint64_t>(groups))) return hash;
    for (uint32_t n = 0, g = hash >> 7 & (count - 1); n < count; n++, g = (g + 1) & (count - 1)) {
        bool last = false;
        for (uint32_t s = 0; s < kSeats; s++) {
            last |= groups[g].mark[s] == kFree;
            if (groups[g].mark[s] != (hash & 0x7F) || groups[g].seat[s].hash != hash) continue;
            for (uint32_t k = 0; k < groups[g].seat[s].count && pointer(groups[g].seat[s].options); k++) {
                const uint32_t other = at<uint32_t>(groups[g].seat[s].options + k * 8ull), when = at<uint32_t>(groups[g].seat[s].options + k * 8ull + 4);
                if (other && !(when & ~mask)) return other;
            }
            return hash;
        }
        if (last) break;
    }
    return hash;
}

bool still(const Change& c) {
    for (uint32_t i = 0; i < g_map_count; i++)
        if (g_maps[i].at == c.map && g_maps[i].good) {
            const uint64_t from = reinterpret_cast<uint64_t>(g_maps[i].groups), place = reinterpret_cast<uint64_t>(c.place);
            return place >= from && place - from < uint64_t{g_maps[i].count} * sizeof(Group) && __atomic_load_n(c.place, __ATOMIC_RELAXED) == c.ours;
        }
    return false;
}
void undo(const Change& c) {
    if (c.mark) __atomic_store_n(c.mark, c.was, __ATOMIC_RELEASE);
    else __atomic_store_n(c.place, c.theirs, __ATOMIC_RELEASE);
}

bool look() {
    const Seen now = walk([](const Map&) {});
    const uint32_t mask = at<uint32_t>(g_store.at + kKindMask);
    if (now.odd) return refuse("textos del juego: no son como se espera, se quedan los suyos"), false;
    if (now.print == g_print && mask == g_mask) return false;
    g_changed = true;
    g_map_count = 0;
    walk([](Map m) {
        for (uint32_t i = 0; i < g_map_count; i++)
            if (g_maps[i].at == m.at) return;
        if (g_map_count < kMaps) m.good = good(m), g_maps[g_map_count++] = m;
    });
    uint32_t left = 0;
    for (uint32_t i = 0; i < g_change_count; i++)
        if (still(g_changes[i])) g_changes[left++] = g_changes[i];
    g_change_count = left;
    if (mask != g_mask) {
        while (g_change_count) undo(g_changes[--g_change_count]);
    }
    g_print = now.print, g_mask = mask;
    uint32_t usable = 0, open = 0;
    for (uint32_t i = 0; i < g_map_count; i++)
        if (g_maps[i].good) usable++, open += host_writable(reinterpret_cast<uint64_t>(g_maps[i].groups), sizeof(Group));
    if (now.count && !usable) refuse("textos del juego: sus indices no son como se espera, se quedan los suyos");
    if (usable && !open) refuse("textos del juego: no se dejan escribir");
    if (open && !g_told && g_log) {
        char line[128];
        snprintf(line, sizeof line, "textos del juego: %u ficheros cargados, %u con el indice conocido y %u que se dejan escribir", g_map_count, usable, open);
        g_log(line), g_told = true;
    }
    return true;
}

bool note(const Change& c) { return g_change_count < kChanges && (g_changes[g_change_count++] = c, true); }

bool replace(const Map& m, uint32_t hash, uint64_t* place, uint64_t ours) {
    const uint64_t theirs = *place;
    if (theirs == ours) return true;
    if (!host_writable(reinterpret_cast<uint64_t>(place), sizeof *place) || !note({hash, 0, nullptr, place, theirs, ours, m.at})) return false;
    __atomic_store_n(place, ours, __ATOMIC_RELEASE);
    return true;
}
bool insert(const Map& m, uint32_t hash, uint32_t real, uint64_t ours) {
    for (uint32_t n = 0, g = real >> 7 & (m.count - 1); n < m.count; n++, g = (g + 1) & (m.count - 1)) {
        Group& group = m.groups[g];
        int open = 0, seat = -1;
        for (uint32_t s = 0; s < kSeats; s++) {
            open += group.mark[s] == kFree;
            if (group.mark[s] >= kFree && (seat < 0 || group.mark[seat] == kFree)) seat = static_cast<int>(s);
        }
        if (seat < 0) continue;
        if (group.mark[seat] == kFree && open < 2) return false;
        auto& s = group.seat[seat];
        if (!host_writable(reinterpret_cast<uint64_t>(&group), sizeof group) || !note({hash, group.mark[seat], &group.mark[seat], &s.entry, 0, ours, m.at})) return false;
        s.hash = real, s.entry = ours;
        __atomic_store_n(&group.mark[seat], static_cast<uint8_t>(real & 0x7F), __ATOMIC_RELEASE);
        return true;
    }
    return false;
}
void drop(uint32_t hash) {
    uint32_t left = 0;
    for (uint32_t i = 0; i < g_change_count; i++) {
        if (g_changes[i].hash != hash) g_changes[left++] = g_changes[i];
        else if (still(g_changes[i])) undo(g_changes[i]);
    }
    g_change_count = left;
}

}

void texts_install(const TextStore& store, void (*log)(const char*)) {
    g_store = store, g_log = log;
    g_map_count = g_mask = g_change_count = g_next_look = 0, g_print = 0;
    g_refused = g_told = g_changed = false;
}

Texts texts_state() {
    if (g_refused || !g_store.at || !g_store.take || !g_store.leave) return Texts::None;
    if (!g_map_count) {
        const Hold hold;
        look();
    }
    return g_refused ? Texts::None : g_map_count ? Texts::There : Texts::Empty;
}

bool text_put(uint32_t hash, const void* entry) {
    if (!hash || texts_state() != Texts::There) return false;
    const Hold hold;
    const uint64_t ours = reinterpret_cast<uint64_t>(entry);
    const uint32_t real = real_hash(hash);
    bool there = false, failed = false;
    for (uint32_t i = 0; i < g_map_count; i++) {
        uint64_t* const place = g_maps[i].good ? find(g_maps[i], real) : nullptr;
        if (place) there = true, failed |= !replace(g_maps[i], hash, place, ours);
    }
    if (failed) return drop(hash), false;
    if (there) return true;
    const Map* most = nullptr;
    for (uint32_t i = 0; i < g_map_count; i++)
        if (g_maps[i].good && (!most || g_maps[i].count > most->count)) most = &g_maps[i];
    if (most && insert(*most, hash, real, ours)) return true;
    for (uint32_t i = 0; i < g_map_count; i++)
        if (g_maps[i].good && &g_maps[i] != most && insert(g_maps[i], hash, real, ours)) return true;
    return false;
}

bool text_drop(uint32_t hash) {
    if (texts_state() != Texts::There) return false;
    const Hold hold;
    return drop(hash), true;
}

bool texts_changed() {
    if (g_refused || !g_store.at) return false;
    const Hold hold;
    look();
    if (g_refused || !g_map_count) return false;
    if (g_changed) return g_changed = false, true;
    for (int i = 0; i < kLookedEachFrame && g_change_count; i++) {
        if (++g_next_look >= g_change_count) g_next_look = 0;
        if (still(g_changes[g_next_look])) continue;
        g_changes[g_next_look] = g_changes[--g_change_count];
        return true;
    }
    return false;
}

}
}
