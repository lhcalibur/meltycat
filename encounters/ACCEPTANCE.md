# Encounters acceptance scenarios (v0.3)

Both builds pass the same scenarios. Each gate is passed on each platform separately and recorded in that
platform's PR: what was run, on which machine, and the result. Rhythm must match between platforms; pixels need not.

These are the platform's scenarios. Each Encounter's own are in its folder, numbered in the same sequence; the
entries below that point there keep their numbers. "Fixture" means the built-in Scene, `crab/crab.scene.json`,
unchanged unless a scenario says otherwise. "Signal-only" means the fixture without `trigger.idle`, so that only
signals bring the guest. Section numbers refer to `CONTRACT.md`.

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

5. **Replays.** A unit test feeds every file in `replays/` to the reader and to a trigger built from the replay's own
   `trigger`, and checks each `expect`. It runs whether or not any Scene loads.
   On Windows a second test runs an adapter writing, replacing and deleting snapshots in a tight loop while the
   reader polls: the reader never sees a partial file, and no write is reported as done that didn't happen.
6. **The game** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
7. **The player takes the cat** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
8. **The player takes the cat while the crab is beside it** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
9. **Petting with a guest** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
10. **Real idle under a doze** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
11. **Two sessions** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
12. **Next turn** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
13. **Cancel paths** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
14. **Restart** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-2)
15. **Without a guest.** Encounters on, signal-only, empty directory: identical to Gate 1 scenario 1, and no frames
    are drawn beyond what v0.2.1 draws at rest.

## Gate 3: the formal Crab Scene

16. **Data-only tuning** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-3)
17. **Idle replays.** A unit test feeds every file in `replays/idle/` to the idle trigger and checks each `expect`.
18. **An idle visit.** Turn the switch on in the window, close the window, and leave the computer alone: about 16 s
    later (6 s to fall asleep, 10 s asleep) the guest comes, plays one or two rounds and leaves. Wake the cat with
    real input during a visit: the guest finishes the round under way and leaves. A nudge of the mouse or a single
    key doesn't count.
19. **Hand-overs.** Write a `working` snapshot during an idle visit: the guest carries on without re-entering, and
    stays once its rounds are used up. Remove it: the guest lingers and leaves, and with the cat still asleep it
    doesn't come back before the cooldown ends. A signal arriving as the last round ends, one returning while
    lingering, and one returning while the guest leaves each carry on a single visit.
20. **The first visit.** Turn the switch off and on: the next time the cat has slept `asleepSeconds` the guest comes
    for sure, also if a signal, a cooldown or a missing perch held it back first. Restart the app with the switch
    on: the usual chance.
21. **Window and pauses.** The status lines of section 6: off, on with nothing heard, an idle visit, a signal visit
    for each tool, minutes since the last signal. With the switch off and the window open, nothing lists the signal
    directory. Reduce motion: no idle visits. Session lock with the screen still lit, and screen sleep: no rolls,
    and the visit and the cooldown hold still.

## Gate 4: real adapters and release

22. **Real turns.** Signal-only, with the adapter installed: start, wait for approval, resume, finish (chat still
    open), cancel, two sessions at once, force quit then let the TTL expire, restart MeltyCat mid-turn. The guest is
    present exactly while a turn runs (plus linger, plus TTL after a crash). An adapter failure never delays or breaks
    the tool.
23. **Desktop.** Switching windows (the guest follows the perch), a window too narrow for its home, a window too
    narrow for the guest, multiple displays, display scaling, click-through on the guest, full-screen windows, screen
    sleep and session lock (no catch-up loops on wake), reduce motion (guest still, the cat left alone), redraw at
    rest.
24. **Performance.** Same machine, same skin, 20 minutes each: v0.2.1, Encounters off, and signal-only: Encounters on
    with no guest, guest waiting far, guest moving. Record CPU, memory, wake-ups and entrance latency, and note
    whether the moving guest is distracting after 20 minutes.
25. **Release.** v0.3 ships when both platforms pass Gates 1–4, here and in `crab/ACCEPTANCE.md`. If local Codex hooks
    prove unworkable on Windows, Windows still passes scenarios 1–21 with hand-written signals, the failure is
    reported to the maintainer, who decides whether to ship. A simulation is never presented as real support.
