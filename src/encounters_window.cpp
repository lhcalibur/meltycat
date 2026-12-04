#include "encounters_window.h"
#include "clipboard.h"
#include "skin_resources.h"

#include <commctrl.h>
#include <commdlg.h>
#include <ole2.h>
#include <shellapi.h>
#include <windowsx.h>
#include <winrt/base.h>

#include <algorithm>
#include <utility>

#include <initguid.h>
#include <oleacc.h>

namespace {

constexpr wchar_t windowClass[] = L"MeltyCat.Encounters";
constexpr UINT_PTR statusTimer = 1, copyTimer = 2;
constexpr UINT copiedDurationMs = 2000;
constexpr UINT overDropMessage = WM_APP + 1, importDropMessage = WM_APP + 2;
constexpr int chooseId = 301, pasteId = 302;
constexpr int crabRowHeight = 138, scriptedRowHeight = 106;

struct Labels {
    const wchar_t *intro, *builtIn, *trash, *tryPlay, *remove, *removeConfirm, *removed,
                  *update, *cancel, *updateConfirm, *imported, *refused, *dropHint;
};
constexpr Labels english{
    L"Little things that happen to your cat on the desktop. Each can be switched on or off.",
    L"Built in", L"When you move a file to the Recycle Bin", L"Try", L"Remove", L"Remove “{name}”?",
    L"Removed “{name}”", L"Update", L"Cancel", L"Update “{name}” to {version}?", L"Imported “{name}”",
    L"Couldn't import", L"Drop an encounter file here, or paste its text"
};
constexpr Labels chinese{
    L"小猫在桌面上会遇到的小事。每件可以单独开关。", L"内置", L"把文件移到回收站时", L"试一下", L"卸载",
    L"卸载「{name}」？", L"已卸载「{name}」", L"更新", L"取消", L"用 {version} 更新「{name}」？",
    L"已导入「{name}」", L"无法导入", L"把际遇文件拖到这里，或粘贴它的内容"
};

const Labels& Text(const TrayMenu& menu) { return menu.Language() == L"zh-CN" ? chinese : english; }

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

std::filesystem::path DroppedFile(HDROP drop) {
    if (DragQueryFileW(drop, 0xffffffff, nullptr, 0) != 1) return {};
    const auto length = DragQueryFileW(drop, 0, nullptr, 0);
    if (!length || length >= 32768) return {};
    std::wstring path(length + 1, L'\0');
    if (DragQueryFileW(drop, 0, path.data(), length + 1) != length) return {};
    path.resize(length);
    return path;
}

class FileDrop final : public IDropTarget {
public:
    FileDrop(HWND window, std::function<void(std::filesystem::path)> import)
        : window_(window), import_(std::move(import)) {}

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** result) override {
        if (!result) return E_POINTER;
        *result = nullptr;
        if (iid != IID_IUnknown && iid != IID_IDropTarget) return E_NOINTERFACE;
        *result = static_cast<IDropTarget*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override {
        const auto refs = --refs_;
        if (!refs) delete this;
        return refs;
    }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* object, DWORD keys, POINTL point, DWORD* effect) override {
        const auto drop = Read(object);
        acceptable_ = encounters::IsEncounterFile(drop);
        return DragOver(keys, point, effect);
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD, POINTL, DWORD* effect) override {
        *effect = acceptable_ ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
        SendMessageW(window_, overDropMessage, *effect != DROPEFFECT_NONE, 0);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        SendMessageW(window_, overDropMessage, FALSE, 0);
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* object, DWORD, POINTL, DWORD* effect) override {
        DragLeave();
        auto file = Read(object);
        *effect = encounters::IsEncounterFile(file) ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
        if (*effect) import_(std::move(file));
        return S_OK;
    }

private:
    static std::filesystem::path Read(IDataObject* object) {
        FORMATETC format{CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
        STGMEDIUM medium{};
        if (!object || FAILED(object->GetData(&format, &medium))) return {};
        const auto file = DroppedFile(static_cast<HDROP>(medium.hGlobal));
        ReleaseStgMedium(&medium);
        return file;
    }

    HWND window_;
    std::function<void(std::filesystem::path)> import_;
    ULONG refs_ = 1;
    bool acceptable_ = false;
};

struct ChildPlacement {
    HWND window;
    int x, y, width, height;
};

void SetChildPositions(const std::vector<ChildPlacement>& controls) {
    constexpr UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW | SWP_NOCOPYBITS;
    if (controls.empty()) return;
    auto batch = BeginDeferWindowPos(static_cast<int>(controls.size()));
    for (const auto& control : controls) {
        if (!batch) break;
        batch = DeferWindowPos(batch, control.window, nullptr, control.x, control.y,
                               control.width, control.height, flags);
    }
    if (batch && EndDeferWindowPos(batch)) return;
    for (const auto& control : controls) {
        SetWindowPos(control.window, nullptr, control.x, control.y, control.width, control.height, flags);
    }
}

void PaintIcon(const DRAWITEMSTRUCT& item, const encounters::EncounterFile& entry) {
    const auto& rect = item.rcItem;
    FillRect(item.hDC, &rect, GetSysColorBrush(COLOR_WINDOW));
    const auto width = static_cast<float>(rect.right - rect.left);
    const auto height = static_cast<float>(rect.bottom - rect.top);
    Gdiplus::Graphics graphics(item.hDC);
    graphics.TranslateTransform(rect.left + width / 2, rect.top + height / 2);
    if (entry.crab) {
        const float scale = std::min(width / 36, height / 23);
        graphics.ScaleTransform(scale, scale);
        graphics.TranslateTransform(-15, -9);
        encounters::DrawCrabIcon(graphics);
    } else if (const auto& asset = entry.scripted->asset) {
        const float scale = 0.8f * std::min(width / asset->width, height / asset->height);
        graphics.ScaleTransform(scale, scale);
        encounters::DrawVectorAsset(graphics, *asset, {0, 0, 1});
    } else {
        graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
        Gdiplus::SolidBrush brush(Gdiplus::Color(160, 119, 106, 96));
        const auto diameter = std::min(width, height) / 3;
        graphics.FillEllipse(&brush, -diameter / 2, -diameter / 2, diameter, diameter);
    }
}

bool Confirm(HWND owner, const wchar_t* title, const std::wstring& prompt,
             const wchar_t* accept, const wchar_t* cancel) {
    const TASKDIALOG_BUTTON buttons[]{{IDOK, accept}, {IDCANCEL, cancel}};
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof(dialog);
    dialog.hwndParent = owner;
    dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
    dialog.pszWindowTitle = title;
    dialog.pszMainInstruction = prompt.c_str();
    dialog.cButtons = static_cast<UINT>(std::size(buttons));
    dialog.pButtons = buttons;
    dialog.nDefaultButton = IDCANCEL;
    int selected = IDCANCEL;
    return SUCCEEDED(TaskDialogIndirect(&dialog, &selected, nullptr, nullptr)) && selected == IDOK;
}

} // namespace

