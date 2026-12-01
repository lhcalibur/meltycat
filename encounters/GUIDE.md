# Connecting MeltyCat Encounters to Claude Code or Codex

This guide is written for an AI assistant. The person you are helping wants the crab in MeltyCat to come by while
they work with you. Follow the section for their system step by step, and talk to them in their language.

What it does: a small adapter runs on each of your hook events and writes one tiny file saying "a turn is in
progress" or "waiting for the user". MeltyCat reads that folder. Nothing leaves the computer.

## Rules

- **Ask first.** Before changing any settings file, show the person the exact change and wait for their OK.
- **Touch only what this guide names**: the adapter file, the hook entries you add, and the files the adapter
  creates itself. Keep every other hook and setting as it is.
- **Copy the adapter exactly.** It must print nothing, always exit successfully, read only the hook's own input,
  and write only the state. Never make it write prompt text, file paths, tool names or anything else from the
  session.
- **Nothing else.** No other software, no background service, no network access.
- **If a step fails, stop** and tell the person what happened. Don't work around it.

## macOS: Claude Code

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
EVENTS = {"UserPromptSubmit", "PreToolUse", "PostToolUse", "PermissionRequest", "Stop", "SessionEnd"}


def clean(value):
    return re.sub(r"[^A-Za-z0-9_-]", "-", value)[:64] if isinstance(value, str) and value else None


def read(path):
    try:
        with open(path, "rb") as f:
            snap = json.loads(f.read(4097))
        return snap if isinstance(snap, dict) else None
    except (OSError, ValueError):
        return None


def write(path, instance, state, turn):
    snap = {"protocol": "meltycat-signal", "protocolVersion": 1, "source": SOURCE, "instance": instance,
            "state": state, "updatedAt": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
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
            write(path, instance, "working", turn)
        elif name == "PermissionRequest":
            if ours:
                write(path, instance, "waiting", turn)
        elif name in ("PreToolUse", "PostToolUse"):
            if ours and (snap.get("state") == "waiting" or time.time() - os.path.getmtime(path) >= REFRESH_SECONDS):
                write(path, instance, "working", turn)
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
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
          }
        ]
      }
    ],
    "PostToolUse": [
      {
        "matcher": "*",
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
          }
        ]
      }
    ],
    "PermissionRequest": [
      {
        "matcher": "*",
        "hooks": [
          {
            "type": "command",
            "command": "/usr/bin/python3 -I -S \"$HOME/Library/Application Support/meltycat/adapters/claude-code.py\""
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

Check that the file is still valid JSON. Claude Code loads hooks when a session starts, so the change applies to
new sessions.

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

## Windows: Codex

Written with the Windows adapter.
