#pragma once
#include <stdint.h>

#include "items.h"

namespace vp {

struct Stack {
    ItemId id;
    uint32_t item;
    uint32_t account;
    int64_t amount;
};
uint32_t stacks_read(Stack* out, uint32_t most);
bool stack_find(const ItemId& id, Stack* out);
ItemResult stack_remove(const ItemId& id, int64_t amount, uint32_t reason);
int64_t stacks_total(uint32_t item, uint32_t group);

}
