#pragma once
#include "install.h"
#include <functional>
#include <array>

namespace manage::online {
using Stage = std::function<void(const char*)>;
using Gate = std::function<Why(const std::function<Why()>&)>;
using Sink = std::function<Why(const void*, size_t)>;
const char* transfer_detail();
Why get(const std::string& url, Meter* meter, const Sink& sink);
Why resources(const std::string& root, bool lua_only);
constexpr unsigned count = 8;
struct Asset { std::string name, url, sha; uint64_t size; };
struct Release {
    std::string version, date, notes, checksums;
    std::vector<Asset> files;
    uint64_t size = 0;
};
Why prepare(unsigned id, const Release& rel, const std::string& tmp, uint64_t room, Meter* meter, const Stage& stage);
struct Item {
    Release release;
    std::string version, error;
    bool installed = false, off = false, conflict = false;
};
struct Store {
    std::array<Item, count> items;
    std::string json() const;
    void scan(const Folders& f, const std::vector<Unit>& mods);
    Why check(unsigned id, Meter* meter);
    Why install(unsigned id, bool remove, const Folders& f, uint64_t room, Meter* meter, const Stage& stage, const Gate& gate);
};
}
