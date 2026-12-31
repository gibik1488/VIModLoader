#include "ingame.h"

#include <string.h>

#include <algorithm>

namespace manage {
namespace {

std::string key_of(const Unit& u) { return u.inner.empty() ? u.pieces[0] : u.inner + "/" + u.pieces[0]; }
bool plain(const std::string& s) { return s.find_first_of("\t\r\n") == std::string::npos; }
std::string shown(std::string s) {
    for (char& c : s) if (static_cast<unsigned char>(c) < ' ') c = ' ';
    return s;
}

std::string problem(const Unit& u) {
    if (!u.why) return "";
    const auto is = [&](const char* w) { return !strcmp(u.why, w); };
    if (is("needs")) return "Missing: " + u.what;
    if (is("bits")) return u.what + " is not a 64-bit Windows mod";
    if (is("parts")) return "Incomplete: the file with the models is missing";
    if (is("zip_inside")) return u.what + " still has to be extracted";
    if (is("inside")) return "It is in the wrong folder";
    if (is("nothing")) return "Nothing VIModLoader can use";
    return "A file can't be read";
}

void add(const std::vector<Unit>& units, const char* state, std::string* out) {
    for (const Unit& u : units) {
        const std::string key = key_of(u);
        if (u.kind == Kind::Archive || !plain(key)) continue;
        std::string modules;
        for (const std::string& m : u.modules) if (plain(m) && m.find(',') == std::string::npos) modules += (modules.empty() ? "" : ",") + m;
        *out += std::string(state) + "\t" + key + "\t" + shown(u.name.empty() ? "Loose models" : u.name) + "\t" + shown(u.version) + "\t" + shown(problem(u)) + "\t" + modules + "\n";
    }
}

}

std::string list_text(const std::vector<Unit>& on, const std::vector<Unit>& off, const std::vector<Unit>& usb) {
    std::string out;
    add(on, "on", &out), add(off, "off", &out), add(usb, "usb", &out);
    return out;
}

int grant(const std::string& wishes, const Folders& f, void (*told)(const std::string& key, bool on, Why why)) {
    std::vector<Unit> all = units_in(f.mods);
    for (Unit& u : all) u.on = true;
    for (Unit& u : units_in(f.off)) all.push_back(std::move(u));
    int done = 0;
    for (size_t at = 0, end; at < wishes.size(); at = end + 1) {
        end = std::min(wishes.find('\n', at), wishes.size());
        const std::string line = wishes.substr(at, end - at);
        const bool on = !line.compare(0, 3, "on\t");
        if (!on && line.compare(0, 4, "off\t")) continue;
        const std::string key = line.substr(on ? 3 : 4);
        const Unit *found = nullptr, *already = nullptr;
        for (const Unit& u : all) if (u.kind != Kind::Archive && key_of(u) == key) (u.on == on ? already : found) = &u;
        if (already && (on || !found)) continue;
        const Why why = found ? switch_unit(*found, f) : "gone";
        told(key, on, why), done += !why;
    }
    return done;
}

}
