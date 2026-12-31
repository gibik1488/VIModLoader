#pragma once
#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>

#include "modpaths.h"

// Parents first. Reject an existing file or link instead of using a second
// storage location or opening a log before the storage tree is ready.
static int vm_prepare_storage(void) {
    static const char* const dirs[] = {VM_HOME, VM_STATE, VM_SAVES, VM_SAVES_OLD, VM_DISABLED, VM_CONVERTED};
    for (size_t i = 0; i < sizeof dirs / sizeof dirs[0]; ++i) {
        struct stat st;
        if ((mkdir(dirs[i], 0777) && errno != EEXIST) || lstat(dirs[i], &st) || !S_ISDIR(st.st_mode)) {
            fprintf(stderr, "VIModLoader: cannot use directory %s\n", dirs[i]);
            return 0;
        }
    }
    return 1;
}
