#pragma once
#include <stdint.h>

#include "abi.h"

namespace vp {
namespace pe {

using WatcherFn = MsFn<void, uint64_t, const uint64_t*, int, const uint64_t*>;

int native_watch(uint64_t id, WatcherFn fn);
void native_watch_heard(uint64_t id, const uint64_t* args, int argc, const uint64_t* ret);
void native_watch_frame();
void native_watch_reset();

}
}
