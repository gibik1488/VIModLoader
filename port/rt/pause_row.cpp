#include "pause_row.h"

#include <stdlib.h>
#include <string.h>

namespace vp {
namespace {

constexpr uint32_t kHead = 4, kNames = 4096, kDepth = 64, kRows = 32, kNotice = 512;
constexpr uint32_t kVersion = 0xFFFB, kFill = 0xFFFC, kBody = 0xFFFD, kLongMark = 0xFFFE, kEnd = 0xFFFF;
enum Kind : uint32_t { kGroup, kInt, kYes, kNo, kReal, kThree, kText };
constexpr char kItemName[] = "PREFAB_List_Item_", kItemSettings[] = "PREFAB_List_Item_Settings", kLabel[] = "PM_INDX_", kLabelSettings[] = "PM_INDX_SET";
constexpr uint32_t kNone = ~0u;

struct Piece { const char* at; uint32_t size; };
bool same(const Piece& p, const char* s) { return strlen(s) == p.size && !memcmp(p.at, s, p.size); }
bool begins(const Piece& p, const char* s) { return strlen(s) <= p.size && !memcmp(p.at, s, strlen(s)); }
uint32_t hash_more(uint32_t h, char c) {
    h += static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c + 32 : c), h += h << 10;
    return h ^ h >> 6;
}
uint32_t hash_end(uint32_t h) { return h += h << 3, h ^= h >> 11, h + (h << 15); }

struct Name { uint32_t first, at, size; };
struct Span { uint32_t from, to; };
struct Open { uint32_t from, name; uint32_t items, labels, label, item, param, channel, settings, taken; Span notice, jump, idle; uint32_t jumps; };
struct Row { uint32_t from, to, item, label, settings; Span jump, idle; bool wide; };
struct Notice { uint32_t from, to, param; bool wide; };
struct Text { uint32_t length_at, length_size; Piece value; uint32_t field; bool attribute, zero; };
struct Work {
    Name names[kNames];
    Open open[kDepth];
    Row rows[kRows];
    Notice notice;
    uint8_t made[kNotice];
    uint32_t name_count, row_count;
};

template <class See> struct Walk {
    const uint8_t* data;
    uint32_t size, at;
    bool wide;
    Work& w;
    See& see;
    uint32_t depth = 0;

    template <class T> bool get(T* v) {
        if (size - at < sizeof *v) return false;
        return memcpy(v, data + at, sizeof *v), at += sizeof *v, true;
    }
    bool skip(uint32_t n) { return size - at >= n && (at += n, true); }
    bool mark(uint32_t* kind, uint32_t* id, uint32_t* from) {
        uint16_t m = 0;
        uint32_t n = 0;
        do {
            *from = at;
            if (!get(&m) || (m == kFill && (!get(&n) || !skip(n)))) return false;
        } while (m == kFill);
        *kind = m >> 12, *id = m & 0xFFF;
        if (m == kLongMark) {
            if (!get(&n)) return false;
            *kind = n >> 28, *id = n & 0xFFFFFFF;
        } else if (*kind == 15) return *kind = m, true;
        return *kind <= kText && name(*id, *from);
    }
    bool name(uint32_t id, uint32_t from) {
        if (id > w.name_count || (id < w.name_count && w.names[id].first != from)) return id < w.name_count;
        uint16_t n = 0;
        const uint32_t before = at;
        if (id == kNames || !get(&n) || !n) return false;
        if (id == w.name_count) w.names[w.name_count++] = {from, at, n};
        return skip(n) && (see.stage(before, at), true);
    }
    bool text(uint32_t length_at, uint32_t length_size, uint32_t n, uint32_t field, bool attribute) {
        const Piece all = {reinterpret_cast<const char*>(data + at), n};
        const bool zero = n && size - at >= n && !all.at[n - 1];
        return skip(n) && see.text({length_at, length_size, {all.at, n - zero}, field, attribute, zero}, depth);
    }
    bool value(uint32_t kind, uint32_t field, bool attribute) {
        uint16_t n = 0;
        uint64_t v = 0;
        switch (kind) {
        case kInt:
            if (wide ? !get(&v) : size - at < 4) return false;
            if (!wide) memcpy(&v, data + at, 4), at += 4;
            return see.number(static_cast<uint32_t>(v), field, attribute, depth), true;
        case kYes: case kNo: return true;
        case kReal: return skip(wide ? 8 : 4);
        case kThree: return skip(12);
        case kText: return attribute && get(&n) && text(at - 2, 2, n, field, true);
        default: return false;
        }
    }
    bool group(uint32_t from, uint32_t id) {
        uint16_t count = 0;
        if (depth == kDepth || !skip(4) || !get(&count)) return false;
        w.open[depth++] = {from, id, 0, 0, kNone, kNone, kNone, 0, 0, 0, {}, {}, {}, 0};
        for (; count; count--) {
            uint32_t kind = 0, field = 0, start = 0;
            if (!mark(&kind, &field, &start) || !kind || !value(kind, field, true)) return false;
        }
        return true;
    }
    bool run() {
        do {
            uint32_t kind = 0, id = 0, from = 0, n = 0;
            uint16_t version = 0;
            if (!mark(&kind, &id, &from)) return false;
            if (kind == kVersion) {
                if (!get(&version)) return false;
                wide = version == 1;
            } else if (kind == kBody) {
                if (!depth || !get(&n) || !text(at - 4, 4, n, w.open[depth - 1].name, false)) return false;
            } else if (kind == kEnd) {
                if (!depth || !see.close(--depth, at, wide)) return false;
            } else if (kind == kGroup ? !group(from, id) : !depth || !value(kind, id, false)) return false;
            else if (kind == kGroup) continue;
        } while (depth || at == kHead || !see.done());
        return true;
    }
};

struct Finder {
    const uint8_t* data;
    Work& w;
    bool ended = false;
    bool named(uint32_t field, const char* s) const { return same({reinterpret_cast<const char*>(data + w.names[field].at), w.names[field].size}, s); }
    Open* owner(bool body, uint32_t depth) { return depth > (body ? 1u : 0u) ? &w.open[depth - (body ? 2 : 1)] : nullptr; }
    void stage(uint32_t, uint32_t) {}
    void number(uint32_t v, uint32_t field, bool, uint32_t depth) {
        Open* const o = owner(false, depth);
        if (o && v == kRowChannel && named(field, "EventChannel")) o->channel = 1;
    }
    bool text(const Text& t, uint32_t depth) {
        Open* const o = owner(!t.attribute, depth);
        if (!o) return true;
        if (named(t.field, "Name") && begins(t.value, kItemName)) o->items++, o->item = t.length_at, o->settings = same(t.value, kItemSettings);
        else if (begins(t.value, kLabel)) {
            if (!o->labels++ || same(t.value, kLabelSettings)) o->label = t.length_at;
        } else if (named(t.field, "HashParameter")) o->param = t.length_at;
        else if (named(t.field, "EventChannel")) {
            uint32_t h = 0;
            for (uint32_t i = 0; i < t.value.size; i++) h = hash_more(h, t.value.at[i]);
            o->channel = hash_end(h) == kRowChannel;
        }
        return true;
    }
    bool close(uint32_t depth, uint32_t to, bool wide) {
        Open& o = w.open[depth];
        const bool notice = named(o.name, "ScriptEventOp"), jump = named(o.name, "FlowOp");
        if (notice && o.channel && o.param != kNone && !w.notice.to) w.notice = {o.from, to, o.param, wide};
        if (o.jumps && !o.idle.to) o.idle = o.notice;
        if (!o.taken && o.items == 1 && o.labels && named(o.name, "Item")) {
            if (w.row_count == kRows) return false;
            w.rows[w.row_count++] = {o.from, to, o.item, o.label, o.settings, o.jumps == 1 ? o.jump : Span{}, o.idle, wide}, o.taken = 1;
        }
        if (!depth) return ended = true;
        Open& p = w.open[depth - 1];
        if (notice) p.notice = {o.from, to};
        if (jump) p.jump = {o.from, to}, p.jumps++;
        else if (o.jumps) p.jumps += o.jumps, p.jump = o.jump, p.idle = o.idle;
        p.items += o.items, p.labels += o.labels, p.taken |= o.taken, p.settings |= o.settings;
        if (p.item == kNone) p.item = o.item;
        if (p.label == kNone) p.label = o.label;
        return true;
    }
    bool done() const { return ended; }
};

struct Swap { uint32_t at; const char* now; };
struct Cut { Span span; const uint8_t* instead; uint32_t size; };
struct Copier {
    const uint8_t* data;
    Swap swaps[2];
    Cut cuts[2];
    uint8_t* out;
    size_t room, made;
    uint32_t from;
    bool full = false, ended = false;
    void put(const void* p, size_t n) {
        if (full || room - made < n) { full = true; return; }
        memcpy(out + made, p, n), made += n;
    }
    void upto(uint32_t at) {
        for (const Cut& c : cuts) {
            if (!c.span.to || c.span.from < from || c.span.from >= at) continue;
            put(data + from, c.span.from - from), put(c.instead, c.size), from = c.span.to;
        }
        if (at > from) put(data + from, at - from), from = at;
    }
    void stage(uint32_t at, uint32_t end) {
        upto(at);
        if (end > from) from = end;
    }
    void number(uint32_t, uint32_t, bool, uint32_t) {}
    bool text(const Text& t, uint32_t) {
        const char* now = nullptr;
        for (const Swap& s : swaps) if (s.now && s.at == t.length_at) now = s.now;
        if (!now) return true;
        upto(t.length_at);
        if (from != t.length_at) return false;
        const uint32_t n = static_cast<uint32_t>(strlen(now)) + t.zero;
        put(&n, t.length_size), put(now, n);
        from = t.length_at + t.length_size + t.value.size + t.zero;
        return true;
    }
    bool close(uint32_t depth, uint32_t to, bool) {
        if (!depth) upto(to), ended = true;
        return true;
    }
    bool done() const { return ended; }
};

struct Teller {
    const uint8_t* data;
    const Work& w;
    void (*tell)(const char*, const char*);
    bool ended = false;
    static void copy(char (&to)[64], const char* from, uint32_t n) { n = n < sizeof to ? n : sizeof to - 1, memcpy(to, from, n), to[n] = '\0'; }
    void stage(uint32_t, uint32_t) {}
    void number(uint32_t, uint32_t, bool, uint32_t) {}
    bool text(const Text& t, uint32_t) {
        char field[64], value[64];
        copy(field, reinterpret_cast<const char*>(data + w.names[t.field].at), w.names[t.field].size), copy(value, t.value.at, t.value.size);
        return tell(field, value), true;
    }
    bool close(uint32_t depth, uint32_t, bool) { return ended = !depth, true; }
    bool done() const { return ended; }
};

bool holds(const uint8_t* data, uint32_t size, const char* s) {
    const size_t n = strlen(s);
    for (const uint8_t *p = data, *end = data + size; static_cast<size_t>(end - p) >= n; p++) {
        p = static_cast<const uint8_t*>(memchr(p, s[0], static_cast<size_t>(end - p) - n + 1));
        if (!p) return false;
        if (!memcmp(p, s, n)) return true;
    }
    return false;
}

RowAdd add(const uint8_t* data, uint32_t size, const RowWords& words, uint8_t* out, size_t room, uint32_t* made, void (*tell)(const char*, const char*), Work& w) {
    Finder finder = {data, w};
    if (!Walk<Finder>{data, size, kHead, false, w, finder}.run()) return RowAdd::Broken;
    const Row* settings = nullptr;
    for (uint32_t i = 0; i < w.row_count && !settings; i++) if (w.rows[i].settings) settings = &w.rows[i];
    if (!settings) return RowAdd::NoRow;
    const Notice& notice = w.notice;
    const uint32_t place = settings->to;
    if (!settings->jump.to || !notice.to || notice.to > place) {
        Teller teller = {data, w, tell};
        if (tell) Walk<Teller>{data, size, settings->from, settings->wide, w, teller}.run();
        return RowAdd::NoEvent;
    }
    Copier ours = {data, {{notice.param, words.event}, {}}, {}, w.made, sizeof w.made, 0, notice.from};
    if (!Walk<Copier>{data, size, notice.from, notice.wide, w, ours}.run() || ours.full) return RowAdd::Broken;
    const Cut idle = {settings->idle, nullptr, 0}, jump = {settings->jump, w.made, static_cast<uint32_t>(ours.made)};
    const bool before = settings->idle.from < settings->jump.from;
    Copier copier = {data, {{settings->item, words.name}, {settings->label, words.label}}, {before ? idle : jump, before ? jump : idle}, out, room, 0, 0};
    copier.put(data, place), copier.from = settings->from;
    if (!Walk<Copier>{data, size, settings->from, settings->wide, w, copier}.run()) return RowAdd::Broken;
    copier.put(data + place, size - place);
    if (copier.full || copier.made > 0xFFFFFFFFu) return RowAdd::NoRoom;
    return *made = static_cast<uint32_t>(copier.made), RowAdd::Done;
}

}

