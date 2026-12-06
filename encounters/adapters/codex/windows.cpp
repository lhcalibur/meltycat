#include <windows.h>
#include <roapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {
using winrt::Windows::Data::Json::JsonObject;
using winrt::Windows::Data::Json::JsonValueType;
using Path = std::filesystem::path;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr size_t maxEventBytes = 256 * 1024;
constexpr size_t maxSnapshotBytes = 4096;
constexpr ULONGLONG refreshInterval = 5 * 10'000'000ULL;

enum class Event { Start, Refresh, End };

std::optional<Event> GetEvent(std::wstring_view name) {
    if (name == L"UserPromptSubmit") return Event::Start;
    if (name == L"PreToolUse") return Event::Refresh;
    if (name == L"Stop" || name == L"Interrupt") return Event::End;
    return {};
}

std::string SignalId(const winrt::hstring& value) {
    std::string id;
    for (const unsigned char c : winrt::to_string(value)) {
        if ((c & 0xC0) == 0x80) continue;  // One replacement per non-ASCII character.
        const bool allowed = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                             (c >= '0' && c <= '9') || c == '_' || c == '-';
        id += allowed ? static_cast<char>(c) : '-';
        if (id.size() == 64) break;
    }
    return id;
}

std::optional<std::string> ReadEvent(Clock::time_point deadline) {
    HANDLE input = GetStdHandle(STD_INPUT_HANDLE);
    const DWORD type = GetFileType(input);
    if (type != FILE_TYPE_PIPE && type != FILE_TYPE_DISK) return {};

    std::string bytes;
    char buffer[4096];
    while (Clock::now() < deadline) {
        DWORD available = sizeof(buffer);
        if (type == FILE_TYPE_PIPE) {
            if (!PeekNamedPipe(input, nullptr, 0, nullptr, &available, nullptr)) {
                if (GetLastError() == ERROR_BROKEN_PIPE) return bytes;
                return {};
            }
            if (!available) {
                Sleep(1);
                continue;
            }
        }
        DWORD count = 0;
        if (!ReadFile(input, buffer, std::min(available, static_cast<DWORD>(sizeof(buffer))), &count, nullptr)) {
            if (GetLastError() == ERROR_BROKEN_PIPE) return bytes;
            return {};
        }
        if (!count) return bytes;
        if (bytes.size() + count > maxEventBytes) return {};
        bytes.append(buffer, count);
    }
    return {};
}

Path SignalRoot() {
#ifdef MELTYCAT_ADAPTER_TEST
    wchar_t testRoot[MAX_PATH];
    const DWORD size = GetEnvironmentVariableW(L"MELTYCAT_ADAPTER_TEST_ROOT", testRoot, MAX_PATH);
    if (size > 0 && size < MAX_PATH) return testRoot;
    return {};
#else
    PWSTR local = nullptr;
    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &local))) return {};
    const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> folder(local, CoTaskMemFree);
    return Path(folder.get()) / L"meltycat";
#endif
}

template <typename Operation>
bool Retry(Clock::time_point deadline, Operation operation) {
    while (Clock::now() < deadline) {
        if (operation()) return true;
        const DWORD error = GetLastError();
        if (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION &&
            error != ERROR_LOCK_VIOLATION) return false;
        Sleep(2);
    }
    return false;
}

bool EnsureDirectory(const Path& path) {
    if (CreateDirectoryW(path.c_str(), nullptr)) return true;
    if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
    const DWORD attrs = GetFileAttributesW(path.c_str());
    return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY);
}

ULONGLONG FileTicks(FILETIME time) {
    ULARGE_INTEGER value{};
    value.LowPart = time.dwLowDateTime;
    value.HighPart = time.dwHighDateTime;
    return value.QuadPart;
}

std::optional<ULONGLONG> ReadOwnedLastWrite(const Path& file, const std::string& instance, const std::string& turn) {
    HANDLE raw = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                             nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (raw == INVALID_HANDLE_VALUE) return {};
    winrt::handle input{raw};
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(input.get(), &info) ||
        (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)) ||
        info.nFileSizeHigh || info.nFileSizeLow > maxSnapshotBytes) return {};
    char buffer[maxSnapshotBytes];
    DWORD count = 0;
    if (!ReadFile(input.get(), buffer, info.nFileSizeLow, &count, nullptr) ||
        count != info.nFileSizeLow) return {};
    const auto json = JsonObject::Parse(winrt::to_hstring(std::string_view(buffer, count)));
    if (json.GetNamedString(L"protocol") != L"meltycat-signal" ||
        json.GetNamedNumber(L"protocolVersion") != 1 ||
        json.GetNamedString(L"source") != L"codex" ||
        json.GetNamedString(L"instance") != winrt::to_hstring(instance)) return {};
    if (json.HasKey(L"turn") ? turn.empty() || json.GetNamedString(L"turn") != winrt::to_hstring(turn)
                           : !turn.empty()) return {};
    const auto state = json.GetNamedString(L"state");
    if (state != L"waiting" && state != L"working") return {};
    return FileTicks(info.ftLastWriteTime);
}

