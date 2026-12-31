#pragma once
#include "gamemem.h"
#include "gameversion.h"
#include "head.h"
#include "hookcode.h"

#define LAYER_CODE_MAX (4ull << 20)
static int layer_behind(int pid, uint64_t at, uint64_t begin) {
    const uint64_t from = at - begin > LAYER_CODE_MAX ? at - LAYER_CODE_MAX : begin;
    uint32_t mark = 0;
    for (uint64_t page = at & ~(GAME_PAGE - 1);; page -= GAME_PAGE) {
        if (mem_read(pid, page, &mark, sizeof mark) || mark == VP_HEAD_MAGIC) return 1;
        if (page < from + GAME_PAGE) return 0;
    }
}
static uint64_t runs_from(int pid, uint64_t at) {
    size_t n = 0;
    struct Region* const m = mem_map(pid, &n);
    uint64_t begin = 0;
    for (size_t i = 0; m && i < n && !begin; i++)
        if (at >= m[i].begin && at < m[i].end && m[i].protection & PROT_X) begin = m[i].begin;
    free(m);
    return begin;
}
static int other_tool(int pid, uint64_t at) {
    if (!at || at >> 47 || (at >= GAME_HOME + g_shift && at < loaded_end(g_game))) return 0;
    const uint64_t begin = runs_from(pid, at);
    return begin && !layer_behind(pid, at, begin);
}
static int in_slack(uint64_t at) {
    if (at >= g_game->code_slack.begin && at < g_game->code_slack.end) return 1;
    for (size_t i = 0; i < GAME_DATA_SLACKS && g_game->data_slack[i].end; i++)
        if (at >= g_game->data_slack[i].begin && at < g_game->data_slack[i].end) return 1;
    return 0;
}

struct Entry { uint8_t was[PROLOGUE_LEN]; uint64_t next; };

static uint64_t jump_at(int pid, uint64_t at) {
    uint8_t code[JUMP_SEEN];
    int stored = 0;
    if (mem_read(pid, at, code, sizeof code)) return 0;
    uint64_t to = jump_dest(code, at, &stored);
    return stored && mem_read(pid, to, &to, sizeof to) ? 0 : to;
}
#define JUMP_HOPS 3
static int entry_read(int pid, uint64_t fn, const uint8_t* prologue, struct Entry* e) {
    *e = (struct Entry){.next = 0};
    if (mem_read(pid, fn, e->was, sizeof e->was)) return -1;
    if (prologue ? !memcmp(e->was, prologue, PROLOGUE_LEN) : known_entry(e->was)) return 0;
    const uint64_t first = jump_at(pid, fn);
    uint64_t at = first;
    for (int i = 0; i < JUMP_HOPS && at; i++) {
        if (in_slack(at) ? !runs_from(pid, at) : !other_tool(pid, at)) return -1;
        at = jump_at(pid, at);
    }
    e->next = first;
    return first ? 0 : -1;
}
static void entry_tell(int pid, const char* what, uint64_t fn) {
    uint8_t code[JUMP_SEEN];
    if (mem_read(pid, fn, code, sizeof code)) { printf("%s: no se puede leer\n", what); return; }
    printf("%s no empieza como se espera, y no se a quien pasarle la llamada:", what);
    for (size_t i = 0; i < sizeof code; i++) printf(" %02x", code[i]);
    printf("\n");
}
static int entry_slot(uint8_t out[HOOK_STEP], uint64_t near_page, int n, uint64_t fn, const struct Entry* e, uint64_t dest) {
    if (!e->next) return make_hook(out, near_page, n, fn, e->was, dest);
    if (make_long_jump(out, near_page, n, fn, dest)) return -1;
    put_long_jump(out, e->next);
    return 0;
}
static int entry_restore(int pid, uint64_t fn, const struct Entry* e, uint64_t to) {
    uint8_t now[JMP_LEN], ours[JMP_LEN];
    if (mem_read(pid, fn, now, sizeof now) || make_jmp(ours, fn, to)) return -1;
    if (!memcmp(now, e->was, sizeof now)) return 0;
    if (memcmp(now, ours, sizeof now)) return 1;
    return mem_write(pid, fn, e->was, PROLOGUE_LEN) ? -1 : 0;
}
