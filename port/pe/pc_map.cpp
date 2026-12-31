// Based on GTAmari (MIT). See THIRD-PARTY.md.
#include "pc_map.h"

#include <string.h>

#include "../../host/core/world.h"
#include "../win32/pcimage.h"
#include "abi.h"
#include "host_api.h"
#include "host_look.h"
#include "host_map.h"
#include "host_phone.h"
#include "host_tables.h"
#include "pc_world.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

uint64_t g_image;
template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class T> bool peek(uint64_t p, T* out) { return p && host_readable(p, sizeof(T)) && (memcpy(out, reinterpret_cast<const void*>(p), sizeof(T)), true); }

constexpr uint8_t kSizeNative[] = {
    0x56, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x4C, 0x89, 0xC6, 0x48, 0x89, 0xD7, 0x31, 0xD2, 0x45, 0x31, 0xC0, 0xE8, 0xBA, 0xE0, 0x01, 0xFE, 0x48, 0x85,
    0xC0, 0x74, 0x12, 0xC5, 0xF8, 0x28, 0x40, 0x30, 0xC5, 0xF8, 0x29, 0x07, 0xC5, 0xF8, 0x28, 0x40, 0x40, 0xC5, 0xF8, 0x29, 0x06};
constexpr uint8_t kFindModel[] = {
    0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xC9, 0x74, 0x4B, 0x44, 0x8B, 0x15, 0xB4, 0x64, 0x61, 0x07, 0x4D, 0x85, 0xD2, 0x74, 0x3F, 0x49, 0x89, 0xD1,
    0x48, 0x89, 0xC8, 0x31, 0xD2, 0x49, 0xF7, 0xF2, 0x4C, 0x8D, 0x15, 0x99, 0x64, 0x61, 0x07, 0x48, 0x6B, 0xD2, 0x58, 0x42, 0x8B, 0x44, 0x12, 0x0C,
    0x48, 0x85, 0xC0, 0x74, 0x1F, 0x4A, 0x8D, 0x54, 0x12, 0x08, 0x48, 0xC1, 0xE0, 0x03, 0x4C, 0x8B};
constexpr uint8_t kModelThere[] = {
    0x81, 0xE1, 0xFF, 0xFF, 0x3F, 0x00, 0x81, 0xF9, 0xFF, 0xFF, 0x3F, 0x00, 0x74, 0x3B, 0x48, 0x8B, 0x05, 0xDB, 0x32, 0x84, 0x02, 0x89, 0xCA, 0x41,
    0x89, 0xC9, 0xC1, 0xEA, 0x03, 0x41, 0x83, 0xE1, 0x07, 0x44, 0x0F, 0xB6, 0x04, 0x10, 0x48, 0x8B, 0x05, 0x9B, 0x32, 0x84, 0x02, 0x48, 0x85, 0xC0,
    0x0F, 0x94, 0xC2, 0x45, 0x0F, 0xA3, 0xC8, 0x73, 0x17, 0x84, 0xD2, 0x75, 0x17, 0x0F, 0xAF, 0x0D, 0x8C, 0x32, 0x84, 0x02, 0x48, 0x8B, 0x04, 0x08};
constexpr uint32_t kSizeNativeAt = 0x20A1740, kFindModelAt = 0xBF810, kModelThereAt = 0x4E929D0;

