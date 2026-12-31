#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

void page_pressed(const void* front);
void page_stroke();
bool page_painted(const void* window, int w, int h, bool up, bool changed);

}
}
