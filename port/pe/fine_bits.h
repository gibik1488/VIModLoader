#pragma once
#include <stdint.h>

#include "win_gdi.h"

namespace vp {
namespace pe {

constexpr int kFine = 2;
constexpr int kFineMost = 160 * 1024;
constexpr int kFineTotal = 512 * 1024;

bool fine_open(const Bits& low, Bits* out);
void fine_close(const Bits& low);
bool fine_same(const Bits& low, Bits* out);
void fine_release(const Bits& fine);
void fine_reset();

}
}
