// Exercise the pause menu's text format without touching a real mod directory.
#include "../payload/manage/ingame.h"
#include "../payload/modpaths.h"
#include <cassert>

namespace manage {
static int switches, rejected;
static Unit plugin(const std::string& base, const char* file) {
    Unit u;
    u.folder = base;
    u.kind = Kind::Code;
    u.pieces = {file};
    u.name = "Demo";
    u.modules = {file};
    u.version = "1.0";
    return u;
}

std::vector<Unit> units_in(const std::string& root) {
    if (root == VM_HOME) return {plugin(root, "first.asi")};
    assert(root == VM_DISABLED);
    Unit nested = plugin(root, "second.dll");
    nested.inner = "mods";
    return {nested};
}

Why switch_unit(const Unit& unit, const Folders& f) {
    assert(f.mods == VM_HOME && f.off == VM_DISABLED);
    assert(unit.folder == (unit.on ? f.mods : f.off));
    ++switches;
    return nullptr;
}

static void result(const std::string& key, bool on, Why why) {
    if (why) {
        assert(key == "absent.asi" && std::string(why) == "gone");
        ++rejected;
    } else assert(key == (on ? "mods/second.dll" : "first.asi"));
}
}

int main() {
    using namespace manage;
    const Folders dirs{VM_HOME, VM_DISABLED};
    assert(dirs.off == dirs.mods + "/.vimodloader/apagados");
    assert(std::string(VM_LIST) == dirs.mods + "/.vimodloader/lista.txt");
    auto installed = units_in(dirs.mods);
    Unit archive = plugin(dirs.mods, "skip.zip");
    archive.kind = Kind::Archive;
    installed.push_back(archive);
    assert(list_text(installed, units_in(dirs.off), {}) ==
           "on\tfirst.asi\tDemo\t1.0\t\tfirst.asi\n"
           "off\tmods/second.dll\tDemo\t1.0\t\tsecond.dll\n");
    assert(grant("on\tfirst.asi\noff\tmods/second.dll\n", dirs, result) == 0);
    assert(grant("off\tfirst.asi\non\tmods/second.dll\non\tabsent.asi\n", dirs, result) == 2);
    assert(switches == 2 && rejected == 1);
}
