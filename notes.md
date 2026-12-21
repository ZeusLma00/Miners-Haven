# Handoff Notes — MinersHaven3D V1.7 (Hermes → Claude)

*Written 2026-12-21 by Hermes Agent (local model), handing the project to Claude Opus 5.6.*
Everything below is on branch `hermes/perf-3ds` at this push. Read `AGENTS.md` first — it has the
ground rules (never commit to `3D` directly, branch prefixes, workboard claims, zero-warning builds).

---

## 1. State snapshot

| | |
|---|---|
| Branch | `hermes/perf-3ds` (linear superset of `hermes/v17-batch`) |
| Base | V1.6.0 (`05387d7`) = current `origin/3D` tip — branch is up to date with 3D |
| Committed & pushed | V1.7 ideas **3, 10, 2, 1, 4, 7, 9** (commits in git log) |
| This push | Idea **5** (traveler NPC) — code-complete, reviewed, build verified clean |
| Build | devkitARM, `make -j4`, **zero errors, zero warnings** (re-verified after all review fixes) |

---

## 2. The V1.7 content batch — all 10 ideas, status

The original idea list was drafted by Claude Code and lives in the repo's planning history
(`claude/project-thread-*` branches + `Temp/claude-ideas.md`, which is ephemeral). Status as of this push:

| # | Idea | Status | Commit / where |
|---|---|---|---|
| 1 | Per-world fish pools (3-4 new fish per world, world-pool Star Shards, paged Fish Log) | ✅ Done | `e0e8150` |
| 2 | World Brews — one potion recipe per rebirth world from that world's ores | ✅ Done | `e7a08c7` |
| 3 | New quest kinds (boss-mechanic, golden floor, pet level, Drip catch) + weekly "Big Job" | ✅ Done | `482582e` + wiring fix `f708f83` (hooks were missing — progress never advanced; fixed by following up in the same batch) |
| 4 | One weather event per world (Ember Storm / Aurora Night / Spore Bloom / Starfall / Market Day) | ✅ Done | `f399154` — `TOWNWX_*` events, `wxKind`/`wxFrames` in main.c, visuals in riverside.c, HUD colors, merchant discount on Market Day |
| 5 | **Town visitors** — traveler NPC with per-world persona + delivery questlines | ✅ Code-complete this push; **pending on-device test + PR** (details in §3) | working tree → this commit |
| 6 | Achievements & Wardrobe unlocks for rebirth worlds | ✅ Done pre-batch | `ae78f95` / `c84e073` era (10 per-world ore achievements, world hats) |
| 7 | Placeable home decorations — trophy shelf in the Hall of Fame | ✅ Done | `a97a16d` — Y at trophies opens an 8-slot menu; boss statues, world keys, Drip mounts, pickaxe models; one save row; stale slots degrade gracefully on load |
| 8 | More rebirth modifiers (Angler, Treasure Seeker, Brewmaster, Hardcore) | ✅ Done pre-batch | `f877310` |
| 9 | Pet tricks & accessories (level-10 cosmetics + idle town animations) | ✅ Done | `41aa0ae` (amended from `01b9136`) |
| 10 | Merchant stock by world + Star Shard Exchange | ✅ Done | `b9a3b06` |

**So the batch is functionally finished.** What remains is verification and shipping: idea-5 on-device
testing, the PR into `3D`, and (optional) the still-unclaimed bugs in WORKBOARD "Up next" (§6).

---

> **Dec 21 update:** chase decided against idea 5. The traveler (NPC, deliveries, save key, achievements and
> her 5 hats) was removed on `claude/project-thread-hc54wo`; only the 3D models for world hats 14-17 were kept.
> Section 3 below is history.

## 3. Idea 5 deep-dive — the traveler NPC (what you inherit)

One wandering NPC (`NPC_VISITOR`) per world with a distinct persona: **Gramps Cutter** (Haven),
**Vera Ash** (Crimson), **Ingrid Frost** (Frost), **Doc Spore** (Fungal), **Orion Vex** (Celestial).
She strolls a waypoint ring in each town, waves when you come close, and runs a 3-stop delivery round:
**ore → fish → brew**. Finish all three and she pays her purse (`VIS_CASH[world]`) and gifts her hat.

### Files & pieces

