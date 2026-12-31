#pragma once
#include <stddef.h>

namespace vp {

constexpr int kEventSubscribers = 64;
constexpr int kEventQueue = 1024;
constexpr size_t kEventName = 128;
constexpr size_t kEventText = 32768;
#ifdef VP_STACKS_OUTSIDE
constexpr size_t kEventRoom = 256 << 10;
#else
constexpr size_t kEventRoom = 40 << 10;
#endif

using EventHandler = void (*)(const char* name, const char* json, void* ctx);

int event_subscribe(const char* name, EventHandler h, void* ctx);
bool event_unsubscribe(int id);
bool event_emit(const char* name, const char* json);
void events_frame();
void events_reset();

}
