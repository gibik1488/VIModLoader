#include "../../host/ui/sharp_letters.h"

#include "../web/font.h"

extern "C" const uint8_t vp_letters_600[];

namespace vp {
namespace pe {

bool sharp_ink(uint32_t code, int em, ui::SharpInk* out) {
    static web::Mask* const mask = new web::Mask;
    *mask = web::Mask{};
    if (!web::font_mask(vp_letters_600, code, static_cast<float>(em), mask)) return false;
    *out = {mask->x, mask->y, mask->w, mask->h, mask->cover.data()};
    return true;
}

}
}
