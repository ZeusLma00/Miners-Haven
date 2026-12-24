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
| Audit fixes, 3D memory + hats: R1 X1 A4 I2 I4 A1 | claude | `claude/audit-fixes-memory` | gfx3d.c, entrance3d.c, petcorner3d.c, trophy3d.c, shoprooms3d.c, wardrobe3d.c | Dec 24 |
| Audit fixes, save + co-op + network: N1 C1-C8 C10 F4 F5 M1 M6 R4 X2 | claude | `claude/audit-fixes-saves` | coop.c, net.c, main.c, title.c | Dec 24 |

## Up next (unclaimed)

Nothing listed. Ask chase.

## Done

| Item | Agent | Merged in |
|---|---|---|
| V1.8.3 so far (in `3D`, not released yet): Gem Cutter + Perfect gems in every tool recipe, a plaza floor per world, all 45 cave types refreshed, crosshair colors, solid PETS + WARDROBE signs, the 2 FPS in town fix, the lag log | claude | V1.8.3 |
| V1.8.2: new cave entrances, outside buildings, Shop interiors, Pet Corners, both portals, rebirth explosion, world keys, clothes and hats per world; Cave Map tab, new Bag tab, faster Mine Cart without teleport buttons, own controls + brightness + saturation + head bobbing, working post lights, plaza lag, cart selling after a world switch, Fungal mushroom colors | claude | V1.8.2 |
| V1.8.1: the UI redesign on the shared menu kit (every menu, top screen, Bag, bottom screen, fishing), in-game updates + patch notes screen, battery meter, seamless cave walls + lead-in floors + finale caves, 7 crack stages, Celestial decorations, smaller town boards, HOME Menu icon / banner / jingle, choppy characters + deco detail + stereo particle fixes, pickaxe skins removed | claude | V1.8.1 |
| V1.7 idea batch (1-4, 6-10): per-world fish, World Brews, new quests + the weekly Big Job, a weather event per world, Trophy Walk, rebirth-world achievements + unlocks, rebirth modifiers, pet Style, Merchant stock by world. Idea 5 (traveler) dropped by chase | hermes, then claude | V1.8.0 |
| Tool materials + new pickaxe / drill animations | claude | V1.8.0 |
| Bug hunt (with the rest of the Dec 17 review list) + performance pass | claude | V1.8.0 |
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
