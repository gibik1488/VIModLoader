#include "mod_list.h"

#include <stdio.h>
#include <string.h>

namespace vp {
namespace {

struct Cut { const char *at, *end; };
template <size_t N> void take(Cut* c, char stop, char (&out)[N]) {
    const char* const to = static_cast<const char*>(memchr(c->at, stop, static_cast<size_t>(c->end - c->at)));
    const char* const end = to ? to : c->end;
    size_t n = static_cast<size_t>(end - c->at);
    if (n >= N) for (n = N - 1; n && (static_cast<unsigned char>(c->at[n]) & 0xC0) == 0x80;) n--;
    memcpy(out, c->at, n), out[n] = '\0', c->at = to ? to + 1 : c->end;
}
bool next_line(Cut* all, Cut* line) {
    if (all->at >= all->end) return false;
    const char* const to = static_cast<const char*>(memchr(all->at, '\n', static_cast<size_t>(all->end - all->at)));
    *line = {all->at, to ? to : all->end}, all->at = to ? to + 1 : all->end;
    return true;
}

}

void mods_read(ModList* list, const char* text, size_t size) {
    list->count = list->left_out = 0;
    Cut all = {text, text + size}, line;
    while (next_line(&all, &line)) {
        char state[8];
        const char* const start = line.at;
        take(&line, '\t', state);
        const bool on = !strcmp(state, "on"), usb = !strcmp(state, "usb");
        if (!on && !usb && strcmp(state, "off")) continue;
        const char* const tab = static_cast<const char*>(memchr(line.at, '\t', static_cast<size_t>(line.end - line.at)));
        if (line.at == start || !tab || tab == line.at) continue;
        if (list->count == kModsMost || static_cast<size_t>(tab - line.at) >= kModKey) { list->left_out++; continue; }
        ListedMod& m = list->mod[list->count++];
        m = {}, m.is_on = m.on = on || usb, m.usb = usb;
        take(&line, '\t', m.key), take(&line, '\t', m.name), take(&line, '\t', m.version), take(&line, '\t', m.problem), take(&line, '\t', m.modules);
    }
}
void mods_wished(ModList* list, const char* text, size_t size) {
    Cut all = {text, text + size}, line;
    while (next_line(&all, &line)) {
        char state[8], key[kModKey];
        take(&line, '\t', state), take(&line, '\t', key);
        const bool on = !strcmp(state, "on");
        if (!on && strcmp(state, "off")) continue;
        for (int i = 0; i < list->count; i++) if (!list->mod[i].usb && !strcmp(list->mod[i].key, key)) list->mod[i].on = on;
    }
}
bool mods_flip(ModList* list, int i) {
    if (i < 0 || i >= list->count || list->mod[i].usb) return false;
    list->mod[i].on = !list->mod[i].on;
    return true;
}
bool mods_can_now(const ListedMod& m) { return m.is_on && m.modules[0] && (m.on || !m.out); }
bool mods_module(const ListedMod& m, size_t* at, char (&out)[kModName]) {
    Cut rest = {m.modules + *at, m.modules + strlen(m.modules)};
    if (rest.at >= rest.end) return false;
    take(&rest, ',', out);
    return *at = static_cast<size_t>(rest.at - m.modules), true;
}
int mods_waiting(const ModList& list) {
    int n = 0;
    for (int i = 0; i < list.count; i++) n += list.mod[i].on != list.mod[i].is_on && !list.mod[i].out;
    return n;
}
size_t mods_wishes(const ModList& list, char* out, size_t room) {
    size_t at = 0;
    for (int i = 0; i < list.count; i++) {
        const ListedMod& m = list.mod[i];
        if (m.on == m.is_on) continue;
        const int n = snprintf(out + at, room - at, "%s\t%s\n", m.on ? "on" : "off", m.key);
        if (n < 0 || static_cast<size_t>(n) >= room - at) return 0;
        at += static_cast<size_t>(n);
    }
    return at;
}

ModLine mod_line(const ListedMod& m, const char* (*problem_of)(const char* module)) {
    ModLine out = {};
    const char* failed = nullptr;
    bool missed = false;
    char module[kModName], bad[kModName] = "";
    int tried = 0;
    for (Cut rest = {m.modules, m.modules + strlen(m.modules)}; m.is_on && rest.at < rest.end;) {
        take(&rest, ',', module);
        const char* const why = problem_of(module);
        tried++;
        if (why && *why && !failed) failed = why, strcpy(bad, module);
        if (!why) missed = true;
    }
    const auto say = [&](const char* what, bool is_bad) { snprintf(out.text, sizeof out.text, "%s", what), out.bad = is_bad; };
    if (m.out) say(m.on ? "Not running. Reload it, or open the game again" : "Off", false);
    else if (m.on != m.is_on) say(m.on ? "Turns on when you close the game" : "Turns off when you close the game", false);
    else if (!m.is_on) say("Off", false);
    else if (failed) snprintf(out.text, sizeof out.text, "Not loaded: %s", failed), out.bad = true;
    else if (m.problem[0]) say(m.problem, true);
    else if (missed) say("Not loaded this time", true);
    else say(tried ? "Loaded" : "On", false);
    if (failed && tried > 1 && out.bad) snprintf(out.text, sizeof out.text, "Not loaded: %s, %s", bad, failed);
    if (m.usb && !out.bad) snprintf(out.text + strlen(out.text), sizeof out.text - strlen(out.text), ", from the USB drive");
    return out;
}

}
