// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/user.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

#include "modstorage.h"
#include "manage/snapshots.h"
#ifndef SAVES_DIR
#define SAVES_DIR VM_SAVES
#define MODE_PATH VM_MODE
#define ASSETS_PATH VM_ASSETS
#endif
#include "say.h"
#include "borrow.h"
#include "gamemem.h"
#include "kernelrest.h"
#include "head.h"
#include "hookcode.h"
#include "gameversion.h"
#include "entryhook.h"
#include "dataentry.h"
#include "modes.h"
#include "../port/pe/pc_request.h"
#include "saves.h"
#include "diskfiles.h"
#ifdef MODS_FOLDER
#include <signal.h>
#include "modprepare.h"
#include "modneeds.h"
#include "gamefiles.h"
#include "letters.h"
#include "fresh.h"
#include "modpage.h"
#include "screen/screen_serve.h"
#include "tile.h"
#include "gamebox.h"
extern const uint8_t vp_host_begin[], vp_host_end[];
#endif

#ifndef BLOB_PATH
#define BLOB_PATH VM_HOST
#endif
#define POLL_S 2
#define HURRY_MS 60000
#define WATCH_GAME_MS 200
#ifndef ENTER_MS
#define ENTER_MS 6000
#define ENTER_AFTER_MS 500
#define KNOW_MS 20000
#define HIDDEN_MS 3000
#define SETTLE_MS 20000
#endif
#define ASSET_INDEX_MAX (512u << 10)
#define ASSET_POLL_MS 40
#define WATCH_POLL_MS 400
#define READ_IDLE_MS 10
#define READ_POLL_MS 3
#define READ_CALM_MS 500
#ifndef INIT_POLL_MS
#define INIT_POLL_MS 50
#define INIT_LIMIT_MS 10000
#endif
#define LOCK_PORT 7441

enum { INSTALLED = 0, RETRY = -1, GIVE_UP = -2 };

_Static_assert(HOOK_LOGO == HOOK_WATCH + VP_WATCHES && HOOKS * HOOK_STEP <= NEAR_SIZE, "un hueco por enganche");
#define NEAR_GAME 0x80000000ull
static uint64_t base_glob = 0;

static int find_process(const char* name, size_t letters, int kept) {
    int mib[4] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
    size_t n = 0;
    if (GAME_SYSCTL(mib, 4, 0, &n, 0, 0) || !n) { perror("sysctl tam"); return -1; }
    uint8_t* buf = malloc(n);
    if (!buf) return -1;
    if (GAME_SYSCTL(mib, 4, buf, &n, 0, 0)) { perror("sysctl procs"); free(buf); return -1; }
    int pid = -1;
    for (size_t off = 0; off + 128 < n;) {
        struct kinfo_proc* k = (struct kinfo_proc*)(buf + off);
        if (!k->ki_pid) break;
        if (k->ki_structsize == 0) break;
        if (strncmp(k->ki_comm, name, letters) == 0 && (pid < 0 || k->ki_pid == kept)) pid = k->ki_pid;
        off += (size_t)k->ki_structsize;
    }
    free(buf);
    return pid;
}
static int g_done = -1;
static int find_game(void) { return find_process("eboot.bin", sizeof "eboot.bin", g_done); }

static uint64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
}
#ifdef MODS_FOLDER
static int g_models_in;
#endif
static uint64_t g_born;
static int settled(void) { return now_ms() - g_born >= SETTLE_MS; }
static void tell_time(const char* what) { printf("Timing: %s, %llu ms after startup\n", what, (unsigned long long)(now_ms() - g_born)); }

#define TELL_WAIT_MS 3000
static void tell_waiting(void) {
    static uint64_t last;
    if (now_ms() - last < TELL_WAIT_MS) return;
    last = now_ms();
    tell_time("el juego sigue abierto, los mods aun no han empezado");
}

static uint64_t g_log_seen;

static void sync_files(int pid) {
    uint64_t table = 0;
    if (!mem_read(pid, base_glob + offsetof(struct VpHead, files), &table, 8) && table) sync_files_at(pid, table);
}

static void print_log(int pid) {
    uint64_t v[2];
    if (mem_read(pid, base_glob + offsetof(struct VpHead, log_text), v, sizeof v)) return;
    if (v[1] == g_log_seen) return;
    if (v[1] - g_log_seen > VP_LOG_SIZE) g_log_seen = v[1] - VP_LOG_SIZE;
    while (g_log_seen < v[1]) {
        char b[513];
        const uint64_t at = g_log_seen % VP_LOG_SIZE;
        uint64_t n = v[1] - g_log_seen;
        if (n > sizeof b - 1) n = sizeof b - 1;
        if (n > VP_LOG_SIZE - at) n = VP_LOG_SIZE - at;
        if (mem_read(pid, v[0] + at, b, (uint32_t)n)) break;
        say_raw(b, n);
        g_log_seen += n;
    }
    say_keep();
}

static int read_mode(void) {
    char txt[16] = {0};
    int fd = open(MODE_PATH, O_RDONLY);
    if (fd < 0) return VP_MODE_FULL;
    ssize_t n = read(fd, txt, sizeof txt - 1);
    close(fd);
    int mode = n > 0 ? vp_mode_from_text(txt) : VP_MODE_UNKNOWN;
    static int told = VP_MODE_FULL;
    if (mode != told) printf("Mode '%.*s' -> %d\n", (int)strcspn(txt, "\r\n"), txt, told = mode);
    return mode;
}
static int mode_wants_data(int mode) { return mode == VP_MODE_DATA; }
static int mode_to_run(int mode) { return mode == VP_MODE_DATA ? VP_MODE_FULL : mode; }

struct AssetHeader { uint32_t magic, version, count, reserved; };
struct AssetEntry { uint64_t name; uint32_t offset, size; uint16_t w, h; uint32_t kind; };
struct Fetch { uint32_t state, entry; uint64_t dst; };
_Static_assert(sizeof(struct AssetHeader) == 16 && sizeof(struct AssetEntry) == 24 && sizeof(struct Fetch) == 16, "assets.h");
#define ASSET_MAGIC 0x4b415056u
#define ASSET_VERSION 1u
#define FETCHES 8
#define ASSET_MAX (64u << 10)
enum { FETCH_WANTED = 1, FETCH_DONE = 2, FETCH_FAILED = 3 };

static int g_pak = -1;
static uint8_t g_index[ASSET_INDEX_MAX];
static uint64_t g_fetches;
static uint64_t g_reads;
static uint64_t g_watches;
static uint64_t g_near;

static uint32_t open_assets(void) {
    struct AssetHeader* h = (struct AssetHeader*)g_index;
    if (g_pak >= 0) close(g_pak);
    g_pak = open(ASSETS_PATH, O_RDONLY);
    if (g_pak < 0) { printf("No image pack found\n"); return 0; }
    const uint32_t room = (ASSET_INDEX_MAX - (uint32_t)sizeof *h) / (uint32_t)sizeof(struct AssetEntry);
    if (read_at(g_pak, h, sizeof *h, 0) || h->magic != ASSET_MAGIC || h->version != ASSET_VERSION || h->count > room ||
        read_at(g_pak, h + 1, h->count * sizeof(struct AssetEntry), sizeof *h)) {
        printf("Warning: invalid image pack, continuing without images\n");
        close(g_pak);
        g_pak = -1;
        return 0;
    }
    printf("Images loaded: %u\n", h->count);
    return (uint32_t)(sizeof *h + h->count * sizeof(struct AssetEntry));
}

static uint32_t serve_one(int pid, const struct Fetch* f) {
    static uint8_t body[ASSET_MAX];
    const struct AssetHeader* h = (const struct AssetHeader*)g_index;
    if (f->entry >= h->count) return FETCH_FAILED;
    const struct AssetEntry* e = (const struct AssetEntry*)(h + 1) + f->entry;
    if (e->size > sizeof body || read_at(g_pak, body, e->size, e->offset)) return FETCH_FAILED;
    return mem_write(pid, f->dst, body, e->size) ? FETCH_FAILED : FETCH_DONE;
}

static int patch(int pid, uint64_t fn, uint64_t dest);

