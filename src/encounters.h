#pragma once

#include "animation.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace encounters {

using Clock = cat::Animation::Clock;
using WallClock = std::chrono::system_clock;
enum class WorkState { Working, Waiting };
enum class Presence { Absent, Present, Lingering };
enum class GuestRequest { Doze, Peek, AttendZero, AttendOne, AttendTwo };

struct CatResponse {
    bool looking = false;
    bool attentionOnGuest = false;
    bool bracedAtGuest = false;
};

struct Snapshot {
    std::wstring name;
    std::wstring source;
    WorkState state;
};

struct SecondsRange { float minimum = 0; float maximum = 0; };

struct Scene {
    std::vector<std::wstring> sources;
    std::vector<WorkState> states;
    std::chrono::duration<double> linger{};
    float farDistance = 0;
    float nearDistance = 0;
    SecondsRange wait;
    SecondsRange step;
    SecondsRange pause;
    SecondsRange dash;
    SecondsRange peekEvery;
    SecondsRange peek;
    float approachSpeed = 0;
    float dashChance = 0;
    float dashSpeed = 0;
    float retreatSpeed = 0;
    float stare = 0;
    float react = 0;
    float settle = 0;
    float resume = 0;
};

std::optional<WallClock::time_point> ParseUtc(std::wstring_view text);
std::optional<Scene> ParseScene(std::string_view json);
std::optional<Scene> LoadCrabScene();

class SignalReader {
public:
    explicit SignalReader(std::filesystem::path directory);
    std::vector<Snapshot> Read(WallClock::time_point now);

private:
    void LogLimit();
    void LogInvalid(const std::wstring& name);

    std::filesystem::path directory_;
    std::set<std::wstring> invalid_;
    bool loggedLimit_ = false;
};

class Trigger {
public:
    void Update(const Scene& scene, const std::vector<Snapshot>& snapshots, Clock::time_point now);
    Presence State(const Scene& scene, Clock::time_point now) const;

private:
    bool present_ = false;
    std::optional<Clock::time_point> missingSince_;
};

inline constexpr float crabWidth = 30.0f;
inline constexpr float crabHeight = 18.0f;
inline constexpr float entranceReach = 40.0f;

struct GuestFrame {
    bool visible = false;
    float distance = 0;
    float leftExtent = 0;
    float gait = 0;
    float opacity = 0;
    float blink = 0;
    std::optional<GuestRequest> request;
    float bubbleAge = 0;
    float bubblePop = 0;

    bool SameDrawing(const GuestFrame& other) const;
    Gdiplus::PointF Target() const;
    void ApplyRequest(cat::Animation& animation) const;
};

class Choreography {
public:
    explicit Choreography(std::uint32_t seed = std::random_device{}());
    GuestFrame Advance(const Scene& scene, Presence presence, std::optional<float> room, bool reduceMotion,
                       CatResponse cat, float elapsed);

private:
    enum class Phase { Hidden, Enter, Wait, Sneak, Near, RunHome, Watch, Leave };
    float Draw(SecondsRange range);
    void BeginWait(const Scene& scene);
    void BeginStep(const Scene& scene);
    void Sneak(const Scene& scene, bool atEase, float elapsed);
    void WatchAtNear(const Scene& scene, CatResponse cat, float elapsed);
    void RunHome(const Scene& scene, float destination, float elapsed);
    void MoveTowards(float destination, float speed, float dt);
    std::optional<GuestRequest> Request() const;
    float Blink(bool canBlink, float elapsed);
    void UpdateBreathBubble(bool watching, float elapsed);

    Phase phase_ = Phase::Hidden;
    bool stationary_ = false;
    bool hadAttention_ = false;
    bool returningAttention_ = false;
    bool dashing_ = false;
    float distance_ = 0;
    float remaining_ = 0;
    float entranceHold_ = 0;
    float closedRemaining_ = 0;
    float peekIn_ = 0;
    float peekRemaining_ = 0;
    float stepRemaining_ = 0;
    float pauseRemaining_ = 0;
    float stareRemaining_ = 0;
    float reactElapsed_ = 0;
    float resumeRemaining_ = 0;
    float runSpeed_ = 0;
    float gait_ = 0;
    float blinkIn_ = 0;
    float blinkRemaining_ = 0;
    std::optional<float> bubbleWatchTime_;
    float bubbleAge_ = 0;
    float bubblePop_ = 0;
    std::mt19937 random_;
    std::mt19937 blinkRandom_;
};

class Runtime {
public:
    void SetEnabled(bool enabled);
    void SetPaused(bool paused);
    GuestFrame Frame(Clock::time_point now, std::optional<float> room, bool reduceMotion,
                     CatResponse cat);

private:
    bool enabled_ = false;
    bool paused_ = false;
    std::optional<Scene> scene_;
    std::optional<SignalReader> reader_;
    std::optional<Choreography> choreography_;
    Trigger trigger_;
    std::optional<Clock::time_point> lastFrame_;
    std::optional<Clock::time_point> nextRead_;
};

void DrawCrab(Gdiplus::Graphics& graphics, const GuestFrame& guest);

} // namespace encounters
