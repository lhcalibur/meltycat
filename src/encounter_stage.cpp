#include "encounter_stage.h"

#include <shellapi.h>

#include <algorithm>

namespace encounters {
namespace {

using namespace std::chrono_literals;
constexpr auto trashInterval = 300ms;

std::optional<RecycleBinCount> QueryLocalBins() {
    const DWORD drives = GetLogicalDrives();
    if (!drives) return std::nullopt;
    RecycleBinCount result{};
    wchar_t root[] = L"A:\\";
    for (unsigned i = 0; i < 26; ++i) {
        const DWORD bit = DWORD{1} << i;
        if (!(drives & bit)) continue;
        root[0] = static_cast<wchar_t>(L'A' + i);
        if (GetDriveTypeW(root) != DRIVE_FIXED) continue;
        SHQUERYRBINFO info{};
        info.cbSize = sizeof(info);
        if (SHQueryRecycleBinW(root, &info) != S_OK || info.i64NumItems < 0) return std::nullopt;
        result.fixedDrives |= bit;
        result.items += static_cast<std::uint64_t>(info.i64NumItems);
    }
    return result;
}

} // namespace

bool ScriptedStage::Start(InstalledEncounter entry, bool tryPlay, Clock::time_point now) {
    if (entry_ || !entry || !entry->scripted) return false;
    entry_ = std::move(entry);
    tryPlay_ = tryPlay;
    last_ = now;
    elapsed_ = 0;
    return true;
}

void ScriptedStage::Cancel(std::wstring_view id) {
    if (entry_ && (id.empty() || entry_->metadata.id == id)) entry_.reset();
}

ScriptedFrame ScriptedStage::Frame(Clock::time_point now, bool available, const Library& library) {
    if (!entry_) return {};
    if (!available || (!tryPlay_ && !library.Enabled(entry_->metadata.id))) {
        Cancel();
        return {};
    }
    elapsed_ += std::clamp(std::chrono::duration<double>(now - last_).count(), 0.0, 0.1);
    last_ = now;
    const auto frame = entry_->scripted->Sample(elapsed_);
    if (frame.ended) Cancel();
    return frame;
}

bool TrashBaseline::Observe(std::optional<RecycleBinCount> count) {
    if (!count) return false;
    const bool grew = previous_ && previous_->fixedDrives == count->fixedDrives && count->items > previous_->items;
    previous_ = count;
    return grew;
}

bool TrashWatcher::Poll(Clock::time_point now, bool listening, bool stageFree) {
    if (listening_ != listening) {
        listening_ = listening;
        OutputDebugStringW(listening ? L"MeltyCat: Recycle Bin count watch started\n"
                                     : L"MeltyCat: Recycle Bin count watch stopped\n");
        baseline_.Reset();
        next_ = {};
        discard_ = pending_.valid();
    }
    bool event = false;
    if (pending_.valid() && pending_.wait_for(0s) == std::future_status::ready) {
        const auto count = pending_.get();
        if (listening_ && !discard_) event = baseline_.Observe(count) && stageFree && !busy_;
        discard_ = false;
    }
    if (listening_ && !pending_.valid() && now >= next_) {
        next_ = now + trashInterval;
        busy_ = !stageFree;
        // A slow or cold shell query must never block an animation frame.
        try {
            pending_ = std::async(std::launch::async, QueryLocalBins);
        } catch (const std::system_error&) {
            // Retry on the next count interval.
        }
    }
    return event;
}

} // namespace encounters
