#include "online.h"
#include "board.h"
#include "../../ref/catalog/yyjson.h"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace manage::online {
namespace {
using Paths = std::vector<std::string>;
const Paths roots[] = {
    {"homestead.dll", "Homestead"}, {"Kerosene.asi", "Kerosene"}, {"fight_club.dll", "FightClub"},
    {"SuperGTA"}, {"VI-Emotes"}, {"GTAmari"}, {"VICEHUSTLING"}, {"Real Vehicles Pack"}
};
std::string state(const Folders& f) { return join(f.mods, ".vimodloader"); }
std::string registry(const Folders& f) { return join(state(f), "catalog_installed.json"); }
std::string identity(const std::string& path, bool folder) {
    struct stat s;
    if (lstat(path.c_str(), &s) || (folder ? !S_ISDIR(s.st_mode) : !S_ISREG(s.st_mode))) return {};
    return std::to_string(s.st_dev) + "-" + std::to_string(s.st_ino);
}
struct Found {
    std::string fingerprint;
    Paths pieces;
    bool conflict = false, off = false;
};
Found locate(const Folders& f, unsigned id) {
    Found result;
    for (const auto& home : {f.mods, f.off}) {
        Paths pieces;
        std::string stamp;
        const auto files = names_in(home);
        for (const auto& want : roots[id-1]) {
            for (const auto& file : files) {
                if (lower(file) != lower(want)) continue;
                auto st = identity(join(home, file), want.find('.') == std::string::npos);
                if (st.empty()) result.conflict = true;
                stamp += "/" + st;
                pieces.push_back(file);
            }
        }
        if (pieces.empty()) continue;
        if (!result.pieces.empty() || pieces.size() != roots[id-1].size()) result.conflict = true;
        result.pieces = pieces;
        result.off = home == f.off;
        result.fingerprint = stamp;
    }
    return result;
}
using Doc = std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)>;
Doc load(const Folders& f) {
    Doc doc(nullptr, yyjson_doc_free);
    int fd = open(registry(f).c_str(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return doc;
    char raw[16384];
    const auto n = read(fd, raw, sizeof raw);
    close(fd);
    if (n > 0 && size_t(n) < sizeof raw) doc.reset(yyjson_read(raw, size_t(n), 0));
    return doc;
}
std::string field(yyjson_val* v, const char* key) {
    const char* s = yyjson_get_str(yyjson_obj_get(v, key));
    return s ? s : "";
}
std::string manifest(const Store& store, const Folders& f) {
    std::string text = "{";
    for (unsigned i = 0; i < count; ++i) {
        const auto& item = store.items[i];
        if (!item.installed || item.conflict) continue;
        if (text.size() > 1) text += ",";
        text += "\n  \"" + std::to_string(i+1) + "\":{\"version\":" + quoted(item.version) +
            ",\"identity\":" + quoted(locate(f, i+1).fingerprint) + "}";
    }
    return text + "\n}\n";
}
Why persist(const Store& store, const Folders& f, const std::string& tmp) {
    const auto json = manifest(store, f);
    Output out;
    if (auto w = out.open(tmp)) return w;
    if (auto w = out.write(json.data(), json.size())) return w;
    if (auto w = out.close()) return w;
    return rename(tmp.c_str(), registry(f).c_str()) ? "write" : nullptr;
}
struct Workspace {
    std::string path;
    bool keep = false;
    ~Workspace() {
        if (path.empty()) return;
        const std::atomic<bool> never{false};
        unlink(join(path, "download.zip").c_str());
        unlink(join(path, "fight.zip").c_str());
        if (!keep) remove_all(path, never);
    }
};
}
void Store::scan(const Folders& f, const std::vector<Unit>& mods) {
    const auto doc = load(f);
    auto* root = doc ? yyjson_doc_get_root(doc.get()) : nullptr;
    for (unsigned i = 0; i < count; ++i) {
        auto& item = items[i];
        const auto current = locate(f, i+1);
        item.conflict = current.conflict;
        item.installed = !current.pieces.empty() && !current.conflict;
        item.off = current.off;
        item.version.clear();
        if (!item.installed) continue;
        auto* entry = yyjson_obj_get(root, std::to_string(i+1).c_str());
        if (field(entry, "identity") == current.fingerprint) item.version = field(entry, "version");
        if (!item.version.empty()) continue;
        for (const auto& mod : mods) {
            if (mod.inner.empty() && !mod.pieces.empty() && lower(mod.pieces.front()) == lower(current.pieces.front()))
                item.version = mod.version;
        }
    }
    // A mod may also have been removed from Settings, or moved manually.
    if (root && yyjson_is_obj(root)) {
        bool stale = false;
        for (unsigned i = 0; i < count; ++i)
            if (!items[i].installed && yyjson_obj_get(root, std::to_string(i+1).c_str())) stale = true;
        if (stale) {
            auto tmp = registry(f) + ".refresh";
            if (!is_there(tmp)) persist(*this, f, tmp);
        }
    }
}
Why Store::install(unsigned id, bool remove, const Folders& f, uint64_t room, Meter* meter,
                   const Stage& stage, const Gate& gate) {
    if (!id || id > count) return "gone";
    auto& item = items[id-1];
    const auto before = locate(f, id);
    if (before.conflict || item.installed != !before.pieces.empty()) return "conflict";
    if (remove && !item.installed) return "gone";
    if (!is_real_folder(state(f)) || !is_real_folder(f.off) || !is_real_folder(f.mods)) return "unsafe";
    const auto parent = join(state(f), "tmp");
    if (!make_folders(parent) || !is_real_folder(parent)) return "write";
    auto pattern = join(parent, "catalog-XXXXXX");
    if (!mkdtemp(&pattern[0])) return "write";
    Workspace work{pattern};
    const auto old = join(work.path, "old"), fresh = join(work.path, "new");
    if (!make_folders(old)) return "write";
    if (!remove) {
        if (!item.error.empty()) return "remote";
        if (Why w = prepare(id, item.release, work.path, room, meter, stage)) return w;
    }
    stage("commit");
    return gate([&]() -> Why {
        const auto now = locate(f, id);
        if (now.conflict || now.off != before.off || now.fingerprint != before.fingerprint) return "changed";
        if (meter->stop) return "stopped";
        const std::string& home = now.off ? f.off : f.mods;
        const auto& names = roots[id-1];
        const auto saved = item;
        size_t moved = 0, placed = 0;
        Why w = nullptr;
        for (const auto& name : now.pieces) {
            if ((w = move_to(join(home,name), join(old,name)))) break;
            ++moved;
        }
        // Place resource folders before their corresponding library.
        if (!w && !remove) for (auto it = names.rbegin(); it != names.rend(); ++it) {
            if ((w = move_to(join(fresh,*it), join(home,*it)))) break;
            ++placed;
        }
        if (!w) {
            item.installed = !remove;
            item.version = remove ? "" : item.release.version;
            w = persist(*this, f, join(work.path,"installed.json"));
        }
        if (w) {
            item = saved;
            while (placed) {
                const auto& name = names[names.size()-placed--];
                if (move_to(join(home,name), join(fresh,name))) work.keep = true;
            }
            while (moved) {
                const auto& name = now.pieces[--moved];
                if (move_to(join(old,name), join(home,name))) work.keep = true;
            }
        }
        return work.keep ? "recovery" : w;
    });
}
}
