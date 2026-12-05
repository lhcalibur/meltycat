#include "encounters.h"

#include <algorithm>
#include <cmath>

namespace encounters {
namespace {

constexpr float firstHold = 1.0f;
constexpr float watchWithoutHunting = 1.0f;
constexpr float calmDown = 0.8f + watchWithoutHunting;
constexpr float boltTime = 0.12f;
constexpr float brakeDistance = 40.0f;
constexpr float blinkTime = 0.18f;
constexpr float huntFreeze = 0.8f;
constexpr float pi = 3.14159265f;

} // namespace

bool GuestFrame::SameDrawing(const GuestFrame& other) const {
    return visible == other.visible && (!visible || (distance == other.distance && leftExtent == other.leftExtent &&
                                                     gait == other.gait && opacity == other.opacity && blink == other.blink &&
                                                     bubbleAge == other.bubbleAge && bubblePop == other.bubblePop));
}

Gdiplus::PointF GuestFrame::Target() const {
    return {-distance - crabWidth / 2, cat::cornerY - crabHeight / 2};
}

void GuestFrame::ApplyRequest(cat::Animation& animation) const {
    ApplyGuestRequest(animation, request, Target());
}

void ApplyGuestRequest(cat::Animation& animation, std::optional<GuestRequest> request,
                       Gdiplus::PointF target, bool aimPeek) {
    if (!request) {
        animation.ReleaseGuest();
        return;
    }
    using Level = cat::Animation::GuestHuntLevel;
    switch (*request) {
    case GuestRequest::Doze: animation.DozeForGuest(false); break;
    case GuestRequest::Peek:
        animation.DozeForGuest(true, aimPeek ? std::optional<Gdiplus::PointF>(target) : std::nullopt);
        break;
    case GuestRequest::AttendZero: animation.AttendGuest(target, Level::LevelZero); break;
    case GuestRequest::AttendOne: animation.AttendGuest(target, Level::LevelOne); break;
    case GuestRequest::AttendTwo: animation.AttendGuest(target, Level::LevelTwo); break;
    }
}

Choreography::Choreography(std::uint32_t seed) : random_(seed), blinkRandom_(seed ^ 0x393cb771u) {}

float Choreography::Draw(SecondsRange range) {
    return std::uniform_real_distribution<float>(range.minimum, range.maximum)(random_);
}

void Choreography::BeginWait(const Scene& scene) {
    phase_ = Phase::Wait;
    remaining_ = Draw(scene.wait);
}

void Choreography::MoveTowards(float destination, float speed, float dt) {
    const float change = std::clamp(destination - distance_, -speed * dt, speed * dt);
    gait_ = std::fmod(gait_ + std::abs(change) * 0.9f, 6.2831853f);
    distance_ = std::abs(destination - distance_) <= speed * dt ? destination : distance_ + change;
}

void Choreography::BeginStep(const Scene& scene) {
    dashing_ = std::bernoulli_distribution(scene.dashChance)(random_);
    stepRemaining_ = Draw(dashing_ ? scene.dash : scene.step);
}

void Choreography::Sneak(const Scene& scene, bool atEase, float elapsed) {
    // An active peek has its own clock. The eyes it opens only gate the next peek and the movement.
    if (peekRemaining_ > 0) {
        peekRemaining_ = std::max(0.0f, peekRemaining_ - elapsed);
        if (peekRemaining_ == 0) peekIn_ = Draw(scene.peekEvery);
        return;
    }
    if (!atEase) return;
    peekIn_ -= elapsed;
    if (peekIn_ <= 0) {
        peekRemaining_ = Draw(scene.peek);
        return;
    }
    if (stepRemaining_ > 0) {
        const auto walking = std::min(stepRemaining_, elapsed);
        MoveTowards(scene.nearDistance, dashing_ ? scene.dashSpeed : scene.approachSpeed, walking);
        stepRemaining_ -= walking;
        if (stepRemaining_ == 0) pauseRemaining_ = Draw(scene.pause);
    } else {
        pauseRemaining_ -= elapsed;
        if (pauseRemaining_ <= 0) BeginStep(scene);
    }
    if (distance_ == scene.nearDistance) {
        phase_ = Phase::Near;
        stareRemaining_ = scene.stare;
        hadAttention_ = false;
        returningAttention_ = false;
        resumeRemaining_ = 0;
        reactElapsed_ = 0;
    }
}

void Choreography::WatchAtNear(const Scene& scene, CatResponse cat, float elapsed) {
    if (hadAttention_ && !cat.attentionOnGuest) {
        resumeRemaining_ = scene.resume;
        returningAttention_ = true;
    }
    hadAttention_ = cat.attentionOnGuest;
    if (!cat.attentionOnGuest) {
        reactElapsed_ = 0;
        return;
    }
    const auto hold = std::min(resumeRemaining_, elapsed);
    resumeRemaining_ -= hold;
    elapsed -= hold;
    if (resumeRemaining_ > 0) return;
    returningAttention_ = false;
    if (stareRemaining_ > 0) {
        stareRemaining_ = std::max(0.0f, stareRemaining_ - elapsed);
        return;
    }
    if (!cat.bracedAtGuest) {
        reactElapsed_ = 0;
        return;
    }
    reactElapsed_ += elapsed;
    if (reactElapsed_ >= scene.react) {
        phase_ = Phase::RunHome;
        runSpeed_ = 0;
    }
}

void Choreography::RunHome(const Scene& scene, float destination, float elapsed) {
    const float stoppingSpeed = std::max(3.0f, scene.retreatSpeed * std::sqrt((destination - distance_) / brakeDistance));
    runSpeed_ = std::min({runSpeed_ + scene.retreatSpeed * elapsed / boltTime, scene.retreatSpeed, stoppingSpeed});
    MoveTowards(destination, runSpeed_, elapsed);
    if (distance_ == destination) {
        phase_ = Phase::Watch;
        remaining_ = scene.settle + calmDown;
    }
}

std::optional<GuestRequest> Choreography::Request() const {
    switch (phase_) {
    case Phase::Hidden:
    case Phase::Freeze:
    case Phase::Leave: return std::nullopt;
    case Phase::Enter:
    case Phase::Wait: return GuestRequest::Doze;
    case Phase::Sneak: return peekRemaining_ > 0 ? GuestRequest::Peek : GuestRequest::Doze;
    case Phase::Near:
        return stareRemaining_ > 0 || returningAttention_ ? GuestRequest::AttendOne : GuestRequest::AttendTwo;
    case Phase::RunHome: return GuestRequest::AttendTwo;
    case Phase::Watch:
        if (remaining_ > calmDown) return GuestRequest::AttendTwo;
        if (remaining_ > watchWithoutHunting) return GuestRequest::AttendOne;
        return GuestRequest::AttendZero;
    }
    return std::nullopt;
}

void Choreography::Interrupt(bool freeze) {
    if (Hidden() || interruptedExit_) return;
    interruptedExit_ = true;
    phase_ = freeze ? Phase::Freeze : Phase::Leave;
    remaining_ = freeze ? huntFreeze : 0.0f;
}

float Choreography::Blink(bool canBlink, float elapsed) {
    const auto nextBlink = [&] { return std::uniform_real_distribution<float>(2.5f, 6.0f)(blinkRandom_); };
    if (!canBlink) {
        if (blinkRemaining_ > 0) blinkIn_ = nextBlink();
        blinkRemaining_ = 0;
        return 0;
    }
    if (blinkRemaining_ > 0) {
        blinkRemaining_ = std::max(0.0f, blinkRemaining_ - elapsed);
        if (blinkRemaining_ == 0) blinkIn_ = nextBlink();
        else return std::sin(pi * (1.0f - blinkRemaining_ / blinkTime));
    } else {
        blinkIn_ -= elapsed;
        if (blinkIn_ <= 0) blinkRemaining_ = blinkTime;
    }
    return 0;
}

void Choreography::UpdateBreathBubble(bool watching, float elapsed) {
    if (phase_ != Phase::Sneak) {
        bubbleWatchTime_.reset();
        bubbleAge_ = bubblePop_ = 0;
        return;
    }
    constexpr float minimumLookSeconds = 4.0f;
    constexpr float popDuration = 0.16f;
    if (bubblePop_ > 0 || (!watching && bubbleAge_ > 0)) {
        bubblePop_ += elapsed / popDuration;
        if (bubblePop_ >= 1.0f) bubbleAge_ = bubblePop_ = 0;
    } else if (bubbleAge_ > 0) {
        bubbleAge_ += elapsed;
    } else if (!watching) {
        bubbleWatchTime_.reset();
    } else if (bubbleWatchTime_) {
        *bubbleWatchTime_ += elapsed;
        bubbleAge_ = std::max(0.0f, *bubbleWatchTime_ - minimumLookSeconds);
        if (bubbleAge_ > 0) bubbleWatchTime_.reset();
    } else if (peekRemaining_ > 0) {
        // A peek starts the timer, and the eyes may stay open as it winds down.
        bubbleWatchTime_ = 0.0f;
    }
}

GuestFrame Choreography::Advance(const Scene& scene, Presence presence, std::optional<float> room, bool reduceMotion,
                                CatResponse cat, float elapsed, bool finishAfterRound) {
    roundEnded_ = false;
    if (Hidden()) interruptedExit_ = false;
    const bool wanted = presence != Presence::Absent && !interruptedExit_;
    if (!room || *room < scene.nearDistance) {
        if (!wanted) {
            phase_ = Phase::Hidden;
            stationary_ = false;
        }
        return {};
    }
    const float farPoint = std::min(scene.farDistance, *room);
    const float outside = std::min(farPoint + entranceReach, *room);
    closedRemaining_ = cat.looking ? scene.resume : std::max(0.0f, closedRemaining_ - elapsed);
    if (!wanted && (reduceMotion || phase_ == Phase::Hidden)) {
        phase_ = Phase::Hidden;
        stationary_ = false;
        return {};
    }
    if (reduceMotion) {
        stationary_ = true;
        phase_ = Phase::Wait;
        distance_ = farPoint;
        return {true, distance_, distance_ + crabWidth, gait_, 1.0f, 0, std::nullopt};
    }
    if (stationary_) {
        stationary_ = false;
        BeginWait(scene);
    }
    if (!wanted && !Leaving()) {
        phase_ = Phase::Leave;
    } else if (wanted && (phase_ == Phase::Hidden || phase_ == Phase::Leave)) {
        if (phase_ == Phase::Hidden) {
            distance_ = farPoint;
            entranceHold_ = firstHold;
            blinkIn_ = std::uniform_real_distribution<float>(2.5f, 6.0f)(blinkRandom_);
            blinkRemaining_ = 0;
            gait_ = 0;
            elapsed = 0;
        }
        phase_ = Phase::Enter;
    }
    const bool edgePhase = phase_ == Phase::Enter || Leaving();
    distance_ = std::clamp(distance_, scene.nearDistance, edgePhase ? outside : farPoint);

    entranceHold_ = std::max(0.0f, entranceHold_ - elapsed);
    const bool atEase = !cat.looking && closedRemaining_ == 0 && entranceHold_ == 0;

    switch (phase_) {
    case Phase::Hidden:
        return {};
    case Phase::Enter:
        if (atEase) MoveTowards(farPoint, 2.0f * scene.approachSpeed, elapsed);
        if (distance_ == farPoint) BeginWait(scene);
        break;
    case Phase::Wait:
        if (atEase) {
            remaining_ -= elapsed;
            if (remaining_ <= 0) {
                phase_ = Phase::Sneak;
                BeginStep(scene);
                peekIn_ = Draw(scene.peekEvery);
                peekRemaining_ = 0;
            }
        }
        break;
    case Phase::Sneak:
        Sneak(scene, atEase, elapsed);
        break;
    case Phase::Near:
        WatchAtNear(scene, cat, elapsed);
        break;
    case Phase::RunHome:
        RunHome(scene, farPoint, elapsed);
        break;
    case Phase::Watch:
        remaining_ -= elapsed;
        if (remaining_ <= 0) {
            roundEnded_ = true;
            if (finishAfterRound) phase_ = Phase::Leave;
            else BeginWait(scene);
        }
        break;
    case Phase::Freeze:
        remaining_ -= elapsed;
        if (remaining_ <= 0) phase_ = Phase::Leave;
        break;
    case Phase::Leave:
        MoveTowards(outside, 2.0f * scene.approachSpeed, elapsed);
        if (distance_ == outside) {
            phase_ = Phase::Hidden;
            return {};
        }
        break;
    }
    const float opacity = std::clamp(1.0f - (distance_ - farPoint) / entranceReach, 0.0f, 1.0f);
    const auto request = Request();
    const bool canBlink = atEase && request == GuestRequest::Doze;
    UpdateBreathBubble(cat.looking, elapsed);
    return {true, distance_, outside + crabWidth, gait_, opacity, Blink(canBlink, elapsed), request,
            bubbleAge_, bubblePop_};
}

} // namespace encounters
