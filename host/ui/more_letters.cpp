#include "more_letters.h"

#include <string.h>

#include "../../port/rt/letters.h"
#include "bc3.h"
#include "host_font.h"
#include "texobj.h"

namespace vp {
namespace ui {
namespace {

static_assert(VP_LETTER_CELL == VP_FONT_CELL_H && VP_LETTER_PAD == VP_FONT_PAD && VP_LETTER_PX == VP_FONT_EM, "la misma caja que las de siempre");
constexpr int kCell = VP_LETTER_CELL, kAcross = kMoreSide / kCell, kMost = kAcross * kAcross;
constexpr uint8_t kFormatBc3 = 77;
constexpr int kHalfGap = 0, kWholeGap = 1, kFirst = 2;
constexpr uint32_t kKeys = 2048, kKeysMost = kKeys * 3 / 4;
constexpr uint32_t kWants = 64, kWideLetters = 0x2e80;
constexpr int kTogether = VP_LETTERS_TOGETHER;
constexpr int kTickets = 2;
constexpr int kPatience = 600;

enum State : uint32_t { kFree, kAsked, kMissing, kReady };
struct Key { uint32_t code, state; };
struct Letter { uint16_t advance; uint8_t wide; };
struct Ticket { int id = -1; uint32_t codes[kTogether] = {}; int waited = 0; };

LetterSource g_source;
SpriteTex g_tex;
uint8_t* g_pixels;
bool g_off;
Key g_keys[kKeys];
uint32_t g_key_count;
Letter g_letters[kMost];
int g_count;
uint32_t g_wants[kWants], g_changes;
Ticket g_tickets[kTickets];

Key* key_of(uint32_t code) {
    uint32_t at = code * 2654435761u >> 21;
    static_assert(kKeys == 1u << 11, "los bits de arriba");
    while (__atomic_load_n(&g_keys[at].state, __ATOMIC_ACQUIRE) != kFree && g_keys[at].code != code) at = (at + 1) % kKeys;
    return &g_keys[at];
}
void set_key(uint32_t code, uint32_t state) {
    Key* const k = key_of(code);
    if (k->state == kFree) k->code = code, g_key_count++;
    __atomic_store_n(&k->state, state, __ATOMIC_RELEASE);
}
void want(uint32_t code) {
    for (uint32_t& w : g_wants) if (__atomic_load_n(&w, __ATOMIC_RELAXED) == code) return;
    for (uint32_t& w : g_wants) {
        uint32_t none = 0;
        if (__atomic_compare_exchange_n(&w, &none, code, false, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) return;
    }
}
int gap(uint32_t code) { return code >= kWideLetters ? kWholeGap : kHalfGap; }

uint8_t* block_at(int letter, int x, int y) {
    return g_pixels + block16_offset(static_cast<uint32_t>((letter % kAcross * kCell + x) / 4), static_cast<uint32_t>((letter / kAcross * kCell + y) / 4), kMoreSide);
}
void store(const VpLetter& from) {
    const int at = g_count++;
    for (int y = 0; y < kCell; y += 4)
        for (int x = 0; x < kCell; x += 4) {
            uint8_t alpha[16];
            for (int i = 0; i < 16; i++) alpha[i] = from.cell[(y + i / 4) * kCell + x + i % 4];
            uint8_t* const to = block_at(at, x, y);
            bc3_block(alpha, to), tex_line(to);
        }
    tex_fence();
    const float advance = from.advance * VP_LETTER_PX * 64 + 0.5f;
    g_letters[at] = {static_cast<uint16_t>(advance < 0 ? 0 : advance > 65535 ? 65535 : advance), static_cast<uint8_t>(from.wide > kCell ? kCell : from.wide)};
    set_key(from.code, kReady + static_cast<uint32_t>(at));
}
void start_again() {
    memset(g_keys, 0, sizeof g_keys);
    g_key_count = 0, g_count = 0, g_changes++;
}

bool find_pixels(TexLookup lookup) {
    const uint64_t obj = lookup && sprite_tex_set(g_tex) ? lookup(g_tex.dict, g_tex.tex) : 0;
    const bool good = obj && tex_field<uint16_t>(obj, kTexWidth) == kMoreSide && tex_field<uint16_t>(obj, kTexHeight) == kMoreSide && tex_field<uint8_t>(obj, kTexFormat) == kFormatBc3;
    g_pixels = good ? reinterpret_cast<uint8_t*>(tex_field<uint64_t>(obj, kTexPixels)) : nullptr;
    return g_pixels != nullptr;
}

void collect(Ticket* t) {
    const void* got = nullptr;
    const int state = g_source.look(t->id, &got);
    if (state == 0) {
        if (++t->waited == kPatience) g_off = true;
        return;
    }
    for (int i = 0; i < kTogether; i++) {
        const uint32_t code = t->codes[i];
        if (!code) continue;
        const VpLetter* const l = state < 0 ? nullptr : reinterpret_cast<const VpLetter*>(static_cast<const uint8_t*>(got) + i * VP_LETTER_SIZE);
        if (l && l->found && l->code == code && g_count < kMost) store(*l);
        else set_key(code, kMissing);
    }
    g_source.drop(t->id);
    *t = Ticket{};
    g_off = false, g_changes++;
}

void send(Ticket* t) {
    uint32_t list[kTogether] = {}, *taken[kTogether];
    int n = 0;
    for (uint32_t& w : g_wants) {
        const uint32_t code = __atomic_load_n(&w, __ATOMIC_ACQUIRE);
        if (!code || n == kTogether) continue;
        if (key_of(code)->state != kFree) __atomic_store_n(&w, 0u, __ATOMIC_RELEASE);
        else taken[n] = &w, list[n++] = vp_letter_want(VP_LETTER_MEDIUM, code);
    }
    const int id = n ? g_source.ask(list) : -1;
    if (id < 0) return;
    *t = Ticket{}, t->id = id;
    for (int i = 0; i < n; i++) {
        t->codes[i] = *taken[i], set_key(t->codes[i], kAsked);
        __atomic_store_n(taken[i], 0u, __ATOMIC_RELEASE);
    }
}

}

void more_letters_install(const LetterSource& source, SpriteTex tex) { g_source = source, g_tex = tex; }

void more_letters_sync(TexLookup lookup) {
    if (!g_source.ask) return;
    bool any = g_count > 0;
    for (const Ticket& t : g_tickets) any = any || t.id >= 0;
    for (uint32_t& w : g_wants) any = any || __atomic_load_n(&w, __ATOMIC_RELAXED);
    if (!any) return;
    if (!find_pixels(lookup)) { g_off = true; return; }
    if (g_off && g_tickets[0].id < 0 && g_tickets[1].id < 0) g_off = false;
    for (Ticket& t : g_tickets) if (t.id >= 0) collect(&t);
    const bool busy = g_tickets[0].id >= 0 || g_tickets[1].id >= 0;
    if (g_count + kTickets * kTogether > kMost || g_key_count + kTickets * kTogether > kKeysMost) {
        if (busy) return;
        start_again();
    }
    for (Ticket& t : g_tickets) if (t.id < 0) send(&t);
}

int more_letters_find(uint32_t code) {
    if (!g_source.ask || g_off || code <= ' ' || code >= VP_LETTER_CODES) {
        if (g_source.ask && code > ' ' && code < VP_LETTER_CODES) want(code);
        return kMoreNone;
    }
    const Key* const k = key_of(code);
    const uint32_t state = __atomic_load_n(&k->state, __ATOMIC_ACQUIRE);
    if (state >= kReady) return kFirst + static_cast<int>(state - kReady);
    if (state == kMissing) return kMoreNone;
    if (state == kFree) want(code);
    return gap(code);
}
bool more_letters_drawn(int letter) { return letter >= kFirst && letter - kFirst < g_count && g_pixels; }
int more_letters_width(int letter) { return more_letters_drawn(letter) ? g_letters[letter - kFirst].wide : 4; }
int more_letters_advance(int letter) {
    return letter >= kFirst ? g_letters[letter - kFirst].advance : VP_LETTER_PX * 64 / (letter == kWholeGap ? 1 : 2);
}
void more_letters_corner(int letter, float* u, float* v) {
    const int at = letter < kFirst ? 0 : letter - kFirst;
    *u = static_cast<float>(at % kAcross * kCell) / kMoreSide, *v = static_cast<float>(at / kAcross * kCell) / kMoreSide;
}
uint8_t more_letters_alpha(int letter, int x, int y) {
    return more_letters_drawn(letter) ? bc3_alpha(block_at(letter - kFirst, x, y), x % 4, y % 4) : 0;
}
SpriteTex more_letters_texture() { return g_tex; }
uint32_t more_letters_changes() { return g_changes; }

void more_letters_reset() {
    start_again();
    g_source = {}, g_tex = {0, 0}, g_pixels = nullptr, g_off = false, g_changes = 0;
    memset(g_wants, 0, sizeof g_wants);
    for (Ticket& t : g_tickets) t = Ticket{};
}

}
}
