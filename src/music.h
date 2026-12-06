#pragma once

#include "groove.h"

#include <windows.h>

#include <chrono>
#include <mutex>
#include <optional>
#include <thread>

namespace music {

constexpr bool SupportsBuild(DWORD build) { return build >= 20348; }
bool Supported();

enum class CaptureStatus { Ready, SpotifyInaudible, Unavailable };

struct Snapshot {
    std::optional<Clock::time_point> heardAt;
    std::optional<Clock::time_point> beatAt;
    CaptureStatus status = CaptureStatus::Ready;

    bool Present(Clock::time_point now) const;
    GrooveMode Mode(Clock::time_point now) const;
};

class Capture {
public:
    ~Capture();
    void SetEnabled(bool enabled);
    Snapshot Read();
    Snapshot Take(std::vector<Clock::time_point>& beats);

private:
    void Run();
    void Publish(Snapshot state, const std::vector<Clock::time_point>& beats = {});

    std::mutex lock_;
    Snapshot state_;
    std::vector<Clock::time_point> beats_;
    std::thread worker_;
    HANDLE stop_ = nullptr;
    bool enabled_ = false;
};

} // namespace music
