#pragma once
#include <stddef.h>

namespace vp {
namespace pe {

void vise_log_start();
void vise_log_line(const char* level, const char* text, size_t size);
void vise_log_frame();

}
}
