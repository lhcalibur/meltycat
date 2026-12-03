# Encounters contract (v0.3)

This folder is the one definition of Encounters that the macOS build (`macos/`) and the Windows build (`src/`) share.
The two builds share no code, so anything both must agree on lives here. Platform code follows these files.
Changing them takes a PR that both sides review. A platform PR never edits them on the side.

The files at this level are the platform: what every Encounter shares. Each Encounter keeps its own rules, values and
scenarios in its folder. Removing an Encounter's folder leaves these rules and the replays whole.

| File | What it is |
| --- | --- |
| `README.md` | For people using MeltyCat: what Encounters is, turning it on, connecting a tool, privacy |
| `GUIDE.md` | For the person's AI: installing, testing and removing an adapter, with the adapter inline |
| `CONTRACT.md` | This file: signals, Scene format and trigger, what a guest may ask of the cat, the stage, the window |
| `ACCEPTANCE.md` | Platform scenarios both builds must pass, by gate |
| `replays/*.json` | Signal sequences with the expected reader result, for unit tests and for replaying by hand |
| `replays/idle/*.json` | Idle trigger sequences with injected rolls and the expected presence (3.3) |
| `adapters/claude-code/` | The reference Signal Adapter for Claude Code on macOS, its hook entries and its tests |
| `adapters/codex/` | The reference Signal Adapter for the Codex desktop app on Windows and its hook entries |
| `crab/` | The Crab Encounter: its Scene, its `CONTRACT.md` (choreography `sneak`, look, text) and its `ACCEPTANCE.md` |

