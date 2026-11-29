#include "encounters.h"
#include "skin_resources.h"

#include <shlobj.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>

namespace encounters {
namespace {

using namespace std::chrono_literals;
using namespace winrt::Windows::Data::Json;

constexpr std::size_t entryLimit = 256;
constexpr std::size_t candidateLimit = 64;
constexpr DWORD byteLimit = 4096;
constexpr auto readInterval = 2s;
constexpr float maxFrameSeconds = 0.1f;
constexpr std::int64_t unixEpochFileTicks = 116444736000000000LL;

JsonObject ParseObject(std::string_view json) {
    if (json.empty() || json.size() > static_cast<std::size_t>(std::numeric_limits<int>::max())) return nullptr;
    const auto size = static_cast<int>(json.size());
    const int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json.data(), size, nullptr, 0);
    if (!length) return nullptr;
    std::wstring unicode(static_cast<std::size_t>(length), L'\0');
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, json.data(), size, unicode.data(), length)) {
        return nullptr;
    }
    JsonObject object{nullptr};
    return JsonObject::TryParse(unicode, object) ? object : nullptr;
}

std::optional<WorkState> ParseState(std::wstring_view text) {
    if (text == L"working") return WorkState::Working;
    if (text == L"waiting") return WorkState::Waiting;
    return std::nullopt;
}

bool IsSource(std::wstring_view value) {
    return !value.empty() && value.size() <= 32 &&
           value.find_first_not_of(L"abcdefghijklmnopqrstuvwxyz0123456789-") == std::wstring_view::npos;
}

bool IsSnapshotName(std::wstring_view name) {
    const auto dot = name.find(L'.');
    if (dot == std::wstring_view::npos || !IsSource(name.substr(0, dot)) || name.size() < dot + 7 ||
        name.substr(name.size() - 5) != L".json") return false;
    const auto instance = name.substr(dot + 1, name.size() - dot - 6);
    return instance.size() <= 64 && instance.find_first_not_of(
        L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_") == std::wstring_view::npos;
}

std::uint64_t FileTicks(FILETIME time) {
    return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
}

std::optional<Snapshot> ParseSnapshot(const std::wstring& name, std::string_view bytes, WallClock::time_point now) {
    try {
        const auto dot = name.find(L'.');
        const std::wstring_view source(name.data(), dot);
        const std::wstring_view instance(name.data() + dot + 1, name.size() - dot - 6);
        const auto json = ParseObject(bytes);
        if (!json || json.GetNamedString(L"protocol") != L"meltycat-signal" ||
            json.GetNamedNumber(L"protocolVersion") != 1 || json.GetNamedString(L"source") != source ||
            json.GetNamedString(L"instance") != instance) return std::nullopt;
        const auto state = ParseState(json.GetNamedString(L"state"));
        const auto updated = ParseUtc(json.GetNamedString(L"updatedAt"));
        const auto ttl = json.GetNamedNumber(L"ttlSeconds");
        if (!state || !updated || !(ttl >= 10 && ttl <= 86400) || std::floor(ttl) != ttl ||
            *updated > now + 60s || now > *updated + std::chrono::seconds(static_cast<int>(ttl))) return std::nullopt;
        return Snapshot{name, std::wstring(source), *state};
    } catch (const winrt::hresult_error&) {
        return std::nullopt;
    }
}

std::optional<Snapshot> ReadSnapshot(const std::filesystem::path& directory, const std::wstring& name,
                                     WallClock::time_point now) {
    std::array<char, byteLimit> bytes{};
    DWORD read = 0;
    {
        const auto file = CreateFileW((directory / name).c_str(), GENERIC_READ,
                                      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                      OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (file == INVALID_HANDLE_VALUE) return std::nullopt;
        const winrt::handle handle{file};
        BY_HANDLE_FILE_INFORMATION info{};
        if (!GetFileInformationByHandle(handle.get(), &info) ||
            (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
            info.nFileSizeHigh != 0 || info.nFileSizeLow > byteLimit ||
            !ReadFile(handle.get(), bytes.data(), info.nFileSizeLow, &read, nullptr) || read != info.nFileSizeLow) {
            return std::nullopt;
        }
        LARGE_INTEGER finalSize{};
        if (!GetFileSizeEx(handle.get(), &finalSize) || finalSize.QuadPart != read) return std::nullopt;
    }
    return ParseSnapshot(name, std::string_view(bytes.data(), read), now);
}

std::filesystem::path LocalSignals() {
    PWSTR value = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &value))) return {};
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> path(value, CoTaskMemFree);
    return std::filesystem::path(path.get()) / L"meltycat" / L"signals";
}

} // namespace

