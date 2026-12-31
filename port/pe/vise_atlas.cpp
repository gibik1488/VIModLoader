#include "vise_atlas.h"

#include <math.h>

#include "../../host/ui/font.h"
#include "../rt/host_api.h"

namespace vp {
namespace pe {
namespace {

constexpr int kMost = 256;
constexpr int kPad = 2;
constexpr uint8_t kInk = 128;
constexpr struct { uint32_t from, to; } kRanges[] = {{0x20, 0x17F}, {0x2010, 0x203A}, {0x20AC, 0x20AC}, {0x2122, 0x2122}, {0x2190, 0x2193}};

ViseGlyph g_glyphs[kMost];
ViseFace g_face;
ViseAtlas g_atlas;
bool g_wanted;

void utf8(uint32_t code, char out[4]) {
    if (code < 0x80) out[0] = static_cast<char>(code), out[1] = 0;
    else if (code < 0x800) out[0] = static_cast<char>(0xC0 | code >> 6), out[1] = static_cast<char>(0x80 | (code & 0x3F)), out[2] = 0;
    else out[0] = static_cast<char>(0xE0 | code >> 12), out[1] = static_cast<char>(0x80 | (code >> 6 & 0x3F)), out[2] = static_cast<char>(0x80 | (code & 0x3F)), out[3] = 0;
}
int glyph_of(uint32_t code) {
    char text[4];
    utf8(code, text);
    const char* s = text;
    return ui::font_next(&s);
}
bool inked(int glyph, int y, int w) {
    for (int x = 0; x < w; x++)
        if (ui::font_alpha(glyph, x, y) >= kInk) return true;
    return false;
}
int whole(float v) { return static_cast<int>(lroundf(v)); }

void build() {
    const float scale = 1.f / ui::font_px(1.f, 1.f);
    const int unknown = glyph_of('?');
    uint32_t n = 0;
    for (const auto& r : kRanges)
        for (uint32_t code = r.from; code <= r.to && n < kMost; code++) {
            const int glyph = glyph_of(code);
            if (glyph < 0 || (glyph == unknown && code != '?')) continue;
            ui::Glyph at;
            const float advance = ui::font_place(glyph, scale, 1.f, &at);
            const float side = at.w / (at.u1 - at.u0);
            int w = 0, h = 0;
            ui::font_cell(glyph, &w, &h);
            g_atlas.width = g_atlas.height = static_cast<uint32_t>(whole(side));
            g_glyphs[n++] = {code, static_cast<uint16_t>(whole(at.u0 * side)), static_cast<uint16_t>(whole(at.v0 * side)), static_cast<uint16_t>(w),
                             static_cast<uint16_t>(h), static_cast<int16_t>(whole(at.x)), static_cast<int16_t>(whole(advance))};
        }
    const int capital = glyph_of('H');
    int w = 0, h = 0, top = 0;
    ui::font_cell(capital, &w, &h);
    while (top < h && !inked(capital, top, w)) top++;
    int base = h;
    while (base > top && !inked(capital, base - 1, w)) base--;
    g_face = {"plain", static_cast<uint32_t>(whole(scale / ui::font_scale_of(1.f))), h - 2 * kPad, base - kPad, h - kPad - base, kPad, top, base - top, n, g_glyphs};
    g_atlas.face_count = 1, g_atlas.faces = &g_face;
}

}

const ViseAtlas* vise_atlas() {
    g_wanted = true;
    if (!host_letters(&g_atlas.key, &g_atlas.hash)) return nullptr;
    if (!g_atlas.faces) build();
    return &g_atlas;
}
void vise_atlas_frame() {
    if (g_wanted) host_letters(&g_atlas.key, &g_atlas.hash);
}

}
}
