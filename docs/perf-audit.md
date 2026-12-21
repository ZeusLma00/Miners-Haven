# MinersHaven 3D — CPU Performance Audit

> **Status, V1.8.0 (Claude):** the audit below is Hermes's, written against V1.6.0; its line numbers are old.
> What V1.8.0 did about it, with the drawn picture checked against the old build view by view:
> - Finding 1 + 6: voxel models (`voxDraw`, `VoxQuad`), cave walls (`wallGrid`), town decorations and boxes
>   (`meshBoxSides`) cost far less, and inside the mine nothing past the fog is built (`meshSetFar`).
> - Trophy unlocks repaint one part of the town atlas instead of all of it; autosaves write numbers without printf.
> - Finding 2: checked, the wall art and board uploads are already throttled and small.
> - Whole frame, host instructions (callgrind), High detail, V1.6.0 -> V1.8.0: plaza 2.99M -> 2.08M, mine
>   1.88M -> 1.18M, Hall of Fame 2.27M -> 1.54M, Crimson Shop 2.32M -> about 1.35M.
> - These are PC measurements. V1.6.0's plaza was 18.2 ms on the console, so about 13 ms is expected: confirm
>   with Settings > Show FPS.

Repo: C:/Users/you/MinersHaven, branch `3D` @ `05387d7`. Read-only audit; no code changed.
Evidence: Plaza scene, 32 fps, debug overlay `CPU 18.2 (max 20) ms`, `GPU 0.5 ms` → ~91% of a
16.7 ms frame is CPU (game logic + draw-list/mesh build); GPU is nearly idle. **Every fix below
must target CPU work; freeing GPU has no effect.**

