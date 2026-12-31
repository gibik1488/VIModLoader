#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct ViseGlyph { uint32_t code; uint16_t u, v, w, h; int16_t left, advance; };
struct ViseFace {
    const char* face;
    uint32_t size;
    int32_t line, ascent, descent, pad, cap_top, cap;
    uint32_t count;
    const ViseGlyph* glyphs;
};
struct ViseShape;
struct ViseAtlas {
    uint64_t key;
    uint32_t hash;
    uint32_t width, height;
    uint32_t face_count;
    const ViseFace* faces;
    uint32_t shape_count;
    const ViseShape* shapes;
    uint32_t icon_count;
    const ViseShape* icons;
};
static_assert(sizeof(ViseGlyph) == 0x10 && sizeof(ViseFace) == 0x30 && sizeof(ViseAtlas) == 0x40, "como los lee vise-luau.asi 1.1.0");

const ViseAtlas* vise_atlas();
void vise_atlas_frame();

}
}