static uint32_t serve_watch(int pid, int n, const struct VpWatch* w) {
    struct Entry entry;
    uint8_t hook[HOOK_STEP], check[HOOK_STEP];
    const uint64_t tramp = tramp_va(g_near, HOOK_WATCH + n), original = g_only_data ? w->fn : tramp;
    if (g_only_data) {
        const int bad = !w->native || mem_write(pid, g_watches + (uint64_t)n * sizeof *w + offsetof(struct VpWatch, original), &original, sizeof original) ||
                        gate_add(pid, g_near, HOOK_WATCH + n, w->fn, w->stub);
        printf("vigia %d: 0x%llx %s\n", n, (unsigned long long)w->fn, !bad ? "puesto en la puerta" : w->native ? "no pude ponerlo" : "no es de los guiones, entrando por datos no se puede");
        return bad ? VP_WATCH_FAILED : VP_WATCH_ON;
    }
    if (entry_read(pid, w->fn, 0, &entry)) {
        printf("vigia %d: 0x%llx no empieza como se espera\n", n, (unsigned long long)w->fn);
        return VP_WATCH_FAILED;
    }
    if (entry.next) printf("vigia %d: otro programa llego antes, le paso la llamada\n", n);
    if (entry_slot(hook, g_near, HOOK_WATCH + n, w->fn, &entry, w->stub) || mem_write(pid, tramp, hook, sizeof hook) ||
        mem_read(pid, tramp, check, sizeof check) || memcmp(check, hook, sizeof hook) ||
        mem_write(pid, g_watches + (uint64_t)n * sizeof *w + offsetof(struct VpWatch, original), &tramp, sizeof tramp) ||
        patch(pid, w->fn, jump_va(g_near, HOOK_WATCH + n)) != INSTALLED) {
        printf("vigia %d: no pude engancharlo\n", n);
        return VP_WATCH_FAILED;
    }
    printf("vigia %d puesto en 0x%llx\n", n, (unsigned long long)w->fn);
    return VP_WATCH_ON;
}

static int serve_watches(int pid) {
    struct VpWatch w[VP_WATCHES];
    if (!g_watches) return 0;
    if (mem_read(pid, g_watches, w, sizeof w)) return -1;
    for (int i = 0; i < VP_WATCHES; i++) {
        if (w[i].state != VP_WATCH_WANTED) continue;
        const uint32_t state = serve_watch(pid, i, &w[i]);
        if (mem_write(pid, g_watches + (uint64_t)i * sizeof w[0] + offsetof(struct VpWatch, state), &state, sizeof state)) return -1;
    }
    return 0;
}

static int serve_photos(int pid) {
    struct Fetch f[FETCHES];
    if (g_pak < 0 || !g_fetches) return 0;
    if (mem_read(pid, g_fetches, f, sizeof f)) return -1;
    for (int i = 0; i < FETCHES; i++) {
        if (f[i].state != FETCH_WANTED) continue;
        const uint32_t state = serve_one(pid, &f[i]);
        if (mem_write(pid, g_fetches + (uint64_t)i * sizeof f[0] + offsetof(struct Fetch, state), &state, sizeof state)) return -1;
    }
    return 0;
}

static void wait_and_serve(int pid) {
    static int busy;
    for (int ms = 0, photos = 0, watches = 0, step; ms < POLL_S * 1000; ms += step) {
        step = busy > 0 ? READ_POLL_MS : READ_IDLE_MS;
        usleep((useconds_t)step * 1000);
        const int served = serve_reads(pid, g_reads);
        if (served < 0) return;
        busy = served ? READ_CALM_MS : busy - step;
        if (ms >= watches && (watches = ms + WATCH_POLL_MS, serve_watches(pid))) return;
        if (ms >= photos && (photos = ms + ASSET_POLL_MS, serve_photos(pid))) return;
    }
}

static uint64_t real_pad_read(int pid) {
    uint64_t v = 0;
    const int bad = mem_read(pid, g_game->slot_pad, &v, 8), near_tool = !bad && v < NEAR_GAME && other_tool(pid, v);
    if (bad || (!near_tool && !pad_next_ok(v, NEAR_GAME, g_game->ped, g_game->slot_pad))) {
        printf("casilla del mando rara (0x%llx): los botones no se filtran\n", (unsigned long long)v);
        return 0;
    }
    if (v < NEAR_GAME) printf("el mando ya lo lee otro programa: voy delante y le paso la llamada\n");
    return v;
}

static uint64_t kernel_function(int pid, const char* name) {
    static const char* const kLibraries[] = {"libkernel.sprx", "libkernel.prx", "libkernel_web.sprx", "libkernel_sys.sprx"};
    for (size_t i = 0; i < sizeof kLibraries / sizeof kLibraries[0]; i++) {
        uint32_t handle = 0;
        if (kernel_dynlib_handle(pid, kLibraries[i], &handle)) continue;
        const uint64_t at = (uint64_t)kernel_dynlib_dlsym(pid, handle, name);
        if (at < NEAR_GAME || at >> 47) continue;
        printf("%s: 0x%llx (%s)\n", name, (unsigned long long)at, kLibraries[i]);
        return at;
    }
    printf("%s: no la encuentro\n", name);
    return 0;
}

#define BEHIND_GAP (2ull << 20)
#define NEW_MEMORY 0x5012u
struct Memory { uint64_t code, near_page, pc, dlls; };

static uint64_t find_room(int pid, uint64_t size) {
    size_t n = 0;
    struct Region* const m = mem_map(pid, &n);
    const uint64_t at = m ? map_hole(m, n, g_game->image_end + BEHIND_GAP, g_only_data ? GAME_HOME + g_shift + GATE_REACH - NEAR_SIZE : NEAR_GAME, size) : 0;
    free(m);
    return at;
}

static int clear_new(const struct Borrow* b, uint64_t clear, uint64_t at, uint64_t size) {
    const uint64_t args[6] = {at, 0, size};
    uint64_t got = 0;
    return borrow_call(b, clear, args, &got) || got != at ? -1 : 0;
}

static int map_new(const struct Borrow* b, uint64_t map, uint64_t last_error, uint64_t clear, uint64_t at, uint64_t size) {
    const uint64_t args[6] = {at, size, PROT_RW, NEW_MEMORY, ~0ull, 0}, none[6] = {0};
    uint64_t got = 0, where = 0;
    uint32_t error = 0;
    if (!at || borrow_call(b, map, args, &got)) return -1;
    if (got == at) return clear_new(b, clear, at, size);
    if (!borrow_call(b, last_error, none, &where)) mem_read(b->pid, where, &error, sizeof error);
    printf("reserva: pedi 0x%llx y dio 0x%llx, error %u\n", (unsigned long long)at, (unsigned long long)got, error);
    return -1;
}

static struct VpPcRequest* pc_wanted(uint8_t* blob, size_t len) {
    for (size_t at = 0; at + sizeof(struct VpPcRequest) <= len; at += 8) {
        struct VpPcRequest* const r = (struct VpPcRequest*)(blob + at);
        if (r->magic == VP_PC_MAGIC && !r->base && r->count && r->count <= VP_PC_PIECES) return r;
    }
    return 0;
}
static int pc_sane(const struct VpPcRequest* r) {
    for (uint32_t i = 0; i < r->count; i++)
        if (r->pieces[i].rva % VP_PC_PAGE || r->pieces[i].size % VP_PC_PAGE || !r->pieces[i].size || (uint64_t)r->pieces[i].rva + r->pieces[i].size > r->span) return 0;
    return 1;
}

static uint64_t import_at(int pid, uint64_t slot) {
    uint64_t fn = 0;
    return mem_read(pid, slot, &fn, sizeof fn) || fn < NEAR_GAME || fn >> 47 ? 0 : fn;
}

static uint64_t ask_block(const struct Borrow* b, uint64_t get, uint64_t clear, uint64_t size, uint64_t* raw, const char* what) {
    const uint64_t ask[6] = {size + GAME_PAGE};
    uint64_t got = 0;
    *raw = 0;
    if (borrow_call(b, get, ask, &got)) return 0;
    if (!got || got >> 47) { printf("reserva: el juego no da %llu KB para %s\n", (unsigned long long)(size >> 10), what); return 0; }
    *raw = got;
    got = (got + GAME_PAGE - 1) & ~(GAME_PAGE - 1);
    return clear_new(b, clear, got, size) ? 0 : got;
}

static void give_back(const struct Borrow* b, uint64_t raw) {
    const uint64_t args[6] = {raw}, drop = raw ? import_at(b->pid, g_game->slot_free) : 0;
    uint64_t none = 0;
    if (drop) borrow_call(b, drop, args, &none);
}

