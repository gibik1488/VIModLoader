#include "labels.h"

#include <stdlib.h>
#include <string.h>

#include "../../host/core/watch.h"
#include "label_tables.h"

namespace vp {
namespace pe {
namespace {

constexpr int kMethods = 16, kGet = 2;
struct Entry { const uint64_t* methods; const char* text; };
bool no_text(const Entry*, int, void*) { return false; }
bool get_text(const Entry* self, int, uint8_t* record) {
    const char* const text = __atomic_load_n(&self->text, __ATOMIC_ACQUIRE);
    memcpy(record + 0x18, &text, sizeof text);
    return true;
}
uint64_t g_methods[kMethods];

struct Label {
    uint32_t hash;
    bool on, ours;
    Entry entry;
    char* room;
};
Label g_labels[kLabels];
uint64_t g_lookup;
uint32_t g_next_key = 0x5650'0001;
bool g_any;

Label* find(uint32_t hash, bool add) {
    for (int i = 0; i < kLabels; i++) {
        Label& l = g_labels[(hash % kLabels + i) % kLabels];
        const uint32_t have = __atomic_load_n(&l.hash, __ATOMIC_ACQUIRE);
        if (have == hash) return &l;
        if (!have) return add ? &l : nullptr;
    }
    return nullptr;
}
using Lookup = const Entry* (*)(uint64_t* table, uint32_t hash, uint8_t exact, uint64_t* found);
const Entry* on_lookup(uint64_t* table, uint32_t hash, uint8_t exact, uint64_t* found) {
    constexpr uint64_t kEmpty = 0xFFFFFFFF00000000ull;
    const Lookup original = reinterpret_cast<Lookup>(watch_original(g_lookup));
    const Label* const l = hash ? find(hash, false) : nullptr;
    if (!l || !__atomic_load_n(&l->on, __ATOMIC_ACQUIRE)) return original(table, hash, exact, found);
    uint64_t any = kEmpty;
    original(&any, 0, 0, found);
    if (table) *table = any;
    if (found) *found = any;
    return &l->entry;
}

constexpr int kPatience = 600;
int g_empty;
void (*g_log)(const char*);

bool by_tables() { return texts_state() == Texts::There; }

}

void labels_install(uint64_t lookup, uint64_t store, uint64_t take, uint64_t leave, void (*log)(const char*)) {
    if (g_methods[kGet]) return;
    for (uint64_t& m : g_methods) m = reinterpret_cast<uint64_t>(&no_text);
    g_methods[kGet] = reinterpret_cast<uint64_t>(&get_text);
    g_lookup = lookup, g_log = log;
    texts_install({store, take, leave}, log);
}
Labels labels_ready() {
    const Texts texts = texts_state();
    if (texts == Texts::There) return Labels::Ready;
    if (texts == Texts::Empty && g_empty < kPatience) return Labels::Wait;
    if (!g_lookup) return Labels::Never;
    const WatchState now = watch_function(g_lookup, reinterpret_cast<uint64_t>(&on_lookup));
    return now == kWatchOn ? Labels::Ready : now == kWatchWanted ? Labels::Wait : Labels::Never;
}
bool label_set(uint32_t hash, const char* text) {
    const size_t n = text ? strlen(text) : 0;
    if (!hash || !text || n >= kLabelText || labels_ready() != Labels::Ready) return false;
    Label* const l = find(hash, true);
    if (!l || (!l->room && !(l->room = static_cast<char*>(malloc(2 * kLabelText))))) return false;
    char* const next = l->entry.text == l->room ? l->room + kLabelText : l->room;
    memcpy(next, text, n + 1);
    l->entry.methods = g_methods;
    __atomic_store_n(&l->entry.text, next, __ATOMIC_RELEASE);
    if (by_tables() && !text_put(hash, &l->entry)) return false;
    __atomic_store_n(&l->on, true, __ATOMIC_RELEASE);
    __atomic_store_n(&l->hash, hash, __ATOMIC_RELEASE);
    return g_any = true;
}
bool label_clear(uint32_t hash) {
    Label* const l = hash ? find(hash, false) : nullptr;
    if (!l || !l->on) return false;
    text_drop(hash);
    __atomic_store_n(&l->on, false, __ATOMIC_RELEASE);
    return true;
}
void labels_frame() {
    if (texts_state() != Texts::Empty) g_empty = 0;
    else if (g_empty < kPatience) {
        if (++g_empty == kPatience && g_log) g_log(g_lookup ? "textos del juego: no aparecen, se engancha la funcion que los busca" : "textos del juego: no aparecen, las apps de los mods salen sin nombre");
    }
    if (!g_any || !texts_changed()) return;
    for (const Label& l : g_labels)
        if (l.on) text_put(l.hash, &l.entry);
}
uint32_t label_key(const char* text) {
    for (Label& l : g_labels)
        if (l.hash && l.ours && !l.on) return label_set(l.hash, text) ? l.hash : 0;
    while (find(g_next_key, false)) g_next_key++;
    if (!label_set(g_next_key, text)) return 0;
    find(g_next_key, false)->ours = true;
    return g_next_key++;
}

}
}
