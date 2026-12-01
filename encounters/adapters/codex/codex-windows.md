# Connect Codex on Windows

The crab can visit when the cat falls asleep. To also invite it when you start a local turn in the Codex desktop app, set up this optional hook. Keep `meltycat-codex-adapter.exe` at a fixed path. If you're building from source, `build.cmd` puts it in `build/`.

## Set up

1. Open `codex-hooks.windows.json` beside this guide. Change each `C:/MeltyCat/meltycat-codex-adapter.exe` to the adapter's actual path. Forward slashes work, including in paths with spaces. If the path contains an apostrophe, use two apostrophes there.
2. To use it across your local Codex chats, save the result as `hooks.json` in your Codex home folder (usually `%USERPROFILE%\.codex`). For one project, use `.codex/hooks.json` in the project instead. If the file already contains other hooks, append the new entries to their event lists and keep the existing entries.
3. Open a local Codex chat and review the hook commands when prompted. Approve the commands that point to your copy of the adapter.
4. In MeltyCat, open **Encounters…** and turn it on. Send a message in the local chat and check the Encounters window for **Last signal from Codex** while the turn is running.

The hook runs locally and records the session and turn IDs, whether Codex is working or waiting, and when the signal expires. Your prompts and files stay private. If Codex quits unexpectedly, its last signal expires after 15 minutes.

## Remove

Remove the adapter's entries from each `hooks.json` where you added them. After the local sessions that loaded those entries are closed, delete the adapter executable. If you removed the adapter from every scope, also delete its `codex.*.json` and `.codex.*.json.tmp-*` files from `%LOCALAPPDATA%\meltycat\signals`, and `codex.lock` from `%LOCALAPPDATA%\meltycat\signal-locks`. Keep the other files in those folders.
