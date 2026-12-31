#include "dict_tail.h"

#include <string.h>

namespace vp {
namespace ui {
namespace {

constexpr size_t kNames = 0x20, kCount = 0x28, kTextures = 0x30, kTextureCount = 0x38, kBoxEnd = 0x40;
constexpr uint32_t kMost = 4096;

uint32_t* g_names;
uint64_t* g_textures;
uint32_t g_room;

template <class T> T at(uint64_t p) { T v; memcpy(&v, reinterpret_cast<const void*>(p), sizeof v); return v; }
template <class T> void put(uint64_t p, T v) { __atomic_store_n(reinterpret_cast<T*>(p), v, __ATOMIC_RELEASE); }
bool pointer(uint64_t p) { return p >= 0x10000 && !(p >> 47); }

}

bool dict_tail_put(const TailGame& game, uint64_t dict, uint64_t texture) {
    if (!game.dicts.count || !game.take || !game.writable || !texture) return false;
    uint32_t place = 0;
    const uint64_t box = texdict_find(game.dicts, dict, &place);
    if (!box) return false;
    const uint64_t names = at<uint64_t>(box + kNames), textures = at<uint64_t>(box + kTextures);
    const uint32_t count = at<uint16_t>(box + kCount);
    if (g_names && names == reinterpret_cast<uint64_t>(g_names) && textures == reinterpret_cast<uint64_t>(g_textures)) {
        if (g_textures[count - 1] != texture) put(reinterpret_cast<uint64_t>(&g_textures[count - 1]), texture);
        return true;
    }
    if (!pointer(names) || !pointer(textures) || !count || count >= kMost) return false;
    for (uint32_t i = 0; i < count; i++)
        if (at<uint32_t>(names + i * 4) >= kTailName || (i && at<uint32_t>(names + i * 4) <= at<uint32_t>(names + (i - 1) * 4))) return false;
    if (!game.writable(box, kBoxEnd)) return false;
    if (count + 1 > g_room) {
        uint8_t* const block = static_cast<uint8_t*>(game.take((count + 1) * (sizeof(uint64_t) + sizeof(uint32_t))));
        if (!block) return false;
        g_room = count + 1, g_textures = reinterpret_cast<uint64_t*>(block), g_names = reinterpret_cast<uint32_t*>(block + g_room * sizeof(uint64_t));
    }
    memcpy(g_names, reinterpret_cast<const void*>(names), count * 4), memcpy(g_textures, reinterpret_cast<const void*>(textures), count * 8);
    g_names[count] = kTailName, g_textures[count] = texture;
    const uint16_t more = static_cast<uint16_t>(count + 1);
    put(box + kTextures, reinterpret_cast<uint64_t>(g_textures));
    if (at<uint16_t>(box + kTextureCount) == count) put(box + kTextureCount, more);
    put(box + kNames, reinterpret_cast<uint64_t>(g_names)), put(box + kCount, more);
    return true;
}
void dict_tail_reset() { g_names = nullptr, g_textures = nullptr, g_room = 0; }

}
}
