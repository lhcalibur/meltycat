# Encounters acceptance scenarios (v0.3)

Both builds pass the same scenarios. Each gate is passed on each platform separately and recorded in that
platform's PR: what was run, on which machine, and the result. Rhythm must match between platforms; pixels need not.
"Fixture" means `crab.scene.json` unchanged unless a scenario says otherwise. Section numbers refer to `CONTRACT.md`.

## Gate 1: core refactor, Encounters off

1. **Nothing changed with Encounters off.** On the same machine and skin, compare with v0.2.1: watching the cursor,
   falling asleep after 6 s idle, waking, petting (onset, hearts and notes), hunting levels 1, 2 and 3 and their
   release times, poof modes, skins (including a missing-paw skin), tray/menu items, and frame pacing at rest.
   Existing tests (`macos/test.sh`, `tests/*.cpp`) and golden poses still pass.
2. **Shared ability by test request.** With test-only requests towards a fixed point beside the cat (no Scene, no
   signals): `attend(0)` watches without hunting; `attend(1)` shows level 1; `attend(2)` shows the full brace within
   0.19 s, and `bracedAtGuest` turns true only once it is fully shown; `doze` puts the cat to sleep with every paw
   out, and ordinary movement doesn't wake it; `peek` opens the eyes partway with the head, body, tail and ears
   still, and `catLooking` follows the eyes; `release()` returns it to default behaviour.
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
6. **The game.** With one hand-written `working` snapshot, watch three rounds: the crab appears at home and holds
   still; the cat dozes off with every paw out; once its eyes have stayed shut for `resumeSeconds` the crab creeps
   closer in steps, hesitations and the odd dash, and blinks now and then; the cat peeks every few seconds and the
   crab freezes at once, without blinking, until the cat's eyes have been shut for `resumeSeconds` again; beside
   the cat, the cat wakes and stares at level 1, springs into its brace, the crab bolts home, braking to a stop;
   the cat watches it braced, eases down through level 1 and level 0, and dozes off in the same pose as before.
7. **The player takes the cat**, once while the crab creeps and once while it runs home: ordinary mouse movement
   first (the cat stays asleep), then the level-1 shake (the cat wakes and follows the cursor, the creeping crab
   freezes). Slow the mouse: the cat keeps following. Stop: after about `returnStillSeconds` the cat dozes off, and
   `resumeSeconds` after its eyes shut the crab moves on. The run home carries on throughout.
8. **The player takes the cat while the crab is beside it**, during the stare and during the brace: the crab stays
   frozen; when the cat comes back it resumes the stare or the brace, and the crab then bolts.
9. **Petting with a guest.** Petting works and wins over the request; hunting levels 2 and 3 still build from real
   input; afterwards the request applies again.
10. **Real idle under a doze.** Leave the mouse alone through several peeks: the sleeping pose never changes.
11. **Two sessions.** Start a second snapshot while the first is present, then remove the first: the game carries
    on. Removing the last one: the crab leaves after `lingerSeconds`.
12. **Next turn.** Remove the snapshot and write a new one two seconds later: no exit and re-entry.
13. **Cancel paths.** Remove the snapshot during each phase: after the linger the crab walks out to the left from
    where it is and the cat picks up its life. Switch Encounters off during each phase: the crab vanishes at once
    and the reader stops listing the directory.
14. **Restart.** Quit MeltyCat with a snapshot present and start it again: the crab appears at home once.
15. **Without a guest.** Encounters on, empty directory: identical to Gate 1 scenario 1, and no frames are drawn
    beyond what v0.2.1 draws at rest.

## Gate 3: the formal Crab Scene

16. **Data-only tuning.** Halve `approachSpeed` and `dashSpeed` and change nothing else: the crab's moving time over
    the same distance doubles (peeks and hesitations not counted), and the cat still springs up only once the crab is
    beside it. Then change only the peek, pause and dash values to make a timid crab (long hesitations, no dashes) and
    a bold one (short hesitations, frequent dashes). Both platforms show the same rhythm from the same file. Needing
    to touch Swift or C++ timing to get there means the boundary is wrong.
17. **Idle replays.** A unit test feeds every file in `replays/idle/` to the idle trigger and checks each `expect`.
18. **An idle visit.** Turn the switch on in the window, close the window, and leave the computer alone: about 16 s
    later (6 s to fall asleep, 10 s asleep) the crab comes, plays one or two rounds and leaves. Wake the cat with
    real input during a visit: the crab finishes the round under way and leaves. A nudge of the mouse or a single
    key doesn't count.
19. **Hand-overs.** Write a `working` snapshot during an idle visit: the crab carries on without re-entering, and
    stays once its rounds are used up. Remove it: the crab lingers and leaves, and with the cat still asleep it
    doesn't come back before the cooldown ends. A signal arriving as the last round ends, one returning while
    lingering, and one returning while the crab leaves each carry on a single visit.
20. **The first visit.** Turn the switch off and on: the next time the cat has slept `asleepSeconds` the crab comes
    for sure, also if a signal, a cooldown or a missing perch held it back first. Restart the app with the switch
    on: the usual chance.
21. **Window and pauses.** The status lines of section 6: off, on with nothing heard, an idle visit, a signal visit
    for each tool, minutes since the last signal. With the switch off and the window open, nothing lists the signal
    directory. Reduce motion: no idle visits. Session lock with the screen still lit, and screen sleep: no rolls,
    and the visit and the cooldown hold still.

## Gate 4: real adapters and release

22. **Real turns.** With the adapter installed: start, wait for approval, resume, finish (chat still open), cancel,
    two sessions at once, force quit then let the TTL expire, restart MeltyCat mid-turn. The crab is present exactly
    while a turn runs (plus linger, plus TTL after a crash). An adapter failure never delays or breaks the tool.
23. **Desktop.** Switching windows (the crab follows the perch), a window too narrow for `farDistance`, a window
    too narrow for the crab, multiple displays, display scaling, click-through on the crab, full-screen windows,
    screen sleep and session lock (no catch-up loops on wake), reduce motion (crab static, the cat left alone),
    redraw at rest.
24. **Performance.** Same machine, same skin, 20 minutes each: v0.2.1, Encounters off, Encounters on with no guest,
    guest waiting far, guest moving. Record CPU, memory, wake-ups and entrance latency, and note whether the
    moving guest is distracting after 20 minutes.
25. **Release.** v0.3 ships when both platforms pass Gates 1–4. If local Codex hooks prove unworkable on Windows,
    Windows still passes scenarios 1–21 with hand-written signals, the failure is reported to the maintainer, who
    decides whether to ship. A simulation is never presented as real support.
