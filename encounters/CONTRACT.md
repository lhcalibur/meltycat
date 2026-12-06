# Encounters contract (v0.4)

This folder is the one definition of Encounters that the macOS build (`macos/`) and the Windows build (`src/`) share.
The two builds share no code, so anything both must agree on lives here. Platform code follows these files.
Changing them takes a PR that both sides review. A platform PR never edits them on the side.

The files at this level are the platform: what every Encounter shares. Each built-in Encounter keeps its own file,
rules, values and scenarios in its folder. Removing an Encounter's folder leaves these rules and the replays whole.

| File | What it is |
| --- | --- |
| `README.md` | For people using MeltyCat: what Encounters is, turning it on, connecting a tool, privacy |
| `GUIDE.md` | For the person's AI: installing, testing and removing an adapter, with the adapter inline |
| `AI-GUIDE.md` | For the person's AI: writing a Scripted Encounter file (3.6) |
| `CONTRACT.md` | This file: signals, the Encounter file and its trigger, what an Encounter may ask of the cat, the stage, the window |
| `ACCEPTANCE.md` | Platform scenarios both builds must pass, by gate |
| `replays/*.json` | Signal sequences with the expected reader result, for unit tests and for replaying by hand |
| `replays/idle/*.json` | Idle trigger sequences with injected rolls and the expected presence (3.3) |
| `files/` | Encounter files both builds must accept or refuse, and Scripted timelines to sample (3.8) |
| `adapters/claude-code/` | The reference Signal Adapter for Claude Code on macOS, its hook entries and its tests |
| `adapters/codex/` | The reference Signal Adapter for the Codex desktop app on Windows and its hook entries |
| `crab/` | The Crab: its Encounter file, its `CONTRACT.md` (pattern `sneak`, look, text) and its `ACCEPTANCE.md` |
| `paper-ball/` | The Paper Ball: its Encounter file, its `CONTRACT.md` and its `ACCEPTANCE.md` |

