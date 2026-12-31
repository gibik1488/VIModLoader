#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

enum class Notice : uint8_t { Tip, Toast, Card, Big, Banner, Choice };
struct NoticeWords { const char *title, *text; int image; };

constexpr int kHudButtons = 5;
constexpr size_t kHudText = 255, kHudBody = 4095;
bool hud_plain(const char* s, size_t most, bool lines = false);

uint32_t hud_notice(Notice kind, const NoticeWords& words, uint32_t ms);
bool hud_notice_drop(uint32_t id);
int hud_page(const char* heading, const char* body, const char* const* buttons, int count);
bool hud_page_change(int id, const char* heading, const char* body, const char* const* buttons, int count);
int hud_page_pressed(int id);
bool hud_page_close(int id);

}
}
