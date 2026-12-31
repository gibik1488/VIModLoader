#include "win_hid.h"

#include <string.h>

#include "host_api.h"
#include "thread.h"

namespace vp {
namespace pe {
namespace {

constexpr HidGuid kHid = {0x4D1E55B2, 0xF16F, 0x11CF, {0x88, 0xCB, 0x00, 0x11, 0x11, 0x00, 0x00, 0x30}};
constexpr uint16_t kSony = 0x054C, kDualSense = 0x0CE6, kVersion = 0x0100;
constexpr uint32_t kReport = 64, kErrNoMoreItems = 259;
constexpr wchar_t kPath[] = L"\\\\?\\hid#vid_054c&pid_0ce6&mi_03#8&2a5f0c1b&0&0000#{4d1e55b2-f16f-11cf-88cb-001111000030}";
char g_set, g_parsed;

struct Face { uint32_t size; HidGuid kind; uint32_t flags; uint64_t reserved; };
struct Detail { uint32_t size; wchar_t path[1]; };
struct Device { uint32_t size; HidGuid kind; uint32_t number; uint64_t reserved; };
struct Attributes { uint32_t size; uint16_t vendor, product, version; };
struct Caps { uint16_t usage, page, input, output, feature, rest[27]; };
static_assert(sizeof(Face) == 32 && sizeof(Device) == 32 && sizeof(Caps) == 64, "como en Windows");

struct Pad : Object { uint8_t turn; uint32_t read_at, opened_at; bool read, used; };
Pad* pad_of(void* h) { return handle_as<Pad>(h, Kind::Gamepad); }

struct XPad { uint32_t packet; uint16_t buttons; uint8_t lt, rt; int16_t lx, ly, rx, ry; };
uint8_t stick(int16_t v) { return static_cast<uint8_t>((v + 0x8000) >> 8); }
uint8_t hat(uint16_t b) {
    static constexpr uint8_t kWay[16] = {8, 0, 4, 8, 6, 7, 5, 6, 2, 1, 3, 2, 8, 0, 4, 8};
    return kWay[b & 15];
}
void fill(uint8_t* r, uint8_t turn) {
    static const auto state = reinterpret_cast<MsFn<uint32_t, uint32_t, XPad*>>(find_windows("XInputGetState"));
    struct Bit { uint16_t from; uint8_t at, to; };
    static constexpr Bit kBits[] = {{0x4000, 8, 0x10}, {0x1000, 8, 0x20}, {0x2000, 8, 0x40}, {0x8000, 8, 0x80}, {0x0100, 9, 0x01}, {0x0200, 9, 0x02},
                                    {0x0020, 9, 0x10}, {0x0010, 9, 0x20}, {0x0040, 9, 0x40}, {0x0080, 9, 0x80}, {0x0400, 10, 0x01}};
    constexpr uint8_t kPulled = 30, kNoFinger = 0x80;
    XPad p{};
    state(0, &p);
    r[0] = 1, r[1] = stick(p.lx), r[2] = static_cast<uint8_t>(255 - stick(p.ly)), r[3] = stick(p.rx), r[4] = static_cast<uint8_t>(255 - stick(p.ry));
    r[5] = p.lt, r[6] = p.rt, r[7] = turn, r[8] = hat(p.buttons);
    for (const Bit& b : kBits) if (p.buttons & b.from) r[b.at] = static_cast<uint8_t>(r[b.at] | b.to);
    r[9] = static_cast<uint8_t>(r[9] | (p.lt > kPulled ? 4 : 0) | (p.rt > kPulled ? 8 : 0));
    r[33] = r[37] = kNoFinger;
}
void show_up(Pad* p, uint8_t* r) {
    constexpr uint32_t kEvery = 3000, kFor = 300;
    constexpr uint8_t kL2 = 4, kNoHat = 8;
    if (r[8] != kNoHat || r[9] || r[10] || r[5] || r[6]) p->used = true;
    if (p->used || (clock_ms() - p->opened_at) % kEvery >= kFor) return;
    r[5] = 255, r[9] = kL2;
}
uint8_t text(void* h, const wchar_t* s, uint32_t count, wchar_t* out, uint32_t bytes) {
    if (!pad_of(h) || !out || bytes < count * sizeof *s) return static_cast<uint8_t>(answer(false, pad_of(h) ? kErrBadParameter : kErrBadHandle));
    return memcpy(out, s, count * sizeof *s), 1;
}

}

void HidD_GetHidGuid(HidGuid* out) { *out = kHid; }
uint8_t HidD_GetAttributes(void* h, void* out) {
    const uint32_t size = sizeof(Attributes);
    const Attributes a = {size, kSony, kDualSense, kVersion};
    if (!pad_of(h)) return static_cast<uint8_t>(answer(false, kErrBadHandle));
    return memcpy(out, &a, sizeof a), 1;
}
uint8_t HidD_GetPreparsedData(void* h, void** out) { return pad_of(h) ? (*out = &g_parsed, 1) : static_cast<uint8_t>(answer(false, kErrBadHandle)); }
uint8_t HidD_FreePreparsedData(void* parsed) { return parsed == &g_parsed; }
uint8_t HidD_GetProductString(void* h, wchar_t* out, uint32_t bytes) {
    constexpr wchar_t kName[] = L"DualSense Wireless Controller";
    return text(h, kName, sizeof kName / sizeof *kName, out, bytes);
}
uint8_t HidD_GetManufacturerString(void* h, wchar_t* out, uint32_t bytes) {
    constexpr wchar_t kName[] = L"Sony Interactive Entertainment";
    return text(h, kName, sizeof kName / sizeof *kName, out, bytes);
}
uint32_t HidP_GetCaps(void* parsed, void* out) {
    constexpr uint32_t kOk = 0x00110000, kBadData = 0xC0110001;
    if (parsed != &g_parsed) return kBadData;
    const Caps c = {5, 1, kReport, 48, kReport, {}};
    return memcpy(out, &c, sizeof c), kOk;
}

void* SetupDiGetClassDevsW(const HidGuid* kind, const wchar_t*, void*, uint32_t) {
    if (kind && !memcmp(kind, &kHid, sizeof kHid)) return &g_set;
    return set_error(kErrNoMoreItems), reinterpret_cast<void*>(kBadHandle);
}
int SetupDiEnumDeviceInterfaces(void* set, const void*, const HidGuid* kind, uint32_t index, void* out) {
    constexpr uint32_t kActive = 1;
    if (set != &g_set) return answer(false, kErrBadHandle);
    if (!kind || !out || memcmp(kind, &kHid, sizeof kHid) || index) return answer(false, index ? kErrNoMoreItems : kErrBadParameter);
    const Face f = {sizeof(Face), kHid, kActive, 0};
    return memcpy(out, &f, sizeof f), 1;
}
int SetupDiGetDeviceInterfaceDetailW(void* set, const void* face, void* out, uint32_t size, uint32_t* wanted, void* device) {
    constexpr uint32_t kNeeds = offsetof(Detail, path) + sizeof kPath;
    if (set != &g_set || !face) return answer(false, set == &g_set ? kErrBadParameter : kErrBadHandle);
    if (wanted) *wanted = kNeeds;
    if (device) {
        const Device d = {sizeof(Device), kHid, 1, 0};
        memcpy(device, &d, sizeof d);
    }
    if (!out || size < kNeeds) return answer(false, kErrTooSmall);
    return memcpy(static_cast<Detail*>(out)->path, kPath, sizeof kPath), 1;
}
int SetupDiDestroyDeviceInfoList(void* set) { return answer(set == &g_set, kErrBadHandle); }

bool hid_is_path(const wchar_t* path) {
    for (size_t i = 0; path; i++) {
        const wchar_t c = path[i] >= L'A' && path[i] <= L'Z' ? static_cast<wchar_t>(path[i] + 32) : path[i];
        if (c != kPath[i]) return false;
        if (!c) return true;
    }
    return false;
}
void* hid_open() {
    Pad* const p = make_object<Pad>(Kind::Gamepad);
    if (p) p->opened_at = clock_ms(), host_pad_read();
    return p ? (set_error(kErrNone), handle_of(p)) : (set_error(kErrAccess), reinterpret_cast<void*>(kBadHandle));
}
bool hid_read(void* h, void* out, uint32_t n, uint64_t* got) {
    Pad* p = pad_of(h);
    if (!p) return false;
    if (p->read && p->read_at == clock_ms()) {
        thread_yield(0);
        if (!(p = pad_of(h))) return false;
    }
    uint8_t report[kReport] = {};
    fill(report, p->turn++);
    show_up(p, report);
    p->read = true, p->read_at = clock_ms();
    *got = n < kReport ? n : kReport;
    return memcpy(out, report, *got), true;
}

}
}
