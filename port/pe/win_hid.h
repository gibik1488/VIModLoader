#pragma once
#include "win.h"

namespace vp {
namespace pe {

struct HidGuid { uint32_t a; uint16_t b, c; uint8_t d[8]; };
void HidD_GetHidGuid(HidGuid* out);
uint8_t HidD_GetAttributes(void* h, void* out);
uint8_t HidD_GetPreparsedData(void* h, void** out);
uint8_t HidD_FreePreparsedData(void* parsed);
uint8_t HidD_GetProductString(void* h, wchar_t* out, uint32_t bytes);
uint8_t HidD_GetManufacturerString(void* h, wchar_t* out, uint32_t bytes);
uint32_t HidP_GetCaps(void* parsed, void* out);
void* SetupDiGetClassDevsW(const HidGuid* kind, const wchar_t* from, void*, uint32_t flags);
int SetupDiEnumDeviceInterfaces(void* set, const void*, const HidGuid* kind, uint32_t index, void* out);
int SetupDiGetDeviceInterfaceDetailW(void* set, const void* face, void* out, uint32_t size, uint32_t* wanted, void* device);
int SetupDiDestroyDeviceInfoList(void* set);

bool hid_is_path(const wchar_t* path);
void* hid_open();
bool hid_read(void* h, void* out, uint32_t n, uint64_t* got);

}
}