Status: Gate 0 passed at `a897b78`. The cat's requests (section 4) and the choreography were reworked after
play-testing on macOS on 2026-11-29. The idle trigger (3.3) and the window (section 6) were added after play-testing
on macOS on 2026-12-01, and the crab moved into `crab/`. v0.4 replaces the Scene with the Encounter file (section 3),
adds the `trash` event, Scripted choreography and the Paper Ball, and turns the window into a list of Encounters,
after a macOS prototype was play-tested on 2026-12-03. Values marked *provisional* may still change with
measurements; they are listed again under [Open items](#8-open-items). Cat Life (4.5: light and deep sleep, sleep
interruption, music as the cat's own activity) and the sleep-dependent visit rules (3.2.2) were added after
play-testing on macOS on 2026-12-04 and a review on 2026-12-05; the file format stays v1.

## 1. Terms

- **Encounters**: the feature as a whole. The menu item "Encounters…" opens its window (section 6).
- **Encounter**: one complete play, described by one Encounter file. Built-in ones also have a folder here with their
  `CONTRACT.md` and `ACCEPTANCE.md`. v0.4 ships two, both built in: `crab/` and `paper-ball/`. People may import
  more (6.2).
- **Encounter file**: the pure data MeltyCat reads, a JSON file named `*.meltyencounter`: Metadata + Trigger +
  optional Assets + Choreography (section 3). Nothing in it runs.
- **Trigger**: when an Encounter happens: an **event** that starts it once, or a **state** (a signal, or the cat
  asleep) that keeps it present (3.2).
- **Asset**: something an Encounter draws beside or on the cat, with an id unique in its file. A **guest** is an
  Asset that visits, such as the crab; it is a way of speaking, not a separate type.
- **Choreography**: how an Encounter unfolds and what it asks of the cat. Its **style** is one of:
  - **Scripted** (按部就班, `scripted`): a timeline set in advance (3.6). The only style other people may write in
    v0.4.
  - **Wait & Go** (伺机而动, `wait-and-go`): a timeline that waits at set points for something the cat does.
    Reserved; not in v0.4.
  - **Back & Forth** (你来我往, `back-and-forth`): native play that keeps answering what the cat does. A
    **pattern** names which one; v0.4 has `sneak`, the crab's, defined in [`crab/CONTRACT.md`](crab/CONTRACT.md).
- **Signal Adapter**: a separate program, run by another tool (Claude Code, Codex), that writes signal snapshots.
  MeltyCat never runs it, and importing an Encounter never installs one.
- **Signal**: an external fact, here "a local work session is in progress". **Signal Protocol**: section 2.
- **Cat units**: the coordinate space of the cat's 224 × 190 box, the same units skins use, with x to the right and
  y downwards from its top-left corner. Each build scales them with the cat.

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
- The reader's only output is the set of valid snapshots. The state trigger (3.2) turns it into the guest's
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

- `trigger` is a state trigger (3.2), the one the replay runs with; a signal replay needs `signal` and
  `lingerSeconds`. A replay never reads an Encounter file.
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

## 3. The Encounter file, format v1

### 3.1 File and metadata

An Encounter file is one UTF-8 JSON object, at most 64 KB, in a file named `<anything>.meltyencounter`. The
extension only helps people and the system find it: MeltyCat checks the content, never the name. Examples:
[`paper-ball/paper-ball.meltyencounter`](paper-ball/paper-ball.meltyencounter) (Scripted) and
[`crab/crab.meltyencounter`](crab/crab.meltyencounter) (Back & Forth).

| Field | Required | Value |
| --- | --- | --- |
| `format` | yes | `"meltycat-encounter"` |
| `formatVersion` | yes | `1`. A whole number above 1 is refused with "needs a newer MeltyCat" (3.7). |
| `id` | yes | Stable identity: 1–40 of `a-z`, `0-9` and `-`, starting with a letter or digit. Importing a file with an installed id updates it (6.2). |
| `version` | yes | The Encounter's own version, 1–32 characters, shown to people. Not compared: any different file with the same id is an update. |
| `name` | yes | Display name, 1–40 characters: a string, or an object of language codes to strings (below) |
| `description` | no | One or two sentences for the window, 1–400 characters, string or language object |
| `author` | yes | Display name of whoever made it, 1–64 characters: a person, a handle or a team. Nothing checks it. |
| `homepage` | no | A string up to 200 characters. Kept, not shown or opened in v0.4. |
| `license` | no | A string up to 64 characters, such as `"MIT"`. Kept, not shown in v0.4. |
| `trigger` | yes | When it happens (3.2) |
| `assets` | no | What it draws (3.4) |
| `choreography` | yes | How it unfolds (3.5) |

Unknown fields are ignored, so a newer file may carry extras an older build skips. Whether an Encounter is enabled is
a setting on this computer (section 6), never part of the file.

**Languages.** Language objects use MeltyCat's language codes: `en`, `zh-CN`, `zh-TW`, `ja`, `ko`, `es`, `fr`,
`ru`, `th`, `vi`, `de`, `id`, `pt`, `tr`, `it`. At most 32 entries; unknown codes are ignored. A build shows the
entry for the app's language, else `en`, else the first entry by code. A plain string counts as `en`. Files need
not translate everything; the built-in ones carry all 15.

### 3.2 Trigger

A trigger is either an **event**, which starts the Encounter once, or a **state**, which makes it present while it
holds. A file has one or the other.

| Trigger | Fields | Who may use it in v0.4 |
| --- | --- | --- |
| Event | `{"event": "trash"}` (3.2.1) | Scripted |
| State | `signal`, `idle`, `lingerSeconds` (below, 3.3) | Back & Forth (the crab) |

A file that pairs a style with a trigger it may not use in this version is refused (3.7). Example of a state trigger
with both sources:

```json
"trigger": {
  "signal": { "sources": ["claude-code", "codex"], "states": ["working", "waiting"] },
  "idle": { "asleepSeconds": 10, "chance": 0.5, "rounds": [1, 2], "cooldownSeconds": [180, 300] },
  "lingerSeconds": 4
}
```

`signal` and `idle` are each optional; a state trigger needs at least one. `lingerSeconds` is required with `signal`.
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

A guest whose game needs a sleeping cat follows 3.2.2 on top of this.

#### 3.2.1 Event `trash`

Fires when the person moves something into this computer's own Trash (macOS) or Recycle Bin (Windows). MeltyCat
produces it itself; no adapter is involved and the signal protocol is unchanged.

- **What is read.** Only how many items the user's own Trash holds. Never its listing, names, paths, sizes or
  contents; nothing is logged or stored. No extra permission is asked for (on macOS, no Full Disk Access and no
  Automation).
- **When it fires.** When the count rises above the last count seen. The first count after the watch starts, a
  count that falls (emptying, putting back) or stays the same only becomes the new baseline. Several items thrown
  away together, or changes the system reports together, fire once.
- **Watching.** Only while at least one enabled Encounter uses the event (6.1). Turning the last one off stops the
  watch; turning one on starts it with a fresh baseline.
- **Busy.** An event that arrives while it can't play (5.5) is dropped, never queued.
- **Not seen.** Other volumes' Trash folders, iCloud Drive, files deleted immediately or from a terminal.
- **macOS.** Watch `~/.Trash` with FSEvents and read the folder's own link count (`lstat`, `st_nlink`), which the
  system keeps without granting access to the folder's contents. Coalescing latency 0.3 s.
- **Windows.** The current user's Recycle Bin on local drives, read as an item count with no listing. Which API
  gives that without extra permission, and how promptly, is to be measured (section 8).

#### 3.2.2 Sleep-dependent visits

This applies to the built-in Back & Forth guest (the crab, pattern `sneak`), whose game needs a sleeping cat. It does
not apply to Scripted files, which in v1 accept only event triggers. Event and state rules, busy and drop, security
and cancellation are unchanged.

- **Start.** The guest is admitted only while the cat is in deep sleep (`deepAsleep`, 4.4) and the guest is home.
  Until then the presence above holds it back.
- **Continuation.** Once admitted, the sleep game has its own rhythm. It stays while its trigger holds (a signal: the
  whole session; idle: its rounds), and the cat shows the guest's `doze` throughout. Ordinary mouse and key input
  never takes over and never ends it; only an interruption (4.5) or the trigger ending does. A build may keep the
  cat's sleep cycle running underneath, but that is not an observable sleep or wake window while the guest plays: no
  surfacing, no light-sleep wake.
- **Interruption.** When the cat's sleep is interrupted (4.5) while the guest is on stage, it leaves. The guest reacts
  to what the cat does, not to what woke it: if the cat wakes into the hunt, the guest first freezes 0.8 s
  *(provisional)* and asks nothing of the cat; otherwise it walks home normally. No forced doze follows; the cat follows its own wake or hunt.
- **Exit is final.** An interrupted guest finishes its normal exit even if its trigger is still true; the same
  ongoing signal doesn't bring it back while it leaves.
- **Re-entry.** Only at a new natural deep sleep. No stale interruption, cooldown or queued event brings it back
  sooner.
- **Signal end.** The guest leaves normally (5.4). The cat then shows its real state: awake if ordinary input landed
  in a light phase of its own cycle during the visit, otherwise still asleep. It is never put back to sleep.

### 3.3 Idle visits

A guest may also come, with no signal at all, while the cat sleeps by real idle (`asleep`, 4.4).

- **Roll.** Once `asleep` has held for `asleepSeconds` in a row and the cat is in deep sleep (`deepAsleep`, 4.4),
  roll once; light sleep waits: a hit, with `chance`, starts a visit of
  a drawn number of `rounds`. A miss uses up the opportunity for that sleep. A completed cooldown opens a new
  opportunity as described below.
- **Only when free.** A roll happens only while the signal presence is `absent`, no guest is on stage or leaving, a
  perch fits (5.1), reduce motion is off, and no cooldown runs. Otherwise it waits.
- **Rounds.** Each round the choreography finishes uses one up. When `asleep` turns false, the visit ends after the current
  round; sleeping again doesn't bring rounds back. An interruption (4.5) ends the visit at once (3.2.2) and drops the
  rounds left; the cooldown follows as usual.
- **Cooldown.** Every time a guest has fully left, whatever brought it, a cooldown of a drawn `cooldownSeconds`
  starts. It counts down only while no guest is on stage. If the cat has already slept `asleepSeconds` when it ends,
  roll at once.
- **First visit.** The first roll after the switch is turned on in the window always hits. Turning it off and on
  again counts again; starting the app with the switch already on does not. The sure hit waits through anything
  that prevents a roll.
- **Reduce motion**: no rolls, and an idle visit under way ends, since a still guest finishes no rounds.
- **Screen sleep or session lock** pause the sleep count, the visit and the cooldown (5.2).

Replays in `replays/idle/` drive this with the inputs above and injected roll results (2.6).

### 3.4 Assets

`assets` is an array; v0.4 allows at most one Asset. An Asset is drawn one of two ways.

**Vector** (any file):

```json
{ "id": "ball", "width": 18, "height": 18,
  "shapes": [ { "path": "M3 6 L7 2 L12 3 L16 6 L17 11 L14 16 L9 17 L4 15 L1 11 Z", "fill": "#F4F1E8" } ] }
```

| Field | Value |
| --- | --- |
| `id` | Same rule as the file's `id`; what the choreography refers to |
| `width`, `height` | The Asset's box in cat units, 1–200 each. Shapes are drawn in this box, origin at its top-left. |
| `shapes` | 1–16 shapes, painted in order |
| `shapes[].path` | SVG path data with the skins' grammar ([`../skins/AI-GUIDE.md`](../skins/AI-GUIDE.md)): `M L H V C Q Z`, absolute or relative, at most 8000 characters. Open paths are fine for strokes. |
| `shapes[].fill` | `"#RRGGBB"` or `"#RRGGBBAA"`, optional |
| `shapes[].stroke` | Same, optional. Each shape needs a fill, a stroke or both; the fill is painted first. |
| `shapes[].lineWidth` | 0–20 cat units, default 1. Strokes use round joins and caps. |

**Native look** (built-in files only): `{ "id": "crab", "look": "crab" }`. The look is drawn by each build's own
renderer, described in its Encounter's contract. v0.4 has one look, `crab`.

### 3.5 Choreography

`choreography.style` picks how the Encounter unfolds (section 1). v0.4 builds run two:

| `style` | Fields | v0.4 |
| --- | --- | --- |
| `scripted` | `sequence` (3.6) | Any file |
| `back-and-forth` | `pattern`, and the fields that pattern defines | Built-in files only; `pattern` `sneak` ([`crab/CONTRACT.md`](crab/CONTRACT.md)), which uses the file's one Asset as its guest |
| `wait-and-go` | — | Reserved: refused as needing a newer MeltyCat |

There is no `kind` or `type`: `style` and, for Back & Forth, `pattern` say it all.

### 3.6 Scripted

A Scripted choreography is one timeline: keys that move the one Asset, and cues that ask the cat for one of its
actions (section 4). Time is seconds since the Encounter started.

```json
"choreography": { "style": "scripted", "sequence": [
  { "at": 0,    "asset": "ball", "x": 56, "y": -150 },
  { "at": 0.55, "asset": "ball", "x": 56, "y": 17, "rotation": 120, "ease": "in" },
  { "at": 0.55, "cat": "attend", "level": 2 },
  { "at": 1.35, "cat": "attend", "level": 1 },
  { "at": 2.8,  "asset": "ball", "x": -140, "y": 63, "rotation": -909, "opacity": 0 },
  { "at": 3.2,  "cat": "release" }
] }
```

`sequence` holds 1–64 entries in time order (`at` never decreases), each with `at` from 0 to 30 and exactly one of:

| Entry | Fields |
| --- | --- |
| Key | `asset`: the Asset's id. `x`, `y`: where its **centre** is, in cat units, −400 to 400 each. `opacity`: 0–1, default 1. `rotation`: degrees clockwise about its centre, −3600 to 3600, default 0. `ease`: `linear` (default), `in`, `out` or `inOut`. |
| Cue | `cat`: `doze`, `peek`, `attend` or `release`. `level`: 0, 1 or 2, required with `attend` only. |

**Playing it.**

- **Keys.** The Asset is not drawn before the first key. Between two keys, position, opacity and rotation move from
  the earlier to the later with the later key's `ease`, where `t` runs 0 → 1 over the gap: `linear` t, `in` t²,
  `out` 1 − (1 − t)², `inOut` 2t² below one half and 1 − 2(1 − t)² from there. Rotation is not wrapped: from 0 to
  −720 is two turns anticlockwise. Keys at the same moment jump to the last of them. After the last key the Asset
  holds there.
- **Cues.** Before the first cue nothing is asked. A cue holds until the next one. `peek` and `attend` look at the
  Asset's centre as it moves; while no Asset is drawn they look at the point (−20, 72), just ahead of the cat.
  `release` asks nothing.
- **The end.** The Encounter ends when the time passes the last entry's `at`: the Asset is removed and the cat
  released (`release()`, 4.1), whatever the last cue was.
- **Clock.** Active time only, advanced each frame by at most 0.1 s, so a stalled frame never skips a beat.
- **Stage.** The Asset is drawn in front of the cat, at the cat's scale, and lets clicks through like any guest.
  Before it starts, the build makes room on the stage for every key: leftwards as for a guest (5.1), and upwards
  above the cat's box as far as the screen's work area allows; what lies beyond is cut off. The room around a key's
  centre is half the Asset's width and height, or half its diagonal both ways if any key has a `rotation` other
  than 0. Whether a perch fits
  only depends on the cat being shown (5.5).

### 3.7 Checking a file

A build checks the whole file before using it, and uses nothing of a file that fails. It refuses:

- anything over 64 KB, not a JSON object, or not `"format": "meltycat-encounter"`;
- a missing required field; a value of the wrong type (a number is a JSON number, never a string or a boolean, and
  finite); a value out of its range; an unknown Asset id in the sequence; entries out of time order;
- a feature this version doesn't run, with "needs a newer MeltyCat": `formatVersion` above 1, `style`
  `wait-and-go`, an event other than `trash`;
- a feature reserved for built-ins, when imported: a state trigger, `back-and-forth`, a native `look`, an `id`
  that is a built-in's (`crab`, `paper-ball`);
- in v0.4, more than one Asset, or a style paired with a trigger it may not use (3.2).

Unlike skins, out-of-range numbers are refused, not clamped: an Encounter plays as written or not at all. The
message names the first field that failed, by its path, such as `choreography.sequence[3].at`. Wording is each
build's own.

### 3.8 Shared files

Both builds test against [`files/`](files/):

- `files/accept/*.meltyencounter` must load;
- `files/refuse/*.meltyencounter` must be refused, each naming the field given for it in `files/refuse.json`;
- `files/timelines/*.json` name a Scripted file and list moments with what must be shown then: the Asset's centre
  opacity and rotation (or none) and the cue in force; a missing `rotation` is 0. Positions match within 0.01 cat
  units, rotations within 0.01 degrees.

## 4. What an Encounter may ask of the cat

This is the only way an Encounter acts on the cat. Every request changes only what the cat *shows*; none of them touches
real-input state. The names are the contract's; each build may name its code as it likes.

### 4.1 Requests (choreography → cat)

At most one at a time; a new request replaces the last.

- `doze`: look asleep, whatever ordinary input does. The nap shows every paw (no paw tucks), however often the cat
  dozes off again.
- `peek`: while dozing, open the eyes partway (to 0.6) without lifting the head, moving the body or the tail, and
  without ear twitches or dreams. The eyes open over 0.25 s and close over 0.7 s.
- `attend(level)`, level 0, 1 or 2: awake, looking at the target (the guest's current position, or the point a
  Scripted cue gives, 3.6), presenting that hunt level towards it (0 means just watching). The target is updated
  every frame. A request's level 2 brace is fully shown 0.19 s after it is asked for; a brace the player builds keeps
  its own timing.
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
- With no Encounter enabled, or none on stage, the cat lives its own life (4.5) and nothing else.

### 4.4 Observable results (cat → choreography)

Sampled every frame:

- `catLooking`: the cat's eyes are open for any reason: awake, waking, falling asleep, or peeking. They count as
  shut only once they are within 5 % of fully shut, so a closing peek ends near the end of its 0.7 s.
- `attentionOnGuest`: an `attend` request has the cat (rule 4 won).
- `bracedAtGuest`: `attentionOnGuest`, the request is level 2, and the level-2 brace is fully shown.
- `asleep`: the cat sleeps by real idle: no real input for the idle time (6 s), and not woken since by petting, a
  mouse burst or an input burst. A `doze` doesn't make it true; ordinary input that doesn't wake a sleeping cat
  doesn't make it false. It reads the real idle history of 4.3 and never changes it.
- `deepAsleep`: `asleep`, and the cat is in a deep phase of its cycle (4.5).
- `sleepInterrupted`: the cat's sleep was interrupted (4.5) and it hasn't fallen asleep by real idle since.

The choreography reacts to these, never to the global hunt level.

### 4.5 The cat's life

**Senses.** The cat notices the pointer, the keyboard, petting and the hunt gesture, and, when the person turns it on,
music it hears (below). These are its real input. Encounters are not senses: they only ask (4.1).

**States.** The cat's own states. Real input, idle time and the natural cycle move them. A guest's requests (4.1)
never assign them; they only change what the cat shows. What the cat does in a state (hunting, bracing, chatter,
hearts, ear twitches, the stir, nodding to music) is its own vocabulary; an Encounter can't ask for it.

| State | Enters | Looks | Woken by |
| --- | --- | --- | --- |
| Awake | waking input (below) | unchanged | — |
| Light sleep | 6 s without waking input (the idle time of 4.4) | eyes shut; the tail keeps a lazy swing at half amplitude; no Zs; ears still | the existing thresholds: a mouse burst, two key presses within 0.7 s, petting. Never a single keystroke; key contents are never read |
| Deep sleep | the end of a light phase | the tail rests; Zs; an ear twitch every 10–15 s | only the hunt gesture reaching level 1, which starts the normal hunt |

- **Cycle.** The first light phase lasts 30 s *(provisional)*; then deep 120–180 s and light 25–40 s alternate, each
  drawn uniformly *(provisional)*.
- **Ordinary input during deep sleep** (mouse travel, key pairs, switching windows): an ear twitch, at most one every
  3 s; no wake. **Petting** a deep sleeper: hearts, no wake.
- **Surfacing** from deep to light: a stir (a ripple along the tail and a double ear flick), the tail back up within
  0.5 s.
- A guest's `doze` keeps its v0.4 look whatever the state.

**Interruption.** Not a fourth state: the cat's sleep was interrupted by something a guest's `doze` can't hold. That
is the player's hunt reaching level 1, or music starting (below). Ordinary input is not an interruption. A cat kept
visibly awake by a guest's `attend` is not interrupted. Whatever the build's latches and clocks, these must hold:

- after an interruption there is no forced doze; the cat follows its own wake or hunt;
- the next sleep-dependent visit (3.2.2) needs a fresh natural deep sleep: idle, a first light phase, then deep;
- hunt and music differ only in how the guest leaves (3.2.2); a file has no field for either.

**Music.** What the cat hears: a sense, not a guest, an Encounter or a trigger. Like a shake, its start wakes the
cat; unlike other input it doesn't reset the idle time, so the cat may doze lightly to it but not sleep deeply.

- **Presence.** Only sound confirmed audible counts: the build's own nod or sway decision is on. Output that is
  merely active, or a stream of exact zeros (as with a refused permission), never does. Presence holds through gaps
  of up to 5 s *(provisional)*: a track change, a seek, a short pause. Not every song makes the cat nod, and which
  beats a build hears needn't match sample for sample.
- **The motion** is the cat's own vocabulary and the same in every build: a dip on each beat with a lean that swaps
  sides, a slow sway while the beat is unsure, eased in and out and giving way to petting, the hunt and guests
  (macOS `Groove.swift` and the end of `Animation.sample`). It goes on in light sleep.
- **Start** interrupts sleep: the cat wakes, not into the hunt.
- **While it plays** the cat is awake or in light sleep, never deep.
- **After.** A full first light phase (30 s) before deep sleep, counted from music's end (the last audible sound plus
  the 5 s hold) or from the cat falling asleep by idle, whichever is later: no sooner than about 35 s after a pause
  and 36 s after the last input. Nothing an Encounter did before resumes.
