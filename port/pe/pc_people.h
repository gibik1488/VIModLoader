#pragma once
#include <stdint.h>

#include "pc_far.h"

namespace vp {
namespace pe {

void pc_people_install();
void pc_people_frame();
bool pc_people_type(uint64_t native, uint64_t* cells, uint32_t count);
void pc_people_made(uint64_t native, uint64_t task);

struct PcPeopleStats { uint32_t making, ready, given, cars, failed; };
PcPeopleStats pc_people_stats();

}
}
