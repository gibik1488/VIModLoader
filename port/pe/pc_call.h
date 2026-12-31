#pragma once
#include <stdint.h>

extern "C" {
void nativeInit(uint64_t id);
void nativePush64(uint64_t value);
uint64_t* nativeCall();
}

namespace vp {
namespace pe {

struct PcAnswer { uint64_t a, b; };
template <class... T> PcAnswer pc_call(uint64_t native, T... cells) {
    nativeInit(native);
    (nativePush64(static_cast<uint64_t>(cells)), ...);
    const uint64_t* const r = nativeCall();
    return r ? PcAnswer{r[0], r[1]} : PcAnswer{};
}

}
}
