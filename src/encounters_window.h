#pragma once

#include "encounters.h"
#include "tray_menu.h"

#include <functional>

class EncountersWindow {
public:
    EncountersWindow(TrayMenu& menu, const encounters::Runtime& runtime, std::function<void(bool)> changed);
    ~EncountersWindow();

    HWND Handle() const { return window_; }
    void Show();
    void Refresh();
    bool HandleKey(MSG& message) const;

private:
    static INT_PTR CALLBACK DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    void RefreshStatus();
    void RefreshCopyLabel();
    void CopyGuide();

    TrayMenu& menu_;
    const encounters::Runtime& runtime_;
    std::function<void(bool)> changed_;
    HWND window_ = nullptr;
    HWND returnTo_ = nullptr;
    ULONGLONG copiedUntil_ = 0;
};
