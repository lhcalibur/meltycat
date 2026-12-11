#include "animation.h"
#include "music.h"
#include "encounters.h"
#include "encounter_stage.h"
#include "poof.h"
#include "skin_window.h"
#include "encounters_window.h"
#include "settings_window.h"
#include "updates.h"

#include <commctrl.h>
#include <dwmapi.h>
#include <roapi.h>
#include <shellapi.h>
#include <shellscalingapi.h>
#include <wtsapi32.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <deque>
#include <cwchar>
#include <future>
#include <iterator>
#include <list>
#include <optional>
#include <string_view>
#include <thread>
#include <vector>

namespace {

constexpr wchar_t windowClass[] = L"MeltyCat.Overlay";
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT_PTR trayTimer = 2;
constexpr UINT_PTR updateTimer = 3;
constexpr UINT updateIntervalMs = 60 * 60 * 1000;
constexpr ULONG_PTR importSkinMessage = 1, importEncounterMessage = 2;
constexpr UINT openEncounterMessage = WM_APP + 2;
using Clock = cat::Animation::Clock;
constexpr auto frameInterval = std::chrono::nanoseconds(1000000000) / 60;
constexpr auto noPerchInterval = std::chrono::milliseconds(250);
constexpr auto trayFocusHandoff = std::chrono::milliseconds(500);

Clock::duration PerchFrameInterval(const cat::Pose& pose, bool recentInput) {
    if (recentInput || pose.hunt > 0 || pose.brace > 0 || pose.chatter > 0 ||
        pose.squint > 0 || pose.petSymbolCount > 0 || pose.tailMotion > 0 ||
        pose.dreamCount > 0 || pose.earTwitch > 0 || (pose.alert == 0 && pose.eyeOpen > 0)) {
        return frameInterval;
    }
    return pose.alert > 0 ? frameInterval * 2 : frameInterval * 4;
}

class FrameTimer {
public:
    FrameTimer() : timer_(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                                TIMER_MODIFY_STATE | SYNCHRONIZE)) {
        if (!timer_) timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }
    FrameTimer(const FrameTimer&) = delete;
    FrameTimer& operator=(const FrameTimer&) = delete;
    ~FrameTimer() { if (timer_) CloseHandle(timer_); }

    bool Schedule(Clock::time_point frameStart, Clock::duration interval) {
        if (!timer_) return false;
        const auto now = Clock::now();
        const auto next = deadline_ + interval;
        deadline_ = interval == interval_ && next > now ? next : std::max(frameStart + interval, now);
        interval_ = interval;

        using TimerTicks = std::chrono::duration<LONGLONG, std::ratio<1, 10000000>>;
        LARGE_INTEGER due{};
        due.QuadPart = -std::max(1LL, std::chrono::duration_cast<TimerTicks>(deadline_ - now).count());
        return SetWaitableTimer(timer_, &due, 0, nullptr, nullptr, FALSE) != FALSE;
    }

    DWORD Wait() const {
        return MsgWaitForMultipleObjectsEx(1, &timer_, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }

private:
    HANDLE timer_;
    Clock::time_point deadline_{};
    Clock::duration interval_{};
};

class Surface {
public:
    Surface() = default;
    Surface(const Surface&) = delete;
    Surface& operator=(const Surface&) = delete;
    ~Surface() { Reset(); }

