# Encounters acceptance scenarios (v0.4)

Both builds pass the same scenarios. Each gate is passed on each platform separately and recorded in that
platform's PR: what was run, on which machine, and the result. Rhythm must match between platforms; pixels need not.

These are the platform's scenarios. Each Encounter's own are in its folder, numbered in the same sequence; the
entries below that point there keep their numbers. Shared replay tests supply their own trigger configuration.
Desktop scenarios that need a guest use the [Crab](crab/crab.meltyencounter). "Signal-only" means the Crab without
`trigger.idle`. Gates 1–4 were passed for v0.3 and are run again for v0.4 where Gate 5 says so. Section numbers refer to `CONTRACT.md`.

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
18. **An idle visit** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-3)
19. **Hand-overs** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-3)
20. **The first visit** → [`crab/ACCEPTANCE.md`](crab/ACCEPTANCE.md#gate-3)
21. **Window and pauses.** The crab's status lines (6.3): off, on with nothing heard, an idle visit, a signal visit
    for each tool, minutes since the last signal. With the switch off and the window open, nothing lists the signal
    directory. Reduce motion: no idle visits. Session lock with the screen still lit, and screen sleep: no rolls,
    and the visit and the cooldown hold still.

## Gate 4: real adapters and release

22. **Real turns.** Signal-only, with the adapter installed: start, wait for approval, resume, finish (chat still
    open), cancel, two sessions at once, force quit then let the TTL expire, restart MeltyCat mid-turn. The guest is
    present exactly while a turn runs (plus linger, plus TTL after a crash or a cancel the tool doesn't report). An
    adapter failure never delays or breaks the tool.
    Install it the way people will: "Copy Install Guide" in the window, pasted to the tool in a new session; the
    tool shows the change before making it, and its test passes. Afterwards, its "Remove" steps leave no trace.
23. **Desktop.** Switching windows (the guest follows the perch), a window too narrow for its home, a window too
    narrow for the guest, multiple displays, display scaling, click-through on the guest, full-screen windows, screen
    sleep and session lock (no catch-up loops on wake), reduce motion (guest still, the cat left alone), redraw at
    rest.
24. **Performance.** Same machine, same skin, the session unlocked and left alone, 5 minutes each: v0.2.1, Encounters
    off, and signal-only: Encounters on with no guest, guest waiting far, guest moving. Record CPU, memory, wake-ups
    and entrance latency. A guest that holds still costs about what the cat alone costs.
25. **Release.** v0.3 ships when both platforms pass Gates 1–4, here and in `crab/ACCEPTANCE.md`. If local Codex hooks
    prove unworkable on Windows, Windows still passes scenarios 1–21 with hand-written signals, the failure is
    reported to the maintainer, who decides whether to ship. A simulation is never presented as real support.

## Gate 5: Encounter files and the Paper Ball (v0.4)

26. **Shared files** (3.8). A unit test loads every file in `files/accept/` as an import and checks every file in
    `files/refuse/` is refused, naming the field `files/refuse.json` gives for it. It loads `crab/` and `paper-ball/`
    as built-ins, and samples every file in `files/timelines/` at the listed moments.
27. **Migration** (6.1). Start v0.4 over v0.3 with the switch on: the crab is on and the Paper Ball off. Again with it
    off: both off. The crab passes Gate 2 scenarios 6–14 and Gate 3 scenarios 18–20 again, read from
    `crab.meltyencounter`.
28. **Import** (6.2). Import a file from `files/accept/` each way: "Choose File…", dropping it on the window, "Paste"
    of its text, and opening the file from Finder (Explorer). Each time it is listed with its picture, name,
    author and version, it is on, and the message says so. Then import files from `files/refuse/`: a broken one, one
    with a built-in id, one with `formatVersion` 2. Each is refused with its reason; the list, the switches and the
    Encounter already imported are unchanged, and it still plays.
29. **Update** (6.2). Import a changed file with the same id: the window asks first. Cancel: nothing changes.
    Update: the new version is listed and the switch keeps its state, on and then off. Update while it plays: it is
    cancelled cleanly (33) first.
30. **Remove** (6.2). Remove an imported Encounter while it plays: the window asks, it vanishes at once, its file is
    gone from the imported folder, and importing it again lists it as new and on. Built-ins have no Remove.
31. **Try** (6.2). Try plays an Encounter that is switched off and has had no event. The button is greyed while the
    crab is on stage or leaving, while another Encounter plays, under reduce motion, and while the cat is hidden. The
    cat perches on the Encounters window's top edge and the play happens there. During Try, shaking the mouse takes
    the cat as in Gate 1 scenario 3.
32. **One at a time** (5.5). An event while the crab is on stage is dropped and never plays later. A signal that
    starts while a Scripted Encounter plays brings the crab once it has ended. With the Paper Ball and an imported
    `trash` Encounter both on, the Paper Ball plays, every time.
33. **Cancel** (5.4). While a Scripted Encounter plays: lock the session, let the screen sleep, turn on reduce
    motion, cover the cat with a full-screen window, switch it off. Each time the Asset is gone and the cat released
    in the same frame, nothing plays on afterwards, and once the cause is gone nothing resumes.
34. **The play** → [`paper-ball/ACCEPTANCE.md`](paper-ball/ACCEPTANCE.md#gate-5)
35. **What the Trash fires on** → [`paper-ball/ACCEPTANCE.md`](paper-ball/ACCEPTANCE.md#gate-5)
36. **The imported folder** (6.1). Put files in it by hand: one that fails the check, one whose id doesn't match its
    name, and a file of another type. None is listed, none is deleted or changed, and the window works.
37. **Release.** v0.4 ships when both platforms pass Gate 5, here and in `paper-ball/ACCEPTANCE.md`, and the crab
    regression of scenario 27, with the Trash and Recycle Bin results written into CONTRACT.md section 8. The last
    platform PR deletes `crab/crab.scene.json`.

## Gate 6: Cat Life

Evidence says, for each scenario, whether the AI signal and the music were real or simulated. No exhaustive manual
testing beyond these.

38. **Light sleep** (4.5). Idle 6 s: the cat sleeps lightly, the tail swinging lazily, no Zs. A mouse burst, a key
    pair or petting wakes it.
39. **Deep sleep** (4.5). Idle about 36 s: Zs, the tail at rest, an ear twitch now and then. Mouse travel, a key pair
    and switching apps only twitch an ear; petting shows hearts and doesn't wake it; shaking to hunt level 1 starts
    the hunt.
40. **The cycle** (4.5). Deep to light shows the stir; the cycle carries on.
41. **A signal visit** (3.2.2). AI working: no crab while the cat is awake or in light sleep; the crab comes once it
    sleeps deeply. Through a visit of several minutes it stays and ordinary mouse and key input never takes over.
    After the signal ends the cat shows its real state.
42. **Shake** (3.2.2). Shake while the crab plays: it freezes, then walks home; the cat hunts; the crab comes back only
    after a new deep sleep.
43. **Idle** (3.3). With no signal: a roll only in deep sleep; an interruption ends the visit and its rounds; the
    cooldown follows normally.
44. **One long visit** (3.2.2). AI working throughout: shake, the crab freezes and leaves, the cat hunts, idles, sleeps
    deeply, the crab returns, then the signal ends and it leaves normally. No stale interruption and no replayed
    event.
45. **Music** (4.5), where the build has music. A song starting wakes a sleeping cat, not into the hunt; a crab on stage
    walks home without freezing; no deep sleep and no crab while it plays; about 35 s after it stops the crab may
    come again.
46. **Paper Ball and music.** The Paper Ball plays while music is audible.
47. **Music unavailable** (4.5). Permission refused or revoked on the current build, or an unsupported OS: no music
    behaviour, the menu says why; with music off, the cat lives exactly as in scenarios 38–44.
48. **Release.** Cat Life ships when both platforms pass Gate 6, and Gates 2, 3 and 5 still pass for the crab and the
    Paper Ball.
