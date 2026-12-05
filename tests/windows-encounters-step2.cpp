#include "../src/encounters.h"

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <thread>

namespace {

using namespace encounters;
using namespace std::chrono_literals;
using namespace winrt::Windows::Data::Json;
namespace fs = std::filesystem;

template<class Operation>
bool RetryFileOperation(Operation operation) {
    const auto deadline = Clock::now() + 100ms;
    do {
        if (operation()) return true;
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION) return false;
        Sleep(1);
    } while (Clock::now() < deadline);
    return false;
}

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
        const auto path = File(name);
        if (!RetryFileOperation([&] {
                return MoveFileExW(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
            })) {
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

JsonObject ReadReplay(const fs::path& file) {
    std::ifstream stream(file, std::ios::binary);
    if (!stream) throw std::runtime_error("could not open shared replay");
    const std::string data(std::istreambuf_iterator<char>{stream}, {});
    return JsonObject::Parse(winrt::to_hstring(data));
}

int RunReplay(const fs::path& file) {
    const auto replay = ReadReplay(file);
    const auto start = ParseUtc(replay.GetNamedString(L"start"));
    if (!start || replay.GetNamedString(L"format") != L"meltycat-signal-replay" ||
        replay.GetNamedNumber(L"formatVersion") != 1) throw std::runtime_error("invalid shared replay header");
    const auto config = replay.GetNamedObject(L"trigger");
    const auto signal = config.GetNamedObject(L"signal");
    Scene scene;
    for (const auto& source : signal.GetNamedArray(L"sources")) scene.sources.emplace_back(source.GetString());
    for (const auto& state : signal.GetNamedArray(L"states")) {
        const auto value = state.GetString();
        if (value == L"working") scene.states.push_back(WorkState::Working);
        else if (value == L"waiting") scene.states.push_back(WorkState::Waiting);
        else throw std::runtime_error("unknown state in replay trigger");
    }
    const auto linger = config.GetNamedNumber(L"lingerSeconds");
    if (scene.sources.empty() || scene.states.empty() || !std::isfinite(linger) || linger < 0) {
        throw std::runtime_error("invalid signal replay trigger");
    }
    scene.linger = std::chrono::duration<double>(linger);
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

struct IdleReplayInputs {
    bool asleep = false;
    Presence signal = Presence::Absent;
    bool fits = true;
    bool reduceMotion = false;
    bool paused = false;

    void Set(const JsonObject& change) {
        asleep = change.GetNamedBoolean(L"asleep", asleep);
        fits = change.GetNamedBoolean(L"fits", fits);
        reduceMotion = change.GetNamedBoolean(L"reduceMotion", reduceMotion);
        paused = change.GetNamedBoolean(L"paused", paused);
        if (const auto value = change.TryLookup(L"signal")) {
            const auto name = value.GetString();
            if (name == L"absent") signal = Presence::Absent;
            else if (name == L"present") signal = Presence::Present;
            else if (name == L"lingering") signal = Presence::Lingering;
            else throw std::runtime_error("invalid idle replay signal presence");
        }
    }
};

int RunIdleReplay(const fs::path& file) {
    const auto replay = ReadReplay(file);
    if (replay.GetNamedString(L"format") != L"meltycat-idle-replay" || replay.GetNamedNumber(L"formatVersion") != 1) {
        throw std::runtime_error("invalid idle replay header");
    }
    const auto rules = ParseIdleRules(winrt::to_string(replay.GetNamedObject(L"trigger").GetNamedObject(L"idle").Stringify()));
    if (!rules) throw std::runtime_error("invalid idle replay trigger");
    const auto rolls = replay.GetNamedArray(L"rolls");
    const auto cooldowns = replay.GetNamedArray(L"cooldowns");
    uint32_t rollIndex = 0, cooldownIndex = 0;
    IdleReplayInputs inputs;
    IdleTrigger idle;
    idle.ResetVisit(replay.GetNamedBoolean(L"firstVisitCertain"));

    std::vector<std::pair<int, JsonObject>> steps;
    for (const auto& value : replay.GetNamedArray(L"steps")) {
        auto step = value.GetObject();
        const auto time = step.GetNamedNumber(L"at") * 10;
        const auto tick = std::round(time);
        if (!(tick >= 0 && tick < std::numeric_limits<int>::max()) || std::abs(tick - time) > 1e-6 ||
            (!steps.empty() && tick < steps.back().first)) {
            throw std::runtime_error("idle replay steps must be ordered on 0.1 s boundaries");
        }
        steps.emplace_back(static_cast<int>(tick), std::move(step));
    }
    if (steps.empty()) throw std::runtime_error("empty idle replay");

    auto next = steps.begin();
    auto presence = Presence::Absent;
    bool guestOut = true;
    int assertions = 0;
    for (int tick = 0; tick <= steps.back().first; ++tick) {
        const auto first = next;
        for (; next != steps.end() && next->first == tick; ++next) {
            const auto& step = next->second;
            if (const auto set = step.TryLookup(L"set")) inputs.Set(set.GetObject());
            if (const auto event = step.TryLookup(L"event")) {
                const auto name = event.GetString();
                if (name == L"roundEnded") {
                    idle.RoundEnded();
                } else if (name == L"left") {
                    if (cooldownIndex == cooldowns.Size()) throw std::runtime_error("idle replay exhausted cooldowns");
                    const auto cooldown = cooldowns.GetNumberAt(cooldownIndex++);
                    if (!(cooldown >= rules->cooldown.minimum && cooldown <= rules->cooldown.maximum)) {
                        throw std::runtime_error("idle replay cooldown is outside its range");
                    }
                    idle.Left(cooldown);
                    guestOut = true;
                } else {
                    throw std::runtime_error("unknown idle replay event");
                }
            }
        }
        if (!inputs.paused) {
            idle.Observe(tick == 0 ? 0.0 : 0.1, inputs.asleep, guestOut, inputs.reduceMotion);
            if (idle.Ready(*rules, inputs.signal, guestOut, inputs.fits, inputs.reduceMotion)) {
                if (rollIndex == rolls.Size()) throw std::runtime_error("idle replay exhausted rolls");
                const auto roll = rolls.GetObjectAt(rollIndex++);
                const bool hit = roll.GetNamedBoolean(L"hit") || idle.Certain();
                const double rounds = hit ? roll.GetNamedNumber(L"rounds") : 0;
                if (hit && (!(rounds >= rules->minimumRounds && rounds <= rules->maximumRounds) ||
                            std::floor(rounds) != rounds)) {
                    throw std::runtime_error("idle replay roll is outside its round range");
                }
                idle.Roll(static_cast<int>(rounds));
            }
            presence = idle.Visiting() ? Presence::Present : inputs.signal;
            if (presence != Presence::Absent) guestOut = false;
        }
        for (auto check = first; check != next; ++check) {
            if (const auto expected = check->second.TryLookup(L"expect")) {
                ++assertions;
                const auto result = expected.GetObject();
                if (result.GetNamedString(L"guest") != PresenceName(presence) ||
                    result.GetNamedNumber(L"roundsLeft", idle.RoundsLeft()) != idle.RoundsLeft()) {
                    throw std::runtime_error("idle replay comparison failed at tick " + std::to_string(tick));
                }
            }
        }
    }
    return assertions;
}


void CheckReplays(const fs::path& source, int (*run)(const fs::path&), std::string_view label, int& failures) {
    int count = 0;
    int assertions = 0;
    for (const auto& entry : fs::directory_iterator(source)) {
        if (entry.path().extension() != L".json") continue;
        ++count;
        try {
            const int passed = run(entry.path());
            assertions += passed;
            std::cout << "PASS " << entry.path().filename().string() << " (" << passed << " assertions)\n";
        } catch (const std::exception& error) {
            ++failures;
            std::cerr << "FAIL " << entry.path().filename().string() << ": " << error.what() << '\n';
        }
    }
    Check(count > 0 && assertions > 0, label, failures);
    std::cout << label << " coverage: " << count << " files, " << assertions << " passing assertions\n";
}

void CheckConcurrentPublication(int& failures) {
    const ReplayDirectory directory;
    const auto now = *ParseUtc(L"2026-11-28T23:00:00Z");
    const std::wstring name = L"codex.concurrent.json";
    const auto path = directory.File(name);
    const std::string prefix = R"({"protocol":"meltycat-signal","protocolVersion":1,"source":"codex","instance":"concurrent","updatedAt":"2026-11-28T23:00:00Z","ttlSeconds":900,"state":)";
    const std::string working = prefix + R"("working","padding":"left"})";
    const std::string waiting = prefix + R"("waiting","padding":"a different length"})";
    directory.Write(name, working, now);
    std::atomic<bool> finished{false};
    bool writerOkay = true;
    std::thread writer([&] {
        try {
            for (int round = 0; round < 75; ++round) {
                const auto& expected = round % 2 ? waiting : working;
                directory.Write(name, expected, now);
                {
                    std::ifstream observed(path, std::ios::binary);
                    const std::string bytes(std::istreambuf_iterator<char>{observed}, {});
                    if (bytes != expected) throw std::runtime_error("claimed replacement did not publish the snapshot");
                }
                if (round % 3 == 0 && !RetryFileOperation([&] { return DeleteFileW(path.c_str()); })) {
                    throw std::runtime_error("could not delete the current snapshot");
                }
            }
        } catch (const std::exception&) {
            writerOkay = false;
        }
        finished = true;
    });
    bool readerOkay = true;
    int observations = 0;
    try {
        SignalReader reader(directory.Path());
        do {
            const auto snapshots = reader.Read(now);
            readerOkay &= snapshots.empty() || (snapshots.size() == 1 && snapshots.front().name == name);
            const auto file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, 0, nullptr);
            if (file == INVALID_HANDLE_VALUE) continue;
            const winrt::handle handle{file};
            std::array<char, 512> bytes{};
            DWORD count = 0;
            const BOOL read = ReadFile(handle.get(), bytes.data(), static_cast<DWORD>(bytes.size()), &count, nullptr);
            const std::string_view observed(bytes.data(), count);
            readerOkay &= read && (observed == working || observed == waiting);
            ++observations;
        } while (!finished);
    } catch (const std::exception&) {
        readerOkay = false;
    }
    writer.join();
    Check(writerOkay && readerOkay && observations > 0,
          "concurrent native reads see whole snapshots while the writer replaces and deletes them", failures);
}

Scene TestScene(Scene scene) {
    scene.farDistance = 50;
    scene.nearDistance = -11;
    scene.wait = {0.2f, 0.2f};
    scene.step = {1.0f, 1.0f};
    scene.pause = {0.2f, 0.2f};
    scene.peekEvery = {0.5f, 0.5f};
    scene.peek = {0.2f, 0.2f};
    scene.dashChance = 0;
    scene.approachSpeed = 20;
    scene.retreatSpeed = 80;
    scene.stare = 0.3f;
    scene.react = 0.1f;
    scene.settle = 0.4f;
    scene.resume = 0.3f;
    return scene;
}

struct Game {
    Scene scene;
    Choreography crab{42};
    GuestFrame frame;

    GuestFrame Tick(CatResponse cat = {}, Presence presence = Presence::Present,
                    std::optional<float> room = 200.0f, bool reduceMotion = false) {
        frame = crab.Advance(scene, presence, room, reduceMotion, cat, 0.01f);
        return frame;
    }

    GuestFrame Play(int frames, CatResponse cat = {}) {
        for (int i = 0; i < frames; ++i) Tick(cat);
        return frame;
    }
};

void CheckPeeking(Scene scene, int& failures) {
    Game game{TestScene(std::move(scene))};
    const auto appeared = game.Tick({true, false, false});
    Check(appeared.visible && appeared.distance == game.scene.farDistance && appeared.opacity == 1 &&
          appeared.request == GuestRequest::Doze,
          "the crab appears at home and asks the cat to doze", failures);
    game.Play(60, {true, false, false});
    auto frame = game.Play(35);
    Check(frame.distance == appeared.distance && frame.blink == 0,
          "the entrance hold and shut-eye interval both gate movement", failures);
    game.Play(50);
    Check(game.frame.distance < appeared.distance,
          "the crab starts creeping after the cat closes its eyes", failures);
    for (int i = 0; i < 80 && game.frame.request != GuestRequest::Peek; ++i) game.Tick();
    const float caught = game.frame.distance;
    Check(game.frame.request == GuestRequest::Peek, "a scheduled peek starts mid-step", failures);

    bool still = true;
    int peekFrames = 0;
    while (game.frame.request == GuestRequest::Peek && peekFrames < 40) {
        frame = game.Tick({true, false, false});
        still &= frame.distance == caught && frame.blink == 0;
        ++peekFrames;
    }
    Check(still && peekFrames >= 19 && peekFrames <= 21 && game.frame.request == GuestRequest::Doze,
          "an active peek expires while the cat is looking and the crab stays frozen", failures);
    frame = game.Play(25);
    Check(frame.distance == caught && frame.blink == 0,
          "the crab stays frozen during the shut-eye recovery after a peek", failures);
    for (int i = 0; i < 60 && game.frame.distance == caught; ++i) game.Tick();
    Check(game.frame.distance < caught, "after recovery the crab resumes its interrupted step", failures);

    Game blinking{TestScene(game.scene)};
    blinking.scene.peekEvery = {60.0f, 60.0f};
    blinking.scene.approachSpeed = 2;
    bool sawBlink = false;
    for (int i = 0; i < 780; ++i) {
        frame = blinking.Tick();
        sawBlink |= frame.blink > 0;
    }
    const float watched = frame.distance;
    bool frozen = true;
    for (int i = 0; i < 150; ++i) {
        frame = blinking.Tick({true, false, false});
        frozen &= frame.blink == 0 && frame.distance == watched;
    }
    Check(sawBlink && frozen, "the crab blinks at ease and freezes with eyes open when watched", failures);
}

void CheckNearAndReturn(Scene scene, int& failures) {
    Game game{TestScene(std::move(scene))};
    game.scene.peekEvery = {60.0f, 60.0f};
    game.scene.react = 0;
    for (int i = 0; i < 1000 && game.frame.request != GuestRequest::AttendOne; ++i) game.Tick();
    Check(game.frame.distance == game.scene.nearDistance && game.frame.request == GuestRequest::AttendOne &&
          game.frame.Target().X < 0,
          "the signed near point starts the stare with the crab partly inside the cat box", failures);
    const CatResponse attending{true, true, false};
    game.Play(10, attending);
    const auto interrupted = game.Play(60, {true, false, true});
    Check(interrupted.distance == game.scene.nearDistance && interrupted.request == GuestRequest::AttendOne,
          "attention loss freezes the stare even with an unrelated brace", failures);
    game.Play(20, attending);
    Check(game.frame.request == GuestRequest::AttendOne,
          "returned attention waits out the recovery before finishing the stare", failures);
    game.Play(150, attending);
    Check(game.frame.distance == game.scene.nearDistance && game.frame.request == GuestRequest::AttendTwo,
          "zero react time still requires a target-specific brace", failures);
    game.Tick({true, true, true});
    const auto nearPoint = game.frame.distance;

    float fastest = 0;
    float lastSpeed = 0;
    auto first = game.Tick({true, false, false});
    const float firstSpeed = (first.distance - nearPoint) / 0.01f;
    for (int i = 0; i < 250 && game.frame.distance < game.scene.farDistance; ++i) {
        const float previous = game.frame.distance;
        game.Tick({true, false, false});
        lastSpeed = (game.frame.distance - previous) / 0.01f;
        fastest = std::max(fastest, lastSpeed);
    }
    Check(firstSpeed > 0 && firstSpeed < game.scene.retreatSpeed / 2 && fastest > 0.99f * game.scene.retreatSpeed &&
          lastSpeed < game.scene.retreatSpeed / 3 && game.frame.distance == game.scene.farDistance &&
          game.frame.request == GuestRequest::AttendTwo,
          "the crab bolts even without attention and brakes at home", failures);
    game.Play(50, attending);
    Check(game.frame.request == GuestRequest::AttendOne, "the cat steps down from its brace to level one", failures);
    game.Play(80, attending);
    Check(game.frame.request == GuestRequest::AttendZero, "the cat watches without hunting before dozing", failures);
    game.Play(100, attending);
    Check(game.frame.request == GuestRequest::Doze, "the game goes back to doze and wait", failures);
}

void CheckGeometryAndCancellation(Scene scene, int& failures) {
    Game game{TestScene(std::move(scene))};
    const auto noPerch = game.Tick({}, Presence::Present, std::nullopt);
    Check(!noPerch.visible && !noPerch.request, "the crab waits to be placed until there is a perch", failures);
    const auto narrow = game.Tick({}, Presence::Lingering, 25.0f);
    Check(narrow.visible && narrow.distance == 25 && narrow.leftExtent == 25 + crabWidth,
          "a narrower perch clamps home and protects the full footprint", failures);
    const auto noRoom = game.Tick({}, Presence::Present, -12.0f);
    Check(!noRoom.visible && !noRoom.request, "a perch narrower than the signed near point hides the crab", failures);
    const auto reduced = game.Tick({}, Presence::Present, 200.0f, true);
    Check(reduced.visible && reduced.distance == game.scene.farDistance && !reduced.request && reduced.blink == 0,
          "reduced motion keeps the crab static and leaves the cat alone", failures);
    const auto removed = game.Tick({}, Presence::Absent, 200.0f, true);
    Check(!removed.visible && !removed.request, "reduced-motion departures are immediate", failures);

    game.scene.wait = {10.0f, 10.0f};
    game.Play(130);
    const auto leaving = game.Tick({}, Presence::Absent);
    Check(leaving.visible && !leaving.request && leaving.distance > game.scene.farDistance,
          "losing the last signal releases the cat and starts departure", failures);
    const auto calledBack = game.Tick();
    Check(calledBack.visible && calledBack.request == GuestRequest::Doze && calledBack.distance < leaving.distance,
          "a signal during departure calls the crab back at stroll speed", failures);
}

void CheckFixtureWithAnimation(const Scene& scene, int& failures) {
    cat::Animation animation;
    Choreography crab{42};
    GuestFrame previous;
    const auto start = Clock::time_point{} + 120s;
    bool peeked = false;
    bool braced = false;
    bool watchedAtHome = false;
    bool safeMotion = true;
    int rounds = 0;
    for (int i = 0; i < 40000 && rounds < 3; ++i) {
        const auto now = start + 16667us * i;
        const CatResponse cat{animation.CatLooking(), animation.AttentionOnGuest(), animation.BracedAtGuest()};
        animation.Observe(now, POINT{100, 80}, DWORD{1}, 1.0f, false);
        const auto guest = crab.Advance(scene, Presence::Present, 300.0f, false, cat, 0.016667f);
        guest.ApplyRequest(animation);
        const auto pose = animation.Sample(now, {100.0f, 80.0f}, 1.0f, i == 0);
        peeked |= guest.request == GuestRequest::Peek && pose.eyeOpen > 0.2f && pose.alert == 0.0f;
        braced |= animation.BracedAtGuest();
        if (previous.visible && guest.distance < previous.distance) {
            safeMotion &= !cat.looking && guest.request != GuestRequest::Peek;
        }
        if (previous.visible && guest.distance > previous.distance) safeMotion &= braced;
        watchedAtHome |= guest.distance == scene.farDistance && guest.request == GuestRequest::AttendZero;
        if (watchedAtHome && guest.request == GuestRequest::Doze) {
            ++rounds;
            braced = false;
            watchedAtHome = false;
        }
        previous = guest;
    }
    Check(rounds == 3 && peeked && safeMotion,
          "the actual Windows animation drives three full rounds of the bundled fixture", failures);
}

void CheckMovingTime(Scene scene, int& failures) {
    scene = TestScene(std::move(scene));
    scene.peekEvery = {60.0f, 60.0f};
    scene.step = scene.dash = {30.0f, 30.0f};
    const auto countMovingFrames = [](Scene values) {
        Game game{std::move(values)};
        game.Tick();
        int moved = 0;
        for (int i = 0; i < 2000 && game.frame.distance > game.scene.nearDistance; ++i) {
            const auto before = game.frame.distance;
            const auto frame = game.Tick();
            if (frame.distance < before) ++moved;
        }
        return game.frame.distance == game.scene.nearDistance ? moved : 0;
    };
    bool doubled = true;
    for (const float chance : {0.0f, 1.0f}) {
        scene.dashChance = chance;
        auto half = scene;
        half.approachSpeed *= 0.5f;
        half.dashSpeed *= 0.5f;
        const auto original = countMovingFrames(scene);
        doubled &= original > 0 && std::abs(countMovingFrames(half) - 2 * original) <= 2;
    }
    Check(doubled, "halving speed doubles active movement time for a fixed creep or dash", failures);
}

void CheckBreathBubble(Scene scene, int& failures) {
    scene = TestScene(std::move(scene));
    scene.approachSpeed = 0.01f;
    scene.peek = {8.0f, 8.0f};
    Choreography crab{42};
    const auto tick = [&](bool looking, float elapsed = 0.25f) {
        return crab.Advance(scene, Presence::Present, 200.0f, false, {looking, false, false}, elapsed);
    };
    GuestFrame frame;
    for (int i = 0; i < 40 && frame.request != GuestRequest::Peek; ++i) frame = tick(false);
    Check(frame.request == GuestRequest::Peek, "the breath bubble test reaches a scheduled peek", failures);

    tick(true);
    bool hiddenThroughFourSeconds = true;
    for (int i = 0; i < 16; ++i) hiddenThroughFourSeconds &= tick(true).bubbleAge == 0;
    const auto bubble = tick(true);
    Check(hiddenThroughFourSeconds && bubble.bubbleAge == 0.25f && !frame.SameDrawing(bubble),
          "a breath bubble draws only the time beyond a continuous four-second look", failures);

    const auto burst = tick(false, 0.04f);
    Check(burst.bubblePop > 0 && burst.bubbleAge == bubble.bubbleAge && !bubble.SameDrawing(burst),
          "the first closed-eye frame starts the burst and freezes the bubble size", failures);
    for (int i = 0; i < 3; ++i) frame = tick(false, 0.04f);
    Check(frame.bubbleAge == 0 && frame.bubblePop == 0, "the burst clears after 0.16 seconds", failures);
}

void CheckIdleRules(int& failures) {
    const IdleRules rules{10, 0.5, 1, 2, {180, 300}};
    IdleTrigger idle;
    const auto ready = [&](Presence signal = Presence::Absent, bool guestOut = true,
                           bool fits = true, bool reduceMotion = false) {
        return idle.Ready(rules, signal, guestOut, fits, reduceMotion);
    };
    idle.Observe(0, true, true, false);
    idle.Observe(9, true, true, false);
    Check(!ready() && !idle.Certain(), "an enabled startup waits for ten seconds and uses normal odds", failures);
    idle.Observe(1, true, true, false);
    idle.ResetVisit(true);
    Check(idle.Certain() && !ready(Presence::Present) && !ready(Presence::Lingering) &&
          !ready(Presence::Absent, false) && !ready(Presence::Absent, true, false) &&
          !ready(Presence::Absent, true, true, true) && ready(),
          "a switch-on respects prior sleep and keeps its guarantee while a visit cannot start", failures);
    idle.Roll(2);
    idle.Observe(1, false, false, false);
    idle.Observe(0, true, false, false);
    Check(!idle.Certain() && idle.LastRound(), "natural wake keeps only the current idle round after falling asleep again", failures);
    idle.RoundEnded();
    idle.Left(180);
    idle.Observe(179, true, true, false);
    idle.Observe(0, true, true, false);
    Check(!idle.Visiting() && !ready(), "a departure starts cooldown and a paused frame does not spend it", failures);
    idle.Observe(1, true, true, false);
    Check(ready(), "cooldown permits one new roll in the same sleep", failures);
    idle.Roll(0);
    idle.Observe(600, true, true, false);
    Check(!ready(), "a miss waits for the next natural sleep without starting cooldown", failures);
    idle.Observe(1, false, true, false);
    idle.Observe(1, true, true, false);
    idle.Observe(9, true, true, false);
    Check(!ready(), "the frame that first observes sleep does not count preceding awake time", failures);
    idle.Observe(1, true, true, false);
    Check(ready(), "the next sleep becomes eligible after another ten seconds", failures);
}

void CheckIdleScene(int& failures) {
    std::ifstream stream(L"encounters/crab/crab.meltyencounter", std::ios::binary);
    const std::string data(std::istreambuf_iterator<char>{stream}, {});
    auto json = JsonObject::Parse(winrt::to_hstring(data));
    auto trigger = json.GetNamedObject(L"trigger");
    const auto idle = JsonObject::Parse(LR"({"asleepSeconds":10,"chance":0.5,"rounds":[1,2],"cooldownSeconds":[180,300]})");
    trigger.Insert(L"idle", idle);
    const auto parse = [&] { return ParseScene(winrt::to_string(json.Stringify())); };
    const auto mixed = parse();
    Check(mixed && !mixed->sources.empty() && mixed->idle && mixed->idle->maximumRounds == 2,
          "a Scene can combine signal and idle", failures);
    trigger.Remove(L"signal");
    trigger.Remove(L"lingerSeconds");
    const auto idleOnly = parse();
    Check(idleOnly && idleOnly->sources.empty() && idleOnly->idle,
          "an idle-only Scene has no signal-reader configuration", failures);
    idle.Insert(L"rounds", JsonArray::Parse(L"[1,1.5]"));
    Check(!parse(), "the idle round range must contain integers", failures);
    trigger.Remove(L"idle");
    Check(!parse(), "a Scene with neither trigger is rejected", failures);
}

void CheckIdleDeparture(Scene scene, int& failures) {
    scene = TestScene(std::move(scene));
    for (const bool finish : {false, true}) {
        Choreography crab{42};
        GuestFrame frame;
        for (int i = 0; i < 3000 && !crab.RoundEnded(); ++i) {
            frame = crab.Advance(scene, Presence::Present, 200.0f, false, {false, true, true}, 0.01f, finish);
        }
        Check(crab.RoundEnded() && frame.visible && (finish ? !frame.request : frame.request == GuestRequest::Doze),
              finish ? "the final idle round releases the cat before the next Wait" :
                       "a signal takeover keeps the choreography going at the round boundary", failures);
        if (!finish) continue;
        for (int i = 0; i < 300 && !crab.Hidden(); ++i) {
            crab.Advance(scene, Presence::Absent, 200.0f, false, {}, 0.01f);
        }
        Check(crab.Hidden(), "the idle visit reaches hidden after the normal departure", failures);
    }
}

void CheckBubbleDrawing(int& failures) {
    using namespace Gdiplus;
    static constexpr int width = 42;
    static constexpr int height = 34;
    static constexpr int footprintLeft = 4;
    static constexpr int footprintTop = 12;
    constexpr int bubbleTop = footprintTop - 9;
    constexpr int bubbleRight = footprintLeft + static_cast<int>(crabWidth) + 1;
    using Raster = std::array<std::array<ARGB, width>, height>;

    const auto render = [](float age, float pop) {
        Bitmap bitmap(width, height, PixelFormat32bppARGB);
        {
            Graphics graphics(&bitmap);
            graphics.Clear(Color(0, 0, 0, 0));
            constexpr float distance = 20.0f;
            graphics.TranslateTransform(footprintLeft + distance + crabWidth, footprintTop - cat::cornerY + crabHeight);
            DrawCrab(graphics, {true, distance, distance + crabWidth, 0, 1.0f, 0, std::nullopt, age, pop});
        }
        Raster pixels{};
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                Color pixel;
                if (bitmap.GetPixel(x, y, &pixel) != Ok) throw std::runtime_error("could not read a crab fixture pixel");
                pixels[y][x] = pixel.GetValue();
            }
        }
        return pixels;
    };
    const auto plain = render(0.0f, 0.0f);

    struct ChangedPixels {
        int count = 0;
        int left = width;
        int top = height;
        int right = -1;
        int bottom = -1;

        double CenterX() const { return (left + right) / 2.0; }
        double CenterY() const { return (top + bottom) / 2.0; }
    };
    const auto changed = [&](const Raster& pixels) {
        ChangedPixels bounds;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                if (pixels[y][x] == plain[y][x]) continue;
                ++bounds.count;
                bounds.left = std::min(bounds.left, x);
                bounds.top = std::min(bounds.top, y);
                bounds.right = std::max(bounds.right, x);
                bounds.bottom = std::max(bounds.bottom, y);
            }
        }
        return bounds;
    };

    Check(changed(render(2.5f, 0.0f)).count > 30, "GDI+ paints the enlarged breath bubble", failures);
    const auto held = changed(render(4.5f, 0.0f));
    Check(held.top < footprintTop, "the held bubble rises above the crab footprint", failures);

    bool withinBounds = true;
    for (float age : {0.3f, 2.0f, 4.5f, 9.0f}) {
        for (float pop : {0.0f, 0.1f, 0.3f, 0.6f, 0.9f}) {
            const auto bounds = changed(render(age, pop));
            const bool fits = bounds.left >= footprintLeft && bounds.top >= bubbleTop && bounds.right < bubbleRight &&
                              bounds.bottom < footprintTop + static_cast<int>(crabHeight);
            if (!fits) {
                std::cerr << "Bubble age " << age << ", pop " << pop << " paints (" << bounds.left << ", "
                          << bounds.top << ") through (" << bounds.right << ", " << bounds.bottom << ")\n";
            }
            withinBounds &= fits;
        }
    }
    Check(withinBounds, "the bubble and burst stay within nine units above and one to the right", failures);

    const auto rays = render(4.5f, 0.6f);
    const auto burst = changed(rays);
    Check(burst.count > 0 && held.count > 0 && std::abs(burst.CenterX() - held.CenterX()) <= 1.0 &&
              std::abs(burst.CenterY() - held.CenterY()) <= 1.0,
          "the burst stays centered on the held bubble", failures);

    constexpr double pi = 3.141592653589793;
    std::array<bool, 8> octants{};
    for (int y = burst.top; y <= burst.bottom; ++y) {
        for (int x = burst.left; x <= burst.right; ++x) {
            if (rays[y][x] == plain[y][x]) continue;
            const double dx = x - burst.CenterX();
            const double dy = y - burst.CenterY();
            if (dx * dx + dy * dy < 16.0) continue;
            const auto angle = std::atan2(dy, dx);
            const auto sector = static_cast<int>(std::floor(angle / (pi / 4.0)));
            octants[(sector + 8) % 8] = true;
        }
    }
    Check(std::all_of(octants.begin(), octants.end(), [](bool painted) { return painted; }),
          "the burst sends rays in all eight directions", failures);

    const auto centerX = static_cast<int>(std::lround(burst.CenterX()));
    const auto centerY = static_cast<int>(std::lround(burst.CenterY()));
    bool clearEquator = centerX + 8 < width;
    for (int x = centerX + 3; clearEquator && x <= centerX + 8; ++x) {
        clearEquator = rays[centerY][x] == plain[centerY][x];
    }
    Check(clearEquator && rays[centerY][centerX] == plain[centerY][centerX],
          "the fill and rim are gone before the rays fade", failures);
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
        DrawCrab(graphics, {true, 96.0f, 126.0f, 0, 1.0f, 0, std::nullopt});
        Color shell;
        Color empty;
        const bool drawn = bitmap.GetPixel(39, 65, &shell) == Ok && bitmap.GetPixel(9, 65, &empty) == Ok;
        Check(drawn && shell.GetValue() == Color(255, 0xD6, 0x81, 0x64).GetValue() && empty.GetA() == 0,
              "GDI+ paints Terracotta Moon at the requested gap inside a transparent footprint", failures);
    }
    CheckBubbleDrawing(failures);
    GdiplusShutdown(token);
}

