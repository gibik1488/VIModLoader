// Link with port/rt/vfs.cpp. No actual disk or game is used.
#include "../port/rt/keymap_record.h"
#include "../port/rt/vfs.h"
#include "../port/rt/vfs_disk.h"
#include <cassert>
#include <cstring>

namespace vp {
int disk_find(const char*) { return -1; }
VpDiskFile* disk_at(int) { return nullptr; }
int64_t disk_read(int, uint64_t, void*, size_t) { return -1; }
}

int main() {
    using namespace vp;
    unsigned char plain[] = {4,0,0,0, 3,0,0,0, 't','e','s','t', 'a','b','c'};
    unsigned char pack[sizeof vp_keymap_record + sizeof plain];
    std::memcpy(pack, vp_keymap_record, sizeof vp_keymap_record);
    std::memcpy(pack + sizeof vp_keymap_record, plain, sizeof plain);
    vfs_mount(plain, sizeof plain);
    assert(!vfs_pc_keymap());
    vfs_mount(pack, sizeof pack);
    assert(vfs_pc_keymap());
    assert(!vfs_table()[1].name[0]);
    const auto* file = vfs_find("test");
    assert(file && file->size == 3 && !std::memcmp(file->data, "abc", 3));
    vfs_mount(pack, sizeof vp_keymap_record - 1);
    assert(!vfs_pc_keymap());
    vfs_mount(plain, sizeof plain);
    assert(!vfs_pc_keymap());
}