EncountersWindow::EncountersWindow(TrayMenu& menu, const encounters::Runtime& runtime, encounters::Library& library,
                                   std::function<void()> changed, std::function<void(std::wstring_view)> cancel,
                                   std::function<void(encounters::InstalledEncounter)> tryPlay)
    : menu_(menu), runtime_(runtime), library_(library), changed_(std::move(changed)), cancel_(std::move(cancel)),
      tryPlay_(std::move(tryPlay)) {}

EncountersWindow::~EncountersWindow() {
    if (window_) DestroyWindow(window_);
}

void EncountersWindow::Show(const std::filesystem::path& file) {
    if (confirming_) return;
    if (!window_) {
        returnTo_ = GetForegroundWindow();
        const auto instance = GetModuleHandleW(nullptr);
        const WNDCLASSW type{0, WindowProc, 0, 0, instance, nullptr, LoadCursorW(nullptr, IDC_ARROW),
                             GetSysColorBrush(COLOR_BTNFACE), nullptr, windowClass};
        RegisterClassW(&type);
        const auto monitor = MonitorFromWindow(returnTo_, MONITOR_DEFAULTTONEAREST);
        MONITORINFO info{sizeof(info)};
        if (!GetMonitorInfoW(monitor, &info)) return;
        const auto& work = info.rcWork;
        UINT dpi = returnTo_ ? GetDpiForWindow(returnTo_) : GetDpiForSystem();
        if (!dpi) dpi = 96;
        const auto width = std::min(work.right - work.left, static_cast<LONG>(MulDiv(570, dpi, 96)));
        const auto height = std::min(work.bottom - work.top, static_cast<LONG>(MulDiv(460, dpi, 96)));
        CreateWindowExW(WS_EX_CONTROLPARENT, windowClass, menu_.EncountersLabels().title,
                        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN,
                        work.left + (work.right - work.left - width) / 2,
                        work.top + (work.bottom - work.top - height) / 2, width, height,
                        nullptr, nullptr, instance, this);
        if (!window_) return;
        ole_ = SUCCEEDED(OleInitialize(nullptr));
        if (ole_) {
            const auto target = new FileDrop(window_, [this](std::filesystem::path path) {
                pendingDrop_ = std::move(path);
                PostMessageW(window_, importDropMessage, 0, 0);
            });
            dropRegistered_ = SUCCEEDED(RegisterDragDrop(window_, target));
            target->Release();
        }
        if (!dropRegistered_) DragAcceptFiles(window_, TRUE);
        Refresh();
    }
    ShowWindow(window_, SW_SHOW);
    SetForegroundWindow(window_);
    if (!file.empty()) ImportFile(file);
}