- **Off by default and capability-gated.** Where the platform can't capture (macOS before 14.2, Windows before build
  20348, a refused permission), the option is unavailable or hears nothing; activation failure fails closed, with no
  fallback to capturing the whole system's sound. With it off, everything behaves exactly as without music. The app's
  minimum OS doesn't change.
- **Reduce motion**: no nodding; music still keeps the cat out of deep sleep.

## 5. The stage

What every Encounter shares, whatever its choreography. 5.1–5.4 were written for guests that stay a while (state
triggers); each says how a Scripted Encounter differs.

### 5.1 Perch

The perch line is the top edge of the window (cat-local `y = 72`, the corner the cat lies on). The choreography
defines where to put its guest along that line and how much room it needs. Each build reuses the cat's overlay and
frame loop. Along the perch line, the guest's footprint stays within the available window edge and screen work area.

A perch **fits** when there is room for the closest position the choreography needs. While none fits (the cat is
hidden, for example by a full-screen window, or the window is too narrow), the guest is hidden, nothing is asked of
the cat, and the choreography pauses. When the perch changes, the guest keeps its distance, clamped to the new room.

A Scripted Encounter has no home position: its perch fits while the cat is shown. Losing it cancels the Encounter
(5.4).

### 5.2 Pauses

Screen sleep or session lock: pause. On wake, read the signals first. Timers count only active time, so missed loops
are never replayed. A Scripted Encounter is short and is not resumed: screen sleep or session lock cancels it (5.4).

