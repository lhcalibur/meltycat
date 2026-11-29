#pragma once

#include "animation.h"

#include <chrono>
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
using HuntLevel = cat::Animation::GuestHuntLevel;

enum class WorkState { Working, Waiting };
enum class Presence { Absent, Present, Lingering };

struct Snapshot {
    std::wstring name;
    std::wstring source;
    WorkState state;
};

struct Scene {
    std::vector<std::wstring> sources;
    std::vector<WorkState> states;
    std::chrono::duration<double> linger{};
    float farDistance = 0;
    float nearDistance = 0;
    float waitMin = 0;
    float waitMax = 0;
    float approachSpeed = 0;
    float retreatSpeed = 0;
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
inline constexpr float entranceReach = 40.0f;

struct GuestFrame {
    bool visible = false;
    float distance = 0;
    float leftExtent = 0;
    float gait = 0;
    float opacity = 0;
    std::optional<HuntLevel> request;

    bool SameDrawing(const GuestFrame& other) const;
    Gdiplus::PointF Target() const;
};

class Choreography {
public:
    GuestFrame Advance(const Scene& scene, Presence presence, std::optional<float> room, bool reduceMotion,
                       bool attentionOnGuest, bool bracedAtGuest, float elapsed);

private:
    enum class Phase { Hidden, Enter, Wait, Approach, Near, Retreat, Settle, Leave };
    void EnterPhase(Phase phase, float delay = 0);
    void BeginWait(const Scene& scene);
    void MoveTowards(float destination, float speed, float dt);
    std::optional<HuntLevel> Request() const;

    Phase phase_ = Phase::Hidden;
    bool attentionLost_ = false;
    bool stationary_ = false;
    float distance_ = 0;
    float remaining_ = 0;
    float reactElapsed_ = 0;
    float resumeRemaining_ = 0;
    float gait_ = 0;
    std::mt19937 random_{std::random_device{}()};
};

class Runtime {
public:
    void SetEnabled(bool enabled);
    void SetPaused(bool paused);
    GuestFrame Frame(Clock::time_point now, std::optional<float> room, bool reduceMotion,
                     bool attentionOnGuest, bool bracedAtGuest);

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
