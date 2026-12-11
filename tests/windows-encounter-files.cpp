#include "../src/main.cpp"
#include "../src/skin_resources.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <fstream>
#include <iostream>
#include <stdexcept>

namespace {

namespace fs = std::filesystem;
using namespace encounters;
using namespace std::chrono_literals;
using namespace winrt::Windows::Data::Json;

int failures = 0;

void Check(bool passed, std::wstring_view description) {
    if (!passed) ++failures;
    std::wcout << (passed ? L"PASS " : L"FAIL ") << description << L'\n';
}

void CheckCatSize() {
    Check(cat_size::Snap(500) == 50 && cat_size::Snap(750) == 75 && cat_size::Snap(1000) == 100 &&
          cat_size::Snap(1250) == 125 && cat_size::Snap(1500) == 150, L"all five size ticks are stable");
    Check(cat_size::Snap(200) == 50 && cat_size::Snap(9000) == 150, L"size stays within 50% to 150%");
    Check(cat_size::Snap(965) == 100 && cat_size::Snap(964) == 95 &&
          cat_size::Snap(1285) == 125 && cat_size::Snap(1286) == 130,
          L"ticks attract sizes within exactly 3.5 percentage points");
    Check(cat_size::Snap(860) == 85 && cat_size::Snap(1110) == 110, L"size rounds in 5% steps between ticks");
    Check(cat_size::Stored("") == 100 && cat_size::Stored("NaN") == 100 &&
          cat_size::Stored("85%") == 100 && cat_size::Stored("999999999999999999999") == 100,
          L"a missing or invalid size file defaults to 100%");
    Check(cat_size::Stored("300") == 150 && cat_size::Stored("-10") == 50 &&
          cat_size::Stored("75") == 75 && cat_size::Stored("86") == 85,
          L"stored whole percentages are clamped and snapped");

    const RECT work{0, 25, 1440, 900};
    const RECT frame{100, 400, 900, 800};
    for (const int percent : {50, 100, 150}) {
        const float expectedScale = percent / 100.0f;
        Placement placement;
        Check(PlaceOnFrame(nullptr, frame, work, 1.0f, percent, placement) && placement.scale == expectedScale &&
              placement.topPadding == std::lround(cat::topPadding * expectedScale),
              L"perch scale and top padding follow " + std::to_wstring(percent) + L"%");
        Check(placement.origin.x + std::lround(cat::cornerX * placement.scale) == frame.right &&
              placement.origin.y + placement.topPadding + std::lround(cat::cornerY * placement.scale) == frame.top,
              L"the paws stay on the window corner at " + std::to_wstring(percent) + L"%");
    }
    Placement placement;
    Check(PlaceOnFrame(nullptr, frame, work, 1.25f, 150, placement) && placement.scale == 1.875f,
          L"cat size multiplies monitor DPI");
    Check(PlaceOnFrame(nullptr, {10, 145, 150, 245}, {0, 0, 200, 300}, 1.0f, 150, placement) &&
          placement.scale == 200.0f / cat::width, L"a large cat scales down to fit a narrow monitor");
    Check(PlaceOnFrame(nullptr, {80, 57, 490, 150}, {0, 0, 600, 150}, 1.0f, 150, placement) &&
          placement.scale == 150.0f / cat::height, L"a large cat scales down to fit a short monitor");
    const RECT smallWindow{10, 110, 160, 250};
    Check(PlaceOnFrame(nullptr, smallWindow, work, 1.0f, 100, placement) &&
          !PlaceOnFrame(nullptr, smallWindow, work, 1.0f, 150, placement),
          L"the large cat hides when its paws cannot reach the corner from the work area");
}

std::string Read(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw std::runtime_error("could not read test fixture");
    return {std::istreambuf_iterator<char>(file), {}};
}

void Put(const fs::path& path, std::string_view bytes) {
    std::ofstream file(path, std::ios::binary);
    if (!(file << bytes)) throw std::runtime_error("could not write test fixture");
}

std::wstring_view CueText(std::optional<GuestRequest> cue) {
    if (!cue) return {};
    switch (*cue) {
    case GuestRequest::AttendZero: return L"attend 0";
    case GuestRequest::AttendOne: return L"attend 1";
    case GuestRequest::AttendTwo: return L"attend 2";
    case GuestRequest::Doze: return L"doze";
    case GuestRequest::Peek: return L"peek";
    }
    return {};
}

bool Matches(const ScriptedFrame& frame, const JsonObject& expected) {
    if (expected.GetNamedBoolean(L"ended", false)) return frame.ended && !frame.asset && !frame.request;
    if (frame.ended) return false;
    const auto cue = expected.GetNamedValue(L"cat");
    if (cue.ValueType() == JsonValueType::String ? CueText(frame.request) != cue.GetString() : frame.request.has_value()) {
        return false;
    }
    const auto asset = expected.GetNamedValue(L"asset");
    if (asset.ValueType() == JsonValueType::Null) return !frame.asset;
    if (!frame.asset) return false;
    const auto pos = asset.GetObject();
    return std::abs(frame.asset->x - pos.GetNamedNumber(L"x")) <= 0.01 &&
           std::abs(frame.asset->y - pos.GetNamedNumber(L"y")) <= 0.01 &&
           std::abs(frame.asset->opacity - pos.GetNamedNumber(L"opacity")) <= 0.001 &&
           std::abs(frame.asset->rotation - pos.GetNamedNumber(L"rotation", 0)) <= 0.01;
}

void CheckSharedFiles() {
    const fs::path root = L"encounters/files";
    for (const auto& file : fs::directory_iterator(root / L"accept")) {
        std::wstring error;
        const auto parsed = ParseEncounter(Read(file.path()), error);
        Check(parsed && parsed->scripted, file.path().filename().native() + L" " + error);
    }
    const auto expected = JsonObject::Parse(winrt::to_hstring(Read(root / L"refuse.json"))).GetNamedObject(L"fields");
    std::size_t refusals = 0;
    for (const auto& file : fs::directory_iterator(root / L"refuse")) {
        std::wstring error;
        const auto name = file.path().stem().native();
        const auto field = expected.GetNamedString(name);
        const auto prefix = std::wstring(field) + L":";
        const auto parsed = ParseEncounter(Read(file.path()), error);
        Check(!parsed && !error.empty() && (field.empty() ? error.find(L": ") == error.npos ||
              name == L"too-large" : error.compare(0, prefix.size(), prefix) == 0),
              name + L" refused at " + error);
        ++refusals;
    }
    Check(refusals == expected.Size(), L"refusal fixtures and manifest match");
    for (const auto& file : fs::directory_iterator(root / L"timelines")) {
        const auto replay = JsonObject::Parse(winrt::to_hstring(Read(file.path())));
        const auto encounter = file.path().parent_path() / std::wstring(replay.GetNamedString(L"file"));
        std::wstring error;
        const auto parsed = ParseEncounter(Read(encounter), error, true);
        const auto description = file.path().filename().native();
        Check(parsed && parsed->scripted && parsed->scripted->duration == replay.GetNamedNumber(L"duration"),
              description + L" duration");
        if (!parsed || !parsed->scripted) continue;
        for (const auto& item : replay.GetNamedArray(L"samples")) {
            const auto sample = item.GetObject();
            const auto time = sample.GetNamedNumber(L"t");
            Check(Matches(parsed->scripted->Sample(time), sample), description + L" at " + std::to_wstring(time));
        }
    }
    const auto crab = LoadBuiltInEncounter(ID_CRAB_ENCOUNTER);
    auto native = JsonObject::Parse(winrt::to_hstring(Read(L"encounters/crab/crab.meltyencounter")));
    const auto moves = native.GetNamedObject(L"choreography");
    moves.Insert(L"dashChance", JsonValue::CreateNumberValue(1.2));
    std::wstring nativeError;
    Check(!ParseEncounter(winrt::to_string(native.Stringify()), nativeError, true) &&
          nativeError.find(L"choreography.dashChance:") == 0, L"native choreography refuses an out-of-range chance");
    moves.Insert(L"dashChance", JsonValue::CreateNumberValue(0.25));
    const auto idle = native.GetNamedObject(L"trigger").GetNamedObject(L"idle");
    idle.Insert(L"rounds", JsonArray::Parse(L"[1, 1.5]"));
    Check(!ParseEncounter(winrt::to_string(native.Stringify()), nativeError, true) &&
          nativeError.find(L"trigger.idle.rounds[1]:") == 0, L"native idle validation names the invalid pair item");
    const auto ball = LoadBuiltInEncounter(ID_PAPER_BALL);
    Check(crab && crab->crab && crab->metadata.id == L"crab" && !crab->scripted, L"built-in native crab");
    Check(ball && ball->scripted && ball->metadata.id == L"paper-ball" && std::abs(ball->scripted->top - (150 + std::hypot(9.0f, 9.0f))) < 0.01f,
          L"the rotating Paper Ball reserves its half-diagonal at the start");
}

class TestFolder {
public:
    TestFolder() : path(fs::temp_directory_path() / (L"meltycat-encounter-tests-" +
        std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(GetTickCount64()))) {
        if (!fs::create_directory(path)) throw std::runtime_error("could not create test folder");
    }
    ~TestFolder() {
        std::error_code error;
        fs::remove_all(path, error);
    }
    const fs::path path;
};

void CheckLibraryAndStage() {
    TestFolder folder;
    const auto imports = folder.path / L"encounters", settings = folder.path / L"enabled.txt";
    fs::create_directory(imports);
    const auto bytes = Read(L"encounters/files/accept/jump.meltyencounter");
    std::wstring error;
    const auto file = ParseEncounter(bytes, error);
    if (!file) throw std::runtime_error("valid fixture refused");
    const auto& id = file->metadata.id;
    const auto installed = imports / (id + encounterExtension);

    Put(imports / L"wrong-id.meltyencounter", bytes);
    Put(imports / L"malformed.meltyencounter", "not json");
    Put(imports / L"note.txt", bytes);
    Library library(imports, settings);
    Check(library.Entries().size() == 2 && !library.Enabled(L"paper-ball"), L"only built-ins listed, Paper Ball off");
    Check(!library.FirstTrashListener(), L"no enabled trash listener by default");
    Check(library.Save(*file, bytes, false, error) && library.Enabled(id) && Read(installed) == bytes,
          L"new import installed and enabled");
    Check(library.FirstTrashListener() && library.FirstTrashListener()->metadata.id == id,
          L"first imported listener selected when Paper Ball is off");
    Check(library.SetEnabled(L"paper-ball", true) && library.FirstTrashListener()->metadata.id == L"paper-ball",
          L"Paper Ball has priority over an imported listener");
    Check(library.SetEnabled(id, false), L"disable imported encounter");
    const auto versionPosition = bytes.find("\"version\":");
    auto changed = bytes;
    const auto start = changed.find('"', versionPosition + 10);
    const auto end = changed.find('"', start + 1);
    changed.replace(start + 1, end - start - 1, "updated");
    const auto replacement = ParseEncounter(changed, error);
    if (!replacement) throw std::runtime_error("could not prepare updated fixture");
    Check(library.Save(*replacement, changed, true, error) && !library.Enabled(id) &&
          library.Find(id)->metadata.version == L"updated", L"update keeps the switch off");
    Check(library.SetEnabled(id, true) && library.Save(*file, bytes, true, error) && library.Enabled(id),
          L"update keeps the switch on");

    const auto lock = CreateFileW(installed.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                  OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock == INVALID_HANDLE_VALUE) throw std::runtime_error("could not lock installed fixture");
    Check(!library.Save(*replacement, changed, true, error) && library.Enabled(id) && Read(installed) == bytes,
          L"a failed replacement leaves the previous complete file and switch");
    Check(!library.Remove(id, error) && library.Enabled(id), L"a failed removal leaves the switch on");
    CloseHandle(lock);

    ScriptedStage stage;
    const auto now = Clock::now();
    const auto ball = library.Find(L"paper-ball");
    Check(library.SetEnabled(L"paper-ball", false), L"disable Paper Ball before Try");
    Check(stage.Start(ball, true, now) && !stage.Start(library.Find(id), true, now),
          L"Try ignores the switch and holds a single stage");
    const auto first = stage.Frame(now, true, library);
    const auto stalled = stage.Frame(now + 5s, true, library);
    Check(first.asset && first.asset->y == -150 && stalled.asset && stalled.asset->y < -140,
          L"active timeline starts above the cat and caps a stalled frame at 0.1 seconds");
    Check(!stage.Frame(now + 6s, false, library).asset && !stage.Active(),
          L"loss of safe perch releases the stage and asset");
    Check(!stage.Frame(now + 7s, true, library).asset && !stage.Active(),
          L"unblocking does not resume a cancelled encounter");
    Check(stage.Start(library.Find(id), false, now), L"event starts an enabled import");
    stage.Cancel(id);
    Check(!stage.Active() && !stage.Frame(now, true, library).request, L"remove or update clears the active cue");
    Check(library.Remove(id, error) && !fs::exists(installed) && !library.Enabled(id),
          L"successful removal deletes the file and forgets the switch");
    Check(library.Save(*file, bytes, false, error) && library.Enabled(id), L"reimport after removal starts enabled");
    Check(Library(imports, settings).Enabled(id), L"enabled setting survives reload");
    Check(Read(imports / L"wrong-id.meltyencounter") == bytes && Read(imports / L"malformed.meltyencounter") == "not json",
          L"manual mismatches and invalid content remain untouched");

    const auto blocked = folder.path / L"blocked";
    Library cannotSave(blocked, folder.path / L"missing" / L"enabled.txt");
    Check(!cannotSave.Save(*file, bytes, false, error) && !cannotSave.Find(id) && !cannotSave.Enabled(id) &&
          !fs::exists(blocked / (id + encounterExtension)), L"failed settings write rolls back a new import");

    TrashBaseline count;
    Check(!count.Observe(RecycleBinCount{7, 4}) && !count.Observe(RecycleBinCount{7, 4}) &&
          count.Observe(RecycleBinCount{7, 7}) && !count.Observe(std::nullopt) &&
          !count.Observe(RecycleBinCount{7, 6}) && !count.Observe(RecycleBinCount{3, 99}),
          L"count baseline, one coalesced rise, query error, restore and drive topology");
    count.Reset();
    Check(!count.Observe(RecycleBinCount{3, 100}), L"re-enable takes a fresh baseline");
}

void CheckScriptedPeek() {
    cat::Animation animation;
    const auto now = Clock::now();
    ScriptedFrame peek{false, AssetPosition{-100, 50, 1}, GuestRequest::Peek};
    peek.ApplyRequest(animation);
    cat::Pose pose{};
    for (int i = 0; i < 90; ++i) {
        pose = animation.Sample(now + i * 16ms, {50, 50}, 1, i == 0);
    }
    Check(pose.alert == 0 && animation.CatLooking() && pose.peekTarget && pose.peekTarget->X == -100,
          L"Scripted peek aims while the cat remains asleep");
    ScriptedFrame fallback{false, {}, GuestRequest::Peek};
    fallback.ApplyRequest(animation);
    pose = animation.Sample(now + 2s, {50, 50}, 1, false);
    Check(pose.peekTarget && pose.peekTarget->X == -20 && pose.peekTarget->Y == 72,
          L"Scripted peek without an asset aims at the fallback point");

    const SkinLibrary skins(fs::path{});
    const Placement placement{nullptr, {500, 200}, 1, 1, 0, 200, {0, 0, 1700, 900}};
    DisplayedFrame left{placement, pose, skins.Find("black"), false, 255, {}, {}, {}};
    left.pose.peekTarget = Gdiplus::PointF{-100, 50};
    auto right = left;
    right.pose.peekTarget = Gdiplus::PointF{240, 50};
    Surface imageA, imageB;
    if (!RenderCat(imageA, left) || !RenderCat(imageB, right)) {
        Check(false, L"render aimed peek images");
        return;
    }
    const auto a = reinterpret_cast<const std::uint32_t*>(imageA.Pixels());
    const auto b = reinterpret_cast<const std::uint32_t*>(imageB.Pixels());
    const int total = cat::width * cat::height;
    int changed = 0;
    for (int i = 0; i < total; ++i) if (a[i] != b[i]) ++changed;
    Check(changed > 0 && changed < 150, L"moving the aimed peek changes pupil pixels only");
}

void CheckVectorFade() {
    std::wstring error;
    const auto path = cat::ParseVectorPath(L"M 1 1 H 17 V 17 H 1 Z", error);
    if (!path) throw std::runtime_error("could not prepare vector fade check");
    const VectorAsset asset{L"overlap", 18, 18, {
        {*path, Gdiplus::Color(255, 255, 0, 0), {}, 0},
        {*path, Gdiplus::Color(255, 0, 0, 255), {}, 0},
    }};
    Gdiplus::Bitmap bitmap(24, 24, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
        DrawVectorAsset(graphics, asset, {12, 12, 0.5f});
    }
    Gdiplus::Color pixel;
    Check(bitmap.GetPixel(12, 12, &pixel) == Gdiplus::Ok && pixel.GetAlpha() >= 126 &&
          pixel.GetAlpha() <= 128 && pixel.GetRed() == 0 && pixel.GetBlue() >= 253,
          L"opacity fades overlapping vector shapes as one composited asset");
}

void CheckClockwiseVectorRotation() {
    std::wstring error;
    const auto path = cat::ParseVectorPath(L"M 12 7 H 16 V 11 H 12 Z", error);
    if (!path) throw std::runtime_error("could not prepare rotation marker");
    const VectorAsset asset{L"marker", 18, 18, {{*path, Gdiplus::Color(255, 0, 0, 255), {}, 0}}};
    Gdiplus::Bitmap bitmap(32, 32, PixelFormat32bppPARGB);
    {
        Gdiplus::Graphics graphics(&bitmap);
        graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
        DrawVectorAsset(graphics, asset, {16, 16, 0.5f, 90});
    }
    Gdiplus::Color below, right;
    Check(bitmap.GetPixel(16, 21, &below) == Gdiplus::Ok &&
          bitmap.GetPixel(21, 16, &right) == Gdiplus::Ok &&
          below.GetAlpha() >= 126 && below.GetAlpha() <= 128 && right.GetAlpha() == 0,
          L"positive rotation turns a fading asset clockwise around its centre");
}

void CheckNativeStage() {
    auto ballFile = LoadBuiltInEncounter(ID_PAPER_BALL);
    if (!ballFile || !ballFile->scripted) return;
    const auto ball = std::make_shared<EncounterFile>(std::move(*ballFile));
    const SkinLibrary skins(fs::path{});
    const auto skin = skins.Find("black");
    cat::Pose pose{};
    const Placement clipped{nullptr, {500, 25}, 1.5f, 1, 12, 485, {0, 0, 1700, 900}};
    DisplayedFrame frame{clipped, pose, skin, false, 255, {}, ball, ball->scripted->Sample(0).asset};
    Check(frame.TopOutset() == 25 && frame.LeftOutset() == 230,
          L"the scripted overlay clips vertically at the work area and retains the roll beside a narrow window");
    Surface stage;
    Check(RenderCat(stage, frame) && stage.Size().cx == 566 && stage.Size().cy == 322,
          L"the actual layered surface preserves the cat box at 150 percent");
    const auto placement = frame.placement;
    frame.asset = ball->scripted->Sample(0.55).asset;
    Check(frame.asset && frame.asset->x == 56 && frame.asset->y == 17 &&
          RenderCat(stage, frame), L"Paper Ball reaches the recorded head location after clipping");
    if (stage.Handle()) {
        const auto pixels = reinterpret_cast<const std::uint32_t*>(stage.Pixels());
        const auto x = frame.LeftOutset() + std::lround(56 * placement.scale);
        const auto y = frame.TopOutset() + placement.topPadding + std::lround(17 * placement.scale);
        Check((pixels[y * stage.Size().cx + x] >> 24) == 255, L"the ball draws at the scaled head location");
    }
    frame.asset = ball->scripted->Sample(2.0).asset;
    if (frame.asset && RenderCat(stage, frame)) {
        const auto pixels = reinterpret_cast<const std::uint32_t*>(stage.Pixels());
        const auto x = frame.LeftOutset() + std::lround(frame.asset->x * placement.scale);
        const auto y = frame.TopOutset() + placement.topPadding + std::lround(frame.asset->y * placement.scale);
        Check(placement.origin.x + std::lround(frame.asset->x * placement.scale) < placement.leftEdge &&
              (pixels[y * stage.Size().cx + x] >> 24) > 0, L"the Paper Ball remains visible past a narrow ledge");
    } else {
        Check(false, L"render the Paper Ball during its roll");
    }
    frame.placement.origin.x = 55;
    Check(frame.LeftOutset() == 55, L"the scripted overlay respects the monitor's left work-area edge");
    frame.placement = {nullptr, {-800, 315}, 1.0f, 1, 16, -1100, {-1200, 0, 0, 900}};
    frame.asset = ball->scripted->Sample(0).asset;
    Check(frame.TopOutset() == 147 && frame.LeftOutset() == 153 && RenderCat(stage, frame),
          L"negative-coordinate display retains the full rotated start and the roll");
    const auto instance = GetModuleHandleW(nullptr);
    const WNDCLASSW type{0, WindowProc, 0, 0, instance, nullptr, nullptr, nullptr, nullptr, windowClass};
    const bool registered = RegisterClassW(&type) != 0;
    const auto window = registered ? CreateOverlay(L"Windows encounter verification") : nullptr;
    if (window) {
        const POINT origin{frame.placement.origin.x - frame.LeftOutset(), frame.placement.origin.y - frame.TopOutset()};
        const bool presented = Present(window, stage, origin, 255, false);
        const auto style = GetWindowLongPtrW(window, GWL_EXSTYLE);
        RECT actual{};
        GetWindowRect(window, &actual);
        Check(presented && actual.top == origin.y && actual.left == origin.x &&
              (style & (WS_EX_LAYERED | WS_EX_TRANSPARENT)) == (WS_EX_LAYERED | WS_EX_TRANSPARENT) &&
              SendMessageW(window, WM_NCHITTEST, 0, 0) == HTTRANSPARENT,
              L"Win32 presents the expanded hidden overlay with its click-through style and hit test");
        DestroyWindow(window);
    } else {
        Check(false, L"create the hidden native overlay");
    }
}

void CheckPerchRasterReuse() {
    DisplayedFrame frame{{nullptr, {360, 215}, 1.0f, 1, 12, 200, {0, 0, 1000, 800}},
        {{80, 180}, 0, 0, 0, 1, 0, 0, 0.4f, 3}, std::make_shared<cat::SkinSpec>(), false, 255, {}, {}, {}};
    DreamRaster cache;
    Surface full, reused;
    const auto pixelsMatch = [&] {
        if (!RenderCat(full, frame) || !cache.Render(reused, frame)) return false;
        const auto size = full.Size();
        return reused.Size().cx == size.cx && reused.Size().cy == size.cy &&
               std::memcmp(full.Pixels(), reused.Pixels(), static_cast<std::size_t>(size.cx) * size.cy * 4) == 0;
    };
    Check(pixelsMatch(), L"first cached dream frame exactly matches a full redraw");
    frame.pose.dreamAge = 1.3f;
    frame.placement.origin.x += 30;
    Check(pixelsMatch(), L"next dream frame restores the base without stale Z pixels");
    frame.placement.scale = 1.5f;
    frame.placement.topPadding = 18;
    frame.pose.earTwitch = 0.3f;
    Check(pixelsMatch(), L"scale, padding and ear movement invalidate cached dream pixels");
    frame.pose.dreamCount = 0;
    Check(pixelsMatch(), L"ending the dream clears the Z pixels");

    std::optional<DisplayedFrame> previous = frame;
    frame.placement.origin.y += 15;
    const HWND window = CreateWindowExW(WS_EX_LAYERED | WS_EX_NOACTIVATE, L"STATIC", L"",
                                        WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    const auto origin = frame.OverlayOrigin();
    RECT actual{};
    const bool moved = window && frame.SameDrawing(*previous) &&
                       PresentCat(window, reused, cache, *previous, std::nullopt, false) &&
                       PresentCat(window, reused, cache, frame, previous, false) && GetWindowRect(window, &actual);
    Check(moved && actual.left == origin.x && actual.top == origin.y &&
          actual.right - actual.left == reused.Size().cx && actual.bottom - actual.top == reused.Size().cy,
          L"moving a perch with identical pixels only changes the layer position");
    auto musicFrame = frame;
    const auto provesRedraw = [&](const DisplayedFrame& before, const DisplayedFrame& after) {
        if (!window || !RenderCat(full, after) || !PresentCat(window, reused, cache, before, std::nullopt, false)) return false;
        const auto size = full.Size();
        const auto bytes = static_cast<std::size_t>(size.cx) * size.cy * 4;
        return std::memcmp(full.Pixels(), reused.Pixels(), bytes) != 0 &&
            PresentCat(window, reused, cache, after, before, false) &&
            std::memcmp(full.Pixels(), reused.Pixels(), bytes) == 0;
    };
    musicFrame.pose.grooveTilt = 1.0f;
    Check(provesRedraw(frame, musicFrame), L"a sway-only pose change redraws the Win32 layer");
    musicFrame.pose.grooveTilt = 0;
    musicFrame.pose.grooveNod = 1.0f;
    Check(provesRedraw(frame, musicFrame), L"a nod-only pose change redraws the Win32 layer");
    if (window) DestroyWindow(window);
    frame.pose.eyeOpen = 0.6f;
    frame.pose.peekTarget = Gdiplus::PointF{60, 160};
    Check(!frame.SameDrawing(*previous), L"a changed gaze forces a redraw");
    previous = frame;
    frame.pose.peekTarget->X += 60;
    Check(!frame.SameDrawing(*previous), L"an aimed peek can change pixels while the cat remains asleep");
}

} // namespace

int main() {
    try {
        winrt::init_apartment(winrt::apartment_type::single_threaded);
        Gdiplus::GdiplusStartupInput options;
        ULONG_PTR graphics = 0;
        if (Gdiplus::GdiplusStartup(&graphics, &options, nullptr) != Gdiplus::Ok) return 1;
        CheckCatSize();
        CheckSharedFiles();
        CheckLibraryAndStage();
        CheckNativeStage();
        CheckVectorFade();
        CheckClockwiseVectorRotation();
        CheckScriptedPeek();
        CheckPerchRasterReuse();
        Gdiplus::GdiplusShutdown(graphics);
        winrt::uninit_apartment();
        return failures ? 1 : 0;
    } catch (const std::exception& error) {
        std::cerr << "Windows encounter tests: " << error.what() << '\n';
        return 1;
    } catch (const winrt::hresult_error& error) {
        std::wcerr << L"Windows encounter tests: " << error.message().c_str() << L'\n';
        return 1;
    }
}
