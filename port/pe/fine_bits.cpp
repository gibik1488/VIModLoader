#include "fine_bits.h"

#include <stdlib.h>
#include <string.h>

#include "host_api.h"

namespace vp {
namespace pe {
namespace {

constexpr int kSome = 48;
constexpr float kFullScreen = 3000.f;
struct Pair { Bits low, fine; uint64_t seen, used; int busy; };
Pair g_pairs[kSome];
int g_total;
uint64_t g_turn;

bool alike(const Bits& a, const Bits& b) { return a.w == b.w && a.h == b.h; }
Pair* find(const Bits& low) {
    for (Pair& p : g_pairs) if (p.fine.px && p.low.px == low.px && p.low.stride == low.stride && alike(p.low, low)) return &p;
    return nullptr;
}
void drop(Pair* p) { g_total -= p->low.w * p->low.h, free(p->fine.px), *p = {}; }
Pair* room_for(int n) {
    for (;;) {
        Pair *empty = nullptr, *old = nullptr;
        for (Pair& p : g_pairs) {
            if (!p.fine.px) empty = &p;
            else if (!p.busy && (!old || p.used < old->used)) old = &p;
        }
        if (empty && g_total + n <= kFineTotal) return empty;
        if (!old) return nullptr;
        drop(old);
    }
}

uint64_t mark_of(const Bits& b, bool* empty) {
    constexpr uint64_t kPrime = 1099511628211ull;
    uint64_t a = 14695981039346656037ull, any = 0;
    for (int y = 0; y < b.h; y++) {
        const uint32_t* const row = b.px + static_cast<int64_t>(y) * b.stride;
        int x = 0;
        for (uint64_t two; x + 2 <= b.w; x += 2) memcpy(&two, row + x, sizeof two), any |= two, a = (a ^ two) * kPrime, a ^= a >> 29;
        if (x < b.w) any |= row[x], a = (a ^ row[x]) * kPrime;
    }
    return *empty = !any, a;
}
void copy_up(const Bits& low, const Bits& fine) {
    for (int y = 0; y < fine.h; y++) {
        const uint32_t* const from = low.px + static_cast<int64_t>(y / kFine) * low.stride;
        uint32_t* const to = fine.px + static_cast<int64_t>(y) * fine.stride;
        for (int x = 0; x < fine.w; x++) to[x] = from[x / kFine];
    }
}

bool close_enough(const Bits& low, const Bits& fine) {
    constexpr int kBox = 16, kFar = 24;
    for (int y = 0; y < low.h; y += kBox)
        for (int x = 0; x < low.w; x += kBox) {
            const int w = low.w - x < kBox ? low.w - x : kBox, h = low.h - y < kBox ? low.h - y : kBox;
            int off[4] = {};
            for (int v = 0; v < h; v++) {
                const uint32_t* const a = low.px + static_cast<int64_t>(y + v) * low.stride + x;
                for (int u = 0; u < w; u++) for (int c = 0; c < 4; c++) off[c] += static_cast<int>(a[u] >> (8 * c) & 255) * kFine * kFine;
            }
            for (int v = 0; v < h * kFine; v++) {
                const uint32_t* const b = fine.px + static_cast<int64_t>(y * kFine + v) * fine.stride + x * kFine;
                for (int u = 0; u < w * kFine; u++) for (int c = 0; c < 4; c++) off[c] -= static_cast<int>(b[u] >> (8 * c) & 255);
            }
            const int most = kFar * kFine * kFine * (w * h > kBox * kBox / 2 ? w * h : kBox * kBox / 2);
            for (const int o : off) if (o > most || -o > most) return false;
        }
    return true;
}

}

bool fine_open(const Bits& low, Bits* out) {
    float w = 0, h = 0;
    host_screen(&w, &h);
    if (!low.px || low.w <= 0 || low.h <= 0 || w >= kFullScreen || static_cast<int64_t>(low.w) * low.h > kFineMost) return false;
    bool empty;
    const uint64_t now = mark_of(low, &empty);
    Pair* p = find(low);
    if (!p) {
        const int n = low.w * low.h;
        if (!(p = room_for(n))) return false;
        uint32_t* const px = static_cast<uint32_t*>(calloc(static_cast<size_t>(n) * kFine * kFine, sizeof(uint32_t)));
        if (!px) return false;
        g_total += n, *p = {low, {px, low.w * kFine, low.h * kFine, low.w * kFine}, now, 0, 0};
        if (!empty) copy_up(low, p->fine);
    } else if (now != p->seen) {
        if (empty) memset(p->fine.px, 0, static_cast<size_t>(p->fine.h) * static_cast<size_t>(p->fine.stride) * sizeof(uint32_t));
        else if (!close_enough(low, p->fine)) copy_up(low, p->fine);
        p->seen = now;
    }
    p->busy++, p->used = ++g_turn;
    return *out = p->fine, true;
}

void fine_close(const Bits& low) {
    Pair* const p = find(low);
    if (!p) return;
    bool empty;
    p->seen = mark_of(low, &empty);
    if (p->busy) p->busy--;
}

bool fine_same(const Bits& low, Bits* out) {
    Pair* found = nullptr;
    bool any = false, empty;
    for (const Pair& p : g_pairs) any = any || (p.fine.px && alike(p.low, low));
    if (!any) return false;
    const uint64_t now = mark_of(low, &empty);
    if (empty) return false;
    for (Pair& p : g_pairs)
        if (p.fine.px && alike(p.low, low) && p.seen == now && (!found || p.used > found->used)) found = &p;
    if (!found) {
        for (Pair& p : g_pairs)
            if (p.fine.px && alike(p.low, low) && (!found || p.used > found->used)) found = &p;
        if (!close_enough(low, found->fine)) return false;
    }
    found->busy++, found->used = ++g_turn;
    return *out = found->fine, true;
}

void fine_release(const Bits& fine) {
    for (Pair& p : g_pairs)
        if (fine.px && p.fine.px == fine.px && p.busy) p.busy--;
}

void fine_reset() {
    for (Pair& p : g_pairs) if (p.fine.px) drop(&p);
}

}
}
