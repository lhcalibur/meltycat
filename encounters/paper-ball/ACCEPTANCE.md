# Paper Ball acceptance scenarios (v0.4)

Both builds pass these alongside [`../ACCEPTANCE.md`](../ACCEPTANCE.md), recorded the same way. Numbers continue the
root's sequence. Section numbers refer to the root's `CONTRACT.md`.

## Gate 5

34. **The play.** Turn the Paper Ball on, leave the cat awake and move one file to the Trash (Recycle Bin): within
    about half a second the ball drops from above onto the cat's head, the cat braces at it, the ball bounces off to
    the left and keeps moving and turning through the top of the bounce. It rolls away along the ledge and
    fades. The cat watches it before going back to its own life. The timings match `paper-ball.meltyencounter` (root 3.8). Repeat with the cat asleep: it wakes to brace. Repeat with
    the cat near the top of the screen: the ball is cut off at the top of the work area and still lands on the head.
35. **What the Trash fires on** (3.2.1). With the Paper Ball on:
    - starting MeltyCat with items already in the Trash: nothing;
    - one item moved in: one play;
    - several items moved in at once: one play;
    - an item moved in while the ball is still playing, or while the crab is on stage: no second play, then or later;
    - emptying the Trash, putting an item back: nothing;
    - opening the Trash in Finder (Explorer) and looking around: nothing, or if something fires, it is recorded in
      CONTRACT.md section 8;
    - after the computer sleeps and wakes, with nothing new in the Trash: nothing;
    - with every Encounter that uses `trash` switched off: nothing is watched (the build's own diagnostics show no
      watch), and switching one on starts afresh with no play for what is already there.
    Nothing records names or paths: the app's logs and settings hold none.
