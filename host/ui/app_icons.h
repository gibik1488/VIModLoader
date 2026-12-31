#pragma once
#include <stddef.h>
#include <stdint.h>

#include "dict_tail.h"
#include "ui_natives.h"

namespace vp {
namespace ui {

constexpr int kAppIconSide = 128, kAppIconMost = 16, kLentNames = 36;
constexpr uint32_t kAppIconBytes = kAppIconSide * kAppIconSide;
constexpr uint64_t kGreyIcon = 0x7F76'BAFA'77B6'7264ull;

constexpr int kPictureAsks = 2, kPictureSlots = 4;
struct PictureGame {
    uint64_t asks[kPictureAsks];
    struct { uint64_t at, fn; } slots[kPictureSlots];
    TailGame tail;
    bool (*in_use)(uint64_t name);
    bool (*there)(uint64_t name);
};

void app_icons_install(const PictureGame& game, void (*log)(const char*));
void app_icons_sheet(SpriteTex sheet);
void app_icons_memory(void* (*take)(size_t), void (*give)(void*));
uint64_t app_icon_add(const uint8_t blocks[kAppIconBytes]);
bool app_icons_ready();
bool app_icon_change(uint64_t name, const uint8_t blocks[kAppIconBytes]);
bool app_icon_there(uint64_t name);
bool app_icons_any();
void app_icons_frame(bool phone_out);
bool picture_swap(uint64_t name, SpriteTex with);
void picture_back(uint64_t name);

struct AppIconStats { uint32_t asked, given, grey; uint64_t writes; };
AppIconStats app_icons_stats();
void app_icons_reset();

}
}

extern "C" bool vp_picture_ask_0(uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b);
extern "C" bool vp_picture_ask_1(uint64_t piece, const uint64_t* message, uint64_t a, uint64_t b);
