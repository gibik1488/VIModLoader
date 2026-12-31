// VIModLoader. Copyright (C) 2026 flashierpeak. GPL-3.0: see LICENSE.
// https://github.com/flashierpeak/VIModLoader
#include "manage.h"
#include "snapshots.h"
#include <fcntl.h>

#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

#include "../convert/store.h"
#include "../convert/progress.h"
#include "../modpaths.h"
#include "../keymap_setting.h"
#include "../log_tail.h"
#include "../screen/screen_serve.h"
#include "board.h"
#include "ingame.h"
#include "online.h"
#include "install.h"
#include "saved.h"

namespace {
using namespace manage;
using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

constexpr ManagePaths kConsole = {VM_HOME, VM_DISABLED, "/mnt/usb%d", 8, VM_SAVES, VM_SAVES_OLD};
constexpr milliseconds kTurn{50}, kLookEvery{2000}, kPatience{3000};
constexpr size_t kStack = 1 << 20;
constexpr uint64_t kSpare = uint64_t{1} << 30;

struct State {
    ManageHooks hooks = {};
    Folders folders;
    std::string usb, saves, aside;
    int drives = 0;

    std::mutex lock;
    Board board;
    Order order;
    bool has_order = false;
    std::atomic<unsigned long long> changes{1};

    std::mutex quiet;
    std::atomic<bool> stopping{false};
    Meter meter;
    pthread_t worker = {}, checker = {};
    bool checking = false, console = false, pending = false;
    online::Store catalog, latest;
    std::array<unsigned, online::count> manual_checks{};
    Meter checking_meter;

    std::vector<Unit> mods, on_usb;
    std::map<std::string, uint32_t> ids;
    uint64_t stamp = 0;
    unsigned drives_seen = 0;