void CheckSleepGame(int& failures) {
    const ReplayDirectory signals;
    SYSTEMTIME time{};
    GetSystemTime(&time);
    char updated[32]{};
    std::snprintf(updated, sizeof(updated), "%04u-%02u-%02uT%02u:%02u:%02uZ",
                  static_cast<unsigned>(time.wYear), static_cast<unsigned>(time.wMonth),
                  static_cast<unsigned>(time.wDay), static_cast<unsigned>(time.wHour),
                  static_cast<unsigned>(time.wMinute), static_cast<unsigned>(time.wSecond));
    const std::wstring filename = L"codex.life.json";
    const std::string snapshot =
        R"({"protocol":"meltycat-signal","protocolVersion":1,"source":"codex","instance":"life","updatedAt":")" +
        std::string(updated) + R"(","ttlSeconds":900,"state":"working"})";
    signals.Write(filename, snapshot, WallClock::now());

    Runtime runtime(signals.Path());
    runtime.SetEnabled(true);
    auto now = Clock::now();
    const auto frame = [&](CatResponse cat, Clock::duration step = 20ms, bool stageFree = true) {
        now += step;
        return runtime.Frame(now, 300.0f, false, cat, stageFree);
    };
    const CatResponse awake{false, true, true, false, false, false};
    const CatResponse light{false, true, true, true, false, false};
    const CatResponse deep{false, true, true, true, true, false};
    Check(!frame(awake).visible && !frame(light, 6s).visible && !frame(deep, 30s, false).visible &&
          frame(deep).visible && runtime.Status(now).kind == VisitStatus::Kind::SignalGuest,
          "gate: working signal admits only in deep sleep with an available stage", failures);

    bool stayed = true;
    GuestFrame crab;
    for (int i = 0; i < 12000; ++i) {
        crab = frame(i < 6500 ? deep : i < 8000 ? light : awake);
        stayed &= crab.visible && runtime.SleepGameActive();
    }
    Check(stayed, "gate: a long signal visit continues through hidden light and awake phases", failures);

    auto interrupt = awake;
    interrupt.sleepInterrupted = true;
    auto frozen = frame(interrupt);
    bool held = frozen.visible && !frozen.request && frozen.distance == crab.distance && !runtime.SleepGameActive();
    for (int i = 0; i < 39; ++i) {
        frozen = frame(awake);
        held &= frozen.visible && !frozen.request && frozen.distance == crab.distance;
    }
    Check(held, "shoo: hunting releases the cat and freezes the crab for 0.8 seconds", failures);
    bool walked = false;
    for (int i = 0; runtime.HoldsStage() && i < 700; ++i) {
        const auto leaving = frame(awake);
        walked |= leaving.visible && leaving.distance > crab.distance && !leaving.request;
    }
    Check(walked && !runtime.HoldsStage() && !frame(awake).visible && !frame(light, 6s).visible &&
          frame(deep, 30s).visible, "shoo: ongoing signal cannot revive an exit and may return at new deep sleep", failures);
    fs::remove(signals.File(filename));
    frame(awake, 1s);
    bool departed = false;
    for (int i = 0; i < 550; ++i) {
        const auto leaving = frame(awake);
        departed |= leaving.visible && !leaving.request;
    }
    Check(departed && !runtime.HoldsStage() && !frame(awake).visible,
          "gate: signal end completes normally without replay or forced doze", failures);

    Runtime idle(signals.Path());
    idle.SetEnabled(true, true);
    Check(!idle.Frame(now, 300.0f, false, light).visible &&
          !idle.Frame(now + 15s, 300.0f, false, light).visible &&
          idle.Frame(now + 30s, 300.0f, false, deep).visible,
          "idle: an eligible guaranteed idle roll waits for deep sleep", failures);
    const auto idleInterrupted = idle.Frame(now + 30s + 20ms, 300.0f, false, interrupt);
    for (int i = 2; i < 250; ++i) idle.Frame(now + 30s + i * 20ms, 300.0f, false, awake);
    Check(idleInterrupted.visible && !idleInterrupted.request && !idle.HoldsStage() &&
          !idle.Frame(now + 36s, 300.0f, false, light).visible,
          "idle: interruption ends all remaining rounds and prevents a light-sleep return", failures);

    signals.Write(filename, snapshot, WallClock::now());
    Runtime music(signals.Path());
    music.SetEnabled(true);
    const auto beforeMusic = music.Frame(now, 300.0f, false, deep);
    auto song = interrupt;
    song.musicInterrupted = true;
    const auto atMusic = music.Frame(now + 20ms, 300.0f, false, song);
    const auto leavingWithMusic = music.Frame(now + 40ms, 300.0f, false, awake);
    Check(beforeMusic.visible && atMusic.visible && !atMusic.request && leavingWithMusic.visible &&
          leavingWithMusic.distance > beforeMusic.distance, "music: the crab walks home immediately without freezing", failures);
}

} // namespace

int main() {
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    int failures = 0;
    try {
        CheckReplays(L"encounters/replays", RunReplay, "Shared signal replay", failures);
        CheckReplays(L"encounters/replays/idle", RunIdleReplay, "Shared idle replay", failures);
        CheckConcurrentPublication(failures);
        const auto scene = LoadCrabScene();
        Check(scene.has_value(), "the executable resource contains a valid shared Crab Encounter", failures);
        if (scene) {
            CheckPeeking(*scene, failures);
            CheckNearAndReturn(*scene, failures);
            CheckGeometryAndCancellation(*scene, failures);
            CheckFixtureWithAnimation(*scene, failures);
            CheckMovingTime(*scene, failures);
            CheckBreathBubble(*scene, failures);
            CheckIdleRules(failures);
            CheckIdleScene(failures);
            CheckIdleDeparture(*scene, failures);
            CheckSleepGame(failures);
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
