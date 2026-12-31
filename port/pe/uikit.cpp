#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../host/ui/decor.h"
#include "../../host/ui/images.h"
#include "../../host/ui/mask.h"
#include "../../host/ui/screen.h"
#include "vicehook.h"

extern "C" {
void drawRect(float x, float y, float w, float h, uint32_t rgba);
void drawText(const char* s, float x, float y, float size, uint32_t rgba, int align);
void drawPoly(const float* xy, int n, uint32_t rgba);
void drawLine(float x1, float y1, float x2, float y2, float width, uint32_t rgba);
void drawImage(int id, float x, float y, float w, float h, float opacity);
void blockGameInput(uint32_t what);
}

namespace vp {
namespace pe {
namespace {

constexpr float kFar = 1e6f;
template <class... F> bool sane(F... v) { return ((v > -kFar && v < kFar) && ...); }
bool box(float x, float y, float w, float h) { return sane(x, y, w, h) && w > 0.f && h > 0.f; }
float at_least_0(float v) { return v > 0.f ? v : 0.f; }
float wide_by_high() {
    const ui::ScreenSize s = ui::screen_size();
    return s.w && s.h ? static_cast<float>(s.w) / static_cast<float>(s.h) : 16.f / 9.f;
}

uint32_t version() { return 0x010104; }
const char* version_text() { return "1.1.4"; }
void frame() {}

void rect(float x, float y, float w, float h, uint32_t rgba) {
    if (box(x, y, w, h)) ::drawRect(x, y, w, h, rgba);
}
void text(const char* s, float x, float y, float size, uint32_t rgba, int align) {
    if (s && *s && sane(x, y, size) && size > 0.f) ::drawText(s, x, y, size, rgba, align);
}
void round_rect(float x, float y, float w, float h, float radius, uint32_t rgba) {
    if (box(x, y, w, h) && sane(radius)) ui::decor_gradient(x, y, w, h, rgba, rgba, false, at_least_0(radius), 0.f);
}
void round_outline(float x, float y, float w, float h, float radius, float line, uint32_t rgba) {
    constexpr float kThinnest = 0.001f;
    if (box(x, y, w, h) && sane(radius, line)) ui::decor_gradient(x, y, w, h, rgba, rgba, false, at_least_0(radius), line > kThinnest ? line : kThinnest);
}
void gradient(float x, float y, float w, float h, float radius, uint32_t from, uint32_t to, float degrees) {
    if (!box(x, y, w, h) || !sane(radius, degrees)) return;
    const int quarter = static_cast<int>(floorf(degrees / 90.f + 0.5f)) & 3;
    const bool back = quarter >= 2;
    ui::decor_gradient(x, y, w, h, back ? to : from, back ? from : to, !(quarter & 1), at_least_0(radius), 0.f);
}
void circle(float cx, float cy, float radius, float line, uint32_t rgba) {
    if (!sane(cx, cy, radius, line) || radius <= 0.f) return;
    const float rx = radius / wide_by_high();
    ui::decor_gradient(cx - rx, cy - radius, rx * 2.f, radius * 2.f, rgba, rgba, false, radius, at_least_0(line));
}
void segment(float x1, float y1, float x2, float y2, float width, uint32_t rgba) {
    if (sane(x1, y1, x2, y2, width)) ::drawLine(x1, y1, x2, y2, width, rgba);
}
void polygon(const float* xy, int points, uint32_t rgba) {
    if (xy && points >= 3) ::drawPoly(xy, points, rgba);
}
void shadow(float x, float y, float w, float h, float radius, float blur, uint32_t rgba) {
    if (!box(x, y, w, h) || !sane(radius, blur)) return;
    const float r = at_least_0(radius), spread = at_least_0(blur);
    if (spread == 0.f) return round_rect(x, y, w, h, r, rgba);
    static constexpr struct { float part; uint32_t divide; } kRings[] = {{0.45f, 6}, {0.25f, 4}, {0.1f, 3}};
    for (const auto& ring : kRings) {
        const float py = spread * ring.part, px = py / wide_by_high();
        const uint32_t faint = (rgba & ~0xffu) | (rgba & 0xffu) / ring.divide;
        if (faint & 0xffu) ui::decor_gradient(x - px, y - py, w + px * 2.f, h + py * 2.f, faint, faint, false, r + py, 0.f);
    }
}
void styled(const char* s, float x, float y, float size, uint32_t rgba, int align, float most_wide, float line, uint32_t line_rgba) {
    if (!s || !*s || !sane(x, y, size, most_wide, line) || size <= 0.f) return;
    ui::TextStyle style = {};
    style.size = sizeof style, style.text_size = size, style.rgba = rgba, style.align = align;
    style.outline = at_least_0(line), style.outline_rgba = line_rgba;
    style.fit = most_wide > 0.f ? ui::kFitWrap : ui::kFitLine;
    const float left = most_wide > 0.f ? x - most_wide * (align == 1 ? 0.5f : align == 2 ? 1.f : 0.f) : x;
    ui::text_drawn(s, left, y, at_least_0(most_wide), 0.f, style);
}
void text_ex(const char* s, float x, float y, float size, uint32_t rgba, int align, const char*, int, int, float most_wide) {
    if (most_wide > 0.f) styled(s, x, y, size, rgba, align, most_wide, 0.f, 0);
    else text(s, x, y, size, rgba, align);
}
void text_outline(const char* s, float x, float y, float size, float line, uint32_t line_rgba, uint32_t rgba, int align, const char*, int, int, int) {
    styled(s, x, y, size, rgba, align, 0.f, line, line_rgba);
}
float text_width(const char* s, float size, const char*, int, int) {
    return s && *s && size > 0.f && sane(size) ? host_text_width(s, size) : 0.f;
}
int load_font(const char*) { return 0; }
void no_turn(float, float, float, float) {}
void no_turn_end() {}
void clip(float x, float y, float w, float h, float) { ui::clip_begin(sane(x) ? x : 0.f, sane(y) ? y : 0.f, sane(w) ? w : 0.f, sane(h) ? h : 0.f); }

int texture(const char* path) {
    if (!path || !*path) return -1;
    if (path[0] == '\\' || path[0] == '/' || path[1] == ':') return texture_open(path);
    char whole[kPathMax];
    return snprintf(whole, sizeof whole, "%smods\\%s", kGameDir, path) < static_cast<int>(sizeof whole) ? texture_open(whole) : -1;
}
void texture_free(int) {}
void image(int id, float x, float y, float w, float h, float opacity) {
    if (id < 0 || !sane(x, y, w, h, opacity) || w <= 0.f) return;
    uint16_t pw = 0, ph = 0;
    if (h <= 0.f && (!ui::image_size(id, &pw, &ph) || !pw || !ph)) return;
    ::drawImage(id, x, y, w, h > 0.f ? h : w * wide_by_high() * static_cast<float>(ph) / static_cast<float>(pw), opacity);
}
void image_ex(int id, float x, float y, float w, float h, float opacity, float) { image(id, x, y, w, h, opacity); }

void overlay_size(int* w, int* h) {
    const ui::ScreenSize s = ui::screen_size();
    if (w) *w = s.w ? s.w : 1920;
    if (h) *h = s.h ? s.h : 1080;
}
void* overlay_window() { return nullptr; }

void block_input(uint32_t what) {
    ::blockGameInput(what);
}
void block_key(int) {}
int key_down(int vk) { return vk > 0 && vk < 256 && host_key(static_cast<uint32_t>(vk)) & 0x8000 ? 1 : 0; }
void block_pad(uint32_t buttons) { hide_pad(buttons); }
int pad_kind() { return 2; }

constexpr int kMenus = 16;
constexpr uint32_t kNoCover = 1, kCamera = 2, kComeBackMs = 400;
enum { kClosed, kActive, kWaiting };
struct Menu { char name[64], notice[160]; uint32_t flags; };
Menu g_menus[kMenus];
int g_open[kMenus], g_count, g_opened;
uint32_t g_back_at;
bool g_coming_back;

Menu* menu_of(int id) { return id > 0 && id <= g_count ? &g_menus[id - 1] : nullptr; }
int top() { return g_opened ? g_open[g_opened - 1] : 0; }
bool take_out(int id) {
    for (int i = 0; i < g_opened; i++) {
        if (g_open[i] != id) continue;
        memmove(&g_open[i], &g_open[i + 1], static_cast<size_t>(--g_opened - i) * sizeof g_open[0]);
        return true;
    }
    return false;
}
int menu_register(const char* name, uint32_t flags) {
    if (!name || !*name || strlen(name) >= sizeof g_menus[0].name) return 0;
    int i = 0;
    while (i < g_count && strcmp(g_menus[i].name, name)) i++;
    if (i == kMenus) return 0;
    if (i == g_count) strcpy(g_menus[g_count++].name, name);
    g_menus[i].flags = flags;
    return i + 1;
}
int menu_open(int id) {
    const Menu* const m = menu_of(id);
    if (!m) return 0;
    Menu* const front = menu_of(top());
    if (front && top() != id) {
        const Menu* against = front->flags & kNoCover ? front : nullptr;
        for (int i = 0; i < g_opened && !against && m->flags & kCamera; i++)
            if (g_open[i] != id && menu_of(g_open[i])->flags & kCamera) against = menu_of(g_open[i]);
        if (against) return snprintf(front->notice, sizeof front->notice, "Close %s first to open %s", against->name, m->name), 0;
    }
    take_out(id);
    g_open[g_opened++] = id;
    g_coming_back = false;
    return 1;
}
void menu_close(int id) {
    Menu* const m = menu_of(id);
    if (!m) return;
    const bool was_front = top() == id;
    m->notice[0] = 0;
    if (take_out(id) && was_front && g_opened) g_coming_back = true, g_back_at = clock_ms() + kComeBackMs;
}
int menu_state(int id) {
    if (g_coming_back && static_cast<int32_t>(clock_ms() - g_back_at) >= 0) g_coming_back = false;
    if (menu_of(id) && top() == id) return g_coming_back ? kWaiting : kActive;
    for (int i = 0; i < g_opened; i++)
        if (g_open[i] == id) return kWaiting;
    return kClosed;
}
int screen_owner(char* name, int size) {
    const Menu* const m = menu_of(top());
    give_text(m ? m->name : "", name, size);
    return top();
}
int menu_notice(int id, char* out, int size) {
    Menu* const m = menu_of(id);
    const bool some = m && m->notice[0];
    give_text(some ? m->notice : "", out, size);
    if (some) m->notice[0] = 0;
    return some;
}

constexpr uint8_t kDefaults[] = {0x71, 0x72, 0x73, 0x77, 0x78, 0x7A, 0x74, 0x22, 0x23};
constexpr int kDefaultCount = sizeof kDefaults;
int layer() { return 0; }
const char* layer_name() { return "VIModLoader"; }
int default_key(int which) { return which >= 0 && which < kDefaultCount ? kDefaults[which] : 0; }
int default_key_on(int, int which) { return default_key(which); }
int layer_uses(int, char* who, int size) { return give_text("", who, size), 0; }
int layer_uses_on(int, int, char* who, int size) { return layer_uses(0, who, size); }
int default_owner(int vk) {
    for (int i = 0; i < kDefaultCount; i++)
        if (kDefaults[i] == vk) return i;
    return -1;
}

const Row kRows[] = {
    VP_ROW_AS("uiVersion", version), VP_ROW_AS("uiVersionString", version_text), VP_ROW_AS("uiFrame", frame), VP_ROW_AS("uiDrawRect", rect), VP_ROW_AS("uiDrawText", text),
    VP_ROW_AS("uiDrawRoundRect", round_rect), VP_ROW_AS("uiDrawRoundRectOutline", round_outline), VP_ROW_AS("uiDrawGradient", gradient), VP_ROW_AS("uiDrawCircle", circle),
    VP_ROW_AS("uiDrawLine", segment), VP_ROW_AS("uiDrawPolygon", polygon), VP_ROW_AS("uiDrawShadow", shadow), VP_ROW_AS("uiDrawTextEx", text_ex),
    VP_ROW_AS("uiDrawTextOutline", text_outline), VP_ROW_AS("uiPushTransform", no_turn), VP_ROW_AS("uiPopTransform", no_turn_end), VP_ROW_AS("uiPushClip", clip),
    VP_ROW_AS("uiPopClip", ui::clip_end), VP_ROW_AS("uiCreateTexture", texture), VP_ROW_AS("uiFreeTexture", texture_free), VP_ROW_AS("uiDrawImage", image),
    VP_ROW_AS("uiDrawImageEx", image_ex), VP_ROW_AS("uiMeasureText", text_width), VP_ROW_AS("uiLoadFont", load_font), VP_ROW_AS("uiGetOverlaySize", overlay_size),
    VP_ROW_AS("uiOverlayWindow", overlay_window), VP_ROW_AS("uiBlockGameInput", block_input), VP_ROW_AS("uiBlockGameKey", block_key), VP_ROW_AS("uiKeyDown", key_down),
    VP_ROW_AS("uiBlockGamePad", block_pad), VP_ROW_MS("uiGetPadState", pad_state), VP_ROW_AS("uiGetPadKind", pad_kind), VP_ROW_AS("uiMenuRegister", menu_register),
    VP_ROW_AS("uiMenuOpen", menu_open), VP_ROW_AS("uiMenuClose", menu_close), VP_ROW_AS("uiMenuState", menu_state), VP_ROW_AS("uiScreenOwner", screen_owner),
    VP_ROW_AS("uiMenuNotice", menu_notice), VP_ROW_AS("uiLayer", layer), VP_ROW_AS("uiLayerName", layer_name), VP_ROW_AS("uiDefaultKey", default_key),
    VP_ROW_AS("uiDefaultKeyOn", default_key_on), VP_ROW_AS("uiLayerUsesKey", layer_uses), VP_ROW_AS("uiLayerUsesKeyOn", layer_uses_on), VP_ROW_AS("uiDefaultKeyOwner", default_owner),
};
const Table kTable = table_of(kRows);

}

const Table* uikit_table() { return &kTable; }

}
}