    uint64_t noted = 0;
    int noted_count = -1;
};
std::unique_ptr<State> g;

const char* busy() { return g->hooks.busy ? g->hooks.busy() : nullptr; }
void say(const std::string& text) { g->hooks.say(("mods: " + text).c_str()); }
void changed() { g->changes++; }

bool drive_there(int i, std::string* home) {
    char path[128];
    snprintf(path, sizeof path, g->usb.c_str(), i);
    struct stat in, over;
    *home = path;
    return !lstat(path, &in) && S_ISDIR(in.st_mode) && ((!stat((*home + "/..").c_str(), &over) && in.st_dev != over.st_dev) || !names_in(*home).empty());
}
unsigned drives_now() {
    unsigned bits = 0;
    std::string home;
    for (int i = 0; i < g->drives; i++) bits |= static_cast<unsigned>(drive_there(i, &home)) << i;
    return bits;
}
uint64_t stamp_of(uint64_t sum, const std::vector<std::string>& roots) {
    for (const std::string& root : roots) {
        sum = sum * 31 + change_time(root);
        for (const std::string& name : names_in(root)) if (!rules_is_log(name)) sum = sum * 31 + change_time(root + "/" + name) + std::hash<std::string>()(name);
    }
    return sum;
}
uint64_t mods_stamp(uint64_t sum) { return stamp_of(sum, {g->folders.mods, g->folders.off, g->folders.mods + "/mods", g->folders.off + "/mods"}); }
uint64_t stamp_now() { return mods_stamp(change_time(g->saves)); }
uint32_t id_of(const Unit& u) {
    const std::string path = u.folder + "/" + u.pieces[0];
    struct stat st;
    std::string who = "usb " + path;
    if (u.home.empty() && !lstat(path.c_str(), &st)) who = "mod " + std::to_string(st.st_dev) + " " + std::to_string(st.st_ino) + " " + u.key;
    return g->ids.emplace(who, static_cast<uint32_t>(g->ids.size() + 1)).first->second;
}
void look_at_mods() {
    g->stamp = stamp_now();
    std::vector<Unit> all = units_in(g->folders.mods), off = units_in(g->folders.off);
    std::vector<std::string> used = {g->folders.mods};
    mark_needs(&all, used);
    used.push_back(g->folders.off);
    mark_needs(&off, used);
    for (Unit& u : all) u.on = true;
    for (Unit& u : off) all.push_back(std::move(u));
    const std::vector<std::string> saved = names_in(g->saves);
    for (Unit& u : all) u.id = id_of(u), u.saved = u.kind != Kind::Archive && !saved_by(u, saved).empty();
    g->mods = std::move(all);
    if (g->console) g->catalog.scan(g->folders, g->mods);
}
void look_at_usb() {
    g->drives_seen = drives_now();
    g->on_usb.clear();
    std::string home;
    for (int i = 0; i < g->drives; i++) {
        if (!drive_there(i, &home)) continue;
        for (Unit& u : units_on_drive(home, base_of(g->folders.mods))) u.id = id_of(u), g->on_usb.push_back(std::move(u));
    }
}
uint64_t room() { return g->hooks.room ? g->hooks.room(g->folders.mods.c_str()) : convert::free_bytes(g->folders.mods); }

std::vector<Unit> rivals(const std::string& name, const std::vector<std::string>& modules) {
    std::vector<Unit> out;
    for (const Unit& u : g->mods) if (same_mod(u, lower(name), modules)) out.push_back(u);
    return out;
}
void publish() {
    std::vector<Row> mods, usb;
    const auto have = [](const Unit& u) {
        if (u.target.empty()) return "";
        const std::vector<Unit> same = rivals(u.target, u.modules);
        for (const Unit& s : same) if (s.on) return "on";
        return same.empty() ? "" : "off";
    };
    for (const Unit& u : g->mods) mods.push_back({u, u.kind == Kind::Archive ? have(u) : ""});
    for (const Unit& u : g->on_usb) usb.push_back({u, have(u)});
    const uint64_t free = room();
    std::lock_guard<std::mutex> hold(g->lock);
    if (g->console) g->board.catalog = g->catalog.json();
    g->board.mods = std::move(mods), g->board.usb = std::move(usb);
    g->board.drives = __builtin_popcount(g->drives_seen), g->board.free = free, g->board.ready = true;
    changed();
}
void look_at_all() {
    look_at_mods();
    look_at_usb();
    publish();
}

void stage_is(const char* stage, Why why = nullptr, const std::string& what = {}, bool over = false) {
    std::lock_guard<std::mutex> hold(g->lock);
    if (over) g->has_order = false;
    g->board.op.stage = stage, g->board.op.why = why ? why : "", g->board.op.what = what;
    changed();
}
bool leaving() { return g->stopping || g->meter.stop; }

template <class Change>
Why with_mods(bool patient, const Change& change) {
    const Clock::time_point until = Clock::now() + kPatience;
    for (bool told = false;; std::this_thread::sleep_for(kTurn)) {
        if (leaving()) return "stopped";
        std::unique_lock<std::mutex> alone(g->quiet, std::try_to_lock);
        if (alone.owns_lock() && !busy()) return change();
        // Wait for a moving conversion instead of failing after three seconds.
        // A stall only ends our wait. Never kill a writer or bypass its lock.
        if (!patient && Clock::now() > until) {
            char text[320];
            if (convert::progress.report(text, sizeof text)) say(text);
            if (!convert::progress.waiting()) return "busy";
        }
        if (patient && !told) stage_is("wait"), told = true;
    }
}

const Unit* find(uint32_t id) {
    for (const std::vector<Unit>* const list : {&g->mods, &g->on_usb}) for (const Unit& u : *list) if (u.id == id) return &u;
    return nullptr;
}

Why install(const Unit& u, bool replace, std::string* what) {
    Plan plan;
    if (Why why = plan_unit(u, &plan)) return why;
    const std::string inside = u.kind != Kind::Archive && !u.zip.empty() ? u.zip.substr(0, u.zip.rfind('/')) : "";
    const std::vector<Unit> olds = inside.empty() ? rivals(plan.name, plan.modules) : std::vector<Unit>();
    if (!olds.empty() && !replace) return "exists";
    const uint64_t free = room();
    if (free < plan.size + kSpare) {
        *what = std::to_string(plan.size + kSpare - free);
        return "room";
    }
    g->meter.done = 0, g->meter.total = plan.size;
    stage_is("run");
    const unsigned n = free_number(g->folders);
    if (Why why = stage(u, plan, g->folders, n, &g->meter)) return why;
    sync();
    return with_mods(true, [&]() -> Why {
        look_at_mods();
        const std::vector<Unit> now = inside.empty() ? rivals(plan.name, plan.modules) : std::vector<Unit>();
        return !now.empty() && !replace ? "exists" : place(plan, inside, now, g->folders, n);
    });
}

bool catalog_action(Verb v) { return v == Verb::Fetch || v == Verb::Uninstall || v == Verb::Recheck; }
bool save_action(Verb v) { return v == Verb::Restore || v == Verb::Clear; }
Why obey(const Order& order, std::string* what) {
    if (order.verb == Verb::Keymap) {
        return with_mods(false, [&]() -> Why {
            if (!is_real_folder(VM_STATE) || !vm_write_keymap(VM_KEYMAP, order.id == 1)) return "write";
            std::lock_guard<std::mutex> hold(g->lock);
            g->board.pc_keymap = order.id == 1;
            return nullptr;
        });
    }
    if (catalog_action(order.verb)) {
        if (order.verb == Verb::Recheck) {
            stage_is("check");
            const Why why = g->catalog.check(order.id, &g->meter);
            if (why && !strncmp(why, "http_", 5)) *what = online::transfer_detail();
            std::lock_guard<std::mutex> hold(g->lock);
            const unsigned i = order.id - 1;
            ++g->manual_checks[i];
            g->latest.items[i].release = g->catalog.items[i].release;
            g->latest.items[i].error = g->catalog.items[i].error;
            g->board.catalog = g->catalog.json();
            return why;
        }
        const auto report = [](const char* s) { stage_is(s); };
        const online::Gate gate = [](const std::function<Why()>& commit) { return with_mods(false, commit); };
        const Why result = g->catalog.install(order.id, order.verb == Verb::Uninstall, g->folders, room(), &g->meter, report, gate);
        if (result && !strncmp(result, "http_", 5)) *what = online::transfer_detail();
        return result;
    }
    if (save_action(order.verb)) return with_mods(false, [&]() -> Why {
        int result = vm_replace_saves(order.verb == Verb::Restore);
        return result == -2 ? "no_backup" : result < 0 ? "save_failed" : nullptr;
    });
    look_at_mods();
    const Unit* const found = find(order.id);
    if (!found) return "gone";
    const Unit u = *found;
    const bool ours = u.home.empty();
    if (order.verb == Verb::Install) return !ours || !u.zip.empty() ? install(u, order.replace, what) : "gone";
    if (!ours) return "gone";
    if (order.verb == Verb::Delete) {
        const unsigned n = free_number(g->folders);
        return with_mods(false, [&] { return throw_away({u}, g->folders, n); });
    }
    if (order.verb == Verb::Reset) return with_mods(false, [&] { return set_aside(u, g->saves, g->aside); });
    if (u.kind == Kind::Archive || u.on == (order.verb == Verb::On)) return u.kind == Kind::Archive ? "gone" : nullptr;
    return with_mods(false, [&] { return switch_unit(u, g->folders); });
}

void work_on(const Order& order) {
    std::string what;
    g->meter.done = g->meter.total = 0;
    const Why why = obey(order, &what);
    if (order.verb != Verb::Recheck && order.verb != Verb::Keymap) {
        sweep(g->folders, g->stopping);
        look_at_mods();
        publish();
    }
    std::string name;
    { std::lock_guard<std::mutex> hold(g->lock); name = g->board.op.name; }
    say(std::string(verb_name(order.verb)) + " " + safe_folder(name) + ": " + (why ? why : "done") + (what.empty() ? "" : " " + safe_folder(what)));
    stage_is(why ? "failed" : "done", why, what, true);
    if (order.verb != Verb::Install || screen_watched() || g->stopping) return;
    g->hooks.notice((why ? name + " could not be installed." : name + " is installed.").c_str());
}

// Keep slow DNS, TLS and provider throttling off the UI and operation threads.
void* check_releases(void*) {
    online::Store cache;
    unsigned id = 1;
    auto next = Clock::now();
    while (!g->stopping) {
        std::this_thread::sleep_for(milliseconds(250));
        if (g->stopping || Clock::now() < next || !screen_watched()) continue;
        unsigned generation;
        {
            std::lock_guard<std::mutex> hold(g->lock);
            if (g->has_order) continue;
            generation = g->manual_checks[id-1];
        }
        try {
            if (Why why = cache.check(id, &g->checking_meter)) {
                if (g->stopping) break;
                say("Catalog check " + std::to_string(id) + " failed (" + why + ") " + online::transfer_detail());
            }
        } catch (const std::exception&) {
            say("Catalog check failed");
            cache.items[id-1].error = "release";
        }
        {
            std::lock_guard<std::mutex> hold(g->lock);
            // A slow automatic check must not overwrite a later manual retry.
            if (generation == g->manual_checks[id-1]) {
                auto& latest = g->latest.items[id-1];
                auto& checked = cache.items[id-1];
                if (checked.error.empty()) latest.release = std::move(checked.release);
                latest.error = checked.error;
                g->pending = true;
            }
        }
        if (++id > online::count) {
            id = 1;
            next = Clock::now() + std::chrono::minutes(15);
        }
    }
    return nullptr;
}

void run() {
    bool tidied = false;
    look_at_all();
    for (Clock::time_point next = Clock::now(); !g->stopping; std::this_thread::sleep_for(kTurn)) {
        char report[320];
        if (convert::progress.report(report, sizeof report)) say(report);
        if (!tidied && !busy()) {
            std::unique_lock<std::mutex> alone(g->quiet, std::try_to_lock);
            if (alone.owns_lock()) tidied = true, tidy(g->folders), alone.unlock(), sweep(g->folders, g->stopping), look_at_all();
        }
        Order order;
        bool has;
        { std::lock_guard<std::mutex> hold(g->lock); has = g->has_order, order = g->order; }
        if (has && order.verb == Verb::Look) {
            look_at_all();
            std::lock_guard<std::mutex> hold(g->lock);
            g->has_order = false;
        } else if (has && (tidied || order.verb == Verb::Recheck)) work_on(order);
        {
            std::lock_guard<std::mutex> hold(g->lock);
            if (g->pending && !g->has_order) {
                for (unsigned i = 0; i < online::count; ++i) {
                    g->catalog.items[i].release = g->latest.items[i].release;
                    g->catalog.items[i].error = g->latest.items[i].error;
                }
                g->pending = false;
                g->board.catalog = g->catalog.json();
                changed();
            }
        }
        if (Clock::now() < next || busy() || !screen_watched()) continue;
        next = Clock::now() + kLookEvery;
        const bool usb = drives_now() != g->drives_seen, mods = stamp_now() != g->stamp;
        if (usb) look_at_usb();
        if (mods || usb) look_at_mods();
        if (mods || usb) publish();
    }
}

bool read_text(const char* path, std::string* out) {
    constexpr size_t kMost = 1 << 20;
    const int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return false;
    struct Close { int fd; ~Close() { close(fd); } } closer{fd};
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < 0 ||
        static_cast<uint64_t>(st.st_size) > kMost) return false;
    out->resize(static_cast<size_t>(st.st_size));
    for (size_t off = 0; off < out->size();) {
        const ssize_t n = read(fd, out->data() + off, out->size() - off);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return false;
        off += static_cast<size_t>(n);
    }
    return true;
}
int note(const char* path) {
    std::vector<std::string> drives, used = {g->folders.mods};
    std::string home;
    for (int i = 0; i < g->drives; i++) if (drive_there(i, &home) && is_real_folder(home + "/" + base_of(g->folders.mods))) drives.push_back(home + "/" + base_of(g->folders.mods));
    const uint64_t now = stamp_of(mods_stamp(1), drives);
    struct stat cached;
    if (g->noted_count >= 0 && now == g->noted && !lstat(path, &cached) && S_ISREG(cached.st_mode))
        return g->noted_count;
    std::vector<Unit> on = units_in(g->folders.mods), usb;
    for (const std::string& d : drives) { used.push_back(d); for (Unit& u : units_in(d)) usb.push_back(std::move(u)); }
    mark_needs(&on, used), mark_needs(&usb, used);
    const std::string text = list_text(on, units_in(g->folders.off), usb);
    char tmp[512];
    const int n = snprintf(tmp, sizeof tmp, "%s.XXXXXX", path);
    if (n <= 0 || static_cast<size_t>(n) >= sizeof tmp || vm_commit(path, tmp, text.data(), text.size()))
        return -1;
    g->noted = now;
    return g->noted_count = static_cast<int>(std::count(text.begin(), text.end(), '\n'));
}
int grant_file(const char* path) {
    std::string wishes;
    if (!read_text(path, &wishes)) return 0;
    const int done = grant(wishes, g->folders, [](const std::string& key, bool on, Why why) {
        say(std::string(on ? "Enable " : "Disable ") + key + " from pause menu: " + (why ? why : "done"));
    });
    remove(path);
    return done;
}

