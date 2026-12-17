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
| Code review bugs 1-4 + agent setup | claude | claude/project-thread-n5ylx7 | main.c, coop.c, net.c, Makefile, AGENTS.md | 2026-12-17 |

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
