# Connecting MeltyCat Encounters to Claude Code or Codex

This guide is written for an AI assistant. The person you are helping wants the crab in MeltyCat to come by while
they work with you. Two setups are ready: Claude Code on macOS, and Codex on Windows. For Claude Code or Codex on
the other system, build one from the same tool's reference (see "Another system"). Talk to the person in their
language.

## Rules

- **Ask first.** Before changing any settings file, show the person the exact change and wait for their OK.
- **Touch only what this guide names**: the adapter file, the hook entries you add, and the files the adapter
  creates itself. Keep every other hook and setting as it is.
- **Keep the adapter's behaviour.** Copy a reference adapter exactly; one you build for another system must behave
  the same. It prints nothing, always exits successfully, reads only the hook's own input, and writes only the
  state. Never make it write prompt text, file paths, tool names or anything else from the session.
- **Nothing else.** No other software, no background service, no network access.
- **If a step fails, stop** and tell the person what happened. Don't work around it.

## How it works

While its Encounters switch is on, MeltyCat reads one folder:

- macOS: `~/Library/Application Support/meltycat/signals/`
- Windows: `%LOCALAPPDATA%\meltycat\signals\`

While the tool works on a request, its adapter keeps one file there for that session, named
`<source>.<session id>.json`, and removes it when it sees the request end. The crab comes while there is a valid,
unexpired signal from `claude-code` or `codex`. A file says only this:

```json
{"protocol": "meltycat-signal", "protocolVersion": 1, "source": "claude-code", "instance": "<session id>", "state": "working", "turn": "<request id>", "updatedAt": "2026-12-01T18:00:00Z", "ttlSeconds": 300}
```

Each reference adapter uses four hook events:

- **A request starts**: write the file, replacing whatever is there.
- **Before each tool use**: write it again, at most every 5 seconds, and only if the file has this request's id.
  This keeps a long request alive: MeltyCat ignores a file that hasn't been written for `ttlSeconds`.
- **The request ends**: delete the file, only if it has this request's id. The fourth hook handles
  `SessionEnd` on Claude Code, or `Interrupt` on Codex, with the same ownership check.
- Each write goes to a temporary file starting with `.` in the same folder, then is renamed over the final name.
  Every decision and write happens under an exclusive lock on `signal-locks/<source>.lock`, next to `signals/`.

Both references write `working` while a turn is active, including when approval is pending. Before each tool use,
a hook refreshes the signal in the background. Start and end hooks run synchronously to keep their order.
If no matching end event arrives, MeltyCat stops accepting the signal after its TTL, 5 minutes for Claude Code
and 15 minutes for Codex, plus the brief linger before the crab starts leaving. The full rules are in section 2 of
[the Encounters contract](https://github.com/viztopia/meltycat/blob/main/encounters/CONTRACT.md).

## Claude Code on macOS

### 1. Check

1. `xcode-select -p` prints a folder. If it fails, stop: the adapter needs the Python that comes with Apple's
   command line tools, and the person can install them with `xcode-select --install`.
2. `/usr/bin/python3 -c 'print(1)'` prints `1`.
3. MeltyCat is installed, and in its menu "Encounters…" opens a window with a switch.

### 2. Install the adapter

Create the folder `~/Library/Application Support/meltycat/adapters/` and write this file into it as
`claude-code.py`, exactly as shown:

```python
# MeltyCat Signal Adapter for Claude Code on macOS (encounters/CONTRACT.md section 2).
# Claude Code runs it on each hook event with the event as JSON on stdin. It writes or removes one snapshot,
# prints nothing, and always exits 0 within about 100 ms.
import fcntl
import json
import os
import re
import sys
import time

SOURCE = "claude-code"
TTL_SECONDS = 300
REFRESH_SECONDS = 5
LOCK_SECONDS = 0.03
BASE = os.path.expanduser("~/Library/Application Support/meltycat")
SIGNALS = os.path.join(BASE, "signals")
LOCKS = os.path.join(BASE, "signal-locks")
EVENTS = {"UserPromptSubmit", "PreToolUse", "Stop", "SessionEnd"}


def clean(value):
    return re.sub(r"[^A-Za-z0-9_-]", "-", value)[:64] if isinstance(value, str) and value else None


def read(path):
    try:
        with open(path, "rb") as f:
            snap = json.loads(f.read(4097))
        return snap if isinstance(snap, dict) else None
    except (OSError, ValueError):
        return None


