#include "settings_window.h"

#include <commctrl.h>

#include <utility>

namespace {
constexpr wchar_t windowClass[] = L"MeltyCat.Settings";
constexpr DWORD windowStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN;
constexpr int clientWidth = 438;
constexpr int clientHeight = 188;

void AddChoice(HWND combo, const wchar_t* text) {
    SendMessageW(combo, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(text));
}

void Check(HWND control, bool checked) {
    SendMessageW(control, BM_SETCHECK, checked ? BST_CHECKED : BST_UNCHECKED, 0);
}

bool Checked(HWND control) {
    return SendMessageW(control, BM_GETCHECK, 0, 0) == BST_CHECKED;
}
} // namespace

SettingsWindow::SettingsWindow(TrayMenu& menu, std::function<void()> sizeChanged,
                               std::function<void()> languageChanged, std::function<void()> autoCheckEnabled)
    : menu_(menu), sizeChanged_(std::move(sizeChanged)), languageChanged_(std::move(languageChanged)),
      autoCheckEnabled_(std::move(autoCheckEnabled)) {}

SettingsWindow::~SettingsWindow() {
    if (window_) DestroyWindow(window_);
}

void SettingsWindow::Show() {
    if (!window_) {
        const INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_BAR_CLASSES};
        if (!InitCommonControlsEx(&controls)) return;
        const HINSTANCE instance = GetModuleHandleW(nullptr);
        const WNDCLASSW type{0, WindowProc, 0, 0, instance, nullptr, LoadCursorW(nullptr, IDC_ARROW),
                             GetSysColorBrush(COLOR_BTNFACE), nullptr, windowClass};
        if (!RegisterClassW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) return;

        returnTo_ = GetForegroundWindow();
        const auto monitor = MonitorFromWindow(returnTo_, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(monitor, &info)) return;
        const auto& work = info.rcWork;
        const int centerX = work.left + (work.right - work.left) / 2;
        const int centerY = work.top + (work.bottom - work.top) / 2;
        if (!CreateWindowExW(WS_EX_CONTROLPARENT, windowClass, L"", windowStyle, centerX, centerY,
                             clientWidth, clientHeight, nullptr, nullptr, instance, this)) return;

        const UINT dpi = GetDpiForWindow(window_);
        RECT bounds{0, 0, MulDiv(clientWidth, dpi, 96), MulDiv(clientHeight, dpi, 96)};
        AdjustWindowRectExForDpi(&bounds, windowStyle, FALSE, WS_EX_CONTROLPARENT, dpi);
        const LONG width = bounds.right - bounds.left, height = bounds.bottom - bounds.top;
        SetWindowPos(window_, nullptr, std::max(work.left, centerX - width / 2),
                     std::max(work.top, centerY - height / 2), width, height, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    Check(startup_, menu_.StartsWithWindows());
    RefreshUpdateCheck();
    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
}

bool SettingsWindow::HandleKey(MSG& message) const {
    return window_ && (message.hwnd == window_ || IsChild(window_, message.hwnd)) &&
           IsDialogMessageW(window_, &message) != FALSE;
}

bool SettingsWindow::CreateControls() {
    const auto control = [&](const wchar_t* kind, DWORD style) {
        return CreateWindowExW(0, kind, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style,
                               0, 0, 0, 0, window_, nullptr, GetModuleHandleW(nullptr), nullptr);
    };
    constexpr DWORD labelStyle = SS_RIGHT | SS_CENTERIMAGE | SS_NOPREFIX;
    constexpr DWORD comboStyle = WS_TABSTOP | WS_VSCROLL | CBS_DROPDOWNLIST;
    sizeLabel_ = control(WC_STATICW, labelStyle);
    slider_ = control(TRACKBAR_CLASSW, WS_TABSTOP | TBS_AUTOTICKS);
    percent_ = control(WC_STATICW, labelStyle);
    poofLabel_ = control(WC_STATICW, labelStyle);
    poof_ = control(WC_COMBOBOXW, comboStyle);
    languageLabel_ = control(WC_STATICW, labelStyle);
    language_ = control(WC_COMBOBOXW, comboStyle);
    startup_ = control(WC_BUTTONW, WS_TABSTOP | BS_AUTOCHECKBOX);
    automatically_ = control(WC_BUTTONW, WS_TABSTOP | BS_AUTOCHECKBOX);
    if (!sizeLabel_ || !slider_ || !percent_ || !poofLabel_ || !poof_ || !languageLabel_ ||
        !language_ || !startup_ || !automatically_) return false;

    constexpr int units = cat_size::sliderUnitsPerPercent;
    SendMessageW(slider_, TBM_SETRANGE, TRUE, MAKELPARAM(cat_size::minimum * units, cat_size::maximum * units));
    SendMessageW(slider_, TBM_SETTICFREQ, cat_size::tickSpacing * units, 0);
    SendMessageW(slider_, TBM_SETLINESIZE, 0, cat_size::step * units);
    SendMessageW(slider_, TBM_SETPAGESIZE, 0, cat_size::tickSpacing * units);
    for (std::size_t i = 0; i < TrayMenu::LanguageCount(); ++i) AddChoice(language_, TrayMenu::LanguageName(i));
    SendMessageW(language_, CB_SETCURSEL, menu_.SelectedLanguage(), 0);
    SendMessageW(language_, CB_SETMINVISIBLE, TrayMenu::LanguageCount(), 0);
    RefreshLabels();
    RefreshSize();
    return true;
}

void SettingsWindow::Layout() {
    const UINT dpi = GetDpiForWindow(window_);
    const auto px = [dpi](int value) { return MulDiv(value, dpi, 96); };
    const auto place = [&](HWND control, int x, int y, int width, int height) {
        MoveWindow(control, px(x), px(y), px(width), px(height), TRUE);
    };

    NONCLIENTMETRICSW metrics{sizeof(metrics)};
    const HFONT old = font_;
    font_ = SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)
        ? CreateFontIndirectW(&metrics.lfMessageFont) : nullptr;
    const HFONT font = font_ ? font_ : static_cast<HFONT>(GetStockObject(DEFAULT_GUI_FONT));
    for (const HWND item : {sizeLabel_, slider_, percent_, poofLabel_, poof_, languageLabel_, language_,
                            startup_, automatically_}) {
        SendMessageW(item, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
    if (old) DeleteObject(old);

    place(sizeLabel_, 14, 17, 125, 26);
    place(slider_, 149, 16, 228, 32);
    place(percent_, 381, 17, 39, 26);
    place(poofLabel_, 14, 55, 125, 24);
    place(poof_, 153, 55, 239, 140);
    place(languageLabel_, 14, 88, 125, 24);
    place(language_, 153, 88, 239, 330);
    place(startup_, 153, 121, 270, 22);
    place(automatically_, 153, 150, 270, 22);
}

void SettingsWindow::RefreshLabels() {
    const auto text = menu_.SettingsLabels();
    std::wstring title(text.menuTitle);
    title.pop_back(); // The tray label ends in a single ellipsis character.
    SetWindowTextW(window_, title.c_str());
    SetWindowTextW(sizeLabel_, (std::wstring(text.size) + text.colon).c_str());
    SetWindowTextW(poofLabel_, (std::wstring(text.poof) + text.colon).c_str());
    SetWindowTextW(languageLabel_, (std::wstring(text.language) + text.colon).c_str());
    SetWindowTextW(startup_, text.startup);
    SetWindowTextW(automatically_, text.automatically);
    SendMessageW(poof_, CB_RESETCONTENT, 0, 0);
    for (const auto mode : text.poofModes) AddChoice(poof_, mode);
    SendMessageW(poof_, CB_SETCURSEL, menu_.SelectedPoofMode(), 0);
}

void SettingsWindow::RefreshSize() {
    const int percent = menu_.CatSize();
    SetWindowTextW(percent_, (std::to_wstring(percent) + L"%").c_str());
    SendMessageW(slider_, TBM_SETPOS, TRUE, percent * cat_size::sliderUnitsPerPercent);
}

void SettingsWindow::RefreshUpdateCheck() {
    if (window_) Check(automatically_, menu_.AutoCheckUpdates());
}

LRESULT CALLBACK SettingsWindow::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        const auto self = static_cast<SettingsWindow*>(create->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    const auto self = reinterpret_cast<SettingsWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->OnMessage(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT SettingsWindow::OnMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE:
        if (!CreateControls()) return -1;
        Layout();
        return 0;
    case WM_DPICHANGED: {
        const auto& bounds = *reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window_, nullptr, bounds.left, bounds.top, bounds.right - bounds.left,
                     bounds.bottom - bounds.top, SWP_NOZORDER | SWP_NOACTIVATE);
        Layout();
        return 0;
    }
    case WM_HSCROLL:
        if (reinterpret_cast<HWND>(lParam) == slider_) {
            const auto raw = static_cast<int>(SendMessageW(slider_, TBM_GETPOS, 0, 0));
            const bool changed = menu_.PreviewCatSize(raw);
            RefreshSize();
            if (changed) sizeChanged_();
            if (LOWORD(wParam) != TB_THUMBTRACK) menu_.SaveCatSize();
        }
        return 0;
    case WM_COMMAND: {
        const auto control = reinterpret_cast<HWND>(lParam);
        if (control == language_ && HIWORD(wParam) == CBN_SELCHANGE) {
            const auto index = SendMessageW(language_, CB_GETCURSEL, 0, 0);
            if (index != CB_ERR && menu_.SetLanguage(static_cast<std::size_t>(index))) {
                RefreshLabels();
                languageChanged_();
            }
        } else if (control == poof_ && HIWORD(wParam) == CBN_SELCHANGE) {
            const auto index = SendMessageW(poof_, CB_GETCURSEL, 0, 0);
            if (index != CB_ERR) menu_.SetPoofMode(static_cast<std::size_t>(index));
        } else if (control == startup_ && HIWORD(wParam) == BN_CLICKED) {
            menu_.SetStartsWithWindows(Checked(startup_));
            Check(startup_, menu_.StartsWithWindows());
        } else if (control == automatically_ && HIWORD(wParam) == BN_CLICKED) {
            const bool enabled = Checked(automatically_);
            menu_.SetAutoCheckUpdates(enabled);
            if (enabled) autoCheckEnabled_();
        } else if (!control && LOWORD(wParam) == IDCANCEL) {
            SendMessageW(window_, WM_CLOSE, 0, 0);
        }
        return 0;
    }
    case WM_CLOSE:
        if (GetForegroundWindow() == window_ && IsWindow(returnTo_)) SetForegroundWindow(returnTo_);
        DestroyWindow(window_);
        return 0;
    case WM_DESTROY:
        menu_.SaveCatSize();
        return 0;
    case WM_NCDESTROY: {
        const HWND window = std::exchange(window_, nullptr);
        if (font_) DeleteObject(std::exchange(font_, nullptr));
        return DefWindowProcW(window, message, wParam, lParam);
    }
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}
