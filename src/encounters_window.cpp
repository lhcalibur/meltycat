#include "encounters_window.h"
#include "clipboard.h"
#include "skin_resources.h"

#include <winrt/base.h>

#include <algorithm>
#include <utility>

namespace {

constexpr UINT_PTR statusTimer = 1;
constexpr UINT_PTR copyTimer = 2;
constexpr UINT copiedDurationMs = 2000;

std::wstring Substitute(std::wstring text, std::wstring_view key, std::wstring_view value) {
    if (const auto at = text.find(key); at != text.npos) text.replace(at, key.size(), value);
    return text;
}

std::wstring_view ToolName(std::wstring_view source) {
    if (source == L"claude-code") return L"Claude Code";
    if (source == L"codex") return L"Codex";
    return source;
}

std::wstring GuestText(const EncountersText& text, const encounters::VisitStatus& status) {
    using Kind = encounters::VisitStatus::Kind;
    switch (status.kind) {
    case Kind::Off: return text.off;
    case Kind::IdleGuest: return text.idleGuest;
    case Kind::SignalGuest: return Substitute(text.signalGuest, L"{tool}", ToolName(status.guestSource));
    case Kind::On: return text.on;
    }
    return {};
}

std::wstring SignalText(const EncountersText& text, const encounters::VisitStatus& status) {
    if (status.lastSignalSource.empty()) return text.noSignal;
    const auto minutes = status.lastSignalAge.count();
    const auto when = minutes == 0 ? text.justNow : Substitute(text.minutesAgo, L"{n}", std::to_wstring(minutes));
    return Substitute(Substitute(text.lastSignal, L"{tool}", ToolName(status.lastSignalSource)), L"{when}", when);
}

void PaintIcon(const DRAWITEMSTRUCT& item) {
    const auto& rect = item.rcItem;
    FillRect(item.hDC, &rect, GetSysColorBrush(COLOR_BTNFACE));
    const auto width = static_cast<float>(rect.right - rect.left);
    const auto height = static_cast<float>(rect.bottom - rect.top);
    const float scale = std::min(width / 36, height / 23);
    Gdiplus::Graphics graphics(item.hDC);
    graphics.TranslateTransform(rect.left + (width - 30 * scale) / 2,
                                rect.top + (height - 18 * scale) / 2);
    graphics.ScaleTransform(scale, scale);
    const auto edge = GetSysColor(COLOR_3DSHADOW);
    Gdiplus::Pen ledge(Gdiplus::Color(GetRValue(edge), GetGValue(edge), GetBValue(edge)), 0.4f);
    graphics.DrawLine(&ledge, -2.0f, 18.0f, 32.0f, 18.0f);
    encounters::DrawCrabIcon(graphics);
}

} // namespace

EncountersWindow::EncountersWindow(TrayMenu& menu, const encounters::Runtime& runtime,
                                   std::function<void(bool)> changed)
    : menu_(menu), runtime_(runtime), changed_(std::move(changed)) {}

EncountersWindow::~EncountersWindow() {
    if (window_) DestroyWindow(window_);
}

