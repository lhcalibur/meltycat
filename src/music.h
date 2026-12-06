#pragma once

#include <windows.h>

#include <chrono>
#include <mutex>
#include <optional>
#include <thread>

namespace music {

using Clock = std::chrono::steady_clock;
constexpr bool SupportsBuild(DWORD build) { return build >= 20348; }
bool Supported();

enum class CaptureStatus { Ready, SpotifyInaudible, Unavailable };

struct Snapshot {
    std::optional<Clock::time_point> heardAt;
    std::optional<Clock::time_point> beatAt;
    CaptureStatus status = CaptureStatus::Ready;

    bool Present(Clock::time_point now) const;
};

struct Motion { float x = 0, y = 0; };
Motion HeadMotion(const Snapshot& sound, Clock::time_point now, bool reduceMotion);

class Capture {
public:
    ~Capture();
    void SetEnabled(bool enabled);
    Snapshot Read();

private:
    void Run();
    void Publish(Snapshot state);

    std::mutex lock_;
    Snapshot state_;
    std::thread worker_;
    HANDLE stop_ = nullptr;
    bool enabled_ = false;
};

} // namespace music