### 5.3 Reduce motion

With the system's reduce-motion setting on, the guest is shown still, nothing is asked of the cat, and it leaves at
once. No idle rolls (3.3). No Scripted Encounter starts, and one under way is cancelled (5.4). The switches in the
window keep their settings.

### 5.4 Ending

When the trigger becomes `absent`, or the Encounter is switched off: cancel whatever the choreography is doing and
`release()`; the cat picks up its life from real input. The guest leaves the way its choreography says; when the
Encounter is switched off, or under reduce motion, it vanishes at once. A match while it is leaving brings it back
(3.2).

A Scripted Encounter ends when its timeline does (3.6). It is **cancelled** at once, the Asset gone and `release()`
asked in the same frame, when the cat is hidden, the screen sleeps, the session locks, reduce motion turns on, or the
Encounter is switched off, removed or updated (6.2). Nothing of it carries on afterwards: no late cues, no Asset left
drawn, no timer left running.

### 5.5 One at a time

One Encounter holds the stage at a time, from its entrance until it has fully left: a guest leaving still holds it.
The first to start keeps it; nothing pre-empts it.

An Encounter **can start** when the stage is free, the cat is shown, the screen is awake, the session unlocked and
reduce motion off.

- **Events** (3.2.1) that arrive when one can't start are dropped, never queued or replayed later.
- **States** wait: a signal or an idle roll that becomes due while the stage is taken is looked at again once it is
  free (an idle roll only happens while the stage is free, 3.3).
