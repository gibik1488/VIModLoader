// Based on VISE (MIT). See THIRD-PARTY.md.
#include "vise_pictures.h"

#include <stdio.h>
#include <string.h>

#include <string>

#include "../../host/ui/images.h"
#include "../../host/ui/name64.h"
#include "../web/picture.h"
#include "thread.h"
#include "vicehook.h"

namespace vp {
namespace pe {
namespace {

constexpr int kMost = 48, kIconSide = 128, kWide = 512, kHigh = 256;
constexpr size_t kNameMost = 256;
constexpr uint32_t kSideMost = 4096;
constexpr long kFileMost = 16 << 20;

struct Picture {
    uint64_t key;
    int image;
    uint64_t icon;
    uint32_t* small;
    char name[kNameMost];
};
Picture g_pictures[kMost];

Picture* find(uint64_t key) {
    for (Picture& p : g_pictures)
        if (key && p.key == key) return &p;
    return nullptr;
}
Picture* room() {
    static bool ready;
    for (Picture& p : g_pictures)
        if (!ready) p.image = -1;
    ready = true;
    for (Picture& p : g_pictures)
        if (!p.key) return &p;
    return nullptr;
}

void shrink(const uint8_t* rgba, uint32_t w, uint32_t h, uint32_t* out, uint32_t rw, uint32_t rh) {
    for (uint32_t y = 0; y < rh; y++, thread_breathe())
        for (uint32_t x = 0; x < rw; x++) {
            const uint32_t x0 = x * w / rw, y0 = y * h / rh, x1 = (x + 1) * w / rw, y1 = (y + 1) * h / rh;
            uint64_t sum[4] = {}, n = 0;
            for (uint32_t v = y0; v < (y1 > y0 ? y1 : y0 + 1); v++)
                for (uint32_t u = x0; u < (x1 > x0 ? x1 : x0 + 1); u++, n++) {
                    const uint8_t* const p = rgba + (static_cast<size_t>(v) * w + u) * 4;
                    for (int c = 0; c < 3; c++) sum[c] += static_cast<uint32_t>(p[c]) * p[3];
                    sum[3] += p[3];
                }
            const auto part = [&](uint64_t v, uint64_t by) { return static_cast<uint32_t>((v + by / 2) / by); };
            out[y * rw + x] = part(sum[3], n) << 24 | part(sum[0], n * 255) << 16 | part(sum[1], n * 255) << 8 | part(sum[2], n * 255);
        }
}
vise_status_t keep(Picture* p, const uint8_t* rgba, uint32_t w, uint32_t h) {
    uint32_t rw = w, rh = h;
    if (rw > kWide) rh = rh * kWide / rw, rw = kWide;
    if (rh > kHigh) rw = rw * kHigh / rh, rh = kHigh;
    rw = rw ? rw : 1, rh = rh ? rh : 1;
    uint32_t* const px = static_cast<uint32_t*>(malloc(static_cast<size_t>(rw) * rh * 4));
    if (!p->small) p->small = static_cast<uint32_t*>(malloc(kIconSide * kIconSide * 4));
    if (!px || !p->small) return free(px), VISE_ERR_OUT_OF_MEMORY;
    shrink(rgba, w, h, px, rw, rh);
    shrink(rgba, w, h, p->small, kIconSide, kIconSide);
    if (p->icon) host_app_icon_change(p->icon, p->small, &thread_breathe);
    const int image = host_image_make(p->image, px, static_cast<int>(rw), static_cast<int>(rh));
    free(px);
    if (image >= 0) p->image = image;
    return image >= 0 || p->small ? VISE_OK : VISE_ERR_OUT_OF_MEMORY;
}
vise_status_t put(const char* name, const uint8_t* rgba, uint32_t w, uint32_t h, uint64_t* out) {
    const uint64_t key = name64(name);
    Picture* const old = find(key);
    Picture* const p = old ? old : room();
    if (!p) return VISE_ERR_OUT_OF_MEMORY;
    const vise_status_t s = keep(p, rgba, w, h);
    if (s != VISE_OK) return s;
    p->key = key, strcpy(p->name, name);
    return *out = key, VISE_OK;
}

FILE* open_from(const char* folder, const char* path) {
    wchar_t wide[kPathMax];
    char local[kPathMax];
    size_t n = 0;
    for (const char* part : {folder, path})
        for (; *part; part++) {
            if (n + 1 == kPathMax) return nullptr;
            wide[n++] = static_cast<unsigned char>(*part);
        }
    wide[n] = 0;
    return local_path(wide, local, sizeof local) ? fopen(local, "rb") : nullptr;
}
bool read_whole(const char* path, std::string* out) {
    const bool full = path[0] == '\\' || path[0] == '/' || path[1] == ':';
    FILE* const f = open_from(full ? "" : "C:\\VicePort\\scripts\\", path);
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    const bool fits = size > 0 && size <= kFileMost;
    if (fits) out->resize(static_cast<size_t>(size));
    const bool whole = fits && fread(&(*out)[0], 1, out->size(), f) == out->size();
    fclose(f);
    return whole;
}
void stem(const char* path, char* out) {
    const char* from = path;
    for (const char* s = path; *s; s++)
        if (*s == '/' || *s == '\\') from = s + 1;
    const char* const dot = strrchr(from, '.');
    size_t n = dot && dot != from ? static_cast<size_t>(dot - from) : strlen(from);
    n = n < kNameMost ? n : kNameMost - 1;
    memcpy(out, from, n), out[n] = 0;
}
VISE_CALL vise_status_t picture_load(void*, const char* path, const char* name, uint64_t* out) {
    if (!path || !*path || !out || (name && *name && !good_text(name, kNameMost - 1))) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    char own[kNameMost];
    name && *name ? static_cast<void>(strcpy(own, name)) : stem(path, own);
    if (const Picture* const have = find(name64(own))) return *out = have->key, VISE_OK;
    std::string file;
    if (!read_whole(path, &file)) return VISE_ERR_NOT_FOUND;
    int w = 0, h = 0;
    uint32_t* const px = web::picture_decode(file, &w, &h, &thread_breathe);
    if (!px) return VISE_ERR_INVALID_ARG;
    const vise_status_t s = put(own, reinterpret_cast<const uint8_t*>(px), static_cast<uint32_t>(w), static_cast<uint32_t>(h), out);
    return free(px), s;
}
VISE_CALL vise_status_t picture_rgba(void*, const char* name, uint32_t w, uint32_t h, const uint8_t* px, size_t bytes, uint64_t* out) {
    if (!out) return VISE_ERR_INVALID_ARG;
    *out = 0;
    if (!px || !w || !h || w > kSideMost || h > kSideMost || bytes != static_cast<size_t>(w) * h * 4 || !good_text(name, kNameMost - 1)) return VISE_ERR_INVALID_ARG;
    return tick_thread() ? put(name, px, w, h, out) : VISE_ERR_UNAVAILABLE;
}
VISE_CALL vise_status_t picture_release(void*, uint64_t key) {
    if (!key) return VISE_ERR_INVALID_ARG;
    if (!tick_thread()) return VISE_ERR_UNAVAILABLE;
    Picture* const p = find(key);
    if (!p) return VISE_ERR_NOT_FOUND;
    free(p->small);
    const int image = p->image;
    return *p = {}, p->image = image, VISE_OK;
}
VISE_CALL uint64_t picture_key(void*, const char* name) { return good_text(name, kNameMost - 1) ? name64(name) : 0; }

constexpr uint64_t kSprite = 0x9F47B86CD5A28148ull, kInDict = 0x42128CC45D5AE796ull;
constexpr uint32_t kSpriteCells = 15, kAlpha = 10, kU0 = 11;
float number_in(uint64_t cell) {
    float v;
    return memcpy(&v, &cell, sizeof v), v;
}
float inside(float v) { return v > 0.f ? v < 1.f ? v : 1.f : 0.f; }
void sprite(int image, const uint64_t* args) {
    ui::ImagePart part;
    if (image < 0 || !ui::image_part(image, &part)) return;
    uint64_t now[kSpriteCells];
    memcpy(now, args, sizeof now);
    now[0] = part.tex.dict, now[1] = part.tex.tex;
    now[kAlpha] = cell(static_cast<int>(static_cast<float>(static_cast<int32_t>(args[kAlpha])) * part.opacity + 0.5f));
    const float from[2] = {part.uv.u0, part.uv.v0}, to[2] = {part.uv.u1, part.uv.v1};
    for (uint32_t i = 0; i < 4; i++) now[kU0 + i] = cell(from[i % 2] + (to[i % 2] - from[i % 2]) * inside(number_in(args[kU0 + i])));
    native_run(kSprite, now, kSpriteCells);
}

}

int vise_picture_image(uint64_t key) {
    const Picture* const p = find(key);
    return p ? p->image : -1;
}
uint64_t vise_picture_icon(uint64_t key) {
    Picture* const p = find(key);
    if (!p) return key;
    if (p->small && !(p->icon && host_app_icon_there(p->icon))) p->icon = host_app_icon(p->small, &thread_breathe);
    return p->icon;
}
bool vise_picture_native(uint64_t id, const vise_native_ctx_v1* c, uint64_t returns[2]) {
    if ((id != kSprite || c->arg_count < kSpriteCells) && (id != kInDict || c->arg_count < 2)) return false;
    const Picture* const p = find(c->args[0]);
    if (!p) return false;
    returns[0] = returns[1] = 0;
    if (id == kInDict) returns[0] = p->image >= 0;
    else sprite(p->image, c->args);
    return true;
}
void vise_pictures_fill(ViseGameUi* t) {
    t->picture_load = &picture_load, t->picture_rgba = &picture_rgba, t->picture_release = &picture_release, t->picture_key = &picture_key;
}

}
}