std::optional<WallClock::time_point> ParseUtc(std::wstring_view text) {
    if (text.size() < 20 || text[4] != L'-' || text[7] != L'-' || text[10] != L'T' ||
        text[13] != L':' || text[16] != L':' || text.back() != L'Z') return std::nullopt;
    const auto digits = [text](std::size_t offset, std::size_t length) -> std::optional<WORD> {
        WORD value = 0;
        for (const wchar_t digit : text.substr(offset, length)) {
            if (digit < L'0' || digit > L'9') return std::nullopt;
            value = static_cast<WORD>(value * 10 + digit - L'0');
        }
        return value;
    };
    const auto year = digits(0, 4), month = digits(5, 2), day = digits(8, 2);
    const auto hour = digits(11, 2), minute = digits(14, 2), second = digits(17, 2);
    if (!year || !month || !day || !hour || !minute || !second) return std::nullopt;

    std::int64_t fraction = 0;
    if (text.size() != 20) {
        if (text[19] != L'.' || text.size() < 22) return std::nullopt;
        std::int64_t place = 1000000;
        for (const wchar_t digit : text.substr(20, text.size() - 21)) {
            if (digit < L'0' || digit > L'9') return std::nullopt;
            fraction += (digit - L'0') * place;
            place /= 10;
        }
    }
    const SYSTEMTIME utc{*year, *month, 0, *day, *hour, *minute, *second, 0};
    FILETIME ticks{};
    if (!SystemTimeToFileTime(&utc, &ticks)) return std::nullopt;
    using FileDuration = std::chrono::duration<std::int64_t, std::ratio<1, 10000000>>;
    const FileDuration sinceEpoch{static_cast<std::int64_t>(FileTicks(ticks)) - unixEpochFileTicks + fraction};
    return WallClock::time_point(std::chrono::duration_cast<WallClock::duration>(sinceEpoch));
}

std::optional<Scene> ParseScene(std::string_view bytes) {
    try {
        const auto json = ParseObject(bytes);
        if (!json || json.GetNamedNumber(L"formatVersion") != 1 || json.GetNamedString(L"format") != L"meltycat-scene" ||
            json.GetNamedObject(L"guest").GetNamedString(L"look") != L"crab") return std::nullopt;
        const auto name = json.GetNamedString(L"name");
        if (name.empty() || name.size() > 40 || json.GetNamedString(L"version").empty()) return std::nullopt;
        const auto trigger = json.GetNamedObject(L"trigger");
        const auto signal = trigger.GetNamedObject(L"signal");
        const auto choreography = json.GetNamedObject(L"choreography");
        if (choreography.GetNamedString(L"kind") != L"sneak") return std::nullopt;

        Scene scene;
        for (const auto& entry : signal.GetNamedArray(L"sources")) {
            const auto source = entry.GetString();
            if (!IsSource(source)) return std::nullopt;
            scene.sources.emplace_back(source);
        }
        for (const auto& entry : signal.GetNamedArray(L"states")) {
            const auto state = ParseState(entry.GetString());
            if (!state) return std::nullopt;
            scene.states.push_back(*state);
        }
        if (scene.sources.empty() || scene.states.empty()) return std::nullopt;
        const auto number = [](double value, float minimum = 0.0f) {
            if (!(value >= minimum && value <= std::numeric_limits<float>::max())) throw winrt::hresult_invalid_argument();
            return static_cast<float>(value);
        };
        const auto range = [&](std::wstring_view key, bool positive) {
            const auto values = choreography.GetNamedArray(key);
            if (values.Size() != 2) throw winrt::hresult_invalid_argument();
            const SecondsRange result{number(values.GetNumberAt(0)), number(values.GetNumberAt(1))};
            if (result.minimum > result.maximum || (positive && result.minimum == 0.0f)) {
                throw winrt::hresult_invalid_argument();
            }
            return result;
        };
        scene.linger = std::chrono::duration<double>(number(trigger.GetNamedNumber(L"lingerSeconds")));
        scene.farDistance = number(choreography.GetNamedNumber(L"farDistance"));
        scene.nearDistance = number(choreography.GetNamedNumber(L"nearDistance"), -crabWidth);
        scene.wait = range(L"waitSeconds", false);
        scene.step = range(L"stepSeconds", true);
        scene.pause = range(L"pauseSeconds", true);
        scene.dash = range(L"dashSeconds", true);
        scene.peekEvery = range(L"peekEverySeconds", true);
        scene.peek = range(L"peekSeconds", true);
        scene.approachSpeed = number(choreography.GetNamedNumber(L"approachSpeed"));
        scene.dashChance = std::min(number(choreography.GetNamedNumber(L"dashChance")), 1.0f);
        scene.dashSpeed = number(choreography.GetNamedNumber(L"dashSpeed"));
        scene.retreatSpeed = number(choreography.GetNamedNumber(L"retreatSpeed"));
        scene.stare = number(choreography.GetNamedNumber(L"stareSeconds"));
        scene.react = number(choreography.GetNamedNumber(L"reactSeconds"));
        scene.settle = number(choreography.GetNamedNumber(L"settleSeconds"));
        scene.resume = number(choreography.GetNamedNumber(L"resumeSeconds"));
        if (scene.farDistance <= scene.nearDistance || scene.approachSpeed <= 0 ||
            scene.retreatSpeed <= 0 || scene.dashSpeed <= 0) return std::nullopt;
        return scene;
    } catch (const winrt::hresult_error&) {
        return std::nullopt;
    }
}

