#include "../src/encounters.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {

using namespace encounters;
using namespace std::chrono_literals;
using namespace winrt::Windows::Data::Json;
namespace fs = std::filesystem;

class ReplayDirectory {
public:
    ReplayDirectory() {
        auto path = fs::temp_directory_path() / (L"meltycat-replay-" + std::to_wstring(GetCurrentProcessId()) +
                                                L"-" + std::to_wstring(GetTickCount64()));
        if (!fs::create_directory(path)) throw std::runtime_error("could not create isolated replay directory");
        path_ = std::move(path);
    }

    ~ReplayDirectory() {
        std::error_code error;
        for (fs::directory_iterator entry(path_, error), end; !error && entry != end; entry.increment(error)) {
            std::error_code removeError;
            fs::remove(entry->path(), removeError);
        }
        fs::remove(path_, error);
    }

    const fs::path& Path() const { return path_; }

    fs::path File(std::wstring_view name) const {
        const fs::path leaf(name);
        if (leaf.empty() || leaf.filename() != leaf || name == L"." || name == L".." ||
            name.find(L':') != std::wstring_view::npos) throw std::runtime_error("invalid replay path");
        return path_ / leaf;
    }

    void Write(const std::wstring& name, std::string_view bytes, WallClock::time_point now) const {
        const auto temp = path_ / L".replay-tmp";
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
            if (!out) throw std::runtime_error("could not write replay step");
        }
        {
            const HANDLE file = CreateFileW(temp.c_str(), FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_DELETE,
                                            nullptr, OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) throw std::runtime_error("could not open replay step for timestamp");
            const winrt::handle handle{file};
            using FileDuration = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
            ULARGE_INTEGER time{};
            time.QuadPart = static_cast<ULONGLONG>(std::chrono::duration_cast<FileDuration>(now.time_since_epoch()).count()
                                                   + 116444736000000000LL);
            const FILETIME written{time.LowPart, time.HighPart};
            if (!SetFileTime(handle.get(), nullptr, nullptr, &written)) throw std::runtime_error("could not set replay mtime");
        }
        if (!MoveFileExW(temp.c_str(), File(name).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            throw std::runtime_error("could not replace replay snapshot");
        }
    }

private:
    fs::path path_;
};

void Check(bool condition, std::string_view label, int& failures) {
    std::cout << (condition ? "PASS " : "FAIL ") << label << '\n';
    failures += !condition;
}

std::wstring_view PresenceName(Presence presence) {
    switch (presence) {
    case Presence::Present: return L"present";
    case Presence::Lingering: return L"lingering";
    case Presence::Absent: return L"absent";
    }
    return {};
}

int RunReplay(const fs::path& file, Scene scene) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("could not open shared replay");
    const std::string data(std::istreambuf_iterator<char>{stream}, {});
    const auto replay = JsonObject::Parse(winrt::to_hstring(data));
    const auto start = ParseUtc(replay.GetNamedString(L"start"));
    if (!start || replay.GetNamedString(L"format") != L"meltycat-signal-replay" ||
        replay.GetNamedNumber(L"formatVersion") != 1) throw std::runtime_error("invalid shared replay header");
    scene.linger = std::chrono::duration<double>(replay.GetNamedNumber(L"lingerSeconds"));
    const ReplayDirectory directory;
    SignalReader reader(directory.Path());
    Trigger trigger;
    int assertions = 0;
    int index = 0;
    for (const auto& value : replay.GetNamedArray(L"steps")) {
        ++index;
        const auto step = value.GetObject();
        const auto offset = std::chrono::duration<double>(step.GetNamedNumber(L"at"));
        const auto wall = *start + std::chrono::duration_cast<WallClock::duration>(offset);
        const Clock::time_point now(std::chrono::duration_cast<Clock::duration>(offset));
        if (const auto write = step.TryLookup(L"write")) {
            const auto text = step.TryLookup(L"text");
            const auto bytes = text ? text.GetString() : step.GetNamedValue(L"snapshot").Stringify();
            directory.Write(std::wstring(write.GetString()), winrt::to_string(bytes), wall);
        }
        if (const auto remove = step.TryLookup(L"remove")) fs::remove(directory.File(remove.GetString()));
        if (step.GetNamedBoolean(L"restartReader", false)) {
            reader = SignalReader(directory.Path());
            trigger = Trigger{};
        }
        const auto actual = reader.Read(wall);
        trigger.Update(scene, actual, now);
        if (const auto expected = step.TryLookup(L"expect")) {
            ++assertions;
            const auto row = expected.GetObject();
            const auto names = row.GetNamedArray(L"valid");
            const bool namesMatch = names.Size() == actual.size() &&
                std::equal(actual.begin(), actual.end(), names.begin(), [](const auto& snapshot, const auto& name) {
                    return snapshot.name == std::wstring_view(name.GetString());
                });
            if (!namesMatch || row.GetNamedString(L"guest") != PresenceName(trigger.State(scene, now))) {
                throw std::runtime_error("comparison failed at step " + std::to_string(index));
            }
        }
    }
    return assertions;
}