struct Store { uint64_t slots; uint32_t size, count; };
constexpr uint64_t kStoreFields = 0x38, kStoreValid = 0x58, kSlotsAt = 0x520000000000ull;
constexpr uint32_t kMostSlots = 1000000, kSlotBits = 0x3FFFFF;
Store g_store;
uint64_t store_at() {
    uint64_t v = VP_MAP_STORE;
    asm("" : "+r"(v));
    return v;
}
bool g_walked;
bool store_now(Store* out) { return peek(VP_MAP_STORE + kStoreFields, out) && out->size >= 8 && out->count && out->count <= kMostSlots; }
bool open_store(Store* s, uint64_t* valid) {
    return store_now(s) && peek(VP_MAP_STORE + kStoreValid, valid) && host_readable(*valid, (s->count + 7) / 8) && host_readable(s->slots, uint64_t{s->count} * s->size);
}
uint64_t section_in(const Store& s, uint64_t valid, uint32_t i) {
    return i < s.count && at<uint8_t>(valid + i / 8) >> i % 8 & 1 ? at<uint64_t>(s.slots + uint64_t{i} * s.size) : 0;
}
bool read_slots(uint64_t from, uint8_t* to, uint64_t n) {
    Store s;
    uint64_t valid;
    if (!open_store(&s, &valid) || from + n > uint64_t{s.count} * kPcMapSlot) return false;
    for (uint64_t done = 0; done < n;) {
        const uint64_t in = (from + done) % kPcMapSlot, most = kPcMapSlot - in, take = most < n - done ? most : n - done;
        uint8_t slot[kPcMapSlot] = {};
        const uint64_t section = section_in(s, valid, static_cast<uint32_t>((from + done) / kPcMapSlot));
        memcpy(slot, &section, sizeof section);
        memcpy(to + done, slot + in, take), done += take;
    }
    return true;
}
void show_tables(uint64_t rva) {
    constexpr uint32_t kBucket = 0x58, kMostBuckets = 0x4000;
    if (rva - kPcMapStore < 0x60) {
        Store s;
        g_store = store_now(&s) ? Store{kSlotsAt, kPcMapSlot, s.count} : Store{};
        g_walked = true;
    }
    uint32_t head[2];
    static uint32_t shown;
    if (!shown && rva - kPcModels < 0x100000 && peek(VP_LOOK_MODELS, &head) && head[1] && head[1] <= kMostBuckets)
        pc_shown(kPcModels, shown = static_cast<uint32_t>(sizeof head) + head[1] * kBucket, VP_LOOK_MODELS);
}

void as_pc(uint64_t from, void* to, uint64_t n) {
    struct Section { uint64_t kind, list; uint32_t count, slot; };
    if (n == 8) {
        uint64_t v;
        memcpy(&v, to, 8);
        const uint32_t rva = v == VP_MAP_PIECE ? kPcPiece : v == VP_MAP_ROW ? kPcRow : v == VP_MAP_ROW_FILE ? kPcRowFile : 0;
        if (rva) v = g_image + rva, memcpy(to, &v, 8);
    } else if (n == sizeof(Section)) {
        Section h;
        Store s;
        uint64_t valid;
        memcpy(&h, to, sizeof h);
        if (!(h.slot & 0xC00000) || !open_store(&s, &valid) || section_in(s, valid, h.slot & kSlotBits) != from) return;
        h.slot &= kSlotBits, memcpy(to, &h, sizeof h);
    }
}

void hide(uint64_t entity, uint8_t hidden, uint8_t) {
    uint64_t kind;
    if (!peek(entity, &kind) || (kind != VP_MAP_PIECE && kind != VP_MAP_ROW)) return;
    reinterpret_cast<void (*)(uint64_t)>(VP_LOCK_TAKE_FN)(VP_MAP_LOCK);
    reinterpret_cast<void (*)(uint64_t, bool, bool)>(VP_MAP_HIDE)(entity, hidden != 0, true);
    reinterpret_cast<void (*)(uint64_t)>(VP_LOCK_RELEASE_FN)(VP_MAP_LOCK);
}

constexpr uint64_t kAttach = 0x54F86920946442C7, kPin = 0xBD3E412C555348BB, kVisible = 0x37B27ED0E86B4B03, kSolid = 0xF6BAC47309907DF6, kFreeze = 0x294E68AB82610485;
constexpr uint64_t kNumber = 0x9C, kPlace = 0xA0, kMapPart = 0xCC;
uint64_t object(const uint64_t* cells) { return world_thing({cells[0], cells[1]}); }

