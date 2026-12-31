#pragma once
#include "../port/rt/fresh.h"
#include "modfolder.h"

static int (*g_fresh_roots)(const char** out);
#define FRESH_ROOTS 9
#define FRESH_ROOM 0x400000u

static int fresh_find(const char* name, char* path, size_t room, struct stat* st) {
    const char* roots[FRESH_ROOTS];
    struct ModSet s = {0};
    int found = 0;
    const int count = g_fresh_roots ? g_fresh_roots(roots) : 0;
    for (int i = 0; i < count; i++) mods_add(&s, roots[i]);
    for (int i = 0; i < s.count; i++)
        if (!vp_disk_compare(s.list[i].name, name) && strlen(s.list[i].path) < room) strcpy(path, s.list[i].path), found = 1;
    mods_free(&s);
    return found && !stat(path, st) && S_ISREG(st->st_mode);
}

static int fresh_read(uint32_t n, void* body) {
    static char name[VP_DISK_NAME], path[512];
    struct VpFresh card;
    struct stat st;
    if (n != VP_READ_MAX) return -1;
    memcpy(&card, body, sizeof card);
    card.name[sizeof card.name - 1] = 0;
    const int again = card.at && !strcmp(card.name, name) && !stat(path, &st);
    name[0] = 0;
    const int here = again || fresh_find(card.name, path, sizeof path, &st);
    memset(body, 0, n);
    card.state = here ? VP_FRESH_HERE : VP_FRESH_GONE, card.got = 0, card.size = card.time = 0;
    if (here) {
        strcpy(name, card.name);
        card.size = (uint64_t)st.st_size, card.time = windows_time(&st);
        const uint64_t left = card.at < card.size ? card.size - card.at : 0;
        card.got = left < VP_FRESH_DATA ? (uint32_t)left : (uint32_t)VP_FRESH_DATA;
        const int fd = open(path, O_RDONLY);
        const int bad = fd < 0 || read_at(fd, (uint8_t*)body + sizeof card, card.got, (off_t)card.at);
        if (fd >= 0) close(fd);
        if (bad) return -1;
        if (!card.at) printf("mods: %s, otra vez del disco (%llu KB)\n", card.name, (unsigned long long)(card.size >> 10));
    }
    memcpy(body, &card, sizeof card);
    return 0;
}

static void fresh_note(struct ModSet* s, const char* folder) {
    struct stat st;
    const int count = s->count;
    if (stat(folder, &st)) return;
    st.st_size = VP_READ_MAX;
    mods_note(s, folder, VP_FRESH_NAME, &st);
    if (s->count > count) s->list[count].made = &fresh_read;
}
