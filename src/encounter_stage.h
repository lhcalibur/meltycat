#pragma once

#include "encounter_library.h"

#include <future>

namespace encounters {

class ScriptedStage {
public:
    bool Start(InstalledEncounter entry, bool tryPlay, Clock::time_point now);
    void Cancel(std::wstring_view id = {});
    ScriptedFrame Frame(Clock::time_point now, bool available, const Library& library);
    const InstalledEncounter& Active() const { return entry_; }

private:
    InstalledEncounter entry_;
    bool tryPlay_ = false;
    Clock::time_point last_{};
    double elapsed_ = 0;
};

struct RecycleBinCount {
    DWORD fixedDrives;
    std::uint64_t items;
};

class TrashBaseline {
public:
    bool Observe(std::optional<RecycleBinCount> count);
    void Reset() { previous_.reset(); }

private:
    std::optional<RecycleBinCount> previous_;
};

class TrashWatcher {
public:
    bool Poll(Clock::time_point now, bool listening, bool stageFree);

private:
    std::future<std::optional<RecycleBinCount>> pending_;
    TrashBaseline baseline_;
    Clock::time_point next_{};
    bool listening_ = false;
    bool discard_ = false;
    bool busy_ = false;
};

} // namespace encounters
