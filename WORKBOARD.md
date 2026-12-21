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
| Content batch: ALL 10 ideas code-complete — idea 5 (traveler NPC) pushed, pending on-device test + PR. Handoff notes: `notes.md` | hermes → claude | hermes/perf-3ds (linear superset of v17-batch) | source/main.c, places3d.c/h, wardrobe3d.c/h, scenery.c/h, cave3d.h + docs/ | V1.7.0 |

## Up next (unclaimed)

From the Dec 17 code review (Medium/Low bugs):
- Fishing, Ingredient Crate and Golden Carp ignore backpack space (main.c fishing/crate rewards)
- Treasure chests can't be opened with a full backpack (main.c hitBlockEx)
- Re-killing an old world's final boss gives its key + shards again
- Next-floor preview not reset when loading another save slot
- Idle money can be cheated by changing the console clock
- Golden Lure used up when the fish escapes

## Done

| Item | Agent | Merged in |
|---|---|---|
| Items 55, 56, 57 + code review bugs 1-4 + agent setup | claude | V1.6.0 |
