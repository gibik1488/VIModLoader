#pragma once
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static inline int vm_sync(int fd) {
    int rc;
    do rc = fsync(fd); while (rc < 0 && errno == EINTR);
    return rc;
}

// The temporary file is in the destination directory. Never replace the
// last good copy on a short write, failed flush or failed close.
static inline int vm_commit(const char* path, char* tmp, const void* data, size_t size) {
    const int fd = mkstemp(tmp);
    if (fd < 0) return -1;
    FILE* out = fdopen(fd, "wb");
    int error = 0;
    if (!out) {
        error = errno;
        close(fd);
    } else {
        errno = 0;
        if ((size && fwrite(data, 1, size, out) != size) || fflush(out) || vm_sync(fd))
            error = errno ? errno : EIO;
        if (fclose(out) && !error) error = errno ? errno : EIO;
    }
    if (!error && rename(tmp, path) == 0) return 0;
    if (!error) error = errno;
    unlink(tmp);
    errno = error;
    return -1;
}

static inline int vm_sync_directory(const char* dir) {
    const int fd = open(dir, O_RDONLY | O_DIRECTORY | O_NOFOLLOW);
    if (fd < 0) return -1;
    const int rc = vm_sync(fd);
    const int error = errno;
    close(fd);
    errno = error;
    return rc;
}