void* run_safe(void*) {
    try { run(); } catch (const std::exception& e) { say(std::string("Worker stopped: ") + e.what()); }
    return nullptr;
}
bool start_worker() {
    pthread_attr_t attr;
    if (pthread_attr_init(&attr)) return false;
    pthread_attr_setstacksize(&attr, kStack);
    const bool good = !pthread_create(&g->worker, &attr, run_safe, nullptr);
    if (good && g->console) {
        g->checking = !pthread_create(&g->checker, &attr, check_releases, nullptr);
        if (!g->checking) {
            say("Catalog monitor unavailable. Use Check again in the catalog.");
            std::lock_guard<std::mutex> hold(g->lock);
            for (auto& item : g->latest.items) item.error = "http_init";
            g->pending = true;
        }
    }
    pthread_attr_destroy(&attr);
    return good;
}

Why accept(const Order& order) {
    if (order.verb == Verb::Stop) { g->meter.stop = true; return nullptr; }
    if (g->has_order) return order.verb == Verb::Look ? nullptr : "working";
    if (order.verb != Verb::Look) {
        const Row* const row = g->board.find(order.id);
        const bool catalog = catalog_action(order.verb);
        const bool mapping = order.verb == Verb::Keymap;
        if (mapping) {
            if (!g->console || !g->board.ready || order.id > 1) return "gone";
        } else if (catalog) {
            if (!g->console || !g->board.ready || !order.id || order.id > online::count) return "gone";
        } else if (save_action(order.verb) ? order.id != 0 || !g->board.ready : !row) return "gone";
        if (order.verb != Verb::Recheck && busy()) return "busy";
        const std::string name = mapping ? "PC key mapping" : catalog ? "catalog" : row ? row->unit.name : "saves";
        g->board.op = {g->board.op.number + 1, verb_name(order.verb), name, order.id, "run", "", ""};
    }
    g->meter.stop = false, g->meter.done = g->meter.total = 0;
    g->order = order, g->has_order = true;
    changed();
    return nullptr;
}
// Read only the fixed log, never a path from the browser.
std::string log_tail() {
    int fd = open(VM_LOG, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return "{\"why\":\"no_log\"}";
    struct Handle { int file; ~Handle() { close(file); } } handle{fd};
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode)) return "{\"why\":\"no_log\"}";
    const off_t pos = vm_log_start(fd, st.st_size, VM_LOG_WEB_LINES, VM_LOG_TRIM_BYTES);
    if (pos < 0) return "{\"why\":\"no_log\"}";
    std::string result(static_cast<size_t>(st.st_size - pos), '\0');
    if (!vm_log_read(fd, result.data(), result.size(), pos)) return "{\"why\":\"no_log\"}";
    if (!result.empty() && result.back()=='\n') result.pop_back();
    return "{\"log\":" + quoted(result) + "}";
}
#include "../../ref/catalog/docs.inc"

