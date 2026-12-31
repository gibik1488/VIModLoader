#pragma once
// Physical files only. Names inside mod archives and the virtual Windows
// filesystem stay relative, so existing mod settings keep their keys.
#define VM_FOLDER "GTAVI-MODS"
#define VM_HOME "/data/" VM_FOLDER

// All three directory walkers skip dot-prefixed entries. Never place the
// inactive set, saved data or converted models in a visible mod directory.
#define VM_STATE       VM_HOME "/.vimodloader"
#define VM_DISABLED    VM_STATE "/apagados"
#define VM_SAVES       VM_STATE "/saves"
#define VM_SAVES_OLD   VM_STATE "/saves-old"
#define VM_CONVERTED   VM_STATE "/convertidos"
#define VM_LOG         VM_HOME "/VIModLoader.log"
#define VM_KEYMAP      VM_STATE "/pc-key-mapping"
#define VM_MODE        VM_STATE "/vp_mode"
#define VM_PACK        VM_STATE "/mods.pak"
#define VM_ASSETS      VM_STATE "/assets.pak"
#define VM_FILES       VM_STATE "/files.pak"
#define VM_HOST        VM_STATE "/host.bin"
#define VM_ICON        VM_STATE "/icono.txt"
#define VM_STARTS      VM_STATE "/arranques"
#define VM_LOOSE       VM_STATE "/sueltos.txt"
#define VM_REQUESTS    VM_STATE "/pedir.txt"
#define VM_LIST        VM_STATE "/lista.txt"
// One-shot command from the pause page, encoded like other virtual file names.
#define VM_WISHES_NAME "vimodloader+wanted.txt"
