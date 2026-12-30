#include "isolated_clipboard.h"
#define NOMINMAX
#include <windows.h>
#include <shlobj.h>
#include <atomic>
#include <cstring>
#include <string>
#include <thread>

static bool isolated = false;
bool isolateClipboard() {
    HWINSTA own = CreateWindowStationW(nullptr, 0, WINSTA_ALL_ACCESS, nullptr);
    if (!own || !SetProcessWindowStation(own)) return false;
    HDESK desk = CreateDesktopW(L"check", nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    if (!desk || !SetThreadDesktop(desk)) return false;
    wchar_t name[256] = {};
    if (!GetUserObjectInformationW(GetProcessWindowStation(), UOI_NAME, name, sizeof name, nullptr)) return false;
    return isolated = _wcsicmp(name, L"WinSta0") != 0;
}
static bool put(UINT format, const void* data, size_t size) {
    if (!isolated || !OpenClipboard(nullptr)) return false;
    EmptyClipboard();
    HGLOBAL h = GlobalAlloc(GMEM_MOVEABLE, size);
    std::memcpy(GlobalLock(h), data, size);
    GlobalUnlock(h);
    const bool ok = SetClipboardData(format, h) != nullptr;
    CloseClipboard();
    return ok;
}
bool putTextOnClipboard(const wchar_t* s) { return put(CF_UNICODETEXT, s, (wcslen(s) + 1) * sizeof(wchar_t)); }
bool putFileOnClipboard(const wchar_t* path) {
    DROPFILES d{};
    d.pFiles = sizeof d; d.fWide = TRUE;
    std::string b(reinterpret_cast<const char*>(&d), sizeof d);
    b.append(reinterpret_cast<const char*>(path), (wcslen(path) + 1) * sizeof(wchar_t));
    b.append(sizeof(wchar_t), '\0');
    return put(CF_HDROP, b.data(), b.size());
}
void holdClipboard(int ms) {
    if (!isolated) return;
    static std::atomic<bool> held;
    held = false;
    std::thread([ms] { const bool ok = OpenClipboard(nullptr) != 0; held = true; Sleep((DWORD) ms); if (ok) CloseClipboard(); }).detach();
    while (!held) Sleep(1);
}
int letterKeyInRussianLayout(char c) {
    HKL list[32];
    const int n = GetKeyboardLayoutList(32, list);
    for (int i = 0; i < n; ++i) if (LOWORD((DWORD_PTR) list[i]) == 0x0419) return LOWORD(MapVirtualKeyExW((UINT) c, MAPVK_VK_TO_CHAR, list[i]));
    return 0;
}
