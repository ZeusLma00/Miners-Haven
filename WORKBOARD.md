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
| Lag log: a Debug tab in Settings that saves what every frame was spent on (debug builds) | claude | `claude/project-thread-wujypy` | `laglog.c/.h` (new), `settings.c`, `main.c`, `cave3d.c`, `gfx3d.c` | Dec 24 |
| V1.8.3: refresh of all 45 cave types (walls, animations, glints) | claude | `claude/project-thread-rhr8be` | `blockart.c`, `blockart_data.c`, `wall3d.c`, `tools/cavefinish.py`, `tools/cavewalls.py`, `tools/blockart_gen.py` | Dec 24 |
| V1.8.3: 2 FPS in the plaza (the town was rebuilt every frame when memory was too broken up) | claude | claude/project-thread-1lemse | mesh3d.c, cave3d.c | Dec 24 |
| Crosshair color setting (V1.8.3) | claude | claude/project-thread-9oaroc | settings.c/.h, main.c (crosshair drawing) | Dec 24 2026 |
| V1.8.3: solid 3D "PETS" signpost and WARDROBE sign | claude | `claude/project-thread-giiwb1` | `petcorner3d.c`, `places3d.c` | Dec 24 |
| A plaza floor of its own for every world (for V1.8.3) | claude | `claude/project-thread-k34org` | plaza3d*.c (new), cave3d.c, gfx3d.c, mesh3d.c, deco3d.c, celdeco3d.c, petcorner3d.c | Dec 24 |
| Gem Cutter: Perfect gems in every pickaxe and drill recipe (for V1.8.3) | claude | `claude/project-thread-884h22` | `main.c`, `gemcutter.h`, `gemcut_menu.h`, `bldg3d.c`, `shopkeep3d.c`, `places3d.c`, `cave3d.c`, `sound.c`, `net.h` | Dec 24 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| V1.8.2: new cave entrances, outside buildings, Shop interiors, Pet Corners, both portals, rebirth explosion, world keys, clothes and hats per world; Cave Map tab, new Bag tab, faster Mine Cart without teleport buttons, own controls + brightness + saturation + head bobbing, working post lights, plaza lag, cart selling after a world switch, Fungal mushroom colors | claude | V1.8.2 |
| V1.8.1: the UI redesign on the shared menu kit (every menu, top screen, Bag, bottom screen, fishing), in-game updates + patch notes screen, battery meter, seamless cave walls + lead-in floors + finale caves, 7 crack stages, Celestial decorations, smaller town boards, HOME Menu icon / banner / jingle, choppy characters + deco detail + stereo particle fixes, pickaxe skins removed | claude | V1.8.1 |
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
