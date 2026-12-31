#pragma once
#include <stdint.h>

#include "pc_money.h"

namespace vp {
namespace pe {

constexpr uint32_t kPcMapStore = 0xA024230, kPcMapSlot = 0x30;
constexpr uint32_t kPcRowFile = 0x659D760, kPcRow = 0x62E6BF0, kPcPiece = 0x62E3FE0;
constexpr uint32_t kPcModels = 0x76D5CD0, kPcModelFiles = 0x76D5C98, kPcModelApart = 0x76D5CA0;
constexpr uint32_t kPcScriptThings = 0x7BC4FD8, kPcScriptNames = 0x98F84A0;

void pc_map_install(uint64_t image);
uint64_t pc_map_call(PcCall which);
bool pc_read(uint64_t from, void* to, uint64_t n);
bool pc_map_allows(uint64_t id, const uint64_t* cells, uint32_t n);

}
}
