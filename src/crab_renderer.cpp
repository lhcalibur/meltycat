#include "encounters.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace encounters {
namespace {

using namespace Gdiplus;

constexpr DWORD outlineColor = 0x683D38;
constexpr DWORD legColor = 0x884F42;
constexpr DWORD shellColor = 0xD68164;
constexpr DWORD detailColor = 0xFFE0B6;
constexpr DWORD eyeColor = 0xFFF2DF;

Color Paint(BYTE alpha, DWORD rgb) {
    return Color(alpha, static_cast<BYTE>(rgb >> 16), static_cast<BYTE>(rgb >> 8), static_cast<BYTE>(rgb));
}

void FillShell(Graphics& graphics, GraphicsPath& outline, const SolidBrush& shell, const Pen& edge) {
    outline.CloseFigure();
    graphics.FillPath(&shell, &outline);
    graphics.DrawPath(&edge, &outline);
}

void DrawFeet(Graphics& graphics, const GuestFrame& guest, const Pen& legs) {
    for (const float direction : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) {
            const float phase = guest.gait + 2.1f * i + (direction > 0 ? 3.14159f : 0.0f);
            const float root = 7.8f - 2.9f * i;
            const float reach = 1.25f * std::sin(phase);
            const float lift = 1.2f * std::max(0.0f, std::cos(phase));
            const PointF points[]{{15.0f + direction * root, 12.4f},
                                  {15.0f + direction * (root + 1.8f), 15.0f},
                                  {15.0f + direction * (root + 3.0f) + reach, 17.25f - lift}};
            graphics.DrawLines(&legs, points, static_cast<INT>(std::size(points)));
        }
    }
}

void DrawClaw(Graphics& graphics, bool right, const SolidBrush& shell, const Pen& edge,
              const Pen& legs) {
    const float direction = right ? 1.0f : -1.0f;
    const float x = 15.0f + 10.55f * direction;
    const float y = right ? 7.75f : 9.6f;
    graphics.DrawLine(&legs, 15.0f + 7.5f * direction, 11.7f, x, y + 1.0f);

    const auto saved = graphics.Save();
    graphics.TranslateTransform(x, y);
    graphics.ScaleTransform(direction, 1.0f);
    GraphicsPath shape;
    shape.AddBezier(-2.05f, 0.85f, -2.45f, -1.7f, -0.85f, -3.1f, 1.15f, -3.25f);
    shape.AddBezier(1.15f, -3.25f, 0.45f, -2.15f, 0.0f, -1.1f, 0.75f, -0.55f);
    shape.AddBezier(0.75f, -0.55f, 1.35f, -0.63f, 2.25f, -1.5f, 2.7f, -1.8f);
    shape.AddBezier(2.7f, -1.8f, 2.9f, 1.6f, -0.25f, 3.45f, -2.05f, 0.85f);
    FillShell(graphics, shape, shell, edge);
    graphics.Restore(saved);
}

void DrawShell(Graphics& graphics, const SolidBrush& shell, const Pen& edge,
               const SolidBrush& detail) {
    GraphicsPath shape;
    shape.AddBezier(7.1f, 8.55f, 8.7f, 7.05f, 13.2f, 6.55f, 17.8f, 6.8f);
    shape.AddBezier(17.8f, 6.8f, 20.7f, 6.8f, 23.3f, 8.2f, 24.8f, 10.4f);
    shape.AddBezier(24.8f, 10.4f, 24.0f, 13.2f, 21.15f, 15.4f, 17.0f, 15.65f);
    shape.AddBezier(17.0f, 15.65f, 11.4f, 16.0f, 7.0f, 14.3f, 5.8f, 11.4f);
    shape.AddLine(5.8f, 11.4f, 7.1f, 8.55f);
    FillShell(graphics, shape, shell, edge);

    const PointF crescent[]{{8.8f, 10.4f}, {12.5f, 8.85f}, {15.5f, 8.85f},
                            {12.95f, 9.86f}, {11.45f, 11.4f}, {11.3f, 13.05f}};
    graphics.FillPolygon(&detail, crescent, static_cast<INT>(std::size(crescent)));
    graphics.FillEllipse(&detail, 16.3f, 9.05f, 1.35f, 1.35f);
}

