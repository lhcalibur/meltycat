# Crab (v0.4)

The Encounter built in since v0.3: while the cat dozes, a crab creeps closer only while the cat's eyes are shut, freezes
when it peeks, and bolts home once it is spotted beside the cat.

Platform rules are in [`../CONTRACT.md`](../CONTRACT.md), cited here as *root* with their section number. Changing
this folder takes a PR that both sides review, as for the root.

| File | What it is |
| --- | --- |
| `crab.meltyencounter` | The Crab's Encounter file both builds load |
| `crab.scene.json` | v0.3's Scene with the same values, kept until both builds read `crab.meltyencounter`; the last platform PR of v0.4 deletes it |
| `CONTRACT.md` | This file: the trigger it uses, pattern `sneak`, the look, the window text |
| `ACCEPTANCE.md` | The crab's scenarios both builds must pass, numbered in the root's sequence |
| `moon.png`, `moon-breath.png`, `moon-pop.png` | Native references for the standing crab, its held breath and the burst (3) |

## 1. Encounter file

`crab.meltyencounter` holds every value; this file says what they mean. The crab comes on a `claude-code` or
`codex` signal in either state, and on idle visits (root 3.2, 3.3). Its one Asset is the native look `crab` (root
3.4), drawn by each platform's renderer (section 3). Its choreography is `back-and-forth` with pattern `sneak`
(root 3.5); the fields below are the ones `sneak` defines, unchanged from v0.3's `crab.scene.json`.

## 2. Pattern `sneak`

A game of grandmother's footsteps: the cat dozes, the crab creeps closer only while the cat's eyes are shut, the cat
peeks now and then, and once the crab is right beside it the cat stares, springs up, and the crab bolts home. All
fields are required. Distances are cat units, speeds cat units per second, times seconds; a pair is a range drawn
uniformly each time it is used.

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

Fixed for Sneak: walking in or out goes at `2 × approachSpeed`; a new guest holds still 1 s after it
appears; the run home reaches full speed within 0.12 s and brakes evenly over its last 40 units, never slower than
3, to stop right at home; after the watch at home the cat spends 0.8 s at level 1 and 1 s at level 0 before it
dozes.

### 2.1 Geometry

The crab stands on the perch line (root 5.1), to the cat's left. Distance is the signed horizontal gap from the
crab's right edge to the left edge of the cat's box (cat-local `x = 0`). The overlay extends left to draw it within
the available room. Its footprint is 30 × 18 cat units, so `nearDistance` is at least −30. Home is at `farDistance`;
when there is less room, home moves in. The perch fits (root 5.1) when `nearDistance` fits. Home is placed only once
the perch is known.

### 2.2 At ease

The guest is **at ease** when `catLooking` has been false for `resumeSeconds`, and for at least 1 s after it first
appears. Only an at-ease guest creeps, dashes, counts down to a peek or to the end of its wait, and blinks (3).
`attentionLeft` is the same idea for the cat's attention: it restarts at `resumeSeconds` whenever
`attentionOnGuest` turns false.

### 2.3 Loop

Movement advances with elapsed time, so the rhythm is the same at any frame rate.

| Phase | Asks | What happens |
| --- | --- | --- |
| **Enter** | `doze` | The guest appears at home (2.1); one called back while leaving walks back home at `2 × approachSpeed` while at ease |
| **Wait** | `doze` | Once at ease, waits a drawn `waitSeconds` |
| **Sneak** | `doze`, `peek` | Steps and hesitations: each step is a dash with `dashChance`, else a careful step; a pause follows each. While at ease, `peekEverySeconds` counts down to a peek of `peekSeconds`, asked as `peek`. A peek once begun runs its `peekSeconds` on every active frame: neither its own open eyes nor the player taking the cat pause it. The guest moves only while at ease and not peeking, so a peek freezes it mid-step or mid-dash |
| **Near** | `attend(1)`, then `attend(2)` | At `nearDistance`: `attend(1)` while `stareSeconds` count down (only while the request has the cat), then `attend(2)`. Once `bracedAtGuest` has been seen and has held for `reactSeconds`, go on; with `reactSeconds` 0 the guest still waits for the brace. No timeout |
| **Run home** | `attend(2)` | From standing, full speed, then braking to a stop at home |
| **Watch** | `attend(2)`, `attend(1)`, `attend(0)` | At home, the guest holds still: `settleSeconds` braced, 0.8 s at level 1, 1 s at level 0 |
| back to **Wait** | `doze` | The cat dozes off; the guest waits until at ease again |

A **round** ends when Watch completes, before the next Wait (root 3.3). If the last idle round finishes and the
signal is absent, the crab begins its departure and releases the cat at that boundary.

### 2.4 Interruptions

- **The player takes the cat** (petting, or the hunt shake): the cat's eyes are open, so the guest freezes wherever it
  is, the wait and the countdown to the next peek included; a peek already under way runs out as usual. Once the cat
  dozes again and its eyes stay shut for `resumeSeconds`, the game carries on. While **near**, a cat taken away gets
  `attend(1)` instead of 2 and its stare and brace don't count; once its attention has been back for `resumeSeconds`,
  the stare or `attend(2)` carries on. The **run home** carries on regardless.
- **Reduce motion** (root 5.3): the crab stands still at home.

Perch changes, no perch and pauses follow root 5.1 and 5.2.

### 2.5 Ending

On ending (root 5.4) the crab walks out to the left at `2 × approachSpeed`, fading over the 40 units past home. One
called back while leaving walks back home (2.3, Enter).

## 3. Look

The Terracotta Moon crab in [the standing reference](moon.png), [the held breath](moon-breath.png) and
[the burst](moon-pop.png).
It blinks every 2.5–6 s (a 0.18 s blink), but
only while at ease: never while the cat is looking at it, nor in the `resumeSeconds` after. Its legs step with the
distance it travels, so they are still whenever it is.

**Held breath.** In Sneak, a `peek` starts a watch. After more than 4.0 s of continuous `catLooking`, a bubble appears
and grows using the time beyond the threshold. Closing the eyes before then resets the watch. When `catLooking`
turns false after a bubble appears, its size freezes and it pops over 0.16 s. Leaving Sneak clears it at once.
The bubble affects drawing only.

The bubble is drawn 2.5 times its base radius, which grows as `0.58 + 0.97·tanh(age / 2.9)` plus the strain term.
It grows upwards from where the base-size bubble would sit, so it rises over the crab's head, and its strokes are
1.3 times as thick. It bursts where it is: the fill fades out over the first 0.2 of the pop and the rim over the first
0.35, leaving eight rays spaced evenly all the way round (the first at 22.5°) that fly outwards and fade. Bubble and
burst stay within 9 units above the footprint and 1 unit right of it; only the crab's body is clipped to the
footprint.

## 4. Window text

The Crab's name and description, in all 15 languages, are in `crab.meltyencounter`. Its status text for root 6.3
follows. Both builds carry the same translations for the app's other languages.

| Key | English | 简体中文 |
| --- | --- | --- |
| `on` | On: the crab may come once the cat falls asleep | 已开启：小猫睡着后，螃蟹可能会来 |
| `asleep` | The cat is asleep, and the crab is here | 小猫睡着了，螃蟹来了 |
| `cameWith` | The crab came with {tool} | 螃蟹跟着 {tool} 来了 |

## 5. Open items

- **Rhythm**: the values in `crab.meltyencounter` and the fixed timings in section 2 were tuned by play-testing on
  macOS. Windows checks the same rhythm on its machine in Gate 2; any change goes through a shared PR.
