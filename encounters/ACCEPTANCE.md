# Encounters acceptance scenarios (v0.3)

Both builds pass the same scenarios. Each gate is passed on each platform separately and recorded in that
platform's PR: what was run, on which machine, and the result. Rhythm must match between platforms; pixels need not.
"Fixture" means `crab.scene.json` unchanged unless a scenario says otherwise. Section numbers refer to `CONTRACT.md`.

## Gate 1: core refactor, Encounters off

1. **Nothing changed with Encounters off.** On the same machine and skin, compare with v0.2.1: watching the cursor,
   falling asleep after 6 s idle, waking, petting (onset, hearts and notes), hunting levels 1, 2 and 3 and their
   release times, poof modes, skins (including a missing-paw skin), tray/menu items, and frame pacing at rest.
   Existing tests (`macos/test.sh`, `tests/*.cpp`) and golden poses still pass.
2. **Shared ability by test request.** With a test-only `attend(1)` and `attend(2)` towards a fixed point beside
   the cat (no Scene, no signals), the cat looks there and shows level 1 then the full level-2 brace;
   `bracedAtGuest` turns true only once the brace is fully shown. `release()` returns it to default behaviour.
3. **Real input stays real.** During a test `attend(1)`, a slow sweep doesn't take the cat; the existing level-1
   shake does, and its timing matches v0.2.1 from a standing start. Hunting levels 2 and 3 still build from real
   input alone.
4. **Adapter feasibility recorded** (Track A): the event sequence of a real turn, waiting for approval, resuming,
   finishing with the chat still open, cancelling, two sessions at once, and a force quit, for Claude Code on the
   Mac and local Codex in the ChatGPT App on Windows. Results go into CONTRACT.md section 8.

## Gate 2: minimal choreography with the fixture

5. **Replays.** A unit test feeds every file in `replays/` to the reader and trigger and checks each `expect`.
   On Windows a second test runs an adapter writing, replacing and deleting snapshots in a tight loop while the
   reader polls: the reader never sees a partial file, and no write is reported as done that didn't happen.
6. **Full loop.** With one hand-written `working` snapshot: the crab walks in, the cat looks at it at level 1; it
   waits, approaches, the cat braces (level 2) only as it arrives, it holds about `reactSeconds`, backs off, the cat
   returns to level 1, it settles and waits again. Watch three loops; each wait is a fresh draw from
   `waitSeconds`.
7. **The player takes the cat**, once during the approach and once during the retreat: ordinary mouse movement
   first (the cat stays on the crab), then the level-1 shake (the cat follows the cursor). Slow the mouse: the cat
   keeps following. Stop: after about `returnStillSeconds` the cat looks back. During the approach the crab stopped
   while the cat was away and moves on about `resumeSeconds` after it returns; during the retreat it kept going.
8. **The player takes the cat while the crab is near**: the cat leaves its brace for the cursor, the crab holds;
   when the cat looks back it braces again and the crab then retreats.
9. **Petting and hunting with a guest.** Petting works and wins over the crab; hunting levels 2 and 3 still build
   from real input; afterwards the cat returns to the crab.
10. **Awake with a guest.** With a guest present and no input for a minute, the cat doesn't fall asleep. A guest
    arriving wakes a sleeping cat.
11. **Two sessions.** Start a second snapshot while the first is present, then remove the first: the crab carries
    on without re-entering. Removing the last one: it leaves after `lingerSeconds`.
12. **Next turn.** Remove the snapshot and write a new one two seconds later: no exit and re-entry.
13. **Cancel paths.** Remove the snapshot during each step (walking in, waiting, approaching, near, retreating,
    settling): after the linger the crab walks out from where it is and the cat picks up its life. Switch
    Encounters off during each step: the crab vanishes at once and the reader stops listing the directory.
14. **Restart.** Quit MeltyCat with a snapshot present and start it again: the crab walks in once.
15. **Without a guest.** Encounters on, empty directory: identical to Gate 1 scenario 1, and no frames are drawn
    beyond what v0.2.1 draws at rest.

## Gate 3: the formal Crab Scene

16. **Data-only tuning.** Halve `approachSpeed` and change nothing else: the cat braces only when the crab really is
    near, and the crab backs off correspondingly later. Then change only the wait, react and retreat values to make
    a timid crab (long waits, quick retreat) and a curious one (short waits, slow retreat). Both platforms show the
    same rhythm from the same file. Needing to touch Swift or C++ timing to get there means the boundary is wrong.

## Gate 4: real adapters and release

17. **Real turns.** With the adapter installed: start, wait for approval, resume, finish (chat still open), cancel,
    two sessions at once, force quit then let the TTL expire, restart MeltyCat mid-turn. The crab is present exactly
    while a turn runs (plus linger, plus TTL after a crash). An adapter failure never delays or breaks the tool.
18. **Desktop.** Switching windows (the crab follows the perch), a window too narrow for `farDistance`, a window
    too narrow for the crab, multiple displays, display scaling, click-through on the crab, full-screen windows,
    screen sleep and session lock (no catch-up loops on wake), reduce motion (crab static, no approach), redraw at
    rest.
19. **Performance.** Same machine, same skin, 20 minutes each: v0.2.1, Encounters off, Encounters on with no guest,
    guest waiting far, guest moving. Record CPU, memory, wake-ups and entrance latency, and note whether the
    moving guest is distracting after 20 minutes.
20. **Release.** v0.3 ships when both platforms pass Gates 1–4. If local Codex hooks prove unworkable on Windows,
    Windows still passes scenarios 1–16 with hand-written signals, the failure is reported to the maintainer, who
    decides whether to ship. A simulation is never presented as real support.