void EncountersWindow::Show() {
    if (!window_) {
        returnTo_ = GetForegroundWindow();
        const auto monitor = MonitorFromWindow(returnTo_, MONITOR_DEFAULTTONEAREST);
        window_ = CreateDialogParamW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(ID_ENCOUNTERS_DIALOG), nullptr,
                                     DialogProc, reinterpret_cast<LPARAM>(this));
        if (!window_) return;
        MONITORINFO info{sizeof(info)};
        RECT rect{};
        if (GetMonitorInfoW(monitor, &info) && GetWindowRect(window_, &rect)) {
            const auto& work = info.rcWork;
            const auto x = work.left + std::max(0L, (work.right - work.left - (rect.right - rect.left)) / 2);
            const auto y = work.top + std::max(0L, (work.bottom - work.top - (rect.bottom - rect.top)) / 2);
            SetWindowPos(window_, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
    Refresh();
    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
}

void EncountersWindow::Refresh() {
    if (!window_) return;
    const auto& text = menu_.EncountersLabels();
    SetWindowTextW(window_, text.title);
    SetDlgItemTextW(window_, ID_ENCOUNTERS_ENABLED, text.enable);
    SetDlgItemTextW(window_, ID_ENCOUNTERS_GUEST, text.guest);
    SetDlgItemTextW(window_, ID_ENCOUNTERS_DESCRIPTION, text.description);
    CheckDlgButton(window_, ID_ENCOUNTERS_ENABLED, menu_.EncountersEnabled() ? BST_CHECKED : BST_UNCHECKED);
    RefreshCopyLabel();
    RefreshStatus();
}

void EncountersWindow::RefreshCopyLabel() {
    const auto& text = menu_.EncountersLabels();
    SetDlgItemTextW(window_, ID_ENCOUNTERS_COPY, GetTickCount64() < copiedUntil_ ? text.copied : text.copyGuide);
}

void EncountersWindow::CopyGuide() {
    const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(ID_ENCOUNTERS_GUIDE), RT_RCDATA);
    if (!resource) return;
    const auto data = LoadResource(nullptr, resource);
    const auto bytes = data ? static_cast<const char*>(LockResource(data)) : nullptr;
    const auto size = SizeofResource(nullptr, resource);
    if (!bytes || !size) return;
    try {
        const auto guide = winrt::to_hstring(std::string_view(bytes, size));
        if (CopyPlainText(window_, guide)) {
            copiedUntil_ = GetTickCount64() + copiedDurationMs;
            SetTimer(window_, copyTimer, copiedDurationMs, nullptr);
            RefreshCopyLabel();
        }
    } catch (const winrt::hresult_error&) {
        return;
    }
}

void EncountersWindow::RefreshStatus() {
    const auto& text = menu_.EncountersLabels();
    const auto status = runtime_.Status(encounters::Clock::now());
    SetDlgItemTextW(window_, ID_ENCOUNTERS_STATUS, GuestText(text, status).c_str());
    const bool enabled = status.kind != encounters::VisitStatus::Kind::Off;
    const auto signal = enabled ? SignalText(text, status) : std::wstring{};
    SetDlgItemTextW(window_, ID_ENCOUNTERS_SIGNAL_STATUS, signal.c_str());
    ShowWindow(GetDlgItem(window_, ID_ENCOUNTERS_SIGNAL_STATUS), enabled ? SW_SHOWNA : SW_HIDE);
}

bool EncountersWindow::HandleKey(MSG& message) const {
    return window_ && (message.hwnd == window_ || IsChild(window_, message.hwnd)) &&
           IsDialogMessageW(window_, &message);
}

INT_PTR CALLBACK EncountersWindow::DialogProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_INITDIALOG) {
        SetWindowLongPtrW(window, DWLP_USER, lParam);
        SetTimer(window, statusTimer, 2000, nullptr);
        return TRUE;
    }
    const auto self = reinterpret_cast<EncountersWindow*>(GetWindowLongPtrW(window, DWLP_USER));
    if (!self) return FALSE;
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_ENCOUNTERS_COPY && HIWORD(wParam) == BN_CLICKED) {
            self->CopyGuide();
            return TRUE;
        }
        if (LOWORD(wParam) == ID_ENCOUNTERS_ENABLED && HIWORD(wParam) == BN_CLICKED) {
            self->changed_(IsDlgButtonChecked(window, ID_ENCOUNTERS_ENABLED) == BST_CHECKED);
            self->RefreshStatus();
            return TRUE;
        }
        if (LOWORD(wParam) == IDCANCEL) {
            SendMessageW(window, WM_CLOSE, 0, 0);
            return TRUE;
        }
        break;
    case WM_TIMER:
        if (wParam == statusTimer) self->RefreshStatus();
        if (wParam == copyTimer && GetTickCount64() >= self->copiedUntil_) {
            KillTimer(window, copyTimer);
            self->RefreshCopyLabel();
        }
        return TRUE;
    case WM_DRAWITEM:
        if (wParam == ID_ENCOUNTERS_ICON) {
            PaintIcon(*reinterpret_cast<const DRAWITEMSTRUCT*>(lParam));
            return TRUE;
        }
        break;
    case WM_CLOSE:
        if (GetForegroundWindow() == window && IsWindow(self->returnTo_)) SetForegroundWindow(self->returnTo_);
        DestroyWindow(window);
        return TRUE;
    case WM_NCDESTROY:
        self->copiedUntil_ = 0;
        self->window_ = nullptr;
        break;
    }
    return FALSE;
}
