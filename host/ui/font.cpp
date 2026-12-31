#include "font.h"

#include <string.h>

#include "bc3.h"
#include "host_font.h"
#include "more_letters.h"
#include "texobj.h"

namespace vp {
namespace ui {
namespace {

constexpr uint32_t kBlocksAcross = VP_FONT_ATLAS / 4;
constexpr uint32_t kAlphaBytes = 8;

constexpr uint8_t kFormatBc3 = 77;

constexpr int kUnknown = '?' - ' ';

uint8_t* g_pixels;
FontStats g_stats;

uint8_t* block_at(uint8_t* pixels, uint32_t n) { return pixels + block16_offset(n % kBlocksAcross, n / kBlocksAcross, VP_FONT_ATLAS); }

void upload(uint8_t* pixels) {
    for (uint32_t n = 0; n < VP_FONT_BLOCKS; n++) {
        uint8_t* b = block_at(pixels, n);
        memcpy(b, vp_font_alpha[n], kAlphaBytes);
        memcpy(b + kAlphaBytes, kBc3White, sizeof kBc3White);
    }
    tex_publish(pixels, static_cast<size_t>(VP_FONT_ATLAS) * VP_FONT_ATLAS);
    g_stats.uploads++;
}

bool still_there(uint8_t* pixels) {
    constexpr uint32_t kProbe = 4 * kBlocksAcross;
    for (uint32_t n = kProbe; n < kProbe + 48; n++)
        if (memcmp(block_at(pixels, n), vp_font_alpha[n], kAlphaBytes) != 0) return false;
    return true;
}

bool is_expected(uint64_t obj) {
    return tex_field<uint16_t>(obj, kTexWidth) == VP_FONT_ATLAS && tex_field<uint16_t>(obj, kTexHeight) == VP_FONT_ATLAS &&
           tex_field<uint8_t>(obj, kTexMips) == 1 && tex_field<uint8_t>(obj, kTexFormat) == kFormatBc3 &&
           tex_field<uint64_t>(obj, kTexPixels) != 0;
}

}

bool font_sync(TexLookup lookup, uint64_t dict, uint32_t tex) {
    g_pixels = nullptr;
    const uint64_t obj = lookup(dict, tex);
    if (obj == 0) {
        g_stats.missing++;
        return false;
    }
    if (!is_expected(obj)) {
        g_stats.rejected++;
        return false;
    }
    uint8_t* pixels = reinterpret_cast<uint8_t*>(tex_field<uint64_t>(obj, kTexPixels));
    if (!still_there(pixels)) upload(pixels);
    g_pixels = pixels;
    return true;
}

bool font_ready() { return g_pixels != nullptr; }
uint8_t font_alpha(int glyph, int x, int y) {
    if (font_is_more(glyph)) return more_letters_alpha(glyph - VP_FONT_GLYPHS, x, y);
    x += vp_font_x[glyph], y += vp_font_row[glyph] * VP_FONT_CELL_H;
    return bc3_alpha(vp_font_alpha[static_cast<uint32_t>(y / 4) * kBlocksAcross + static_cast<uint32_t>(x / 4)], x % 4, y % 4);
}

bool font_is_more(int glyph) { return glyph >= VP_FONT_GLYPHS; }
bool font_drawn(int glyph) { return font_is_more(glyph) ? more_letters_drawn(glyph - VP_FONT_GLYPHS) : glyph != 0; }
int font_advance(int glyph) { return font_is_more(glyph) ? more_letters_advance(glyph - VP_FONT_GLYPHS) : vp_font_advance[glyph]; }
void font_cell(int glyph, int* w, int* h) { *w = font_is_more(glyph) ? more_letters_width(glyph - VP_FONT_GLYPHS) : vp_font_w[glyph], *h = VP_FONT_CELL_H; }

int font_glyph_at(float u, float v) {
    const float x = u * VP_FONT_ATLAS + 0.5f, y = v * VP_FONT_ATLAS + 0.5f;
    for (int g = 0; g < VP_FONT_GLYPHS; g++) {
        const float left = vp_font_x[g], top = vp_font_row[g] * VP_FONT_CELL_H;
        if (x >= left && x < left + vp_font_w[g] && y >= top && y < top + VP_FONT_CELL_H) return g;
    }
    return -1;
}
uint8_t* font_pixels() { return g_pixels; }

int font_next(const char** s) {
    const uint8_t* p = reinterpret_cast<const uint8_t*>(*s);
    if (*p == 0) return -1;
    uint32_t code = *p++;
    if (code >= 0xc0) {
        const int extra = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : 1;
        code &= 0x3fu >> extra;
        for (int i = 0; i < extra && (*p & 0xc0) == 0x80; i++, p++) code = code << 6 | (*p & 0x3f);
    }
    *s = reinterpret_cast<const char*>(p);
    if (code >= 0x20 && code < 0x7f) return static_cast<int>(code - 0x20);
    for (int i = 0x7f - 0x20; i < VP_FONT_GLYPHS; i++)
        if (vp_font_code[i] == code) return i;
    const int more = more_letters_find(code);
    return more == kMoreNone ? kUnknown : VP_FONT_GLYPHS + more;
}

float font_px(float scale, float aspect) { return scale * kLinePerScale / VP_FONT_LINE / aspect; }
float font_scale_of(float size) { return size * VP_FONT_LINE / VP_FONT_EM / kLinePerScale; }
float font_rise(float scale) { return scale * kLinePerScale * VP_FONT_TOP / VP_FONT_LINE; }

float font_place(int glyph, float scale, float aspect, Glyph* out) {
    int cols, rows;
    font_cell(glyph, &cols, &rows);
    const bool more = font_is_more(glyph);
    const float px = font_px(scale, aspect), w = static_cast<float>(cols), side = more ? kMoreSide : VP_FONT_ATLAS;
    if (more) more_letters_corner(glyph - VP_FONT_GLYPHS, &out->u0, &out->v0);
    else out->u0 = vp_font_x[glyph] / side, out->v0 = vp_font_row[glyph] * VP_FONT_CELL_H / side;
    out->x = -static_cast<float>(VP_FONT_PAD) * px;
    out->w = w * px;
    out->y = font_rise(scale);
    out->h = scale * kLinePerScale * VP_FONT_CELL_H / VP_FONT_LINE;
    out->u1 = out->u0 + w / side;
    out->v1 = out->v0 + VP_FONT_CELL_H / side;
    return static_cast<float>(font_advance(glyph)) / 64.f * px;
}

float font_width(const char* s, float scale, float aspect) {
    float w = 0.f;
    Glyph unused;
    for (int g = font_next(&s); g >= 0; g = font_next(&s)) w += font_place(g, scale, aspect, &unused);
    return w;
}

FontStats font_stats() { return g_stats; }

void font_reset() {
    g_pixels = nullptr;
    memset(&g_stats, 0, sizeof g_stats);
}

}
}