    bool Resize(int width, int height) {
        if (bitmap_ && size_.cx == width && size_.cy == height) return true;
        Reset();

        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = width;
        info.bmiHeader.biHeight = -height;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;

        dc_ = CreateCompatibleDC(nullptr);
        if (!dc_) return false;
        void* pixels = nullptr;
        bitmap_ = CreateDIBSection(dc_, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        if (!bitmap_) return false;
        previous_ = SelectObject(dc_, bitmap_);
        if (!previous_) {
            Reset();
            return false;
        }
        pixels_ = static_cast<BYTE*>(pixels);
        size_ = {width, height};
        return true;
    }

    HDC Dc() const { return dc_; }
    HBITMAP Handle() const { return bitmap_; }
    BYTE* Pixels() const { return pixels_; }
    SIZE Size() const { return size_; }

private:
    void Reset() {
        if (previous_) SelectObject(dc_, previous_);
        if (bitmap_) DeleteObject(bitmap_);
        if (dc_) DeleteDC(dc_);
        dc_ = nullptr;
        bitmap_ = nullptr;
        previous_ = nullptr;
        pixels_ = nullptr;
        size_ = {};
    }

    HDC dc_ = nullptr;
    HBITMAP bitmap_ = nullptr;
    HGDIOBJ previous_ = nullptr;
    BYTE* pixels_ = nullptr;
    SIZE size_{};
};

HWND CreateOverlay(const wchar_t* title, void* context = nullptr) {
    const HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
                                            WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
                                        windowClass, title, WS_POPUP, 0, 0, 0, 0,
                                        nullptr, nullptr, GetModuleHandleW(nullptr), context);
    if (window) {
        const BOOL disabled = TRUE;
        DwmSetWindowAttribute(window, DWMWA_TRANSITIONS_FORCEDISABLED, &disabled, sizeof(disabled));
    }
    return window;
}

bool Present(HWND window, const Surface& surface, POINT position, BYTE opacity, bool raise) {
    POINT source{};
    SIZE size = surface.Size();
    BLENDFUNCTION blend{AC_SRC_OVER, 0, opacity, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(window, nullptr, &position, &size, surface.Dc(), &source, 0, &blend, ULW_ALPHA)) {
        return false;
    }
    if (raise) {
        SetWindowPos(window, HWND_TOPMOST, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    }
    return true;
}

HICON MakeTrayIcon(const cat::SkinSpec& skin) {
    Surface image;
    if (!image.Resize(32, 32)) return nullptr;
    {
        Gdiplus::Bitmap bitmap(32, 32, 32 * 4, PixelFormat32bppPARGB, image.Pixels());
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
        cat::DrawTrayIcon(graphics, skin);
    }

    std::array<BYTE, 32 * 4> maskBits{};
    const HBITMAP mask = CreateBitmap(32, 32, 1, 1, maskBits.data());
    if (!mask) return nullptr;
    ICONINFO info{};
    info.fIcon = TRUE;
    info.hbmMask = mask;
    info.hbmColor = image.Handle();
    const HICON icon = CreateIconIndirect(&info);
    DeleteObject(mask);
    return icon;
}

bool IsTrayOverflowClass(std::wstring_view name) {
    return name == L"NotifyIconOverflowWindow" || name == L"TopLevelWindowForOverflowXamlIsland";
}

bool IsTrayClass(std::wstring_view name) {
    return name == L"Shell_TrayWnd" || name == L"Shell_SecondaryTrayWnd" || IsTrayOverflowClass(name);
}

bool IsShellSurface(HWND window) {
    if (window == GetDesktopWindow() || window == GetShellWindow()) return true;

    wchar_t name[128]{};
    GetClassNameW(window, name, static_cast<int>(std::size(name)));
    if (IsTrayClass(name)) return true;
    for (const wchar_t* shellClass : {L"Progman", L"WorkerW", L"MultitaskingViewFrame",
                                     L"LockScreenBackstopFrame", L"Windows.UI.Core.CoreWindow"}) {
        if (std::wcscmp(name, shellClass) == 0) return true;
    }
    return false;
}

struct Placement {
    HWND target = nullptr;
    POINT origin{};
    float scale = 1.0f;
    float tailDirection = 1.0f;
    LONG topPadding = 0;
    LONG leftEdge = 0;
    RECT work{};

    bool operator==(const Placement& other) const {
        return target == other.target && origin.x == other.origin.x && origin.y == other.origin.y &&
               scale == other.scale && tailDirection == other.tailDirection && topPadding == other.topPadding &&
               leftEdge == other.leftEdge && EqualRect(&work, &other.work);
    }

    Gdiplus::PointF LocalCursor(POINT cursor) const {
        return {(cursor.x - origin.x) / scale, (cursor.y - origin.y - topPadding) / scale};
    }

    float GuestRoom() const {
        return (origin.x - leftEdge) / scale - encounters::crabWidth;
    }
};

bool PlaceOnFrame(HWND target, const RECT& frame, const RECT& work, float dpiFactor, int catSize,
                  Placement& placement) {
    const float scale = std::min({dpiFactor * (catSize / 100.0f),
                                  (work.right - work.left) / static_cast<float>(cat::width),
                                  (work.bottom - work.top) / static_cast<float>(cat::height)});
    if (scale <= 0) return false;

    const auto pixels = [scale](int value) { return std::lround(value * scale); };
    const LONG desiredX = frame.right - pixels(cat::cornerX);
    const LONG normalTop = frame.top - pixels(cat::cornerY);
    if (frame.right <= work.left || frame.left >= work.right ||
        frame.bottom <= work.top || frame.top >= work.bottom) {
        return false;
    }
    // A perch moved away from the corner would leave the cat floating over the window.
    constexpr LONG slack = 1;
    if (frame.right > work.right + slack || desiredX < work.left - slack ||
        normalTop < work.top - slack || normalTop + pixels(cat::height) > work.bottom + slack) {
        return false;
    }
    const bool tailOutside = desiredX + pixels(cat::width) <= work.right;
    const LONG rightLimit = work.right - pixels(tailOutside ? cat::width : cat::foldedRight);
    const LONG topPadding = std::clamp(normalTop - work.top, 0L, pixels(cat::topPadding));
    placement = {target,
                 {std::clamp(desiredX, work.left, rightLimit), normalTop - topPadding},
                 scale, tailOutside ? 1.0f : -1.0f, topPadding, std::max(work.left, frame.left), work};
    return true;
}

bool FindPlacement(HWND foreground, HWND overlay, int catSize, Placement& placement) {
    const HWND target = GetAncestor(foreground, GA_ROOTOWNER);
    if (!target || target == overlay || !IsWindowVisible(target) || IsIconic(target) ||
        IsZoomed(target) || IsShellSurface(target)) {
        return false;
    }

    DWORD cloaked = 0;
    DwmGetWindowAttribute(target, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    if (cloaked) return false;

    RECT frame{};
    if (FAILED(DwmGetWindowAttribute(target, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame))) &&
        !GetWindowRect(target, &frame)) {
        return false;
    }
    if (IsRectEmpty(&frame)) return false;

    const POINT corner{frame.right - 1, frame.top};
    HMONITOR monitor = MonitorFromPoint(corner, MONITOR_DEFAULTTONULL);
    if (!monitor) monitor = MonitorFromRect(&frame, MONITOR_DEFAULTTONULL);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) return false;

    const RECT& work = info.rcWork;
    const RECT& screen = info.rcMonitor;
    if (frame.left <= screen.left && frame.top <= screen.top &&
        frame.right >= screen.right && frame.bottom >= screen.bottom) {
        return false;
    }

    DEVICE_SCALE_FACTOR factor = SCALE_100_PERCENT;
    GetScaleFactorForMonitor(monitor, &factor);
    return PlaceOnFrame(target, frame, work, factor / 100.0f, catSize, placement);
}

struct DisplayedFrame {
    Placement placement;
    cat::Pose pose;
    Skin skin;
    bool resting;
    BYTE opacity;
    encounters::GuestFrame guest;
    encounters::InstalledEncounter scripted;
    std::optional<encounters::AssetPosition> asset;

