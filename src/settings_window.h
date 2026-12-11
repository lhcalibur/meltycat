#pragma once

#include "tray_menu.h"

#include <functional>

class SettingsWindow {
public:
    SettingsWindow(TrayMenu& menu, std::function<void()> sizeChanged, std::function<void()> languageChanged,
                   std::function<void()> autoCheckEnabled);
    ~SettingsWindow();

    void Show();
    void RefreshUpdateCheck();
    bool HandleKey(MSG& message) const;

private:
    static LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam);
    LRESULT OnMessage(UINT message, WPARAM wParam, LPARAM lParam);
    bool CreateControls();
    void Layout();
    void RefreshLabels();
    void RefreshSize();

    TrayMenu& menu_;
    std::function<void()> sizeChanged_, languageChanged_, autoCheckEnabled_;
    HWND window_ = nullptr, returnTo_ = nullptr;
    HWND sizeLabel_ = nullptr, slider_ = nullptr, percent_ = nullptr;
    HWND poofLabel_ = nullptr, poof_ = nullptr, languageLabel_ = nullptr, language_ = nullptr;
    HWND startup_ = nullptr, automatically_ = nullptr;
    HFONT font_ = nullptr;
};
