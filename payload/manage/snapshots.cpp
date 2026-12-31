#include "snapshots.h"
#include "../modpaths.h"
#include "files.h"
#include <dirent.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
using namespace manage;
using Path = std::string;
const Path saves = VM_SAVES, stage = VM_STATE "/.save-stage", previous = VM_STATE "/.save-previous";
const Path backups[] = {stage, VM_STATE "/saves-backup-1", VM_STATE "/saves-backup-2",
                        VM_STATE "/saves-backup-3", VM_STATE "/.save-expired"};
const std::atomic<bool> never{false};

bool clean(const Path& p) { return !is_there(p) || (is_real_folder(p) && !remove_all(p, never)); }
bool move(const Path& a, const Path& b) { return !is_there(b) && !rename(a.c_str(), b.c_str()); }
bool copy_tree(const Path& from, const Path& to, Meter& meter, bool& any, unsigned depth=0) {
    if (depth > 32 || !is_real_folder(from)) return false;
    DIR* d = opendir(from.c_str());
    if (!d) return false;
    bool ok = true;
    while (ok) {
        errno = 0;
        const dirent* e = readdir(d);
        if (!e) { ok = !errno; break; }
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (!depth && !strncmp(e->d_name, ".save-", 6) && strlen(e->d_name) == 12) continue;
        // Restoring progress must never replay a previous enable/disable request.
        if (!depth && !strcmp(e->d_name, VM_WISHES_NAME)) continue;
        const Path a = join(from,e->d_name), b = join(to,e->d_name);
        struct stat st;
        if (lstat(a.c_str(), &st)) ok = false;
        else if (S_ISDIR(st.st_mode)) ok = !mkdir(b.c_str(),0777) && copy_tree(a,b,meter,any,depth+1);
        else if (S_ISREG(st.st_mode)) {
            any = true;
            ok = !copy_file(a,st.st_size,b,&meter);
            struct stat after;
            if (ok) ok = !lstat(a.c_str(),&after) && st.st_size == after.st_size && st.st_mtime == after.st_mtime;
        } else ok = false;
    }
    return !closedir(d) && ok;
}
int transact(bool startup, bool restore) {
    if (!is_real_folder(VM_STATE)) return -1;
    // Refuse to overwrite recoverable data after an interrupted swap.
    if (is_there(previous) || !is_real_folder(saves) || !clean(stage) || mkdir(stage.c_str(),0777)) return -1;
    bool any = false;
    Meter meter;
    if ((startup || restore) && !copy_tree(startup ? saves : backups[1],stage,meter,any)) {
        clean(stage);
        return -1;
    }
    if (!any && (startup || restore)) { clean(stage); return startup ? 0 : -2; }
    if (!startup) {
        if (!move(saves,previous)) return -1;
        if (!move(stage,saves)) { move(previous,saves); return -1; }
        return clean(previous) ? 1 : -1;
    }
    if (!clean(backups[4])) return -1;
    bool moved[4] = {};
    for (int i=3;i>=0;--i) {
        if (i && !is_there(backups[i])) continue;
        if (!is_real_folder(backups[i]) || !move(backups[i],backups[i+1])) {
            for (int j=i+1;j<=3;++j) if (moved[j]) move(backups[j+1],backups[j]);
            clean(stage);
            return -1;
        }
        moved[i] = true;
    }
    return clean(backups[4]) ? 1 : -1;
}
}
extern "C" int vm_backup(void) {
    try { return transact(true,false); } catch (...) { return -1; }
}
extern "C" int vm_replace_saves(int restore) {
    try { return transact(false,restore != 0); } catch (...) { return -1; }
}