bool has_mark(uint32_t number) {
    constexpr uint64_t kKind = 0x238, kEach = 0x14, kRows = 0x20, kColumn = 0x68;
    const uint64_t kind = VP_MAP_KINDS + (number >> 17 & 31) * kKind;
    uint32_t each;
    uint8_t column;
    uint64_t rows;
    uint16_t mark;
    return peek(kind + kEach, &each) && peek(kind + kColumn, &column) && each && column != 0xFF && peek(kind + kRows, &rows) && rows &&
           peek(rows + (uint64_t{number & 0x1FFFF} * each + column) * 2, &mark) && mark != 0xFFFF;
}
bool can_attach(const uint64_t* cells) {
    const uint64_t one = object(cells), other = object(cells + 2);
    if (!one || !other) return true;
    uint32_t number, place, there;
    return peek(one + kNumber, &number) && peek(one + kPlace, &place) && peek(other + kPlace, &there) && (place == there || has_mark(number));
}
bool has_room(uint64_t table) {
    constexpr uint32_t kFewest = 4, kShare = 7;
    uint64_t t;
    uint32_t sizes[2];
    if (!peek(table, &t) || !peek(t + 0xC, &sizes) || sizes[1] > sizes[0]) return true;
    const uint32_t spare = sizes[0] / kShare;
    return sizes[0] - sizes[1] >= (spare > kFewest ? spare : kFewest);
}
bool changes(uint64_t id, const uint64_t* cells, uint32_t n) {
    if (id == kAttach || id == kPin) return true;
    return n > 2 && (id == kFreeze ? cells[2] & 0xFF : (id == kVisible || id == kSolid) && !(cells[2] & 0xFF));
}
void tell(const char* why, uint64_t thing) {
    static int told;
    uint64_t kind = 0, name = 0;
    if (told >= 20 || !peek(thing + 0x20, &kind) || !peek(kind + 0x60, &name)) return;
    told++, logf("[pe] %s: el juego se cerraria, no se hace (modelo %#llx)", why, static_cast<unsigned long long>(name));
}

}

void pc_map_install(uint64_t image) {
    g_image = image;
    const auto show = [](uint32_t rva, uint64_t size, uint64_t from) { pc_shown(rva, static_cast<uint32_t>(size), from); };
    const auto of = [](const void* p) { return reinterpret_cast<uint64_t>(p); };
    show(kSizeNativeAt, sizeof kSizeNative, of(kSizeNative)), show(kFindModelAt, sizeof kFindModel, of(kFindModel)), show(kModelThereAt, sizeof kModelThere, of(kModelThere));
    show(kPcMapStore + kStoreFields, sizeof g_store, of(&g_store));
    show(kPcModelFiles, 8, VP_LOOK_MODEL_FILES), show(kPcModelApart, 4, VP_LOOK_MODEL_APART);
    show(kPcScriptThings, 8, VP_MAP_SCRIPT_THINGS), show(kPcScriptNames, 8, VP_TABLE_PROMPTS);
}
uint64_t pc_map_call(PcCall which) { return which == PcCall::HidePiece ? reinterpret_cast<uint64_t>(&Ms<&hide>::call) : 0; }

bool pc_read(uint64_t from, void* to, uint64_t n) {
    if (from - kSlotsAt < uint64_t{kMostSlots} * kPcMapSlot && n <= uint64_t{kMostSlots} * kPcMapSlot) return read_slots(from - kSlotsAt, static_cast<uint8_t*>(to), n);
    if (pc_holds(from)) show_tables(from - pc_base());
    else if (from - store_at() < kStoreValid) g_walked = false;
    const uint64_t at = pc_translate(from, n);
    if (!at || !host_readable(at, n)) return false;
    memcpy(to, reinterpret_cast<const void*>(at), n);
    pc_world_read(at, to, n);
    if (g_walked) as_pc(at, to, n);
    return true;
}

bool pc_map_allows(uint64_t id, const uint64_t* cells, uint32_t n) {
    if (n < 2 || (id != kAttach && id != kPin && id != kVisible && id != kSolid && id != kFreeze)) return true;
    if (id == kAttach && n >= 4 && !can_attach(cells)) return tell("sujetar algo que no tiene donde apuntarlo", object(cells)), false;
    if (!changes(id, cells, n) || (has_room(VP_MAP_CHANGED_PARTS) && has_room(VP_MAP_CHANGED_THINGS))) return true;
    const uint64_t thing = object(cells);
    uint32_t part;
    if (!thing || !peek(thing + kMapPart, &part) || (part & kSlotBits) == kSlotBits) return true;
    return tell("cambiar otra pieza del mapa, sin sitio para apuntarla", thing), false;
}

}
}