void CheckReplays(const fs::path& source, const Scene& scene, int& failures) {
    int count = 0;
    int assertions = 0;
    for (const auto& entry : fs::directory_iterator(source)) {
        if (entry.path().extension() != L".json") continue;
        ++count;
        try {
            const int passed = RunReplay(entry.path(), scene);
            assertions += passed;
            std::cout << "PASS " << entry.path().filename().string() << " (" << passed << " assertions)\n";
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << entry.path().filename().string() << ": " << error.what() << '\n';
        }
    }
    Check(count > 0 && assertions > 0, "the native reader ran the shared replay directory", failures);
    std::cout << "Shared replay coverage: " << count << " files, " << assertions << " passing assertions\n";
}

void CheckChoreography(Scene scene, int& failures) {
    scene.farDistance = 50;
    scene.nearDistance = 20;
    scene.waitMin = scene.waitMax = 0.2f;
    scene.approachSpeed = 20;
    scene.retreatSpeed = 40;
    scene.react = 0.5f;
    scene.resume = 0.3f;
    Choreography crab;
    const auto next = [&](bool attention = true, bool brace = false) {
        return crab.Advance(scene, Presence::Present, 200.0f, false, attention, brace, 0.1f);
    };
    auto frame = crab.Advance(scene, Presence::Present, 200.0f, false, false, false, 0);
    Check(frame.visible && frame.distance == 90 && frame.opacity == 0 && frame.request == HuntLevel::LevelOne,
          "the guest enters from the bounded outside point", failures);
    for (int i = 0; i < 60 && frame.distance >= scene.farDistance; ++i) frame = next();
    Check(frame.distance < scene.farDistance && frame.distance > scene.nearDistance,
          "the guest waits at the far point and starts approaching", failures);
    const float interruptedAt = frame.distance;
    for (int i = 0; i < 10; ++i) frame = next(false);
    Check(frame.distance == interruptedAt, "the guest pauses on loss of attention during approach", failures);
    next();
    Check(next().distance == interruptedAt, "recovering attention respects the resume delay", failures);
    for (int i = 0; i < 50 && frame.request != HuntLevel::LevelTwo; ++i) frame = next();
    Check(frame.distance == scene.nearDistance && frame.request == HuntLevel::LevelTwo,
          "the level-two request begins at the actual near point", failures);
    for (int i = 0; i < 100; ++i) frame = next();
    Check(frame.distance == scene.nearDistance && frame.request == HuntLevel::LevelTwo,
          "there is no timed retreat in the absence of a brace at the guest", failures);
    frame = next(false, true);
    Check(frame.request == HuntLevel::LevelOne && frame.distance == scene.nearDistance,
          "an unrelated brace does not trigger retreat and the guest drops to level one", failures);
    for (int i = 0; i < 5; ++i) frame = next();
    for (int i = 0; i < 4; ++i) frame = next(true, true);
    Check(frame.request == HuntLevel::LevelTwo, "a partial reaction interval does not trigger retreat", failures);
    for (int i = 0; i < 2; ++i) frame = next(true, true);
    frame = next(false);
    Check(frame.distance > scene.nearDistance && frame.request == HuntLevel::LevelOne,
          "a sustained target-specific brace starts retreat, which keeps moving if interrupted", failures);

    frame = crab.Advance(scene, Presence::Lingering, std::nullopt, false, true, false, 0.1f);
    Check(!frame.visible && !frame.request, "losing the perch hides the guest and releases its request", failures);
    frame = crab.Advance(scene, Presence::Lingering, 25.0f, false, true, false, 0.1f);
    Check(frame.visible && frame.distance <= 25 && frame.leftExtent <= 25 + crabWidth,
          "a narrower perch clips the guest's room, including its footprint", failures);
    frame = crab.Advance(scene, Presence::Present, 200.0f, true, true, false, 0.1f);
    Check(frame.visible && frame.distance == scene.farDistance && frame.opacity == 1,
          "reduced motion shows a stationary guest at the far point", failures);
    frame = crab.Advance(scene, Presence::Absent, 200.0f, true, true, false, 0.1f);
    Check(!frame.visible && !frame.request, "reduced-motion cancellation removes the guest immediately", failures);

    for (int i = 0; i < 12; ++i) next();
    frame = crab.Advance(scene, Presence::Absent, 200.0f, false, true, false, 0.1f);
    const float leaving = frame.distance;
    Check(frame.visible && !frame.request && leaving > scene.farDistance,
          "losing the last signal starts departure and releases the guest request", failures);
    frame = next();
    Check(frame.visible && frame.request == HuntLevel::LevelOne && frame.distance < leaving,
          "a new active signal reverses departure and starts a new entrance", failures);
}

