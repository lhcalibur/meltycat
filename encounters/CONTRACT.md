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

Status: Gate 0 passed at `a897b78`. The cat's requests (section 4) and the choreography (section 5) were reworked
after play-testing on macOS on 2026-11-29. Values marked *provisional* may still change with measurements; they are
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

## 4. What a guest may ask of the cat

This is the only way a Scene acts on the cat. Every request changes only what the cat *shows*; none of them touches
real-input state. The names are the contract's; each build may name its code as it likes.

### 4.1 Requests (choreography → cat)

At most one at a time; a new request replaces the last.

- `doze`: look asleep, whatever ordinary input does. The nap shows every paw (no paw tucks), however often the cat
  dozes off again.
- `peek`: while dozing, open the eyes partway (to 0.6) without lifting the head, moving the body or the tail, and
  without ear twitches or dreams. The eyes open over 0.25 s and close over 0.7 s.
- `attend(level)`, level 0, 1 or 2: awake, looking at the guest's current position, presenting that hunt level
  towards it (0 means just watching). The guest's position is updated every frame. A guest's level 2 brace is
  fully shown 0.19 s after it is asked for; a brace the player builds keeps its own timing.
- `release()`: no request; the cat lives its own life from real input.

### 4.2 Who has the cat

Highest first:

1. **Petting.** Unchanged from today.
2. **The player's hunt**: the real-input hunt stage is level 1 or above.
3. **Following the player**: after the player's hunt has taken the cat from a guest's request, the cat keeps
   watching the cursor, at any speed, until the mouse has been still for `returnStillSeconds` (1.5) and the cat has
   eased out of its hunt, so a brace never drops straight into a `doze`.
4. **The guest's request.**
5. Default behaviour, as today.

Ordinary mouse movement never takes the cat from a guest's request, a `doze` included; only the existing level-1
shake gesture or petting does. When petting ends the request applies again at once.

### 4.3 Invariants

- The real-input hunt stage, its timers and its thresholds are computed from real input only. A request never sets,
  raises, sustains or resets them, and gesture detection while a request applies starts from the real stage.
- The real idle history keeps running under every request. While a `doze` applies it doesn't restart the nap.
  Whenever a request puts the cat to sleep, or stops keeping it awake, the nap starts afresh at that moment, so the
  tail settles from its full swing instead of stopping at once.
- Petting hit-testing, skins and rendering stay as they are. `Pose` stays internal: it is not part of this
  contract.
- With Encounters disabled, or with no guest, the cat behaves exactly as in v0.2.1.

### 4.4 Observable results (cat → choreography)

Sampled every frame:

- `catLooking`: the cat's eyes are open for any reason: awake, waking, falling asleep, or peeking. They count as
  shut only once they are within 5 % of fully shut, so a closing peek ends near the end of its 0.7 s.
- `attentionOnGuest`: an `attend` request has the cat (rule 4 won).
- `bracedAtGuest`: `attentionOnGuest`, the request is level 2, and the level-2 brace is fully shown.

The choreography reacts to these, never to the global hunt level.

## 5. Choreography `sneak`

The only `choreography.kind` in v0.3, a game of grandmother's footsteps: the cat dozes, the guest creeps closer
only while the cat's eyes are shut, the cat peeks now and then, and once the guest is right beside it the cat stares,
springs up, and the guest bolts home. All fields are required. Distances are cat units, speeds cat units per second,
times seconds; a pair is a range drawn uniformly each time it is used.

| Field | Fixture | Meaning |
| --- | --- | --- |
| `farDistance` | 180 | Home: where the guest appears, waits, and runs back to |
| `nearDistance` | -11 | How close it creeps. At least −30: it may come into the empty left part of the cat's box |
| `waitSeconds` | [0.2, 0.8] | Extra wait at home before creeping, once the cat is asleep |
| `approachSpeed` | 12 | A careful step |
| `stepSeconds` | [0.5, 1.2] | How long a careful step lasts |
| `pauseSeconds` | [0.3, 1.0] | The hesitation after each step or dash |
| `dashChance` | 0.25 | Chance that a step is a bold dash instead |
| `dashSpeed` | 36 | A dash |
| `dashSeconds` | [0.4, 0.8] | How long a dash lasts |
| `peekEverySeconds` | [3, 8] | Time between peeks, counted only while the guest is at ease |
| `peekSeconds` | [2, 10] | How long a peek lasts |
| `stareSeconds` | 1.2 | Beside the cat, how long it stares at level 1 before springing up |
| `reactSeconds` | 0.1 | How long the guest freezes once the brace is shown, before it bolts |
| `retreatSpeed` | 165 | Full speed on the run home |
| `settleSeconds` | 4.5 | How long the braced cat watches the guest at home |
| `resumeSeconds` | 2.0 | How long the cat's eyes must stay shut, or its attention back, before the guest acts |

Fixed for every Scene in v0.3: walking in or out goes at `2 × approachSpeed`; a new guest holds still 1 s after it
appears; the run home reaches full speed within 0.12 s and brakes evenly over its last 40 units, never slower than
3, to stop right at home; after the watch at home the cat spends 0.8 s at level 1 and 1 s at level 0 before it
dozes.

### 5.1 Geometry