void EncountersWindow::Refresh() {
    if (!window_) return;
    SetWindowTextW(window_, menu_.EncountersLabels().title);
    SetWindowTextW(intro_, Text(menu_).intro);
    SetWindowTextW(hint_, Text(menu_).dropHint);
    SetWindowTextW(choose_, menu_.Text().chooseFile);
    SetWindowTextW(paste_, menu_.Text().paste);
    BuildRows();
}

void EncountersWindow::BuildRows() {
    while (const auto child = GetWindow(list_, GW_CHILD)) DestroyWindow(child);
    rows_.clear();
    const auto language = menu_.Language();
    const auto label = Text(menu_);
    auto entries = library_.Entries();
    std::stable_sort(entries.begin(), entries.end(), [&](const auto& a, const auto& b) {
        const auto rank = [](std::wstring_view id) { return id == L"crab" ? 0 : id == L"paper-ball" ? 1 : 2; };
        const auto ar = rank(a->metadata.id), br = rank(b->metadata.id);
        if (ar != br) return ar < br;
        if (ar < 2) return false;
        const auto left = a->metadata.Name(language), right = b->metadata.Name(language);
        return CompareStringEx(language.c_str(), NORM_IGNORECASE, left.data(), static_cast<int>(left.size()),
                               right.data(), static_cast<int>(right.size()), nullptr, nullptr, 0) == CSTR_LESS_THAN;
    });
    const auto control = [&](const wchar_t* kind, std::wstring_view text, DWORD style = 0) {
        auto item = CreateWindowExW(0, kind, std::wstring(text).c_str(), WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style,
                                    0, 0, 0, 0, list_, nullptr, nullptr, nullptr);
        SendMessageW(item, WM_SETFONT, reinterpret_cast<WPARAM>(font_ ? font_ : GetStockObject(DEFAULT_GUI_FONT)),
                     FALSE);
        return item;
    };
    winrt::com_ptr<IAccPropServices> accessibility;
    CoCreateInstance(CLSID_AccPropServices, nullptr, CLSCTX_INPROC_SERVER,
                     IID_PPV_ARGS(accessibility.put()));
    int top = 0;
    for (const auto& entry : entries) {
        const auto& meta = entry->metadata;
        const bool crab = static_cast<bool>(entry->crab);
        const bool builtIn = crab || meta.id == L"paper-ball";
        Row row{};
        row.entry = entry;
        row.top = top;
        row.title = control(L"STATIC", meta.Name(language), SS_NOPREFIX | SS_ENDELLIPSIS);
        if (titleFont_) SendMessageW(row.title, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont_), FALSE);
        row.icon = control(L"STATIC", L"", SS_OWNERDRAW);
        row.toggle = control(L"BUTTON", L"", BS_AUTOCHECKBOX | WS_TABSTOP | BS_NOTIFY);
        if (accessibility) {
            const std::wstring name(meta.Name(language));
            accessibility->SetHwndPropStr(row.toggle, static_cast<DWORD>(OBJID_CLIENT), CHILDID_SELF,
                                          PROPID_ACC_NAME, name.c_str());
        }
        row.by = control(L"STATIC", builtIn ? std::wstring(label.builtIn) : meta.author + L" · " + meta.version,
                         SS_NOPREFIX | SS_ENDELLIPSIS);
        row.description = control(L"STATIC", meta.Description(language), SS_NOPREFIX);
        if (crab) {
            row.status = control(L"STATIC", L"", SS_NOPREFIX);
            row.signal = control(L"STATIC", L"", SS_NOPREFIX);
            row.guide = control(L"BUTTON", L"", WS_TABSTOP | BS_NOTIFY);
        } else {
            row.trigger = control(L"STATIC", label.trash, SS_NOPREFIX);
            row.attempt = control(L"BUTTON", label.tryPlay, WS_TABSTOP | BS_NOTIFY);
            EnableWindow(row.attempt, tryAvailable_);
        }
        if (!builtIn) {
            row.update = control(L"BUTTON", label.update, WS_TABSTOP | BS_NOTIFY);
            row.remove = control(L"BUTTON", label.remove, WS_TABSTOP | BS_NOTIFY);
        }
        const bool on = crab ? menu_.EncountersEnabled() : library_.Enabled(meta.id);
        SendMessageW(row.toggle, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
        rows_.push_back(std::move(row));
        top += crab ? crabRowHeight : scriptedRowHeight;
    }
    Layout();
    RefreshCopyLabel();
    RefreshStatus();
}

