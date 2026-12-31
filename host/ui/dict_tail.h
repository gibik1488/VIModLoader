#pragma once
#include <stddef.h>
#include <stdint.h>

#include "own_tex.h"

namespace vp {
namespace ui {

constexpr uint32_t kTailName = ~0u - 1;

struct TailGame {
    TexDicts dicts;
    void* (*take)(size_t);
    bool (*writable)(uint64_t at, uint64_t size);
};
bool dict_tail_put(const TailGame& game, uint64_t dict, uint64_t texture);
void dict_tail_reset();

}
}
