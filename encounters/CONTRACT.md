# Encounters contract (v0.3)

This folder is the one definition of Encounters that the macOS build (`macos/`) and the Windows build (`src/`) share.
The two builds share no code, so anything both must agree on lives here: the signal protocol, the Scene format, what
a Scene may ask of the cat, and the scenarios both builds are tested against. Platform code follows these files.
Changing them takes a PR that both sides review. A platform PR never edits them on the side.

| File | What it is |
| --- | --- |
| `CONTRACT.md` | This file: signals, Scene format, attention and hunt requests, the v0.3 choreography, open items |
| `crab.scene.json` | The Crab Scene fixture both builds load from the first integration on |
| `replays/*.json` | Signal sequences with the expected reader result, for unit tests and for replaying by hand |
| `ACCEPTANCE.md` | Behaviour scenarios both builds must pass, by gate |

Status: Step 0 draft. Values marked *provisional* are starting points that Step 1 measurements may change; they are
listed again under [Open items](#8-open-items).

## 1. Terms

- **Encounters**: the feature as a whole. The menu toggle is "Enable Encounters", off by default.
- **Encounter**: one complete play that can be shared and installed. v0.3 ships exactly one, built in.
- **Scene**: the pure data MeltyCat reads: Trigger + Assets + Choreography + Metadata.
- **Signal Adapter**: a separate program, run by another tool (Claude Code, Codex), that writes signal snapshots.
  MeltyCat never runs it.
- **Signal**: an external fact, here "a local work session is in progress". **Signal Protocol**: section 2.
- **Guest**: the visitor a Scene puts beside the cat. v0.3 has one, the crab.
- **Cat units**: the coordinate space of the cat's 224 × 190 box, the same units skins use. Each build scales them
  with the cat.

## 2. Signals

### 2.1 Directory

| Platform | Signal directory |
| --- | --- |
| macOS | `~/Library/Application Support/meltycat/signals/` |
| Windows | `%LOCALAPPDATA%\meltycat\signals\` |

Signals describe this machine only, so Windows uses Local, not Roaming, AppData. Adapters create the directory if it
is missing. MeltyCat only lists and reads it: it never creates, edits or deletes files there.

Adapters keep their locks (2.4) in a sibling directory, `signal-locks/` next to `signals/`, which MeltyCat never
reads.

### 2.2 File names

One file per adapter instance: `<source>.<instance>.json`.

- `source`: `[a-z0-9-]{1,32}`. Registered values: `claude-code`, `codex`.
- `instance`: `[A-Za-z0-9_-]{1,64}`, normally the tool's session id. An adapter maps other characters to `-` and
  truncates to 64.
- Any other name, including every temporary file, is ignored. Temporary names start with `.`.

### 2.3 Snapshot

A UTF-8 JSON object of at most 4096 bytes:

```json
{
  "protocol": "meltycat-signal",
  "protocolVersion": 1,
  "source": "claude-code",
  "instance": "0b6f2c1e-5c1d-4bfa-9d0e-2f1a7c3e9b10",
  "state": "working",
  "turn": "1732835400123",
  "updatedAt": "2026-11-28T23:10:00Z",
  "ttlSeconds": 900
}
```

| Field | Required | Value |
| --- | --- | --- |
| `protocol` | yes | `"meltycat-signal"` |
| `protocolVersion` | yes | `1`. Readers ignore files with a different version |
| `source`, `instance` | yes | Must equal the two parts of the file name |
| `state` | yes | `"working"`: a turn is in progress. `"waiting"`: the turn is blocked on the user, e.g. an approval. Both count as present in v0.3 |
| `turn` | no | Opaque id of the current turn, 1–64 characters from the `instance` set. Adapters use it to avoid removing a newer turn's file (2.4). Readers ignore it |
| `updatedAt` | yes | UTC time of the last write, RFC 3339 with `Z`, whole or fractional seconds |
| `ttlSeconds` | yes | Integer 10–86400. After `updatedAt + ttlSeconds` the snapshot is expired. *Provisional* default 900 |

Unknown fields are ignored. A snapshot describes the current turn; it carries no prompt text, file paths, tool
names or anything else from the session.

### 2.4 Writing (adapters)

- **Atomic replace.** Write the whole snapshot to a unique temporary file in the same directory
  (`.<source>.<instance>.json.tmp-<random>`), then rename it over the final name: `rename(2)` on macOS,
  `MoveFileExW(..., MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` on Windows. Delete with `unlink(2)` or
  `DeleteFileW`. On Windows a rename over a file that a reader has open may fail (error 5); a delete may fail
  (error 32) if something opened the file without sharing delete. Retry briefly within the time budget below.
  If it still fails, delete the temporary file and give up: the previous complete snapshot stays, and its TTL
  cleans it up.
- **Ownership under a lock.** Hook processes for the same instance can overlap, so every decision is made and
  carried out while holding an exclusive lock on `signal-locks/<source>.lock`, one permanent file per source
  (`flock(2)` on macOS, `LockFileEx` on Windows), taken with short retries inside the time budget. Without the
  lock, the adapter does nothing. Under the lock:
  - **Start of a turn**: write `working` with this `turn`, replacing whatever is there.
  - **Refresh, `waiting`, resume**: only when the current file exists and has this `turn`; otherwise do nothing.
    Refresh on activity events at most once every 5 seconds. Write `waiting` only for waits the adapter has
    observed in Step 1, and `working` again when the turn resumes.
  - **End of a turn, cancel, session end**: delete the file only when it has this `turn`.
  - **Events without a turn id** may only start a snapshot without `turn`, or refresh or remove one without
    `turn`. They never remove a snapshot that has a `turn`; that is left to its TTL.
  - Never touch another instance's or source's files.
- **Never get in the way.** Return within about 100 ms, exit successfully whatever happens, and print nothing to
  stdout or stderr: some hosts read hook output as instructions or show it to the user. Use only the hook's own
  input; don't read transcripts, logs or the screen.
- **TTL is cleanup, not liveness.** A crashed tool leaves its file until it expires. An adapter must not try to
  prove the session is alive.
- Installing and removing an adapter each come with a short written guide. Removing an adapter deletes only the
  files it owns, its lock file included.

### 2.5 Reading (MeltyCat)

- While Encounters is enabled, list the directory at most once every 2 seconds (*provisional*), using the app's
  existing timers. While it is disabled, read nothing.
- **Bounded pass.** Enumerate at most 256 directory entries. Of the names that match 2.2, read the 64 with the
  newest modification time (ties by name), so among the entries enumerated old leftovers never hide a fresh
  session. Skip files over 4096
  bytes without reading them. Read at most 4096 bytes, close the file, then parse. On Windows open it with
  `FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE`. Hitting a limit is logged once and the pass goes on
  with what it has.
- A snapshot is **valid** when its name matches 2.2, it parses as a JSON object, every required field is present
  with the right type and range, `source` and `instance` equal the file name, `state` is known, and
  `now ≤ updatedAt + ttlSeconds`. An `updatedAt` more than 60 seconds in the future is invalid.
- Invalid and expired files are ignored, never deleted, and each one is logged at most once.
- The reader's only output is the set of valid snapshots. The Scene trigger (3.2) turns it into the guest's
  presence; the number of sessions only matters between zero and non-zero.
- Nothing about signals is persisted. After a restart the reader builds its state from the directory.

### 2.6 Replays

Each file in `replays/` is a timed sequence of directory changes with the expected result:

```json
{
  "format": "meltycat-signal-replay",
  "formatVersion": 1,
  "name": "single-turn",
  "description": "One Claude Code turn starts, refreshes, and ends.",
  "start": "2026-11-28T23:00:00Z",
  "lingerSeconds": 4,
  "steps": [
    { "at": 0, "write": "claude-code.s1.json", "snapshot": { "...": "..." } },
    { "at": 0, "expect": { "valid": ["claude-code.s1.json"], "guest": "present" } },
    { "at": 30, "remove": "claude-code.s1.json" },
    { "at": 31, "expect": { "valid": [], "guest": "lingering" } },
    { "at": 35, "expect": { "valid": [], "guest": "absent" } }
  ]
}
```

- `at` is seconds after `start`; the reader's clock reads `start + at`. Steps run in order.
- `write` creates or atomically replaces a file and sets its modification time to `start + at`. Its body is
  `snapshot` (a JSON value, written compactly) or `text` (written verbatim, for malformed files). `remove`
  deletes a file. `restartReader: true` discards all reader and trigger state, as after an app restart.
- The runner makes one reader pass after every step, at that step's time, with nothing in between.
- `expect.valid` is the sorted list of valid file names. `expect.guest` is `"absent"`, `"present"` or `"lingering"`
  (3.2), using the replay's `lingerSeconds`.
- To replay by hand, copy each `snapshot` into the signal directory at its `at` time with `updatedAt` shifted to
  the real clock, and watch the guest.

## 3. Scene format v1

### 3.1 Fields

`crab.scene.json` is the reference. Unknown fields are ignored. v0.3 loads only the built-in Scene; users cannot
import Scenes yet.

| Field | Value |
| --- | --- |
| `format` | `"meltycat-scene"` |
| `formatVersion` | `1` |
| `name` | Display name, at most 40 characters |
| `version` | Scene version string |
| `trigger` | When the guest is present (3.2) |
| `guest.look` | A built-in look. v0.3 has `"crab"`, an original crab drawn natively on each platform |
| `choreography` | What the guest does (section 5) |

### 3.2 Trigger

```json
"trigger": { "signal": { "sources": ["claude-code", "codex"], "states": ["working", "waiting"] }, "lingerSeconds": 4 }
```

A valid snapshot **matches** when its `source` and `state` are listed. The guest is:

- `present` while at least one snapshot matches;
- `lingering` from the first reader pass that finds no match, for `lingerSeconds`. A match during lingering makes
  it `present` again without restarting the choreography; this covers the gap between two turns;
- `absent` otherwise. Going from `absent` to `present` starts the choreography; going from `lingering` to `absent`
  ends it (5.4).

## 4. Attention and hunt requests

This is the only way a Scene acts on the cat. The names are the contract's; each build may name its code as it likes.

### 4.1 Requests (choreography → cat)

- `attend(level)` with level 1 or 2: look at the guest's current position and present that hunt level towards it.
  The guest's position is updated every frame.
- `release()`: drop all guest requests.

### 4.2 Who has the cat's attention

Highest first:

1. **Petting.** Unchanged from today.
2. **The player's hunt**: the real-input hunt stage is level 1 or above.
3. **Following the player**: after the player's hunt has taken the cat from the guest, the cat keeps watching the
   cursor, at any speed, until the mouse has been still for `returnStillSeconds` (*provisional* 1.5).
4. **The guest**, while it has an `attend` request.
5. Default behaviour, as today.

Ordinary mouse movement never takes the cat from the guest; only the existing level-1 shake gesture does.

### 4.3 Invariants

- The real-input hunt stage, its timers and its thresholds are computed from real input only. A guest request
  never sets, raises, sustains or resets them, and gesture detection while the cat watches the guest starts from
  the real stage. The level the cat *presents* comes from whoever has attention.
- Petting hit-testing, sleep, skins and rendering stay as they are. `Pose` stays internal: it is not part of this
  contract.
- While a guest is present the cat doesn't fall asleep; a guest arriving wakes a sleeping cat. This overrides what
  is shown only: the real idle history keeps running, so once the guest is gone the cat sleeps or stays awake as
  real input says.
- With Encounters disabled, or with no guest, the cat behaves exactly as in v0.2.1.

### 4.4 Observable results (cat → choreography)

Sampled every frame:

- `attentionOnGuest`: the guest has the cat's attention (rule 4 above won).
- `bracedAtGuest`: `attentionOnGuest`, the request is level 2, and the level-2 brace is fully shown.

The choreography reacts to these, never to the global hunt level.

## 5. Choreography `approach-retreat`

The only `choreography.kind` in v0.3. A fixed loop, tuned by these fields (distances in cat units, speeds in cat
units per second, times in seconds):

| Field | Fixture | Meaning |
| --- | --- | --- |
| `farDistance` | 96 | Where the guest waits |
| `nearDistance` | 16 | How close the guest comes |
| `waitSeconds` | [6, 14] | Wait at the far point, drawn uniformly each time the guest gets back there |
| `approachSpeed` | 12 | Speed towards the cat |
| `retreatSpeed` | 20 | Speed back to the far point |
| `reactSeconds` | 0.8 | How long the guest holds once `bracedAtGuest` turns true, before retreating |
| `settleSeconds` | 1.5 | Pause at the far point before the next wait starts |
| `resumeSeconds` | 1.0 | After attention comes back to the guest, how long before the guest moves again |

### 5.1 Geometry

The guest stands on the cat's perch line, the top edge of the window (cat-local `y = 72`, the corner the cat lies
on), to the left of the cat. Its distance is the horizontal gap from the guest's right edge to the left edge of the
cat's box (cat-local `x = 0`). The crab's footprint is 30 × 18 cat units (*provisional*). Each build extends its
overlay to the left far enough to draw it; it reuses the cat's window and frame loop. The guest never stands past
the left edge of the window it is on: when the window is narrower than `farDistance`, the far point moves in. If
even `nearDistance` doesn't fit, the guest is hidden and the choreography paused until a perch fits.

### 5.2 Loop

Movement advances with elapsed time, so the rhythm is the same at any frame rate.

1. **Enter**: the guest walks in from the left to the far point and sends `attend(1)`.
2. **Wait** at the far point for the drawn time.
3. **Approach** at `approachSpeed` until the distance is `nearDistance`.
4. **Near**: send `attend(2)`. When `bracedAtGuest` has been true for `reactSeconds`, go on. There is no timeout:
   the guest retreats only after seeing the cat brace at it. With attention on the guest, `attend(2)` always ends
   in the brace (ACCEPTANCE.md, scenario 2); without it, 5.3 applies.
5. **Retreat** to the far point at `retreatSpeed`; send `attend(1)` as it starts.
6. **Settle** for `settleSeconds`, then go to 2.

### 5.3 Interruptions

- **Attention taken** (`attentionOnGuest` turns false): an approaching guest stops where it is; a guest that is
  near withdraws its level-2 request (keeps `attend(1)`) and stops its reaction timers; waiting, retreating and
  settling continue. When attention returns, wait `resumeSeconds`, then carry on from the current position: at the
  far point, wait; between, approach; at the near point, back to step 4.
- **Perch change**: the guest is placed on the new perch at the same distance, clamped as in 5.1, and the
  choreography continues.
- **No perch** (the cat is hidden, for example by a full-screen window): the guest is hidden too and the
  choreography paused.
- **Screen sleep or session lock**: pause. On wake, read the signals first. Timers count only active time, so
  missed loops are never replayed.
- **Reduce motion** (system setting): the guest appears at the far point without walking, the cat gets `attend(1)`,
  and there is no approach or retreat. Leaving is immediate.

### 5.4 Ending

When the trigger becomes `absent`, or Encounters is disabled: cancel whatever step is running, `release()`, and
the guest walks out to the left (or vanishes, under reduce motion or when Encounters is disabled). The cat picks up
its life from real input. A match while the guest is leaving starts a new entrance.

## 6. Settings

| | macOS | Windows |
| --- | --- | --- |
| Enable Encounters | `UserDefaults` key `encounters`, Bool, default `false` | `meltycat-encounters.txt` next to the exe, `on` / `off`, missing means `off` |

## 7. Out of scope for v0.3

Paw reach, user Scene import or editing, one-shot events, a general timeline or state-machine language, scripts or
third-party code in MeltyCat, automatic installers, skeletal animation, extra resident services or listening ports.
A Scene never changes real-input state.

## 8. Open items

To be settled by measurement, mostly in Step 1, and written back here:

- **Turn boundaries per tool** (Track A): which hook events start a turn, refresh it, mark a wait, and end it, for
  Claude Code on the Mac and for local Codex threads in the ChatGPT App on Windows. Whether a turn id is exposed;
  how cancel, a force quit, subagents, and two sessions at once look.

  *Claude Code 2.1.332, measured 2026-11-28.* Every hook input carries `session_id`. `UserPromptSubmit`,
  `PreToolUse`, `PostToolUse`, `PermissionRequest`, `Stop` and `SessionEnd` also carry `prompt_id`, one per
  turn, which serves as `turn`. Proposed mapping:

  | Event | Adapter writes |
  | --- | --- |
  | `UserPromptSubmit` | `working`, `turn` = `prompt_id` |
  | `PreToolUse`, `PostToolUse` | refresh (`working`) |
  | `PermissionRequest` | `waiting` |
  | `Stop` | delete if `turn` matches. Fires at the end of every turn, also while the session stays open |
  | `SessionEnd` | delete. Also fires when a `-p` run is interrupted with SIGINT, which sends no `Stop` |

  SIGKILL sends nothing, so the file stays until its TTL. No event arrives while the model thinks without using
  tools, or while an approval prompt is open, so `ttlSeconds` has to cover those gaps. Still to measure in an
  interactive session: Esc cancelling a turn, approving and resuming, and subagents.

  *Codex, local threads in the ChatGPT App on Windows, measured 2026-11-28.* `SessionStart` (`startup`) carries
  only `session_id`. `UserPromptSubmit`, `PreToolUse`, `PostToolUse` and `Stop` carry `session_id` and
  `turn_id`, both lowercase UUIDs; `turn_id` serves as `turn`. `Stop` fires when a turn ends with the chat still
  open, with the same ids as its start, and no `SessionEnd` came with it. One `SessionEnd` carrying only
  `session_id` arrived about 60 seconds after a `Stop`; what triggered it is not known yet. Two overlapping
  chats kept separate ids. Still to measure: approval requests and resuming, interrupting, force quit, and
  reopening a chat.
- **`ttlSeconds` default**: from the longest silent gaps seen during long thinking and long approval waits, and how
  long a force-quit file may linger.
- **`waiting`**: which waits each adapter can really tell apart. v0.3 treats `waiting` like `working`.
- **Reader interval** (2 s), **`returnStillSeconds`** (1.5 s), **`lingerSeconds`** (4 s), **crab footprint**
  (30 × 18) and the **choreography fixture values**: tuned on both target machines in Step 2.
- **Overlay growth**: how far left each build can extend its window, and behaviour near screen edges and on
  narrow windows.
- **Performance budget**: CPU, memory, wake-ups and entrance latency, old build vs Encounters off vs idle vs guest
  far vs guest moving (ACCEPTANCE.md, Gate 4).