The guest stands on the cat's perch line, the top edge of the window (cat-local `y = 72`, the corner the cat lies
on), to the left of the cat. Its distance is the horizontal gap from the guest's right edge to the left edge of the
cat's box (cat-local `x = 0`). The crab's footprint is 30 × 18 cat units. Each build extends its overlay to the left
far enough to draw it; it reuses the cat's window and frame loop. The guest never stands past the left edge of the
window it is on, or of the screen's work area: when there is less room than `farDistance`, home moves in. If even
`nearDistance` doesn't fit, the guest is hidden and the choreography paused until a perch fits. Home is placed only
once the perch is known.

### 5.2 At ease

The guest is **at ease** when `catLooking` has been false for `resumeSeconds`, and for at least 1 s after it first
appears. Only an at-ease guest creeps, dashes, counts down to a peek or to the end of its wait, and blinks (5.6).
`attentionLeft` is the same idea for the cat's attention: it restarts at `resumeSeconds` whenever
`attentionOnGuest` turns false.

### 5.3 Loop

Movement advances with elapsed time, so the rhythm is the same at any frame rate.

| Phase | Asks | What happens |
| --- | --- | --- |
| **Enter** | `doze` | The guest appears at home (5.1); one called back while leaving walks back home at `2 × approachSpeed` while at ease |
| **Wait** | `doze` | Once at ease, waits a drawn `waitSeconds` |
| **Sneak** | `doze`, `peek` | Steps and hesitations: each step is a dash with `dashChance`, else a careful step; a pause follows each. While at ease, `peekEverySeconds` counts down to a peek of `peekSeconds`, asked as `peek`. A peek once begun runs its `peekSeconds` on every active frame: neither its own open eyes nor the player taking the cat pause it. The guest moves only while at ease and not peeking, so a peek freezes it mid-step or mid-dash |
| **Near** | `attend(1)`, then `attend(2)` | At `nearDistance`: `attend(1)` while `stareSeconds` count down (only while the request has the cat), then `attend(2)`. Once `bracedAtGuest` has been seen and has held for `reactSeconds`, go on; with `reactSeconds` 0 the guest still waits for the brace. No timeout |
| **Run home** | `attend(2)` | From standing, full speed, then braking to a stop at home |
| **Watch** | `attend(2)`, `attend(1)`, `attend(0)` | At home, the guest holds still: `settleSeconds` braced, 0.8 s at level 1, 1 s at level 0 |
| back to **Wait** | `doze` | The cat dozes off; the guest waits until at ease again |

### 5.4 Interruptions

- **The player takes the cat** (petting, or the hunt shake): the cat's eyes are open, so the guest freezes wherever it
  is, the wait and the countdown to the next peek included; a peek already under way runs out as usual. Once the cat
  dozes again and its eyes stay shut for `resumeSeconds`, the game carries on. While **near**, a cat taken away gets
  `attend(1)` instead of 2 and its stare and brace don't count; once its attention has been back for `resumeSeconds`,
  the stare or `attend(2)` carries on. The **run home** carries on regardless.
- **Perch change**: the guest keeps its distance on the new perch, clamped as in 5.1, and the game continues.
- **No perch** (the cat is hidden, for example by a full-screen window): the guest is hidden, nothing is asked, and
  the game is paused.
- **Screen sleep or session lock**: pause. On wake, read the signals first. Timers count only active time, so missed
  loops are never replayed.
- **Reduce motion** (system setting): the guest stands still at home, nothing is asked, and it leaves at once.

### 5.5 Ending

When the trigger becomes `absent`, or Encounters is disabled: cancel whatever phase is running, `release()`, and
the guest walks out to the left at `2 × approachSpeed`, fading over the 40 units past home (or vanishes, under
reduce motion or when Encounters is disabled). The cat picks up its life from real input. A match while the guest
is leaving brings it back home.

### 5.6 The crab

The fixture's crab is a placeholder until Step 3. It blinks every 2.5–6 s (a 0.18 s blink), but only while at ease:
never while the cat is looking at it, nor in the `resumeSeconds` after. Its legs step with the distance it travels,
so they are still whenever it is.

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
  chats kept separate ids. An automatically reviewed tool use runs `PermissionRequest` → `PostToolUse` → `Stop`;
  pressing stop sends `Interrupt`. Back in the same chat, the next turn reuses the `session_id` with a new
  `turn_id`. Still to measure: a manual approval, a force quit and reopening, and the late `SessionEnd`.
- **`ttlSeconds` default**: from the longest silent gaps seen during long thinking and long approval waits, and how
  long a force-quit file may linger.
- **`waiting`**: which waits each adapter can really tell apart. v0.3 treats `waiting` like `working`.
- **Reader interval** (2 s) and **`lingerSeconds`** (4 s): confirmed with real adapters in Step 4.
- **Rhythm**: the fixture values and the fixed timings in section 5 were tuned by play-testing on macOS. Windows
  checks the same rhythm on its machine in Gate 2; any change goes through a shared PR.
- **Overlay growth**: how far left each build can extend its window, and behaviour near screen edges and on
  narrow windows.
- **Performance budget**: CPU, memory, wake-ups and entrance latency, old build vs Encounters off vs idle vs guest
  far vs guest moving (ACCEPTANCE.md, Gate 4).
