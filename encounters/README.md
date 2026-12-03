# Encounters

<p align="center"><img src="meltycat-encounters-en.png" width="720" alt="Encounters: a crab visits while your AI works or while the cat naps. It creeps closer, freezes when the cat peeks, and scurries home once spotted."></p>

<p align="center"><a href="meltycat-encounters-zh.png">中文版</a></p>

Encounters are little things that happen to your cat on the desktop. Two come with MeltyCat:

- **Crab.** While your cat sleeps, a crab sometimes sneaks over. It only moves while the cat's eyes are shut and
  freezes the moment the cat peeks. Once it is spotted right beside the cat, the cat springs up and the crab bolts
  home.
- **Paper Ball.** Throw a file away and a crumpled page drops onto the cat's head, bounces off and rolls away.

## Turn them on

In MeltyCat's menu, choose **Encounters…**. Each Encounter has its own switch, and **Try** shows you the Paper Ball
right away. Both are off until you turn them on. If you had the crab on in v0.3, it stays on.

## Let it come while you work with Claude Code or Codex

Connect your AI, and the crab also visits while it works on your request. Two setups are ready: Claude Code on
macOS, and Codex on Windows. For Claude Code on Windows or Codex on macOS, the guide shows your AI how to build one
from these.

1. In the Encounters window, click **Copy Install Guide**. The guide is also [here](GUIDE.md).
2. Give it to Claude Code or Codex and ask it to set things up. It shows you the change before making it.
3. Send it any request in a new session. The window shows when MeltyCat last heard from it.

You can also follow the guide by hand.

## Add more

An Encounter is one small `.meltyencounter` file. Drop it on the Encounters window, or open it, to add it; it is
switched on and listed with who made it. Importing a newer file with the same name updates it. **Remove** takes it
away again. A file is only data: it can draw a shape, move it and ask the cat to look, and nothing more. It can't
run code, read your files or go online.

To make one, give [AI-GUIDE.md](AI-GUIDE.md) to your AI and tell it what you'd like to happen.

## Privacy

For the Paper Ball, MeltyCat only counts how many items are in your Trash, and only while an Encounter that uses it
is on. It never looks at their names or contents.

The crab's connection is a tiny program run by Claude Code or Codex. It writes one small file per session saying only
that it is working on a request. It never writes your prompts, files, paths or tool names. MeltyCat reads that
folder while the switch is on. The adapter keeps its signals on your computer.

## Remove

Turn a switch off to stop that Encounter. To remove the connection, ask your AI to follow the "Remove" steps in
[GUIDE.md](GUIDE.md).
