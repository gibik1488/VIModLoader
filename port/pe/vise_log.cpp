#include "vise_log.h"

#include <stdlib.h>
#include <string.h>

#include "vfs.h"

namespace vp {
namespace pe {
namespace {

constexpr char kFile[] = "vise.log";
constexpr size_t kMost = 512u << 10, kWaitingMost = 256u << 10;
constexpr int kReadFrames = 12, kEmptyFrames = 3;

struct Text { char* data; size_t size, room; };
Text g_waiting;
size_t g_written, g_lost;
int g_quiet;
bool g_on;

bool add(const char* from, size_t n) {
    Text& t = g_waiting;
    if (t.size + n > t.room) {
        const size_t room = (t.size + n) * 2 + 1024;
        char* const more = static_cast<char*>(malloc(room));
        if (!more) return false;
        if (t.size) memcpy(more, t.data, t.size);
        free(t.data);
        t.data = more, t.room = room;
    }
    memcpy(t.data + t.size, from, n);
    return t.size += n, true;
}

void write_waiting() {
    if (!g_waiting.size) return;
    if (vfs_write_at(kFile, g_written, g_waiting.data, g_waiting.size)) g_written += g_waiting.size;
    else g_lost++;
    g_waiting.size = 0;
}

}

void vise_log_start() {
    vfs_forget_file(kFile);
    g_written = 0;
    g_on = vfs_write(kFile, "", 0);
    vise_log_frame();
}

void vise_log_line(const char* level, const char* text, size_t size) {
    if (g_waiting.size + size > kWaitingMost) return void(g_lost++);
    const size_t before = g_waiting.size;
    if (!(add("[", 1) && add(level, strlen(level)) && add("] ", 2) && add(text, size) && add("\n", 1))) g_waiting.size = before, g_lost++;
}

void vise_log_frame() {
    if (!g_on) return;
    if (g_quiet > 0) {
        if (--g_quiet == kEmptyFrames) vfs_write(kFile, "", 0), g_written = 0;
        return;
    }
    write_waiting();
    if (g_written > kMost) g_quiet = kReadFrames + kEmptyFrames;
}

}
}
