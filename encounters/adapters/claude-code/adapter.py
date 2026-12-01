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