Status: Gate 0 passed at `a897b78`. The cat's requests (section 4) and the choreography were reworked after
play-testing on macOS on 2026-11-29. The idle trigger (3.3) and the window (section 6) were added after play-testing
on macOS on 2026-12-01, and the crab moved into `crab/`. Values marked *provisional* may still change with
measurements; they are listed again under [Open items](#8-open-items).

## 1. Terms

- **Encounters**: the feature as a whole. The menu item "Encounters…" opens its window (section 6), whose switch is
  off by default.
- **Encounter**: one complete play. It is a folder here holding its Scene, its `CONTRACT.md` and its
  `ACCEPTANCE.md`. It may rely on signal sources (section 2) but owns no adapter. v0.3 ships exactly one, built in:
  `crab/`.
- **Scene**: the pure data MeltyCat reads: Trigger + Assets + Choreography + Metadata.
- **Choreography**: what the guest does and asks of the cat. Each build implements it natively; its Encounter's
  contract defines it.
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
    Refresh on activity events at most once every 5 seconds. The reference adapters publish `working` for
    the entire turn. An adapter may publish `waiting` for waits it has observed in Step 1 and must publish
    `working` again when the turn resumes.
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
  "trigger": {
    "signal": { "sources": ["claude-code", "codex"], "states": ["working", "waiting"] },
    "lingerSeconds": 4
  },
  "steps": [
    { "at": 0, "write": "claude-code.s1.json", "snapshot": { "...": "..." } },
    { "at": 0, "expect": { "valid": ["claude-code.s1.json"], "guest": "present" } },
    { "at": 30, "remove": "claude-code.s1.json" },
    { "at": 31, "expect": { "valid": [], "guest": "lingering" } },
    { "at": 35, "expect": { "valid": [], "guest": "absent" } }
  ]
}
```

- `trigger` is a Scene trigger (3.2), the one the replay runs with; a signal replay needs `signal` and
  `lingerSeconds`. A replay never reads an Encounter's Scene.
- `at` is seconds after `start`; the reader's clock reads `start + at`. Steps run in order.
- `write` creates or atomically replaces a file and sets its modification time to `start + at`. Its body is
  `snapshot` (a JSON value, written compactly) or `text` (written verbatim, for malformed files). `remove`
  deletes a file. `restartReader: true` discards all reader and trigger state, as after an app restart.
- The runner makes one reader pass after every step, at that step's time, with nothing in between.
- `expect.valid` is the sorted list of valid file names. `expect.guest` is `"absent"`, `"present"` or `"lingering"`
  (3.2), using the replay's `trigger`.
- To replay by hand, copy each `snapshot` into the signal directory at its `at` time with `updatedAt` shifted to
  the real clock, and watch the guest.

Each file in `replays/idle/` drives the idle trigger (3.3) on its own, with its `trigger.idle` values:

```json
{
  "format": "meltycat-idle-replay",
  "formatVersion": 1,
  "name": "idle-only",
  "description": "The cat sleeps, a hit brings two rounds, the guest leaves, the cooldown runs.",
  "trigger": { "idle": { "asleepSeconds": 10, "chance": 0.5, "rounds": [1, 2], "cooldownSeconds": [180, 300] } },
  "firstVisitCertain": false,
  "rolls": [{ "hit": true, "rounds": 2 }],
  "cooldowns": [200],
  "steps": [
    { "at": 0, "set": { "asleep": true } },
    { "at": 10.5, "expect": { "guest": "present", "roundsLeft": 2 } },
    { "at": 70, "event": "roundEnded" },
    { "at": 130, "event": "roundEnded" },
    { "at": 130.5, "expect": { "guest": "absent" } },
    { "at": 140, "event": "left" }
  ]
}
```

- The inputs start as `asleep` false, `signal` `"absent"`, `fits` true, `reduceMotion` false, `paused` false.
  `set` changes any of them. The guest counts as on stage from the first tick its presence isn't `absent` until a
  `left` event.
- The runner ticks every 0.1 s from 0 up to the last step's `at`. At each tick it applies that tick's `set` and
  `event` steps, updates the trigger, then checks that tick's `expect`. Expectations stay clear of the exact tick a
  threshold is reached.
- `event` is `roundEnded` (the choreography finished a round, 3.3) or `left` (the guest has fully left).
- Each roll takes the next entry of `rolls`, hit or miss; the first-visit roll hits whatever its entry says. Each
  cooldown takes the next entry of `cooldowns`. Running out of either fails the replay.
- `expect.guest` is the guest's presence (3.2); `expect.roundsLeft`, when given, the idle visit's rounds left.

## 3. Scene format v1

### 3.1 Fields

The bundled v0.3 Scene is [`crab/crab.scene.json`](crab/crab.scene.json). Unknown fields are ignored. v0.3 loads
only the bundled Scene.

| Field | Value |
| --- | --- |
| `format` | `"meltycat-scene"` |
| `formatVersion` | `1` |
| `name` | Display name, at most 40 characters |
| `version` | Scene version string |
| `trigger` | When the guest is present (3.2) |
| `guest.look` | Identifies a guest drawn natively on each platform. Its Encounter's contract describes the look. |
| `choreography` | What the guest does. `kind` names a choreography the builds implement; its Encounter's contract defines its fields. |

### 3.2 Trigger

Example with both trigger types:

```json
"trigger": {
  "signal": { "sources": ["claude-code", "codex"], "states": ["working", "waiting"] },
  "idle": { "asleepSeconds": 10, "chance": 0.5, "rounds": [1, 2], "cooldownSeconds": [180, 300] },
  "lingerSeconds": 4
}
```

`signal` and `idle` are each optional; a Scene needs at least one. `lingerSeconds` is required with `signal`.
`chance` is 0–1. `rounds` are whole numbers, at least 1. Pairs are ranges in ascending order, drawn uniformly each time.

A valid snapshot **matches** when its `source` and `state` are listed. The **signal presence** is:

- `present` while at least one snapshot matches;
- `lingering` from the first reader pass that finds no match, for `lingerSeconds`. A match during lingering makes
  it `present` again without restarting the choreography; this covers the gap between two turns;
- `absent` otherwise.

The guest is `present` while the signal presence is `present` or an idle visit (3.3) has rounds left; otherwise it
follows the signal presence. Going from `absent` to `present` starts the choreography; going to `absent` ends it
(5.4). A signal arriving during an idle visit, or an idle visit running out while a signal or its linger holds,
carries on the same visit.

### 3.3 Idle visits

A guest may also come, with no signal at all, while the cat sleeps by real idle (`asleep`, 4.4).

- **Roll.** Once `asleep` has held for `asleepSeconds` in a row, roll once: a hit, with `chance`, starts a visit of
  a drawn number of `rounds`. A miss uses up the opportunity for that sleep. A completed cooldown opens a new
  opportunity as described below.
- **Only when free.** A roll happens only while the signal presence is `absent`, no guest is on stage or leaving, a
  perch fits (5.1), reduce motion is off, and no cooldown runs. Otherwise it waits.
- **Rounds.** Each round the choreography finishes uses one up. When `asleep` turns false, the visit ends after the current
  round; sleeping again doesn't bring rounds back.
- **Cooldown.** Every time a guest has fully left, whatever brought it, a cooldown of a drawn `cooldownSeconds`
  starts. It counts down only while no guest is on stage. If the cat has already slept `asleepSeconds` when it ends,
  roll at once.
- **First visit.** The first roll after the switch is turned on in the window always hits. Turning it off and on
  again counts again; starting the app with the switch already on does not. The sure hit waits through anything
  that prevents a roll.
- **Reduce motion**: no rolls, and an idle visit under way ends, since a still guest finishes no rounds.
- **Screen sleep or session lock** pause the sleep count, the visit and the cooldown (5.2).

Replays in `replays/idle/` drive this with the inputs above and injected roll results (2.6).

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
- `asleep`: the cat sleeps by real idle: no real input for the idle time (6 s), and not woken since by petting, a
  mouse burst or an input burst. A `doze` doesn't make it true; ordinary input that doesn't wake a sleeping cat
  doesn't make it false. It reads the real idle history of 4.3 and never changes it.

The choreography reacts to these, never to the global hunt level.

## 5. The stage

What every guest shares, whatever its choreography.

### 5.1 Perch

The perch line is the top edge of the window (cat-local `y = 72`, the corner the cat lies on). The choreography
defines where to put its guest along that line and how much room it needs. Each build reuses the cat's overlay and
frame loop. Along the perch line, the guest's footprint stays within the available window edge and screen work area.

A perch **fits** when there is room for the closest position the choreography needs. While none fits (the cat is
hidden, for example by a full-screen window, or the window is too narrow), the guest is hidden, nothing is asked of
the cat, and the choreography pauses. When the perch changes, the guest keeps its distance, clamped to the new room.

### 5.2 Pauses

Screen sleep or session lock: pause. On wake, read the signals first. Timers count only active time, so missed loops
are never replayed.

### 5.3 Reduce motion

With the system's reduce-motion setting on, the guest is shown still, nothing is asked of the cat, and it leaves at
once. No idle rolls (3.3).

### 5.4 Ending

When the trigger becomes `absent`, or Encounters is disabled: cancel whatever the choreography is doing and
`release()`; the cat picks up its life from real input. The guest leaves the way its choreography says; when
Encounters is disabled, or under reduce motion, it vanishes at once. A match while it is leaving brings it back
(3.2).

## 6. Settings and window

| | macOS | Windows |
| --- | --- | --- |
| Encounters switch | `UserDefaults` key `encounters`, Bool, default `false` | `meltycat-encounters.txt` next to the exe, `on` / `off`, missing means `off` |

**Menu.** "Encounters…" has a section of its own, right after the skins and "Change Skin…", before the language and
poof settings. It opens the window; it carries no check mark.

**Window.** One row: a still frame of the guest drawn by the build's renderer, standing on a ledge; the
Encounter's name and a short description, whose text its contract gives; the switch. Below it, the status, then a
`copyGuide` button. Each build uses its native controls.

**Copy Install Guide.** The button puts `GUIDE.md`, bundled with the build, on the clipboard as plain text,
unchanged, and reads `copied` for 2 s. It works with the switch on or off.

**Status**, refreshed every reader interval (2 s):

| Line | Shows |
| --- | --- |
| Off | `off` only |
| 1 | `asleep` while a guest is on screen with an idle visit and no signal; `cameWith(tool)` while one is on screen with a signal; `on` otherwise, the guest leaving included |
| 2 | `notHeard` until a valid snapshot has been read; then `heard(tool, when)` for the latest pass that found one, a matching one named first |

Tools show as `Claude Code` (`claude-code`) and `Codex` (`codex`); any other source shows its id. `when` is
`justNow` under a minute, else whole minutes. The time is this computer's, at the reader pass, kept in memory only.
With the switch off, nothing reads the signal directory, the window open or not.

The Encounter's contract gives `on`, `asleep` and `cameWith`. The window substitutes the tool name for `{tool}`
in `cameWith`. The following strings are shared.

| Key | English | 简体中文 |
| --- | --- | --- |
| `menuTitle` | Encounters… | 际遇… |
| `copyGuide` | Copy Install Guide | 复制安装指南 |
| `copied` | Copied | 已复制 |
| `off` | Off | 已关闭 |
| `notHeard` | No signal from Claude Code or Codex yet | 还没收到 Claude Code 或 Codex 的信号 |
| `heard` | Last signal from {tool}: {when} | 上次收到 {tool} 的信号：{when} |
| `justNow` | just now | 刚刚 |
| `minutesAgo` | {n} min ago | {n} 分钟前 |

Both builds carry the same translations for the app's other languages.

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
  turn, which serves as `turn`. The reference adapter (`adapters/claude-code/`) maps them:

  | Event | Adapter writes |
  | --- | --- |
  | `UserPromptSubmit` | `working`, `turn` = `prompt_id` |
  | `PreToolUse` | refresh, at most every 5 s. Hooked with `async`, so tools never wait for it |
  | `Stop` | delete if `turn` matches. Fires at the end of every turn, also while the session stays open |
  | `SessionEnd` | delete. Also fires when a `-p` run is interrupted with SIGINT, which sends no `Stop` |

  SIGKILL sends nothing, so the file stays until its TTL. No event arrives while the model thinks without using
  tools, or while an approval prompt is open, so `ttlSeconds` has to cover those gaps.

  *Interactive, measured 2026-11-29.* Esc during a tool or while streaming fires no hook (no `Stop`,
  `StopFailure` or `PostToolUseFailure`); the next `UserPromptSubmit` is the first event, and it replaces the
  snapshot. `Interrupt` is not a Claude Code hook event. A background subagent's main turn sends its `Stop` while
  the subagent runs; its hand-back opens a new turn with its own `Stop`. Every `Stop` is followed by an internal
  `SubagentStop` with an empty `agent_type`, which is not a turn end and is not mapped. Decided: the adapter
  refreshes on every activity event and writes `ttlSeconds` 300, rather than watching the transcript. A cancelled
  turn therefore keeps the guest until the next prompt or 5 minutes, and a single tool run longer than 5 minutes
  drops it until the next event. Approving and resuming are checked live in Gate 4 scenario 22.

  *Claude Code 2.1.333, measured 2026-12-01.* Unchanged: Esc while streaming sent nothing, not even an idle
  `Notification`, in the 3 minutes after. A synchronous hook holds the tool until it returns; one marked
  `"async": true` doesn't. Only the four events above are hooked, and only `PreToolUse` runs once per tool, so a
  turn waits on the adapter twice (about 0.1 s each, at its start and end). `PostToolUse` would repeat
  `PreToolUse`, and `PermissionRequest` would only write `waiting`, which v0.3 shows like `working`.

  *Codex, local threads in the ChatGPT App on Windows, measured 2026-11-28.* `SessionStart` (`startup`) carries
  only `session_id`. `UserPromptSubmit`, `PreToolUse`, `PostToolUse` and `Stop` carry `session_id` and
  `turn_id`, both lowercase UUIDs; `turn_id` serves as `turn`. `Stop` fires when a turn ends with the chat still
  open, with the same ids as its start, and no `SessionEnd` came with it. One `SessionEnd` carrying only
  `session_id` arrived about 60 seconds after a `Stop`; what triggered it is not known yet. Two overlapping
  chats kept separate ids. An automatically reviewed tool use runs `PermissionRequest` → `PostToolUse` → `Stop`;
  pressing stop sends `Interrupt` with the same turn ID. Back in the same chat, the next turn reuses the
  `session_id` with a new `turn_id`. The reference adapter (`adapters/codex/`) uses these four events:

  | Event | Adapter writes |
  | --- | --- |
  | `UserPromptSubmit` | `working`, `turn` = `turn_id` |
  | `PreToolUse` | Background refresh for the owned turn, at most every 5 s |
  | `Stop` | Delete the owned turn on normal completion, even if the chat stays open |
  | `Interrupt` | Delete the owned turn when it is cancelled |

  On Windows v0.3.2, invoke the reference helper as `meltycat-signal.exe --source codex`.
  Other invocations exit successfully and silently without reading a hook event or writing a signal.

  *Codex desktop runtime 0.171.0-alpha.13.2, measured 2026-12-01.* Two concurrent chats kept separate signals.
  Interrupting one removed only its signal. A separately launched Codex process kept its signal after a forced
  exit. MeltyCat picked it up after a restart and its reader ignored it once the 15-minute TTL elapsed. The
  adapter took about 14 ms directly and the host took about 0.3–0.4 s per measured synchronous command hook.
  The reference config keeps that wait to the beginning and end of a turn, about 0.6–0.8 s total on the test
  machine. A manual approval card was not observed.
- **`ttlSeconds` defaults**: 300 for Claude Code and 900 for Codex. A turn with no refresh for its full TTL
  expires, including a long single tool call or approval wait. The values remain provisional.
- **`waiting`**: v0.3 treats it like `working`. Both shipped adapters keep `working` while approval is pending.
- **Reader interval** (2 s) and **`lingerSeconds`** (4 s): confirmed with real adapters in Step 4.
- **Overlay growth**: how far left each build can extend its window, and behaviour near screen edges and on
  narrow windows.
- **Performance budget**: CPU, memory, wake-ups and entrance latency, old build vs Encounters off vs idle vs guest
  far vs guest moving (ACCEPTANCE.md, Gate 4).
