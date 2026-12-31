// Based on VISE (MIT). See THIRD-PARTY.md.
#pragma once
#include <stddef.h>

#include "abi.h"
#include "vise_abi.h"
#include "vise_atlas.h"

namespace vp {
namespace pe {

struct ViseNoticeSlots {
    VISE_CALL vise_status_t (*show)(void*, int32_t kind, const char* title, const char* body, uint64_t picture, float seconds, const char* const* answers,
                                    uint32_t count, uint32_t* out);
    VISE_CALL vise_status_t (*cancel)(void*, uint32_t id);
    VISE_CALL vise_status_t (*hud)(void*, int32_t type, const char* title, const char* body, uint64_t picture, float seconds, const char* const* answers,
                                   uint32_t count, uint32_t* out);
    VISE_CALL vise_status_t (*hud_poll)(void*, uint32_t id, int32_t* answer);
    VISE_CALL vise_status_t (*prompt)(void*, const char* text, uint32_t* out);
    VISE_CALL vise_status_t (*prompt_pressed)(void*, uint32_t id, int32_t* out);
    VISE_CALL vise_status_t (*prompt_hide)(void*, uint32_t id);
    VISE_CALL vise_status_t (*group)(void*, const char* heading, const char* const* choices, uint32_t count, uint32_t* out);
    VISE_CALL vise_status_t (*group_poll)(void*, uint32_t id, int32_t* choice);
    VISE_CALL vise_status_t (*group_close)(void*, uint32_t id);
    VISE_CALL vise_status_t (*page)(void*, const char* heading, const char* body, const char* const* buttons, uint32_t count, uint32_t priority,
                                    uint32_t background, uint64_t* out);
    VISE_CALL vise_status_t (*page_close)(void*, uint64_t page);
    VISE_CALL vise_status_t (*page_update)(void*, uint64_t page, const char* heading, const char* body);
    VISE_CALL vise_status_t (*page_poll)(void*, uint64_t page, int32_t* button);
};
static_assert(sizeof(ViseNoticeSlots) == 14 * 8, "de 0x20 a 0x90");

struct ViseGameUi {
    using Fn = void*;
    uint32_t size, version;
    uint32_t ready, reserved;
    void* ctx;
    VISE_CALL vise_status_t (*status)(void*, const char** out);
    ViseNoticeSlots notices;
    VISE_CALL vise_status_t (*app_add)(void*, const char* id, const char* label, uint64_t picture, uint32_t* out);
    VISE_CALL vise_status_t (*app_remove)(void*, uint32_t app);
    Fn phone[16];
    VISE_CALL vise_status_t (*picture_load)(void*, const char* path, const char* name, uint64_t* out);
    VISE_CALL vise_status_t (*picture_release)(void*, uint64_t picture);
    Fn bind;
    VISE_CALL vise_status_t (*game_atlas)(void*, const ViseAtlas** out, const char** why);
    Fn sets[2];
    VISE_CALL vise_status_t (*phone_open)(void*, uint32_t* out);
    Fn calls[5];
    VISE_CALL vise_status_t (*app_poll)(void*, uint32_t app, uint32_t* out);
    VISE_CALL vise_status_t (*mission_flag)(void*, uint32_t* out);
    Fn contacts[7];
    VISE_CALL vise_status_t (*page_buttons)(void*, uint64_t page, const char* heading, const char* body, const char* const* buttons, uint32_t count);
    VISE_CALL vise_status_t (*text_key)(void*, const char* text, uint32_t* out);
    VISE_CALL vise_status_t (*text_key_release)(void*, uint32_t hash);
    Fn calls_and_map[14];
    VISE_CALL vise_status_t (*picture_rgba)(void*, const char* name, uint32_t w, uint32_t h, const uint8_t* px, size_t bytes, uint64_t* out);
    Fn grid[2];
    VISE_CALL vise_status_t (*text_set)(void*, uint32_t hash, const char* text);
    VISE_CALL vise_status_t (*text_clear)(void*, uint32_t hash);
    Fn home[7];
    VISE_CALL vise_status_t (*prompt_for)(void*, const char* text, uint32_t action, uint32_t* out);
    VISE_CALL vise_status_t (*prompt_shown)(void*, uint32_t prompt, int32_t* out);
    VISE_CALL uint64_t (*picture_key)(void*, const char* name);
    Fn picture_source;
    VISE_CALL vise_status_t (*text_override)(void*, uint32_t hash, const char* text);
};
static_assert(offsetof(ViseGameUi, app_add) == 0x90 && offsetof(ViseGameUi, picture_load) == 0x120 && offsetof(ViseGameUi, game_atlas) == 0x138 && offsetof(ViseGameUi, phone_open) == 0x150 &&
              offsetof(ViseGameUi, app_poll) == 0x180 && offsetof(ViseGameUi, mission_flag) == 0x188 && offsetof(ViseGameUi, text_key) == 0x1D0 &&
              offsetof(ViseGameUi, text_set) == 0x268 && offsetof(ViseGameUi, notices) == 0x20 && offsetof(ViseGameUi, page_buttons) == 0x1C8 &&
              offsetof(ViseGameUi, picture_rgba) == 0x250 && offsetof(ViseGameUi, prompt_for) == 0x2B0 && offsetof(ViseGameUi, picture_key) == 0x2C0 &&
              offsetof(ViseGameUi, text_override) == 0x2D0 && offsetof(ViseGameUi, status) == 0x18, "como en VISE");

const ViseGameUi* vise_gameui_table();
void vise_notice_fill(ViseGameUi* t);
void vise_gameui_frame();

}
}
