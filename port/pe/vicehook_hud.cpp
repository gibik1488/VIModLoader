#include "../../host/core/world_lists.h"
#include "../../host/ui/decor.h"
#include "../../host/ui/pad.h"
#include "labels.h"
#include "thread.h"
#include "vicehook.h"
#include "vicehook_hud.h"

extern "C" {
int gameInView();
void drawImage(int id, float x, float y, float w, float h, float opacity);
}

namespace vp {
namespace pe {
namespace {
using namespace ui;

constexpr uint32_t kWhite = ~0u, kPanel = 0x0A0C12D8, kGold = 0xFFD27AFF, kDim = 0xC8CCD6FF, kChosen = 0xFFFFFFE6, kInk = 0x101216FF;
constexpr size_t kShort = kHudText, kLong = 511;

bool plain(const char* s, size_t most, bool lines = false) {
    if (!good_text(s, most)) return false;
    for (; *s; s++)
        if (static_cast<uint8_t>(*s) < 0x20 ? !(lines && *s == '\n') : *s == 0x7F) return false;
    return true;
}
TextStyle style(float size, uint32_t rgba, int align, int fit) {
    TextStyle s = {};
    s.size = sizeof s, s.text_size = size, s.rgba = rgba, s.align = align, s.fit = fit;
    s.shadow_x = s.shadow_y = 0.0015f, s.shadow_rgba = 0xC0;
    return s;
}

enum class Place { None, Objective, Subtitle, Hint, Tip, Toast, Card, Big, Banner };
struct Message { Place place; uint32_t id, since, ms; char *title, *text; int image; };
constexpr int kMost = 24;
Message g_messages[kMost];
uint32_t g_next = 1;
int g_subtitles;

void drop(Message& m) { free(m.title), free(m.text), m = {}; }
Message* message_of(Place place, uint32_t id) {
    for (Message& m : g_messages)
        if (m.place == place && place != Place::None && (!id || m.id == id)) return &m;
    return nullptr;
}
uint32_t show(Place place, const char* title, const char* text, uint32_t ms, int image = -1) {
    if (place == Place::Objective || place == Place::Hint)
        if (Message* const old = message_of(place, 0)) drop(*old);
    Message* to = nullptr;
    for (Message& m : g_messages)
        if (m.place == Place::None && !to) to = &m;
    char* const kept = to ? keep_text(text) : nullptr;
    if (!kept) return 0;
    *to = {place, g_next++, host_ms(), ms, title && *title ? keep_text(title) : nullptr, kept, image};
    return to->id;
}
bool take_down(Place place, uint32_t id) {
    Message* const m = id ? message_of(place, id) : nullptr;
    return m ? drop(*m), true : false;
}
bool seconds_ok(float s) { return s > 0.f && s <= 60.f; }
float screen_shape() {
    float w, h;
    return host_screen(&w, &h), w / h;
}
uint32_t in_ms(float s) { return static_cast<uint32_t>(s * 1000.f) + 1; }

int objective(const char* text, int ms) { return tick_thread() && plain(text, kShort) && ms >= 0 && ms <= 60000 && show(Place::Objective, nullptr, text, static_cast<uint32_t>(ms)); }
int objective_clear() {
    Message* const m = tick_thread() ? message_of(Place::Objective, 0) : nullptr;
    return m ? drop(*m), 1 : 0;
}
int objective_get(char* out, int cap) {
    const Message* const m = message_of(Place::Objective, 0);
    return give_text(m ? m->text : "", out, cap);
}
int hint(const char* title, const char* body, float seconds) {
    if (!tick_thread() || !plain(body, kShort) || (title && *title && !plain(title, kShort)) || !seconds_ok(seconds)) return 0;
    return static_cast<int>(show(Place::Hint, title, body, in_ms(seconds)));
}
void hint_clear(int id) { take_down(Place::Hint, static_cast<uint32_t>(id)); }
int message_status(int id) { return id && message_of(Place::Hint, static_cast<uint32_t>(id)) ? 1 : 0; }
uint32_t subtitle(const char* text, int ms) {
    const uint32_t id = tick_thread() && plain(text, kLong) && ms >= 1 && ms <= 30000 ? show(Place::Subtitle, nullptr, text, static_cast<uint32_t>(ms)) : 0;
    return g_subtitles += id != 0, id;
}
int subtitle_clear(uint32_t id) { return take_down(Place::Subtitle, id); }
int subtitle_count() { return g_subtitles; }
enum { kTip = 4, kToast = 11 };
int notice(int kind, const char* text, float seconds) {
    if (!tick_thread() || (kind != kTip && kind != kToast) || !plain(text, kShort) || !seconds_ok(seconds)) return 0;
    return static_cast<int>(show(kind == kTip ? Place::Tip : Place::Toast, nullptr, text, in_ms(seconds)));
}
void notice_clear(int kind, int id) { take_down(kind == kTip ? Place::Tip : kind == kToast ? Place::Toast : Place::None, static_cast<uint32_t>(id)); }

struct Prompt { int id; uint32_t action; char* text; };
constexpr int kMostPrompts = 16;
Prompt g_prompts[kMostPrompts];
constexpr uint32_t kContextA = 0x5181713D;
constexpr uint32_t hash(const char* s) {
    uint32_t h = 0;
    for (; *s; s++) h += static_cast<uint8_t>(*s >= 'A' && *s <= 'Z' ? *s + 32 : *s), h += h << 10, h ^= h >> 6;
    h += h << 3, h ^= h >> 11;
    return h + (h << 15);
}
static_assert(hash("INPUT_CONTEXT_A") == kContextA, "el boton de hudPrompt");
struct ActionButton { uint32_t action; const char* name; };
constexpr ActionButton kActions[] = {{kContextA, "X"}, {hash("INPUT_CONTEXT_B"), "Circle"}, {hash("INPUT_CONTEXT_X"), "Square"}, {hash("INPUT_CONTEXT_Y"), "Triangle"}};
const char* button_of(uint32_t action) {
    for (const ActionButton& b : kActions)
        if (b.action == action) return b.name;
    return nullptr;
}
Prompt* prompt_of(int id) {
    for (Prompt& p : g_prompts)
        if (id && p.id == id) return &p;
    return nullptr;
}
int prompt_for(const char* text, uint32_t action) {
    if (!tick_thread() || !plain(text, kShort) || !action || !button_of(action)) return 0;
    for (Prompt& p : g_prompts) {
        if (p.id) continue;
        char* const kept = keep_text(text);
        if (!kept) return 0;
        p = {static_cast<int>(g_next++), action, kept};
        return p.id;
    }
    return 0;
}
int prompt(const char* text) { return prompt_for(text, kContextA); }
int prompt_pressed(int id) {
    constexpr uint64_t kJustPressed = 0xE224B6D0A7FBE8EFull;
    const Prompt* const p = tick_thread() ? prompt_of(id) : nullptr;
    return p && (ask(kJustPressed, 0, p->action)[0] & 0xff);
}
int prompt_shown(int id) { return prompt_of(id) != nullptr; }
void prompt_delete(int id) {
    if (Prompt* const p = prompt_of(id)) free(p->text), *p = {};
}

constexpr int kPages = 8, kButtons = 4;
constexpr size_t kHeading = 127, kBody = kHudBody, kButton = 63;
struct Page {
    int id, count, chosen, pressed;
    bool up;
    char *heading, *body;
    char button[kHudButtons][kShort + 1];
};
Page g_pages[kPages];
int g_next_page = 1;
uint32_t g_was;

Page* page_of(int id) {
    for (Page& p : g_pages)
        if (id && p.id == id) return &p;
    return nullptr;
}
bool split(const char* all, Page* to) {
    to->count = 0;
    for (;;) {
        size_t n = 0;
        while (all[n] && all[n] != '\n') n++;
        if (n == 0 || n > kButton || to->count == kButtons) return false;
        for (size_t i = 0; i < n; i++)
            if (static_cast<uint8_t>(all[i]) < 0x20 || all[i] == 0x7F) return false;
        memcpy(to->button[to->count], all, n), to->button[to->count++][n] = 0;
        if (!all[n]) return true;
        all += n + 1;
    }
}
void page_drop(Page& p) { free(p.heading), free(p.body), p = {}; }
bool take(const char* const* buttons, int count, Page* to) {
    if (count < 0 || count > kHudButtons || (count && !buttons)) return false;
    for (int i = 0; i < count; i++) {
        if (!plain(buttons[i], kShort)) return false;
        strcpy(to->button[i], buttons[i]);
    }
    return to->count = count, true;
}
int page_open(const char* heading, const char* body, Page now) {
    Page* to = nullptr;
    for (Page& p : g_pages)
        if (!p.id && !to) to = &p;
    for (Page& p : g_pages)
        if (!to || (to->id && !p.up && !p.pressed && p.id < to->id)) to = !p.up && !p.pressed ? &p : to;
    now.heading = keep_text(heading), now.body = keep_text(body);
    if (!to || !now.heading || !now.body) return page_drop(now), 0;
    page_drop(*to);
    now.id = g_next_page++, now.up = true;
    *to = now;
    return now.id;
}
int alert_open(const char* heading, const char* body, const char* buttons) {
    Page now = {};
    if (!tick_thread() || !plain(heading, kHeading) || !plain(body, kBody, true) || !split(buttons && *buttons ? buttons : "Back", &now)) return 0;
    return page_open(heading, body, now);
}
int page_change(int id, const char* heading, const char* body, const Page* fresh) {
    Page* const p = page_of(id);
    if (!p) return 0;
    char *const head = heading ? keep_text(heading) : nullptr, *const text = keep_text(body);
    if (!text || (heading && !head)) return free(head), free(text), 0;
    if (head) free(p->heading), p->heading = head;
    free(p->body), p->body = text;
    if (fresh) memcpy(p->button, fresh->button, sizeof p->button), p->count = fresh->count, p->chosen = 0;
    p->up = true;
    return 1;
}
int alert_update(int id, const char* heading, const char* body, const char* buttons) {
    Page fresh = {};
    if (!tick_thread() || (heading && !plain(heading, kHeading)) || !plain(body, kBody, true) || (buttons && !split(buttons, &fresh))) return 0;
    return page_change(id, heading, body, buttons ? &fresh : nullptr);
}
int alert_poll(int id) {
    Page* const p = page_of(id);
    if (!p) return -1;
    const int was = p->pressed;
    return p->pressed = 0, was;
}
int alert_state(int id) {
    const Page* const p = page_of(id);
    return p ? (p->up ? 1 : 0) | (p->pressed ? 2 : 0) : -1;
}
int alert_close(int id) {
    Page* const p = page_of(id);
    return p ? page_drop(*p), 1 : 0;
}

void draw_page(Page& p, uint32_t fresh) {
    const float w = 0.44f, x = 0.5f - w / 2, y = 0.26f, row = 0.05f, body = 0.32f, h = 0.12f + body + row * static_cast<float>(p.count);
    if (p.count && (fresh & kPadUp)) p.chosen = (p.chosen + p.count - 1) % p.count;
    if (p.count && (fresh & kPadDown)) p.chosen = (p.chosen + 1) % p.count;
    host_rect(0.f, 0.f, 1.f, 1.f, 0x00000099);
    decor_gradient(x, y, w, h, kPanel | 0xF4, kPanel | 0xF4, false, 0.012f, 0.f);
    text_drawn(p.heading, x + 0.02f, y + 0.025f, w - 0.04f, 0.05f, style(0.034f, kGold, 0, kFitShrink));
    text_drawn(p.body, x + 0.02f, y + 0.085f, w - 0.04f, body, style(0.023f, kWhite, 0, kFitShrink));
    for (int i = 0; i < p.count; i++) {
        const float at = y + 0.1f + body + row * static_cast<float>(i);
        const bool on = i == p.chosen;
        if (on) decor_gradient(x + 0.015f, at, w - 0.03f, row - 0.008f, kChosen, kChosen, false, 0.006f, 0.f);
        host_text(p.button[i], x + 0.025f, at + 0.009f, 0.023f, on ? kInk : kDim, 0);
    }
    if (p.count && (fresh & kPadCross)) p.pressed = p.chosen + 1, p.up = false;
    else if ((fresh & kPadCircle) && p.count == 1) p.pressed = 1, p.up = false;
}

int rows_of(const char* text, float size, float w, int most) {
    const float whole = host_text_width(text, size);
    const int n = whole <= w ? 1 : 1 + static_cast<int>(whole * 1.06f / w);
    return n < most ? n : most;
}
void boxed(const Message& m, float* y) {
    constexpr int kRows = 6;
    constexpr float kRow = 0.026f, w = 0.24f, x = 0.018f, kPhoto = 0.05f;
    const float wide = m.image >= 0 ? kPhoto + 0.01f : 0.f, room = w - 0.02f - wide, left = x + 0.01f + wide;
    const float text = kRow * static_cast<float>(rows_of(m.text, 0.02f, room, kRows)), lead = m.title ? 0.045f : 0.012f;
    const float tall = lead + text + 0.012f, photo = kPhoto * screen_shape(), h = m.image >= 0 && tall < photo + 0.02f ? photo + 0.02f : tall;
    decor_gradient(x, *y, w, h, kPanel, kPanel, false, 0.008f, 0.f);
    if (m.image >= 0) ::drawImage(m.image, x + 0.008f, *y + 0.01f, kPhoto, photo, 1.f);
    if (m.title) text_drawn(m.title, left, *y + 0.01f, room, 0.03f, style(0.022f, kGold, 0, kFitShrink));
    text_drawn(m.text, left, *y + lead, room, text + 0.006f, style(0.02f, kWhite, 0, kFitShrink));
    *y += h + 0.01f;
}
void centred(const Message& m) {
    const bool big = m.place == Place::Big;
    constexpr float w = 0.46f, x = 0.5f - w / 2;
    const float size = big ? 0.062f : 0.046f, line = big ? 0.028f : 0.025f, row = line * 1.3f;
    const char *const head = m.title ? m.title : m.text, *const under = m.title ? m.text : nullptr;
    const float text = under ? row * static_cast<float>(rows_of(under, line, w - 0.04f, 4)) : 0.f;
    const float photo = m.image >= 0 ? 0.12f : 0.f, h = 0.036f + size * 1.25f + text + photo;
    float y = big ? 0.14f : 0.07f;
    decor_gradient(x, y, w, h, kPanel, kPanel, false, 0.01f, 0.f);
    if (m.image >= 0) ::drawImage(m.image, 0.5f - photo / screen_shape() / 2, y + 0.012f, photo / screen_shape(), photo, 1.f);
    y += 0.014f + photo;
    text_drawn(head, x + 0.02f, y, w - 0.04f, size * 1.3f, style(size, kGold, 1, kFitShrink));
    if (under) text_drawn(under, x + 0.02f, y + size * 1.3f, w - 0.04f, text + 0.008f, style(line, kWhite, 1, kFitShrink));
}
void every_frame() {
    labels_frame();
    const uint32_t now = host_ms(), pad = host_pad(), fresh = pad & ~g_was;
    g_was = pad;
    float left = 0.04f, low = 0.93f;
    const bool seen = ::gameInView();
    const Message* top = nullptr;
    for (Message& m : g_messages) {
        if (m.place == Place::None) continue;
        if (m.ms && now - m.since >= m.ms) { drop(m); continue; }
        if (!seen) continue;
        if (m.place == Place::Objective || m.place == Place::Subtitle) {
            const bool main = m.place == Place::Objective;
            text_drawn(m.text, 0.2f, low - 0.03f, 0.6f, 0.f, style(main ? 0.028f : 0.026f, main ? kGold : kWhite, 1, kFitLine));
            low -= 0.036f;
        } else if (m.place == Place::Big || m.place == Place::Banner) {
            if (!top || m.id > top->id) top = &m;
        } else {
            boxed(m, &left);
        }
    }
    if (top) centred(*top);
    float y = 0.9f;
    for (const Prompt& p : g_prompts) {
        if (!p.id || !seen) continue;
        const char* const button = button_of(p.action);
        const float text = host_text_width(p.text, 0.024f), sign = host_text_width(button, 0.024f), x = 0.97f - text;
        decor_gradient(x - sign - 0.02f, y - 0.008f, text + sign + 0.03f, 0.042f, kPanel, kPanel, false, 0.008f, 0.f);
        host_text(button, x - sign - 0.008f, y, 0.024f, kGold, 0), host_text(p.text, x, y, 0.024f, kWhite, 0);
        y -= 0.05f;
    }
    for (int i = kPages; i-- > 0;) {
        if (!g_pages[i].up) continue;
        const bool asks = g_pages[i].count > 0;
        draw_page(g_pages[i], fresh);
        if (asks) host_hide_pad(~0u);
        break;
    }
}

int label_get(uint32_t label, char* out, int cap) {
    const char* const text = tick_thread() ? game_label(label) : nullptr;
    return give_text(text ? text : "", out, cap);
}

int label_put(uint32_t label, const char* text) {
    constexpr uint32_t kHookMs = 1000;
    if (label && text && labels_ready() == Labels::Wait) thread_wait([](void*) { return labels_ready() != Labels::Wait; }, nullptr, kHookMs);
    return label_set(label, text);
}
void label_back(uint32_t label) { label_clear(label); }

bool can(const char* name) { return (strcmp(name, "textLabelSet") && strcmp(name, "textLabelClear")) || labels_ready() != Labels::Never; }

const Row kRows[] = {
    VP_ROW_AS("textLabelGet", label_get), VP_ROW_AS("textLabelSet", label_put), VP_ROW_AS("textLabelClear", label_back),
    VP_ROW_AS("hudObjective", objective), VP_ROW_AS("hudObjectiveClear", objective_clear), VP_ROW_AS("hudObjectiveGet", objective_get),
    VP_ROW_AS("hudHint", hint), VP_ROW_AS("hudHintClear", hint_clear), VP_ROW_AS("hudMessageStatus", message_status), VP_ROW_AS("hudSubtitle", subtitle),
    VP_ROW_AS("hudSubtitleClear", subtitle_clear), VP_ROW_AS("hudSubtitleCount", subtitle_count), VP_ROW_AS("hudNotice", notice),
    VP_ROW_AS("hudNoticeClear", notice_clear), VP_ROW_AS("hudPrompt", prompt), VP_ROW_AS("hudPromptFor", prompt_for),
    VP_ROW_AS("hudPromptPressed", prompt_pressed), VP_ROW_AS("hudPromptShown", prompt_shown), VP_ROW_AS("hudPromptDelete", prompt_delete),
    VP_ROW_AS("alertOpen", alert_open), VP_ROW_AS("alertUpdate", alert_update), VP_ROW_AS("alertPoll", alert_poll), VP_ROW_AS("alertState", alert_state),
    VP_ROW_AS("alertClose", alert_close),
};
}

const Family kHudFamily = {table_of(kRows), &can, &every_frame};

bool hud_plain(const char* s, size_t most, bool lines) { return plain(s, most, lines); }
uint32_t hud_notice(Notice kind, const NoticeWords& w, uint32_t ms) {
    static constexpr Place kPlaces[] = {Place::Tip, Place::Toast, Place::Card, Place::Big, Place::Banner, Place::Big};
    const bool both = w.title && *w.title && w.text && *w.text;
    const char* const only = w.text && *w.text ? w.text : w.title;
    return tick_thread() ? show(kPlaces[static_cast<int>(kind)], both ? w.title : nullptr, only, ms, w.image) : 0;
}
bool hud_notice_drop(uint32_t id) {
    for (const Place p : {Place::Tip, Place::Toast, Place::Card, Place::Big, Place::Banner})
        if (take_down(p, id)) return true;
    return false;
}
int hud_page(const char* heading, const char* body, const char* const* buttons, int count) {
    Page now = {};
    return tick_thread() && plain(heading, kShort) && plain(body, kBody, true) && take(buttons, count, &now) ? page_open(heading, body, now) : 0;
}
bool hud_page_change(int id, const char* heading, const char* body, const char* const* buttons, int count) {
    Page fresh = {};
    const bool other = buttons || count;
    if (!tick_thread() || (heading && !plain(heading, kShort)) || !plain(body, kBody, true) || (other && !take(buttons, count, &fresh))) return false;
    return page_change(id, heading, body, other ? &fresh : nullptr) != 0;
}
int hud_page_pressed(int id) { return alert_poll(id); }
bool hud_page_close(int id) { return alert_close(id) != 0; }

}
}
