#include "win_seek.h"

namespace vp {
namespace pe {

uint32_t SetFilePointer(void* h, int32_t low, int32_t* high, uint32_t from) {
    constexpr uint32_t kFailed = ~0u;
    static const auto move = reinterpret_cast<MsFn<int, void*, int64_t, int64_t*, uint32_t>>(find_windows("SetFilePointerEx"));
    const int64_t by = high ? static_cast<int64_t>(static_cast<uint64_t>(static_cast<uint32_t>(*high)) << 32 | static_cast<uint32_t>(low)) : low;
    int64_t was = 0, now = 0;
    if (!move(h, 0, &was, 1)) return kFailed;
    if (!move(h, by, &now, from)) return set_error(from > 2 ? kErrBadParameter : kErrNegativeSeek), kFailed;
    if (!high && now > 0xFFFFFFFFll) return move(h, was, nullptr, 0), set_error(kErrBadParameter), kFailed;
    if (high) *high = static_cast<int32_t>(now >> 32);
    return set_error(kErrNone), static_cast<uint32_t>(now);
}

}
}