    bool SameDrawing(const DisplayedFrame& other) const {
        if (placement.scale != other.placement.scale || placement.topPadding != other.placement.topPadding ||
            skin != other.skin || !pose.SameDrawing(other.pose) || !guest.SameDrawing(other.guest) ||
            scripted != other.scripted || !(asset == other.asset) || LeftOutset() != other.LeftOutset()) return false;
        if (!scripted) return true;
        const LONG width = std::lround(cat::width * placement.scale);
        const LONG height = std::lround(cat::height * placement.scale) + placement.topPadding;
        return TopOutset() == other.TopOutset() && RightOutset(width) == other.RightOutset(width) &&
               BottomOutset(height) == other.BottomOutset(height);
    }

    POINT OverlayOrigin() const {
        return {placement.origin.x - LeftOutset(), placement.origin.y - TopOutset()};
    }

    LONG Pixels(float units) const { return static_cast<LONG>(std::ceil(units * placement.scale)); }

    LONG LeftOutset() const {
        const float extent = scripted ? scripted->scripted->left : guest.visible ? guest.leftExtent : 0;
        // A scripted path needs room for its keys even when the foreground window is narrow.
        const LONG edge = scripted ? placement.work.left : placement.leftEdge;
        return std::clamp(Pixels(extent), 0L, std::max(0L, placement.origin.x - edge));
    }

    LONG TopOutset() const {
        if (!scripted) return 0;
        const LONG rise = Pixels(scripted->scripted->top) - placement.topPadding;
        return std::clamp(rise, 0L, std::max(0L, placement.origin.y - placement.work.top));
    }

    LONG RightOutset(LONG width) const {
        if (!scripted) return 0;
        const LONG extra = Pixels(scripted->scripted->right) - width;
        return std::clamp(extra, 0L, std::max(0L, placement.work.right - placement.origin.x - width));
    }

    LONG BottomOutset(LONG height) const {
        if (!scripted) return 0;
        const LONG extra = placement.topPadding + Pixels(scripted->scripted->bottom) - height;
        return std::clamp(extra, 0L, std::max(0L, placement.work.bottom - placement.origin.y - height));
    }
};

bool RenderCat(Surface& surface, const DisplayedFrame& frame) {
    const auto& placement = frame.placement;
    const LONG left = frame.LeftOutset(), top = frame.TopOutset();
    const LONG catWidth = std::lround(cat::width * placement.scale);
    const LONG catHeight = std::lround(cat::height * placement.scale) + placement.topPadding;
    const LONG width = catWidth + left + frame.RightOutset(catWidth);
    const LONG height = catHeight + top + frame.BottomOutset(catHeight);
    if (!surface.Resize(width, height)) return false;
    Gdiplus::Bitmap bitmap(width, height, width * 4, PixelFormat32bppPARGB, surface.Pixels());
    Gdiplus::Graphics g(&bitmap);
    g.Clear(Gdiplus::Color(0, 0, 0, 0));
    g.TranslateTransform(static_cast<float>(left), static_cast<float>(placement.topPadding + top));
    g.ScaleTransform(placement.scale, placement.scale);
    encounters::DrawCrab(g, frame.guest);
    cat::Draw(g, frame.pose, *frame.skin, placement.topPadding / placement.scale);
    if (frame.asset && frame.scripted && frame.scripted->scripted->asset) {
        encounters::DrawVectorAsset(g, *frame.scripted->scripted->asset, *frame.asset);
    }
    return true;
}

class DreamRaster {
public:
    bool Render(Surface& surface, const DisplayedFrame& frame) {
        if (!frame.pose.dreamCount || frame.pose.petSymbolCount || frame.guest.visible || frame.scripted) {
            return RenderCat(surface, frame);
        }

        // Restore the original pixels before drawing the next set of Zs in the same order as Draw.
        auto base = frame;
        base.pose.dreamCount = 0;
        if (!frame_ || !base.SameDrawing(*frame_)) {
            frame_.reset();
            if (!RenderCat(base_, base)) return RenderCat(surface, frame);
            frame_ = base;
        }
        const auto size = base_.Size();
        if (!surface.Resize(size.cx, size.cy)) return false;
        std::memcpy(surface.Pixels(), base_.Pixels(), static_cast<std::size_t>(size.cx) * size.cy * 4);
        Gdiplus::Bitmap bitmap(size.cx, size.cy, size.cx * 4, PixelFormat32bppPARGB, surface.Pixels());
        Gdiplus::Graphics graphics(&bitmap);
        graphics.TranslateTransform(0.0f, static_cast<float>(frame.placement.topPadding));
        graphics.ScaleTransform(frame.placement.scale, frame.placement.scale);
        cat::DrawDreamOverlay(graphics, frame.pose);
        return true;
    }

private:
    Surface base_;
    std::optional<DisplayedFrame> frame_;
};

bool PresentCat(HWND overlay, Surface& surface, DreamRaster& dreams, const DisplayedFrame& frame,
                const std::optional<DisplayedFrame>& displayed, bool raise) {
    auto position = frame.OverlayOrigin();
    if (!raise && displayed && frame.opacity == displayed->opacity && frame.SameDrawing(*displayed)) {
        const auto previous = displayed->OverlayOrigin();
        if (position.x == previous.x && position.y == previous.y) return true;
        if (UpdateLayeredWindow(overlay, nullptr, &position, nullptr, nullptr, nullptr, 0, nullptr, 0)) return true;
    }
    return dreams.Render(surface, frame) && Present(overlay, surface, position, frame.opacity, raise);
}

bool ReduceMotion() {
    BOOL animate = TRUE;
    return SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0) && !animate;
}

float PoofProgress(Clock::time_point start, Clock::time_point now) {
    return std::chrono::duration<float>(now - start) / std::chrono::duration<float>(poofDuration);
}

class PoofWindow {
public:
    PoofWindow(Placement placement, Clock::time_point start, bool reduceMotion,
               const DisplayedFrame* leaving = nullptr)
        : placement_(placement), start_(start), reduceMotion_(reduceMotion),
          window_(CreateOverlay(L"MeltyCat poof")) {
        if (leaving) {
            opacity_ = leaving->opacity;
            auto catOnly = *leaving;
            catOnly.guest = {};
            catOnly.scripted.reset();
            catOnly.asset.reset();
            RenderCat(snapshot_, catOnly);
        }
    }

