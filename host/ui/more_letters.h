#pragma once
#include <stddef.h>
#include <stdint.h>

#include "font.h"
#include "ui_natives.h"

namespace vp {
namespace ui {

struct LetterSource {
    int (*ask)(const uint32_t* wants);
    int (*look)(int ticket, const void** out);
    void (*drop)(int ticket);
};
void more_letters_install(const LetterSource& source, SpriteTex tex);
void more_letters_sync(TexLookup lookup);

constexpr int kMoreNone = -1;
int more_letters_find(uint32_t code);
int more_letters_width(int letter);
int more_letters_advance(int letter);
void more_letters_corner(int letter, float* u, float* v);
uint8_t more_letters_alpha(int letter, int x, int y);
bool more_letters_drawn(int letter);
SpriteTex more_letters_texture();
constexpr int kMoreSide = 1024;
uint32_t more_letters_changes();

void more_letters_reset();

}
}
