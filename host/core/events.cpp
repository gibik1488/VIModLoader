#include "events.h"

#include <stdint.h>
#include <string.h>

#include "outside.h"

namespace vp {
namespace {

struct Subscriber {
    int id;
    char name[kEventName];
    EventHandler handler;
    void* ctx;
};
struct Event { uint32_t at, size, json; };

Subscriber g_subs[kEventSubscribers];
Event g_queue[kEventQueue];
int g_head, g_count, g_last_id;
#ifdef VP_STACKS_OUTSIDE
char* g_room;
bool room_ready() { return g_room || (g_room = static_cast<char*>(malloc(kEventRoom))); }
#else
char g_room[kEventRoom];
bool room_ready() { return true; }
#endif

int64_t place_for(size_t n) {
    if (n > kEventRoom) return -1;
    if (!g_count) return 0;
    const Event& last = g_queue[(g_head + g_count - 1) % kEventQueue];
    const size_t first = g_queue[g_head].at, end = last.at + last.size;
    if (last.at < first) return end + n <= first ? static_cast<int64_t>(end) : -1;
    if (end + n <= kEventRoom) return static_cast<int64_t>(end);
    return n <= first ? 0 : -1;
}

bool name_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == ':' || c == '.' || c == '-';
}

bool good_name(const char* s) {
    size_t n = 0;
    if (!s) return false;
    while (s[n] && name_char(s[n])) n++;
    return n > 0 && s[n] == '\0' && n < kEventName;
}

bool any(const char* s) { return s && s[0] == '*' && s[1] == '\0'; }

}

int event_subscribe(const char* name, EventHandler h, void* ctx) {
    if (!h || (!any(name) && !good_name(name))) return 0;
    for (Subscriber& s : g_subs) {
        if (s.id) continue;
        strncpy(s.name, name, kEventName - 1);
        s.name[kEventName - 1] = '\0';
        s.handler = h;
        s.ctx = ctx;
        return s.id = ++g_last_id;
    }
    return 0;
}

bool event_unsubscribe(int id) {
    for (Subscriber& s : g_subs) {
        if (id <= 0 || s.id != id) continue;
        s.id = 0;
        return true;
    }
    return false;
}

bool event_emit(const char* name, const char* json) {
    const char* text = json ? json : "null";
    if (!good_name(name) || g_count == kEventQueue) return false;
    const size_t named = strlen(name) + 1, size = strlen(text) + 1;
    if (size > kEventText) return false;
    const int64_t at = room_ready() ? place_for(named + size) : -1;
    if (at < 0) return false;
    memcpy(g_room + at, name, named);
    memcpy(g_room + at + named, text, size);
    g_queue[(g_head + g_count++) % kEventQueue] = {static_cast<uint32_t>(at), static_cast<uint32_t>(named + size), static_cast<uint32_t>(named)};
    return true;
}

void events_frame() {
    for (int left = g_count; left > 0; left--) {
        const Event e = g_queue[g_head];
        const char* const name = g_room + e.at;
        const int last = g_last_id;
        for (Subscriber& s : g_subs)
            if (s.id && s.id <= last && (any(s.name) || strcmp(s.name, name) == 0)) s.handler(name, name + e.json, s.ctx);
        g_head = (g_head + 1) % kEventQueue;
        g_count--;
    }
}

void events_reset() {
    memset(g_subs, 0, sizeof g_subs);
    g_head = g_count = g_last_id = 0;
}

}
