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
`<source>.<session id>.json`, and removes it when the request ends. The crab comes while such a file exists with
the source `claude-code` or `codex`. A file says only this:

```json
{"protocol": "meltycat-signal", "protocolVersion": 1, "source": "claude-code", "instance": "<session id>", "state": "working", "turn": "<request id>", "updatedAt": "2026-12-01T18:00:00Z", "ttlSeconds": 300}
```

A reference adapter runs on four hook events:

- **A request starts**: write the file, replacing whatever is there.
- **Before each tool use**: write it again, at most every 5 seconds, and only if the file has this request's id.
  This keeps a long request alive: MeltyCat ignores a file that hasn't been written for `ttlSeconds`.
- **The request ends, or the session ends**: delete the file, only if it has this request's id.
- Each write goes to a temporary file starting with `.` in the same folder, then is renamed over the final name.
  Every decision and write happens under an exclusive lock on `signal-locks/<source>.lock`, next to `signals/`.

The start and end hooks are quick, so the tool may wait for them. The hook before each tool use runs in the
background where the tool allows it, so tools never wait. The full rules are in section 2 of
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

Claude Code reads user settings from `~/.claude/settings.json`. Copy it to `~/.claude/settings.json.bak-meltycat`
first if it exists. Then add these entries under `"hooks"`: for each event, append the entry to that event's list,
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

Written with the Windows adapter.

## Another system

There is no ready setup for Claude Code on Windows or Codex on macOS. You can build one:

1. Start from the same tool's reference adapter and hooks above.
2. Change the folders to the other system's ("How it works"), and the lock to that system's own: `fcntl.flock` on
   macOS, `msvcrt.locking` or `LockFileEx` on Windows. On Windows a rename over a file MeltyCat has open can fail
   for a moment: retry briefly, then give up quietly.
3. Keep everything in "Rules" and the events and timing in "How it works".
4. Install, test and remove it the way the reference does.
5. Tell the person this setup was built here and isn't one MeltyCat has tested.

The crab comes only for Claude Code and Codex. For any other AI tool, tell the person this isn't available.