std::string documents(unsigned index) {
    static const unsigned char* const readmes[] = {readme1,readme2,readme3,readme4,readme5,readme6,readme7,readme8};
    std::string notes;
    {
        std::lock_guard<std::mutex> hold(g->lock);
        notes = g->latest.items[index].release.notes;
    }
    return "{\"readme\":" + quoted(reinterpret_cast<const char*>(readmes[index])) +
           ",\"notes\":" + quoted(notes) + "}";
}

void answer(void*, const char* text, size_t size, ScreenReply* reply) {
    std::string json;
    const char* const why_busy = busy();
    if (text && size == 6 && !memcmp(text,"logs 0",6)) json = log_tail();
    else if (text && size == 6 && !memcmp(text, "docs ", 5) && text[5] >= '1' && text[5] <= '8')
        json = documents(static_cast<unsigned>(text[5] - '1'));
    else {
        std::lock_guard<std::mutex> hold(g->lock);
        if (text) {
            Order order;
            const Why why = read_order(text, size, &order) ? accept(order) : "order";
            reply->status = why ? 409 : 200;
            json = "{\"why\":" + quoted(why ? why : "") + ",\"op\":" + std::to_string(g->board.op.number) + "}";
        } else json = g->board.json(why_busy, g->meter, g->changes);
    }
    reply->json = static_cast<char*>(malloc(json.size()));
    if (reply->json) memcpy(reply->json, json.data(), json.size()), reply->size = json.size();
}
unsigned long long changes(void*) {
    static thread_local uint64_t told = 0;
    static thread_local const char* was_busy = nullptr;
    const uint64_t done = g->meter.done;
    const char* const why = busy();
    if (done != told || why != was_busy) told = done, was_busy = why, changed();
    return g->changes;
}

}

