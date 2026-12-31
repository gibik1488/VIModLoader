#pragma once
#include <stddef.h>
#include <stdint.h>

#include "diskindex.h"

namespace vp {

bool disk_mount(void* index, size_t size);
int disk_find(const char* path);
VpDiskFile* disk_at(int file);
const char* disk_name(int file);
int disk_count();
void disk_under(const char* folder, int* first, int* end);

VpRead* disk_reads();
int64_t disk_read(int file, uint64_t at, void* out, size_t n);
int disk_ask(int file, uint64_t at, uint32_t n, const void* note = nullptr, size_t note_size = 0);
int disk_look(int ticket, const void** out);
void disk_drop(int ticket);
int disk_wait(int ticket, const void** out);
void disk_set_pause(bool (*pause)());
void disk_reset();

}
