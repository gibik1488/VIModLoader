#pragma once
#include "vise_core.h"
#include "vise_gameui.h"

namespace vp {
namespace pe {

vise_status_t vise_phone_notify(vise_native_ctx_v1* c);
int vise_picture_image(uint64_t key);
uint64_t vise_picture_icon(uint64_t key);
bool vise_picture_native(uint64_t id, const vise_native_ctx_v1* c, uint64_t returns[2]);
void vise_pictures_fill(ViseGameUi* t);

}
}
