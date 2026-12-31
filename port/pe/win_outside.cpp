#include "win_hid.h"

namespace vp {
namespace pe {
namespace {

constexpr uint32_t kErrNoServer = 12007, kErrNotSent = 12019;
char g_session, g_server, g_request;
bool ours(const void* h) { return h == &g_session || h == &g_server || h == &g_request; }

void* WinHttpOpen(const wchar_t*, uint32_t, const wchar_t*, const wchar_t*, uint32_t) { return &g_session; }
void* WinHttpConnect(void* h, const wchar_t* server, uint16_t, uint32_t) { return answer(h == &g_session && server, kErrBadHandle) ? &g_server : nullptr; }
void* WinHttpOpenRequest(void* h, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t*, const wchar_t**, uint32_t) {
    return answer(h == &g_server, kErrBadHandle) ? &g_request : nullptr;
}
int WinHttpCloseHandle(void* h) { return answer(ours(h), kErrBadHandle); }
int WinHttpSetOption(void* h, uint32_t, void*, uint32_t) { return answer(ours(h), kErrBadHandle); }
int WinHttpSetTimeouts(void* h, int, int, int, int) { return answer(ours(h), kErrBadHandle); }
int WinHttpSendRequest(void* h, const wchar_t*, uint32_t, void*, uint32_t, uint32_t, uint64_t) { return answer(false, h == &g_request ? kErrNoServer : kErrBadHandle); }
int WinHttpReceiveResponse(void*, void*) { return answer(false, kErrNotSent); }
int WinHttpQueryHeaders(void*, uint32_t, const wchar_t*, void*, uint32_t*, uint32_t*) { return answer(false, kErrNotSent); }
int WinHttpReadData(void*, void*, uint32_t, uint32_t* got) { return got ? (*got = 0) : 0, answer(false, kErrNotSent); }

const Row kRows[] = {
    VP_ROW(WinHttpOpen), VP_ROW(WinHttpConnect), VP_ROW(WinHttpOpenRequest), VP_ROW(WinHttpCloseHandle), VP_ROW(WinHttpSetOption), VP_ROW(WinHttpSetTimeouts),
    VP_ROW(WinHttpSendRequest), VP_ROW(WinHttpReceiveResponse), VP_ROW(WinHttpQueryHeaders), VP_ROW(WinHttpReadData),
    VP_ROW(HidD_GetHidGuid), VP_ROW(HidD_GetAttributes), VP_ROW(HidD_GetPreparsedData), VP_ROW(HidD_FreePreparsedData), VP_ROW(HidP_GetCaps),
    VP_ROW(HidD_GetProductString), VP_ROW(HidD_GetManufacturerString),
    VP_ROW(SetupDiGetClassDevsW), VP_ROW(SetupDiEnumDeviceInterfaces), VP_ROW(SetupDiGetDeviceInterfaceDetailW), VP_ROW(SetupDiDestroyDeviceInfoList),
};
const Table kTable = table_of(kRows);

}

const Table* outside_table() { return &kTable; }

}
}