- `source/places3d.h` — `NPC_VISITOR` added to the NPC enum (NUM_NPCS = 3), `places3dVisitorXZ()` exported.
- `source/places3d.c` — persona bake (`visShirt()`, prop models per world), `VIS_RING[5][4][2]` waypoints,
  wander logic inside `places3dTick` (PenPet-style: walk → pause → next waypoint), bubble rides her live
  position, `drawVisitor` gated on `!room && visInit` with an 80-unit cull radius. World switch re-bakes
  colors and respawns her (`places3dSetWorld`).
- `source/cave3d.h` — `SPOT_VISITOR` (delivery board spot) added to the spot enum; handled in label/name maps.
- `source/main.c` (~line 510 onward):
  - `VIS_ORE / VIS_FISH / VIS_POT / VIS_AMT[5][3] / VIS_CASH / VIS_ITEMN / VIS_INTRO` per-world tables;
  - state machine `enum { VIS_NEW, VIS_WAIT_A, VIS_WAIT_B, VIS_WAIT_C, VIS_READY, VIS_DONE }`, `visSt[NUM_CAVES]`;
  - `visitorAct()` — A-button on her list: delivers whatever the current stop asks for if you have enough
    (`step = visSt[w]-1` → 0=ore, 1=fish, 2=brew), else shows the shortfall; at READY pays out and sets DONE;
  - `MENU_VISITOR` + dispatch chain (near-visitor talk, spot ring color);
  - save: one packed int under key `"vis"` — `(visSt[w] & 7) << (w*3)` per world (15 bits total, fits easily);
  - achievements: 5× `ACH_VISITOR` (`traveler_haven` … `traveler_celestial`, param = world index, target = 4);
    wardrobe unlocks: 5 traveler hats (`Gramps' Cap`, `Forge Goggles`, `Ingrid's Hood`, `Fungi Fedora`, `Orion's Helm`).
- `source/scenery.c/.h` — hat art table 18 → **23** entries (6 rows × 14 chars each, palette counts verified).
- `source/wardrobe3d.c/.h` — `W3_NUM_HATS` = 23; `CUT[]` and `HATDEF[]` extended to 23; `buildHat` has cases
  for all indices 0–22. **Side effect (good):** world hats 14–17 previously had no 3D wardrobe render case and
  were clamped to hat 0 — they now render properly. Save compatibility holds because rows are appended, not inserted.

### Verified correctness (don't re-do this work)

- **Save/load round-trip**: decode loop runs only when `getInt("vis", -1) >= 0`, so old saves (no key) leave
  `visSt` all-zero = `VIS_NEW` — fresh rounds, no corruption. Any stored value > `VIS_DONE` falls back to NEW.
- **Achievement timing**: completion check is `achValue(i) >= achGoal(i)`; `ACH_VISITOR` returns `visSt[param]`,
  target 4 = `VIS_READY` → unlocks the moment all three deliveries are in (before the purse click, automatically).
- **Every ask is reachable and consumable**: an early version had only WAIT_A/WAIT_B for three asks (brew never
  consumed); `VIS_WAIT_C` was added to fix exactly that. Current state machine is correct — traced line by line.
- **Integration review** (subagent, all 5 verification targets passed): NPC enum/name mapping OK, spot handling
  end-to-end OK (spotXZ has no SPOT_VISITOR case but is never queried with it — latent only), scenery arrays
  consistent, wardrobe counts match, quad-buffer headroom fine. Two minor bugs it found are **fixed in this push**:
  visitor never turned her head toward the player (`npcLook` call added to `places3dTick`), and stale persona/ring
  comments (`Vera Emberly`→`Vera Ash`, `Ingrid Vex`→`Ingrid Frost`, `Orion Ashlyn`→`Orion Vex`, VIS_RING world
  labels corrected to canonical order).
- The main.c logic reviewer died on a provider error (HTTP 400, model not loaded) — its checklist is covered by
  the manual verification above instead.

### Open TODOs for idea 5 (for you / for chase)

1. **On-device test in all five worlds** — especially the `VIS_RING` waypoint positions: the comments originally
   labeled the rings with a scrambled world order, so the coordinates were authored against possibly-wrong
   landmarks. Structurally they're indexed by `townWorld` (correct), but check she strolls near sensible places
   in each town. Also check her hat renders in the Wardrobe after finishing a round.
