#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/stat.h>
#include <unistd.h>

#define VM_LOG_TRIM_BYTES (512u * 1024u)
#define VM_LOG_KEEP_LINES 1000u
#define VM_LOG_WEB_LINES 150u

static inline int vm_log_read(int fd, void* dest, size_t count, off_t pos) {
    char* out = (char*)dest;
    while (count) {
        ssize_t n = pread(fd, out, count, pos);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) return 0;
        count -= (size_t)n;
        pos += n;
        out += n;
    }
    return 1;
}

// A final newline terminates the last line. It is not another empty line.
// The byte cap bounds the cost of a damaged log containing no newlines.
static inline off_t vm_log_start(int fd, off_t end, unsigned lines, off_t cap) {
    char block[8192];
    const off_t floor = end > cap ? end - cap : 0;
    for (off_t pos = end; pos > floor;) {
        size_t n = pos - floor < (off_t)sizeof block ? (size_t)(pos - floor) : sizeof block;
        pos -= (off_t)n;
        if (!vm_log_read(fd, block, n, pos)) return -1;
        while (n) {
            --n;
            const off_t next = pos + (off_t)n + 1;
            if (block[n] == '\n' && next != end && --lines == 0) return next;
        }
    }
    return floor;
}

static inline int vm_log_carry(int fd, off_t size, FILE* out) {
    if (size <= VM_LOG_TRIM_BYTES) return 1;
    // Keep room for the current session even if a single line is enormous.
    off_t pos = vm_log_start(fd, size, VM_LOG_KEEP_LINES, 2 * 1024 * 1024);
    if (pos < 0) return 0;
    char block[8192];
    while (pos < size) {
        size_t n = size - pos < (off_t)sizeof block ? (size_t)(size - pos) : sizeof block;
        if (!vm_log_read(fd, block, n, pos) || fwrite(block, 1, n, out) != n) return 0;
        pos += (off_t)n;
        if (pos == size && block[n - 1] != '\n' && fputc('\n', out) == EOF) return 0;
    }
    return fflush(out) == 0;
}
