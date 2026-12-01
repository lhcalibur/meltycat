#pragma once

#include <windows.h>

#include <cstring>
#include <string_view>

inline bool CopyPlainText(HWND window, std::wstring_view text) {
    const auto bytes = text.size() * sizeof(wchar_t);
    const auto data = GlobalAlloc(GMEM_MOVEABLE, bytes + sizeof(wchar_t));
    if (!data) return false;
    const auto memory = static_cast<wchar_t*>(GlobalLock(data));
    if (!memory) {
        GlobalFree(data);
        return false;
    }
    if (bytes) std::memcpy(memory, text.data(), bytes);
    memory[text.size()] = L'\0';
    GlobalUnlock(data);
    bool copied = false;
    if (OpenClipboard(window)) {
        copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data);
        CloseClipboard();
    }
    if (!copied) GlobalFree(data);
    return copied;
}
