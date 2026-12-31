#include <string.h>

#include "gone.h"
#include "pc_camera.h"
#include "pc_player.h"
#include "pc_tick.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

struct Site { uint32_t rva, size; bool table; };
constexpr uint32_t kMostSize = 48;
constexpr Site kSites[] = {{kPcFrameCall, 5, false}, {kPcPlayerCall, 5, false}, {kPcCameraCall, 9, false}, {kPcCameraFunctions, 48, true},
                           {0x3C0C030, 16, false}, {0x3C0ED20, 16, false}, {0x3C0FA70, 16, false}, {0x3C17B00, 16, false}, {0x3E82F40, 16, false}, {0x3E8A3F0, 16, false}};
constexpr int kCount = sizeof kSites / sizeof kSites[0];
uint8_t g_was[kCount][kMostSize];
uint64_t g_image;

template <class T> T peek(uint64_t at) {
    T v;
    memcpy(&v, reinterpret_cast<const void*>(at), sizeof v);
    return v;
}
uint64_t near_of(uint64_t at, uint32_t size) { return at + size + static_cast<uint64_t>(static_cast<int64_t>(peek<int32_t>(at + size - 4))); }
uint64_t next_of(uint64_t at) {
    const uint32_t head = peek<uint32_t>(at);
    if ((head & 0xFE) == 0xE8) return near_of(at, 5);
    if ((head & 0xFFFF) == 0x25FF) {
        const uint64_t slot = near_of(at, 6);
        return slot == at + 6 || pc_spare_holds(slot, 8) ? peek<uint64_t>(slot) : 0;
    }
    return (head & 0xFFFF) == 0xB848 || (head & 0xFFFF) == 0xBB49 || (head & 0xFFFF) == 0xBA49 ? peek<uint64_t>(at + 2) : 0;
}
bool leads_to(uint64_t at, const Gone& g) {
    constexpr int kHops = 4;
    constexpr uint32_t kJump = 14;
    for (int i = 0; i < kHops; i++) {
        at = next_of(at);
        if (g.holds(at)) return true;
        if (!at || !pc_spare_holds(at, kJump)) return false;
    }
    return false;
}

}

void pc_sites_keep(uint64_t image) {
    g_image = image;
    for (int i = 0; i < kCount; i++) memcpy(g_was[i], reinterpret_cast<const void*>(image + kSites[i].rva), kSites[i].size);
}
void pc_sites_forget(const Gone& g) {
    for (int i = 0; g_image && i < kCount; i++) {
        const uint64_t at = g_image + kSites[i].rva;
        if (!memcmp(reinterpret_cast<const void*>(at), g_was[i], kSites[i].size)) continue;
        bool back = !kSites[i].table && leads_to(at, g);
        for (uint32_t k = 0; kSites[i].table && k < kSites[i].size; k += 8) {
            if (!g.holds(peek<uint64_t>(at + k))) continue;
            memcpy(reinterpret_cast<void*>(at + k), g_was[i] + k, 8), back = true;
        }
        if (!back) continue;
        memcpy(reinterpret_cast<void*>(at), g_was[i], kSites[i].size);
        logf("[pe] +%#x: el mod se ha ido sin quitar su salto; quitado", kSites[i].rva);
    }
}

}
}