void EncountersWindow::SetTryAvailable(bool available) {
    if (tryAvailable_ == available) return;
    tryAvailable_ = available;
    for (const auto& row : rows_) if (row.attempt) EnableWindow(row.attempt, available);
}

void EncountersWindow::RefreshFont() {
    const auto previous = font_, previousTitle = titleFont_;
    const auto dpi = GetDpiForWindow(window_);
    NONCLIENTMETRICSW metrics{sizeof(metrics)};
    font_ = SystemParametersInfoForDpi(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0, dpi)
        ? CreateFontIndirectW(&metrics.lfMessageFont) : nullptr;
    const auto font = font_ ? font_ : GetStockObject(DEFAULT_GUI_FONT);
    auto title = metrics.lfMessageFont;
    title.lfWeight = FW_SEMIBOLD;
    titleFont_ = font_ ? CreateFontIndirectW(&title) : nullptr;
    for (const auto control : {intro_, hint_, choose_, paste_, status_}) {
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
    }
    for (const auto& row : rows_) {
        SendMessageW(row.title, WM_SETFONT, reinterpret_cast<WPARAM>(titleFont_ ? titleFont_ : font), FALSE);
        for (const auto control : {row.toggle, row.by, row.description, row.trigger, row.attempt,
                                   row.update, row.remove, row.status, row.signal, row.guide}) {
            if (control) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
        }
    }
    if (previous) DeleteObject(previous);
    if (previousTitle) DeleteObject(previousTitle);
}

