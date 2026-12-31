#include "sharp_letters.h"

#include <string.h>

#include "../../port/rt/letters.h"
#include "bc3.h"
#include "host_font.h"
#include "texobj.h"

namespace vp {
namespace ui {
namespace {

constexpr float kScreenTall = 2160.f;
constexpr float kPlainEnough = 32.f;
constexpr float kStretch = 1.1f;
constexpr int kSizes[] = {40, 56, 80, 112, 160}, kLevels = sizeof kSizes / sizeof *kSizes;
constexpr int kEdge = 1, kShelves = 64;
constexpr int kRetry = 300;
constexpr uint8_t kFormatBc3 = 77;

enum State : uint8_t { kNew, kNobody, kReady };
struct Letter { State state; int16_t left, top; uint16_t x, y, w, h; };
struct Shelf { int y, h, used; };

SharpDraw g_draw;
SpriteTex g_tex;
uint8_t* g_pixels;
Letter g_letters[kLevels][VP_FONT_GLYPHS];
Shelf g_shelves[kShelves];
int g_shelf_count, g_budget, g_age, g_wait;
bool g_wanted, g_full;

int whole(int v) { return (v + 3) / 4 * 4; }

bool find_pixels(TexLookup lookup) {
    const uint64_t obj = lookup && sprite_tex_set(g_tex) ? lookup(g_tex.dict, g_tex.tex) : 0;
    const bool good = obj && tex_field<uint16_t>(obj, kTexWidth) == kSharpSide && tex_field<uint16_t>(obj, kTexHeight) == kSharpSide && tex_field<uint8_t>(obj, kTexFormat) == kFormatBc3;
    g_pixels = good ? reinterpret_cast<uint8_t*>(tex_field<uint64_t>(obj, kTexPixels)) : nullptr;
    return g_pixels != nullptr;
}

void start_again() {
    memset(g_letters, 0, sizeof g_letters);
    g_shelf_count = 0, g_age = 0, g_full = false;
}

bool take_room(int w, int h, int* x, int* y) {
    int below = 0;
    for (int i = 0; i < g_shelf_count; i++) {
        Shelf& s = g_shelves[i];
        below = s.y + s.h;
        if (h > s.h || s.h > h + h / 4 + 4 || s.used + w > kSharpSide) continue;
        *x = s.used, *y = s.y, s.used += w;
        return true;
    }
    if (g_shelf_count == kShelves || below + h > kSharpSide || w > kSharpSide) return false;
    g_shelves[g_shelf_count++] = {below, h, w};
    *x = 0, *y = below;
    return true;
}

void store(const SharpInk& ink, const Letter& to, uint32_t code) {
    const auto point = [&](int x, int y) -> uint8_t {
        x -= kEdge, y -= kEdge;
        return x >= 0 && y >= 0 && x < ink.w && y < ink.h ? ink.cover[y * ink.w + x] : 0;
    };
    for (int y = 0; y < to.h; y += 4)
        for (int x = 0; x < to.w; x += 4) {
            uint8_t alpha[16];
            for (int i = 0; i < 16; i++) alpha[i] = point(x + i % 4, y + i / 4);
            uint8_t* const block = g_pixels + block16_offset(static_cast<uint32_t>(to.x + x) / 4, static_cast<uint32_t>(to.y + y) / 4, kSharpSide);
            bc3_block(alpha, block);
            if (!x && !y) memcpy(block + kSharpCodeAt, &code, sizeof code);
            tex_line(block);
        }
    tex_fence();
}

void draw_letter(Letter* l, uint32_t code, int em) {
    SharpInk ink = {};
    g_budget--;
    if (!g_draw(code, em, &ink) || !ink.cover || ink.w <= 0 || ink.h <= 0) {
        l->state = kNobody;
        return;
    }
    const int w = whole(ink.w + 2 * kEdge), h = whole(ink.h + 2 * kEdge);
    int x = 0, y = 0;
    if (!take_room(w, h, &x, &y)) {
        g_full = true;
        return;
    }
    const auto u = [](int v) { return static_cast<uint16_t>(v); };
    *l = {kReady, static_cast<int16_t>(ink.x - kEdge), static_cast<int16_t>(ink.y - kEdge), u(x), u(y), u(w), u(h)};
    store(ink, *l, code);
}

}

void sharp_letters_install(SharpDraw draw, SpriteTex tex) { g_draw = draw, g_tex = tex; }
SpriteTex sharp_letters_texture() { return g_tex; }

void sharp_letters_sync(TexLookup lookup) {
    g_budget = kSharpPerDraw;
    if (!g_draw || !g_wanted) return;
    if (g_wait > 0) { g_wait--; return; }
    uint8_t* const before = g_pixels;
    if (!find_pixels(lookup)) { g_wait = kRetry; return; }
    if (before != g_pixels || (g_full && g_age >= kSharpRest)) start_again();
    g_age++;
}

bool sharp_letter(int glyph, float scale, float aspect, Glyph* out) {
    if (!g_draw || glyph <= 0 || glyph >= VP_FONT_GLYPHS) return false;
    const float tall = scale * kLinePerScale / VP_FONT_LINE * VP_FONT_EM, need = tall * kScreenTall;
    if (!(need > kPlainEnough)) return false;
    g_wanted = true;
    if (!g_pixels) return false;
    int level = 0;
    while (level < kLevels - 1 && static_cast<float>(kSizes[level]) * kStretch < need) level++;
    Letter* const l = &g_letters[level][glyph];
    if (l->state == kNew && g_budget > 0 && !g_full) draw_letter(l, vp_font_code[glyph], kSizes[level]);
    if (l->state != kReady) return false;
    constexpr float kIn = 0.5f, kSide = kSharpSide;
    const float py = tall / static_cast<float>(kSizes[level]), px = py / aspect;
    const float w = static_cast<float>(l->w) - 2 * kIn, h = static_cast<float>(l->h) - 2 * kIn;
    out->x = (static_cast<float>(l->left) + kIn) * px, out->w = w * px;
    out->y = font_rise(scale) + scale * kLinePerScale * VP_LETTER_BASE / VP_FONT_LINE + (static_cast<float>(l->top) + kIn) * py, out->h = h * py;
    out->u0 = (static_cast<float>(l->x) + kIn) / kSide, out->v0 = (static_cast<float>(l->y) + kIn) / kSide;
    out->u1 = out->u0 + w / kSide, out->v1 = out->v0 + h / kSide;
    return true;
}

void sharp_letters_reset() {
    start_again();
    g_draw = nullptr, g_tex = {}, g_pixels = nullptr, g_wanted = false, g_wait = 0, g_budget = 0;
}

}
}
