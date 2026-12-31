#include "flat.h"

#include <string.h>

#include "font.h"
#include "more_letters.h"

namespace vp {
namespace ui {
namespace {

constexpr int kWorth = 60;
constexpr float kMostArea = 0.5f;
constexpr float kBackdrop = 0.3f;
constexpr float kNear = 0.02f;
constexpr int kEvery = 4;
constexpr int kRestAfter = 30;

void* (*g_take)(size_t);
void (*g_give)(void*);
uint32_t* g_px;
size_t g_room;
int g_id = -1, g_wait, g_unused;
uint64_t g_sum;
bool g_put;

float down_to(float v) { const float whole = static_cast<float>(static_cast<int>(v)); return whole > v ? whole - 1.f : whole; }
float up_to(float v) { return -down_to(-v); }
float size_of(float v) { return v < 0.f ? -v : v; }
float sine(float v) {
    constexpr float kPi = 3.14159265f;
    v -= down_to(v / (2.f * kPi) + 0.5f) * 2.f * kPi;
    if (v > kPi * 0.5f) v = kPi - v;
    if (v < -kPi * 0.5f) v = -kPi - v;
    const float q = v * v;
    return v * (1.f + q * (-1.f / 6 + q * (1.f / 120 + q * (-1.f / 5040 + q / 362880))));
}
float cosine(float v) { return sine(v + 1.57079633f); }
float least(float a, float b) { return a < b ? a : b; }
float most(float a, float b) { return a > b ? a : b; }
float area(const Box& b) { return most(b.x1 - b.x0, 0.f) * most(b.y1 - b.y0, 0.f); }
Box join(const Box& a, const Box& b) { return {least(a.x0, b.x0), least(a.y0, b.y0), most(a.x1, b.x1), most(a.y1, b.y1)}; }
Box meet(const Box& a, const Box& b) { return {most(a.x0, b.x0), most(a.y0, b.y0), least(a.x1, b.x1), least(a.y1, b.y1)}; }

constexpr float kAspect = static_cast<float>(kFlatW) / static_cast<float>(kFlatH);

Box box_of(const Elem& e) {
    Box b = {e.x, e.y, e.x + e.w, e.y + e.h};
    if (e.kind == Kind::Text) {
        const float w = font_width(e.text, e.scale, kAspect), pad = font_px(e.scale, kAspect) * 8.f, h = e.scale * kLinePerScale;
        const float x = e.centre ? e.x - w * 0.5f : e.x;
        b = {x - pad, e.y - h, x + w + pad, e.y + 2.f * h};
    } else if (e.turn != 0.f) {
        const float c = size_of(cosine(e.turn)), s = size_of(sine(e.turn));
        const float cx = e.x + e.w * 0.5f, cy = e.y + e.h * 0.5f, ex = (e.w * c + e.h * s) * 0.5f, ey = (e.w * s + e.h * c) * 0.5f;
        b = {cx - ex, cy - ey, cx + ex, cy + ey};
    }
    if (e.cut) b = meet(b, e.clip);
    return meet(b, {0.f, 0.f, 1.f, 1.f});
}
bool fits(const Elem& e, const Box& b) { return e.kind == Kind::Text || (e.kind == Kind::Rect && area(b) < kBackdrop); }

struct Paper {
    uint32_t* px;
    int w, h;
    int left, top;
};
void ink(uint32_t* at, const Rgba& c, uint32_t alpha) {
    if (!alpha) return;
    const uint32_t old = *at, keep = 255 - alpha;
    const auto mix = [&](uint32_t mine, int shift) { return (mine * alpha + (old >> shift & 255) * keep + 127) / 255; };
    *at = mix(255, 24) << 24 | mix(c.r, 16) << 16 | mix(c.g, 8) << 8 | mix(c.b, 0);
}
struct Span { int x0, y0, x1, y1; };
Span span_of(const Paper& p, const Box& b) {
    const auto first = [](float v, int side, int from, int size) {
        const int at = static_cast<int>(up_to(v * static_cast<float>(side) - 0.5f)) - from;
        return at < 0 ? 0 : at > size ? size : at;
    };
    return {first(b.x0, kFlatW, p.left, p.w), first(b.y0, kFlatH, p.top, p.h), first(b.x1, kFlatW, p.left, p.w), first(b.y1, kFlatH, p.top, p.h)};
}
float centre(int i, int from, int side) { return (static_cast<float>(i + from) + 0.5f) / static_cast<float>(side); }

void paint_rect(const Paper& p, const Elem& e) {
    const Span s = span_of(p, box_of(e));
    const float c = cosine(e.turn), q = sine(e.turn), cx = e.x + e.w * 0.5f, cy = e.y + e.h * 0.5f, hw = size_of(e.w) * 0.5f, hh = size_of(e.h) * 0.5f;
    for (int y = s.y0; y < s.y1; y++) {
        const float dy = centre(y, p.top, kFlatH) - cy;
        for (int x = s.x0; x < s.x1; x++) {
            if (e.turn != 0.f) {
                const float dx = centre(x, p.left, kFlatW) - cx;
                if (size_of(dx * c - dy * q) >= hw || size_of(dx * q + dy * c) >= hh) continue;
            }
            ink(p.px + static_cast<size_t>(y) * static_cast<size_t>(p.w) + x, e.colour, e.colour.a);
        }
    }
}
void paint_letter(const Paper& p, const Elem& e, int glyph, const Glyph& g, float at) {
    Box b = {at + g.x, e.y + g.y, at + g.x + g.w, e.y + g.y + g.h};
    const Box whole = b;
    if (e.cut) b = meet(b, e.clip);
    const Span s = span_of(p, b);
    int cols, rows;
    font_cell(glyph, &cols, &rows);
    const auto inside = [](int v, int n) { return v < 0 ? 0 : v < n ? v : n - 1; };
    const auto dot = [&](int x, int y) { return static_cast<float>(font_alpha(glyph, inside(x, cols), inside(y, rows))); };
    for (int y = s.y0; y < s.y1; y++) {
        const float v = (centre(y, p.top, kFlatH) - whole.y0) / g.h * static_cast<float>(rows) - 0.5f, fy = down_to(v);
        for (int x = s.x0; x < s.x1; x++) {
            const float u = (centre(x, p.left, kFlatW) - whole.x0) / g.w * static_cast<float>(cols) - 0.5f, fx = down_to(u);
            const int iu = static_cast<int>(fx), iv = static_cast<int>(fy);
            const float a = u - fx, d = v - fy;
            const float seen = (dot(iu, iv) * (1 - a) + dot(iu + 1, iv) * a) * (1 - d) + (dot(iu, iv + 1) * (1 - a) + dot(iu + 1, iv + 1) * a) * d;
            ink(p.px + static_cast<size_t>(y) * static_cast<size_t>(p.w) + x, e.colour, static_cast<uint32_t>(seen * static_cast<float>(e.colour.a) / 255.f + 0.5f));
        }
    }
}
void paint_text(const Paper& p, const Elem& e, float aspect) {
    float x = e.centre ? e.x - font_width(e.text, e.scale, aspect) * 0.5f : e.x;
    const char* s = e.text;
    for (int g = font_next(&s); g >= 0; g = font_next(&s)) {
        Glyph q;
        const float advance = font_place(g, e.scale, aspect, &q);
        if (font_drawn(g)) paint_letter(p, e, g, q, x);
        x += advance;
    }
}

uint64_t sum_of(const Elem* const* e, const FlatRun& run) {
    uint64_t h = 14695981039346656037ull ^ more_letters_changes();
    static_assert(sizeof(Elem) % 4 == 0, "se suma de cuatro en cuatro");
    for (size_t i = run.from; i < run.from + run.count; i++) {
        Elem one = *e[i];
        one.seq = 0;
        uint32_t words[sizeof(Elem) / 4];
        memcpy(words, &one, sizeof one);
        for (const uint32_t w : words) h = (h ^ w) * 1099511628211ull, h ^= h >> 29;
    }
    return h;
}
bool room_for(size_t pixels) {
    if (pixels <= g_room) return true;
    if (!g_take) return false;
    if (g_px) g_give(g_px);
    g_px = static_cast<uint32_t*>(g_take(pixels * sizeof *g_px));
    g_room = g_px ? pixels : 0;
    return g_px != nullptr;
}

}

void flat_memory(void* (*take)(size_t), void (*give)(void*)) { g_take = take, g_give = give; }

bool flat_find(const Elem* const* e, const int* cost, size_t n, FlatRun* out) {
    int best = kWorth, saved = 0;
    FlatRun run = {0, 0, {}};
    bool found = false;
    const auto close = [&] {
        if (run.count && saved > best) best = saved, *out = run, found = true;
        run.count = 0, saved = 0;
    };
    for (size_t i = 0; i < n; i++) {
        const Box b = box_of(*e[i]);
        if (!fits(*e[i], b)) { close(); continue; }
        if (area(b) <= 0.f) { if (run.count) run.count++; continue; }
        const Box all = run.count ? join(run.box, b) : b;
        if (area(all) > kMostArea) close();
        run.box = run.count ? all : b;
        if (!run.count) run.from = i;
        run.count = i + 1 - run.from, saved += cost[i];
    }
    close();
    if (!found) return false;
    const auto down = [](float v, int side) { return down_to(v * static_cast<float>(side) + kNear) / static_cast<float>(side); };
    const auto up = [](float v, int side) { return up_to(v * static_cast<float>(side) - kNear) / static_cast<float>(side); };
    out->box = {down(out->box.x0, kFlatW), down(out->box.y0, kFlatH), up(out->box.x1, kFlatW), up(out->box.y1, kFlatH)};
    return true;
}

void flat_raster(const Elem* const* e, const FlatRun& run, ScreenSize size, uint32_t* px, int w, int h) {
    memset(px, 0, static_cast<size_t>(w) * static_cast<size_t>(h) * sizeof *px);
    const Paper p = {px, w, h, static_cast<int>(run.box.x0 * kFlatW + 0.5f), static_cast<int>(run.box.y0 * kFlatH + 0.5f)};
    const float aspect = static_cast<float>(size.w) / static_cast<float>(size.h);
    for (size_t i = run.from; i < run.from + run.count; i++) {
        if (e[i]->kind == Kind::Text) paint_text(p, *e[i], aspect);
        else paint_rect(p, *e[i]);
    }
}

bool flat_update(const Elem* const* e, const FlatRun& run, ScreenSize size) {
    g_unused = 0;
    if (g_id < 0) {
        if (!g_take || (g_id = surface_open()) < 0) return false;
        surface_inline(g_id);
        g_put = false, g_wait = 0;
    }
    const uint64_t sum = sum_of(e, run);
    if (g_wait > 0) g_wait--;
    if ((!g_put || sum != g_sum) && !g_wait && !surface_pending(g_id)) {
        const int w = static_cast<int>((run.box.x1 - run.box.x0) * kFlatW + 0.5f), h = static_cast<int>((run.box.y1 - run.box.y0) * kFlatH + 0.5f);
        if (w > 0 && h > 0 && room_for(static_cast<size_t>(w) * static_cast<size_t>(h))) {
            flat_raster(e, run, size, g_px, w, h);
            if (surface_put(g_id, g_px, w, h, w, nullptr)) {
                surface_place(g_id, run.box.x0, run.box.y0, run.box.x1 - run.box.x0, run.box.y1 - run.box.y0, 1.f);
                g_put = true, g_sum = sum;
            }
        }
        g_wait = kEvery;
    }
    return surface_seen(g_id);
}
void flat_draw(SurfaceDraw draw) { if (g_id >= 0) surface_draw(g_id, draw); }

void flat_rest() {
    if (g_id < 0 || ++g_unused < kRestAfter) return;
    surface_close(g_id);
    if (g_px) g_give(g_px);
    g_px = nullptr, g_room = 0, g_id = -1, g_put = false;
}

void flat_reset() {
    g_unused = kRestAfter;
    flat_rest();
    g_unused = g_wait = 0, g_take = nullptr, g_give = nullptr;
}

}
}