void CheckDrawing(int& failures) {
    using namespace Gdiplus;
    GdiplusStartupInput input;
    ULONG_PTR token = 0;
    const bool started = GdiplusStartup(&token, &input, nullptr) == Ok;
    Check(started, "GDI+ starts for the Windows fixture rendering test", failures);
    if (!started) return;
    {
        Bitmap bitmap(224, 190, PixelFormat32bppARGB);
        Graphics graphics(&bitmap);
        graphics.Clear(Color(0, 0, 0, 0));
        graphics.TranslateTransform(150.0f, 0.0f);
        DrawCrab(graphics, {true, 96.0f, 126.0f, 0, 1.0f, std::nullopt});
        Color shell;
        Color empty;
        const bool drawn = bitmap.GetPixel(39, 65, &shell) == Ok && bitmap.GetPixel(9, 65, &empty) == Ok;
        Check(drawn && shell.GetValue() == Color(255, 0xE3, 0x57, 0x30).GetValue() && empty.GetA() == 0,
              "GDI+ paints the placeholder at the requested gap inside a transparent footprint", failures);
    }
    GdiplusShutdown(token);
}

} // namespace

int main() {
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    int failures = 0;
    try {
        const auto scene = LoadCrabScene();
        Check(scene.has_value(), "the executable resource contains a valid shared Crab Scene", failures);
        if (scene) {
            CheckReplays(L"encounters/replays", *scene, failures);
            CheckChoreography(*scene, failures);
            CheckDrawing(failures);
        }
        Check(ParseUtc(L"2026-11-28T23:00:00.0000001Z") > ParseUtc(L"2026-11-28T23:00:00Z") &&
              !ParseUtc(L"2026-02-30T23:00:00Z") && !ParseUtc(L"2026-11-28T23:00:00+00:00"),
              "timestamp validation preserves UTC fractions and rejects invalid dates or offsets", failures);
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        ++failures;
    }
    winrt::uninit_apartment();
    return failures ? 1 : 0;
}
