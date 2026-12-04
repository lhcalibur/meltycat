# Paper Ball (v0.4)

The Encounter that comes with v0.4: throw a file away and a crumpled page drops onto the cat's head, bounces off and
rolls away along the ledge. It is the first Scripted Encounter and the model for imported ones: everything it does is
in its file.

Platform rules are in [`../CONTRACT.md`](../CONTRACT.md), cited here as *root* with their section number. Changing
this folder takes a PR that both sides review, as for the root.

| File | What it is |
| --- | --- |
| `paper-ball.meltyencounter` | The Paper Ball's Encounter file both builds load. Also a template for authors. |
| `CONTRACT.md` | This file |
| `ACCEPTANCE.md` | Its scenarios both builds must pass, numbered in the root's sequence |

## 1. Encounter file

- **Trigger**: event `trash` (root 3.2.1).
- **Asset** `ball`: an 18 × 18 vector page, off-white with a darker fold and grey creases (root 3.4).
- **Choreography**: `scripted` (root 3.6), 3.2 s:

| Time (s) | Ball | Cat |
| --- | --- | --- |
| 0 | Appears 150 units above the cat's box, over its head (56, −150) | — |
| 0 → 0.55 | Falls, speeding up (`in`) and tumbling clockwise to 120°, onto the head (56, 17) | At 0.55, `attend 2`: braces at the ball |
| 0.55 → 0.85 | Bounces up and left. The rise slows and the ball keeps moving left and turning to (28, −12), 30° | |
| 0.85 → 1.25 | Continues left, still turning, and accelerates downward to the ledge (−14, 63), −60° | At 1.35, `attend 1`: keeps watching |
| 1.25 → 2.4 | Rolls left along the ledge, slowing (`out`), to (−110, 63), −707° | |
| 2.4 → 2.8 | Rolls on to (−140, 63), −909°, and fades out | |
| 3.2 | — | `release`: back to its own life |

Across the bounce, intermediate keys every 0.05 s keep horizontal movement and rotation going through the
peak. The rise slows vertically and the fall accelerates vertically.

While it rolls it turns one degree per 8.5 / 57.3 ≈ 0.148 units travelled, the way a ball of radius 8.5 rolls
without slipping. These values were tuned by play-testing on macOS on 2026-12-03, the rotation on 2026-12-04. Any change goes through a shared PR, and
`../files/timelines/paper-ball.json` changes with it.

## 2. Built in

- Off until switched on in the window (root 6.1); it has Try (root 6.2) and can't be removed.
- Its name and description, in all 15 languages, are in its file. Its row shows `trash` as what sets it off.
- An imported file may not use the id `paper-ball` (root 3.7); a copy needs an id of its own.

## 3. Open items

- **Feel on Windows**: the same timings at Windows' frame pacing; the bounce reads as hitting the head.
- **A sleeping cat**: `attend 2` wakes a dozing cat to brace. This felt right in play-testing; whether a sleeping cat
  should only peek instead stays open for later versions.
