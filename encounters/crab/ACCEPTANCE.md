# Crab acceptance scenarios (v0.3)

Both builds pass these alongside [`../ACCEPTANCE.md`](../ACCEPTANCE.md), recorded the same way. Numbers continue the
root's sequence, so earlier references hold. "Fixture" means `crab.scene.json` unchanged unless a scenario says
otherwise. Section numbers refer to this folder's `CONTRACT.md`.

## Gate 2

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

## Gate 3

16. **Data-only tuning.** Halve `approachSpeed` and `dashSpeed` and change nothing else: the crab's moving time over
    the same distance doubles (peeks and hesitations not counted), and the cat still springs up only once the crab is
    beside it. Then change only the peek, pause and dash values to make a timid crab (long hesitations, no dashes) and
    a bold one (short hesitations, frequent dashes). Both platforms show the same rhythm from the same file. Needing
    to touch Swift or C++ timing to get there means the boundary is wrong.
