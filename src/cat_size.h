#pragma once

#include <algorithm>
#include <charconv>
#include <string_view>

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

inline int Stored(std::string_view setting) {
    if (setting.empty()) return normal;
    int percent = 0;
    const auto end = setting.data() + setting.size();
    const auto result = std::from_chars(setting.data(), end, percent);
    if (result.ec != std::errc{} || result.ptr != end) return normal;
    return Snap(std::clamp(percent, minimum, maximum) * sliderUnitsPerPercent);
}

} // namespace cat_size
