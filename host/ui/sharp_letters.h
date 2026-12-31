#pragma once
#include <stddef.h>
#include <stdint.h>

#include "font.h"
#include "ui_natives.h"

namespace vp {
namespace ui {

struct SharpInk {
    int x, y, w, h;
    const uint8_t* cover;
};
using SharpDraw = bool (*)(uint32_t code, int em, SharpInk* out);

void sharp_letters_install(SharpDraw draw, SpriteTex tex);
void sharp_letters_sync(TexLookup lookup);
bool sharp_letter(int glyph, float scale, float aspect, Glyph* out);
SpriteTex sharp_letters_texture();

constexpr int kSharpSide = 1024;
constexpr size_t kSharpCodeAt = 12;
constexpr int kSharpPerDraw = 6;
constexpr int kSharpRest = 900;
void sharp_letters_reset();

}
}
