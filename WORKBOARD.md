# Workboard: who is working on what

Claim an item here BEFORE you start, so two agents never do the same job.
Add your row on your own branch and mention it in your PR; when the PR is
merged into `3D`, move the row to "Done". If a row is already here, pick
something else (or ask chase).

Agents: `claude` (Claude Code, branches `claude/*`), `hermes` (Hermes Agent
with a local model, branches `hermes/*`).

## In progress

| Item | Agent | Branch | Main files touched | Started |
|---|---|---|---|---|
| In-game updates (V1.8.1 item 12) | claude | `claude/project-thread-67z15e` | `update.c`, `updcore.c`, `cacerts.c` (new), `Makefile`, title part of `main.c` | Dec 22 |
| New HOME Menu icon, banner picture, jingle + game-start sound (V1.8.1 item 16) | claude | `claude/project-thread-kd0vv9` | `assets/`, `sound.c`, one line in `title.c`, `playSfx` in `main.c` | Dec 22 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
