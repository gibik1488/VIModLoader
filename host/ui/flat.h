#pragma once
#include <stddef.h>
#include <stdint.h>

#include "screen.h"
#include "surface.h"

namespace vp {
namespace ui {

struct FlatRun { size_t from, count; Box box; };
constexpr int kFlatW = 1920, kFlatH = 1080;

void flat_memory(void* (*take)(size_t), void (*give)(void*));
bool flat_find(const Elem* const* e, const int* cost, size_t n, FlatRun* out);
void flat_raster(const Elem* const* e, const FlatRun& run, ScreenSize size, uint32_t* px, int w, int h);
bool flat_update(const Elem* const* e, const FlatRun& run, ScreenSize size);
void flat_draw(SurfaceDraw draw);
void flat_rest();
void flat_reset();

}
}