int manage_start(const ManageHooks* hooks, const ManagePaths* paths) {
    if (g) return -1;
    const ManagePaths& p = paths ? *paths : kConsole;
    try {
        g.reset(new State);
        g->hooks = *hooks, g->folders = {p.mods, p.off}, g->usb = p.usb, g->drives = p.drives, g->saves = p.saves, g->aside = p.aside;
        if (!make_folders(p.mods) || !make_folders(p.off)) { g.reset(); return -1; }
        g->console = paths == nullptr;
        g->board.pc_keymap = g->console && vm_read_keymap(VM_KEYMAP);
        if (g->console && online::resources(p.mods, false)) say("Unable to prepare VISE resources");
        const ScreenApp app = {nullptr, answer, changes, hooks->say};
        if (screen_serve(&app)) { g.reset(); return -1; }
        if (start_worker()) return 0;
        screen_unserve();
    } catch (const std::exception& e) { hooks->say(e.what()); }
    g.reset();
    return -1;
}
int manage_show(void) { return screen_show(); }
int manage_pause(void) { return !g || g->quiet.try_lock(); }
void manage_resume(void) { if (g) g->quiet.unlock(); }
int manage_grant(const char* wishes) {
    try { return g ? grant_file(wishes) : 0; } catch (const std::exception& e) { return say(std::string("In-game request: ") + e.what()), 0; }
}
int manage_note(const char* list) {
    try { return g ? note(list) : -1; } catch (const std::exception& e) { return say(std::string("In-game list: ") + e.what()), -1; }
}
void manage_stop(void) {
    if (!g) return;
    g->stopping = true, g->meter.stop = true;
    g->checking_meter.stop = true;
    if (g->checking) pthread_join(g->checker, nullptr);
    pthread_join(g->worker, nullptr);
    screen_unserve();
    g.reset();
}