void EncountersWindow::Layout() {
    if (!list_) return;
    RECT bounds{};
    GetClientRect(window_, &bounds);
    const UINT dpi = GetDpiForWindow(window_);
    const auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
    const auto width = std::max(0L, bounds.right - px(36));
    const int dropTop = std::max(px(86), static_cast<int>(bounds.bottom) - px(116));
    dropBox_ = {px(18), dropTop, bounds.right - px(18), dropTop + px(73)};
    SetChildPositions({
        {intro_, px(18), px(12), static_cast<int>(width), px(38)},
        {list_, px(18), px(48), static_cast<int>(width), dropTop - px(55)},
        {hint_, px(28), dropTop + px(7), std::max(0, static_cast<int>(width) - px(18)), px(22)},
        {choose_, px(28), dropTop + px(34), px(130), px(29)},
        {paste_, px(166), dropTop + px(34), px(105), px(29)},
        {status_, px(18), dropTop + px(80), static_cast<int>(width), px(35)},
    });
    LayoutRows();
    RedrawWindow(window_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
}

void EncountersWindow::LayoutRows() {
    RECT bounds{};
    GetClientRect(list_, &bounds);
    const UINT dpi = GetDpiForWindow(window_);
    const auto px = [dpi](int x) { return MulDiv(x, dpi, 96); };
    const int content = rows_.empty() ? 0 : px(rows_.back().top +
        (rows_.back().entry->crab ? crabRowHeight : scriptedRowHeight));
    scroll_ = std::clamp(scroll_, 0, std::max(0, content - static_cast<int>(bounds.bottom)));
    SCROLLINFO state{sizeof(state), SIF_RANGE | SIF_PAGE | SIF_POS, 0, std::max(0, content - 1),
                     static_cast<UINT>(bounds.bottom), scroll_, 0};
    SetScrollInfo(list_, SB_VERT, &state, FALSE);
    GetClientRect(list_, &bounds);
    const auto language = menu_.Language();
    const HDC dc = GetDC(list_);
    const auto old = dc && titleFont_ ? SelectObject(dc, titleFont_) : nullptr;
    std::vector<ChildPlacement> controls;
    controls.reserve(rows_.size() * 9);
    for (const auto& row : rows_) {
        const auto place = [&](HWND control, int x, int y, int width, int height) {
            if (control) controls.push_back({control, x, px(row.top + y) - scroll_, std::max(0, width), px(height)});
        };
        const int right = bounds.right - px(12);
        const int textX = px(76), switchX = right - px(22), actionX = switchX - px(75);
        const int textRight = row.attempt ? actionX - px(10) : switchX - px(12);
        const int textWidth = std::max(0, textRight - textX);
        const auto name = row.entry->metadata.Name(language);
        SIZE size{px(120), 0};
        if (dc) GetTextExtentPoint32W(dc, name.data(), static_cast<int>(name.size()), &size);
        const int titleWidth = std::min(static_cast<int>(size.cx) + px(3), 3 * textWidth / 5);
        const int tagX = textX + titleWidth + px(5);
        place(row.icon, px(13), 22, px(48), 48);
        place(row.title, textX, 11, titleWidth, 20);
        place(row.by, tagX, 11, textRight - tagX, 20);
        place(row.description, textX, 34, textWidth, 43);
        place(row.toggle, switchX, row.guide ? 49 : 40, px(22), 23);
        if (row.guide) {
            place(row.status, textX, 78, textWidth, 18);
            place(row.signal, textX, 95, textWidth, 18);
            place(row.guide, textX, 113, px(164), 21);
        } else {
            place(row.trigger, textX, 79, textWidth, 24);
            place(row.attempt, actionX, row.remove ? 9 : 38, px(67), 24);
            place(row.update, actionX, 39, px(67), 24);
            place(row.remove, actionX, 69, px(67), 24);
        }
    }
    if (old) SelectObject(dc, old);
    if (dc) ReleaseDC(list_, dc);
    // Preserve no pixels from the old rows. Repaint the viewport and its controls after every move is in place.
    SetChildPositions(controls);
    RedrawWindow(list_, nullptr, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_FRAME);
}

void EncountersWindow::Scroll(int position) {
    if (scroll_ == position) return;
    scroll_ = position;
    LayoutRows();
}

LRESULT CALLBACK EncountersWindow::ListProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam,
                                           UINT_PTR, DWORD_PTR context) {
    const auto self = reinterpret_cast<EncountersWindow*>(context);
    switch (message) {
    case WM_ERASEBKGND:
        return TRUE;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        const auto dc = BeginPaint(window, &paint);
        self->PaintList(dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_PRINTCLIENT:
        self->PaintList(reinterpret_cast<HDC>(wParam));
        return 0;
    case WM_COMMAND:
    case WM_DRAWITEM:
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN:
    case WM_VSCROLL:
    case WM_MOUSEWHEEL:
        return SendMessageW(GetParent(window), message, wParam, lParam);
    }
    return DefSubclassProc(window, message, wParam, lParam);
}

void EncountersWindow::PaintList(HDC dc) const {
    RECT bounds{};
    GetClientRect(list_, &bounds);
    FillRect(dc, &bounds, GetSysColorBrush(COLOR_WINDOW));
    const UINT dpi = GetDpiForWindow(window_);
    for (const auto& row : rows_) {
        if (row.top == 0) continue;
        const int y = MulDiv(row.top, dpi, 96) - scroll_;
        if (y < 0 || y >= bounds.bottom) continue;
        const RECT line{MulDiv(76, dpi, 96), y, bounds.right, y + 1};
        FillRect(dc, &line, GetSysColorBrush(COLOR_3DSHADOW));
    }
}

void EncountersWindow::Paint() {
    PAINTSTRUCT paint{};
    const auto dc = BeginPaint(window_, &paint);
    if (dragOver_) {
        FillRect(dc, &dropBox_, GetSysColorBrush(COLOR_HIGHLIGHT));
        auto outline = dropBox_;
        InflateRect(&outline, -1, -1);
        FrameRect(dc, &outline, GetSysColorBrush(COLOR_HIGHLIGHTTEXT));
    } else {
        const auto pen = CreatePen(PS_DASH, 1, GetSysColor(COLOR_3DSHADOW));
        const auto oldPen = SelectObject(dc, pen);
        const auto oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        Rectangle(dc, dropBox_.left, dropBox_.top, dropBox_.right, dropBox_.bottom);
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
    }
    EndPaint(window_, &paint);
}

void EncountersWindow::RefreshCopyLabel() {
    const auto& text = menu_.EncountersLabels();
    for (const auto& row : rows_) {
        if (row.guide) SetWindowTextW(row.guide, GetTickCount64() < copiedUntil_ ? text.copied : text.copyGuide);
    }
}

void EncountersWindow::CopyGuide() {
    const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(ID_ENCOUNTERS_GUIDE), RT_RCDATA);
    if (!resource) return;
    const auto data = LoadResource(nullptr, resource);
    const auto bytes = data ? static_cast<const char*>(LockResource(data)) : nullptr;
    if (!bytes) return;
    const auto guide = winrt::to_hstring(std::string_view(bytes, SizeofResource(nullptr, resource)));
    if (CopyPlainText(window_, guide)) {
        copiedUntil_ = GetTickCount64() + copiedDurationMs;
        SetTimer(window_, copyTimer, copiedDurationMs, nullptr);
        RefreshCopyLabel();
    }
}