enum { ASK_DONE, ASK_FAILED, ASK_LATER };
static int ask_memory(const struct Borrow* b, uint64_t size, const struct VpPcRequest* pc, uint64_t dlls, struct Memory* out) {
    const int pid = b->pid;
    const uint64_t map = kernel_function(pid, "mmap"), last_error = kernel_function(pid, "__error");
    const uint64_t left = kernel_function(pid, "sceKernelAvailableFlexibleMemorySize");
    const uint64_t ask_left[6] = {b->errand + offsetof(struct Errand, out)};
    const uint64_t get = import_at(pid, g_game->slot_malloc), clear = import_at(pid, g_game->slot_memset);
    uint64_t got = 0, raw = 0, raw_dlls = 0;
    struct Errand e;
    if (!map || !last_error || !get || !clear) { printf("reserva: falta una funcion del sistema\n"); return ASK_FAILED; }
    if (left && !borrow_call(b, left, ask_left, &got) && !got && !mem_read(pid, b->errand, &e, sizeof e))
        printf("reserva: al juego le quedan %llu KB de memoria flexible\n", (unsigned long long)(e.out[0] >> 10));

    out->code = ask_block(b, get, clear, size, &raw, "la capa y los mods");
    if (out->code && dlls) out->dlls = ask_block(b, get, clear, dlls, &raw_dlls, "las DLL grandes");
    if (!out->code || (dlls && !out->dlls && b->by == BORROW_SLEEP)) {
        give_back(b, raw), give_back(b, raw_dlls);
        return b->by == BORROW_SLEEP ? ASK_LATER : ASK_FAILED;
    }
    out->near_page = find_room(pid, NEAR_SIZE);
    int bad = map_new(b, map, last_error, clear, out->near_page, NEAR_SIZE);
    out->pc = pc && !bad ? find_room(pid, pc->span) : 0;
    for (uint32_t i = 0; pc && !bad && i < pc->count; i++)
        if ((bad = !out->pc || map_new(b, map, last_error, clear, out->pc + pc->pieces[i].rva, pc->pieces[i].size))) printf("reserva: sin sitio para la imagen de PC\n");
    if (bad) give_back(b, raw), give_back(b, raw_dlls);
    return bad ? ASK_FAILED : ASK_DONE;
}

static int allow_code(int pid, uint64_t at, uint64_t size) {
    size = (size + GAME_PAGE - 1) & ~(GAME_PAGE - 1);
    return !physical_page(pid, at) || mem_make_executable(pid, at, size) || page_set_execute(pid, at, size, 1) ? -1 : 0;
}

static int reserve(int pid, uint64_t size, const struct VpPcRequest* pc, uint64_t dlls, struct Memory* out) {
    struct Borrow b;
    *out = (struct Memory){0};
    if (pc && !pc_sane(pc)) { printf("reserva: la lista de trozos de PC no es valida\n"); return -1; }
    int asked = ASK_LATER;
    for (enum BorrowBy by = BORROW_SLEEP; by <= BORROW_DRAW && asked == ASK_LATER; by++) {
        *out = (struct Memory){0};
        printf("paso: escribo en el relleno del juego y le pido la memoria (%d)\n", by);
        if (borrow_begin(pid, by, &b)) continue;
        asked = ask_memory(&b, size, pc, dlls, out);
        borrow_end(&b);
        if (asked == ASK_DONE) printf("reserva: pedida %s\n", by == BORROW_SLEEP ? "mientras el juego carga" : "en el primer dibujo del juego");
    }
    if (asked != ASK_DONE) return -1;
    printf("paso: hago ejecutable lo reservado\n");
    int ok = !allow_code(pid, out->near_page, NEAR_SIZE) && !allow_code(pid, out->code, size);
    for (uint32_t i = 0; ok && pc && i < pc->count; i++) ok = !allow_code(pid, out->pc + pc->pieces[i].rva, pc->pieces[i].size);
    if (!ok) { printf("reserva: un trozo no quedo ejecutable\n"); return -1; }
    printf("reserva: codigo %llu KB en 0x%llx, enganches en 0x%llx, imagen de PC en 0x%llx\n", (unsigned long long)(size >> 10),
           (unsigned long long)out->code, (unsigned long long)out->near_page, (unsigned long long)out->pc);
    if (out->dlls) printf("reserva: DLL grandes %llu KB en 0x%llx\n", (unsigned long long)(dlls >> 10), (unsigned long long)out->dlls);
    return 0;
}

#define LARGE_REGION (16ull << 20)
static void look(int pid) {
    struct Borrow b;
    size_t n = 0;
    struct Region* const m = mem_map(pid, &n);
    printf("mapa: %zu trozos\n", n);
    for (size_t i = 0; m && i < n; i++)
        if (m[i].begin < NEAR_GAME)
            printf("  0x%09llx-0x%09llx %d\n", (unsigned long long)m[i].begin, (unsigned long long)m[i].end, m[i].protection);
    int level = 0;
    intptr_t where = 0;
    for (size_t i = 0; m && i < n; i++) {
        if (m[i].begin < NEAR_GAME || m[i].end - m[i].begin < LARGE_REGION) continue;
        const uint64_t e = page_entry(pid, m[i].begin, &level, &where);
        printf("  0x%llx %llu KB permisos %d pagina 0x%016llx nivel %d\n", (unsigned long long)m[i].begin,
               (unsigned long long)((m[i].end - m[i].begin) >> 10), m[i].protection, (unsigned long long)e, level);
    }
    const uint64_t code = page_entry(pid, g_game->ped, &level, &where);
    printf("pagina del codigo del juego: 0x%016llx nivel %d\n", (unsigned long long)code, level);
    free(m);
    const int found = !borrow_find(pid, &b);
    if (g_only_data) printf("por datos: el juego empieza en 0x%llx; casillas de los guiones: %s\n", (unsigned long long)(GAME_HOME + g_shift), data_ready(pid) ? "como se esperan" : "distintas");
    printf("relleno: codigo 0x%llx datos 0x%llx\n", (unsigned long long)b.code, (unsigned long long)b.errand);
    const int known = kernel_function(pid, "mmap") && kernel_function(pid, "__error");
    const uint64_t room = find_room(pid, NEAR_SIZE);
    printf("hueco cerca: 0x%llx\n", (unsigned long long)room);
    printf("mira: %s\n", found && known && room ? "todo listo para reservar" : "falta algo");
}

static int patch(int pid, uint64_t fn, uint64_t dest) {
    uint8_t jmp[JMP_LEN];
    if (make_jmp(jmp, fn, dest)) { printf("destino fuera de alcance\n"); return GIVE_UP; }
    if (mem_write(pid, fn, jmp, sizeof jmp)) { printf("parche fallo\n"); return RETRY; }
    return INSTALLED;
}

static struct Entry g_entry[HOOK_WATCH];
static uint8_t g_hooks[HOOK_WATCH * HOOK_STEP];
static uint64_t hooked_fn(int n) { return n == HOOK_PED ? g_game->ped : g_game->draw_reset; }
static const char* hooked_name(int n) { return n == HOOK_PED ? "PLAYER_PED_ID" : "la lista de dibujo"; }
static int hook_look(int pid, int n, struct Entry* e) { return entry_read(pid, hooked_fn(n), n == HOOK_PED ? kPrologue : g_game->draw_prologue, e); }
static int hook_put(int pid, int n, uint64_t dest, uint64_t land) {
    struct Entry e;
    uint8_t slot[HOOK_STEP], check[HOOK_STEP];
    if (hook_look(pid, n, &e)) { entry_tell(pid, hooked_name(n), hooked_fn(n)); return GIVE_UP; }
    if (entry_slot(slot, g_near, n, hooked_fn(n), &e, dest)) { printf("enganches fuera de alcance\n"); return GIVE_UP; }
    if (memcmp(slot, g_hooks + n * HOOK_STEP, sizeof slot) &&
        (mem_write(pid, tramp_va(g_near, n), slot, sizeof slot) || mem_read(pid, tramp_va(g_near, n), check, sizeof check) || memcmp(check, slot, sizeof slot))) {
        printf("no pude cambiar el trampolin\n");
        return GIVE_UP;
    }
    if (e.next) printf("%s ya pasa por otro programa (0x%llx): voy delante y le paso la llamada\n", hooked_name(n), (unsigned long long)e.next);
    memcpy(g_hooks + n * HOOK_STEP, slot, sizeof slot);
    g_entry[n] = e;
    return patch(pid, hooked_fn(n), land);
}

