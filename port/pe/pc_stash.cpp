#include "pc_stash.h"

#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "../../host/core/stacks.h"
#include "host_money.h"

namespace vp {
namespace pe {
void logf(const char* format, ...) __attribute__((format(printf, 1, 2)));
namespace {

struct Definition { uint64_t unknown; uint32_t item, pad; };
struct Heap { uint64_t unknown[3]; int64_t amount; uint64_t more[3]; const Definition* definition; uint32_t account, pad; uint64_t rest[5]; Definition what; };
struct Entry { ItemId id; const Heap* heap; };
struct Row { uint8_t mark[16]; Entry at[16]; };
struct Storage { uint8_t unknown[0x60]; uint32_t rows, count; const Row* row; uint64_t ready; uint8_t rest[0x20]; };
static_assert(sizeof(Row) == 0x190 && offsetof(Storage, rows) == 0x60 && offsetof(Storage, row) == 0x68, "tabla de PC");
static_assert(offsetof(Heap, amount) == 0x18 && offsetof(Heap, definition) == 0x38 && offsetof(Heap, account) == 0x40 && offsetof(Definition, item) == 8, "monton de PC");

constexpr uint32_t kFirstRoom = 256, kMost = 8192, kPerRow = 16;
constexpr uint8_t kEmpty = 0x80;
struct Room { uint32_t size; Stack* stacks; Heap* heaps; Row* rows; } g_room;
Storage g_storage;

bool make_room(uint32_t want) {
    uint32_t size = g_room.size ? g_room.size : kFirstRoom;
    while (size < want) size *= 2;
    if (size == g_room.size) return true;
    const Room r{size, static_cast<Stack*>(malloc(size * sizeof(Stack))), static_cast<Heap*>(calloc(size, sizeof(Heap))), static_cast<Row*>(calloc(size / kPerRow, sizeof(Row)))};
    if (!r.stacks || !r.heaps || !r.rows) return free(r.stacks), free(r.heaps), free(r.rows), false;
    free(g_room.stacks);
    return g_room = r, true;
}
}

uint64_t pc_stash_storage() { return reinterpret_cast<uint64_t>(&g_storage); }

void pc_stash_refresh() {
    if (!VP_STACKS_KNOWN || !make_room(kFirstRoom)) return;
    uint32_t n = stacks_read(g_room.stacks, g_room.size);
    if (n > g_room.size && n <= kMost && make_room(n)) n = stacks_read(g_room.stacks, g_room.size);
    if (n > g_room.size) {
        static bool said;
        if (!said) said = true, logf("[pe] inventario: %u montones y caben %u", n, g_room.size);
        n = g_room.size;
    }
    const uint32_t rows = (n + kPerRow - 1) / kPerRow;
    for (uint32_t i = 0; i < rows * kPerRow; i++) {
        Row& row = g_room.rows[i / kPerRow];
        row.mark[i % kPerRow] = i < n ? 0 : kEmpty;
        if (i >= n) { row.at[i % kPerRow] = {}; continue; }
        const Stack& s = g_room.stacks[i];
        Heap& h = g_room.heaps[i];
        h.amount = s.amount, h.account = s.account, h.what.item = s.item, h.definition = &h.what;
        row.at[i % kPerRow] = {s.id, &h};
    }
    g_storage.row = g_room.rows, g_storage.count = n, g_storage.rows = rows, g_storage.ready = 1;
}

}
}
