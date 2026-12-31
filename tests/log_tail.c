#include "../payload/log_tail.h"
#include <assert.h>
#include <string.h>

static void check(int newline) {
    FILE* log = tmpfile();
    FILE* out = tmpfile();
    assert(log && out);
    const int fd = fileno(log);
    assert(vm_log_start(fd, 0, VM_LOG_WEB_LINES, VM_LOG_TRIM_BYTES) == 0);
    for (int i = 0; i < 2500; ++i)
        assert(fprintf(log, "%04d %0250d%s", i, i, i == 2499 && !newline ? "" : "\n") > 0);
    assert(!fflush(log));
    const off_t size = ftell(log);
    assert(size > VM_LOG_TRIM_BYTES);
    assert(vm_log_start(fd, size, VM_LOG_WEB_LINES, VM_LOG_TRIM_BYTES) == 2350 * 256);
    assert(vm_log_carry(fd, VM_LOG_TRIM_BYTES, out) && ftell(out) == 0);
    assert(vm_log_carry(fd, size, out));
    rewind(out);
    char line[300];
    for (int i = 1500; i < 2500; ++i) {
        assert(fgets(line, sizeof line, out));
        int index = -1;
        assert(sscanf(line, "%d", &index) == 1 && index == i);
        assert(strlen(line) == 256 && line[255] == '\n');
    }
    assert(!fgets(line, sizeof line, out));
    fclose(log);
    fclose(out);
}

int main(void) {
    check(0);
    check(1);
    return 0;
}