static uint64_t g_pad_real;
static void unpatch_frame(int pid, uint64_t base, const struct VpHead* h) {
    if (g_only_data) beat_off(pid, base, h, g_pad_real);
    else {
        const int left = entry_restore(pid, g_game->draw_reset, &g_entry[HOOK_DRAW], jump_va(g_near, HOOK_DRAW));
        if (left) printf("%s\n", left < 0 ? "no pude quitar el gancho de dibujo" : "otro programa se ha puesto encima del gancho de dibujo: se queda, y pasa la llamada");
    }
}

struct Data { const uint8_t *saves, *far; uint32_t saves_len, index_len, far_len, far_size; };

static int send_data(int pid, uint64_t base, const struct Data* d) {
    const uint64_t ready = VP_DATA_READY;
    uint64_t at = 0;
    if (mem_read(pid, base + offsetof(struct VpHead, data), &at, 8)) return -1;
    if (!at) return 0;
    if ((d->saves_len && mem_write(pid, at, d->saves, d->saves_len)) ||
        (d->index_len && mem_write(pid, at + vp_index_at(d->saves_len), g_index, d->index_len)) ||
        (d->far_len && mem_write(pid, at + vp_far_at(d->saves_len, d->index_len), d->far, d->far_len)) ||
        (g_disk.size && mem_write(pid, at + vp_disk_at(d->saves_len, d->index_len, d->far_size), g_disk.index, g_disk.size)) ||
        mem_write(pid, base + offsetof(struct VpHead, data_state), &ready, 8)) return -1;
    tell_time("datos entregados");
    printf("datos: %u bytes en 0x%llx\n", d->saves_len + d->index_len + d->far_len + g_disk.size, (unsigned long long)at);
    return 1;
}

static int is_call(int pid, uint64_t call, uint64_t to) {
    uint8_t now[JMP_LEN], want[JMP_LEN];
    if (!call || make_jmp(want, call, to)) return 0;
    want[0] = 0xe8;
    return !mem_read(pid, call, now, sizeof now) && !memcmp(now, want, sizeof now);
}
static int turn_call(int pid, int n, uint64_t call, uint64_t to) {
    uint8_t want[JMP_LEN], hook[HOOK_STEP], check[HOOK_STEP];
    if (make_long_jump(hook, g_near, n, call, to) ||
        mem_write(pid, tramp_va(g_near, n), hook, sizeof hook) || mem_read(pid, tramp_va(g_near, n), check, sizeof check) || memcmp(check, hook, sizeof hook) ||
        make_jmp(want, call, jump_va(g_near, n))) return -1;
    want[0] = 0xe8;
    return mem_write(pid, call, want, sizeof want);
}
static void hook_logo(int pid, uint64_t base, const struct VpHead* h) {
    const uint64_t* const adds = g_game->logo_add_calls;
    size_t count = 0;
    while (count < GAME_ADD_CALLS && adds[count]) count++;
    int bad = !count || !h->logo_lookup || !h->logo_add || !is_call(pid, g_game->logo_look_call, g_game->logo_fn);
    for (size_t i = 0; i < count && !bad; i++) bad = !is_call(pid, adds[i], g_game->logo_add);
    for (size_t i = 0; i < count && !bad; i++) bad = turn_call(pid, HOOK_LOGO + 1, adds[i], base + h->logo_add);
    bad = bad || turn_call(pid, HOOK_LOGO, g_game->logo_look_call, base + h->logo_lookup);
    printf("logo de la pausa: %s\n", bad ? "no pude, se queda el del juego" : "enganchado");
}

static void warn_models(int pid) {
#ifdef MODS_FOLDER
    if (g_models_in && !box_sees_models(pid, CONVERTED_HOME, MODS_HOME))
        notice("VIModLoader: the models will not show up: the game cannot see their files. Check " SAY_PATH);
#else
    (void)pid;
#endif
}

static int let_mods_start(int pid, uint64_t base, int frame_hook) {
    const uint64_t real = g_only_data ? g_pad_real : frame_hook ? real_pad_read(pid) : 0, go = 1;
    return mem_write(pid, base + offsetof(struct VpHead, pad_real), &real, 8) || mem_write(pid, base + offsetof(struct VpHead, go), &go, 8) ? -1 : 0;
}

static int start_host(int pid, uint64_t base, const struct Data* data, const struct VpHead* h) {
    printf("paso: %s\n", g_only_data ? "la casilla del mando" : "gancho de dibujo");
    if (g_only_data ? beat_on(pid, base, h, g_pad_real = real_pad_read(pid)) : hook_put(pid, HOOK_DRAW, base + h->frame_stub, jump_va(g_near, HOOK_DRAW)) != INSTALLED) return GIVE_UP;
    tell_time("gancho puesto");
    int drawn = 0;
    uint64_t state = 0, taken = 0;
    enum { BEFORE, WAITING, GONE } mods = BEFORE;
    int sent = data->saves_len + data->index_len + data->far_len + g_disk.size == 0;
    g_reads = 0;
    for (int ms = 0; ms < INIT_LIMIT_MS; ms += state && state != VP_INIT_WAIT && (state != VP_INIT_DATA || !sent || taken != VP_DATA_READY) ? INIT_POLL_MS : 0) {
        if (mem_read(pid, base + offsetof(struct VpHead, init_state), &state, 8)) {
            printf("el juego se cerro durante init\n");
            return GIVE_UP;
        }
        if (state && !drawn) drawn = 1, tell_time("primer dibujo del juego");
        if (state == VP_INIT_DONE) break;
        if (state == VP_INIT_WAIT && mods == BEFORE) {
            mods = WAITING, base_glob = base;
            printf("la capa ya esta dentro, a los %llu ms de abrirse el juego: los archivos sueltos se ponen desde ahora\n", (unsigned long long)(now_ms() - g_born));
            if (h->frame_hook && !g_only_data) hook_logo(pid, base, h);
            if (h->frame_hook) printf("imagenes de los mods en la interfaz: %s\n", pictures_on(pid, base) ? "no pude, sus apps salen con el icono gris" : "puestas");
            if (h->frame_hook && g_only_data) printf("logo de la pausa: %s\n", logo_on(pid, base) ? "no pude, se queda el del juego" : "puesto por datos");
            if (h->frame_hook && g_only_data) printf("filas de los mods en los menus: %s\n", menu_on(pid, base) ? "no pude, no se sabra cuando se eligen" : "se sabra cuando se eligen");
        }
        if (mods == WAITING) print_log(pid), tell_waiting();
        if (mods == WAITING && settled()) {
            mods = GONE;
            tell_time("arrancan los mods");
            warn_models(pid);
            if (let_mods_start(pid, base, h->frame_hook != 0)) { printf("no pude arrancar los mods\n"); break; }
        }
        if (state == VP_INIT_DATA && !sent) sent = send_data(pid, base, data);
        if (sent < 0 || mem_read(pid, base + offsetof(struct VpHead, data_state), &taken, 8)) {
            printf("fallo al pasar los datos\n");
            break;
        }
        for (int wait = 0; wait < INIT_POLL_MS; wait += READ_POLL_MS) {
            if (!g_reads && taken == VP_DATA_TAKEN && mem_read(pid, base + offsetof(struct VpHead, reads), &g_reads, 8)) g_reads = 0;
            serve_reads(pid, g_reads);
            usleep(READ_POLL_MS * 1000);
        }
    }
    printf("init: etapa %llu de %u\n", (unsigned long long)state, VP_INIT_DONE);
    if (state == VP_INIT_DONE && !g_reads && g_disk.size && mem_read(pid, base + offsetof(struct VpHead, reads), &g_reads, 8)) g_reads = 0;
    if (state == VP_INIT_DONE) return INSTALLED;
    printf("init NO termino: quito el gancho\n");
    base_glob = 0;
    unpatch_frame(pid, base, h);
    return GIVE_UP;
}

static struct { uint8_t* pack; size_t size; uint64_t dll_room; } g_from_folder;

static uint8_t* pack_files(uint32_t* len) {
    uint8_t* const p = realloc(g_from_folder.pack, g_from_folder.size + SAVES_MAX);
    if (!p) return 0;
    g_from_folder.pack = 0;
    *len = (uint32_t)(g_from_folder.size + pack_saves(p + g_from_folder.size, SAVES_MAX));
    g_from_folder.size = 0;
    return p;
}