    ~PoofWindow() { if (window_) DestroyWindow(window_); }

    bool Advance(Clock::time_point now) {
        const float progress = PoofProgress(start_, now);
        if (!window_ || progress >= 1) return false;
        const float scale = placement_.scale;
        const LONG margin = std::lround(poofMargin * scale);
        const LONG width = std::lround(cat::width * scale) + 2 * margin;
        const LONG height = std::lround(cat::height * scale) + placement_.topPadding + 2 * margin;
        if (!surface_.Resize(width, height)) return false;
        {
            Gdiplus::Bitmap frame(width, height, width * 4, PixelFormat32bppPARGB, surface_.Pixels());
            Gdiplus::Graphics g(&frame);
            g.Clear(Gdiplus::Color(0, 0, 0, 0));
            if (snapshot_.Handle()) {
                const auto size = snapshot_.Size();
                Gdiplus::Bitmap cat(size.cx, size.cy, size.cx * 4, PixelFormat32bppPARGB, snapshot_.Pixels());
                const auto offset = static_cast<float>(margin);
                DrawWithOpacity(g, cat, {offset, offset, static_cast<float>(size.cx), static_cast<float>(size.cy)},
                                PoofCatOpacity(false, reduceMotion_, progress) * (opacity_ / 255.0f));
            }
            if (!reduceMotion_) {
                g.TranslateTransform(static_cast<float>(margin), static_cast<float>(margin + placement_.topPadding));
                g.ScaleTransform(scale, scale);
                DrawPoof(g, progress, scale);
            }
        }
        const POINT position{placement_.origin.x - margin, placement_.origin.y - margin};
        if (!Present(window_, surface_, position, 255, !visible_)) return false;
        visible_ = true;
        return true;
    }

private:
    Placement placement_;
    Clock::time_point start_;
    bool reduceMotion_;
    BYTE opacity_ = 255;
    HWND window_;
    bool visible_ = false;
    Surface surface_;
    Surface snapshot_;
};

struct App {
    HWND overlay = nullptr;
    HWND menuOwner = nullptr;
    HWND trayPerch = nullptr;
    Clock::time_point trayFocusHandoffUntil{};
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    bool menuOpen = false;
    std::optional<DisplayedFrame> displayed;
    struct Arrival { Clock::time_point start; bool reduceMotion; };
    std::optional<Arrival> arrival;
    PerchPresence presence;
    PoofGate poofGate;
    std::list<PoofWindow> poofs;
    POINT cursor{};
    Surface surface;
    DreamRaster dreams;
    cat::Animation animation;
    music::Capture musicCapture;
    music::MusicMood musicMood;
    music::Groove groove;
    std::vector<Clock::time_point> heardBeats;
    music::Motion groovePose;
    std::optional<Clock::time_point> grooveAt;
    encounters::Runtime encounters;
    encounters::Library encounterLibrary;
    encounters::ScriptedStage scriptedStage;
    encounters::TrashWatcher trashWatcher;
    std::deque<std::filesystem::path> pendingEncounterFiles;
    HPOWERNOTIFY displayNotification = nullptr;
    bool sessionNotification = false;
    bool displayOff = false;
    bool systemSuspended = false;
    bool sessionLocked = false;
    NOTIFYICONDATAW tray{};
    SkinLibrary skins;
    TrayMenu trayMenu{skins};
    SkinWindow skinWindow{skins, trayMenu, [this] { RefreshTrayIcon(); }};
    EncountersWindow encountersWindow{
        trayMenu, encounters, encounterLibrary,
        [this] {
            encounters.SetEnabled(trayMenu.EncountersEnabled(), true);
            Frame(GetForegroundWindow());
        },
        [this](std::wstring_view id) { scriptedStage.Cancel(id); },
        [this](encounters::InstalledEncounter encounter) { TryEncounter(std::move(encounter)); }
    };
    SettingsWindow settingsWindow{
        trayMenu,
        [this] { Frame(GetForegroundWindow()); },
        [this] {
            skinWindow.Refresh();
            encountersWindow.Refresh();
        },
        [this] { StartUpdateCheck(false); }
    };
    std::future<std::optional<std::wstring>> updateRequest;
    std::wstring availableUpdate;
    bool showUpdateResult = false;
    bool updateDialogOpen = false;

    ~App() {
        if (menuOwner) DestroyWindow(menuOwner);
        if (tray.hIcon) DestroyIcon(tray.hIcon);
    }

    void RegisterTrayIcon() {
        if (Shell_NotifyIconW(NIM_ADD, &tray)) {
            KillTimer(overlay, trayTimer);
        } else {
            // Explorer can be temporarily unavailable during sign-in or a restart.
            SetTimer(overlay, trayTimer, 2000, nullptr);
        }
    }

    HWND PerchForeground(HWND foreground) {
        // Windows can briefly report no foreground while dismissing the tray menu.
        if (!foreground) {
            return trayPerch && Clock::now() < trayFocusHandoffUntil ? trayPerch : nullptr;
        }
        if (!trayPerch && !displayed) return foreground;
        const HWND target = trayPerch ? trayPerch : displayed->placement.target;
        const HWND root = GetAncestor(foreground, GA_ROOT);
        if (root == menuOwner && menuOwner) return target;
        if (root != target) {
            wchar_t name[128]{};
            GetClassNameW(root, name, static_cast<int>(std::size(name)));
            // The overflow can take focus before Explorer sends an icon callback.
            if (trayPerch ? IsTrayClass(name) : IsTrayOverflowClass(name)) return target;
        }
        trayPerch = nullptr;
        return foreground;
    }

    bool Paused() const { return displayOff || systemSuspended || sessionLocked; }

