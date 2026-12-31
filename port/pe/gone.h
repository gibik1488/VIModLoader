#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

struct Thread;
struct Gone {
    uint64_t base, size;
    bool holds(const void* p) const { return holds(reinterpret_cast<uint64_t>(p)); }
    bool holds(uint64_t at) const { return size && at - base < size; }
};

bool threads_stop(const Gone& g);
void sync_forget(const Thread* t);
void once_forget(const Gone& g);
void once_lost(const Thread* t);
void vicehook_forget(const Gone& g);
void input_forget(const Gone& g);
void menu_forget(const Gone& g);
void native_watch_forget(const Gone& g);
void vectored_forget(const Gone& g);
void windows_forget(const Gone& g);
void sound_forget(const Gone& g);
void xaudio_forget(const Gone& g);
void pc_tick_forget(const Gone& g);
void pc_code_forget(const Gone& g);
void pc_sites_keep(uint64_t image);
void pc_sites_forget(const Gone& g);

}
}
