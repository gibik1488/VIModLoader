#pragma once
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include "durable_file.h"

// Default to OFF for a missing, invalid, unreadable or non-regular file.
// Only the manager and mod preparation read this file, never input polling.
static inline int vm_read_keymap(const char* path) {
    int fd = open(path, O_RDONLY | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return 0;
    struct stat st;
    char value = 0;
    int enabled = !fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == 1 &&
                  read(fd, &value, 1) == 1 && value == '1';
    close(fd);
    return enabled;
}

static inline int vm_write_keymap(const char* path, int enabled) {
    char tmp[256];
    int n = snprintf(tmp, sizeof tmp, "%s.XXXXXX", path);
    if (n <= 0 || (size_t)n >= sizeof tmp) return 0;
    return vm_commit(path, tmp, enabled ? "1" : "0", 1) == 0;
}