    void PowerStateChanged() {
        encounters.SetPaused(Paused());
        if (Paused()) {
            scriptedStage.Cancel();
            trashWatcher.Poll(Clock::now(), false, false);
        }
        Frame(GetForegroundWindow());
    }

    void TryEncounter(encounters::InstalledEncounter encounter) {
        const auto foreground = GetForegroundWindow();
        Frame(foreground);
        if (foreground != encountersWindow.Handle() || !displayed || displayed->placement.target != foreground ||
            Paused() || ReduceMotion() || menuOpen || encounters.HoldsStage()) return;
        if (scriptedStage.Start(std::move(encounter), true, Clock::now())) Frame(foreground);
    }

    Clock::duration Frame(HWND foreground) {
        if (menuOpen && !Paused()) return frameInterval;
        foreground = PerchForeground(foreground);
        Placement placement{};
        const bool encountersFocused = foreground && foreground == encountersWindow.Handle();
        const bool observed = foreground != skinWindow.Handle() &&
                              FindPlacement(foreground, overlay, trayMenu.CatSize(), placement);
        const auto now = Clock::now();
        const int primaryButton = GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON;
        const bool holding = observed && !presence.Shown() && (GetAsyncKeyState(primaryButton) & 0x8000) != 0;
        const auto event = presence.Update(now, observed ? placement.target : nullptr, holding);
        const bool puff = poofGate.AllowsEffect(event, now, trayMenu.PoofCloudMode());
        const auto style = PoofStyleFor(puff, puff && ReduceMotion());
        const bool fade = style == PoofStyle::Fade;
        if (event == PerchEvent::Disappear) {
            trayPerch = nullptr;
            if (displayed && style != PoofStyle::None) {
                poofs.emplace_back(displayed->placement, now, fade, &*displayed);
            }
        }
        if (event == PerchEvent::Appear && style != PoofStyle::None) {
            arrival = Arrival{now, fade};
        }
        if (event == PerchEvent::Move) arrival.reset();
        poofs.remove_if([now](PoofWindow& effect) { return !effect.Advance(now); });

        // A momentary loss of the perch keeps the last valid position.
        const bool hasPerch = presence.Shown() && (observed || displayed.has_value());
        if (hasPerch && !observed) placement = displayed->placement;
        POINT position{};
        const bool hasCursor = GetCursorPos(&position) != FALSE;
        if (hasCursor) cursor = position;
        const bool newPerch = !displayed || displayed->placement.target != placement.target;
        const bool samePlacement = hasPerch && displayed && displayed->placement == placement;
        const float headroom = placement.topPadding / placement.scale;
        const auto localCursor = placement.LocalCursor(cursor);
        const bool overCat = hasCursor && samePlacement &&
                             cat::HitsPettingArea(localCursor, displayed->pose, *displayed->skin, headroom);
        LASTINPUTINFO input{sizeof(input), 0};
        const auto inputTick = GetLastInputInfo(&input) ? std::optional<DWORD>(input.dwTime) : std::nullopt;
        const bool paused = Paused();
        musicCapture.SetEnabled(trayMenu.MusicEnabled() && !paused);
        const auto sound = musicCapture.Take(heardBeats);
        groove.Add(heardBeats);
        const auto musicMode = musicMood.Update(now, sound);
        const bool musicPresent = sound.Present(now);
        const bool switchedWindow = observed && displayed && displayed->placement.target != placement.target;
        animation.Observe(now, cursor, inputTick, placement.scale, overCat, switchedWindow,
                          encounters.SleepGameActive(), musicPresent);

        const bool crabEnabled = trayMenu.EncountersEnabled();
        encounters.SetEnabled(crabEnabled);
        encounters.SetPaused(paused);
        const auto listener = encounterLibrary.FirstTrashListener();
        const bool scriptedWasActive = static_cast<bool>(scriptedStage.Active());
        const bool crabWasActive = encounters.HoldsStage();
        const bool reduceMotion = (crabEnabled || listener || scriptedWasActive || encountersFocused || musicPresent) &&
                                  ReduceMotion();
        const bool available = observed && hasPerch && !paused && !reduceMotion;
        auto scripted = scriptedStage.Frame(now, available, encounterLibrary);
        const auto room = hasPerch ? std::optional<float>(placement.GuestRoom()) : std::nullopt;
        const auto guest = encounters.Frame(now, room, reduceMotion,
                                            {animation.CatLooking(), animation.AttentionOnGuest(), animation.BracedAtGuest(),
                                             animation.AsleepFromInput(), animation.DeepAsleep(), animation.SleepInterrupted(),
                                             animation.SleepInterruption() == cat::Animation::Interruption::Music},
                                            !scriptedStage.Active());
        const bool free = available && !scriptedStage.Active() && !encounters.HoldsStage() && !guest.visible;
        const bool eventFree = free && !scriptedWasActive && !crabWasActive;
        if (trashWatcher.Poll(now, static_cast<bool>(listener) && !paused, eventFree)) {
            scriptedStage.Start(listener, false, now);
            scripted = scriptedStage.Frame(now, available, encounterLibrary);
        }
        if (scriptedStage.Active()) scripted.ApplyRequest(animation);
        else guest.ApplyRequest(animation);
        encountersWindow.SetTryAvailable(encountersFocused && free && !scriptedStage.Active());

        if (!grooveAt || now - *grooveAt >= frameInterval * 2) {
            groovePose = groove.Update(now, reduceMotion ? music::GrooveMode::Off : musicMode);
            grooveAt = now;
        }
        if (!hasPerch) {
            if (displayed) ShowWindow(overlay, SW_HIDE);
            displayed.reset();
            arrival.reset();
            return poofs.empty() && !presence.Settling() ? noPerchInterval : frameInterval;
        }

        const auto pose = animation.Sample(now, localCursor, placement.tailDirection, newPerch, groovePose);
        const bool arriving = arrival.has_value();
        BYTE opacity = 255;
        if (arrival) {
            const float progress = PoofProgress(arrival->start, now);
            opacity = static_cast<BYTE>(std::lround(255 * PoofCatOpacity(true, arrival->reduceMotion, progress)));
            if (progress >= 1) arrival.reset();
        }
        const bool guestChanged = !displayed || !guest.SameDrawing(displayed->guest) ||
                                  scriptedStage.Active() != displayed->scripted || !(scripted.asset == displayed->asset);
        const bool guestAnimating = guest.visible && (guestChanged || pose.eyeOpen != displayed->pose.eyeOpen);
        auto nextFrame = (presence.Settling() || arrival || !poofs.empty() || guestAnimating ||
                                scriptedStage.Active()) ? frameInterval
            : PerchFrameInterval(pose, inputTick && GetTickCount() - *inputTick < 800);
        if ((musicPresent && !reduceMotion) || groove.Amount() > 0)
            nextFrame = std::min(nextFrame, frameInterval * 2);
        const bool resting = pose.alert == 0 && pose.eyeOpen == 0 && pose.tailMotion == 0 && pose.dreamCount == 0 &&
                             pose.earTwitch == 0 && pose.squint == 0 && pose.petSymbolCount == 0 &&
                             pose.grooveNod == 0 && pose.grooveTilt == 0;
        const auto& skin = trayMenu.ActiveSkin();
        if (!arriving && resting && samePlacement && displayed->resting && displayed->skin == skin &&
            !guestChanged &&
            pose.pawTuckLeft == displayed->pose.pawTuckLeft && pose.pawTuckRight == displayed->pose.pawTuckRight) {
            return nextFrame;
        }

        const DisplayedFrame frame{placement, pose, skin, resting, opacity, guest, scriptedStage.Active(), scripted.asset};
        if (!PresentCat(overlay, surface, dreams, frame, displayed, newPerch)) return nextFrame;
        if (event == PerchEvent::Appear && style == PoofStyle::Cloud) {
            // The arrival cloud is above the main overlay.
            poofs.emplace_back(placement, now, false);
            if (!poofs.back().Advance(now)) poofs.pop_back();
        }
        displayed = frame;
        return nextFrame;
    }

