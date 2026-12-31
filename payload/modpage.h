#pragma once
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdatomic.h>
#include <sys/socket.h>
#include <unistd.h>
#include "handover.h"
#include "manage/manage.h"

enum { PAGE_HOLD_TRIES = 200, PAGE_HOLD_MS = 50 };

static const char kPageGame[] = "The game is open. Close it to change your mods.";
static const char kPageModels[] = "Models are being prepared. Wait until it finishes.";
static _Atomic(const char*) g_page_busy;
static int g_page_wanted = 1;

static const char* page_busy(void) { return atomic_load(&g_page_busy); }

#ifndef VP_BUILD
#define VP_BUILD "casa"
#endif
static int g_relief = -1;
static int page_knocked(int door, int game_open) {
    int times = 0;
    for (int c; (c = accept(door, 0, 0)) >= 0;) {
        struct HandoverAsk ask;
        const struct HandoverAsk me = handover_me(VP_BUILD);
        if (!handover_heard(c, &ask)) close(c), times++;
        else if (!memcmp(ask.id, me.id, sizeof me.id)) handover_reply(c, HANDOVER_SAME), times++;
        else if (game_open || g_relief >= 0) handover_reply(c, game_open ? HANDOVER_GAME : HANDOVER_NO);
        else g_relief = c;
    }
    return times;
}
static void relief_check(int game_open) {
    if (g_relief < 0 || (!game_open && handover_there(g_relief))) return;
    if (game_open) handover_reply(g_relief, HANDOVER_GAME);
    else close(g_relief);
    g_relief = -1;
}

static void page_start(int door, const struct ManageHooks* hooks) {
    fcntl(door, F_SETFL, fcntl(door, F_GETFL, 0) | O_NONBLOCK);
    if (manage_start(hooks, 0)) printf("mods: la pagina no arranca; lo demas sigue igual\n"), g_page_wanted = 0;
}
static void page_turn(int door, int game_open) {
    const int knocked = page_knocked(door, game_open);
    relief_check(game_open);
    atomic_store(&g_page_busy, game_open ? kPageGame : 0);
    if (game_open) {
        if (knocked) notice("VIModLoader: close the game to change your mods.");
        g_page_wanted = 0;
        return;
    }
    if (!knocked && !g_page_wanted) return;
    g_page_wanted = 0;
    if (manage_show()) notice("VIModLoader: could not open the mods page.");
}
static int page_hold(void) {
    for (int i = 0; i < PAGE_HOLD_TRIES; i++, usleep(PAGE_HOLD_MS * 1000)) if (manage_pause()) return 1;
    printf("mods: la carpeta no se suelta; la leo como este\n");
    return 0;
}