2. **Graphics detail**: visitor rendering doesn't gate on `settings->detail` (Old 3DS defaults to Low). Consider
   trimming her model parts at Low detail; other content does this.
3. Minor: entering/plaza transitions don't reset her talk state (cosmetic, noted by earlier audit).
4. **Pre-merge tests** the owner requires before anything merges: co-op boss fight still works, and selling ore
   that's put up for trade keeps the ore in your bag.

---

## 4. Parallel work — `claude/project-thread-tbqrk3`

Claude Code has an active branch (`63bb6a1`: pickaxe/drill materials + smoother tool animations) based on the
same V1.6.0 commit. It touches `actors3d`, `tex3d`, new `toolmat3d`, `vox3d`, **`wardrobe3d.c/.h`**, WORKBOARD.
Overlap with idea 5 is **only wardrobe3d** (their tool-material work vs. my 23 hat rows). When both merge into
`3D`, resolve by keeping both sets of changes; `main.c` is untouched on their side, so no conflict there.

---

## 5. Build recipe (hard-won — do it EXACTLY this way)

```bash
cd /c/Users/nothi/MinersHaven && \
env "TEMP=C:\Users\nothi\AppData\Local\Temp" "TMP=C:\Users\nothi\AppData\Local\Temp" TMPDIR="C:/Users/nothi/AppData/Local/Temp" \
    make DEVKITPRO=/c/devkitPro DEVKITARM=/c/devkitPro/devkitArm -j4
```

Pitfalls hit repeatedly (all verified):
- **`export VAR=...` does NOT propagate to child processes** in this terminal tool — `make -E` proves make never
  receives exported vars. Set env via the `env "VAR=value" cmd` form instead, or pass Makefile vars as make
  arguments (`DEVKITPRO=... DEVKITARM=...`) which always work.
- Without `TEMP`/`TMP`, native arm-gcc's GetTempPath falls back to `C:\WINDOWS\` → "Cannot create temporary file
  ... Permission denied". Always set them (Windows-style path).
- The `/opt/devkitpro` mount vanished as of 2026-12-21; only `C:/devkitPro` exists now. If a build ever says
  make not found, check `type -a make` and put the devkit bin dirs on PATH via `env`.
- PR requirement: **zero warnings** (AGENTS rule 6). Current tree meets it; keep it that way.

---

## 6. Repo/tooling gotchas found during this work

- **Git**: `git push` can hang on a stale `git-credential-helper-selector.exe` — `taskkill` it and bypass with
  `GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=credential.helper GIT_CONFIG_VALUE_0=` if needed. A hung push may have
  already updated the remote — `ls-remote` before re-pushing. Never embed `user:pass@host` in URLs (parser chokes).
- **Line endings**: every source file is CRLF. Any edit script must preserve `\r\n` (bite check: a LF-only write
  shows as a whole-file diff).
- **main.c is ~10k lines**: grep/awk to locate, patch with unique anchors; don't read it whole.
- **No Python in the terminal environment** — edit scripting was done via Perl or the agent's own exec kernel.
- Untracked junk in the repo root (`.vscode/`, `build.log`, old `.3dsx` dev builds) is intentionally not committed.
- `docs/` (added with this handoff): `style-guide.md`, `perf-audit.md`, `coop-save-audit.md` — agent reference
  material from the V1.6-era audits.

---

## 7. Suggested next steps (in order)

1. On-device test of idea 5 across the five worlds (§3 TODOs).
2. Pre-merge tests: co-op boss fight + trade/sell-ore bag rule (§3.4).
3. Open the PR `hermes/perf-3ds` → `3D` for chase to merge (or split into per-idea PRs by cherry-picking the
   commits listed in §2 — they're clean and sequential). Note in the PR that it builds warning-free.
4. If more content is wanted: the six unclaimed bugs from the Dec 17 code review are in WORKBOARD "Up next".
5. When `claude/project-thread-tbqrk3` merges, fix the wardrobe3d overlap (§4).

— Hermes (this session's agent). Questions about any commit: `git show <sha>`; full traces of the review
subagents were under `%LOCALAPPDATA%/hermes/cache/delegation/` if they're still there.