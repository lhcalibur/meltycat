#pragma once

#include <windows.h>
#include <gdiplus.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace cat {

constexpr std::size_t maxSkinBytes = 512 * 1024;
constexpr int tailSegments = 24;

enum class Part { Head, Ear, Body, FarPaw, NearPaw, Paws, Ruff, Tail };
enum class Space { Head, Skull, Ear, Body, Foot, Tail };
enum class Ears { Plain, Tufted, Folded };
enum class PathKind { Move, Line, Quad, Cubic, Close };

struct PathCommand {
    PathKind kind;
    std::array<Gdiplus::PointF, 3> points{};
};

using MarkPath = std::vector<PathCommand>;

std::optional<Gdiplus::Color> ParsePaint(std::wstring_view text);
std::optional<MarkPath> ParseVectorPath(std::wstring_view path, std::wstring& error);

struct Dome {
    Gdiplus::PointF center;
    Gdiplus::PointF radius;
    float height;
    std::optional<float> base;
};

struct Mark {
    Part part;
    Space space;
    Gdiplus::Color color;
    MarkPath path;
    MarkPath asleep;
    MarkPath braced;
    bool mirror;
    float depth;
    bool left;
    bool onHead = false;
    std::optional<Dome> dome = std::nullopt;
};

struct Accessory {
    Mark mark;
    bool front;
    double at;
};

struct TailBand {
    int from;
    int to;
    Gdiplus::Color color;
};

struct SkinSpec {
    std::wstring name;
    std::wstring author;
    bool longhair = false;
    Ears ears = Ears::Plain;
    bool roundFace = false;
    bool missingLeftFrontPaw = false;
    bool missingRightFrontPaw = false;
    Gdiplus::Color coat, face, ear, tail, ruff;
    std::optional<Gdiplus::Color> outline, ruffEdge, faceOutline;
    float faceOutlineWidth = 1;
    Gdiplus::Color iris, pupil, eyelid, whisker, crease, mouth;
    float eyeShine = 0;
    std::vector<Mark> marks;
    std::vector<TailBand> tailBands;
    std::vector<Accessory> accessories;
};

std::optional<SkinSpec> ParseSkin(std::string_view bytes, std::wstring& error);
bool IsAccessoryItem(std::string_view bytes);

} // namespace cat
