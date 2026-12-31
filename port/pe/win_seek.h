#pragma once
#include "win.h"

namespace vp {
namespace pe {

constexpr uint32_t kErrNegativeSeek = 131;
uint32_t SetFilePointer(void* h, int32_t low, int32_t* high, uint32_t from);

}
}