- **Several enabled Encounters on the same event**: one plays, chosen by a fixed order: built-ins first, then
  imported ones by `id`. Nothing is random and nothing alternates.
- **Real input** keeps its priority over every request (4.2), whatever is on stage.

## 6. Settings and window

### 6.1 Settings

Each Encounter has its own switch. Whether it is on is kept on this computer, never in its file.

| | macOS | Windows |
| --- | --- | --- |
| Crab | `UserDefaults` key `encounters`, Bool, default `false` | `meltycat-encounters.txt` next to the exe, `on` / `off`, missing means `off` |
| Every other Encounter | `UserDefaults` key `encounterEnabled`, a dictionary of `id` to Bool; missing means off | `meltycat-encounters-enabled.txt` next to the exe: the `id`s that are on, one per line; missing means none. Written to a `.tmp` beside it, then moved over it. |
| Imported files | `~/Library/Application Support/meltycat/encounters/<id>.meltyencounter` | `%APPDATA%\meltycat\encounters\<id>.meltyencounter` |

**Migration from v0.3.** The crab keeps v0.3's storage, so v0.3's one Encounters switch becomes the crab's switch as
it stands, on or off, with nothing to convert. The Paper Ball starts off. Nothing else carried over: v0.3 had no
imports.

**The library.** A build lists the imported folder at start and after every change it makes. A file is listed only
if it passes the check (3.7) and its `id` matches its name; anything else there is skipped and left alone. Built-ins
come from the build itself and can't be removed or replaced.

