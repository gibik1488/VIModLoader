// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#include "loader.h"

#include <stdlib.h>

#include "except.h"
#include "folders.h"
#include "fresh.h"
#include "gone.h"
#include "host_api.h"
#include "host_tables.h"
#include "labels.h"
#include "pc_code.h"
#include "pc_script.h"
#include "pcimage.h"
#include "phone_app.h"
#include "vfs.h"
#include "vfs_disk.h"
#include "vise_core.h"
#include "win.h"

namespace vp {
namespace pe {
namespace {

constexpr int kDlls = 16;
constexpr uint32_t kProcessDetach = 0, kProcessAttach = 1, kPage = 0x1000;
#ifndef VP_DLL_ROOM
#define VP_DLL_ROOM 0x180000
#endif
alignas(kPage) uint8_t g_own_room[VP_DLL_ROOM];
uint8_t* g_room = g_own_room;
size_t g_room_size = sizeof g_own_room, g_room_used;
Image g_images[kDlls];
struct Room { uint8_t* at; size_t size; } g_rooms[kDlls];
const Module* g_out[kDlls];
char g_paths[kDlls][kVfsName + 8];
const char* const kWindows[] = {"kernel32.dll", "kernelbase.dll", "ntdll.dll", "user32.dll", "gdiplus.dll", "winmm.dll", "ucrtbase.dll", "xinput1_4.dll", "bcrypt.dll",
                                 "advapi32.dll", "shell32.dll", "gdi32.dll", "xaudio2_9.dll", "xaudio2_8.dll"};
constexpr int kWindowsCount = sizeof kWindows / sizeof kWindows[0];
uint8_t g_bases[2 + kWindowsCount];
int g_count;
struct Outcome { char module[kVfsName]; const char* problem; } g_outcomes[kDlls + 8];
int g_outcome_count;

bool ends_with(const char* s, const char* end) {
    const size_t n = strlen(s), m = strlen(end);
    return n >= m && !strcasecmp(s + n - m, end);
}
bool is_dll_of(const char* path, const char* folder) {
    const size_t len = strlen(folder);
    return !strncasecmp(path, folder, len) && !strchr(path + len, '/') && (ends_with(path, ".dll") || ends_with(path, ".asi"));
}

struct Candidate { const char* name; const VfsFile* file; const VpDiskFile* placed; };

size_t pages(size_t n) { return (n + kPage - 1) & ~size_t{kPage - 1}; }
Status put(const Candidate& c, Image* image) {
    if (c.placed) return image_adopt(reinterpret_cast<uint8_t*>(c.placed->placed), c.placed->placed_size, &resolve_import, image);
    const Status s = image_load(reinterpret_cast<const uint8_t*>(c.file->data), c.file->size, g_room + g_room_used, g_room_size - g_room_used, &resolve_import, image);
    if (s != Status::Ok) return s;
    g_rooms[image - g_images] = {g_room + g_room_used, pages(image->size)};
    g_room_used += pages(image->size);
    return s;
}

const char* problem_name(Status s) {
    static const char* const kNames[] = {"", "it is not a Windows mod", "it is not a 64-bit mod", "not enough memory", "damaged file", "damaged file", "it needs something VIModLoader does not have", "damaged file"};
    return kNames[static_cast<int>(s)];
}
void note_outcome(const char* path, const char* problem) {
    const char* const name = strrchr(path, '/') + 1;
    for (int i = 0; i < g_outcome_count; i++)
        if (!strcasecmp(g_outcomes[i].module, name)) return void(g_outcomes[i].problem = problem);
    if (g_outcome_count == static_cast<int>(sizeof g_outcomes / sizeof g_outcomes[0])) return;
    Outcome& o = g_outcomes[g_outcome_count++];
    snprintf(o.module, sizeof o.module, "%s", name), o.problem = problem;
}
const char* load_it(const Candidate& c);
bool is_vise(const Image& image) { return image_export(image, "vise_plugin_init"); }
void vise_module() {
    static uint8_t base;
    if (!base) base = 1, module_add({"vise_core.dll", "vise_core.dll", &base, 1, nullptr, vise_core_table(), false});
}
const char* start(const Image& image, const char* name);
bool load(const Candidate& c) {
    const char* const problem = load_it(c);
    note_outcome(c.name, problem);
    return !*problem;
}
const char* load_it(const Candidate& c) {
    if (g_count == kDlls) return logf("[pe] no caben mas DLL: %s", c.name), "too many mods at once";
    Image& image = g_images[g_count];
    char* const path = g_paths[g_count];
    strcpy(path, c.name);
    for (char* p = path; *p; p++) *p = *p == '/' ? '\\' : static_cast<char>(vp_disk_letter(*p));
    const char* const name = strrchr(path, '\\') + 1;
    if (c.placed && !c.placed->placed) return logf("[pe] %s no carga: el cargador no encontro memoria para ella", name), "not enough memory";
    const Status s = put(c, &image);
    if (s != Status::Ok) return logf("[pe] %s no carga: %s", name, status_name(s)), problem_name(s);
    if (!threads_add_image(&image) || !module_add({name, path, image.base, image.size, &image, nullptr, false}))
        return logf("[pe] %s no carga: no caben mas modulos", name), "too many mods at once";
    g_count++;
    if (is_vise(image)) vise_module();
    return start(image, name);
}
const char* start(const Image& image, const char* name) {
    if (!thread_enter(thread_game())) return logf("[pe] %s no arranca: no se puede poner gs:", name), "it cannot run on this console";
    for (void* const* call = image.tls_callbacks; call && *call; call++)
        reinterpret_cast<MsFn<void, void*, uint32_t, void*>>(*call)(image.base, kProcessAttach, nullptr);
    const int ok = !image.entry || reinterpret_cast<MsFn<int, void*, uint32_t, void*>>(image.entry)(image.base, kProcessAttach, nullptr);
    logf("[pe] %s: %u KB, DllMain %s", name, image.size >> 10, ok ? "bien" : "dice que no");
    return ok ? "" : "the mod turned itself off";
}

Candidate next_dll(const char* folder, const char* last) {
    Candidate next{};
    const auto look = [&](const Candidate& c) {
        if (!is_dll_of(c.name, folder) || (last && vp_disk_compare(c.name, last) <= 0)) return;
        if (!next.name || vp_disk_compare(c.name, next.name) < 0) next = c;
    };
    for (int i = 0; i < kVfsFiles; i++)
        if (const VfsFile& f = vfs_table()[i]; !f.removed) look({f.name, &f, nullptr});
    for (int i = 0; i < disk_count(); i++)
        if (disk_at(i)->flags & VP_DISK_DLL) look({disk_name(i), nullptr, disk_at(i)});
    return next;
}

constexpr char kModsFolder[] = "mods/";
int refresh_files(const char* module) {
    char names[kVfsFiles / 4][kVfsName];
    char start[kVfsName];
    const char* const dot = strrchr(module, '.');
    snprintf(start, sizeof start, "%s%.*s", kModsFolder, static_cast<int>(dot ? dot - module : static_cast<long>(strlen(module))), module);
    const size_t n = strlen(start);
    int count = 0, changed = 0;
    for (int i = 0; i < kVfsFiles && count < kVfsFiles / 4; i++) {
        const VfsFile& f = vfs_table()[i];
        if (f.name[0] && !f.version && !f.removed && !strncasecmp(f.name, start, n) && (f.name[n] == '.' || f.name[n] == '/') && !is_dll_of(f.name, kModsFolder)) strcpy(names[count++], f.name);
    }
    for (int i = 0; i < count; i++) changed += fresh_take(names[i]) == Fresh::Changed;
    return changed;
}
int loaded_as(const char* module) {
    for (int i = 0; i < g_count; i++)
        if (!strncmp(g_paths[i], "mods\\", 5) && !strcasecmp(g_paths[i] + 5, module)) return i;
    return -1;
}
void forget_all(const Gone& g) {
    vicehook_forget(g), input_forget(g), menu_forget(g), native_watch_forget(g), vectored_forget(g), windows_forget(g), sound_forget(g), xaudio_forget(g);
    once_forget(g), pc_tick_forget(g), pc_code_forget(g), pc_sites_forget(g);
}
bool unload(int i, const char* name) {
    constexpr int kTurns = 300;
    const Image& image = g_images[i];
    const Gone g = {reinterpret_cast<uint64_t>(image.base), image.size};
    int turn = 0;
    while (!threads_stop(g))
        if (++turn == kTurns || !thread_yield(0)) return false;
    if (!thread_enter(thread_game())) return false;
    logf("[pe] %s: se le avisa de que se descarga", name);
    if (image.entry) reinterpret_cast<MsFn<int, void*, uint32_t, void*>>(image.entry)(image.base, kProcessDetach, nullptr);
    for (void* const* call = image.tls_callbacks; call && *call; call++)
        reinterpret_cast<MsFn<void, void*, uint32_t, void*>>(*call)(image.base, kProcessDetach, nullptr);
    threads_stop(g);
    forget_all(g);
    logf("[pe] %s: descargado", name);
    return true;
}
const char* put_again(int i, const VfsFile& f, const char* name, bool* stopped) {
    Image& image = g_images[i];
    Room& room = g_rooms[i];
    const Module* const module = g_out[i] ? g_out[i] : module_at(image.base);
    const size_t need = pages(image_room(reinterpret_cast<const uint8_t*>(f.data), f.size));
    if (!need) return "the new file is damaged or still being copied";
    const bool elsewhere = need > room.size;
    if (elsewhere && need > g_room_size - g_room_used) return "the new version is bigger and does not fit. Restart the game";
    if (!module) return "it is not there";
    if (!g_out[i] && !unload(i, name)) return "it is busy. Try again";
    *stopped = true, g_out[i] = nullptr;
    if (elsewhere) room = {g_room + g_room_used, need}, g_room_used += need;
    const Status s = image_load(reinterpret_cast<const uint8_t*>(f.data), f.size, room.at, room.size, &resolve_import, &image);
    if (s != Status::Ok) image = {};
    module_change(module, {module->name, module->path, image.base, image.size, image.base ? &image : nullptr, nullptr, false});
    if (!threads_image_changed(&image)) return "not enough memory";
    return s != Status::Ok ? problem_name(s) : start(image, name);
}

}

const char* load_problem(const char* module) {
    for (int i = 0; i < g_outcome_count; i++) if (!strcasecmp(g_outcomes[i].module, module)) return g_outcomes[i].problem;
    return nullptr;
}
const char* reload_mod(const char* module, bool* changed) {
    char name[kVfsName];
    *changed = false;
    if (snprintf(name, sizeof name, "%s%s", kModsFolder, module) >= static_cast<int>(sizeof name)) return "its name is too long";
    const int i = loaded_as(module);
    if (i >= 0 && !g_images[i].base) return "it could not be loaded before. Restart the game";
    if (i >= 0 && !g_rooms[i].at) return "it is too big to reload. Restart the game";
    if (i >= 0 && is_vise(g_images[i])) return "it is a VISE plugin. Restart the game";
    if (!thread_enter(thread_game())) return "it cannot run on this console";
    logf("[pe] %s: otra vez, con el juego abierto", module);
    if (fresh_can()) {
        const Fresh f = fresh_take(name);
        if (f == Fresh::Gone) return "its file is not in the mods folder";
        if (f == Fresh::Failed) return "its file could not be read. Try again";
        *changed = f == Fresh::Changed;
        const int others = refresh_files(module);
        logf("[pe] %s: %s; de lo suyo han cambiado %d ficheros", module, *changed ? "el del disco es otro" : "es el mismo de antes", others);
    } else logf("[pe] %s: este cargador no da los ficheros de ahora: el de antes", module);
    const VfsFile* const f = vfs_find(name);
    if (!f) return "only the mods in the mods folder can be reloaded";
    if (i < 0 && file_exports(reinterpret_cast<const uint8_t*>(f->data), f->size, "vise_plugin_init")) return "it is a VISE plugin. Restart the game";
    if (i < 0) return load({f->name, f, nullptr}) ? "" : load_problem(module);
    bool stopped = false;
    const char* const problem = put_again(i, *f, module, &stopped);
    if (stopped) note_outcome(name, problem);
    return problem;
}
const char* unload_mod(const char* module) {
    const int i = loaded_as(module);
    if (i < 0) return "only the mods in the mods folder can be turned off now";
    if (!g_images[i].base || g_out[i]) return "";
    if (!g_rooms[i].at) return "it is too big. It turns off when you close the game";
    if (is_vise(g_images[i])) return "it is a VISE plugin. It turns off when you close the game";
    if (!thread_enter(thread_game())) return "it cannot run on this console";
    const Module* const m = module_at(g_images[i].base);
    if (!m) return "it is not there";
    if (!unload(i, module)) return "it is busy. Try again";
    module_change(m, {m->name, m->path, nullptr, 0, nullptr, nullptr, false});
    g_out[i] = m;
    return "";
}
static bool g_loose_vise;
static bool also_plugin(const char* name) {
    const char* const leaf = strrchr(name, '/') + 1;
    const auto same = [leaf](const char* other) {
        const char* const slash = strrchr(other, '/');
        return slash && !strcasecmp(slash + 1, leaf) && (!strncasecmp(other, "plugins/", 8) || !strncasecmp(other, "packages/", 9));
    };
    for (int i = 0; i < kVfsFiles; i++) if (const VfsFile& f = vfs_table()[i]; !f.removed && same(f.name)) return true;
    for (int i = 0; i < disk_count(); i++) if (disk_at(i)->flags & VP_DISK_DLL && same(disk_name(i))) return true;
    return false;
}
static bool load_mod(const Candidate& c) {
    const int at = g_count;
    if (!load(c)) return false;
    if (is_vise(g_images[at]) && !also_plugin(c.name)) g_loose_vise = true, vise_add(&g_images[at], strrchr(g_paths[at], '\\') + 1);
    return true;
}
int load_mods(uint8_t* room, size_t size) {
    if (room) g_room = room, g_room_size = size;
    disk_set_pause([] {
        slot_held(1);
        const bool given = thread_yield(0);
        return slot_held(-1), given;
    });
    const bool placed = pc_code_install();
    if (placed) pc_sites_keep(pc_request()->base);
    logf("[pe] funciones del juego de PC: %s", placed ? "puestas" : "sin sitio, los mods que las llamen apagaran esa parte");
    pc_show_header();
    labels_install(VP_TABLE_LABEL_LOOKUP, VP_TEXTS_STORE, VP_TEXTS_TAKE, VP_TEXTS_LEAVE, &host_log), phone_labels = {&label_key, &label_clear};
    static_assert(kTlsGame == 16, "el que deja libre tls_slot");
    if (placed && thread_game()) thread_game()->tls[kTlsGame] = pc_script_install(pc_base()), thread_game()->tls[0] = pc_script_first();
    module_add({"game.exe", "game.exe", reinterpret_cast<uint8_t*>(pc_base()), pc_size(), nullptr, nullptr, false});
    module_add({"ViceHook.dll", "ViceHook.dll", &g_bases[0], 1, nullptr, vicehook_table(), false});
    module_add({"UiKit.dll", "mods\\UiKit.dll", &g_bases[1], 1, nullptr, uikit_table(), false});
    for (int i = 0; i < kWindowsCount; i++)
        module_add({kWindows[i], kWindows[i], &g_bases[2 + i], 1, nullptr, nullptr, true});
    files_open_game();
    int started = 0;
    for (Candidate c = next_dll("mods/", nullptr); c.name; c = next_dll("mods/", c.name)) started += load_mod(c);
    return started;
}

static void load_plugin(const Candidate& c) {
    const int at = g_count;
    if (load(c)) vise_add(&g_images[at], strrchr(g_paths[at], '\\') + 1);
}
static void load_package(const char* folder) {
    char name[kVfsName];
    if (snprintf(name, sizeof name, "%svise.mod.json", folder) >= static_cast<int>(sizeof name)) return;
    size_t size = 0;
    char* const text = vfs_load(name, &size);
    if (!text) return;
    const auto find = [](const char* from, const char* end, char c) { return from ? static_cast<const char*>(memchr(from, c, static_cast<size_t>(end - from))) : nullptr; };
    constexpr char kKey[] = "\"plugins\"";
    const char *const end = text + size, *p = nullptr;
    for (const char* s = text; s + sizeof kKey <= end && !p; s++)
        if (!memcmp(s, kKey, sizeof kKey - 1)) p = s + sizeof kKey - 1;
    const char *from = find(p, end, '['), *const close = find(from, end, ']');
    while (close && (from = find(from, close, '"'))) {
        const char* const to = find(++from, close, '"');
        if (!to || snprintf(name, sizeof name, "%s%.*s", folder, static_cast<int>(to - from), from) >= static_cast<int>(sizeof name)) break;
        const char* const leaf = strrchr(name, '/') + 1;
        char where[kVfsName] = "";
        memcpy(where, name, static_cast<size_t>(leaf - name)), where[leaf - name] = '\0';
        Candidate c = next_dll(where, nullptr);
        while (c.name && strcasecmp(c.name, name)) c = next_dll(where, c.name);
        if (c.name) load_plugin(c);
        else logf("[pe] falta %s, del paquete", name);
        from = to + 1;
    }
    free(text);
}
void load_vise() {
    bool found = g_loose_vise;
    const auto start = [&] { found = true, vise_module(); };
    for (Candidate c = next_dll("plugins/", nullptr); c.name; c = next_dll("plugins/", c.name)) start(), load_plugin(c);
    int at = 0;
    for (FolderItem item; folder_item("packages", &at, &item);) {
        char folder[kVfsName];
        if (!item.folder || item.name[0] == '.' || snprintf(folder, sizeof folder, "packages/%s/", item.name) >= static_cast<int>(sizeof folder)) continue;
        start(), load_package(folder);
    }
    if (!found) return;
    folder_add("scripts");
    vise_start();
}

void load_page_plugins() {
    constexpr char kFolder[] = "plugins/";
    constexpr size_t kLen = sizeof kFolder - 1;
    constexpr int kMost = 4;
    static uint8_t bases[1 + kMost];
    static char paths[kMost][kVfsName + 8];
    module_add({"vise_core.dll", "vise_core.dll", &bases[0], 1, nullptr, nullptr, false});
    int n = 0;
    for (int i = 0; i < kVfsFiles && n < kMost; i++) {
        const VfsFile& f = vfs_table()[i];
        if (f.removed || strncmp(f.name, kFolder, kLen) || strchr(f.name + kLen, '/') || !(ends_with(f.name, ".asi") || ends_with(f.name, ".dll"))) continue;
        note_outcome(f.name, "");
        strcpy(paths[n], f.name);
        paths[n][kLen - 1] = '\\';
        module_add({paths[n] + kLen, paths[n], &bases[1 + n], 1, nullptr, nullptr, false, reinterpret_cast<const uint8_t*>(f.data), f.size});
        n++;
    }
    logf("[pe] las paginas del movil las ensena la capa; complementos de VISE atendidos: %d", n);
}

}
}
