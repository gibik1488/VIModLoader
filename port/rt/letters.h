#pragma once
#include <stdint.h>

#define VP_LETTERS_NAME "vp-letters"
enum { VP_LETTER_PLAIN, VP_LETTER_MEDIUM, VP_LETTER_BOLD, VP_LETTER_KINDS };
#define VP_LETTER_CODES 0x30000u
#define VP_LETTER_SIZE 0x2000u
#define VP_LETTERS_TOGETHER 16
#define VP_LETTER_CELL 40
#define VP_LETTER_PAD 2
#define VP_LETTER_PX 28
#define VP_LETTER_BASE 30
#define VP_LETTER_EM 8192

struct VpLetterPoint { int16_t x, y, cx, cy, cx1, cy1, kind; };
struct VpLetter {
    uint32_t code, found;
    float advance;
    uint16_t points, wide;
    uint8_t cell[VP_LETTER_CELL * VP_LETTER_CELL];
};
#define VP_LETTER_POINTS ((VP_LETTER_SIZE - sizeof(struct VpLetter)) / sizeof(struct VpLetterPoint))

static inline uint32_t vp_letter_want(uint32_t kind, uint32_t code) { return kind << 24 | code; }
static inline uint32_t vp_letter_code(uint32_t want) { return want % (1u << 24); }
