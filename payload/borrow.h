// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#pragma once
#include "entryhook.h"
#include "gamemem.h"
#include "hookcode.h"
#include "gameversion.h"

#ifndef FORGET_MS
#define FORGET_MS 1000
#endif
#ifndef BORROW_POLL_MS
#define BORROW_POLL_MS 10
#define BORROW_LIMIT_MS 5000
#define BORROW_SLEEP_MS 3000
#define BORROW_LEAVE_MS 100
#endif

enum BorrowBy { BORROW_SLEEP, BORROW_DRAW };
enum { ERRAND_NONE, ERRAND_WANTED, ERRAND_RUNNING, ERRAND_DONE };
struct Errand { uint64_t state, fn, args[6], ret, out[2]; };

struct __attribute__((packed)) BorrowCode {
    uint8_t save[18];
    uint8_t mov_rbx[2];
    uint64_t errand;
    uint8_t work[98];
    uint8_t entry[14];
};

static int borrow_code(struct BorrowCode* out, uint64_t at, uint64_t errand, uint64_t fn, const uint8_t* prologue) {
    static const struct BorrowCode kCode = {
        .save = {0x55, 0x48, 0x89, 0xe5,
                 0x50, 0x57, 0x56, 0x52, 0x51,
                 0x41, 0x50, 0x41, 0x51, 0x41, 0x52, 0x41, 0x53,
                 0x53},
        .mov_rbx = {0x48, 0xbb},
        .work = {0x48, 0x83, 0x3b, 1,
                 0x75, 0x4d,
                 0xb8, 1, 0, 0, 0,
                 0xb9, 2, 0, 0, 0,
                 0xf0, 0x48, 0x0f, 0xb1, 0x0b,
                 0x75, 0x3c,
                 0x48, 0x81, 0xec, 0, 2, 0, 0,
                 0x0f, 0xae, 0x04, 0x24,
                 0x48, 0x8b, 0x7b, 16, 0x48, 0x8b, 0x73, 24, 0x48, 0x8b, 0x53, 32,
                 0x48, 0x8b, 0x4b, 40, 0x4c, 0x8b, 0x43, 48, 0x4c, 0x8b, 0x4b, 56,
                 0xff, 0x53, 8,
                 0x48, 0x89, 0x43, 64,
                 0x0f, 0xae, 0x0c, 0x24,
                 0x48, 0x81, 0xc4, 0, 2, 0, 0,
                 0x48, 0xc7, 0x03, 3, 0, 0, 0,
                 0x5b, 0x41, 0x5b, 0x41, 0x5a, 0x41, 0x59, 0x41, 0x58,
                 0x59, 0x5a, 0x5e, 0x5f, 0x58, 0x5d}};
    *out = kCode;
    out->errand = errand;
    if (!prologue) {
        static const uint8_t kJump[14] = {0x49, 0xbb, 0, 0, 0, 0, 0, 0, 0, 0, 0x41, 0xff, 0xe3, 0xcc};
        memcpy(out->entry, kJump, sizeof kJump), memcpy(out->entry + 2, &fn, 8);
        return 0;
    }
    return make_tramp(out->entry, at + offsetof(struct BorrowCode, entry), fn, prologue);
}

struct Borrow { int pid; enum BorrowBy by; uint64_t code, errand, slot, was; struct Entry draw; };

static int all_zero(const uint8_t* p, size_t n) {
    while (n) if (p[--n]) return 0;
    return 1;
}

#define SLACK_CODE_START 0x2200u
#define SLACK_DATA_START 0x1500u
#define SLACK_DATA_TAIL 0x2000u
#define SLACK_DATA_HEAD 0x400u
static uint64_t data_from_end(struct Range r, size_t size) {
    return r.begin + SLACK_DATA_HEAD + size + 64 + SLACK_DATA_TAIL <= r.end ? SLACK_DATA_TAIL + size : SLACK_DATA_START;
}

static uint64_t slack_room(int pid, struct Range r, size_t size, uint64_t from_end) {
    uint8_t page[GAME_PAGE];
    const size_t n = r.end - r.begin;
    if (n > sizeof page || mem_read(pid, r.begin, page, n)) return 0;
    const uint64_t last = (r.end - size) & ~63ull, first = (r.begin + 63) & ~63ull;
    if (n < size || last < first) return 0;
    const uint64_t start = r.end - first >= from_end && from_end >= size ? (r.end - from_end) & ~63ull : last;
    for (uint64_t at = start; at >= first; at -= 64) if (all_zero(page + (at - r.begin), size)) return at;
    for (uint64_t at = last; at > start; at -= 64) if (all_zero(page + (at - r.begin), size)) return at;
    return 0;
}

