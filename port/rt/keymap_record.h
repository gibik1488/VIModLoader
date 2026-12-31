#pragma once

// A private, 16-byte record in the existing file bundle. Its name begins
// with NUL, so no mod file or save filename can supply it. The VFS consumes
// it before building the list of files visible to plugins.
static const unsigned char vp_keymap_record[] = {
    4, 0, 0, 0, 4, 0, 0, 0, 0, 'K', 'E', 'Y', 1, 0, 0, 0
};