static int disk_ready(const struct VpHead* h) {
#ifndef MODS_FOLDER
    disk_clear();
#endif
    if (!h->disk_stamp || !disk_open_pak(DISK_PATH, h->disk_stamp)) return 0;
    if (h->disk_must) { printf("fallo: este host.bin necesita su files.pak en " DISK_PATH ": no toco el juego\n"); return -1; }
    printf("sigo sin el: el mod no podra leer sus imagenes ni sus ficheros grandes por su cuenta\n");
    return 0;
}

static int prepare_with(int pid, uint8_t* blob, size_t len, uint64_t mode, uint64_t* out_base, const uint8_t* saves, uint32_t saves_len);
static int prepare(int pid, uint8_t* blob, size_t len, uint64_t mode, uint64_t* out_base) {
    uint32_t files_len = 0;
    uint8_t* const files = pack_files(&files_len);
    if (!files) { printf("fallo: sin memoria para los ficheros de los mods\n"); return GIVE_UP; }
    const int st = prepare_with(pid, blob, len, mode, out_base, files, files_len);
    free(files);
    return st;
}

static int g_told;
#define MB_UP(n) ((unsigned)(((n) + (1u << 20) - 1) >> 20))
static void tell_too_big(const char* what, uint64_t size, uint64_t most) {
    char text[256];
    snprintf(text, sizeof text, "VIModLoader: %s.\nThey need %u MB together and only %u fit. Close the game, turn one off and open it again.", what, MB_UP(size), MB_UP(most));
#ifdef MODS_FOLDER
    notice("%s", text);
#else
    printf("%s\n", text);
#endif
    g_told = 1;
}

static int prepare_with(int pid, uint8_t* blob, size_t len, uint64_t mode, uint64_t* out_base, const uint8_t* saves, uint32_t saves_len) {
    struct VpHead h;
    memcpy(&h, blob, sizeof h);
    if (h.near_file + h.far_file != len || h.near_file < sizeof h || h.far_file > h.far_size) { printf("fallo: host.bin esta incompleto\n"); return GIVE_UP; }
    const uint8_t* const far = blob + h.near_file;
    len = h.near_file;
    uint64_t mem = h.mem_size > len ? h.mem_size : len;
    if (g_from_folder.dll_room) {
        h.dll_room = vp_room_at(mem), h.dll_room_size = g_from_folder.dll_room;
        mem = h.dll_room + h.dll_room_size;
        memcpy(blob + offsetof(struct VpHead, dll_room), &h.dll_room, 8);
        memcpy(blob + offsetof(struct VpHead, dll_room_size), &h.dll_room_size, 8);
    }
    if (alloc_size(mem) > VP_BLOCK_MAX) {
        printf("fallo: el mod ocupa %llu bytes y caben %u: no toco el juego\n", (unsigned long long)alloc_size(mem), VP_BLOCK_MAX);
        tell_too_big("your mods are too big, so none were loaded", alloc_size(mem), VP_BLOCK_MAX);
        return GIVE_UP;
    }
    if (disk_ready(&h)) return GIVE_UP;
    uint64_t dlls = disk_dll_size();
    if (dlls > VP_DLLS_MAX) {
        printf("fallo: las DLL grandes ocupan %llu KB y caben %u\n", (unsigned long long)(dlls >> 10), VP_DLLS_MAX >> 10);
        tell_too_big("your biggest mods did not load", dlls, VP_DLLS_MAX);
        dlls = 0;
    }
    const uint32_t index_len = open_assets();
    struct VpPcRequest* const pc = pc_wanted(blob, len);
    struct Memory at;
    tell_time("ficheros listos");
    if (reserve(pid, alloc_size(mem), pc, dlls, &at)) { printf("no insisto con este juego\n"); return GIVE_UP; }
    tell_time("memoria reservada");
    if (mode == VP_MODE_RESERVE) return GIVE_UP;
    if (disk_place(pid, at.dlls) && h.disk_must) { printf("sin esa DLL no hay mod: no toco el juego\n"); return GIVE_UP; }
    tell_time("DLL grandes puestas");
    if (pc) pc->base = at.pc;
    const uint64_t base = at.code, near = at.near_page, first = tramp_va(near, HOOK_PED);
    const uint64_t tramp = g_only_data ? g_game->ped : first, frame_tramp = tramp_va(near, HOOK_DRAW), by_data = (uint64_t)g_only_data;
    const uint64_t frame_hook = (uint64_t)vp_mode_has_frame_hook((int)mode);
    printf("alloc 0x%llx para %zu bytes (mem %llu)\n", (unsigned long long)base, len,
           (unsigned long long)mem);

    h.assets_size = index_len;
    memcpy(blob + offsetof(struct VpHead, assets_size), &h.assets_size, 8);
    h.sysarch = kernel_function(pid, "sysarch");
    memcpy(blob + offsetof(struct VpHead, sysarch), &h.sysarch, 8);
    h.sigaction = kernel_function(pid, "sigaction");
    memcpy(blob + offsetof(struct VpHead, sigaction), &h.sigaction, 8);
    h.map = kernel_function(pid, "mmap");
    memcpy(blob + offsetof(struct VpHead, map), &h.map, 8);
    h.saves_size = saves_len, h.disk_size = g_disk.size;
    memcpy(blob + offsetof(struct VpHead, disk_size), &h.disk_size, 8);
    const struct Data data = {saves, far, saves_len, index_len, (uint32_t)h.far_file, (uint32_t)h.far_size};
    saves_forget();
    g_log_seen = 0;
    memcpy(blob + offsetof(struct VpHead, saves_size), &h.saves_size, 8);
    memcpy(blob + offsetof(struct VpHead, mode), &mode, 8);
    memcpy(blob + offsetof(struct VpHead, frame_hook), &frame_hook, 8);
    memcpy(blob + offsetof(struct VpHead, by_data), &by_data, 8);
    h.frame_hook = frame_hook;
    memcpy(blob + h.tramp_slot, &tramp, 8);
    memcpy(blob + h.frame_tramp_slot, &frame_tramp, 8);
    struct Entry e[HOOK_WATCH];
    uint8_t tr[sizeof g_hooks] = {0}, check[sizeof tr];
    if (g_only_data) {
        if (gate_build(pid, near) || gate_add(pid, near, HOOK_PED, g_game->ped, base + (mode == VP_MODE_ASM ? h.asm_stub : h.hook_stub)) ||
            mem_read(pid, first, tr, sizeof tr)) { printf("no pude preparar la puerta\n"); return GIVE_UP; }
    } else if (hook_look(pid, HOOK_PED, &e[HOOK_PED]) || hook_look(pid, HOOK_DRAW, &e[HOOK_DRAW]) ||
        entry_slot(tr, near, HOOK_PED, g_game->ped, &e[HOOK_PED], base + (mode == VP_MODE_ASM ? h.asm_stub : h.hook_stub)) ||
        entry_slot(tr + HOOK_STEP, near, HOOK_DRAW, g_game->draw_reset, &e[HOOK_DRAW], base + h.frame_stub)) { printf("no pude preparar los enganches\n"); return GIVE_UP; }
    if (mem_write(pid, base, blob, (uint32_t)len)) { printf("write del blob fallo\n"); return GIVE_UP; }
    if (!g_only_data && mem_write(pid, first, tr, sizeof tr)) { printf("write del trampolin fallo\n"); return GIVE_UP; }
    uint8_t* back = malloc(len);
    int same = back != 0;
    for (size_t off = 0; same && off < len; off += 0x1000) {
        const uint32_t n = len - off < 0x1000 ? (uint32_t)(len - off) : 0x1000;
        same = !mem_read(pid, base + off, back + off, n);
    }
    same = same && !memcmp(back, blob, len);
    free(back);
    tell_time("capa escrita");
    if (!same) { printf("el blob no quedo bien escrito: no lo ejecuto\n"); return GIVE_UP; }

    if (mem_read(pid, first, check, sizeof check) || memcmp(check, tr, sizeof tr)) {
        printf("el trampolin no quedo bien escrito: no parcheo\n");
        return GIVE_UP;
    }
    usleep(FORGET_MS * 1000);
    g_near = at.near_page;
    memcpy(g_hooks, tr, sizeof g_hooks);
    if (start_host(pid, base, &data, &h) != INSTALLED) return GIVE_UP;
    if (mem_read(pid, first, check, sizeof check) || memcmp(check, g_hooks, sizeof g_hooks)) {
        printf("el trampolin cambio durante init: no parcheo\n");
        unpatch_frame(pid, base, &h);
        return GIVE_UP;
    }
    if (!frame_hook) unpatch_frame(pid, base, &h);
    if (mem_read(pid, base + offsetof(struct VpHead, fetches), &g_fetches, 8)) g_fetches = 0;
    if (mem_read(pid, base + offsetof(struct VpHead, watches), &g_watches, 8)) g_watches = 0;
    *out_base = base;
    return INSTALLED;
}

