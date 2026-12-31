#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct PcNativeContext { uint64_t *args, *ret; uint32_t argc, room; };
bool pc_native_at(uint32_t rva, uint64_t* which);
uint64_t pc_native_id(uint64_t which);
uint64_t pc_native_gate();
uint64_t pc_native_often(uint32_t rva);
struct PcNativeStats { uint64_t calls, refused; };
PcNativeStats pc_native_stats();

}
}