    void StartUpdateCheck(bool manual) {
        if (updateDialogOpen) return;
        if (!manual && !updates::AutoCheckDue(updates::Now(), trayMenu.LastUpdateCheck(),
                                              trayMenu.AutoCheckUpdates(), updates::CurrentVersion())) {
            return;
        }
        if (updateRequest.valid()) {
            // A manual click can use the same request and still show its result.
            showUpdateResult = showUpdateResult || manual;
            return;
        }
        showUpdateResult = manual;
        std::packaged_task<std::optional<std::wstring>()> fetch(updates::FetchLatestTag);
        auto result = fetch.get_future();
        try {
            // The worker owns the request and shares no window or App state.
            std::thread(std::move(fetch)).detach();
            updateRequest = std::move(result);
        } catch (const std::system_error&) {
            if (manual) ShowUpdateDialog(false, false);
        }
    }

    void FinishUpdateCheck() {
        if (!updateRequest.valid() ||
            updateRequest.wait_for(std::chrono::seconds::zero()) != std::future_status::ready) {
            return;
        }
        std::optional<std::wstring> tag;
        try {
            tag = updateRequest.get();
        } catch (const std::exception&) {
            // A worker failure has the same result as a failed request.
        }
        const bool newer = tag && updates::IsNewer(*tag, updates::CurrentVersion());
        if (tag) {
            trayMenu.RecordUpdateCheck(updates::Now());
            availableUpdate = newer ? updates::VersionName(*tag) : std::wstring_view{};
        }
        if (showUpdateResult) ShowUpdateDialog(tag.has_value(), newer);
    }

    void ShowUpdateDialog(bool answered, bool newer) {
        const auto& text = trayMenu.UpdateLabels();
        const auto current = updates::VersionName(updates::CurrentVersion());
        const std::wstring message = newer ? text.Newer(availableUpdate, current)
                                           : answered ? text.UpToDate(current) : text.failed;
        const TASKDIALOG_BUTTON buttons[]{
            {newer ? IDYES : IDOK, newer ? text.download : text.ok},
            {IDCANCEL, text.later},
        };
        const bool wasEnabled = trayMenu.AutoCheckUpdates();
        TASKDIALOGCONFIG dialog{};
        dialog.cbSize = sizeof(dialog);
        dialog.hwndParent = overlay;
        dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION;
        if (wasEnabled) dialog.dwFlags |= TDF_VERIFICATION_FLAG_CHECKED;
        dialog.pszWindowTitle = L"meltycat";
        dialog.pszContent = message.c_str();
        dialog.cButtons = newer ? 2 : 1;
        dialog.pButtons = buttons;
        dialog.pszVerificationText = text.automatically;
        BOOL enabled = wasEnabled;
        int pressed = 0;
        updateDialogOpen = true;
        const auto result = TaskDialogIndirect(&dialog, &pressed, nullptr, &enabled);
        updateDialogOpen = false;
        if (FAILED(result)) return;
        trayMenu.SetAutoCheckUpdates(enabled != FALSE);
        settingsWindow.RefreshUpdateCheck();
        if (newer && pressed == IDYES) {
            ShellExecuteW(nullptr, L"open", updates::downloadPage, nullptr, nullptr, SW_SHOWNORMAL);
        }
        if (!wasEnabled && enabled) StartUpdateCheck(false);
    }

