// Test only inside a fresh, private temporary directory.
#include "../payload/keymap_setting.h"
#include <assert.h>

int main(void) {
    char dir[] = "/tmp/vim-keymap-XXXXXX";
    assert(mkdtemp(dir) && chdir(dir) == 0);
    const char* path = "pc-key-mapping";
    assert(!vm_read_keymap(path));
    assert(vm_write_keymap(path, 1) && vm_read_keymap(path));
    assert(vm_write_keymap(path, 0) && !vm_read_keymap(path));
    assert(vm_write_keymap(path, 1) && vm_read_keymap(path));
    int fd = open(path, O_APPEND | O_WRONLY);
    assert(fd >= 0 && write(fd, "1", 1) == 1 && close(fd) == 0);
    assert(!vm_read_keymap(path));
    assert(vm_write_keymap(path, 1));
    assert(symlink(path, "link") == 0 && !vm_read_keymap("link"));
    assert(vm_write_keymap("link", 0) && vm_read_keymap(path));
    assert(!vm_write_keymap("missing/file", 1));
    char tmp[] = ".save-XXXXXX";
    assert(!vm_commit("progress.dat", tmp, "saved", 5));
    assert(!vm_sync_directory("."));
    // A failed replacement must leave the previous progress intact.
    char fail[] = "missing/.save-XXXXXX";
    assert(vm_commit("progress.dat", fail, "new", 3) < 0);
    char saved[5];
    fd = open("progress.dat", O_RDONLY);
    assert(fd >= 0 && read(fd, saved, 5) == 5 && close(fd) == 0);
    assert(saved[0] == 's' && saved[4] == 'd' && !unlink("progress.dat"));
    assert(unlink("link") == 0 && unlink(path) == 0);
    assert(chdir("/") == 0 && rmdir(dir) == 0);
}