static int borrow_find(int pid, struct Borrow* b) {
    size_t n = 0;
    const size_t need = sizeof(struct Errand) + (g_only_data ? 16 + sizeof(struct BorrowCode) : 0);
    struct Region* const m = mem_map(pid, &n);
    *b = (struct Borrow){.pid = pid, .by = b->by, .slot = b->slot, .was = b->was, .draw = b->draw};
    if (!m) { printf("no puedo leer el mapa del juego\n"); return -1; }
    if (!g_only_data) b->code = slack_room(pid, g_game->code_slack, sizeof(struct BorrowCode), SLACK_CODE_START);
    for (size_t i = 0; i < GAME_DATA_SLACKS && g_game->data_slack[i].end && !b->errand; i++)
        if ((map_protection(m, n, g_game->data_slack[i].begin, g_game->data_slack[i].end) & ~4) == PROT_RW)
            b->errand = slack_room(pid, g_game->data_slack[i], need, data_from_end(g_game->data_slack[i], need));
    free(m);
    if (g_only_data && b->errand) b->code = (b->errand + sizeof(struct Errand) + 15) & ~15ull;
    if (!b->code) printf("no queda relleno libre en el codigo del juego\n");
    if (!b->errand) printf("no queda relleno libre en los datos del juego\n");
    return b->code && b->errand ? 0 : -1;
}

static int borrow_hook(const struct Borrow* b, uint64_t to) {
    uint8_t jmp[JMP_LEN];
    return make_jmp(jmp, g_game->draw_reset, to) || mem_write(b->pid, g_game->draw_reset, jmp, sizeof jmp) ? -1 : 0;
}

static void borrow_wake(const struct Borrow* b) {
    uint64_t now = 0;
    if (mem_read(b->pid, b->slot, &now, sizeof now) || now != b->code) return;
    if (mem_write(b->pid, b->slot, &b->was, sizeof b->was)) printf("no pude devolver su casilla al juego\n");
}

static void borrow_end(struct Borrow* b) {
    static const uint8_t kNothing[sizeof(struct BorrowCode)];
    uint64_t state = ERRAND_RUNNING;
    if (!b->code) return;
    const int left = b->slot ? 0 : entry_restore(b->pid, g_game->draw_reset, &b->draw, b->code);
    if (b->slot) borrow_wake(b);
    else if (left < 0) printf("no pude quitar el gancho de dibujo\n");
    else if (left) printf("otro programa se ha puesto encima del gancho de dibujo: la rutina se queda, y pasa la llamada\n");
    else {
        usleep(BORROW_LEAVE_MS * 1000);
        if (!mem_read(b->pid, b->errand, &state, sizeof state) && state != ERRAND_RUNNING) {
            mem_write(b->pid, b->code, kNothing, sizeof kNothing);
            mem_write(b->pid, b->errand, kNothing, sizeof(struct Errand));
        }
    }
    b->code = 0;
}

static int borrow_run(int pid, uint64_t code) {
    const uint64_t first = code & ~(GAME_PAGE - 1), size = ((code + sizeof(struct BorrowCode) + GAME_PAGE - 1) & ~(GAME_PAGE - 1)) - first;
    if (mem_make_executable(pid, first, size) || page_set_execute(pid, first, size, 1)) { printf("no pude hacer ejecutable el relleno de los datos\n"); return -1; }
    usleep(FORGET_MS * 1000);
    return 0;
}

static int borrow_begin(int pid, enum BorrowBy by, struct Borrow* b) {
    struct BorrowCode code, back;
    *b = (struct Borrow){.by = by, .slot = by == BORROW_SLEEP ? g_game->slot_sleep : g_only_data ? g_game->slot_pad : 0};
    if (b->slot && (mem_read(pid, b->slot, &b->was, sizeof b->was) || b->was < g_game->image_end || b->was >> 47)) return -1;
    if (!b->slot && entry_read(pid, g_game->draw_reset, g_game->draw_prologue, &b->draw)) return -1;
    if (borrow_find(pid, b)) return -1;
    const uint64_t whole = b->slot ? b->was : b->draw.next;
    const int wrong = borrow_code(&code, b->code, b->errand, whole ? whole : g_game->draw_reset, whole ? 0 : g_game->draw_prologue) ? 1 : mem_write(pid, b->code, &code, sizeof code) ? 2 :
                      mem_read(pid, b->code, &back, sizeof back) || memcmp(&back, &code, sizeof code) ? 3 : 0;
    if (wrong) {
        printf("no pude escribir en el relleno del juego (paso %d)\n", wrong);
        b->code = 0;
        return -1;
    }
    if (g_only_data && borrow_run(pid, b->code)) { b->code = 0; return -1; }
    if (b->slot ? mem_write(pid, b->slot, &b->code, sizeof b->code) : borrow_hook(b, b->code)) { borrow_end(b); return -1; }
    return 0;
}

static int borrow_call(const struct Borrow* b, uint64_t fn, const uint64_t args[6], uint64_t* ret) {
    struct Errand e = {.fn = fn};
    const uint64_t wanted = ERRAND_WANTED;
    memcpy(e.args, args, sizeof e.args);
    if (mem_write(b->pid, b->errand, &e, sizeof e) || mem_write(b->pid, b->errand, &wanted, sizeof wanted)) return -1;
    int running = 0, asleep = 0;
    do {
        usleep(BORROW_POLL_MS * 1000);
        if (mem_read(b->pid, b->errand, &e, sizeof e)) return -1;
        running = e.state == ERRAND_RUNNING ? running + BORROW_POLL_MS : 0;
        asleep += e.state == ERRAND_WANTED ? BORROW_POLL_MS : 0;
        if (b->slot && asleep > BORROW_SLEEP_MS) return -1;
        if (running > BORROW_LIMIT_MS) { printf("la llamada no vuelve\n"); return -1; }
    } while (e.state != ERRAND_DONE);
    *ret = e.ret;
    return 0;
}
