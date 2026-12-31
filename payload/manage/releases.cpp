#include "online.h"
#include "board.h"
#include "../../ref/catalog/yyjson.h"
#include <memory>

namespace manage::online {
namespace {
constexpr const char* repos[] = {
    "seven/homestead", "ACDevkit/Kerosene", "eyedeuh/Fight-Club-VI", "iDannyMZ/SuperGTA",
    "skicarver522/VI-Emotes", "StackOwOFlow/GTAmari", "Sylvester404/VICEHUSTLING", "Politohh/gta6-real-vehicles-pack"
};
std::string value(yyjson_val* obj, const char* key) {
    auto* v = yyjson_obj_get(obj, key);
    return yyjson_is_str(v) ? std::string(yyjson_get_str(v), yyjson_get_len(v)) : "";
}
bool ends(const std::string& s, const std::string& suffix) {
    return s.size() >= suffix.size() && !s.compare(s.size() - suffix.size(), suffix.size(), suffix);
}
bool wanted(unsigned id, std::string name, const std::string& version) {
    name = lower(name);
    switch (id) {
        case 1: return name == "homestead-" + lower(version) + ".zip";
        case 2: return ends(name,"victory-darner.zip");
        case 3: return name.find("fight") == 0 && ends(name,".zip") && name.find("larp") == std::string::npos;
        case 4: return ends(name,"without-vise.zip");
        case 5: return name.find("vi-emotes") == 0 && ends(name,".zip") && name.find("hotfix") == std::string::npos;
        case 6: return name.find("gtamari") == 0 && ends(name,".zip");
        case 7: return name.find("vicehustling") == 0 && ends(name,".zip") && name.find("source") == std::string::npos;
        case 8: return name == "levels.o6tail.part1" || name == "levels.o6tail.part2" || name == "pack-extras.zip";
    }
    return false;
}
Why parse(unsigned id, const std::string& raw, Release* out) {
    std::unique_ptr<yyjson_doc, decltype(&yyjson_doc_free)> doc(yyjson_read(raw.data(),raw.size(),0), yyjson_doc_free);
    if (!doc) return "release";
    auto* root = yyjson_doc_get_root(doc.get());
    if (yyjson_get_bool(yyjson_obj_get(root, "draft"))) return "release";
    out->date = value(root, "published_at").substr(0,10);
    out->notes = value(root, "body");
    auto tag = value(root, "tag_name");
    if (tag.empty() || tag.size() > 96 ||
        tag.find_first_not_of("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ.+_-") != std::string::npos) return "release";
    out->version = tag[0] == 'v' || tag[0] == 'V' ? tag.substr(1) : tag;
    if (out->version.empty()) return "release";
    const std::string prefix = std::string(id == 1 ? "https://git.gtahub.st/" : "https://github.com/") +
        repos[id-1] + "/releases/download/" + tag + "/";
    auto* assets = yyjson_obj_get(root, "assets");
    size_t i, n;
    yyjson_val* a;
    yyjson_arr_foreach(assets,i,n,a) {
        Asset file{value(a, "name"), value(a, "browser_download_url"), value(a, "digest"),
                   yyjson_get_uint(yyjson_obj_get(a, "size"))};
        if (id == 1 && file.name == "SHA256SUMS.txt" && file.url == prefix + file.name)
            out->checksums = file.url;
        if (!wanted(id, file.name, out->version)) continue;
        if (file.name.find_first_of("/\\") != std::string::npos || file.url.find(prefix) ||
            !file.size || file.size > (uint64_t{2} << 30)) return "release";
        if (!file.sha.empty() && (file.sha.size() != 71 || file.sha.find("sha256:"))) return "release";
        if (id > 1 && file.sha.empty()) return "release";
        if (id == 8) file.name = lower(file.name);
        for (const auto& old : out->files) if (lower(old.name) == lower(file.name)) return "release";
        out->size += file.size;
        out->files.push_back(std::move(file));
    }
    if (out->files.size() != (id == 8 ? 3u : 1u)) return "release";
    if (id == 1 && out->files.front().sha.empty() && out->checksums.empty()) return "digest";
    return nullptr;
}
}
Why Store::check(unsigned id, Meter* meter) {
    if (!id || id > count) return "gone";
    auto& item = items[id-1];
    const std::string url = std::string(id == 1 ? "https://git.gtahub.st/api/v1/repos/" : "https://api.github.com/repos/") +
        repos[id-1] + "/releases/latest";
    std::string text;
    Why why = get(url, meter, [&](const void* block, size_t n) -> Why {
        if (text.size() + n > 1024*1024) return "release";
        text.append(static_cast<const char*>(block), n);
        return nullptr;
    });
    Release fresh;
    if (!why) why = parse(id, text, &fresh);
    if (!why) item.release = std::move(fresh);
    item.error = why ? why : "";
    return why;
}
std::string Store::json() const {
    std::string out = "[";
    unsigned id = 0;
    for (const auto& item : items) {
        if (id) out += ",";
        out += "{\"id\":" + std::to_string(++id) + ",\"version\":" + quoted(item.release.version) +
            ",\"date\":" + quoted(item.release.date) + ",\"size\":" + std::to_string(item.release.size) + ",\"installed\":" + (item.installed ? "true" : "false") +
            ",\"local\":" + quoted(item.version) + ",\"why\":" + quoted(item.conflict ? "conflict" : item.error) + "}";
    }
    return out + "]";
}
}