    void HandleTrayCommand(UINT command) {
        const auto action = trayMenu.Select(command);
        if (action == TrayMenu::Action::Exit) {
            DestroyWindow(overlay);
            return;
        }
        if (action == TrayMenu::Action::CheckForUpdates) {
            StartUpdateCheck(true);
            return;
        }
        if (action == TrayMenu::Action::OpenEncounters) {
            encountersWindow.Show();
            return;
        }
        if (action == TrayMenu::Action::OpenSettings) {
            settingsWindow.Show();
            Frame(GetForegroundWindow());
            return;
        }
        if (action == TrayMenu::Action::OpenMusicPrivacy) {
            ShellExecuteW(nullptr, L"open", L"ms-settings:privacy", nullptr, nullptr, SW_SHOWNORMAL);
            return;
        }
        if (action == TrayMenu::Action::ChangeSkin) {
            skinWindow.Show();
        } else {
            if (action == TrayMenu::Action::SkinChanged) {
                RefreshTrayIcon();
                const HWND foreground = GetForegroundWindow();
                Frame(foreground ? foreground : menuOwner);
            }
            if (command) {
                skinWindow.Refresh();
                encountersWindow.Refresh();
            }
        }
    }

    void RefreshTrayIcon() {
        const HICON icon = MakeTrayIcon(*trayMenu.ActiveSkin());
        if (!icon) return;
        const HICON previousIcon = tray.hIcon;
        tray.hIcon = icon;
        if (!Shell_NotifyIconW(NIM_MODIFY, &tray)) RegisterTrayIcon();
        if (previousIcon) DestroyIcon(previousIcon);
    }

    void RememberTrayPerch() {
        // Explorer may already have taken focus by the time the tray callback runs.
        trayPerch = displayed ? displayed->placement.target : nullptr;
        trayFocusHandoffUntil = {};
    }

    void ShowTrayMenu() {
        if (menuOpen) return;
        const HMENU menu = trayMenu.Create(availableUpdate, musicCapture.Read().status);
        if (!menu) return;
        RememberTrayPerch();
        menuOpen = true;
        POINT menuPosition{};
        GetCursorPos(&menuPosition);
        const HWND previousForeground = GetForegroundWindow();
        ShowWindow(menuOwner, SW_SHOWNOACTIVATE);
        SetForegroundWindow(menuOwner);
        const UINT command = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                            menuPosition.x, menuPosition.y, 0, menuOwner, nullptr);
        DestroyMenu(menu);
        PostMessageW(menuOwner, WM_NULL, 0, 0);
        const HWND foreground = GetForegroundWindow();
        if (!foreground || foreground == menuOwner) {
            const HWND restore = previousForeground ? previousForeground : trayPerch;
            if (restore && restore != menuOwner) SetForegroundWindow(restore);
        }
        ShowWindow(menuOwner, SW_HIDE);
        trayFocusHandoffUntil = Clock::now() + trayFocusHandoff;
        menuOpen = false;
        HandleTrayCommand(command);
    }
};

LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_NCHITTEST) return HTTRANSPARENT;
    if (message == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (message == WM_NCCREATE) {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }

    auto* app = reinterpret_cast<App*>(GetWindowLongPtrW(window, GWLP_USERDATA));
    if (!app) return DefWindowProcW(window, message, wParam, lParam);
    if (message && message == app->taskbarCreated) {
        app->RegisterTrayIcon();
        return 0;
    }

    switch (message) {
    case WM_COPYDATA: {
        const auto data = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
        if (!data || (data->dwData != importSkinMessage && data->dwData != importEncounterMessage) || !data->lpData ||
            data->cbData < 2 * sizeof(wchar_t) || data->cbData > 32768 * sizeof(wchar_t) ||
            data->cbData % sizeof(wchar_t) != 0) return FALSE;
        const auto text = static_cast<const wchar_t*>(data->lpData);
        const auto length = data->cbData / sizeof(wchar_t);
        if (std::wmemchr(text, L'\0', length) != text + length - 1) return FALSE;
        const std::filesystem::path file(text);
        if (data->dwData == importEncounterMessage) {
            if (!encounters::IsEncounterFile(file)) return FALSE;
            app->pendingEncounterFiles.push_back(file);
            if (!PostMessageW(window, openEncounterMessage, 0, 0)) {
                app->pendingEncounterFiles.pop_back();
                return FALSE;
            }
        } else {
            if (!IsSkinFile(file)) return FALSE;
            app->skinWindow.Show(file);
        }
        return TRUE;
    }
    case openEncounterMessage: {
        if (app->pendingEncounterFiles.empty()) return 0;
        auto file = std::move(app->pendingEncounterFiles.front());
        app->pendingEncounterFiles.pop_front();
        app->encountersWindow.Show(file);
        return 0;
    }
    case WM_TIMER:
        if (wParam == trayTimer) app->RegisterTrayIcon();
        if (wParam == updateTimer) app->StartUpdateCheck(false);
        return 0;
    case WM_POWERBROADCAST:
        if (wParam == PBT_APMSUSPEND) app->systemSuspended = true;
        if (wParam == PBT_APMRESUMEAUTOMATIC || wParam == PBT_APMRESUMESUSPEND) app->systemSuspended = false;
        if (wParam == PBT_POWERSETTINGCHANGE && lParam) {
            const auto* setting = reinterpret_cast<const POWERBROADCAST_SETTING*>(lParam);
            if (setting->PowerSetting == GUID_SESSION_DISPLAY_STATUS && setting->DataLength == sizeof(DWORD)) {
                DWORD state;
                std::memcpy(&state, setting->Data, sizeof(state));
                app->displayOff = state == 0;
            }
        }
        app->PowerStateChanged();
        return TRUE;
    case WM_WTSSESSION_CHANGE:
        if (wParam == WTS_SESSION_LOCK || wParam == WTS_SESSION_UNLOCK) {
            app->sessionLocked = wParam == WTS_SESSION_LOCK;
            app->PowerStateChanged();
        }
        return 0;
    case trayMessage:
        if (lParam == WM_LBUTTONDOWN || lParam == WM_RBUTTONDOWN) app->RememberTrayPerch();
        if (lParam == WM_LBUTTONUP || lParam == WM_RBUTTONUP) app->ShowTrayMenu();
        return 0;
    case WM_DESTROY:
        if (app->displayNotification) UnregisterPowerSettingNotification(app->displayNotification);
        if (app->sessionNotification) WTSUnRegisterSessionNotification(window);
        KillTimer(window, trayTimer);
        KillTimer(window, updateTimer);
        Shell_NotifyIconW(NIM_DELETE, &app->tray);
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(window, message, wParam, lParam);
    }
}

