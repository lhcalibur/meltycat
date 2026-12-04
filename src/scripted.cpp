#include "encounters.h"
#include "poof.h"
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

void DrawShapes(Gdiplus::Graphics& graphics, const VectorAsset& asset) {
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    for (const auto& shape : asset.shapes) {
        Gdiplus::GraphicsPath path(Gdiplus::FillModeWinding);
        cat::BuildVectorPath(path, shape.path, [&](std::size_t i, std::size_t j) { return shape.path[i].points[j]; });
        if (shape.fill) {
            Gdiplus::SolidBrush fill(*shape.fill);
            graphics.FillPath(&fill, &path);
        }
        if (shape.stroke && shape.lineWidth > 0) {
            Gdiplus::Pen stroke(*shape.stroke, shape.lineWidth);
            stroke.SetLineJoin(Gdiplus::LineJoinRound);
            stroke.SetStartCap(Gdiplus::LineCapRound);
            stroke.SetEndCap(Gdiplus::LineCapRound);
            graphics.DrawPath(&stroke, &path);
        }
    }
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
            position.rotation += (key->position.rotation - position.rotation) * progress;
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
    graphics.TranslateTransform(position.x, position.y);
    graphics.RotateTransform(position.rotation);
    graphics.TranslateTransform(-asset.width / 2, -asset.height / 2);
    graphics.SetClip(Gdiplus::RectF(0, 0, asset.width, asset.height), Gdiplus::CombineModeIntersect);
    if (position.opacity >= 1) {
        DrawShapes(graphics, asset);
    } else {
        // Fade the composited asset so overlapping fills and creases fade at the same rate.
        Gdiplus::Matrix transform;
        graphics.GetTransform(&transform);
        Gdiplus::REAL elements[6]{};
        transform.GetElements(elements);
        const auto scale = std::clamp(std::hypot(elements[0], elements[1]), 1.0f, 4.0f);
        const auto width = static_cast<INT>(std::ceil(asset.width * scale));
        const auto height = static_cast<INT>(std::ceil(asset.height * scale));
        Gdiplus::Bitmap layer(width, height, PixelFormat32bppPARGB);
        {
            Gdiplus::Graphics target(&layer);
            target.Clear(Gdiplus::Color(0, 0, 0, 0));
            target.ScaleTransform(width / asset.width, height / asset.height);
            DrawShapes(target, asset);
        }
        DrawWithOpacity(graphics, layer, {0, 0, asset.width, asset.height}, position.opacity);
    }
    graphics.Restore(saved);
}

} // namespace encounters
