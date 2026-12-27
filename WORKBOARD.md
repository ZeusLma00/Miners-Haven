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
| Celestial World: a deep purple galaxy sky, crystal mountains, new background trees and floating islands, stardust; then a sky, horizon and background of its own for Haven, Crimson, Frost and Fungal too | claude | `claude/project-thread-dss5bq` | `worldsky*.c/.h`, `skythings.c`, `skyart*.c/.h`, `skydome/skydust/worldsky.v.pica` (new; were `celsky*`), `gfx3d.c`, sky colors in `scenery.c`, trees + skyline in `cave3d.c`, `amb3d.c`, `deco3d.c`, `celdeco3d.c`, `tools/skyart*.py` | Dec 27 2026 |
| Town FPS from chase's 11 lag logs, lamp posts that lost their post, trees and lamps missing in Celestial | claude | `claude/project-thread-z0gv4l` | `mesh3d.c`, `gfx3d.c`, `cave3d.c`, `scenery.c` (sky), `boards3d.c`, `trophy3d.c`, `bldg3d.c`, `portals3d.c`, `main.c` (bottom screen) | Dec 27 |
| Rebirth blast: its own camera, brighter fire, no striped walls, new sound (V1.8.3) | claude | `claude/project-thread-2krgmj` | `room3d.c`, `room3d_gpu.c`, `blastsfx.c` (new), `sound.c`, `cave3d.c`, `actors3d.c`, `gfx3d.c`, `main.c` (sound + `startRebirth`) | Dec 27 2026 |
| Star Shards redesigned: one look everywhere (3D model, icons, Big Job board), the Star Altar's menu on the menu kit | claude | `claude/project-thread-krl21w` | `shard3d.c` (new), `wares3d.c`, `bigjob3d.c`, `places3d.c`, `room3d.c`, `boards3d.c`, `itemart.c`, `drawAltar` + `drawRoomHud3` in `main.c`, `tools/ui_icons.py` | Dec 27 2026 |
| Trophies on the Trophy Walk float, glow from below and turn (V1.8.3) | claude | `claude/project-thread-buvh1s` | `trophy3d.c`, `vox3d.c` | Dec 27 |
| Mine Cart stays where the last ride left it | claude | claude/project-thread-tk52y6 | cart3d.c, cave3d.c (c3CanRide), coop.c (status message), main.c | Dec 26 |
| New opening intro in the 3D world (Mine Cart ride, gold logo); plays in full the first time, then a button skips it | claude | `claude/project-thread-eamkc1` | `intro3d.c` (new), `title.c`, `title3d*` in `main.c` | Dec 26 2026 |
| Co-op: Host / Join first, only the host picks a save, guests' progress is kept on the host's 3DS | claude | `claude/project-thread-4muzus` | `coopsave.c` (new), `coop.c`, `net.c`, `saveslots.c`, `title.c`, saving in `main.c` | Dec 25 2026 |
| New pictures for all 32 Shop upgrades and the Shop's tabs, in every world's Shop | claude | `claude/project-thread-n6o6tt` | `upicon.c` (new), `tools/upgrade_icons.py` (new), the Upgrades Shop drawing in `main.c`, `uiSheetTex` in `ui.c` | Dec 26 2026 |
| Small top screen card when a co-op chat message comes in | claude | `claude/project-thread-u412xo` | `hud.c`, small hooks in `coop.c` + `main.c` | Dec 25 |
| New player tutorial: a fresh save offers a tour (Shop, mine, sell, Alchemist, Gem Cutter, then a look around town); Fizzwick the Alchemist to talk to | claude | `claude/project-thread-9yn33l` | `tutorial.h` (new), `main.c`, `shopkeep3d.c`, `places3d.c`, `npcui.c`, `hud.c` | Dec 26 2026 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| Full code audit (`docs/CODE_AUDIT_2026-12.md` on `claude/code-audit`) and its fixes: 44 of 45 bugs in saves, co-op, menus, low memory and art. M7 (updater wait) is still only a guess | claude | V1.8.3 |
| V1.8.3 so far (in `3D`, not released yet): Gem Cutter + Perfect gems in every tool recipe, a plaza floor per world, all 45 cave types refreshed, crosshair colors, solid PETS + WARDROBE signs, the 2 FPS in town fix, the lag log | claude | V1.8.3 |
| V1.8.2: new cave entrances, outside buildings, Shop interiors, Pet Corners, both portals, rebirth explosion, world keys, clothes and hats per world; Cave Map tab, new Bag tab, faster Mine Cart without teleport buttons, own controls + brightness + saturation + head bobbing, working post lights, plaza lag, cart selling after a world switch, Fungal mushroom colors | claude | V1.8.2 |
| V1.8.1: the UI redesign on the shared menu kit (every menu, top screen, Bag, bottom screen, fishing), in-game updates + patch notes screen, battery meter, seamless cave walls + lead-in floors + finale caves, 7 crack stages, Celestial decorations, smaller town boards, HOME Menu icon / banner / jingle, choppy characters + deco detail + stereo particle fixes, pickaxe skins removed | claude | V1.8.1 |
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
