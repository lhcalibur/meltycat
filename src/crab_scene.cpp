#include "encounters.h"

#include <algorithm>
#include <cmath>

namespace encounters {
namespace {

constexpr float crabHeight = 18.0f;

} // namespace

bool GuestFrame::SameDrawing(const GuestFrame& other) const {
    return visible == other.visible && (!visible || (distance == other.distance && leftExtent == other.leftExtent &&
                                                     gait == other.gait && opacity == other.opacity));
}

Gdiplus::PointF GuestFrame::Target() const {
    return {-distance - crabWidth / 2, cat::cornerY - crabHeight / 2};
}

void Choreography::EnterPhase(Phase phase, float delay) {
    phase_ = phase;
    remaining_ = delay;
    attentionLost_ = false;
    resumeRemaining_ = 0;
    reactElapsed_ = 0;
}

void Choreography::BeginWait(const Scene& scene) {
    EnterPhase(Phase::Wait, std::uniform_real_distribution<float>(scene.waitMin, scene.waitMax)(random_));
}

void Choreography::MoveTowards(float destination, float speed, float dt) {
    const float change = std::clamp(destination - distance_, -speed * dt, speed * dt);
    gait_ = std::fmod(gait_ + std::abs(change) * 0.9f, 6.2831853f);
    distance_ = std::abs(destination - distance_) <= speed * dt ? destination : distance_ + change;
}

std::optional<HuntLevel> Choreography::Request() const {
    if (phase_ == Phase::Hidden || phase_ == Phase::Leave) return std::nullopt;
    if (phase_ == Phase::Near && !attentionLost_ && resumeRemaining_ == 0) return HuntLevel::LevelTwo;
    return HuntLevel::LevelOne;
}

GuestFrame Choreography::Advance(const Scene& scene, Presence presence, std::optional<float> room, bool reduceMotion,
                                bool attentionOnGuest, bool bracedAtGuest, float elapsed) {
    const bool wanted = presence != Presence::Absent;
    if (!room || *room < scene.nearDistance) {
        if (!wanted) {
            EnterPhase(Phase::Hidden);
            stationary_ = false;
        }
        return {};
    }
    const float farPoint = std::min(scene.farDistance, *room);
    const float outside = std::min(farPoint + entranceReach, *room);
    if (!wanted && (reduceMotion || phase_ == Phase::Hidden)) {
        EnterPhase(Phase::Hidden);
        stationary_ = false;
        return {};
    }
    if (reduceMotion) {
        stationary_ = true;
        EnterPhase(Phase::Wait);
        distance_ = farPoint;
        return {true, distance_, distance_ + crabWidth, gait_, 1.0f, Request()};
    }
    if (stationary_) {
        stationary_ = false;
        BeginWait(scene);
    }
    if (!wanted && phase_ != Phase::Leave) {
        EnterPhase(Phase::Leave);
    } else if (wanted && (phase_ == Phase::Hidden || phase_ == Phase::Leave)) {
        if (phase_ == Phase::Hidden) {
            distance_ = outside;
            gait_ = 0;
        }
        EnterPhase(Phase::Enter);
    }
    const bool edgePhase = phase_ == Phase::Enter || phase_ == Phase::Leave;
    distance_ = std::clamp(distance_, scene.nearDistance, edgePhase ? outside : farPoint);

    float active = std::max(0.0f, elapsed);
    if (phase_ == Phase::Approach || phase_ == Phase::Near) {
        if (!attentionOnGuest) {
            attentionLost_ = true;
            resumeRemaining_ = scene.resume;
            reactElapsed_ = 0;
            active = 0;
        } else {
            attentionLost_ = false;
            const float hold = std::min(resumeRemaining_, active);
            resumeRemaining_ -= hold;
            active -= hold;
        }
    }

    switch (phase_) {
    case Phase::Hidden:
        return {};
    case Phase::Enter:
        MoveTowards(farPoint, scene.retreatSpeed, active);
        if (distance_ == farPoint) BeginWait(scene);
        break;
    case Phase::Wait:
        remaining_ -= active;
        if (remaining_ <= 0) EnterPhase(Phase::Approach);
        break;
    case Phase::Approach:
        MoveTowards(scene.nearDistance, scene.approachSpeed, active);
        if (distance_ == scene.nearDistance && attentionOnGuest && resumeRemaining_ == 0) EnterPhase(Phase::Near);
        break;
    case Phase::Near:
        if (attentionOnGuest && resumeRemaining_ == 0 && bracedAtGuest) {
            reactElapsed_ += active;
            if (reactElapsed_ >= scene.react) EnterPhase(Phase::Retreat);
        } else {
            reactElapsed_ = 0;
        }
        break;
    case Phase::Retreat:
        MoveTowards(farPoint, scene.retreatSpeed, active);
        if (distance_ == farPoint) EnterPhase(Phase::Settle, scene.settle);
        break;
    case Phase::Settle:
        remaining_ -= active;
        if (remaining_ <= 0) BeginWait(scene);
        break;
    case Phase::Leave:
        MoveTowards(outside, scene.retreatSpeed, active);
        if (distance_ == outside) {
            EnterPhase(Phase::Hidden);
            return {};
        }
        break;
    }
    const float opacity = std::clamp(1.0f - (distance_ - farPoint) / entranceReach, 0.0f, 1.0f);
    return {true, distance_, outside + crabWidth, gait_, opacity, Request()};
}

void DrawCrab(Gdiplus::Graphics& graphics, const GuestFrame& guest) {
    if (!guest.visible || guest.opacity <= 0) return;
    using namespace Gdiplus;
    const auto saved = graphics.Save();
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.TranslateTransform(-guest.distance - crabWidth, cat::cornerY - crabHeight);
    const auto opacity = static_cast<BYTE>(std::lround(255.0f * guest.opacity));
    const Color shellColor(opacity, 0xE3, 0x57, 0x30);
    const Color lineColor(opacity, 0x9E, 0x33, 0x1A);
    const SolidBrush shell(shellColor);
    const SolidBrush whites(Color(opacity, 0xFA, 0xF7, 0xF0));
    const SolidBrush pupils(Color(opacity, 0x1A, 0x14, 0x17));
    Pen legs(lineColor, 1.2f);
    legs.SetStartCap(LineCapRound);
    legs.SetEndCap(LineCapRound);
    for (int i = 0; i < 3; ++i) {
        const float x = 7.0f + 3.0f * i;
        const float foot = x - 4.0f + 0.9f * std::sin(guest.gait + 2.1f * i);
        graphics.DrawLine(&legs, x, 13.0f, foot, 17.2f);
        graphics.DrawLine(&legs, crabWidth - x, 13.0f, crabWidth - foot, 17.2f);
    }
    Pen arms(lineColor, 1.6f);
    graphics.DrawLine(&arms, 7.0f, 11.0f, 4.5f, 9.0f);
    graphics.DrawLine(&arms, 23.0f, 11.0f, 25.5f, 9.0f);
    const auto claw = [&](float x, float sign) {
        GraphicsPath round;
        round.AddEllipse(x, 5.0f, 6.0f, 6.0f);
        const float cut = x + 3.0f;
        const PointF points[]{{cut - 3.2f * sign, 7.2f}, {cut + 0.6f * sign, 8.0f},
                              {cut - 3.2f * sign, 8.8f}};
        GraphicsPath notch;
        notch.AddPolygon(points, 3);
        Region shape(&round);
        shape.Exclude(&notch);
        graphics.FillRegion(&shell, &shape);
    };
    claw(0.6f, 1.0f);
    claw(23.4f, -1.0f);
    graphics.FillEllipse(&shell, 5.0f, 7.0f, 20.0f, 9.0f);
    Pen outline(lineColor, 0.75f);
    graphics.DrawEllipse(&outline, 5.0f, 7.0f, 20.0f, 9.0f);
    for (const float x : {12.0f, 18.0f}) {
        graphics.DrawLine(&outline, x, 8.0f, x, 3.5f);
        graphics.FillEllipse(&whites, x - 1.8f, 0.8f, 3.6f, 3.6f);
        graphics.FillEllipse(&pupils, x - 0.3f, 1.7f, 1.8f, 1.8f);
    }
    graphics.Restore(saved);
}

} // namespace encounters
