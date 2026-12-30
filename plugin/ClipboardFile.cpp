#include "ClipboardFile.h"
#if JUCE_WINDOWS
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <shellapi.h>
 #pragma comment(lib, "shell32.lib")

namespace {
struct OpenedClipboard {
    bool ok = false;
    OpenedClipboard() { for (int i = 0; i < 25 && !(ok = OpenClipboard(nullptr) != 0); ++i) Sleep(10); }
    ~OpenedClipboard() { if (ok) CloseClipboard(); }
};
}
juce::File midiFileInClipboard() {
    if (!IsClipboardFormatAvailable(CF_HDROP)) return {};
    const OpenedClipboard c;
    if (!c.ok) return {};
    if (auto drop = static_cast<HDROP>(GetClipboardData(CF_HDROP))) {
        const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
        for (UINT i = 0; i < count; ++i) {
            std::vector<wchar_t> path(DragQueryFileW(drop, i, nullptr, 0) + 1u);
            DragQueryFileW(drop, i, path.data(), (UINT) path.size());
            const juce::String p(path.data());
            if (juce::File::isAbsolutePath(p) && juce::File(p).hasFileExtension("mid;midi")) return juce::File(p);
        }
    }
    return {};
}
juce::String textInClipboard() {
    if (!IsClipboardFormatAvailable(CF_UNICODETEXT)) return {};
    const OpenedClipboard c;
    juce::String s;
    if (!c.ok) return s;
    if (auto h = GetClipboardData(CF_UNICODETEXT))
        if (auto* d = static_cast<const wchar_t*>(GlobalLock(h))) { s = juce::String(d, GlobalSize(h) / sizeof(wchar_t)); GlobalUnlock(h); }
    return s;
}
#else
#include <juce_gui_basics/juce_gui_basics.h>
juce::String textInClipboard() { return juce::SystemClipboard::getTextFromClipboard(); }
 #if ! JUCE_MAC        // see ClipboardFile_mac.mm
juce::File midiFileInClipboard() { return {}; }
 #endif
#endif
