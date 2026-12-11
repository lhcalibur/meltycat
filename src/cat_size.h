#pragma once

#include <algorithm>
#include <optional>

namespace cat_size {

constexpr int minimum = 50;
constexpr int maximum = 150;
constexpr int normal = 100;
constexpr int step = 5;
constexpr int tickSpacing = 25;
constexpr int sliderUnitsPerPercent = 10;

constexpr int Snap(int sliderPosition) {
    const int position = std::clamp(sliderPosition, minimum * sliderUnitsPerPercent,
                                    maximum * sliderUnitsPerPercent);
    constexpr int tickInterval = tickSpacing * sliderUnitsPerPercent;
    constexpr int stepInterval = step * sliderUnitsPerPercent;
    constexpr int tickPull = 35; // 3.5 percentage points
    const int nearestTick = (position + tickInterval / 2) / tickInterval * tickInterval;
    if (position >= nearestTick - tickPull && position <= nearestTick + tickPull) {
        return nearestTick / sliderUnitsPerPercent;
    }
    return (position + stepInterval / 2) / stepInterval * step;
}

constexpr int Stored(std::optional<unsigned long> percent) {
    if (!percent) return normal;
    const auto clamped = std::clamp(*percent, static_cast<unsigned long>(minimum),
                                   static_cast<unsigned long>(maximum));
    return Snap(static_cast<int>(clamped) * sliderUnitsPerPercent);
}

} // namespace cat_size
