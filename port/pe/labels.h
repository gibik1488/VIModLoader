#pragma once
#include <stdint.h>

namespace vp {
namespace pe {

constexpr int kLabels = 512;
constexpr uint32_t kLabelText = 512;

void labels_install(uint64_t lookup, uint64_t store = 0, uint64_t take = 0, uint64_t leave = 0, void (*log)(const char*) = nullptr);
void labels_frame();
enum class Labels { Ready, Wait, Never };
Labels labels_ready();
bool label_set(uint32_t hash, const char* text);
bool label_clear(uint32_t hash);
uint32_t label_key(const char* text);

}
}