void EncountersWindow::RefreshStatus() {
    const auto& text = menu_.EncountersLabels();
    const auto status = runtime_.Status(encounters::Clock::now());
    for (const auto& row : rows_) {
        if (!row.status) continue;
        SetWindowTextW(row.status, GuestText(text, status).c_str());
        const bool enabled = status.kind != encounters::VisitStatus::Kind::Off;
        SetWindowTextW(row.signal, enabled ? SignalText(text, status).c_str() : L"");
    }
}

void EncountersWindow::ChooseFile(std::wstring_view updateId) {
    std::wstring path(32768, L'\0');
    const std::wstring target(updateId);
    OPENFILENAMEW dialog{sizeof(dialog)};
    dialog.hwndOwner = window_;
    dialog.lpstrFilter = L"meltycat encounter (*.meltyencounter)\0*.meltyencounter\0";
    dialog.lpstrFile = path.data();
    dialog.nMaxFile = static_cast<DWORD>(path.size());
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&dialog)) ImportFile(path.c_str(), target);
}

void EncountersWindow::ImportFile(const std::filesystem::path& file, std::wstring_view updateId) {
    std::wstring reason;
    if (const auto bytes = encounters::ReadEncounterFile(file, reason)) ImportText(*bytes, updateId);
    else Refused(reason);
}

void EncountersWindow::ImportText(std::string_view bytes, std::wstring_view updateId) {
    if (confirming_) return;
    std::wstring reason;
    const auto entry = encounters::ParseEncounter(bytes, reason);
    if (!entry) {
        Refused(reason);
        return;
    }
    const auto& id = entry->metadata.id;
    if (!updateId.empty() && updateId != id) {
        Refused(L"id: the file belongs to a different encounter");
        return;
    }
    const auto current = library_.Find(id);
    const auto language = menu_.Language();
    const auto& label = Text(menu_);
    if (current) {
        const auto prompt = Substitute(Substitute(label.updateConfirm, L"{name}", current->metadata.Name(language)),
                                       L"{version}", entry->metadata.version);
        confirming_ = true;
        const bool accepted = Confirm(window_, menu_.EncountersLabels().title, prompt, label.update, label.cancel);
        confirming_ = false;
        if (!accepted) return;
        cancel_(id);
    }
    const bool saved = library_.Save(*entry, bytes, static_cast<bool>(current), reason);
    changed_();
    BuildRows();
    if (saved) {
        const auto row = std::find_if(rows_.begin(), rows_.end(), [&](const Row& item) {
            return item.entry->metadata.id == id;
        });
        if (row != rows_.end()) Scroll(MulDiv(row->top - 6, GetDpiForWindow(window_), 96));
        Status(Substitute(label.imported, L"{name}", entry->metadata.Name(language)));
    }
    else Refused(reason);
}

void EncountersWindow::Paste() {
    if (!OpenClipboard(window_)) return;
    std::wstring text;
    bool tooLarge = false;
    if (const auto data = GetClipboardData(CF_UNICODETEXT)) {
        if (const auto value = static_cast<const wchar_t*>(GlobalLock(data))) {
            const auto size = std::min(GlobalSize(data) / sizeof(wchar_t), encounters::maxEncounterBytes + 1);
            if (const auto end = std::wmemchr(value, L'\0', size)) text.assign(value, end);
            else tooLarge = true;
            GlobalUnlock(data);
        }
    }
    CloseClipboard();
    if (tooLarge) Refused(L"file too large: over 64 KB");
    else {
        try {
            ImportText(winrt::to_string(winrt::hstring(text)));
        } catch (const winrt::hresult_error&) {
            Refused(L"invalid clipboard text");
        }
    }
}