#ifdef MODS_FOLDER
static uint8_t* read_host(size_t* len) {
    *len = (size_t)(vp_host_end - vp_host_begin);
    uint8_t* const p = malloc(*len);
    if (p) memcpy(p, vp_host_begin, *len);
    return p;
}

// USB is an import source in the manager, never an active mod root.
static const char* const kModRoots[] = {MODS_HOME};
enum { MOD_ROOTS = sizeof kModRoots / sizeof kModRoots[0] };
static int mod_roots(const char** roots) {
    for (int i = 0; i < MOD_ROOTS; ++i) roots[i] = kModRoots[i];
    return MOD_ROOTS;
}
static char g_mod_names[256];

static void prepare_say(const char* text) { printf("%s\n", text); }
static void prepare_notice(const char* text) { notice("VIModLoader: %s", text); }
static int prepare_open(void) { atomic_store(&g_page_busy, kPageModels); return screen_open(); }
static const struct PrepareHooks kPrepareHooks = {prepare_say, prepare_notice, prepare_open, screen_set, screen_close};
static const struct ManageHooks kManageHooks = {prepare_say, prepare_notice, page_busy, 0};

#define LIST_PATH VM_LIST
#define LIST_NAME "vimodloader/mods.txt"
#define WISHES_PATH SAVES_DIR "/" VM_WISHES_NAME

static void prepare_turn(void) {
    if (!manage_pause()) return;
    manage_grant(WISHES_PATH);
    prepare_idle(kModRoots, MOD_ROOTS);
    manage_note(LIST_PATH);
    manage_resume();
    atomic_store(&g_page_busy, 0);
}

static int g_data_shown = 1;
static void show_data(int pid) {
    static const char* const kSaid[] = {"no encuentro su caja", "ya lo ve", "puesto, solo de lectura", "no he podido"};
    const int is = box_give(pid);
    printf("/data para el juego: %s", kSaid[is]);
    if (is == BOX_FAILED) printf(" (errno %d)", errno);
    printf("\n");
    if (is == BOX_GIVEN) g_data_shown = 2;
}
static void hide_data(void) {
    if (!g_data_shown) return;
    const int left = box_take();
    if (g_data_shown == 2) printf("/data del juego: %s\n", left ? "aun en uso, lo quito luego" : "quitado");
    g_data_shown = left != 0;
}

static void tell_needs(const char* const* roots, int count) {
    struct ModSet s = {0};
    struct NeedList list = {0};
    for (int i = 0; i < count; i++) mods_add(&s, roots[i]);
    mods_needs(&s, &list, needs_gather);
    mods_free(&s);
    for (int i = 0; i < list.count; i++) {
        printf("mods: falta %s, que necesita: %s\n", list.line[i].what, list.line[i].users);
        notice("VIModLoader: %s is missing.\nThis will not work without it: %s", list.line[i].what, list.line[i].users);
    }
}

extern const uint8_t vp_tile_begin[], vp_tile_end[];
static void* put_tile(void* unused) {
    static const char* const kSaid[] = {"puesto", "ya estaba", "la otra vez no se acabo de poner: no lo intento mas", "no puedo escribir sus ficheros", "el sistema no lo admite"};
    int code = 0;
    const enum TileIs is = tile_put(SCREEN_PORT, vp_tile_begin, (size_t)(vp_tile_end - vp_tile_begin), tile_register, &code);
    printf("icono del menu: %s", kSaid[is]);
    if (is == TILE_REFUSED) printf(" (%08x)", (unsigned)code);
    if (is == TILE_PUT) printf(", %s", g_tile_calls.install ? "solo el nuestro" : "repasando todas las aplicaciones");
    printf("\n");
    if (is == TILE_PUT) notice("VIModLoader: its icon is now in Media.");
    return unused;
}
static void start_tile(void) {
    pthread_t thread;
    if (screen_port() != SCREEN_PORT) { printf("icono del menu: el puerto %d esta cogido, hoy no abrira la pagina\n", SCREEN_PORT); return; }
    char want[64];
    if (tile_due(want, SCREEN_PORT) == TILE_PUT) tile_calls();
    if (!pthread_create(&thread, 0, put_tile, 0)) pthread_detach(thread);
}

static void tell_unreadable(const char* folder) {
    DIR* const d = opendir(folder);
    const int why = errno;
    if (d) { closedir(d); return; }
    printf("Mods: cannot read %s (error %d)\n", folder, why);
    notice("VIModLoader: %s cannot be read (error %d).\nRestart the PS5 and send the loader again.", folder, why);
}

static int read_mods(int pid) {
    struct ModSet s = {0};
    char game[1024];
    const char* roots[MOD_ROOTS];
    const int count = mod_roots(roots), held = page_hold();
    struct stat list;
    if (held) manage_grant(WISHES_PATH);
    if ((!held || manage_note(LIST_PATH) > 0) && !lstat(LIST_PATH, &list) &&
        S_ISREG(list.st_mode) && list.st_size > 0) mods_note(&s, LIST_PATH, LIST_NAME, &list);
    if (prepare_look(roots, count, 0) == PREPARE_MISSING) notice("VIModLoader: there are new models to prepare. Close the game and wait for the notice.");
    if (box_game(pid, game, sizeof game)) game_files(&s, game);
    else printf("Game directory not found\n"), box_tell(pid);
    letters_note(&s);
    g_fresh_roots = &mod_roots, fresh_note(&s, MODS_HOME);
    tell_needs(roots, count);
    mods_gather(&s, roots, count);
    const int mods = s.mods, images = mods ? mods_images(&s, ASSETS_PATH) : 0, all = mods + s.loose ? mods + s.loose : mods_any(MODS_OFF);
    printf("Mods loaded: %d (%s), %d files in memory (%zu KB), %d on disk, %d skipped, %d images, %d models, %llu KB code\n", mods, s.names, s.files, s.size >> 10, s.on_disk, s.skipped, images, s.loose, (unsigned long long)(s.dll_room >> 10));
    snprintf(g_mod_names, sizeof g_mod_names, "%s", s.names);
    if (s.loose) snprintf(g_mod_names + strlen(g_mod_names), sizeof g_mod_names - strlen(g_mod_names), "%s%d models", mods ? ", " : "", s.loose);
    g_models_in = s.loose;
    if (s.loose) show_data(pid);
    free(g_from_folder.pack);
    g_from_folder.pack = s.pack, g_from_folder.size = s.size, g_from_folder.dll_room = s.dll_room + FRESH_ROOM;
    s.pack = 0;
    mods_free(&s);
    if (held) manage_resume();
    return all;
}
#else
static uint8_t* read_host(size_t* len) {
    uint8_t* const p = slurp(BLOB_PATH, len);
    if (!p) printf("no puedo leer " BLOB_PATH "\n");
    return p;
}
#endif

static int same_contract(const struct VpHead* h, size_t len) {
    if (h->magic != VP_HEAD_MAGIC) { printf("fallo: " BLOB_PATH " no es un host.bin\n"); return 0; }
    if (h->abi != VP_HEAD_ABI) {
        printf("fallo: host.bin es de la version %u y este cargador, de la %u: hay que poner %s. No toco el juego\n", h->abi, VP_HEAD_ABI,
               h->abi > VP_HEAD_ABI ? "el cargador nuevo" : "un host.bin nuevo");
        return 0;
    }
    if (h->tramp_slot + 8 > len || h->frame_tramp_slot + 8 > len) { printf("fallo: host.bin tiene la cabecera rara\n"); return 0; }
    return 1;
}

static int pick_layer(uint8_t** blob, size_t* len) {
    struct VpHead h;
    for (size_t left = *len, size; left; *blob += size, left -= size) {
        memset(&h, 0, sizeof h);
        if (left >= sizeof h) memcpy(&h, *blob, sizeof h);
        size = h.near_file + h.far_file + h.move_sites * 4;
        if (!same_contract(&h, left)) return 0;
        if (size < sizeof h || size > left) { printf("fallo: host.bin esta incompleto\n"); return 0; }
        if (h.game != g_game->number) continue;
        *len = h.near_file + h.far_file;
        return !move_layer(*blob, *len, *blob + *len, h.move_sites);
    }
    printf("fallo: host.bin no lleva la capa de la %s: no toco el juego\n", g_game->name);
    return 0;
}

