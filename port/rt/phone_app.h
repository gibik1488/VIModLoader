#pragma once
#include <stdint.h>

namespace vp {
constexpr int kPhoneAppMax = 10;
bool phone_app_start(const char* name);
struct PhoneLabels { uint32_t (*key)(const char* text); bool (*clear)(uint32_t label); };
inline PhoneLabels phone_labels;
void phone_app_icon(int app, uint64_t icon);
bool phone_app_frame();
bool phone_app_opened();
int phone_app_fit();
void phone_app_drop(int from);
int phone_app_which();
void phone_app_uncover();
void phone_app_close();
bool phone_out();
bool phone_page_begin();
void phone_page_end();
float phone_text_width(const char* s, float size);
}
