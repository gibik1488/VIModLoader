#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct PcFar { uint32_t rva; uint64_t fn; };
uint64_t pc_far_at(uint32_t rva);

const PcFar* pc_money_far();
const PcFar* pc_people_far();
const PcFar* pc_marks_far();

}
}
