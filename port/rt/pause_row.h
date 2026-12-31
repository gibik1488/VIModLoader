#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {

struct RowWords {
    const char *name, *label, *event;
};
enum class RowAdd {
    Done,
    Other,
    Broken,
    NoRow,
    NoEvent,
    NoRoom,
};
const char* row_add_name(RowAdd r);

constexpr uint32_t kRowChannel = 0x01C46AD2;
uint32_t row_hash(const char* s);

bool row_wanted(const void* data, uint32_t size);
size_t row_room(uint32_t size);
RowAdd row_add(const void* data, uint32_t size, const RowWords& words, void* out, size_t room, uint32_t* made, void (*tell)(const char* field, const char* text) = nullptr);

}
