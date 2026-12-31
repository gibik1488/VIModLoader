#include "pc_far.h"

namespace vp {
namespace pe {

uint64_t pc_far_at(uint32_t rva) {
    static const PcFar* const lists[] = {pc_money_far(), pc_people_far(), pc_marks_far()};
    for (const PcFar* f : lists)
        for (; f->rva; f++)
            if (f->rva == rva) return f->fn;
    return 0;
}

}
}