def write(path, instance, turn):
    snap = {"protocol": "meltycat-signal", "protocolVersion": 1, "source": SOURCE, "instance": instance,
            "state": "working", "updatedAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
            "ttlSeconds": TTL_SECONDS}
    if turn:
        snap["turn"] = turn
    tmp = os.path.join(SIGNALS, f".{SOURCE}.{instance}.json.tmp-{os.urandom(4).hex()}")
    try:
        with open(tmp, "w") as f:
            json.dump(snap, f, separators=(",", ":"))
        os.replace(tmp, path)
    except OSError:
        try:
            os.unlink(tmp)
        except OSError:
            pass


def locked(lock):
    deadline = time.monotonic() + LOCK_SECONDS
    while True:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            return True
        except OSError:
            if time.monotonic() > deadline:
                return False
            time.sleep(0.005)


def main():
    event = json.loads(sys.stdin.read() or "null")
    if not isinstance(event, dict) or event.get("hook_event_name") not in EVENTS:
        return
    name = event["hook_event_name"]
    instance = clean(event.get("session_id"))
    turn = clean(event.get("prompt_id"))
    if not instance:
        return
    os.makedirs(SIGNALS, exist_ok=True)
    os.makedirs(LOCKS, exist_ok=True)
    path = os.path.join(SIGNALS, f"{SOURCE}.{instance}.json")
    with open(os.path.join(LOCKS, f"{SOURCE}.lock"), "a") as lock:
        if not locked(lock):
            return
        snap = read(path)
        # A snapshot belongs to this event only when their turns match, both absent included.
        ours = snap is not None and snap.get("turn") == turn
        if name == "UserPromptSubmit":
            write(path, instance, turn)
        elif name == "PreToolUse":
            if ours and time.time() - os.path.getmtime(path) >= REFRESH_SECONDS:
                write(path, instance, turn)
        elif ours:
            try:
                os.unlink(path)
            except OSError:
                pass


try:
    main()
except Exception:
    pass