void EncountersWindow::Toggle(const Row& row) {
    const auto& id = row.entry->metadata.id;
    const bool on = SendMessageW(row.toggle, BM_GETCHECK, 0, 0) == BST_CHECKED;
    const bool saved = row.entry->crab ? menu_.SetEncountersEnabled(on) : library_.SetEnabled(id, on);
    if (!saved) {
        SendMessageW(row.toggle, BM_SETCHECK, on ? BST_UNCHECKED : BST_CHECKED, 0);
        Status(L"Couldn't save the encounter switch");
        return;
    }
    if (!on) cancel_(id);
    changed_();
    RefreshStatus();
}

void EncountersWindow::Remove(const Row& row) {
    const auto entry = row.entry;
    const auto& label = Text(menu_);
    const auto name = entry->metadata.Name(menu_.Language());
    confirming_ = true;
    const bool accepted = Confirm(window_, menu_.EncountersLabels().title,
                                  Substitute(label.removeConfirm, L"{name}", name), label.remove, label.cancel);
    confirming_ = false;
    if (!accepted) return;
    cancel_(entry->metadata.id);
    std::wstring error;
    const bool removed = library_.Remove(entry->metadata.id, error);
    changed_();
    BuildRows();
    Status(removed ? Substitute(label.removed, L"{name}", name) : error);
}

void EncountersWindow::Status(std::wstring_view message) {
    SetWindowTextW(status_, std::wstring(message).c_str());
}

void EncountersWindow::Refused(std::wstring_view reason) {
    Status(std::wstring(Text(menu_).refused) + L": " + std::wstring(reason));
}

bool EncountersWindow::HandleKey(MSG& message) const {
    if (!window_ || (message.hwnd != window_ && !IsChild(window_, message.hwnd))) return false;
    if (message.message == WM_KEYDOWN && message.wParam == 'V' && (GetKeyState(VK_CONTROL) & 0x8000)) {
        SendMessageW(window_, WM_COMMAND, pasteId, 0);
        return true;
    }
    return IsDialogMessageW(window_, &message) != FALSE;
}

LRESULT CALLBACK EncountersWindow::WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCCREATE) {
        const auto create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        const auto self = static_cast<EncountersWindow*>(create->lpCreateParams);
        self->window_ = window;
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    const auto self = reinterpret_cast<EncountersWindow*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    return self ? self->OnMessage(message, wParam, lParam) : DefWindowProcW(window, message, wParam, lParam);
}

