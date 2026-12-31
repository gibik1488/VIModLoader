#pragma once
#include <stdint.h>

#include "pc_money.h"

namespace vp {
namespace pe {

void pc_ahead_install(uint64_t image);
uint64_t pc_ahead_call(PcCall which);
bool pc_ahead_opens(uint64_t at, uint64_t n);
void pc_ahead_frame();

}
}