**File type.** `.meltyencounter` is registered as **meltycat encounter**, a JSON document MeltyCat opens: on macOS
the exported type `io.github.viztopia.meltycat.encounter` (conforming to `public.json`), on Windows the ProgID
`meltycat.encounter`, registered as the skins' `.meltycat` is. Opening such a file, by double-clicking it or dropping
it on the app, opens the Encounters window and imports it (6.2).

### 6.2 Import, update, try and remove

- **Import.** By "Choose File…" (`.meltyencounter` files), by dropping a file on the window's drop zone, by "Paste"
  (the clipboard's text) or by opening a file (6.1). The file is checked in full (3.7). If it fails, the window shows
  `refused` and the reason, and nothing changes. If it passes and its `id` is new, it is written atomically to the
  imported folder and switched **on**, and the window shows `imported`.
- **Update.** If the `id` is already imported, the window asks `updateConfirm` first. On `update` the new file
  replaces the old one atomically and the switch keeps its state; on `cancel` nothing changes. An update while the
  Encounter is on stage cancels it first (5.4).
- **Built-in ids** (`crab`, `paper-ball`) can't be imported: refused with the reason (3.7).
- **Try.** Plays the Encounter once, now, as its event would, whether it is on or off and whatever its trigger.
  It still needs to be able to start (5.5) and gives way to real input as always; while it can't start, the button
  is greyed out. Scripted Encounters have it, built in or imported. The crab has none.
- **Remove.** Imported Encounters only. The window asks `removeConfirm`; on `remove` the Encounter is cancelled if on
  stage, its file is deleted and its switch forgotten, and the window shows `removed`.

### 6.3 The window

**Menu.** "Encounters…" has a section of its own, right after the skins and "Change Skin…", before the language and
poof settings. It opens the window; it carries no check mark.

**Window**, from the top:

1. `intro`.
2. **The list**, one grouped box with a row per Encounter: built-ins first (Crab, Paper Ball), then imported ones by
   name. Each row has a still picture (the crab drawn by the build's renderer, a vector Asset by its shapes, a
   neutral symbol for an Encounter without one); the name; `builtIn` or `by(author, version)`; the description;
   for an event trigger, what sets it off (`trash`); its switch; and its buttons (6.2). The crab's row also has the
   status below and `copyGuide`.
3. **The drop zone**, the dashed box the skin window also uses, with `dropHint`, "Choose File…" and "Paste" (the
   skin window's own strings). It lights up while a file is dragged over the window.
4. One line for the last import or removal message.

While the window is in front, the cat may perch on its top edge, the one exception to MeltyCat's own windows, so that
Try plays in place.

**Copy Install Guide.** The button puts `GUIDE.md`, bundled with the build, on the clipboard as plain text,
unchanged, and reads `copied` for 2 s. It works with the switch on or off.

**Crab status**, refreshed every reader interval (2 s):

| Line | Shows |
| --- | --- |
| Off | `off` only |
| 1 | `asleep` while a guest is on screen with an idle visit and no signal; `cameWith(tool)` while one is on screen with a signal; `on` otherwise, the guest leaving included |
| 2 | `notHeard` until a valid snapshot has been read; then `heard(tool, when)` for the latest pass that found one, a matching one named first |

Tools show as `Claude Code` (`claude-code`) and `Codex` (`codex`); any other source shows its id. `when` is
`justNow` under a minute, else whole minutes. The time is this computer's, at the reader pass, kept in memory only.
With the crab off, nothing reads the signal directory, the window open or not.

The crab's contract gives `on`, `asleep` and `cameWith`; an Encounter's name and description come from its file.
The window substitutes the tool name for `{tool}` in `cameWith`. The following strings are shared.

| Key | English | 简体中文 |
| --- | --- | --- |
| `menuTitle` | Encounters… | 际遇… |
| `intro` | Little things that happen to your cat on the desktop. Each can be switched on or off. | 小猫在桌面上会遇到的小事。每件可以单独开关。 |
| `builtIn` | Built in | 内置 |
| `by` | {author} · {version} | {author} · {version} |
| `trash` | When you move a file to the Trash (Windows: …to the Recycle Bin) | 把文件移到废纸篓时（Windows：…移到回收站时） |
| `try` | Try | 试一下 |
| `remove` | Remove | 卸载 |
| `removeConfirm` | Remove “{name}”? | 卸载「{name}」？ |
| `removed` | Removed “{name}” | 已卸载「{name}」 |
| `update` | Update | 更新 |
| `cancel` | Cancel | 取消 |
| `updateConfirm` | Update “{name}” to {version}? | 用 {version} 更新「{name}」？ |
| `imported` | Imported “{name}” | 已导入「{name}」 |
| `refused` | Couldn't import | 无法导入 |
| `dropHint` | Drop an encounter file here, or paste its text | 把际遇文件拖到这里，或粘贴它的内容 |
| `copyGuide` | Copy Install Guide | 复制安装指南 |
| `copied` | Copied | 已复制 |
| `off` | Off | 已关闭 |
| `notHeard` | No signal from Claude Code or Codex yet | 还没收到 Claude Code 或 Codex 的信号 |
| `heard` | Last signal from {tool}: {when} | 上次收到 {tool} 的信号：{when} |
| `justNow` | just now | 刚刚 |
| `minutesAgo` | {n} min ago | {n} 分钟前 |

Both builds carry the same translations for the app's other languages. Keys new in v0.4 (`intro` to `dropHint`)
start in English and Simplified Chinese; the other languages show English until they are translated, on both builds
at once.

## 7. Out of scope for v0.4

Wait & Go; Back & Forth or native looks in imported files; more than one Asset, several tracks, scale;
triggers other than `trash`, a signal or idle for anything but the crab (the foreground app; music as a trigger,
4.5); Accessories;
an Encounter directory (Alley) or export button; paw reach; scripts, expressions or third-party code in MeltyCat;
network access, arbitrary file paths or new permissions for an Encounter; automatic adapter installers; skeletal
animation; extra resident services or listening ports. An Encounter never changes real-input state.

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

To be settled for v0.4 and written back here:

- **Trash on macOS** (3.2.1): measured with the prototype on macOS 26.4.1 without Full Disk Access: three moves to
  the Trash each noticed within about 0.3 s, and the folder's link count readable while its listing is refused.
  Checked in the built app on 2026-12-03: several items at once fire once; emptying the Trash and putting items back
  are quiet; opening the Trash window in Finder does not fire. Checked on 2026-12-04 with empty test files moved in
  from Terminal: five moved in one command fire once, and one more 8 s later fires once; after the Mac sleeps and
  wakes nothing fires, and one item moved in 20 s after waking fires once. With reduce motion on, Try is greyed and
  a trashed item doesn't play. A lock during the play was not tested by hand, with the maintainers' approval: the
  build cancels on `com.apple.screenIsLocked` as for reduce motion, and neither cancellation has an automated test.
- **Recycle Bin on Windows** (3.2.1), measured 2026-12-03 on Windows build 26300, x64. A normal user can call
  `SHQueryRecycleBinW` on each lettered fixed drive and use `i64NumItems`. No item is listed, and MeltyCat ignores
  the size field. The four fixed drives on the test machine returned `S_OK`; an invalid root returned
  `0x80070003`. In 40 calls per drive, median latency was 0.10–4.69 ms and p95 was 0.18–5.12 ms. One call
  took 681 ms. The build checks counts on a worker at a 300 ms interval while there is an enabled listener.
  A failed pass emits nothing; a different fixed-drive mask takes a new baseline. Mapped, removable and
  unlettered volumes are outside this implementation's measured scope.
- **Stage above the cat** (3.6), Windows. The ball's centre starts at -150 cat units, so its full box extends
  150 plus half the Asset's diagonal (about 163 units) above the cat's box. The Windows layered surface grows
  upward to the work area boundary and preserves the cat's original position. The native test renders a 150%
  case with 25 pixels of available upward growth,
  checks the scaled landing at (56, 17), and samples the roll beyond a narrow foreground window while preserving
  the monitor's left work-area boundary. It also checks a negative-coordinate monitor rectangle and that overlapping
  vector shapes fade as a single Asset. Win32 accepts the expanded hidden overlay and returns `HTTRANSPARENT`; interactive display and
  click-through cases are checked separately.
- **Windows desktop smoke check**, 2026-12-03. With the v0.3 switch file set to `on`, the test build showed
  the crab on a real Codex signal and disabled Paper Ball's Try while the crab held the stage. The Paper Ball
  switch began off. Opening a fixture with the Windows file association imported and enabled it through the
  same running instance. A version-2 fixture showed the `formatVersion` refusal in the window. The operator
  confirmed one Paper Ball play through Try and one after moving a dummy file to the Recycle Bin.
  The operator then restored that file without a new play, and it returned to its original path.
  Moving three dummy files to the Recycle Bin in one Explorer action also produced exactly one play.
  The operator also confirmed that a second deletion during Paper Ball did not cause a second play or replay.
  A later 30-second Codex command brought the crab into view during a real turn.
  The operator confirmed that deletion with both trash listeners off and re-enabling Paper Ball stayed quiet.
  Manual lock mid-play was skipped with the maintainer's approval. The automated stage test covers
  cancellation and verifies that blocked playback does not resume.
  On 2026-12-04 the operator confirmed in Windows Try that the revised bounce continued smoothly through the apex.
  Moving a disposable file to the Windows Recycle Bin then played the revised bounce once, smoothly.
  Choose File imported and enabled the bounce comparison Encounter at version 1.
  The Windows Update dialog replaced that Encounter with version 2 and preserved its off switch.
  The Windows Remove dialog removed the comparison Encounter and cleared its saved switch.
  Explorer drag and drop imported the Windows QA Encounter and enabled it.
  The operator confirmed that the full drop-zone highlight was clearly visible during a file drag.
  Paste imported the Windows QA Encounter from clipboard JSON and enabled it.
  The operator confirmed that Windows sleep and wake produced no play and the next disposable file triggered one play.
  The operator verified that Win+D hid the cat on the desktop and restoring the windows returned it to a visible perch.
