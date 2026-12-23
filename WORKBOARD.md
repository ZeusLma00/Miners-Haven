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
| V1.8.2: outside buildings redesigned per world (Market, Shop, Alchemist, Hall of Fame, Quest and Stats Boards, Wardrobe) | claude | claude/project-thread-9ekqbu | bldg3d*.c, cave3d.c, facades.c, gfx3d.c, places3d.c, shops3d.c | Dec 23 |
| V1.8.2: plaza lag, post lights, market day time, max combo note | claude | `claude/project-thread-gljy23` | mesh3d, deco3d, celdeco3d, cave3d, gfx3d, hud, main | Dec 23 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| V1.8.1: the UI redesign on the shared menu kit (every menu, top screen, Bag, bottom screen, fishing), in-game updates + patch notes screen, battery meter, seamless cave walls + lead-in floors + finale caves, 7 crack stages, Celestial decorations, smaller town boards, HOME Menu icon / banner / jingle, choppy characters + deco detail + stereo particle fixes, pickaxe skins removed | claude | V1.8.1 |
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