std::string Encode(const std::string& instance, const std::string& turn, FILETIME utc) {
    SYSTEMTIME time{};
    if (!FileTimeToSystemTime(&utc, &time)) return {};
    char stamp[32]{};
    std::snprintf(stamp, sizeof(stamp), "%04d-%02d-%02dT%02d:%02d:%02d.%03dZ",
                  time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
    std::string json = "{\"protocol\":\"meltycat-signal\",\"protocolVersion\":1,\"source\":\"codex\",\"instance\":\"";
    json += instance;
    json += "\",\"state\":\"working\"";
    if (!turn.empty()) json += ",\"turn\":\"" + turn + '"';
    json += ",\"updatedAt\":\"";
    json += stamp;
    json += "\",\"ttlSeconds\":900}\n";
    return json;
}

void Publish(const Path& final, const std::string& json, Clock::time_point deadline) {
    if (json.empty() || Clock::now() >= deadline) return;
    GUID id{};
    if (FAILED(CoCreateGuid(&id))) return;
    wchar_t suffix[40]{};
    if (!StringFromGUID2(id, suffix, static_cast<int>(std::size(suffix)))) return;
    const auto temp = final.parent_path() / (L"." + final.filename().wstring() + L".tmp-" + suffix);
    HANDLE raw = CreateFileW(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (raw == INVALID_HANDLE_VALUE) return;
    winrt::handle output{raw};
    DWORD written = 0;
    const bool complete = WriteFile(output.get(), json.data(), static_cast<DWORD>(json.size()), &written, nullptr) &&
                          written == json.size();
    output.close();
    if (complete && Retry(deadline - 15ms, [&] {
        return MoveFileExW(temp.c_str(), final.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
    })) return;
    // Always attempt to remove our temp file, even if the final retry overshot its deadline.
    if (!DeleteFileW(temp.c_str())) Retry(deadline, [&] { return DeleteFileW(temp.c_str()); });
}

void Apply(const JsonObject& json, Clock::time_point deadline) {
    const auto event = GetEvent(json.GetNamedString(L"hook_event_name"));
    if (!event) return;
    const auto instance = SignalId(json.GetNamedString(L"session_id"));
    if (instance.empty()) return;
    std::string turn;
    if (json.HasKey(L"turn_id")) {
        const auto value = json.GetNamedValue(L"turn_id");
        if (value.ValueType() != JsonValueType::String) return;
        turn = SignalId(value.GetString());
        if (turn.empty()) return;
    }

    const auto root = SignalRoot();
    if (root.empty() || Clock::now() >= deadline) return;
    const auto locks = root / L"signal-locks";
    const auto signals = root / L"signals";
    if (*event == Event::Start && (!EnsureDirectory(root) || !EnsureDirectory(locks))) return;
    HANDLE raw = CreateFileW((locks / L"codex.lock").c_str(), GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                             *event == Event::Start ? OPEN_ALWAYS : OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (raw == INVALID_HANDLE_VALUE) return;
    winrt::handle lock{raw};
    OVERLAPPED region{};
    constexpr DWORD flags = LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY;
    if (!Retry(std::min(deadline, Clock::now() + 25ms), [&] {
        return LockFileEx(lock.get(), flags, 0, 1, 0, &region);
    })) return;

    const auto final = signals / ("codex." + instance + ".json");
    if (*event == Event::Start && !EnsureDirectory(signals)) return;
    if (*event != Event::Start) {
        // A delayed background refresh must not recreate a stopped turn or overwrite a newer one.
        const auto modified = ReadOwnedLastWrite(final, instance, turn);
        if (!modified) return;
        if (*event == Event::End) {
            Retry(deadline, [&] { return DeleteFileW(final.c_str()); });
            return;
        }
        FILETIME now{};
        GetSystemTimeAsFileTime(&now);
        const auto ticks = FileTicks(now);
        if (ticks >= *modified && ticks - *modified < refreshInterval) return;
    }
    FILETIME now{};
    GetSystemTimePreciseAsFileTime(&now);
    Publish(final, Encode(instance, turn, now), deadline);
}
}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (!argv) return 0;
    const bool isCodex = argc == 3 && std::wstring_view(argv[1]) == L"--source" &&
                         std::wstring_view(argv[2]) == L"codex";
    LocalFree(argv);
    if (!isCodex) return 0;

    // Functional tests run on shared runners where the stdin writer can be
    // descheduled before it feeds the child. Keep production hooks bounded.
#ifdef MELTYCAT_ADAPTER_TEST
    constexpr auto invocationBudget = 500ms;
    constexpr auto inputBudget = 250ms;
#else
    constexpr auto invocationBudget = 75ms;
    constexpr auto inputBudget = 30ms;
#endif
    const auto deadline = Clock::now() + invocationBudget;
    if (FAILED(RoInitialize(RO_INIT_MULTITHREADED))) return 0;
    try {
        const auto bytes = ReadEvent(std::min(deadline, Clock::now() + inputBudget));
        if (bytes && !bytes->empty()) {
            std::string_view input(*bytes);
            // Windows PowerShell can prefix redirected UTF-8 input with a byte-order mark.
            if (input.substr(0, 3) == "\xEF\xBB\xBF") input.remove_prefix(3);
            Apply(JsonObject::Parse(winrt::to_hstring(input)), deadline);
        }
    } catch (...) {
        // Hook failures must not affect the Codex turn.
    }
    RoUninitialize();
    return 0;
}
