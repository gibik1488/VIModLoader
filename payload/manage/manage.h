#pragma once
#ifdef __cplusplus
extern "C" {
#endif

struct ManageHooks {
    void (*say)(const char* text);
    void (*notice)(const char* text);
    const char* (*busy)(void);
    unsigned long long (*room)(const char* folder);
};
struct ManagePaths {
    const char* mods;
    const char* off;
    const char* usb;
    int drives;
    const char* saves;
    const char* aside;
};

int manage_start(const struct ManageHooks* hooks, const struct ManagePaths* paths);
int manage_show(void);
int manage_pause(void);
void manage_resume(void);
int manage_grant(const char* wishes);
int manage_note(const char* list);
void manage_stop(void);

#ifdef __cplusplus
}
#endif
