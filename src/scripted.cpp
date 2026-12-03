#include "encounters.h"
#include "vector_path.h"

#include <algorithm>
#include <cmath>

namespace encounters {
namespace {

double Progress(Ease ease, double t) {
    const double remaining = 1 - t;
    switch (ease) {
    case Ease::Linear: return t;
    case Ease::In: return t * t;
    case Ease::Out: return 1 - remaining * remaining;
    case Ease::InOut: return t < 0.5 ? 2 * t * t : 1 - 2 * remaining * remaining;
    }
    return t;
}

Gdiplus::Color Fade(Gdiplus::Color color, float opacity) {
    return {static_cast<BYTE>(std::lround(color.GetAlpha() * opacity)),
            color.GetRed(), color.GetGreen(), color.GetBlue()};
}

} // namespace

ScriptedFrame ScriptedEncounter::Sample(double elapsed) const {
    if (elapsed >= duration) return {true, {}, {}};
    ScriptedFrame frame;
    const auto cue = std::upper_bound(cues.begin(), cues.end(), elapsed,
                                     [](double now, const CatCue& item) { return now < item.at; });
    if (cue != cues.begin()) frame.request = std::prev(cue)->request;
    const auto key = std::upper_bound(keys.begin(), keys.end(), elapsed,
                                     [](double now, const AssetKey& item) { return now < item.at; });
    if (key != keys.begin()) {
        const auto& previous = *std::prev(key);
        frame.asset = previous.position;
        if (key != keys.end()) {
            const auto progress = static_cast<float>(Progress(key->ease, (elapsed - previous.at) / (key->at - previous.at)));
            auto& position = *frame.asset;
            position.x += (key->position.x - position.x) * progress;
            position.y += (key->position.y - position.y) * progress;
            position.opacity += (key->position.opacity - position.opacity) * progress;
        }
    }
    return frame;
}

void ScriptedFrame::ApplyRequest(cat::Animation& animation) const {
    const auto target = asset && asset->opacity > 0 ? Gdiplus::PointF{asset->x, asset->y}
                                                    : Gdiplus::PointF{-20, 72};
    ApplyGuestRequest(animation, request, target, true);
}

void DrawVectorAsset(Gdiplus::Graphics& graphics, const VectorAsset& asset, const AssetPosition& position) {
    if (position.opacity <= 0) return;
    const auto saved = graphics.Save();
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.TranslateTransform(position.x - asset.width / 2, position.y - asset.height / 2);
    graphics.SetClip(Gdiplus::RectF(0, 0, asset.width, asset.height), Gdiplus::CombineModeIntersect);
    for (const auto& shape : asset.shapes) {
        Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
        cat::BuildVectorPath(path, shape.path, [&](std::size_t i, std::size_t j) { return shape.path[i].points[j]; });
        if (shape.fill) {
            Gdiplus::SolidBrush fill(Fade(*shape.fill, position.opacity));
            graphics.FillPath(&fill, &path);
        }
        if (shape.stroke && shape.lineWidth > 0) {
            Gdiplus::Pen stroke(Fade(*shape.stroke, position.opacity), shape.lineWidth);
            stroke.SetLineJoin(Gdiplus::LineJoinRound);
            stroke.SetStartCap(Gdiplus::LineCapRound);
            stroke.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawPath(&stroke, &path);
        }
    }
    graphics.Restore(saved);
}

} // namespace encounters
