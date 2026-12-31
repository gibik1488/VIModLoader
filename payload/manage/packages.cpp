#include "online.h"
#include "unzip.h"
#include "../../ref/catalog/picosha2.h"

#include <algorithm>
#include <cstring>
#include <set>
#include <sys/stat.h>
#include <unistd.h>

namespace manage::online {
namespace {
constexpr uint64_t MiB = 1024 * 1024;
Why download(const Asset& a, const std::string& path, Meter* meter) {
    Output out;
    if (Why w = out.open(path)) return w;
    uint64_t left = a.size;
    picosha2::hash256_one_by_one digest;
    Why why = get(a.url, meter, [&](const void* block, size_t n) -> Why {
        if (n > left) return "broken";
        if (Why w = out.write(block, n)) return w;
        if (!a.sha.empty()) {
            const auto* p = static_cast<const unsigned char*>(block);
            digest.process(p, p+n);
        }
        left -= n;
        meter->done += n;
        return nullptr;
    });
    if (why) return why;
    if (Why w = out.close()) return w;
    if (left) return "broken";
    if (!a.sha.empty()) {
        digest.finish();
        if ("sha256:" + picosha2::get_hash_hex_string(digest) != a.sha) return "digest";
    }
    return nullptr;
}

struct Rule { const char* from; const char* to; };
using Rules = std::vector<Rule>;
const Rules recipes[] = {
    {{"homestead.dll","homestead.dll"}, {"Homestead/","Homestead/"}},
    {{"mods/Kerosene.asi","Kerosene.asi"}, {"mods/Kerosene/","Kerosene/"}},
    {{"fight_club.dll","fight_club.dll"}, {"FightClub/","FightClub/"}},
    {{"mods/","SuperGTA/mods/"}, {"packages/","SuperGTA/packages/"}},
    {{"plugins/","VI-Emotes/plugins/"}, {"scripts/","VI-Emotes/scripts/"}},
    {{"asi/","GTAmari/asi/"}, {"scripts/","GTAmari/scripts/"}, {"vicemod.json","GTAmari/vicemod.json"}},
    {{"bin/plugins/","VICEHUSTLING/plugins/"}, {"bin/scripts/","VICEHUSTLING/scripts/"}}
};
using File = std::pair<const Zipped*, std::string>;
Why select(const Zip& zip, const Rules& rules, unsigned depth, std::vector<File>* files) {
    std::set<std::string> seen;
    std::vector<bool> have(rules.size(), false);
    std::string wrapper;
    for (const auto& file : zip.files) {
        if (file.folder) continue;
        const auto sep = file.name.find('/');
        if (depth && sep == std::string::npos) continue;
        const auto name = depth ? file.name.substr(sep+1) : file.name;
        if (name.empty()) continue;
        for (size_t i = 0; i < rules.size(); ++i) {
            const auto& rule = rules[i];
            const std::string key = rule.from;
            if (key.back() == '/' ? lower(name).find(lower(key)) != 0 : lower(name) != lower(key)) continue;
            if (depth) {
                if (wrapper.empty()) wrapper = file.name.substr(0, sep);
                if (wrapper != file.name.substr(0, sep)) return "unsafe";
            }
            const auto path = rule.to + name.substr(key.size());
            std::string safe;
            if (!clean_name(path, &safe) || safe != path || !seen.insert(lower(path)).second) return "unsafe";
            files->emplace_back(&file, path);
            have[i] = true;
        }
    }
    return std::find(have.begin(), have.end(), false) == have.end() ? nullptr : "layout";
}
Why inspect_zip(const std::string& path, Zip* zip) {
    if (Why w = zip_look(path, zip)) return w;
    return zip_check(zip);
}
Why unpack(unsigned id, const std::string& tmp, const std::string& dest, uint64_t free, Meter* meter) {
    Zip zip;
    if (Why w = inspect_zip(join(tmp, "download.zip"), &zip)) return w;
    if (id == 3) {
        const Zipped* inner = nullptr;
        for (const auto& f : zip.files) {
            const auto name = lower(base_of(f.name));
            if (name.size() >= 10 && name.substr(name.size()-10) == "-vodka.zip") {
                if (inner || f.folder || f.size > 256*MiB) return "layout";
                inner = &f;
            }
        }
        if (inner) {
            if (inner->size > free) return "room";
            free -= inner->size;
            meter->total = inner->size;
            const auto second = join(tmp, "fight.zip");
            if (Why w = zip_take(zip, *inner, second, meter)) return w;
            if (Why w = inspect_zip(second, &zip)) return w;
        }
    }
    std::vector<File> files;
    const auto& rules = recipes[id-1];
    if (Why w = select(zip, rules, 0, &files)) {
        if (!files.empty() || !strcmp(w, "unsafe")) return w;
        if (Why nested = select(zip, rules, 1, &files)) return nested;
    }
    uint64_t size = 0;
    for (const auto& file : files) {
        if (file.first->size > free-size) return "room";
        size += file.first->size;
        if (size > 8192*MiB) return "layout";
    }
    meter->done = 0;
    meter->total = size;
    for (const auto& file : files) {
        if (meter->stop) return "stopped";
        const std::string target = join(dest, file.second);
        if (!make_folders(folder_of(target))) return "write";
        if (Why why = zip_take(zip, *file.first, target, meter)) return why;
    }
    if (id == 6) {
        const auto mods = join(dest, "GTAmari/mods");
        if (!make_folders(mods)) return "write";
        return resources(mods, true);
    }
    return nullptr;
}
}
Why prepare(unsigned id, const Release& rel, const std::string& tmp, uint64_t room, Meter* meter, const Stage& stage) {
    const auto fresh = join(tmp, "new");
    if (!make_folders(fresh) || (id == 8 && !make_folders(join(fresh, "Real Vehicles Pack")))) return "write";
    if (rel.files.empty() || id == 0 || id > count) return "release";
    if (room < rel.size + 1024*MiB) return "room";
    meter->done = 0;
    meter->total = rel.size;
    stage("download");
    for (auto file : rel.files) {
        if (id == 1 && file.sha.empty()) {
            std::string sums;
            if (Why w = get(rel.checksums, meter, [&](const void* block, size_t n) -> Why {
                if (sums.size() + n > 32768) return "digest";
                sums.append(static_cast<const char*>(block), n);
                return nullptr;
            })) return w;
            for (size_t pos = 0; pos < sums.size();) {
                const auto end = sums.find_first_of("\r\n", pos);
                const auto line = sums.substr(pos, end - pos);
                if (line.size() > 66 && (line.substr(64) == "  " + file.name || line.substr(64) == " *" + file.name)) {
                    if (!file.sha.empty()) return "digest";
                    file.sha = "sha256:" + lower(line.substr(0, 64));
                }
                if (end == std::string::npos) break;
                pos = end + 1;
            }
        }
        if (file.sha.empty()) return "digest";
        const auto to = id == 8 ? join(fresh, "Real Vehicles Pack/" + file.name) : join(tmp, "download.zip");
        if (Why w = download(file, to, meter)) return w;
    }
    if (id == 8) return nullptr;
    meter->done = 0;
    meter->total = 0;
    stage("extract");
    return unpack(id, tmp, fresh, room-rel.size-1024*MiB, meter);
}
}
