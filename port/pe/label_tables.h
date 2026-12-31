#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct TextStore { uint64_t at, take, leave; };
enum class Texts { None, Empty, There };

void texts_install(const TextStore& store, void (*log)(const char*));
Texts texts_state();
bool text_put(uint32_t hash, const void* entry);
bool text_drop(uint32_t hash);
bool texts_changed();

}
}
