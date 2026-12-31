#pragma once
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../port/rt/letters.h"
#include "../port/rt/diskindex.h"

#ifdef __clang__
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-function"
#pragma clang diagnostic ignored "-Wsign-compare"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "../ref/stb/stb_truetype.h"
#ifdef __clang__
#pragma clang diagnostic pop
#endif

#ifndef LETTERS_FOLDER
#define LETTERS_FOLDER "/preinst/common/font"
#endif
enum { LETTER_FACES = 6 };
static const char* const kLetterFiles[VP_LETTER_KINDS][LETTER_FACES] = {
    {"SST-Roman.otf", "DFHEI5-SONY.ttf", "SSTJpPro-Regular.otf", "YoonGothicProSIE720.otf", "SSTVietnamese-Roman.otf", "SSTThai-Roman.otf"},
    {"SST-Medium.otf", "DFHEI5-SONY.ttf", "SSTJpPro-Bold.otf", "YoonGothicProSIE760.otf", "SSTVietnamese-Medium.otf", "SSTThai-Medium.otf"},
    {"SST-Bold.otf", "DFHEI5-SONY.ttf", "SSTJpPro-Bold.otf", "YoonGothicProSIE780.otf", "SSTVietnamese-Bold.otf", "SSTThai-Bold.otf"}};
struct LetterFace { const char* file; uint8_t* data; stbtt_fontinfo info; };
static struct LetterFace g_letter_faces[VP_LETTER_KINDS * LETTER_FACES];

static uint8_t* letter_file(const char* path) {
    FILE* const f = fopen(path, "rb");
    uint8_t* p = 0;
    long size = -1;
    if (f && !fseek(f, 0, SEEK_END) && (size = ftell(f)) > 0 && !fseek(f, 0, SEEK_SET)) p = (uint8_t*)malloc((size_t)size);
    if (p && fread(p, 1, (size_t)size, f) != (size_t)size) free(p), p = 0;
    if (f) fclose(f);
    return p;
}
static const struct LetterFace* letter_face(const char* file) {
    struct LetterFace* f = g_letter_faces;
    while (f->file && strcmp(f->file, file)) f++;
    if (!f->file) {
        char path[256];
        f->file = file;
        snprintf(path, sizeof path, "%s/%s", LETTERS_FOLDER, file);
        f->data = letter_file(path);
        const int start = f->data ? stbtt_GetFontOffsetForIndex(f->data, 0) : -1;
        if (start < 0 || !stbtt_InitFont(&f->info, f->data, start)) free(f->data), f->data = 0;
        printf("letras: %s: %s\n", file, f->data ? "puesto" : "no esta, o no se entiende");
    }
    return f->data ? f : 0;
}

static int16_t letter_part(int v, float scale) {
    const float at = (float)v * scale;
    return (int16_t)(at > 32767 ? 32767 : at < -32767 ? -32767 : lrintf(at));
}
static void letter_outline(const stbtt_fontinfo* f, int glyph, struct VpLetter* out) {
    struct VpLetterPoint* const to = (struct VpLetterPoint*)(out + 1);
    const float scale = stbtt_ScaleForMappingEmToPixels(f, VP_LETTER_EM);
    stbtt_vertex* v = 0;
    const int n = stbtt_GetGlyphShape(f, glyph, &v);
    if (n > 0 && (size_t)n <= VP_LETTER_POINTS) {
        for (int i = 0; i < n; i++)
        {
            const struct VpLetterPoint p = {letter_part(v[i].x, scale), letter_part(v[i].y, scale), letter_part(v[i].cx, scale), letter_part(v[i].cy, scale),
                                            letter_part(v[i].cx1, scale), letter_part(v[i].cy1, scale), v[i].type};
            to[i] = p;
        }
        out->points = (uint16_t)n;
    }
    stbtt_FreeShape(f, v);
}
static void letter_draw(const stbtt_fontinfo* f, int glyph, struct VpLetter* out) {
    enum { CELL = VP_LETTER_CELL, PAD = VP_LETTER_PAD };
    const float scale = stbtt_ScaleForMappingEmToPixels(f, VP_LETTER_PX);
    int x0, y0, x1, y1, w = 0, h = 0;
    stbtt_GetGlyphBitmapBox(f, glyph, scale, scale, &x0, &y0, &x1, &y1);
    uint8_t* const dots = x1 > x0 && y1 > y0 ? stbtt_GetGlyphBitmap(f, scale, scale, glyph, &w, &h, &x0, &y0) : 0;
    const int right = (int)ceilf(out->advance * VP_LETTER_PX), used = ((x1 > right ? x1 : right) + 2 * PAD + 3) / 4 * 4;
    out->wide = (uint16_t)(used > CELL ? CELL : used < 4 ? 4 : used);
    for (int y = 0; dots && y < h; y++)
        for (int x = 0; x < w; x++) {
            const int cx = PAD + x0 + x, cy = VP_LETTER_BASE + y0 + y;
            if (cx > 0 && cx < out->wide - 1 && cy > 0 && cy < CELL - 1) out->cell[cy * CELL + cx] = dots[y * w + x];
        }
    stbtt_FreeBitmap(dots, 0);
}

static void letter_make(uint32_t kind, uint32_t code, struct VpLetter* out) {
    memset(out, 0, VP_LETTER_SIZE);
    out->code = code;
    if (kind >= VP_LETTER_KINDS || code <= ' ' || code >= VP_LETTER_CODES || (code >= 0xd800 && code < 0xf900)) return;
    for (int i = 0; i < LETTER_FACES; i++) {
        const struct LetterFace* const f = letter_face(kLetterFiles[kind][i]);
        const int glyph = f ? stbtt_FindGlyphIndex(&f->info, (int)code) : 0;
        if (!glyph) continue;
        int advance = 0, left;
        stbtt_GetGlyphHMetrics(&f->info, glyph, &advance, &left);
        out->found = 1, out->advance = (float)advance * stbtt_ScaleForMappingEmToPixels(&f->info, 1);
        letter_draw(&f->info, glyph, out), letter_outline(&f->info, glyph, out);
        return;
    }
}

static int letters_read(uint32_t n, void* body) {
    uint32_t want[VP_LETTERS_TOGETHER];
    if (n != VP_LETTERS_TOGETHER * VP_LETTER_SIZE || n != VP_READ_MAX) return -1;
    memcpy(want, body, sizeof want);
    for (uint32_t i = 0; i < VP_LETTERS_TOGETHER; i++)
        letter_make(want[i] >> 24, want[i] & 0xffffff, (struct VpLetter*)((uint8_t*)body + i * VP_LETTER_SIZE));
    return 0;
}
