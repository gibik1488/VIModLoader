#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../pe/labels.h"
#include "../pe/loader.h"
#include "../pe/pc_menu.h"
#include "host_api.h"
#include "mod_list.h"
#include "pad.h"
#include "vfs.h"

extern "C" void showNotification(const char* s);

namespace vp {
namespace {

constexpr char kList[] = "vimodloader/mods.txt", kWishes[] = "vimodloader/wanted.txt";
constexpr RowWords kRow = {"PREFAB_List_Item_VIModLoader", "VIMODLOADER_ROW", "VIModLoader_Open"};

constexpr uint32_t kCream = 0xFFF3DFFF, kQuiet = 0xFFF3DFBD, kRose = 0xFF4F86FF, kAmber = 0xFFC46BFF, kAqua = 0x7DF5DCFF, kInk = 0x1B0F45FF;
constexpr uint32_t kLine = 0xFFF3DF29, kChosenBack = 0xFFF3DF1F, kTrack = 0xFFF3DF40;
constexpr float kLeft = 0.09f, kRight = 0.91f, kListY = 0.285f, kRowH = 0.077f, kSwitchW = 0.036f, kSwitchH = 0.032f, kKnob = 0.004f;
constexpr int kRows = 8, kStrips = 36;
constexpr uint32_t kFirstMs = 380, kNextMs = 90;
constexpr int kGone = 30, kLabelEach = 30;

ModList* g_list;
bool g_asked;
int g_cursor, g_top;
uint32_t g_before, g_next;
bool g_again[kModsMost];
int again_count() { int n = 0; for (const bool a : g_again) n += a; return n; }

void chosen() {
    host_own_page(true);
    __atomic_store_n(&g_asked, true, __ATOMIC_RELEASE);
}

bool read_list() {
    size_t size = 0;
    char* const text = vfs_load(kList, &size);
    if (!text) return false;
    g_list = static_cast<ModList*>(malloc(sizeof(ModList)));
    if (g_list) mods_read(g_list, text, size);
    free(text);
    char* const wishes = g_list ? vfs_load(kWishes, &size) : nullptr;
    if (wishes) mods_wished(g_list, wishes, size), free(wishes);
    return g_list != nullptr;
}
bool save() {
    constexpr size_t kRoom = kModsMost * (kModKey + 8);
    char* const text = static_cast<char*>(malloc(kRoom));
    if (!text) return false;
    const size_t n = mods_wishes(*g_list, text, kRoom);
    const bool good = n ? vfs_write(kWishes, text, n) : !vfs_find(kWishes) || vfs_remove(kWishes);
    free(text);
    return good;
}

uint32_t pressed() {
    const uint32_t now = host_own_pad(), at = host_ms(), held = now & (kPadUp | kPadDown);
    uint32_t hit = now & ~g_before;
    if (hit) g_next = at + kFirstMs;
    else if (held && static_cast<int32_t>(at - g_next) >= 0) hit = held, g_next = at + kNextMs;
    g_before = now;
    return hit;
}
bool navigate(bool* failed) {
    const uint32_t hit = pressed();
    const int n = g_list->count;
    if (hit & kPadCircle) return false;
    if (!n) return true;
    if (hit & kPadUp) g_cursor = (g_cursor + n - 1) % n;
    if (hit & kPadDown) g_cursor = (g_cursor + 1) % n;
    if ((hit & kPadSquare) && mods_can_now(g_list->mod[g_cursor])) g_again[g_cursor] = !g_again[g_cursor];
    if (g_cursor < g_top) g_top = g_cursor;
    if (g_cursor >= g_top + kRows) g_top = g_cursor - kRows + 1;
    if ((hit & kPadCross) && mods_flip(g_list, g_cursor) && !save()) mods_flip(g_list, g_cursor), *failed = true;
    if (!mods_can_now(g_list->mod[g_cursor])) g_again[g_cursor] = false;
    return true;
}

void fit(const char* s, float width, float size, char* out, size_t room) {
    size_t n = strlen(s) < room ? strlen(s) : room - 1;
    memcpy(out, s, n), out[n] = '\0';
    while (n > 0 && host_text_width(out, size) > width) {
        do n--; while (n && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80);
        const size_t dots = n + 3 < room ? 3 : 0;
        memcpy(out + n, "...", dots), out[n + dots] = '\0';
    }
}
uint32_t mix(uint32_t a, uint32_t b, float t) {
    uint32_t out = 0xFF;
    for (int shift = 8; shift < 32; shift += 8) {
        const float x = static_cast<float>(a >> shift & 0xFF), y = static_cast<float>(b >> shift & 0xFF);
        out |= static_cast<uint32_t>(x + (y - x) * t + 0.5f) << shift;
    }
    return out;
}
void draw_back() {
    for (int i = 0; i < kStrips; i++)
        host_rect(0.f, static_cast<float>(i) / kStrips, 1.f, 1.f / kStrips, mix(kInk, 0x4D1A62FF, static_cast<float>(i) / (kStrips - 1)));
}
void draw_switch(float y, const ListedMod& m, float across) {
    const float knob_h = kSwitchH - 2 * kKnob, knob_w = knob_h * across, edge = kKnob * across, x = kRight - kSwitchW - 0.012f;
    host_rect(x, y, kSwitchW, kSwitchH, m.usb ? kLine : m.on ? kAqua : kTrack);
    host_rect(m.on ? x + kSwitchW - edge - knob_w : x + edge, y + kKnob, knob_w, knob_h, m.on && !m.usb ? kInk : m.usb ? kTrack : kCream);
}
void draw_row(int i, float y, float across) {
    const ListedMod& m = g_list->mod[i];
    ModLine line = mod_line(m, &pe::load_problem);
    if (g_again[i]) strcpy(line.text, m.on ? "Reloads when you go back to the game" : "Turns off when you go back to the game"), line.bad = false;
    const bool now = i == g_cursor, waits = m.on != m.is_on || g_again[i];
    const float x = kLeft + 0.016f, wide = kRight - kSwitchW - 0.06f - x;
    char text[200];
    if (now) host_rect(kLeft, y, kRight - kLeft, kRowH, kChosenBack), host_rect(kLeft, y, 0.0028f, kRowH, kAqua);
    else if (i > g_top && i != g_cursor + 1) host_rect(kLeft, y, kRight - kLeft, 0.0011f, kLine);
    const float version = m.version[0] ? host_text_width(m.version, 0.021f) + 0.012f : 0.f;
    fit(m.name, wide - version, 0.03f, text, sizeof text);
    host_text(text, x, y + 0.011f, 0.03f, m.on ? kCream : kQuiet, 0);
    if (version > 0.f) host_text(m.version, x + host_text_width(text, 0.03f) + 0.012f, y + 0.0185f, 0.021f, kQuiet, 0);
    fit(line.text, wide, 0.021f, text, sizeof text);
    host_text(text, x, y + 0.044f, 0.021f, line.bad ? kAmber : waits ? kAqua : kQuiet, 0);
    draw_switch(y + (kRowH - kSwitchH) / 2, m, across);
}
constexpr float kButtonGap = 0.018f;
void draw_button(const char* button, const char* what, float x) {
    host_text(button, x, 0.93f, 0.025f, kAqua, 0);
    const float wide = host_text_width(button, 0.025f) + 0.008f;
    host_text(what, x + (wide > kButtonGap ? wide : kButtonGap), 0.93f, 0.025f, kCream, 0);
}
void draw(bool failed) {
    float w = 0, h = 0;
    host_screen(&w, &h);
    const float across = w > 0 ? h / w : 9.f / 16.f;
    const int n = g_list->count, shown = n - g_top < kRows ? n - g_top : kRows, waiting = mods_waiting(*g_list);
    char text[96];
    draw_back();
    host_text("VIModLoader", kLeft, 0.07f, 0.027f, kRose, 0);
    host_text("Your mods", kLeft, 0.108f, 0.066f, kCream, 0);
    if (failed) strcpy(text, "It could not be saved. Try again.");
    else if (again_count()) strcpy(text, "Go back to the game to apply. Unstable: save first, the game may close.");
    else if (waiting) snprintf(text, sizeof text, "%d %s waiting. Close the game and open it again to apply.", waiting, waiting == 1 ? "change" : "changes");
    else strcpy(text, "Changes apply the next time you open the game.");
    host_text(text, kLeft, 0.205f, 0.026f, failed || again_count() ? kAmber : waiting ? kAqua : kQuiet, 0);
    if (n > kRows) snprintf(text, sizeof text, "%d-%d of %d", g_top + 1, g_top + shown, n), host_text(text, kRight, 0.21f, 0.021f, kQuiet, 2);
    if (!n) host_text("No mods yet", kLeft, kListY, 0.03f, kCream, 0);
    for (int i = 0; i < shown; i++) draw_row(g_top + i, kListY + static_cast<float>(i) * kRowH, across);
    if (n) {
        const ListedMod& m = g_list->mod[g_cursor];
        if (m.usb) host_text("Used from the USB drive: unplug it to stop using it", kLeft, 0.93f, 0.025f, kQuiet, 0);
        else draw_button("X", m.on ? "Turn off" : "Turn on", kLeft);
        if (mods_can_now(m)) draw_button("Square", g_again[g_cursor] ? (m.on ? "Do not reload" : "Not now") : m.on ? "Reload" : "Turn off now", m.usb ? 0.5f : kLeft + 0.13f);
    }
    draw_button("O", "Back", kRight - host_text_width("Back", 0.025f) - kButtonGap);
}

void run_page() {
    bool failed = false;
    g_before = ~0u;
    host_log("[menu] pagina de los mods: abierta");
    for (int away = 0; away < kGone; host_wait(0)) {
        away = host_in_pause() ? 0 : away + 1;
        host_hide_pad(~0u);
        if (!navigate(&failed)) break;
        draw(failed);
    }
    for (int i = 0; i < kGone && host_own_pad(); i++) host_hide_pad(~0u), host_wait(0);
    host_log("[menu] pagina de los mods: cerrada");
}

void reload_asked() {
    for (int i = 0; i < g_list->count; i++) {
        if (!g_again[i]) continue;
        g_again[i] = false;
        ListedMod& m = g_list->mod[i];
        const char* problem = "";
        char module[kModName], text[kModName + kModProblem + 40];
        bool changed = false;
        for (size_t at = 0; !*problem && mods_module(m, &at, module);) {
            bool other = false;
            problem = m.on ? pe::reload_mod(module, &other) : pe::unload_mod(module), changed |= other;
        }
        if (*problem) snprintf(text, sizeof text, "%s was not %s: %s", m.name, m.on ? "reloaded" : "turned off", problem);
        else if (!m.on) snprintf(text, sizeof text, "%s turned off", m.name);
        else snprintf(text, sizeof text, "%s reloaded%s", m.name, changed ? ", new version" : ", same file as before");
        if (!*problem) m.out = !m.on;
        host_log(text), showNotification(text);
        host_wait(0);
    }
}

}

void mod_page() {
    if (!read_list()) return;
    pe::pc_menu_row(kRow, &chosen);
    bool named = false;
    int playing = 0;
    for (int turn = 0;; turn++) {
        pe::pc_menu_frame();
        if (turn % kLabelEach == 0) pe::labels_frame();
        if (!named) named = pe::label_set(row_hash(kRow.label), "VIModLoader");
        if (__atomic_exchange_n(&g_asked, false, __ATOMIC_ACQ_REL)) {
            run_page();
            host_own_page(false);
        }
        playing = host_in_pause() ? 0 : playing + 1;
        if (playing > kGone && again_count()) reload_asked();
        if (!host_wait(0)) return;
    }
}

}