LRESULT EncountersWindow::OnMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_CREATE: {
        const auto control = [&](const wchar_t* kind, DWORD ex, DWORD style, int id = 0) {
            auto handle = CreateWindowExW(ex, kind, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | style,
                                          0, 0, 0, 0, window_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
                                          nullptr, nullptr);
            return handle;
        };
        intro_ = control(L"STATIC", 0, SS_NOPREFIX);
        list_ = control(L"STATIC", WS_EX_CLIENTEDGE | WS_EX_CONTROLPARENT, WS_VSCROLL | WS_CLIPCHILDREN);
        SetWindowSubclass(list_, ListProc, 1, reinterpret_cast<DWORD_PTR>(this));
        hint_ = control(L"STATIC", 0, SS_NOPREFIX);
        choose_ = control(L"BUTTON", 0, WS_TABSTOP, chooseId);
        paste_ = control(L"BUTTON", 0, WS_TABSTOP, pasteId);
        status_ = control(L"STATIC", 0, SS_NOPREFIX);
        RefreshFont();
        SetTimer(window_, statusTimer, 2000, nullptr);
        return 0;
    }
    case WM_SIZE:
        Layout();
        return 0;
    case WM_DPICHANGED: {
        RefreshFont();
        const auto& rect = *reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(window_, nullptr, rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        const auto bounds = reinterpret_cast<MINMAXINFO*>(lParam);
        const auto dpi = GetDpiForWindow(window_);
        bounds->ptMinTrackSize = {MulDiv(440, dpi, 96), MulDiv(325, dpi, 96)};
        return 0;
    }
    case WM_ACTIVATE:
        if (LOWORD(wParam) == WA_INACTIVE) SetTryAvailable(false);
        break;
    case WM_VSCROLL: {
        SCROLLINFO state{};
        state.cbSize = sizeof(state);
        state.fMask = SIF_ALL;
        GetScrollInfo(list_, SB_VERT, &state);
        switch (LOWORD(wParam)) {
        case SB_LINEUP: Scroll(scroll_ - 30); break;
        case SB_LINEDOWN: Scroll(scroll_ + 30); break;
        case SB_PAGEUP: Scroll(scroll_ - static_cast<int>(state.nPage)); break;
        case SB_PAGEDOWN: Scroll(scroll_ + static_cast<int>(state.nPage)); break;
        case SB_THUMBTRACK: Scroll(state.nTrackPos); break;
        }
        return 0;
    }
    case WM_MOUSEWHEEL:
        Scroll(scroll_ - GET_WHEEL_DELTA_WPARAM(wParam) * 60 / WHEEL_DELTA);
        return 0;
    case WM_PAINT:
        Paint();
        return 0;
    case WM_CTLCOLORBTN:
    case WM_CTLCOLORSTATIC: {
        const auto control = reinterpret_cast<HWND>(lParam);
        if (control == hint_ && dragOver_) {
            const auto dc = reinterpret_cast<HDC>(wParam);
            SetTextColor(dc, GetSysColor(COLOR_HIGHLIGHTTEXT));
            SetBkColor(dc, GetSysColor(COLOR_HIGHLIGHT));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_HIGHLIGHT));
        }
        if (GetParent(control) == list_) {
            SetBkColor(reinterpret_cast<HDC>(wParam), GetSysColor(COLOR_WINDOW));
            return reinterpret_cast<LRESULT>(GetSysColorBrush(COLOR_WINDOW));
        }
        break;
    }
    case WM_DRAWITEM: {
        const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
        for (const auto& row : rows_) {
            if (item.hwndItem == row.icon) {
                PaintIcon(item, *row.entry);
                return TRUE;
            }
        }
        break;
    }
    case WM_TIMER:
        if (wParam == statusTimer) RefreshStatus();
        if (wParam == copyTimer) {
            KillTimer(window_, copyTimer);
            RefreshCopyLabel();
        }
        return 0;
    case overDropMessage: {
        const bool over = wParam != 0;
        if (dragOver_ == over) return 0;
        dragOver_ = over;
        RedrawWindow(window_, &dropBox_, nullptr, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
        return 0;
    }
    case importDropMessage: {
        auto path = std::exchange(pendingDrop_, {});
        if (!path.empty()) ImportFile(path);
        return 0;
    }
    case WM_DROPFILES: {
        const auto drop = reinterpret_cast<HDROP>(wParam);
        const auto path = DroppedFile(drop);
        DragFinish(drop);
        if (encounters::IsEncounterFile(path)) ImportFile(path);
        else Refused(L"choose one .meltyencounter file");
        return 0;
    }
    case WM_COMMAND: {
        if (confirming_) return 0;
        const auto source = reinterpret_cast<HWND>(lParam);
        if (LOWORD(wParam) == IDCANCEL && !source) {
            SendMessageW(window_, WM_CLOSE, 0, 0);
            return 0;
        }
        if (LOWORD(wParam) == chooseId && source == choose_) ChooseFile();
        else if (LOWORD(wParam) == pasteId && (!source || source == paste_)) Paste();
        else if (source) {
            for (const auto& row : rows_) {
                if (HIWORD(wParam) == BN_SETFOCUS && GetParent(source) == list_) {
                    RECT view{}, item{};
                    GetWindowRect(list_, &view);
                    GetWindowRect(source, &item);
                    if (item.top < view.top) Scroll(scroll_ + item.top - view.top - 4);
                    else if (item.bottom > view.bottom) Scroll(scroll_ + item.bottom - view.bottom + 4);
                    break;
                }
                if (HIWORD(wParam) != BN_CLICKED) continue;
                if (source == row.toggle) { Toggle(row); break; }
                if (source == row.attempt && tryAvailable_) { tryPlay_(row.entry); break; }
                if (source == row.update) { ChooseFile(row.entry->metadata.id); break; }
                if (source == row.remove) { Remove(row); break; }
                if (source == row.guide) { CopyGuide(); break; }
            }
        }
        return 0;
    }
    case WM_CLOSE:
        if (GetForegroundWindow() == window_ && IsWindow(returnTo_)) SetForegroundWindow(returnTo_);
        DestroyWindow(window_);
        return 0;
    case WM_DESTROY:
        if (dropRegistered_) RevokeDragDrop(window_);
        if (ole_) OleUninitialize();
        dropRegistered_ = ole_ = false;
        return 0;
    case WM_NCDESTROY: {
        const auto window = window_;
        window_ = list_ = nullptr;
        rows_.clear();
        pendingDrop_.clear();
        if (font_) DeleteObject(std::exchange(font_, nullptr));
        if (titleFont_) DeleteObject(std::exchange(titleFont_, nullptr));
        scroll_ = 0;
        dragOver_ = false;
        copiedUntil_ = 0;
        return DefWindowProcW(window, message, wParam, lParam);
    }
    }
    return DefWindowProcW(window_, message, wParam, lParam);
}
