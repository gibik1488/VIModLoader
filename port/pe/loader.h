#pragma once
#include <stddef.h>
#include <stdint.h>

namespace vp {
namespace pe {
int load_mods(uint8_t* room, size_t size);
const char* load_problem(const char* module);
const char* reload_mod(const char* module, bool* changed);
const char* unload_mod(const char* module);
void load_vise();
void load_page_plugins();
}
}
