#include "strips.h"

#include <string.h>

#include "bc3.h"
#include "font.h"
#include "host_font.h"
#include "more_letters.h"
#include "texobj.h"

namespace vp {
namespace ui {
namespace {

constexpr int kSide = VP_FONT_ATLAS, kCellH = VP_FONT_LINE, kPad = VP_FONT_PAD;
constexpr int kTop = VP_FONT_ROWS * VP_FONT_CELL_H + 4;
constexpr int kStripH = 32, kStripW = 256;
constexpr int kRows = 4;
constexpr int kLineW = kStripW * kCellH / kStripH;
constexpr int kRampTop = kTop + kRows * kStripH, kRampSide = 8, kRampStep = 16;
static_assert(kRampTop + kRampSide <= kSide, "no cabe debajo de las letras");
constexpr int kMostGlyphs = 48;
constexpr uint64_t kRestDraws = 3;

struct Slot {
    uint16_t glyphs[kMostGlyphs];
    int count;
    int x, row, room;
    uint64_t used;
};
Slot g_slots[kStripMax];
uint64_t g_uploads, g_draw;
uint32_t g_more;
StripStats g_stats;
uint8_t g_line[kCellH][kLineW];

uint8_t* place_of(int px, int py) { return font_pixels() + block16_offset(static_cast<uint32_t>(px / 4), static_cast<uint32_t>(py / 4), kSide); }
void publish(int px, int py, int w, int h) {
    for (int y = 0; y < h; y += 4)
        for (int x = 0; x < w; x += 4) tex_line(place_of(px + x, py + y));
    tex_fence();
}
void put_block(int px, int py, const uint8_t alpha[16]) { bc3_block(alpha, place_of(px, py)); }

void compose(const Slot& s) {
    memset(g_line, 0, sizeof g_line);
    int pen = 0;
    for (int i = 0; i < s.count; i++) {
        const int g = s.glyphs[i], x = (pen + 32) / 64;
        int cols, rows;
        font_cell(g, &cols, &rows);
        for (int gy = 0; gy < rows && font_drawn(g); gy++)
            for (int gx = 0; gx < cols && x + gx < kLineW; gx++) {
                const uint8_t a = font_alpha(g, gx, gy);
                uint8_t& to = g_line[gy + VP_FONT_TOP][x + gx];
                if (a > to) to = a;
            }
        pen += font_advance(g);
    }
    const auto at = [](int px, int py) {
        int sum = 0;
        for (int j = 0; j < 3; j++)
            for (int i = 0; i < 3; i++) if ((px * 3 + i) / 2 < kLineW) sum += g_line[(py * 3 + j) / 2][(px * 3 + i) / 2];
        return static_cast<uint8_t>(sum / 9);
    };
    for (int by = 0; by < kStripH; by += 4)
        for (int bx = 0; bx < s.room; bx += 4) {
            uint8_t alpha[16];
            for (int i = 0; i < 16; i++) alpha[i] = at(bx + i % 4, by + i / 4);
            put_block(s.x + bx, kTop + s.row * kStripH + by, alpha);
        }
    publish(s.x, kTop + s.row * kStripH, s.room, kStripH);
    g_stats.made++;
}

bool resting(const Slot& s) { return s.count == 0 || s.used + kRestDraws < g_draw; }

bool find_gap(int room, bool drop, int* row, int* x) {
    const auto open = [&](int r, int from) {
        if (from + room > kSide) return false;
        for (const Slot& s : g_slots)
            if (s.count && s.row == r && s.x < from + room && from < s.x + s.room && !(drop && resting(s))) return false;
        return true;
    };
    for (*row = 0; *row < kRows; ++*row) {
        if (open(*row, *x = 0)) return true;
        for (const Slot& s : g_slots)
            if (s.count && s.row == *row && open(*row, *x = s.x + s.room)) return true;
    }
    return false;
}

Slot* place(int room) {
    int row, x;
    if (!find_gap(room, false, &row, &x) && !find_gap(room, true, &row, &x)) return nullptr;
    for (Slot& s : g_slots)
        if (s.count && s.row == row && s.x < x + room && x < s.x + s.room) s.count = 0;
    Slot* oldest = nullptr;
    for (Slot& s : g_slots) {
        if (!resting(s)) continue;
        if (s.count == 0) { oldest = &s; break; }
        if (!oldest || s.used < oldest->used) oldest = &s;
    }
    if (oldest) oldest->x = x, oldest->row = row, oldest->room = room;
    return oldest;
}

int cut(const char** s, uint16_t glyphs[kMostGlyphs], float* width) {
    int n = 0;
    *width = 0.f;
    while (n < kMostGlyphs) {
        const char* after = *s;
        const int g = font_next(&after);
        const float advance = g < 0 ? 0.f : static_cast<float>(font_advance(g)) / 64.f;
        if (g < 0 || *width + advance + 2 * kPad + 2 > kLineW) break;
        glyphs[n++] = static_cast<uint16_t>(g);
        *width += advance;
        *s = after;
    }
    return n;
}

void draw_ramps() {
    for (int kind = 0; kind < 4; kind++)
        for (int b = 0; b < 4; b++) {
            uint8_t alpha[16];
            for (int i = 0; i < 16; i++) {
                const int x = b % 2 * 4 + i % 4, y = b / 2 * 4 + i / 4, along = kind < 2 ? x : y;
                alpha[i] = static_cast<uint8_t>((kind % 2 ? kRampSide - 1 - along : along) * 255 / (kRampSide - 1));
            }
            put_block(kind * kRampStep + b % 2 * 4, kRampTop + b / 2 * 4, alpha);
        }
    publish(0, kRampTop, 4 * kRampStep, 8);
}

}

void strips_sync() {
    g_draw++;
    if (g_more != more_letters_changes()) {
        g_more = more_letters_changes();
        for (Slot& s : g_slots) for (int i = 0; i < s.count; i++) if (font_is_more(s.glyphs[i])) { s.count = 0; break; }
    }
    if (!font_ready() || g_uploads == font_stats().uploads) return;
    g_uploads = font_stats().uploads;
    memset(g_slots, 0, sizeof g_slots);
    draw_ramps();
}

bool strip_take(const char** s, Strip* out) {
    uint16_t glyphs[kMostGlyphs];
    float width;
    const char* after = *s;
    const int n = cut(&after, glyphs, &width);
    if (n == 0 || !font_ready()) return false;
    Slot* found = nullptr;
    for (Slot& slot : g_slots)
        if (slot.count == n && !memcmp(slot.glyphs, glyphs, static_cast<size_t>(n) * sizeof *glyphs)) { found = &slot; break; }
    if (!found) {
        const int room = (static_cast<int>((width + 2 * kPad) * kStripH / kCellH) + 7) / 4 * 4;
        found = place(room);
        if (!found) return g_stats.full++, false;
        memcpy(found->glyphs, glyphs, static_cast<size_t>(n) * sizeof *glyphs);
        found->count = n;
        compose(*found);
    }
    found->used = g_draw;
    const float x = static_cast<float>(found->x), y = static_cast<float>(kTop + found->row * kStripH);
    const float drawn = (width + 2 * kPad) * kStripH / kCellH;
    out->width = width;
    out->pad = static_cast<float>(kPad);
    out->edge = 0.5f / kStripH;
    out->uv = {x / kSide, (y + 0.5f) / kSide, (x + drawn) / kSide, (y + kStripH - 0.5f) / kSide};
    *s = after;
    return true;
}

int strips_needed(const char* s) {
    uint16_t glyphs[kMostGlyphs];
    float width;
    int n = 0;
    while (cut(&s, glyphs, &width) > 0) n++;
    return n;
}

UvRect ramp_uv(float from, float to, bool vertical) {
    const bool falls = to < from;
    const auto along = [](float v) { return 0.5f + v * (kRampSide - 1); };
    const float a = along(falls ? 1.f - from : from), b = along(falls ? 1.f - to : to), middle = kRampSide / 2;
    const float x = static_cast<float>(((vertical ? 2 : 0) + (falls ? 1 : 0)) * kRampStep), y = kRampTop;
    if (vertical) return {(x + middle - 1) / kSide, (y + a) / kSide, (x + middle + 1) / kSide, (y + b) / kSide};
    return {(x + a) / kSide, (y + middle - 1) / kSide, (x + b) / kSide, (y + middle + 1) / kSide};
}

StripStats strip_stats() { return g_stats; }

void strips_reset() {
    memset(g_slots, 0, sizeof g_slots);
    memset(&g_stats, 0, sizeof g_stats);
    g_uploads = g_draw = 0, g_more = 0;
}

}
}
