// Based on VISE (MIT). See THIRD-PARTY.md.
#include <string.h>

#include "vicehook.h"
#include "vicehook_hud.h"
#include "vise_gameui.h"
#include "vise_pictures.h"

namespace vp {
namespace pe {
namespace {

constexpr int kAnswers = 4, kNotices = 32, kGroups = 8, kPrompts = 16;
constexpr float kSecondsMost = 60.f;
constexpr uint32_t kActions[kAnswers] = {0x5181713D, 0xE3BF959B, 0xD51B784F, 0x3B24C470};

enum class Shows : uint8_t { Both, Title, Text };
struct Kind { int32_t type; Notice look; float seconds; Shows shows; };
constexpr Kind kKinds[] = {
    {0, Notice::Banner, 4.f, Shows::Title}, {1, Notice::Big, 4.f, Shows::Both},    {3, Notice::Toast, 4.f, Shows::Text},
    {4, Notice::Tip, 7.5f, Shows::Text},    {6, Notice::Toast, 4.f, Shows::Text},  {7, Notice::Choice, 8.f, Shows::Both},
    {8, Notice::Card, 4.f, Shows::Both},    {11, Notice::Toast, 5.f, Shows::Text}, {12, Notice::Card, 5.f, Shows::Both}};
constexpr int32_t kFriendly[] = {4, 11, 0, 1, 12, 7};
constexpr int32_t kChoice = 7, kCardType = 12, kBannerType = 0;

struct Buttons { uint32_t count; int id[kAnswers]; };
struct Posted { uint32_t id; int32_t type; Buttons asks; };
struct Group { uint32_t id; Buttons asks; };
Posted g_posted[kNotices];
Group g_groups[kGroups];
int g_prompts[kPrompts];
uint32_t g_last_group;

bool blank_or_plain(const char* s) { return !s || !*s || hud_plain(s, kHudText); }
int put_prompt(const char* text, uint32_t action) {
    static const auto put = vicehook_fn<int, const char*, uint32_t>("hudPromptFor");
    return put(text, action);
}
void drop_prompt(int id) {
    static const auto drop = vicehook_fn<void, int>("hudPromptDelete");
    drop(id);
}
bool pressed(int id) {
    static const auto ask = vicehook_fn<int, int>("hudPromptPressed");
    return ask(id) != 0;
}
void drop_all(Buttons* b) {
    for (uint32_t i = 0; i < b->count; i++) drop_prompt(b->id[i]);
    *b = {};
}
vise_status_t put_all(const char* lead, const char* const* words, uint32_t count, Buttons* out) {
    *out = {};
    for (uint32_t i = 0; i < count; i++) {
        char label[kHudText + 1];
        const size_t before = lead && *lead ? strlen(lead) + 1 : 0;
        const bool good = hud_plain(words[i], kHudText) && before + strlen(words[i]) <= kHudText;
        if (!good) return drop_all(out), VISE_ERR_INVALID_ARG;
        if (before) memcpy(label, lead, before - 1), label[before - 1] = ' ';
        strcpy(label + before, words[i]);
        const int id = put_prompt(label, kActions[i]);
        if (!id) return drop_all(out), VISE_ERR_OUT_OF_MEMORY;
        out->id[out->count++] = id;
    }
    return VISE_OK;
}
int32_t answered(Buttons* b) {
    for (uint32_t i = 0; i < b->count; i++)
        if (pressed(b->id[i])) return drop_all(b), static_cast<int32_t>(i) + 1;
    return 0;
}

Posted* posted(uint32_t id) {
    for (Posted& p : g_posted)
        if (id && p.id == id) return &p;
    return nullptr;
}
void remember(const Posted& now) {
    int at = 0;
    while (at < kNotices - 1 && g_posted[at].id && g_posted[at].asks.count) at++;
    drop_all(&g_posted[at].asks);
    memmove(&g_posted[at], &g_posted[at + 1], static_cast<size_t>(kNotices - 1 - at) * sizeof(Posted));
    g_posted[kNotices - 1] = now;
}
VISE_CALL vise_status_t hud(void*, int32_t type, const char* title, const char* body, uint64_t picture, float seconds, const char* const* answers, uint32_t count,
                            uint32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    const Kind* kind = nullptr;
    for (const Kind& k : kKinds)
        if (k.type == type) kind = &k;
    if (!kind) return VISE_ERR_NOT_SUPPORTED;
    const bool has_title = title && *title, has_body = body && *body, words = has_title || has_body;
    if (!words || !blank_or_plain(title) || !blank_or_plain(body) || !(seconds <= kSecondsMost)) return VISE_ERR_INVALID_ARG;
    if (count && (type != kChoice || !answers || count > kAnswers)) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Posted now = {0, type, {}};
    const vise_status_t asked = put_all(nullptr, answers, count, &now.asks);
    if (asked != VISE_OK) return asked;
    const float shown = seconds > 0.f ? seconds : kind->seconds;
    const int image = type == kCardType || type == kBannerType ? vise_picture_image(picture) : -1;
    if (kind->shows == Shows::Title && has_title) body = nullptr;
    if (kind->shows == Shows::Text && has_body) title = nullptr;
    now.id = hud_notice(kind->look, {title, body, image}, static_cast<uint32_t>(shown * 1000.f) + 1);
    if (!now.id) return drop_all(&now.asks), VISE_ERR_OUT_OF_MEMORY;
    remember(now);
    return *out = now.id, VISE_OK;
}
VISE_CALL vise_status_t show(void* ctx, int32_t kind, const char* title, const char* body, uint64_t picture, float seconds, const char* const* answers, uint32_t count,
                             uint32_t* out) {
    if (kind < 0 || kind >= static_cast<int32_t>(sizeof kFriendly / sizeof *kFriendly)) return VISE_ERR_NOT_SUPPORTED;
    return hud(ctx, kFriendly[kind], title, body, picture, seconds, answers, count, out);
}
VISE_CALL vise_status_t cancel(void*, uint32_t id) {
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Posted* const p = posted(id);
    if (!p) return VISE_ERR_NOT_FOUND;
    hud_notice_drop(id);
    drop_all(&p->asks);
    return *p = {}, VISE_OK;
}
VISE_CALL vise_status_t hud_poll(void*, uint32_t id, int32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Posted* const p = posted(id);
    if (!p) return VISE_ERR_NOT_FOUND;
    if (p->type != kChoice) return VISE_ERR_NOT_SUPPORTED;
    return *out = answered(&p->asks), VISE_OK;
}

int* prompt_at(uint32_t id) {
    for (int& p : g_prompts)
        if (id && p == static_cast<int>(id)) return &p;
    return nullptr;
}
VISE_CALL vise_status_t prompt_for(void*, const char* text, uint32_t action, uint32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!hud_plain(text, kHudText) || !action) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    for (int& p : g_prompts) {
        if (p) continue;
        p = put_prompt(text, action);
        return p ? (*out = static_cast<uint32_t>(p), VISE_OK) : VISE_ERR_NOT_SUPPORTED;
    }
    return VISE_ERR_OUT_OF_MEMORY;
}
VISE_CALL vise_status_t prompt(void* ctx, const char* text, uint32_t* out) { return prompt_for(ctx, text, kActions[0], out); }
VISE_CALL vise_status_t prompt_pressed(void*, uint32_t id, int32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    return prompt_at(id) ? (*out = pressed(static_cast<int>(id)), VISE_OK) : VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t prompt_shown(void*, uint32_t id, int32_t* out) {
    if (!out || !id) return VISE_ERR_INVALID_ARG;
    *out = prompt_at(id) != nullptr;
    return *out ? VISE_OK : VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t prompt_hide(void*, uint32_t id) {
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    int* const p = prompt_at(id);
    if (!p) return VISE_ERR_NOT_FOUND;
    return drop_prompt(*p), *p = 0, VISE_OK;
}

Group* group_of(uint32_t id) {
    for (Group& g : g_groups)
        if (id && g.id == id) return &g;
    return nullptr;
}
VISE_CALL vise_status_t group(void*, const char* heading, const char* const* choices, uint32_t count, uint32_t* out) {
    if (!out || !choices || !count || count > kAnswers || !blank_or_plain(heading)) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    for (Group& g : g_groups) {
        if (g.id) continue;
        const vise_status_t s = put_all(heading, choices, count, &g.asks);
        if (s == VISE_OK) *out = g.id = ++g_last_group;
        return s;
    }
    return VISE_ERR_OUT_OF_MEMORY;
}
VISE_CALL vise_status_t group_poll(void*, uint32_t id, int32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Group* const g = group_of(id);
    if (!g) return VISE_ERR_NOT_FOUND;
    if ((*out = answered(&g->asks)) != 0) *g = {};
    return VISE_OK;
}
VISE_CALL vise_status_t group_close(void*, uint32_t id) {
    if (!id) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Group* const g = group_of(id);
    if (!g) return VISE_ERR_NOT_FOUND;
    return drop_all(&g->asks), *g = {}, VISE_OK;
}

constexpr uint32_t kPriorityMost = 255, kBackgroundMost = 6;
bool good_page(const char* body, const char* const* buttons, uint32_t count) {
    if (!hud_plain(body, kHudBody, true) || count > static_cast<uint32_t>(kHudButtons) || (count && !buttons)) return false;
    for (uint32_t i = 0; i < count; i++)
        if (!hud_plain(buttons[i], kHudText)) return false;
    return true;
}
VISE_CALL vise_status_t page(void*, const char* heading, const char* body, const char* const* buttons, uint32_t count, uint32_t priority, uint32_t background,
                             uint64_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!hud_plain(heading, kHudText) || !good_page(body, buttons, count) || priority > kPriorityMost || background > kBackgroundMost) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    const int id = hud_page(heading, body, buttons, static_cast<int>(count));
    return id ? (*out = static_cast<uint64_t>(id), VISE_OK) : VISE_ERR_OUT_OF_MEMORY;
}
int page_id(uint64_t page) { return page <= INT32_MAX ? static_cast<int>(page) : 0; }
VISE_CALL vise_status_t page_close(void*, uint64_t page) {
    if (!page) return VISE_ERR_INVALID_ARG;
    return hud_page_close(page_id(page)) ? VISE_OK : VISE_ERR_NOT_FOUND;
}
vise_status_t change(uint64_t page, const char* heading, const char* body, const char* const* buttons, uint32_t count) {
    if (!page || !blank_or_plain(heading) || !good_page(body, buttons, count)) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    return hud_page_change(page_id(page), heading && *heading ? heading : nullptr, body, buttons, static_cast<int>(count)) ? VISE_OK : VISE_ERR_NOT_FOUND;
}
VISE_CALL vise_status_t page_update(void*, uint64_t page, const char* heading, const char* body) { return change(page, heading, body, nullptr, 0); }
VISE_CALL vise_status_t page_buttons(void*, uint64_t page, const char* heading, const char* body, const char* const* buttons, uint32_t count) {
    static const char* const kNone[] = {nullptr};
    return change(page, heading, body, buttons ? buttons : kNone, count);
}
VISE_CALL vise_status_t page_poll(void*, uint64_t page, int32_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!page) return VISE_ERR_INVALID_ARG;
    const int button = hud_page_pressed(page_id(page));
    return button < 0 ? VISE_ERR_NOT_FOUND : (*out = button, VISE_OK);
}

constexpr uint32_t kPhoneCells = 5, kPhoneMs = 4000, kPhoneMsMost = 60000;
const char* words_in(uint64_t cell) { return reinterpret_cast<const char*>(cell); }

}

vise_status_t vise_phone_notify(vise_native_ctx_v1* c) {
    if (c->arg_count < kPhoneCells) return VISE_ERR_INVALID_ARG;
    const char *const who = words_in(c->args[1]), *const title = words_in(c->args[2]), *const text = words_in(c->args[3]);
    const uint64_t image = c->arg_count > 5 ? c->args[5] : 0;
    const uint32_t ms = c->arg_count > 6 ? static_cast<uint32_t>(c->args[6]) : 0;
    if (!blank_or_plain(who) || !blank_or_plain(title) || !hud_plain(text, kHudText) || ms > kPhoneMsMost) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    const char* const head = title && *title ? title : who && *who ? who : "Phone";
    c->returns[0] = hud_notice(Notice::Card, {head, text, vise_picture_image(image)}, ms ? ms : kPhoneMs);
    return c->return_count = 1, VISE_OK;
}
void vise_notice_fill(ViseGameUi* t) {
    t->notices = {&show, &cancel, &hud, &hud_poll, &prompt, &prompt_pressed, &prompt_hide, &group, &group_poll, &group_close, &page, &page_close, &page_update, &page_poll};
    t->page_buttons = &page_buttons, t->prompt_for = &prompt_for, t->prompt_shown = &prompt_shown;
}

}
}