int Run(HINSTANCE instance, const std::filesystem::path& file) {
    App app;
    // Keep tray commands available even when the cat overlay itself is hidden.
    app.menuOwner = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_LAYERED, L"STATIC", L"", WS_POPUP,
                                    0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
    if (!app.menuOwner || !SetLayeredWindowAttributes(app.menuOwner, 0, 0, LWA_ALPHA)) return 1;

    const WNDCLASSW windowType{0, WindowProc, 0, 0, instance, nullptr, nullptr, nullptr,
                               nullptr, windowClass};
    if (!RegisterClassW(&windowType)) return 1;

    app.overlay = CreateOverlay(L"meltycat", &app);
    if (!app.overlay) return 1;
    app.displayNotification = RegisterPowerSettingNotification(app.overlay, &GUID_SESSION_DISPLAY_STATUS,
                                                               DEVICE_NOTIFY_WINDOW_HANDLE);
    app.sessionNotification = WTSRegisterSessionNotification(app.overlay, NOTIFY_FOR_THIS_SESSION) != FALSE;

    app.tray.cbSize = sizeof(app.tray);
    app.tray.hWnd = app.overlay;
    app.tray.uID = 1;
    app.tray.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    app.tray.uCallbackMessage = trayMessage;
    app.tray.hIcon = MakeTrayIcon(*app.trayMenu.ActiveSkin());
    wcscpy_s(app.tray.szTip, L"meltycat");
    if (!app.tray.hIcon) {
        DestroyWindow(app.overlay);
        return 1;
    }

    app.RegisterTrayIcon();
    SetTimer(app.overlay, updateTimer, updateIntervalMs, nullptr);
    app.StartUpdateCheck(false);
    app.trayMenu.RefreshStartupRegistration();
    RegisterSkinAssociation();
    RegisterDocumentAssociation(encounters::encounterExtension, L"meltycat.encounter", L"meltycat encounter");
    if (encounters::IsEncounterFile(file)) app.encountersWindow.Show(file);
    else if (!file.empty()) app.skinWindow.Show(file);
    FrameTimer timer;
    const auto start = Clock::now();
    auto nextFrame = app.Frame(GetForegroundWindow());
    bool running = timer.Schedule(start, nextFrame);
    while (running) {
        const DWORD event = timer.Wait();
        if (event == WAIT_OBJECT_0) {
            const auto frameStart = Clock::now();
            nextFrame = app.Frame(GetForegroundWindow());
            running = timer.Schedule(frameStart, nextFrame);
        } else if (event != WAIT_OBJECT_0 + 1) {
            break;
        }

        MSG message{};
        for (int i = 0; i < 64 && PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE); ++i) {
            if (message.message == WM_QUIT) return static_cast<int>(message.wParam);
            if (app.skinWindow.HandleKey(message) || app.encountersWindow.HandleKey(message) ||
                app.settingsWindow.HandleKey(message)) continue;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (IsWindow(app.overlay)) app.FinishUpdateCheck();
    }
    DestroyWindow(app.overlay);
    return 1;
}

std::filesystem::path DocumentArgument() {
    int count = 0;
    const auto arguments = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!arguments) return {};
    std::filesystem::path file;
    if (count == 2 && (IsSkinFile(arguments[1]) || encounters::IsEncounterFile(arguments[1]))) {
        std::error_code ec;
        file = std::filesystem::absolute(arguments[1], ec);
        if (ec) file.clear();
    }
    LocalFree(arguments);
    return file;
}

void ForwardDocument(const std::filesystem::path& file) {
    if (file.empty()) return;
    HWND overlay = nullptr;
    for (int attempt = 0; attempt < 80 && !overlay; ++attempt) {
        overlay = FindWindowW(windowClass, L"meltycat");
        if (!overlay) Sleep(25);
    }
    if (!overlay) return;
    DWORD pid = 0;
    if (GetWindowThreadProcessId(overlay, &pid)) AllowSetForegroundWindow(pid);
    auto path = file.native();
    if (path.size() >= 32768) return;
    const auto type = encounters::IsEncounterFile(file) ? importEncounterMessage : importSkinMessage;
    COPYDATASTRUCT data{type, static_cast<DWORD>((path.size() + 1) * sizeof(wchar_t)), path.data()};
    SendMessageTimeoutW(overlay, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&data), SMTO_ABORTIFHUNG, 3000, nullptr);
}

} // namespace

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    const auto file = DocumentArgument();
    const HANDLE singleInstance = CreateMutexW(nullptr, FALSE, L"Local\\MeltyCat.Prototype");
    const DWORD mutexError = GetLastError();
    if (!singleInstance) return 1;
    if (mutexError == ERROR_ALREADY_EXISTS) {
        ForwardDocument(file);
        CloseHandle(singleInstance);
        return 0;
    }

    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR gdiplus = 0;
    int result = 1;
    if (SUCCEEDED(RoInitialize(RO_INIT_SINGLETHREADED))) {
        if (Gdiplus::GdiplusStartup(&gdiplus, &input, nullptr) == Gdiplus::Ok) {
            try {
                result = Run(instance, file);
            } catch (const std::exception&) {
                result = 1;
            }
            Gdiplus::GdiplusShutdown(gdiplus);
        }
        RoUninitialize();
    }
    CloseHandle(singleInstance);
    if (result != 0) {
        MessageBoxW(nullptr, L"启动失败。请从 Windows 桌面重新运行 meltycat。",
                    L"meltycat", MB_OK | MB_ICONERROR);
    }
    return result;
}