```

### 3. Add the hooks

Claude Code reads user settings from `~/.claude/settings.json`. Back it up first if it exists, keeping any
previous backup. Then add these entries under `"hooks"`: for each event, append the entry to that event's list,
keeping the entries already there. If the file doesn't exist, create it with exactly this content.

```json
{
  "hooks": {
    "UserPromptSubmit": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
          }
        ]
      }
    ],
    "PreToolUse": [
      {
        "matcher": "*",
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\"",
            "async": true
          }
        ]
      }
    ],
    "Stop": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
          }
        ]
      }
    ],
    "SessionEnd": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
          }
        ]
      }
    ]
  }
}
```

Only the start and end of each request and of each session wait for the adapter. Before each tool use it runs in
the background, so tools never wait for it. Check that the file is still valid JSON. Claude Code loads hooks when
a session starts, so the change applies to new sessions.

### 4. Test

1. Run the adapter by hand:

   ```sh
   A="$HOME/Library/Application Support/meltycat/adapters/claude-code.py"
   S="$HOME/Library/Application Support/meltycat/signals"
   echo '{"hook_event_name":"UserPromptSubmit","session_id":"meltycat-selftest","prompt_id":"t1"}' | /usr/bin/python3 -I -S "$A"
   ls "$S"
   echo '{"hook_event_name":"Stop","session_id":"meltycat-selftest","prompt_id":"t1"}' | /usr/bin/python3 -I -S "$A"
   ls "$S"
   ```

   The first `ls` shows `claude-code.meltycat-selftest.json`; the second shows it gone. Both commands print
   nothing else.
2. Ask the person to open MeltyCat's "Encounters…" window, turn the switch on, start a new Claude Code session
   and send it any request. The window's second line then reads "Last signal from Claude Code: just now", and the
   crab comes while you work.

### 5. Remove

1. In `~/.claude/settings.json`, remove only the hook entries whose command contains
   `meltycat/adapters/claude-code.py`. Drop an event's list if that leaves it empty, and `"hooks"` if that leaves
   it empty.
2. Delete `~/Library/Application Support/meltycat/adapters/claude-code.py`, every
   `~/Library/Application Support/meltycat/signals/claude-code.*.json`, and
   `~/Library/Application Support/meltycat/signal-locks/claude-code.lock`. Remove those three folders only if they
   are then empty.

## Codex on Windows

### 1. Check

1. MeltyCat is installed, and its menu item **Encounters…** opens a window with a switch.
2. The person is using a local chat in the Codex desktop app. Codex must support command hooks, background hooks and the Interrupt event.
3. Look for the adapter executable and hook template in the extracted Windows download. If they are missing, use the source build in the next step.

### 2. Install the adapter

Keep the Windows download in a fixed, writable folder. Use its `meltycat-signal.exe`. From a source checkout, run `build.cmd` with the installed MSVC C++ Build Tools and Windows SDK. Use `build\meltycat-signal.exe` and keep it at a fixed path. If you are working from this guide, the following is the exact Windows source used by that build:

```cpp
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
```

### 3. Add the hooks

Choose one scope with the person. For all local chats use `$CODEX_HOME\hooks.json`, or `%USERPROFILE%\.codex\hooks.json` when `CODEX_HOME` is unset. For a single trusted project use `.codex\hooks.json` in that project. Show the exact settings change before applying it. If the file exists, back it up without replacing a previous backup. Under `"hooks"`, append the new entry to each event's list and keep the existing entries.

Use the following template. Replace every `C:/MeltyCat/meltycat-signal.exe` with the actual absolute path. Keep the single quotes and the PowerShell call operator `&`. Forward slashes work with paths containing spaces. Double an apostrophe inside the path. Keep the required `--source codex` arguments after the path. When upgrading from v0.3.1, replace the existing MeltyCat hook entries in that scope instead of appending duplicates. The new Windows ZIP contains the renamed helper, so extracting it over the old folder does not switch existing hooks to it. Once the updated hooks pass the test below, the old `meltycat-codex-adapter.exe` can be removed if no other scope uses it.

```json
{
  "hooks": {
    "UserPromptSubmit": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "& 'C:/MeltyCat/meltycat-signal.exe' --source codex",
            "timeout": 1
          }
        ]
      }
    ],
    "PreToolUse": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "& 'C:/MeltyCat/meltycat-signal.exe' --source codex",
            "async": true,
            "timeout": 1
          }
        ]
      }
    ],
    "Stop": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "& 'C:/MeltyCat/meltycat-signal.exe' --source codex",
            "timeout": 1
          }
        ]
      }
    ],
    "Interrupt": [
      {
        "hooks": [
          {
            "type": "command",
            "command": "& 'C:/MeltyCat/meltycat-signal.exe' --source codex",
            "timeout": 1
          }
        ]
      }
    ]
  }
}
```

Open a new local Codex chat. Review and trust the adapter's hook definitions in Codex when prompted. The tool-use hook runs in the background. Starting, finishing and interrupting a turn wait for their respective hook.

### 4. Test

1. In PowerShell, set `$adapter` to the full executable path. Run the following with the approved path:
   ```powershell
   $instance = 'meltycat-selftest-' + [guid]::NewGuid().ToString('N')
   $signal = Join-Path $env:LOCALAPPDATA "meltycat\signals\codex.$instance.json"
   $event = @{ hook_event_name = 'UserPromptSubmit'; session_id = $instance; turn_id = 't1' }
   try {
       $event | ConvertTo-Json -Compress | & $adapter --source codex | Out-Null
       if (-not (Test-Path -LiteralPath $signal)) { throw 'The adapter did not write its test signal.' }
   } finally {
       $event.hook_event_name = 'Stop'
       $event | ConvertTo-Json -Compress | & $adapter --source codex | Out-Null
   }
   if (Test-Path -LiteralPath $signal) { throw 'The adapter did not remove its test signal.' }
   ```

2. Open **Encounters…** in MeltyCat and turn it on. In the new local Codex chat, start a harmless task long enough for MeltyCat to read the signal. Check for **Last signal from Codex** and watch for the crab on a window with room for it. A very short turn can finish between reads. Then stop a running turn and check that the crab leaves.

### 5. Remove

1. Remove only entries that point at this adapter in the user's chosen `hooks.json`. Close the local sessions that loaded those entries.
2. When the adapter is no longer configured in any scope, remove its executable. Delete its `codex.*.json` and `.codex.*.json.tmp-*` files from `%LOCALAPPDATA%\meltycat\signals` and its `codex.lock` from the sibling `signal-locks` folder. Keep the folders and all other adapters' files.

## Another system

There is no ready setup for Claude Code on Windows or Codex on macOS. You can build one:

1. Start from the same tool's reference adapter and hooks above.
2. Port the system calls and build for the target OS. Keep the source name, hook event names and turn ownership
   of the chosen tool. Use the target signal directory and lock primitive, `flock` on macOS or `LockFileEx`
   on the first byte of the source lock file on Windows. Use an atomic replacement on the same filesystem.
   On Windows, retry a sharing error briefly and leave the old snapshot in place if replacement fails.
3. Keep everything in "Rules" and the events and timing in "How it works".
4. Install, test and remove it the way the reference does.
5. Tell the person this setup was built here and isn't one MeltyCat has tested.

The crab comes only for Claude Code and Codex. For any other AI tool, tell the person this isn't available.