uint32_t row_hash(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) h = hash_more(h, *s);
    return hash_end(h);
}
const char* row_add_name(RowAdd r) {
    constexpr const char* kSaid[] = {"puesta", "no es el de la pausa", "el diseno no se entiende", "no encuentro la fila de Ajustes", "la fila de Ajustes no lleva a otra pantalla, o no hay ningun aviso que copiar", "no cabe"};
    return kSaid[static_cast<int>(r)];
}
bool row_wanted(const void* data, uint32_t size) {
    const uint8_t* const d = static_cast<const uint8_t*>(data);
    return size > kHead && !memcmp(d, "RBF0", kHead) && holds(d, size, kItemSettings) && holds(d, size, kLabelSettings);
}
size_t row_room(uint32_t size) { return 2 * static_cast<size_t>(size) + 1024; }
RowAdd row_add(const void* data, uint32_t size, const RowWords& words, void* out, size_t room, uint32_t* made, void (*tell)(const char*, const char*)) {
    *made = 0;
    if (!row_wanted(data, size)) return RowAdd::Other;
    Work* const w = static_cast<Work*>(malloc(sizeof(Work)));
    if (!w) return RowAdd::NoRoom;
    w->name_count = w->row_count = 0, w->notice = {};
    const RowAdd r = add(static_cast<const uint8_t*>(data), size, words, static_cast<uint8_t*>(out), room, made, tell, *w);
    free(w);
    return r;
}

}
