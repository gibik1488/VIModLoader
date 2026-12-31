#include "vise_gameui.h"

#include <stdio.h>
#include <string.h>

#include "../../host/core/events.h"
#include "../../host/core/phone.h"
#include "../../host/core/places.h"
#include "../rt/host_api.h"
#include "host_api.h"
#include "labels.h"
#include "thread.h"
#include "vicehook.h"
#include "vise_pictures.h"
#include "win.h"

namespace vp {
namespace pe {
namespace {

constexpr uint64_t kGrey = 0x7F76BAFA77B67264ull;
constexpr size_t kNameMost = 64;

struct App {
    char name[kNameMost];
    uint32_t tile, label;
    uint64_t icon;
    uint32_t picked;
    bool used, icon_on;
};
App g_apps[kPhoneApps];
bool g_listening;

uint32_t joaat(const char* t) {
    uint32_t h = 0;
    for (; *t; t++) h += static_cast<uint8_t>(*t >= 'A' && *t <= 'Z' ? *t + 32 : *t), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
bool good_name(const char* s) { return s && *s && strlen(s) < kNameMost; }
App* app_of(uint32_t id) { return id >= 1 && id <= kPhoneApps && g_apps[id - 1].used ? &g_apps[id - 1] : nullptr; }
uint32_t id_of(const App& a) { return static_cast<uint32_t>(&a - g_apps) + 1; }

void on_select(const char*, const char* json, void*) {
    if (!json || !strstr(json, "\"home\":true")) return;
    for (App& a : g_apps) {
        char mine[32];
        snprintf(mine, sizeof mine, "\"focused\":%u,", a.tile);
        if (a.used && strstr(json, mine)) a.picked++;
    }
}
bool place(App& a) {
    a.icon_on = a.icon && host_app_icons_ready();
    return phone_app_add(a.tile, a.icon_on ? a.icon : kGrey, a.label);
}

VISE_CALL vise_status_t status(void*, const char** out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = labels_ready() != Labels::Never ? "hud=ready prompt=ready page=ready phone=ready text=ready pictures=ready map=not_supported map_sprites=not_supported map_rows=not_supported"
                             : "hud=ready prompt=ready page=ready phone=ready text=not_supported pictures=ready map=not_supported map_sprites=not_supported map_rows=not_supported";
    return VISE_OK;
}
VISE_CALL vise_status_t app_add(void*, const char* name, const char* label, uint64_t picture, uint32_t* out) {
    if (!good_name(name) || !out) return VISE_ERR_INVALID_ARG;
    if (!tick_thread() || labels_ready() == Labels::Wait) return VISE_ERR_UNAVAILABLE;
    App* a = nullptr;
    for (App& have : g_apps)
        if (have.used && !strcmp(have.name, name)) a = &have;
    const bool fresh = !a;
    for (App& have : g_apps)
        if (!a && !have.used) a = &have;
    if (!a) return VISE_ERR_OUT_OF_MEMORY;
    if (!g_listening && !(g_listening = event_subscribe("phone_select", &on_select, nullptr) != 0)) return VISE_ERR_UNAVAILABLE;
    if (fresh) *a = App{}, strcpy(a->name, name), a->tile = joaat(name);
    a->icon = vise_picture_icon(picture);
    const char* const words = label && *label ? label : name;
    if (!a->label) a->label = label_key(words);
    else label_set(a->label, words);
    if (!place(*a)) {
        if (fresh && a->label) label_clear(a->label);
        if (fresh) *a = App{};
        return VISE_ERR_UNAVAILABLE;
    }
    a->used = true;
    *out = id_of(*a);
    return VISE_OK;
}
VISE_CALL vise_status_t app_remove(void*, uint32_t id) {
    App* const a = app_of(id);
    if (!a) return VISE_ERR_NOT_FOUND;
    if (!phone_app_remove(a->tile)) return VISE_ERR_UNAVAILABLE;
    if (a->label) label_clear(a->label);
    *a = App{};
    return VISE_OK;
}
VISE_CALL vise_status_t app_poll(void*, uint32_t id, uint32_t* out) {
    App* const a = app_of(id);
    if (!out) return VISE_ERR_INVALID_ARG;
    if (!a) return VISE_ERR_NOT_FOUND;
    *out = a->picked ? id : 0;
    if (a->picked) a->picked--;
    return VISE_OK;
}
VISE_CALL vise_status_t is_open(void*, uint32_t* out) { return out ? *out = phone_open(), VISE_OK : VISE_ERR_INVALID_ARG; }
VISE_CALL vise_status_t mission_flag(void*, uint32_t* out) {
    uint8_t now = 0;
    if (!out) return VISE_ERR_INVALID_ARG;
    if (!places_mission(&now)) return VISE_ERR_UNAVAILABLE;
    return *out = now != 0, VISE_OK;
}

VISE_CALL vise_status_t game_atlas(void*, const ViseAtlas** out, const char**) { return out ? *out = vise_atlas(), VISE_OK : VISE_ERR_INVALID_ARG; }

vise_status_t said(bool ok) {
    if (ok) return VISE_OK;
    const Labels now = labels_ready();
    return now == Labels::Ready ? VISE_ERR_OUT_OF_MEMORY : now == Labels::Wait ? VISE_ERR_UNAVAILABLE : VISE_ERR_NOT_SUPPORTED;
}
constexpr size_t kWordsMost = 255;
bool good_words(const char* s) { return s && *s && strlen(s) <= kWordsMost; }
VISE_CALL vise_status_t text_key(void*, const char* text, uint32_t* out) {
    if (!good_words(text) || !out) return VISE_ERR_INVALID_ARG;
    return said((*out = label_key(text)) != 0);
}
VISE_CALL vise_status_t text_key_release(void*, uint32_t hash) { return label_clear(hash) ? VISE_OK : VISE_ERR_NOT_FOUND; }
VISE_CALL vise_status_t text_set(void*, uint32_t hash, const char* text) {
    return !hash || !good_words(text) ? VISE_ERR_INVALID_ARG : said(label_set(hash, text));
}

ViseGameUi make_table() {
    ViseGameUi t = {};
    static int self;
    t.size = sizeof t, t.version = 1, t.ready = 1, t.ctx = &self;
    t.status = &status, t.app_add = &app_add, t.app_remove = &app_remove, t.app_poll = &app_poll, t.phone_open = &is_open, t.mission_flag = &mission_flag;
    vise_notice_fill(&t), vise_pictures_fill(&t);
    t.game_atlas = &game_atlas;
    t.text_key = &text_key, t.text_key_release = &text_key_release, t.text_set = &text_set, t.text_clear = &text_key_release, t.text_override = &text_set;
    return t;
}

}

const ViseGameUi* vise_gameui_table() {
    static const ViseGameUi t = make_table();
    return &t;
}
void vise_gameui_frame() {
    vise_atlas_frame();
    static bool asked;
    if (!asked) asked = true, labels_ready();
    for (App& a : g_apps)
        if (a.used && a.icon && !a.icon_on && host_app_icons_ready()) place(a);
}

}
}