void DrawEyes(Graphics& graphics, float blink, const Pen& edge, const SolidBrush& eye,
              const SolidBrush& pupil) {
    const float open = 1.0f - 0.9f * std::clamp(blink, 0.0f, 1.0f);
    const PointF spots[]{{12.6f, 3.6f}, {17.8f, 2.75f}};
    for (const PointF spot : spots) {
        graphics.DrawLine(&edge, spot.X - 0.75f, 8.0f, spot.X, spot.Y + 0.65f);
        if (open >= 0.28f) {
            graphics.FillEllipse(&eye, spot.X - 1.95f, spot.Y - 1.85f * open, 3.9f, 3.7f * open);
            graphics.DrawEllipse(&edge, spot.X - 1.95f, spot.Y - 1.85f * open, 3.9f, 3.7f * open);
            graphics.FillEllipse(&pupil, spot.X + 0.05f, spot.Y - 0.92f * open, 1.5f, 1.84f * open);
        } else {
            graphics.DrawBezier(&edge, spot.X - 1.55f, spot.Y, spot.X - 0.6f, spot.Y + 0.68f,
                                spot.X + 0.65f, spot.Y + 0.73f, spot.X + 1.55f, spot.Y);
        }
    }
}

void DrawBreathBubble(Graphics& graphics, const GuestFrame& guest) {
    const float age = guest.bubbleAge;
    if (age <= 0) return;
    constexpr float mouthX = 20.5f;
    constexpr float mouthY = 10.95f;
    constexpr float riseSeconds = 3.2f;
    constexpr float pi = 3.14159265f;
    constexpr float scale = 2.5f;
    constexpr float lineScale = 1.0f + 0.2f * (scale - 1.0f);
    const auto ease = [](float t) { return t * t * (3.0f - 2.0f * t); };
    const float rise = std::min(1.0f, age / riseSeconds);
    const float lift = ease(rise);
    const float swayEnvelope = std::sin(pi * rise);
    const float sway = 0.33f * std::sin(2.4f * pi * rise) * swayEnvelope * swayEnvelope;
    // Follow one curve from the mouth, easing back toward the eyes near the top.
    const float drift = lift * (1.40f + lift * (5.65f - 5.05f * lift));
    const float bob = ease(std::max(0.0f, (rise - 0.57f) / 0.43f));
    const float bobAngle = 2.0f * pi * age / 2.7f;
    const float strainTime = std::max(0.0f, age - (riseSeconds - 0.35f));
    const float strain = std::tanh(strainTime / 2.0f);
    const float trembleX = strain * std::sin(2.0f * pi * 3.6f * strainTime);
    const float trembleY = strain * std::sin(2.0f * pi * 4.5f * strainTime);
    const float radius = 0.58f + 0.97f * std::tanh(age / 2.9f) + 0.34f * strain * strain;
    const float x = mouthX + 0.36f + drift + sway + 0.10f * bob * std::sin(bobAngle) + 0.26f * trembleX;
    const float floatY = mouthY - 8.68f * lift + 0.12f * bob * std::cos(bobAngle) + 0.18f * trembleY;
    // Keep the bottom where the unscaled bubble would sit, so the extra size grows upwards.
    const float restY = std::max(radius * (1.0f - 0.06f * trembleX) + 0.35f, floatY);
    const float radiusX = scale * radius * (1.0f + 0.06f * trembleX);
    const float radiusY = scale * radius * (1.0f - 0.06f * trembleX);
    const float y = restY - radiusY + radiusY / scale;
    const float opacity = guest.opacity * std::min(1.0f, age / 0.18f);

    if (rise < 0.28f && guest.bubblePop == 0) {
        Pen mouth(Paint(static_cast<BYTE>(215 * opacity * (1.0f - rise / 0.28f)), outlineColor), lineScale * 0.52f);
        mouth.SetStartCap(LineCapRound);
        mouth.SetEndCap(LineCapRound);
        graphics.DrawBezier(&mouth, mouthX - 1.3f, mouthY + 0.08f, mouthX - 0.86f, mouthY + 0.48f,
                            mouthX - 0.39f, mouthY + 0.47f, mouthX, mouthY);
    }

    if (guest.bubblePop > 0) {
        const float pop = guest.bubblePop;
        const float remaining = 1.0f - pop;
        const float snap = 1.0f - remaining * remaining * remaining;
        const float burstRadius = scale * radius * (1.0f + 0.25f * snap);
        const float fade = opacity * (1.0f - pop * pop);
        const RectF pulse(x - burstRadius, y - burstRadius, 2 * burstRadius, 2 * burstRadius);
        const float skin = std::max(0.0f, 1.0f - pop / 0.2f);
        const float rim = std::max(0.0f, 1.0f - pop / 0.35f);
        const SolidBrush flash(Paint(static_cast<BYTE>(248 * opacity * skin * skin), 0xF1FFF9));
        const Pen ring(Paint(static_cast<BYTE>(255 * opacity * rim * rim), 0x387780), lineScale * 0.76f);
        graphics.FillEllipse(&flash, pulse);
        graphics.DrawEllipse(&ring, pulse);

        const float inner = burstRadius + 0.16f + 0.30f * pop;
        const float outer = inner + 0.92f + 0.38f * snap;
        Pen ray(Paint(static_cast<BYTE>(250 * fade), 0x387780), lineScale * 0.55f);
        ray.SetStartCap(LineCapRound);
        ray.SetEndCap(LineCapRound);
        for (int i = 0; i < 8; ++i) {
            const float angle = (i + 0.5f) * pi / 4.0f;
            const float dx = std::cos(angle);
            const float dy = std::sin(angle);
            graphics.DrawLine(&ray, x + dx * inner, y + dy * inner, x + dx * outer, y + dy * outer);
        }
        return;
    }
    const Pen rim(Paint(static_cast<BYTE>(234 * opacity), 0x4B797E), lineScale * 0.42f);
    const SolidBrush film(Paint(static_cast<BYTE>(190 * opacity), 0xDDF5EF));
    const SolidBrush highlight(Paint(static_cast<BYTE>(248 * opacity), 0xFFFDF3));
    graphics.FillEllipse(&film, x - radiusX, y - radiusY, 2 * radiusX, 2 * radiusY);
    graphics.DrawEllipse(&rim, x - radiusX, y - radiusY, 2 * radiusX, 2 * radiusY);
    graphics.FillEllipse(&highlight, x - 0.59f * radiusX, y - 0.62f * radiusY, 0.70f * radiusX, 0.53f * radiusY);
}

} // namespace

