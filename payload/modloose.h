#pragma once
#include "modpaths.h"
#include "../port/rt/loose_list.h"

#ifndef LOOSE_FILE
#define LOOSE_FILE VM_LOOSE
#define LOOSE_EXTRA VM_REQUESTS
#define LOOSE_ROOT VM_HOME "/"
#endif

struct LooseHead { uint32_t magic, flags, system, graphics; };

static int loose_head(const char* path, uint64_t size, struct LooseHead* h) {
    const int fd = size > sizeof *h ? open(path, O_RDONLY) : -1;
    const int whole = fd >= 0 && read(fd, h, sizeof *h) == (ssize_t)sizeof *h;
    if (fd >= 0) close(fd);
    return whole && !memcmp(&h->magic, "RSC8", 4) && size == sizeof *h + (uint64_t)(h->system & 0x7ffffff0u) + (h->graphics & ~0xfu);
}
static const char* loose_base(const char* path) { const char* const at = strrchr(path, '/'); return at ? at + 1 : path; }
