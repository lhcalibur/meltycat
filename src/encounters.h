#pragma once

#include "animation.h"
#include "skin_spec.h"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <map>
#include <random>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace encounters {

using Clock = cat::Animation::Clock;
using WallClock = std::chrono::system_clock;
enum class WorkState { Working, Waiting };
enum class Presence { Absent, Present, Lingering };
enum class GuestRequest { Doze, Peek, AttendZero, AttendOne, AttendTwo };

void ApplyGuestRequest(cat::Animation& animation, std::optional<GuestRequest> request,
                       Gdiplus::PointF target, bool aimPeek = false);

struct CatResponse {
    bool looking = false;
    bool attentionOnGuest = false;
    bool bracedAtGuest = false;
    bool asleep = false;
    bool deepAsleep = false;
    bool sleepInterrupted = false;
    bool musicInterrupted = false;
};

struct Snapshot {
    std::wstring name;
    std::wstring source;
    WorkState state;
};

struct SecondsRange { float minimum = 0; float maximum = 0; };

struct IdleRules {
    double asleepSeconds;
    double chance;
    int minimumRounds;
    int maximumRounds;
    SecondsRange cooldown;
};

struct Scene {
    std::vector<std::wstring> sources;
    std::vector<WorkState> states;
    std::chrono::duration<double> linger{};
    std::optional<IdleRules> idle;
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

inline constexpr std::size_t maxEncounterBytes = 64 * 1024;

struct EncounterMetadata {
    using Translations = std::map<std::wstring, std::wstring, std::less<>>;
    std::wstring id, version, author, homepage, license;
    Translations names, descriptions;

    std::wstring_view Name(std::wstring_view language) const;
    std::wstring_view Description(std::wstring_view language) const;
};

struct VectorShape {
    cat::MarkPath path;
    std::optional<Gdiplus::Color> fill, stroke;
    float lineWidth;
};

struct VectorAsset {
    std::wstring id;
    float width, height;
    std::vector<VectorShape> shapes;
};

enum class Ease { Linear, In, Out, InOut };

struct AssetPosition {
    float x, y, opacity;
    float rotation = 0; // Clockwise on screen, in degrees.

    bool operator==(const AssetPosition& other) const {
        return x == other.x && y == other.y && opacity == other.opacity && rotation == other.rotation;
    }
};

struct AssetKey {
    double at;
    AssetPosition position;
    Ease ease;
};

struct CatCue {
    double at;
    std::optional<GuestRequest> request;
};

struct ScriptedFrame {
    bool ended = false;
    std::optional<AssetPosition> asset;
    std::optional<GuestRequest> request;

    void ApplyRequest(cat::Animation& animation) const;
};

struct ScriptedEncounter {
    std::optional<VectorAsset> asset;
    std::vector<AssetKey> keys;
    std::vector<CatCue> cues;
    double duration = 0;
    float left = 0, top = 0, right = 0, bottom = 0;

    ScriptedFrame Sample(double elapsed) const;
};

struct EncounterFile {
    EncounterMetadata metadata;
    std::optional<Scene> crab;
    std::optional<ScriptedEncounter> scripted;
};

bool IsEncounterId(std::wstring_view id);
std::optional<EncounterFile> ParseEncounter(std::string_view bytes, std::wstring& error, bool builtIn = false);
std::optional<EncounterFile> LoadBuiltInEncounter(int resourceId);
void DrawVectorAsset(Gdiplus::Graphics& graphics, const VectorAsset& asset, const AssetPosition& position);

std::optional<WallClock::time_point> ParseUtc(std::wstring_view text);
std::optional<IdleRules> ParseIdleRules(std::string_view json);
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
    const std::wstring& Source() const { return source_; }

private:
    std::wstring source_;
    std::optional<Clock::time_point> missingSince_;
};

class IdleTrigger {
public:
    void ResetVisit(bool firstCertain);
    void Observe(double elapsed, bool asleep, bool guestOut, bool reduceMotion);
    bool Ready(const IdleRules& rules, Presence signal, bool guestOut, bool fits, bool reduceMotion) const;
    bool Certain() const { return certain_; }
    void Roll(int rounds);
    void Interrupt() { roundsLeft_ = 0; }
    void RoundEnded();
    void Left(double cooldown);
    int RoundsLeft() const { return roundsLeft_; }
    bool Visiting() const { return roundsLeft_ > 0; }
    bool LastRound() const { return roundsLeft_ == 1; }

private:
    double asleepFor_ = 0;
    double cooldown_ = 0;
    int roundsLeft_ = 0;
    bool asleep_ = false;
    bool rolled_ = false;
    bool certain_ = false;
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
                       CatResponse cat, float elapsed, bool finishAfterRound = false);
    void Interrupt(bool freeze = true);
    bool Hidden() const { return phase_ == Phase::Hidden; }
    bool Leaving() const { return phase_ == Phase::Freeze || phase_ == Phase::Leave; }
    bool SleepGameActive() const { return !Hidden() && !Leaving() && !stationary_; }
    bool RoundEnded() const { return roundEnded_; }

private:
    enum class Phase { Hidden, Enter, Wait, Sneak, Near, RunHome, Watch, Freeze, Leave };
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
    bool roundEnded_ = false;
    bool stationary_ = false;
    bool interruptedExit_ = false;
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

struct VisitStatus {
    enum class Kind { Off, On, SignalGuest, IdleGuest } kind = Kind::Off;
    std::wstring_view guestSource;
    std::wstring_view lastSignalSource;
    std::chrono::minutes lastSignalAge{};
};

class Runtime {
public:
    explicit Runtime(std::optional<std::filesystem::path> signalDirectory = std::nullopt)
        : signalDirectory_(std::move(signalDirectory)) {}
    void SetEnabled(bool enabled, bool userInitiated = false);
    void SetPaused(bool paused);
    GuestFrame Frame(Clock::time_point now, std::optional<float> room, bool reduceMotion,
                     CatResponse cat, bool stageFree = true);
    bool HoldsStage() const { return choreography_ && !choreography_->Hidden(); }
    bool SleepGameActive() const { return choreography_ && choreography_->SleepGameActive(); }
    VisitStatus Status(Clock::time_point now) const;

private:
    bool enabled_ = false;
    bool paused_ = false;
    std::optional<std::filesystem::path> signalDirectory_;
    std::optional<Scene> scene_;
    std::optional<SignalReader> reader_;
    std::optional<Choreography> choreography_;
    Trigger trigger_;
    IdleTrigger idle_;
    std::optional<std::mt19937> idleRandom_;
    Clock::time_point activeClock_{};
    std::optional<Clock::time_point> lastUpdate_;
    std::optional<Clock::time_point> lastFrame_;
    std::optional<Clock::time_point> nextRead_;
    std::optional<Clock::time_point> lastSignalAt_;
    std::wstring lastSignalSource_;
    bool guestVisible_ = false;
};

void DrawCrab(Gdiplus::Graphics& graphics, const GuestFrame& guest);
void DrawCrabIcon(Gdiplus::Graphics& graphics);

} // namespace encounters