static int install(int pid) {
    g_told = 0;
    const int mode = mode_to_run(read_mode());
    if (mode == VP_MODE_UNKNOWN) { printf("modo desconocido: no hago nada\n"); return GIVE_UP; }

    const int frame_hook = vp_mode_has_frame_hook(mode);
    if (g_only_data && mode != VP_MODE_LOOK && !data_ready(pid)) {
        printf("las casillas de los guiones no tienen lo que se espera: el juego se esta abriendo, o hay otro programa en ellas\n");
        g_slots_taken = 1;
        return RETRY;
    }
    g_slots_taken = 0;
    for (int n = 0; !g_only_data && n < HOOK_WATCH; n++) {
        struct Entry e;
        if (!hook_look(pid, n, &e)) continue;
        entry_tell(pid, hooked_name(n), hooked_fn(n));
        g_slots_taken = 1;
        return RETRY;
    }
    if (mode == VP_MODE_LOOK) { look(pid); return GIVE_UP; }
#ifdef MODS_FOLDER
    if (!read_mods(pid)) {
        printf("No mods installed\n");
        notice("VIModLoader: no mods in " MODS_HOME);
        return GIVE_UP;
    }
#endif
    tell_time("carpeta leida");
    size_t len = 0;
    uint8_t* const layers = read_host(&len);
    if (!layers) return RETRY;
    uint8_t* blob = layers;
    if (!pick_layer(&blob, &len)) { free(layers); return GIVE_UP; }
    struct VpHead h;
    memcpy(&h, blob, sizeof h);
    uint64_t base = 0;
    int st = prepare(pid, blob, len, (uint64_t)mode, &base);
    free(layers);
    if (st != INSTALLED) return st;
    base_glob = base;
    if (mode == VP_MODE_INIT) { printf("modo init: no parcheo\n"); return GIVE_UP; }

    const uint64_t dest = mode == VP_MODE_RAW ? tramp_va(g_near, HOOK_PED) : jump_va(g_near, HOOK_PED);
    printf("paso: %s\n", g_only_data ? "las casillas de los guiones" : "gancho del turno de los guiones");
    if (g_only_data) {
        if ((frame_hook && turn_on(pid, base, &h)) || gate_open(pid, g_near)) { printf("no pude cambiar las casillas de los guiones\n"); return GIVE_UP; }
        printf("host instalado por datos: pid %d base 0x%llx puerta 0x%llx\n", pid, (unsigned long long)base, (unsigned long long)(g_near + GATE_CODE));
        return INSTALLED;
    }
    if ((st = hook_put(pid, HOOK_PED, base + (mode == VP_MODE_ASM ? h.asm_stub : h.hook_stub), dest)) != INSTALLED) return st;
    uint64_t real = 0;
    const uint64_t pad_read = base + h.pad_read;
    if (mem_read(pid, base + offsetof(struct VpHead, pad_real), &real, 8)) real = 0;
    if (real) printf("filtro del mando: %s\n", mem_write(pid, g_game->slot_pad, &pad_read, 8) ? "fallo" : "puesto");
    printf("host instalado: pid %d base 0x%llx destino 0x%llx dibujo %s\n", pid,
           (unsigned long long)base, (unsigned long long)dest,
           frame_hook ? "si" : "no");
    return INSTALLED;
}

static int g_door = -1;
static int only_loader(void) {
    const int s = g_door = socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return 0;
    struct sockaddr_in a = {0};
    a.sin_family = AF_INET;
    a.sin_port = htons(LOCK_PORT);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(s, (struct sockaddr*)&a, sizeof a) == 0 && listen(s, 1) == 0) return 1;
    close(s), g_door = -1;
    return 0;
}

#ifdef MODS_FOLDER
static void step_aside(void) {
    if (g_relief < 0 || g_data_shown || !manage_pause()) return;
    manage_resume();
    printf("Another loader took over. Entering idle mode\n");
    manage_stop();
    disk_clear();
    free(g_from_folder.pack), g_from_folder.pack = 0;
    close(g_door);
    if (g_say) say_keep(), fclose(g_say), g_say = 0;
    kernel_rest();
    handover_reply(g_relief, HANDOVER_YES);
    for (;;) sleep(60);
}
#define TAKE_TRIES 50
#define TAKE_MS 100
static int take_over(void) {
    notice("VIModLoader " VIMODLOADER " is starting.\nAnother one is already running: this can take half a minute.");
    const enum HandoverSaid said = handover_ask(LOCK_PORT, VP_BUILD);
    for (int i = 0; said == HANDOVER_YES && i < TAKE_TRIES; i++, usleep(TAKE_MS * 1000)) if (only_loader()) return 1;
    notice("%s", said == HANDOVER_SAME ? "VIModLoader is already running."
               : said == HANDOVER_GAME ? "Another version of VIModLoader is running.\nClose the game first, then send this one again."
               : said == HANDOVER_OLD  ? "An older VIModLoader is already running.\nRestart the PS5 to use this one."
                                       : "Another version of VIModLoader is running and it is busy.\nTry again in a moment, or restart the PS5.");
    return 0;
}
#endif

static void print_counters(int pid) {
    uint64_t d[4], f[3];
    if (!base_glob || mem_read(pid, base_glob + offsetof(struct VpHead, dbg), d, sizeof d) ||
        mem_read(pid, base_glob + offsetof(struct VpHead, frame_dbg), f, sizeof f))
        return;
    fprintf(stdout, "dbg entra %llu tick %llu cuerpo %llu sale %llu | frames %llu dibujos %llu ocupado %llu\n",
           (unsigned long long)d[0], (unsigned long long)d[1], (unsigned long long)d[2],
           (unsigned long long)d[3], (unsigned long long)f[0], (unsigned long long)f[1],
           (unsigned long long)f[2]);
}

static int can_enter(int pid) {
    static int seen_pid;
    static uint64_t since;
    uint8_t first = 0;
    if (seen_pid != pid) seen_pid = pid, since = 0;
    if (!import_at(pid, g_game->slot_malloc) || !import_at(pid, g_game->slot_memset)) return 0;
    if (g_only_data) since = since ? since : now_ms();
    if (!g_only_data && !since && !mem_read(pid, g_game->logo_fn, &first, 1) && first == 0xe9) since = now_ms();
    return (since && now_ms() - since >= ENTER_AFTER_MS) || now_ms() - g_born >= ENTER_MS;
}

enum { GAME_WAIT, GAME_KNOWN, GAME_STRANGE };
static int game_hidden(int pid) {
    const uint64_t base = (uint64_t)kernel_dynlib_mapbase_addr(pid, 0);
    uint8_t code[GAME_MARK_SIZE];
    const int read = base && !mem_read(pid, base, code, sizeof code), hidden = only_runs(pid, base) || (read && all_zero(code, sizeof code));
    printf("el juego empieza en 0x%llx%s\n", (unsigned long long)base, hidden ? " y su codigo esta protegido" : read ? "" : " y no se ha podido mirar su codigo");
    return hidden;
}
static const struct GameVersion* hidden_game(int pid, int forced) {
    static int seen_pid;
    static uint64_t since;
    const uint64_t base = (uint64_t)kernel_dynlib_mapbase_addr(pid, 0);
    const struct GameVersion* const g = game_by_data(pid, base, forced);
    if (!g) return since = 0, g;
    if (seen_pid != pid || !since) seen_pid = pid, since = now_ms();
    return forced || only_runs(pid, base) || only_runs(pid, g->ped) || now_ms() - since >= HIDDEN_MS ? g : 0;
}
static int g_hidden;
static int know_game(int pid) {
    const int forced = mode_wants_data(read_mode());
    g_only_data = 0, g_ours_count = 0, g_shift = 0;
    g_game = forced ? 0 : game_version(pid);
    if (g_game && code_locked(pid, g_game, 0)) g_game = 0;
    if (!g_game && (g_game = hidden_game(pid, forced))) g_only_data = 1;
    if (g_game) {
        printf("Game version: %s\n", g_game->name);
        if (g_only_data) printf("%s: entro solo por los datos. El juego empieza en 0x%llx\n", forced ? "me lo piden" : "su codigo esta protegido", (unsigned long long)(GAME_HOME + g_shift));
        return GAME_KNOWN;
    }
    if (now_ms() - g_born < KNOW_MS) return GAME_WAIT;
    g_hidden = game_hidden(pid);
    printf("Unsupported game version. Expected:");
    const uint64_t base = (uint64_t)kernel_dynlib_mapbase_addr(pid, 0);
    int level = 0;
    intptr_t where = 0;
    for (size_t i = 0; i < GAMES; i++) printf(" %s (%d de %d constantes suyas)", kGames[i].name, base >= GAME_HOME ? data_marks_seen(pid, &kGames[i], base - GAME_HOME) : 0, GAME_MARKS);
    printf("\nprimera pagina: 0x%016llx\n", (unsigned long long)page_entry(pid, base, &level, &where));
    return GAME_STRANGE;
}
static void tell_strange(int pid) {
#ifdef MODS_FOLDER
    static const char* const kTitles[] = {"PPSA38500", "PPSA01547"};
    char title[BOX_TITLE + 1];
    for (size_t i = 0; box_title(pid, title) && i < sizeof kTitles / sizeof *kTitles; i++)
        if (!strcmp(title, kTitles[i])) { notice(g_hidden ? "VIModLoader: this console protects the game code. It will open without mods." : "VIModLoader: this version of the game is not supported. It will open without mods."); return; }
#else
    (void)pid;
#endif
}

