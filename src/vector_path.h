#pragma once

#include "skin_spec.h"

namespace cat {

template <typename Point>
void BuildVectorPath(Gdiplus::GraphicsPath& path, const MarkPath& commands, const Point& transformed) {
    using Gdiplus::PointF;
    const auto towards = [](PointF from, PointF to) {
        return PointF{from.X + (to.X - from.X) * (2.0f / 3), from.Y + (to.Y - from.Y) * (2.0f / 3)};
    };
    PointF current, start;
    for (std::size_t i = 0; i < commands.size(); ++i) {
        const auto point = [&](std::size_t index) { return transformed(i, index); };
        const auto& command = commands[i];
        switch (command.kind) {
        case PathKind::Move:
            path.StartFigure();
            current = start = point(0);
            break;
        case PathKind::Line: {
            const auto end = point(0);
            path.AddLine(current, end);
            current = end;
            break;
        }
        case PathKind::Quad: {
            const auto control = point(0), end = point(1);
            path.AddBezier(current, towards(current, control), towards(end, control), end);
            current = end;
            break;
        }
        case PathKind::Cubic: {
            const auto end = point(2);
            path.AddBezier(current, point(0), point(1), end);
            current = end;
            break;
        }
        case PathKind::Close:
            path.CloseFigure();
            current = start;
            break;
        }
    }
}

} // namespace cat