std::optional<Scene> LoadCrabScene() {
    const auto resource = FindResourceW(nullptr, MAKEINTRESOURCEW(ID_CRAB_SCENE), RT_RCDATA);
    if (!resource) return std::nullopt;
    const auto handle = LoadResource(nullptr, resource);
    const auto* bytes = handle ? static_cast<const char*>(LockResource(handle)) : nullptr;
    return bytes ? ParseScene(std::string_view(bytes, SizeofResource(nullptr, resource))) : std::nullopt;
}

SignalReader::SignalReader(std::filesystem::path directory) : directory_(std::move(directory)) {}

void SignalReader::LogLimit() {
    if (loggedLimit_) return;
    loggedLimit_ = true;
    OutputDebugStringW(L"MeltyCat: Encounters reader scan reached a directory or candidate limit.\n");
}

void SignalReader::LogInvalid(const std::wstring& name) {
    if (invalid_.size() < entryLimit && invalid_.insert(name).second) {
        OutputDebugStringW(L"MeltyCat: Encounters ignored an unreadable, invalid or expired signal.\n");
    }
}

std::vector<Snapshot> SignalReader::Read(WallClock::time_point now) {
    struct Candidate { std::wstring name; std::uint64_t modified; };
    std::vector<Candidate> candidates;
    if (directory_.empty()) return {};
    WIN32_FIND_DATAW item{};
    const HANDLE first = FindFirstFileExW((directory_ / L"*").c_str(), FindExInfoBasic, &item,
                                         FindExSearchNameMatch, nullptr, 0);
    if (first == INVALID_HANDLE_VALUE) return {};
    {
        const std::unique_ptr<void, decltype(&FindClose)> search(first, FindClose);
        std::size_t enumerated = 0;
        do {
            const std::wstring_view name(item.cFileName);
            if (name == L"." || name == L"..") continue;
            if (IsSnapshotName(name) && !(item.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) {
                candidates.push_back({std::wstring(name), FileTicks(item.ftLastWriteTime)});
            }
            if (++enumerated == entryLimit) {
                LogLimit();
                break;
            }
        } while (FindNextFileW(search.get(), &item));
    }
    std::sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) {
        return a.modified == b.modified ? a.name < b.name : a.modified > b.modified;
    });
    if (candidates.size() > candidateLimit) {
        candidates.resize(candidateLimit);
        LogLimit();
    }
    std::vector<Snapshot> result;
    for (const auto& candidate : candidates) {
        if (auto snapshot = ReadSnapshot(directory_, candidate.name, now)) result.push_back(std::move(*snapshot));
        else LogInvalid(candidate.name);
    }
    std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) { return a.name < b.name; });
    return result;
}

void Trigger::Update(const Scene& scene, const std::vector<Snapshot>& snapshots, Clock::time_point now) {
    const bool match = std::any_of(snapshots.begin(), snapshots.end(), [&](const auto& snapshot) {
        return std::find(scene.sources.begin(), scene.sources.end(), snapshot.source) != scene.sources.end() &&
               std::find(scene.states.begin(), scene.states.end(), snapshot.state) != scene.states.end();
    });
    if (match) missingSince_.reset();
    else if (present_) missingSince_ = now;
    present_ = match;
}

Presence Trigger::State(const Scene& scene, Clock::time_point now) const {
    if (present_) return Presence::Present;
    return missingSince_ && now - *missingSince_ < scene.linger ? Presence::Lingering : Presence::Absent;
}

void Runtime::SetEnabled(bool enabled) {
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    trigger_ = {};
    lastFrame_.reset();
    nextRead_.reset();
    reader_.reset();
    choreography_.reset();
    scene_ = enabled ? LoadCrabScene() : std::nullopt;
    if (scene_) {
        reader_.emplace(LocalSignals());
        choreography_.emplace();
    }
}

void Runtime::SetPaused(bool paused) {
    if (paused_ == paused) return;
    paused_ = paused;
    lastFrame_.reset();
    nextRead_.reset();
}

GuestFrame Runtime::Frame(Clock::time_point now, std::optional<float> room, bool reduceMotion,
                          CatResponse cat) {
    if (!scene_ || paused_) return {};
    if (!nextRead_ || now >= *nextRead_) {
        trigger_.Update(*scene_, reader_->Read(WallClock::now()), now);
        nextRead_ = now + readInterval;
    }
    const bool fits = room && *room >= scene_->nearDistance;
    const float elapsed = lastFrame_ && fits ? std::chrono::duration<float>(now - *lastFrame_).count() : 0;
    lastFrame_ = fits ? std::optional<Clock::time_point>(now) : std::nullopt;
    return choreography_->Advance(*scene_, trigger_.State(*scene_, now), room, reduceMotion,
                                  cat, std::min(elapsed, maxFrameSeconds));
}

} // namespace encounters
