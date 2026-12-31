#include "app_icons.h"

#include <stdio.h>
#include <string.h>

#include "name64.h"
#include "surface.h"
#include "texobj.h"
#include "ui.h"
#include "ui_pictures.h"

namespace vp {
namespace ui {
namespace {

constexpr uint32_t kSheetSide = 512, kSheetBytes = kSheetSide * kSheetSide, kBlock = 16, kIconBlocks = kAppIconSide / 4;
constexpr const char* kLent[] = {
    "logo_bink", "vehicle_anchor", "vehicle_searchlight", "vehicle_hook", "vehicle_trailer", "vehicle_tow", "vehicle_sunroof",
    "vehicle_suspension", "vehicle_battery", "commodity_pharmaceuticals", "contact_halifax", "contact_billboard", "contact_mlm", "contact_racer_01",
    "contact_racer", "contact_dunk", "contact_ahol", "contact_boobie", "contact_shayna", "contact_shirley", "contact_karim",
    "contact_kenton", "contact_kirk", "contact_kyle", "contact_alan", "contact_abe", "contact_randy", "contact_sal",
    "contact_vicki", "contact_vinny", "contact_zach", "contact_mandy", "contact_linda", "contact_joey", "contact_carter",
    "contact_danny"};
static_assert(sizeof kLent / sizeof *kLent == kLentNames && kLentNames > 2 * kAppIconMost, "que un nombre tarde en volver a salir");
constexpr uint32_t kNotes = 64, kNotesOfGame = 32;
static_assert(kAppIconMost == kIconCells && kAppIconSide == kIconSide && kAppIconMost <= kPictures, "una casilla por icono");

struct Ask { uint64_t methods, unused, name; uint32_t texture, unused2; float size[2], crop[4]; uint8_t option, unused3[7]; };
static_assert(sizeof(Ask) == 0x40 && offsetof(Ask, name) == 0x10 && offsetof(Ask, texture) == 0x18 && offsetof(Ask, size) == 0x20 && offsetof(Ask, crop) == 0x28 &&
              offsetof(Ask, option) == 0x38, "la forma del juego");
constexpr uint32_t kSetPicture = 4294074259u;
using AskFn = bool (*)(uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b);
using KindFn = void (*)(uint32_t* out, const uint64_t* message);

struct Note { uint64_t name; uint32_t option; float size[2], crop[4]; bool done, given, mine; };
PictureGame g_game;
SpriteTex g_tex;
void (*g_log)(const char*);
void* (*g_take)(size_t);
void (*g_give)(void*);
uint8_t *g_sheet, *g_kept, *g_pixels;
int g_count;
bool g_changed, g_shown;
SpriteTex g_seen;
bool g_usable;
uint32_t g_frame;
Note g_notes[kNotes];
uint32_t g_noted, g_told;
AppIconStats g_stats;

uint32_t g_cell_age[kAppIconMost], g_age;
uint64_t g_cell_name[kAppIconMost];
struct Lent { uint64_t name; bool on; };
Lent g_lent[kLentNames];
int g_next_lent;

bool ours(uint64_t name) {
    for (const Lent& l : g_lent)
        if (name && l.name == name) return __atomic_load_n(&l.on, __ATOMIC_ACQUIRE);
    return false;
}
uint64_t lend_name() {
    Picture p;
    for (int i = 0; i < kLentNames; i++) {
        Lent& l = g_lent[g_next_lent++ % kLentNames];
        if (!l.name || picture_find(l.name, &p) || (g_game.there && !g_game.there(l.name))) continue;
        return __atomic_store_n(&l.on, true, __ATOMIC_RELEASE), l.name;
    }
    static bool said;
    if (!said && g_log) g_log("iconos: ninguna de las imagenes prestadas vale; van con el gris");
    said = true;
    return 0;
}
int free_cell() {
    if (g_count < kAppIconMost) return g_count++;
    int oldest = -1;
    for (int i = 0; g_game.in_use && i < g_count; i++)
        if ((oldest < 0 || g_cell_age[i] < g_cell_age[oldest]) && !g_game.in_use(g_cell_name[i])) oldest = i;
    return oldest;
}

void note(const Ask& ask, bool mine, bool given) {
    const uint32_t have = __atomic_load_n(&g_noted, __ATOMIC_ACQUIRE);
    if (!given && !mine && (have >= kNotesOfGame || !g_count)) return;
    for (uint32_t i = 0; i < have && i < kNotes; i++)
        if (__atomic_load_n(&g_notes[i].name, __ATOMIC_RELAXED) == ask.name) return;
    const uint32_t at = have < kNotes ? __atomic_fetch_add(&g_noted, 1, __ATOMIC_ACQ_REL) : kNotes;
    if (at >= kNotes) return;
    Note& n = g_notes[at];
    memcpy(n.size, ask.size, sizeof n.size), memcpy(n.crop, ask.crop, sizeof n.crop);
    n.option = ask.option, n.given = given, n.mine = mine;
    __atomic_store_n(&n.name, ask.name, __ATOMIC_RELAXED);
    __atomic_store_n(&n.done, true, __ATOMIC_RELEASE);
}

bool on_ask(int which, uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b) {
    const AskFn original = reinterpret_cast<AskFn>(g_game.asks[which]);
    uint32_t kind = 0;
    reinterpret_cast<KindFn>(reinterpret_cast<const uint64_t*>(message[0])[1])(&kind, message);
    if (kind != kSetPicture) return original(piece, message, a, b);
    Ask ask;
    memcpy(&ask, message, sizeof ask);
    Picture p;
    if (ask.texture || !ask.name) return original(piece, message, a, b);
    const bool have = picture_find(ask.name, &p), mine = ours(ask.name);
    if (!mine && !have) return note(ask, false, false), original(piece, message, a, b);
    bool given = true;
    const uint64_t name = ask.name;
    if (!mine) ask.name = p.tex.dict, ask.texture = p.tex.tex;
    else if (have && __atomic_load_n(&g_usable, __ATOMIC_ACQUIRE)) {
        const float crop[4] = {static_cast<float>(p.crop.x), static_cast<float>(p.crop.y), static_cast<float>(p.crop.w), static_cast<float>(p.crop.h)};
        ask.name = g_seen.dict, ask.texture = g_seen.tex, memcpy(ask.crop, crop, sizeof crop);
    } else ask.name = kGreyIcon, given = false;
    __atomic_fetch_add(&g_stats.asked, 1, __ATOMIC_RELAXED);
    __atomic_fetch_add(given ? &g_stats.given : &g_stats.grey, 1, __ATOMIC_RELAXED);
    Ask told = ask;
    told.name = name, note(told, mine, given);
    if (mine) ask.size[0] = ask.size[1] = kAppIconSide;
    return original(piece, reinterpret_cast<const uint64_t*>(&ask), a, b);
}

void tell() {
    const uint32_t have = __atomic_load_n(&g_noted, __ATOMIC_ACQUIRE);
    for (; g_log && g_told < have && g_told < kNotes && __atomic_load_n(&g_notes[g_told].done, __ATOMIC_ACQUIRE); g_told++) {
        const Note& n = g_notes[g_told];
        char line[200];
        snprintf(line, sizeof line, "iconos: pide %u:%u%s, opcion %u, tamano %dx%d, recorte %d,%d %dx%d%s", static_cast<uint32_t>(n.name >> 32),
                 static_cast<uint32_t>(n.name), n.mine ? " (nuestro)" : n.name == kGreyIcon ? " (el gris)" : "", n.option, static_cast<int>(n.size[0]),
                 static_cast<int>(n.size[1]), static_cast<int>(n.crop[0]), static_cast<int>(n.crop[1]), static_cast<int>(n.crop[2]),
                 static_cast<int>(n.crop[3]), n.given ? ": puesta la del mod" : n.mine ? ": en gris, falta la textura" : "");
        g_log(line);
    }
}

uint64_t find_sheet() {
    const TexLookup lookup = ui_texture_lookup();
    return lookup && sprite_tex_set(g_tex) ? lookup(g_tex.dict, g_tex.tex) : 0;
}
uint8_t* find_pixels() {
    const uint64_t obj = find_sheet();
    return obj ? reinterpret_cast<uint8_t*>(bc7_pixels(obj, kSheetSide)) : nullptr;
}
void see_sheet() {
    bool usable = find_pixels() != nullptr;
    const bool own = usable && own_tex_lookup(g_tex.dict, g_tex.tex);
    if (own) usable = dict_tail_put(g_game.tail, g_tex.dict, find_sheet());
    const SpriteTex now = own ? SpriteTex{g_tex.dict, kTailName} : g_tex;
    if (usable && (now.dict != g_seen.dict || now.tex != g_seen.tex)) __atomic_store_n(&g_usable, false, __ATOMIC_RELEASE), g_seen = now;
    __atomic_store_n(&g_usable, usable, __ATOMIC_RELEASE);
}

void give_back() {
    if (g_pixels && find_pixels() == g_pixels && !memcmp(g_pixels, g_sheet, kBlock)) memcpy(g_pixels, g_kept, kSheetBytes), tex_publish(g_pixels, kSheetBytes);
    g_pixels = nullptr;
    g_shown = false;
    surface_without(g_tex, false);
}

void write() {
    if (!g_usable) return g_shown ? give_back() : void();
    surface_without(g_tex, true);
    uint8_t* const now = find_pixels();
    const bool kept = now == g_pixels && !memcmp(now, g_sheet, kBlock);
    if (kept && !g_changed) return;
    if (!kept) memcpy(g_kept, now, kSheetBytes);
    memcpy(now, g_sheet, kSheetBytes);
    tex_publish(now, kSheetBytes);
    g_pixels = now;
    g_changed = false;
    g_shown = true;
    g_stats.writes++;
}

}

void app_icons_install(const PictureGame& game, void (*log)(const char*)) {
    g_game = game, g_log = log;
    for (int i = 0; i < kLentNames; i++) g_lent[i].name = name64(kLent[i]);
}
void app_icons_sheet(SpriteTex sheet) { g_tex = sheet; }
void app_icons_memory(void* (*take)(size_t), void (*give)(void*)) { g_take = take, g_give = give; }

static void fill_cell(int cell, const uint8_t* blocks) {
    const PictureCrop at = picture_cell(cell);
    for (uint32_t y = 0; y < kIconBlocks; y++)
        for (uint32_t x = 0; x < kIconBlocks; x++)
            memcpy(g_sheet + block16_offset(at.x / 4u + x, at.y / 4u + y, kSheetSide), blocks + (y * kIconBlocks + x) * kBlock, kBlock);
    __atomic_store_n(&g_changed, true, __ATOMIC_RELEASE);
}
uint64_t app_icon_add(const uint8_t blocks[kAppIconBytes]) {
    if (!g_game.asks[0] || !g_take) return 0;
    if (!g_sheet) {
        uint8_t* const both = static_cast<uint8_t*>(g_take(2 * kSheetBytes));
        if (!both) return 0;
        memset(both, 0, kSheetBytes);
        g_kept = both + kSheetBytes;
        __atomic_store_n(&g_sheet, both, __ATOMIC_RELEASE);
    }
    const uint64_t name = lend_name();
    const int cell = name ? free_cell() : -1;
    if (cell < 0) return 0;
    if (g_cell_name[cell]) picture_remove(g_cell_name[cell]);
    fill_cell(cell, blocks);
    g_cell_name[cell] = name, g_cell_age[cell] = ++g_age;
    return picture_set(name, {g_tex, picture_cell(cell)}) ? name : 0;
}
bool app_icon_change(uint64_t name, const uint8_t blocks[kAppIconBytes]) {
    for (int i = 0; i < g_count; i++)
        if (name && g_cell_name[i] == name) return fill_cell(i, blocks), true;
    return false;
}

bool app_icon_there(uint64_t name) {
    for (int i = 0; i < g_count; i++)
        if (g_cell_name[i] == name) return name != 0;
    return false;
}
bool app_icons_any() { return g_count != 0; }
bool app_icons_ready() {
    const uint64_t mine[kPictureAsks] = {reinterpret_cast<uint64_t>(&vp_picture_ask_0), reinterpret_cast<uint64_t>(&vp_picture_ask_1)};
    if (!g_game.asks[0] || !g_game.slots[0].at) return false;
    for (const auto& s : g_game.slots)
        if (s.at && __atomic_load_n(reinterpret_cast<const uint64_t*>(s.at), __ATOMIC_ACQUIRE) != mine[s.fn == g_game.asks[1]]) return false;
    return true;
}
bool picture_swap(uint64_t name, SpriteTex with) { return name && !app_icon_there(name) && app_icons_ready() && picture_set(name, {with, {0, 0, 0, 0}}); }
void picture_back(uint64_t name) {
    if (name) return app_icon_there(name) ? void() : void(picture_remove(name));
    pictures_clear();
    for (int i = 0; i < g_count; i++) picture_set(g_cell_name[i], {g_tex, picture_cell(i)});
}

void app_icons_frame(bool phone_out) {
    tell();
    if (!g_count) return;
    constexpr uint32_t kLook = 32;
    if (phone_out || g_frame++ % kLook == 0) see_sheet();
    if (phone_out) write();
    else if (g_shown) give_back();
}

AppIconStats app_icons_stats() { return g_stats; }

void app_icons_reset() {
    if (g_sheet && g_give) g_give(g_sheet);
    g_sheet = g_kept = g_pixels = nullptr;
    g_game = PictureGame{};
    g_count = 0, g_next_lent = 0;
    memset(g_lent, 0, sizeof g_lent);
    memset(g_cell_name, 0, sizeof g_cell_name);
    g_changed = g_shown = g_usable = false;
    g_frame = 0;
    memset(g_notes, 0, sizeof g_notes);
    g_noted = g_told = 0;
    g_stats = AppIconStats{};
    g_seen = SpriteTex{};
    dict_tail_reset();
    pictures_clear();
}

}
}

extern "C" bool vp_picture_ask_0(uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b) { return vp::ui::on_ask(0, piece, message, a, b); }
extern "C" bool vp_picture_ask_1(uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b) { return vp::ui::on_ask(1, piece, message, a, b); }
