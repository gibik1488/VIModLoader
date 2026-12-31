#pragma once
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef SAY_PATH
#include "log_tail.h"
#define SAY_MAX (4l << 20)
#define SAY_KEPT 5
static FILE* g_say;

static void say_name(char* out, size_t room, int back) {
    if (!back) snprintf(out, room, "%s", SAY_PATH);
    else if (back == 1) snprintf(out, room, "%s.anterior.log", SAY_PATH);
    else snprintf(out, room, "%s.anterior%d.log", SAY_PATH, back);
}
static void say_open(void) {
    char from[256], to[256];
    for (int i = SAY_KEPT; i > 0; i--) {
        say_name(from, sizeof from, i - 1);
        say_name(to, sizeof to, i);
        if (rename(from, to) && errno != ENOENT) {
            fprintf(stderr, "Log rotation failed: %s\n", strerror(errno));
            return;
        }
    }
    const int fd = open(SAY_PATH, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW, 0644);
    if (fd < 0) return;
    g_say = fdopen(fd, "w");
    if (!g_say) { close(fd); return; }
    setvbuf(g_say, 0, _IOLBF, 0);
    // Keep the full previous session in .anterior.log. Only large logs
    // contribute a bounded tail to the newly opened log.
    const int previous = open(to, O_RDONLY | O_NONBLOCK | O_NOFOLLOW);
    if (previous >= 0) {
        struct stat st;
        if (!fstat(previous, &st) && S_ISREG(st.st_mode) && !vm_log_carry(previous, st.st_size, g_say))
            fprintf(stderr, "Could not retain the previous log tail\n");
        close(previous);
    }
}
static void say_keep(void) { if (g_say) fflush(g_say), fsync(fileno(g_say)); }
static void say_raw(const char* text, size_t n) {
    fwrite(text, 1, n, stdout);
    if (g_say && ftell(g_say) < SAY_MAX) fwrite(text, 1, n, g_say);
}
__attribute__((format(printf, 1, 2))) static int say(const char* format, ...) {
    char text[1024];
    va_list args;
    va_start(args, format);
    const int n = vsnprintf(text, sizeof text, format, args);
    va_end(args);
    say_raw(text, strlen(text));
    say_keep();
    return n;
}

struct Notice { char unknown[45], text[3075]; };
int sceKernelSendNotificationRequest(int, struct Notice*, size_t, int);
__attribute__((unused, format(printf, 1, 2))) static void notice(const char* format, ...) {
    struct Notice n;
    va_list args;
    memset(&n, 0, sizeof n);
    va_start(args, format);
    vsnprintf(n.text, sizeof n.text, format, args);
    va_end(args);
    say("aviso: %s\n", n.text);
    sceKernelSendNotificationRequest(0, &n, sizeof n, 0);
}
#define printf say
#else
static void say_keep(void) {}
static void say_raw(const char* text, size_t n) { fwrite(text, 1, n, stdout); }
#endif