Overlay semantics (verified): `main.c:9466-9512` — "CPU" = smoothed sum of update phase
(`perfUpdMs`, tick delta around the whole update) + draw-list build phase (`drawMs`, measured
after `C3D_FrameBegin`'s vblank wait, so it is real build+submit time). "GPU" = smoothed
`C3D_GetDrawingTime()` only (GSP command execution), i.e. 0.5 ms means the actual GPU draw
is trivial — all cost is CPU-side build/submit/logic. Stereo note: `main.c:8359-8367` calls
`drawTop3DEye()` once per eye when stereo is on, so **all C2D overlay work (outlined glyphs
drawn 5× each) and all 3D submit calls happen twice per frame**.

---

## Findings (ordered by expected impact)

### 1. Static geometry rebuilt every frame — cave chunks & town deco (L, biggest win)
`update3dWorld()` (`main.c:5765-5820`) runs every frame (even with menus open) and calls
`c3Build(&g3, &cam3, ...)` at `main.c:5815`. `c3Build` is in `source/cave3d.c:1705`. Its
sub-builders re-emit geometry that never changes between edits:
- `buildChunkShell()` (`cave3d.c:1147`) — rebuilds wall/ceiling/floor quads for up to 7 chunks
  per frame (window verified: `k0=here-2, k1=here+4` at `cave3d.c:1731`, clamped to `[0,fi]`; the
  build loop rebuilds every visible chunk of the window each frame) via `wallGrid()` (`cave3d.c:1116`), re-lighting every
  face with `lightAt()` (`cave3d.c:739`, includes glow loops with `expf`) and re-computing tints
  (`faceTint()`, `cave3d.c:816`). Per-chunk frustum culling exists, but the whole *build* still
  runs every frame.
- `deco3dBuildPart()` (`deco3d.c:724`) — re-emits all town deco models (trees etc., ~44 props +
  spots) every frame; the only gating is `spotUsable()` (`deco3d.c:632`) and a `meshBoxView()`
  test at `deco3d.c:700` *after* most of the transform math.

The static-bake machinery already exists in `mesh3d.c` (`meshStaticFrame()`, versioned buffers,
`stBake` ~line 285-316) and is used for the town layer — but cave chunks and deco pay full price
every frame.

**Change:** cache chunk shells + deco meshes in VBOs keyed by floor number; mark a chunk dirty on
dig events (the game already tracks grid changes — `fx3d()`/`update()` compare `grid[]`/`hp[]`)
and only rebuild dirty chunks; bake town deco once per world entry. Reuse the `meshStatic*`
version pattern (`gfx3dUpload()` flushes on version change, `gfx3d.c`).
**Effort: L (chunk cache) or M (deco-only first step).**
**Expected impact:** 5-10 ms CPU in mine scenes and several ms in town; frames drop to ~60.
**Measure:** idle-in-plaza FPS/CPU overlay, then FPS while standing still digging — `CPU` ms should
fall from ~18 to single digits; `CPU (max)` should stop clipping at 20.

### 2. Block-art/board uploads — partly throttled already; add off-screen skip (M→S)
**Verified correction:** `blockArtAnimate()` is called every frame (`main.c:6147`), but the active
3DS variant (`blockart.c:690`; the `:614` one compiles only for PC preview tools via `-DSCENERY_PREVIEW`)
delegates to `animateWalls()`, which early-outs unless `frame % 3 == 0` (`blockart.c:552`) — already gated
at ~20 Hz, not per-frame. Per tick it re-sends each changed wall section via `sendWall()` (64×64 pixel
copy + `GSPGPU_FlushDataCache`). `boards3dFeed()` is likewise change-guarded: rows only go to
`gfx3dSetBoardTex()` when text actually changed (`main.c:5812-5907`, merged into the next upload); its
header comment says near-Hall-only, max 2/sec. What's still wasted: all of it fires even when the walls/boards
are off-screen.

**Change:** add an off-screen test before `animateWalls()` / board feeding (`meshBoxView()` on the wall
section or board world position) so looking away costs zero; optionally drop the ~20 Hz wall tick to ~10 Hz
if CPU is still hot. Dirty-row batching already exists via `gfx3dSetBoardTex`'s merge logic — no work needed.
**Effort: S (off-screen skip; throttling already exists).** **Expected impact:** ~0.5-1 ms CPU when looking away from animated walls/boards; removes the per-frame texture-stall risk while facing them.
**Measure:** `CPU` ms while facing the Stats/Quest boards; should drop when boards are off-screen.

### 3. Music synthesis runs unconditionally every frame (S/M)
`audioUpdate()` (`main.c:1547-1560`) is called per frame; `MUSIC_PER_FRAME=2` × `MUSIC_CHUNK=512`
means up to 1024 samples/frame are synthesized by `music_render()` (`sound.c:1648`) →
`musicSample()`, which runs ~3 voices + 2×detuned pads per note (each with `sinf`/`expf`-style math)
per sample. **Crucially, synthesis is not gated on music volume**: setting musicVol to 0 only
changes `ndspChnSetMix` (`main.c:~1528-1543`) — the float DSP still runs full rate. The header
comment at `main.c:1313-1316` acknowledges this design ("~4 ms in one frame every 5-6 frames" for
the old 2048-sample buffers; the current slicing spreads it, but total work is unchanged).

**Change:** early-out when `M.gain == 0 && M.cur < 0` (or musicVol==0 → memset the buffer); or
precompute single-cycle wave tables and replace per-sample `sinf/expf/fmodf` with table lookups.
**Effort: S for the gate, M for tables.** **Expected impact:** ~0.3-1 ms CPU continuously.
**Measure:** drag musicVol to 0 in Settings; `CPU` ms should visibly drop even with the slider at 0.

### 4. Stereo doubles all HUD/overlay work (M)
`drawTop()` (`main.c:8359-8367`) calls `drawTop3DEye(top, -iod)` and, when stereo is on,
`drawTop3DEye(topR, +iod)` again — the *entire* overlay pipeline runs twice per frame. C2D text
in this codebase draws outlined glyphs at 5× cost per glyph (that's why `main.c:9520-9522` bumps
the C3D command buffer to 8×), and overlays include name labels, pops, hints, banners, FPS meter.

**Change options:** (a) render the HUD once into a texture each frame and blit it to both eyes
(one C2D pass instead of two); (b) reduce outlined-text usage — precompute color/tint tables for
static labels; (c) when stereo is off (iod==0), the second call is already skipped, so the default
for low-FPS players should be 3D off.
**Effort: M.** **Expected impact:** ~1-3 ms CPU in menu-heavy scenes (Pickaxes tab was called out
in `main.c:9520`); also reduces C3D submit pressure.
**Measure:** FPS/CPU with stereo slider at max vs 0 while a text-heavy menu is open.

### 5. Per-frame logic that doesn't need to run per frame (S/M)
In `update3dWorld()` (`main.c:5765-5820`) and the update path (`main.c:5998`):
- `places3dTick(&g3)` (`main.c:5811`) — NPC look-at/pet logic, every frame. Throttle to 10-20 Hz;
  NPC motion is imperceptible below ~15 Hz.
- `fishSync3D()` / `fishStateTick` / `fishCam3d()` — sync runs per frame (comment claims cheap);
  tick fish/AI at a lower rate too.
- `sceneryUpdate()` (`main.c:9633`, `:9751`) — day-cycle trig; trivial, leave it, but it must not
  be called twice (it is called in both the title and gameplay paths — verify only one runs per frame).
- `fx3d()` / particle logic and `coopSetLocalPose/Y` (`main.c:5816-5820`) — coop pose packing is
  fine, but ensure co-op net sends are dirty-flagged, not unconditional.
- Precompute color/tint tables (block tints, NPC palettes) instead of per-frame math in the
  builders that remain.

**Effort: S.** **Expected impact:** ~0.5-1 ms combined; mostly removes jitter (`CPU max` spikes).
**Measure:** `CPU (max)` histogram during crowded plaza scenes should smooth out.

### 6. Cull ordering / wasted math before the cull test (S)
Per-quad frustum culling is solid (`meshHidden()`/`codeOf()` out-of-frustum bit codes,
`mesh3d.c:70-123`; box test `meshBoxView()`, `mesh3d.c:103-112`). However builders like
`deco3dBuildPart` run transform/light math before checking visibility; and `buildChunkShell`'s
per-chunk `vis==1` path skips per-quad tests entirely — correct, but any chunk marked visible still
pays full build cost every frame (finding 1). Cheap improvement: hoist box/cull tests to the top of
every builder loop before sin/cos/lighting math. **Effort: S. Measure:** FPS in plaza with many
visible NPCs/props.

---

## 3DS-specific settings — sanity check (mostly already good)
- `C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 8)` (`main.c:9520`) — justified by outlined-text draw counts. Keep.
- Depth test deliberately disabled for HUD text with `GPU_ALWAYS` + color write (`main.c:8217`) — correct, prevents citro2d hiding the world.
- Textures: NEAREST filtering + CLAMP_TO_EDGE (see `gfx3dInit`, `gfx3d.c`) — good for texel snapping.
- VBO double-buffering with `flushedId` version check + cache flush only on change (`gfx3dUpload`) — no redundant GSP sync; `C3D_FrameBegin`'s vblank wait is the only real sync and it's before the draw-phase timer, so `GPU 0.5 ms` is trustworthy.
- No per-frame heap allocations found in the hot path (static buffers + double-buffered VBOs). **Do not introduce per-frame malloc** when implementing finding 1; use fixed-size caches.

## Suggested implementation order
1. Deco/town bake first (S-M, isolates win before touching cave chunks).
2. Music-volume gate (S, near-zero risk).
3. Dirty-chunk caching for `buildChunkShell` (L, biggest payoff).
4. Wall/board off-screen skip (animation is already ~20 Hz gated — see corrected finding #2).
5. HUD single-pass + logic throttles.

Rebuild check: `/c/devkitPro/msys2/usr/bin/bash -c 'cd /c/Users/you/MinersHaven && export DEVKITPRO=/c/devkitPro DEVKITARM=/c/devkitPro/devkitARM PATH="/c/devkitPro/tools/bin:/c/devkitPro/devkitARM/bin:/c/devkitPro/msys2/usr/bin:/usr/bin:/bin" TMPDIR="C:/Users/you/AppData/Local/Temp" TEMP="C:\\Users\\you\\AppData\\Local\\Temp" TMP="C:\\Users\\you\\AppData\\Local\\Temp" && make -j4'` — must stay warning-free (AGENTS.md).

## Notes / open items — both resolved (verified 2026-12-18)
- "7 chunks/frame" CONFIRMED: `c3Build` computes `k0=here-2, k1=here+4` (`cave3d.c:1731`), clamps to
  `[0,fi]`, and its loop (`cave3d.c:1762-1769`) rebuilds every visible chunk in the window each frame;
  only off-screen chunks are skipped — visible ones pay full `buildChunkShell` cost.
- Active `blockArtAnimate` is `blockart.c:690` (the 3DS `#else` branch after `#ifdef SCENERY_PREVIEW`
  at `:601`; the `:614` variant only compiles for PC preview tools). See corrected finding #2.
- Baseline note: this audit ran against `3D` @ `05387d7`. On `hermes/v17-batch`, V1.7 inserts ~165
  lines earlier in `main.c`, so cited main.c line numbers shift down by roughly +160 there; the V1.7
  quest hooks are event-driven and don't change any hot path, so all findings carry over.