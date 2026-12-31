#pragma once
#include "letterface.h"
#include "modfolder.h"

static void letters_note(struct ModSet* s) {
    struct stat st;
    const int count = s->count;
    if (stat(LETTERS_FOLDER, &st) || !S_ISDIR(st.st_mode)) { printf("letras: esta consola no tiene %s\n", LETTERS_FOLDER); return; }
    st.st_size = VP_LETTERS_TOGETHER * VP_LETTER_SIZE;
    mods_note(s, LETTERS_FOLDER, VP_LETTERS_NAME, &st);
    if (s->count > count) s->list[count].made = &letters_read;
}
