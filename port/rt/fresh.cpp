#include "fresh.h"

#include <stdlib.h>
#include <string.h>

#include "vfs.h"
#include "vfs_disk.h"

namespace vp {
namespace {

bool ask(const char* name, uint64_t at, VpFresh* card, char* out, size_t room) {
    VpFresh want = {VP_FRESH_ASKED, 0, at, 0, 0, {}};
    if (strlen(name) >= sizeof want.name) return false;
    strcpy(want.name, name);
    const int ticket = disk_ask(disk_find(VP_FRESH_NAME), 0, VP_READ_MAX, &want, sizeof want);
    if (ticket < 0) return false;
    const void* p = nullptr;
    const int said = disk_wait(ticket, &p);
    if (said == 0) return false;
    if (said > 0) {
        memcpy(card, p, sizeof *card);
        const size_t n = card->got < room ? card->got : room;
        if (out && n) memcpy(out, static_cast<const char*>(p) + sizeof *card, n);
    }
    disk_drop(ticket);
    return said > 0 && card->state != VP_FRESH_ASKED;
}

}

bool fresh_can() { return disk_find(VP_FRESH_NAME) >= 0; }

Fresh fresh_take(const char* name) {
    constexpr uint64_t kMost = 32u << 20;
    VpFresh card;
    VfsStat was;
    if (!fresh_can() || !ask(name, 0, &card, nullptr, 0)) return Fresh::Failed;
    if (card.state == VP_FRESH_GONE) return Fresh::Gone;
    if (vfs_stat(name, &was) && was.size == card.size && was.time == card.time) return Fresh::Same;
    if (!card.size || card.size > kMost) return Fresh::Failed;
    const uint64_t size = card.size, time = card.time;
    char* const data = static_cast<char*>(malloc(size + 1));
    if (!data) return Fresh::Failed;
    for (uint64_t at = 0; at < size; at += card.got)
        if (!ask(name, at, &card, data + at, size - at) || card.state != VP_FRESH_HERE || !card.got || card.got > size - at || card.size != size || card.time != time)
            return free(data), Fresh::Failed;
    return vfs_fresh(name, data, size, time) ? Fresh::Changed : (free(data), Fresh::Failed);
}

}
