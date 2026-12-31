#include "win.h"

namespace vp {
namespace pe {
namespace {

constexpr uint32_t kErrNoResources = 1812, kErrNoType = 1813, kErrNoName = 1814, kDeeper = 0x80000000u;
constexpr uint32_t kPeAt = 0x3c, kOptional = 24, kResources = 112 + 8 * 2;

struct Entry { uint32_t name, at; };
struct Data { uint32_t at, size, code_page, zero; };

struct Tree {
    const uint8_t* base = nullptr;
    uint64_t size = 0;
    uint32_t root = 0;
    template <class T> const T* at(uint64_t where, uint64_t count = 1) const {
        return where < size && count <= (size - where) / sizeof(T) ? reinterpret_cast<const T*>(base + where) : nullptr;
    }
};
bool tree_of(void* handle, Tree* t) {
    const Module* const m = module_at(handle);
    if (!m || !m->image) return false;
    t->base = m->image->base, t->size = m->image->size;
    const uint32_t* const pe = t->at<uint32_t>(kPeAt);
    const uint32_t* const table = pe ? t->at<uint32_t>(uint64_t{*pe} + kOptional + kResources) : nullptr;
    return table && (t->root = *table) != 0;
}

wchar_t small(wchar_t c) { return c >= 'A' && c <= 'Z' ? static_cast<wchar_t>(c + 32) : c; }
struct Name {
    const wchar_t* text = nullptr;
    uint32_t number = 0;
    explicit Name(const wchar_t* w) {
        if (reinterpret_cast<uint64_t>(w) < 0x10000) { number = static_cast<uint32_t>(reinterpret_cast<uint64_t>(w)); return; }
        if (*w != '#') { text = w; return; }
        while (*++w >= '0' && *w <= '9') number = number * 10 + static_cast<uint32_t>(*w - '0');
    }
    bool is(const Tree& t, uint32_t name) const {
        if (!(name & kDeeper)) return !text && name == number;
        const uint64_t where = uint64_t{t.root} + (name & ~kDeeper);
        const uint16_t* const size = t.at<uint16_t>(where);
        const wchar_t* const own = size ? t.at<wchar_t>(where + 2, *size) : nullptr;
        if (!text || !own) return false;
        for (uint32_t i = 0; i < *size; i++) if (small(own[i]) != small(text[i])) return false;
        return !text[*size];
    }
};
const Entry* entry_in(const Tree& t, uint32_t at, const Name* name) {
    const uint64_t folder = uint64_t{t.root} + at;
    const uint16_t* const count = t.at<uint16_t>(folder + 12, 2);
    const uint32_t n = count ? uint32_t{count[0]} + count[1] : 0;
    const Entry* const list = n ? t.at<Entry>(folder + 16, n) : nullptr;
    for (uint32_t i = 0; list && i < n; i++) if (!name || name->is(t, list[i].name)) return &list[i];
    return nullptr;
}

const Data* find_resource(void* handle, const wchar_t* type, const wchar_t* name) {
    Tree t;
    if (!tree_of(handle, &t)) return set_error(kErrNoResources), nullptr;
    const Name wanted_type(type), wanted_name(name);
    const Entry* const kind = entry_in(t, 0, &wanted_type);
    if (!kind || !(kind->at & kDeeper)) return set_error(kErrNoType), nullptr;
    const Entry* const item = entry_in(t, kind->at & ~kDeeper, &wanted_name);
    const Entry* const tongue = item && item->at & kDeeper ? entry_in(t, item->at & ~kDeeper, nullptr) : nullptr;
    const Data* const data = tongue && !(tongue->at & kDeeper) ? t.at<Data>(uint64_t{t.root} + tongue->at) : nullptr;
    return data && t.at<uint8_t>(data->at, data->size) ? data : (set_error(kErrNoName), nullptr);
}
const Data* FindResourceW(void* module, const wchar_t* name, const wchar_t* type) { return find_resource(module, type, name); }
const Data* FindResourceExW(void* module, const wchar_t* type, const wchar_t* name, uint16_t) { return find_resource(module, type, name); }
void* LoadResource(void* module, const Data* data) {
    const Module* const m = data ? module_at(module) : nullptr;
    return m && m->image ? m->image->base + data->at : (set_error(kErrNoName), nullptr);
}
void* LockResource(void* loaded) { return loaded; }
uint32_t SizeofResource(void*, const Data* data) { return data ? data->size : 0; }

const Row kRows[] = {VP_ROW(FindResourceW), VP_ROW(FindResourceExW), VP_ROW(LoadResource), VP_ROW(LockResource), VP_ROW(SizeofResource)};
const Table kTable = table_of(kRows);

}

const Table* resource_table() { return &kTable; }

}
}