static void wait_for_game(int seen, int entering) {
    kernel_rest();
    for (int ms = 0; ms < POLL_S * 1000; ms += WATCH_GAME_MS) {
        usleep(WATCH_GAME_MS * 1000);
        if ((entering && now_ms() - g_born < HURRY_MS) || find_game() != seen) return;
    }
}

static int hook_present(int pid) {
    if (g_only_data) return gate_there(pid);
    uint8_t now[PROLOGUE_LEN];
    return mem_read(pid, g_game->ped, now, sizeof now) || (memcmp(now, kPrologue, sizeof now) && memcmp(now, g_entry[HOOK_PED].was, sizeof now));
}
#define HOOK_AGAIN 5
static int g_again;
static void hook_again(int pid) {
    uint64_t dest = 0;
    if (g_again >= HOOK_AGAIN) return;
    memcpy(&dest, g_hooks + HOOK_PED * HOOK_STEP + HOOK_JUMP + 6, sizeof dest);
    const int st = hook_put(pid, HOOK_PED, dest, jump_va(g_near, HOOK_PED));
    printf("otro programa ha quitado nuestro gancho: %s\n", st == INSTALLED ? "puesto otra vez" : "no pude volver a ponerlo");
    if (++g_again == HOOK_AGAIN) printf("lo quita siempre: no insisto\n");
}

static void announce(int st) {
#ifdef MODS_FOLDER
    if (g_told) return;
    if (st == INSTALLED && !g_mod_names[0]) notice("VIModLoader: your mods are turned off.\nTurn them on from the pause menu, or in VIModLoader with the game closed.");
    else if (st == INSTALLED) notice("VIModLoader: mods loaded\n%s", g_mod_names);
    else if (g_mod_names[0]) notice("VIModLoader: could not load the mods. Check " SAY_PATH);
#else
    (void)st;
#endif
}

static void tell_taken(void) {
#ifdef MODS_FOLDER
    if (g_slots_taken) notice("VIModLoader: could not load your mods. Something else is already using the game's scripts.\nClose the game and open it again with VIModLoader already running.");
#endif
}

#ifdef MODS_FOLDER
#define STARTS_PATH VM_STARTS
#define STARTS_GOOD_MS 90000
#define STARTS_TELL 2
static int g_starts = -1;
static void starts_write(int n) {
    FILE* const f = fopen(STARTS_PATH, "w");
    if (!f) return;
    fprintf(f, "%d\n", n), fflush(f), fsync(fileno(f)), fclose(f);
}
static void starts_begin(void) {
    static uint64_t counted;
    int n = 0;
    if (counted == g_born) return;
    counted = g_born;
    FILE* const f = fopen(STARTS_PATH, "r");
    if (f) { if (fscanf(f, "%d", &n) != 1 || n < 0) n = 0; fclose(f); }
    if (n >= STARTS_TELL) {
        printf("Warning: the game exited early on the last %d attempts\n", n);
        notice("VIModLoader: the game closed early the last %d times.\nClose it, open VIModLoader and turn off or reset your mods.", n);
    }
    starts_write(g_starts = n + 1);
}
static void starts_good(void) { if (g_starts > 0) starts_write(g_starts = 0); }
#endif
#define STRANGE_LIMIT 30
int main(void) {
    setvbuf(stdout, 0, _IOLBF, 0);
    signal(SIGPIPE, SIG_IGN);
#ifdef MODS_FOLDER
    kernel_rest();
    if (!only_loader() && !take_over()) return 1;
    if (!vm_prepare_storage()) return 1;
    say_open();
    const int backup = vm_backup();
    if (backup < 0) { printf("Error creating save backup. Stopping before mod initialization.\n"); say_keep(); return 1; }
    printf("Save backup %s\n", backup ? "ready" : "skipped (no saves)");
    printf("Console: firmware %08x, loader " VIMODLOADER "\n", kernel_get_fw_version());
    say_keep();
    prepare_start(&kPrepareHooks, CONVERTED_HOME);
    page_start(g_door, &kManageHooks);
    notice("VIModLoader " VIMODLOADER "\nMods folder: " MODS_HOME);
    tell_unreadable(MODS_HOME);
    if (find_game() < 0) {
        const char* roots[MOD_ROOTS];
        tell_needs(roots, mod_roots(roots));
    }
#else
    if (!only_loader()) { printf("Another loader is running. Exiting\n"); return 1; }
    if (!vm_prepare_storage()) return 1;
#endif
#ifdef MODS_FOLDER
    start_tile();
    say_keep();
#endif
#if defined(SAY_PATH) && !defined(MODS_FOLDER)
    say_open();
#endif
    mem_begin();
    kernel_rest();
    printf("Waiting for the game\n");
#ifdef MODS_FOLDER
    say_keep();
#endif
    int gave_up = -1;
    int seen = -1, entering = 0;
    int strange = 0, idle = 0;
    for (;; g_done > 0 && g_done == seen ? wait_and_serve(g_done) : wait_for_game(seen, entering)) {
        const int pid = find_game();
        const int fresh = pid != seen;
        seen = pid, entering = 0;
        if (fresh) g_born = now_ms(), mem_new_game();
#ifdef MODS_FOLDER
        page_turn(g_door, pid >= 0);
#endif
        if (pid < 0) {
            if (!idle++) disk_let_go(), printf("Game closed\n");
            g_done = -1;
#ifdef MODS_FOLDER
            hide_data();
            step_aside();
            prepare_turn();
#endif
            continue;
        }
        idle = 0;
        if (fresh) strange = 0;
        if (pid == gave_up) continue;
        if (pid == g_done) {
            print_log(pid);
            sync_files(pid);
            print_counters(pid);
#ifdef MODS_FOLDER
            if (now_ms() - g_born >= STARTS_GOOD_MS) starts_good();
#endif
            if (!hook_present(pid) && g_only_data) { printf("hook perdido, reinstalo\n"); g_done = -1; }
            else if (!hook_present(pid)) hook_again(pid);
            continue;
        }
        if (fresh) printf("New game process, PID %d\n", pid), g_game = 0, g_again = 0;
        if (!g_game) {
            const int known = know_game(pid);
            if (known == GAME_STRANGE) gave_up = pid, tell_strange(pid);
            if (known != GAME_KNOWN) { entering = known == GAME_WAIT; continue; }
        }
        if (!can_enter(pid)) { entering = 1; continue; }
        base_glob = 0;
#ifdef MODS_FOLDER
        starts_begin();
#endif
        const int st = install(pid);
        if (st == INSTALLED) g_done = pid;
        else if (st == GIVE_UP) gave_up = pid;
        else if (++strange == STRANGE_LIMIT) {
            printf("%s: lo dejo\n", g_slots_taken ? "otro programa sigue ocupando lo que hace falta para entrar" : "no reconozco este juego");
            gave_up = pid;
            if (find_game() == pid) tell_taken();
        }
        if (g_done == pid || (gave_up == pid && strange < STRANGE_LIMIT && find_game() == pid)) announce(st);
    }
}
