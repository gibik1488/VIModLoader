#pragma once
#include <stdint.h>

#include "diskindex.h"

#define VP_FRESH_NAME "vp-fresh"
enum { VP_FRESH_ASKED, VP_FRESH_HERE, VP_FRESH_GONE };
struct VpFresh {
    uint32_t state, got;
    uint64_t at, size, time;
    char name[VP_DISK_NAME];
};
#define VP_FRESH_DATA (VP_READ_MAX - sizeof(struct VpFresh))

#ifdef __cplusplus
static_assert(sizeof(VpFresh) == 128, "contrato con el cargador");
#include <stddef.h>
namespace vp {
bool fresh_can();
enum class Fresh { Same, Changed, Gone, Failed };
Fresh fresh_take(const char* name);
}
#else
_Static_assert(sizeof(struct VpFresh) == 128, "contrato con la capa");
#endif