void DrawCrab(Graphics& graphics, const GuestFrame& guest) {
    if (!guest.visible || guest.opacity <= 0) return;
    const auto placed = graphics.Save();
    graphics.SetSmoothingMode(SmoothingModeAntiAlias);
    graphics.TranslateTransform(-guest.distance - crabWidth, cat::cornerY - crabHeight);
    const auto body = graphics.Save();
    graphics.SetClip(RectF(0.0f, 0.0f, crabWidth, crabHeight), CombineModeIntersect);

    const auto alpha = static_cast<BYTE>(std::lround(255.0f * guest.opacity));
    const SolidBrush shell(Paint(alpha, shellColor));
    const SolidBrush detail(Paint(alpha, detailColor));
    const SolidBrush eye(Paint(alpha, eyeColor));
    const SolidBrush pupil(Paint(alpha, 0x29242B));
    Pen edge(Paint(alpha, outlineColor), 0.7f);
    edge.SetLineJoin(LineJoinRound);
    Pen legs(Paint(alpha, legColor), 1.0f);
    legs.SetLineJoin(LineJoinRound);
    legs.SetStartCap(LineCapRound);
    legs.SetEndCap(LineCapRound);

    DrawFeet(graphics, guest, legs);
    DrawClaw(graphics, false, shell, edge, legs);
    DrawClaw(graphics, true, shell, edge, legs);
    DrawEyes(graphics, guest.blink, edge, eye, pupil);
    DrawShell(graphics, shell, edge, detail);
    graphics.Restore(body);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
    DrawBreathBubble(graphics, guest);
    graphics.Restore(placed);
}

void DrawCrabIcon(Graphics& graphics) {
    const auto saved = graphics.Save();
    graphics.TranslateTransform(crabWidth, crabHeight - cat::cornerY);
    GuestFrame guest;
    guest.visible = true;
    guest.opacity = 1;
    DrawCrab(graphics, guest);
    graphics.Restore(saved);
}

} // namespace encounters
