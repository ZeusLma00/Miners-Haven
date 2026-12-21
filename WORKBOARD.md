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
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
| V1.7: ideas 4, 7, 9 (weather event per world, trophy shelf, pet tricks + accessories) improved | claude | claude/project-thread-9tk6wf (on top of hermes/perf-3ds) | main.c (weather, trophies, pets page), wx3d*, trophy3d*, amb3d.c, scenery.c, pets3d*, actors3d.c, deco3d* | Dec 21 |
| V1.7: idea 5 (traveler NPC) removed at chase's request; ideas 1, 2, 10 (fish, World Brews, Merchant) improved | claude | claude/project-thread-hc54wo (on top of hermes/perf-3ds) | main.c (fishing, potions, Merchant), fish3d*, places3d.c, new fishart.*, itemart.*, wares3d.* | Dec 21 |
| V1.7: ideas 3, 6, 8 improved: quest kinds + weekly Big Job (post in town), rebirth-world achievements + 4 hats + 4 outfits, rebirth modifiers + Star Altar menu | claude | claude/project-thread-sytl90 (on top of hermes/perf-3ds) | main.c (quests, achievements, Wardrobe, modifiers), wardrobe3d.c, rebmods.c, bossmech.c, boards3d.c, bigjob3d.c, room3d.c | Dec 21 |
| V1.7 content batch by Hermes (ideas 1-4, 6-10). Handoff notes: `notes.md` | hermes -> claude | hermes/perf-3ds | source/ + docs/ | V1.7.0 |
| Tool materials + cleaner pickaxe/drill animations (all 18 crafted tools + the 11 Wardrobe pickaxe skins; previews first) | claude | claude/project-thread-tbqrk3 | source/toolmat3d.c/.h (new), vox3d.c/.h, wardrobe3d.c/.h, actors3d.c, tex3d.c/.h, tools/*preview* (no main.c / coop.c) | Dec 18 |

## Up next (unclaimed)

From the Dec 17 code review (Medium/Low bugs):
- Treasure chests can't be opened with a full backpack (main.c hitBlockEx)
- Re-killing an old world's final boss gives its key + shards again
- Next-floor preview not reset when loading another save slot
- Idle money can be cheated by changing the console clock

## Done

| Item | Agent | Merged in |
|---|---|---|
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
