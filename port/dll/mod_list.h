#pragma once
#include <stddef.h>

namespace vp {

constexpr int kModsMost = 128;
constexpr size_t kModKey = 160, kModName = 96, kModVersion = 32, kModProblem = 120, kModModules = 200;

struct ListedMod {
    char key[kModKey], name[kModName], version[kModVersion], problem[kModProblem], modules[kModModules];
    bool is_on, on, usb;
    bool out;
};
struct ModList {
    ListedMod mod[kModsMost];
    int count, left_out;
};

void mods_read(ModList* list, const char* text, size_t size);
void mods_wished(ModList* list, const char* text, size_t size);
bool mods_flip(ModList* list, int i);
int mods_waiting(const ModList& list);
bool mods_can_now(const ListedMod& m);
bool mods_module(const ListedMod& m, size_t* at, char (&out)[kModName]);
size_t mods_wishes(const ModList& list, char* out, size_t room);

struct ModLine { char text[180]; bool bad; };
ModLine mod_line(const ListedMod& m, const char* (*problem_of)(const char* module));

}
