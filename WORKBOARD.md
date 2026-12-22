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
| V1.8.1 menus: A opens Worlds + Rebirth, Save and quit asks first, FPS meter debug-only, battery meter, pickaxe skins removed | claude | claude/project-thread-ifouhn | main.c, settings.c, title.c, battery.c, scenery.c, wardrobe3d.c, toolmat3d.c, actors3d.c, net.h, MinersHaven3D.rsf | Dec 22 |
| V1.8.1 bug fixes 1-3: choppy characters in caves, full-detail decorations, fewer plaza particles in stereo 3D | claude | `claude/project-thread-naltks` | mesh3d, vox3d, gfx3d, cave3d, deco3d, trophy3d, wx3d, amb3d, main.c (update3dWorld) | Dec 22 |
| V1.8.1 item 5: Pet Shop path decorations + Shop light post (done, waiting for the V1.8.1 squash) | claude | `claude/project-thread-0wzcxy` | shops3d.c, deco3d.c, wx3d.c | Dec 21 |
| In-game updates (V1.8.1 item 12) | claude | `claude/project-thread-67z15e` | `update.c`, `updcore.c`, `cacerts.c` (new), `Makefile`, title part of `main.c` | Dec 22 |
| V1.8.1 item 14: new menu look (the shared menu kit), title bottom screen, pause, Settings, update screens, co-op lobby. Contains naltks, 0wzcxy, ifouhn and 67z15e; the other UI jobs start from it | claude | `claude/project-thread-ui2qjq` | `ui.c`, `ui_data.c`, `tools/make_ui.py`, `tools/ui_icons.py` (new), `title.c`, `settings.c`, `update.c`, `patchnotes.c`, lobby part of `coop.c`, pause part of `main.c` | Dec 22 |
| V1.8.1 item 11: smaller Stats Board, Quest Board (0.70) and Trophy Hall (0.75) (done, waiting for the V1.8.1 squash) | claude | `claude/project-thread-iw793t` | cave3d.c (PLACED, buildPlaced), places3d.c (boardOnFacade), c3parts.h | Dec 22 |
| V1.8.1 item 14, part 3: Worlds, Rebirth, Stats Board, Trophy Hall, Trophy Walk and Wardrobe menus (on top of ui2qjq and iw793t) | claude | `claude/project-thread-x7hx9s` | those menus in `main.c`, `boards3d.c`, `ui_icons.py`, `make_ui.py` | Dec 22 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
