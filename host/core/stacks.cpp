#include "stacks.h"

#include <stdio.h>

#include "game_hash.h"
#include "inventory.h"

namespace vp {
using namespace inventory;
namespace {

struct Entry { ItemId id; uint64_t stack; };
struct Row { uint8_t mark[16]; Entry at[16]; };
struct Table { uint32_t rows, count; const Row* row; };
struct View { uint32_t owner, pad; Table table; };
static_assert(sizeof(Row) == 0x190 && sizeof(View) == 0x18, "tabla de montones");
constexpr uint8_t kEmpty = 0x80;
constexpr uint32_t kMostRows = 4096;
constexpr uint64_t kStore = 0x10, kOwner = 0x0c, kTable = 0x60, kViewCount = 0x54, kViews = 0x58, kFlags = 0x88;
constexpr uint64_t kAmount = 0x18, kDefinition = 0x38, kAccount = 0x40, kHash = 8;

Table table_of(uint64_t inv) {
    const uint64_t store = at<uint64_t>(inv + kStore);
    const uint32_t owner = at<uint32_t>(inv + kOwner);
    if (!(at<uint8_t>(store + kFlags) & 1) || owner == kHashNobody) return at<Table>(store + kTable);
    const View* const views = reinterpret_cast<const View*>(at<uint64_t>(store + kViews));
    for (uint32_t i = 0, n = at<uint32_t>(store + kViewCount); views && i < n; i++)
        if (views[i].owner == owner) return views[i].table;
    return {};
}
Stack read(const Entry& e) {
    const uint64_t definition = at<uint64_t>(e.stack + kDefinition);
    return {e.id, definition ? at<uint32_t>(definition + kHash) : 0, at<uint32_t>(e.stack + kAccount), at<int64_t>(e.stack + kAmount)};
}
template <class F> void each(F seen) {
    const uint64_t inv = game().player ? mine() : 0;
    const Table t = inv ? table_of(inv) : Table{};
    if (!t.row || t.rows > kMostRows) return;
    for (uint32_t r = 0; r < t.rows; r++)
        for (int i = 0; i < 16; i++)
            if (!(t.row[r].mark[i] & kEmpty) && t.row[r].at[i].stack && !seen(t.row[r].at[i])) return;
}
ItemResult say(uint32_t item, int64_t amount, ItemResult r) {
    static const char* const kNames[] = {"hecho", "no se puede pedir", "el inventario no esta listo", "no tiene sitio", "ya no esta ahi o no llega", "el juego no lo acepta"};
    if (!log()) return r;
    char line[112];
    snprintf(line, sizeof line, "objeto %08X: quitar %lld de un monton: %s", item, static_cast<long long>(amount), kNames[static_cast<int>(r)]);
    return log()(line), r;
}
}

uint32_t stacks_read(Stack* out, uint32_t most) {
    uint32_t n = 0;
    each([&](const Entry& e) {
        if (n < most) out[n] = read(e);
        return ++n, true;
    });
    return n;
}
bool stack_find(const ItemId& id, Stack* out) {
    bool found = false;
    each([&](const Entry& e) {
        if (e.id.a != id.a || e.id.b != id.b) return true;
        *out = read(e);
        return found = true, false;
    });
    return found;
}
ItemResult stack_remove(const ItemId& id, int64_t amount, uint32_t reason) {
    Stack s{};
    if (!game().player || amount < 1) return ItemResult::Off;
    const uint64_t inv = mine();
    if (!inv) return ItemResult::NotReady;
    if (!stack_find(id, &s) || !s.item || s.amount < amount) return say(s.item, amount, ItemResult::Moved);
    const uint64_t tx = open(inv, reason);
    if (!tx) return say(s.item, amount, ItemResult::Refused);
    const bool noted = remove(tx, s.item, id, amount, reason);
    return say(s.item, amount, finish(inv, tx, noted) ? ItemResult::Ok : ItemResult::Refused);
}
int64_t stacks_total(uint32_t item, uint32_t group) {
    const uint64_t inv = game().player ? mine() : 0;
    return inv ? fn<int64_t(uint64_t, uint32_t, uint32_t)>(game().count)(inv, item, group) : 0;
}

}
