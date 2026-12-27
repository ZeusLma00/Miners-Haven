# AGENTS.md: working on Miner's Haven 3D

This file is for every AI coding agent working in this repo (Claude Code,
Hermes Agent with a local model, or anything else). Read it before you change
anything. The owner is chase (GitHub `ZeusLma00`); chase has the final say.

## Two (or more) AIs at once: the rules

Several agents can work at the same time as long as they never write to the
same branch and never take the same job.

1. **Never commit to `3D` directly.** `3D` is the shipping branch. Work lands
   there only through a pull request that chase merges (or asks an agent to merge).
2. **Your own branch prefix.**
   - Claude: `claude/<topic>`
   - Hermes / local model: `hermes/<topic>`
   - Start every branch from the latest `origin/3D`:
     `git fetch origin 3D && git checkout -b hermes/<topic> origin/3D`
   - Only push to branches with your own prefix. Never push to, rebase or
     force-push another agent's branch.
3. **Claim the job first** in [WORKBOARD.md](WORKBOARD.md): add a row
   (item, agent, branch, files you expect to touch) in a tiny commit on your
   branch AND mention it in your PR. If an item is already claimed, pick
   another one or ask chase.
4. **Stay small.** One to-do item (or a small group) per branch. Small PRs
   merge cleanly; big ones conflict.
5. **Hot files.** `source/main.c` (~10k lines) and `source/coop.c` are edited
   by almost every feature. Before you open a PR: `git fetch origin 3D &&
   git merge origin/3D`, fix conflicts, rebuild. If two open PRs both touch the
   same function, say so in the PR so chase can merge them one at a time.
6. **Build before you push.** A PR must build with devkitARM with **no
   warnings** (see Build). Say in the PR that you built it.
7. **No secrets in the repo.** No tokens, API keys, `.env`, emulator keys,
   console keys, or personal info. `makerom` / `bannertool` binaries are not
   committed either.

## What the game is

A 3D mining game for the Nintendo 3DS (homebrew), written in C with
libctru + citro2d + citro3d. You walk around a town, go into the cave, break
ore blocks floor by floor, sell ore, buy upgrades, craft tools, fight a boss
every 25th floor, rebirth into new worlds (Haven, Crimson, Frost, Fungal,
Celestial). It has local wireless co-op for 2-4 players.

- Branch `3D` = the current game (this is what gets released).
- Branch `2D` = the older 2D version. Don't change it unless chase asks.

## Code map (`source/`)

| File(s) | What's in it |
|---|---|
| `main.c` | Game state and logic: floors, mining, money, Shop/upgrades, tools (PICKS), pets, quests, rebirth, saving, menus, bottom-screen UI, debug cheats |
| `coop.c/.h`, `net.c/.h` | Co-op: lobby, floor sync, trading, chat, boss votes (`coop.c`); UDS wireless transport with reliable queue (`net.c`). `coop.h` lists the `mhc*` bridge functions main.c exposes to coop.c |
| `coopsave.c/.h` | Where a co-op game is saved: on the host's 3DS, for everyone. The host sends a guest their miner in the lobby, guests send their save text to the host while they play. How it works is at the top of `coopsave.h` |
| `cave3d.c`, `wall3d.c`, `blockart*.c` | Cave floors, living walls, block textures |
| `blockart_data.c` | GENERATED: every cave type's wall, `python3 tools/blockart_gen.py source/blockart_data.c`. The painters are in `tools/blockart_gen.py` + `tools/cavewalls.py`, light and shade + how many glints in `tools/cavefinish.py`; how a wall moves: `FMODE` in `blockart.c`, what floats in the air: `ANIM` in `wall3d.c` |
| `world3d` (`gfx3d.c`, `mesh3d.c`, `tex3d.c`, `vox3d.c`, `*.v.pica`) | 3D renderer, meshes, textures, voxel models, GPU shaders. Town things that never move are baked once: static layer (`buildTownStatic`) and placed models (`deco3dPlaceAll`, `meshModels*`); the lamp posts light both at night by themselves |
| `places3d.c`, `shops3d.c`, `shopkeep3d.c`, `bldg3d.c` + `bldg3d_tex.c` (the outside buildings + their per-world texture sheet), `facades*.c` (the skyline), `deco3d.c`, `celdeco3d.c` (Celestial), `petcorner3d.c` (Willow's Pet Corner, one per world), `amb3d.c` | Town buildings, per-world Shops and keepers, decorations, ambient particles |
| `entrance3d.c/.h` | The cave entrance of each world: painted tiles (own 128 x 128 atlas, `TEX_GATE`), models, what's solid, night light. Baked into the static town layer; only the wheel, lava, star ring and sparks are built per frame |
| `worldsky.c/.h`, `skythings.c`, `worldsky_gpu.c`, `worldsky.v.pica`, `skydome.v.pica`, `skydust.v.pica`, `skyart*.c/.h` | Every world's sky: the painted dome, stars, horizon, sun and moon, what flies or erupts there, how weather events look up there, and what drifts through the air of the town. `worldsky.c` = the colors by the hour (`STYLE`) and what never moves, `skythings.c` = everything that moves (`AIR` = the drifting specks), `worldsky_gpu.c` + the shaders draw it, `tools/worldsky_sw.h` does the same for the PC previews: change both. Its textures (1.5 MB) are only in VRAM, loaded with the world; no room = `worldSkyOn` false and `drawSky3D`'s old sky. Sky pixels are what costs GPU time here: no second layer over the whole screen, and only the part you look at is drawn (`worldSkyArc`). `skyart_<world>.c` + `skyart.h` are GENERATED: `python3 tools/skyart.py <world>` (paints with `tools/skyart_<world>.py`). The two big things that stand round each town are `havenFar` .. `fungalFar` in `deco3d.c` |
| `shard3d.c/.h` | The Star Shard's 3D model, a few flat facets built per frame wherever one floats (Star Exchange barrel, Big Job post, Star Altar). Its pictures have the same cut, change them together: `SHARD` + `SHARD_S` in `tools/ui_icons.py`, `IT_SHARD` in `itemart.c`, `starShape` in `boards3d.c`, the altar on the room map in `scenery.c`. Shard numbers are written in `purple()` |
| `plaza3d.c/.h`, `plaza3d_tex.c`, `plaza3d_rim.c` | The plaza floor of each world: the layout, the painters (one 512 x 256 sheet, `TEX_PLAZA`, whose alpha says what glows at night), and the small models along the border. Baked into the static town layer, nothing per frame. The sheet is painted at a world change: keep the painters quick. Pictures: `tools/plaza3d_preview.sh` |
| `shoprooms3d.c`, `shopkit3d.c`, `shoptex3d.c` | Inside every world's Shop: the rooms, the kit their props are built with (how-to in `shopkit3d.h`) and the 256x256 atlas of materials + pictures. A room is built once over a few black frames when you walk in and kept as a `MeshLayer` (`mesh3d.h`) the GPU draws by itself; only the `live*()` functions run every frame, so moving things go there |
| `actors3d.c`, `wardrobe3d.c`, `pets3d.c` | Player model, Wardrobe outfits, tool models, pets (`hats3d.h` + `outfits3d.h` are part of `wardrobe3d.c`; their materials are `CM_*` in `toolmat3d.h`) |
| `boss3d.c`, `bossmech.c`, `rebmods.c`, `room3d*.c` | Bosses, boss mechanics, rebirth modifiers, Rebirth Room |
| `cart3d.c`, `fish3d*.c`, `riverside.c`, `portals3d.c`, `boards3d.c` | Mine Cart, fishing, Riverside, portals, signs/boards |
| `patchnotes.c` | The one-time patch notes after an update: sorts the GitHub release text into pages (short unindented lines are headings, the lines under them are notes) |
| `update.c`, `updcore.c`, `cacerts.c` | In-game updates: finds the newest GitHub release with a `MinersHaven3D...cia`, downloads, checks and installs it. `tools/update_test.py` tests the checks on a PC |
| `ui.c`, `ui.h`, `ui_data.c` | The menu kit: framed panels, signs, buttons, rows, tabs, switches, icons and title letters in each world's look. Build every menu from it (how-to at the top of `ui.h`). `ui_data.c` is generated: `python3 tools/make_ui.py source/ui_data.c source/ui_data.h`, icons in `tools/ui_icons.py` |
| `upicon.c/.h`, `upicon_data.c` | The pictures of the Shop's upgrades and tabs, a 36 x 36 one for the card and a 16 x 16 one for the list. Painted by `tools/upgrade_icons.py`, one function per upgrade; bake with `cd tools && python3 make_upgrade_icons.py ../source/upicon_data.c ../source/upicon_data.h`. main.c finds each one by its `UP_*` name, so a new upgrade needs a picture there |
| `tutorial.h` | Part of `main.c` (included once): the new player tour (`tutStep`, save key `tut`; a save without it gets no tour), its guide line, the look around town and the Welcome question. Fizzwick the Alchemist is `buildAlch()` in `shopkeep3d.c`, his spot is `NPC_ALCH` in `places3d.c`, his talk is `ALCH_INTRO` in `main.c` |
| `gemcutter.h`, `gemcut_menu.h` | Parts of `main.c` (included once): the Gem Cutter's rules (what a cut takes, grades, the gem pouch, what tools still need) and its menu + cutting game. The recipes are `PICKS[]` in `main.c` (`ing` = raw ore, `gem` = Perfect gems). The building is `gemCutter()` in `bldg3d.c`, Opal is `buildOpal()` in `shopkeep3d.c` |
| `progress_menus.h` | Part of `main.c` (included once): the Worlds, Stats Board, Trophy Hall, Wardrobe and Rebirth Room menus |
| `hud.c/.h` | The top screen while you play: money and Bag plaques, notification cards (the words pick icon and size: `NOTES`), ore pickups flying to the Bag, boss bar, timers, button hints. main.c feeds it through `hudTick` / `hudNote` / `hudGot`; the draw functions change nothing (stereo 3D draws twice) |
| `townart.c`, `townart.h`, `townart_data.c` | The town menus' scenes and portraits (Marketplace scale, Alchemist lab, forge, merchant's wagon, a pen per world, all 15 pets, Willow). The menus themselves are in `main.c` under "The town menus". `townart_data.c` is generated: `cd tools && python3 make_town_ui.py ../source/townart_data.c ../source/townart_data.h` (pictures the pets from their 3D models with `pet_portraits.c`; run it again when a pet model changes) |
| `keyart.c/.h` | The five world keys: one voxel model each, used for the Trophy Walk and for every key picture in the menus (painted at start-up, one size per use) |
| `intro3d.c` | The opening intro and the title in the 3D world: scenes, camera, gold logo, the timeline (`I3_*`). `title.c` has its clock, sounds and bottom screen, `title3d*` in `main.c` loads and draws it. `tools/intro3d_*.c` film it on a PC |
| `title.c`, `saveslots.c`, `settings.c`, `npcui.c`, `font*.c` | Title screen, unlimited save slots (`saves/` and separate `coop/` list), settings, NPC dialogue box, the game font |
| `laglog.c/.h` | The lag log (debug builds only, Settings > Debug): always remembers what each frame of the last 20 s was spent on, and saves it as text in `sdmc:/3ds/MinersHaven3D/lag-logs/`. New drawing work that runs every frame: wrap it in `lagPart()` (how-to in `laglog.h`). Outside debug builds it compiles to nothing |
| `controls.c/.h` | Your own buttons (Settings > Controls). main.c turns the pressed buttons into the actions' usual buttons once a frame (`controlsMap`, only while `worldControls()`); menus keep A / B |
| `sound.c` | Synthesized SFX and music (songs are written as text in code) |
| `blastsfx.c/.h` | The rebirth blast's (and a beaten boss's) sound. The 3DS speakers play next to nothing under about 400 Hz: keep a sound's weight above that. `tools/blastsfx_preview.c` writes it to a .wav |

`tools/` has PC preview programs (render screenshots/sounds on a PC with
gcc) and generators. They're not part of the 3DS build. Old `.3dsx`,
`main(v.N).c` and similar files in the repo root are old snapshots: leave them.

## Build

Needs devkitPro with devkitARM, libctru, citro2d, citro3d, and the packages
`3ds-curl 3ds-mbedtls 3ds-jansson 3ds-zlib` (the Docker image below has them all).

```sh
export DEVKITPRO=/opt/devkitpro
export DEVKITARM=$DEVKITPRO/devkitARM
export PATH=$DEVKITPRO/tools/bin:$DEVKITARM/bin:$PATH
rm -f MinersHaven3D.smdh     # it's tracked in git; remove it or the old description sticks
make -j4                     # -> MinersHaven3D.3dsx (debug build, cheat menu ON)
make cia                     # -> MinersHaven3D.cia (release, cheat menu OFF; needs makerom + bannertool on PATH)
```

- No devkitPro installed? The Docker image `devkitpro/devkitarm` has it
  (`/opt/devkitpro`). If Docker Hub rate-limits, `mirror.gcr.io/devkitpro/devkitarm` works.
- `make cia` compiles a separate release copy in `build-release/` with
  `DEBUG_CHEATS=0`, so the debug `.3dsx` and the `.cia` can't get mixed up.
- The build must have **zero warnings** (chase's devkitARM gcc shows them all).
- You can't run the game in CI. chase tests on a real 3DS and on the Azahar
  emulator. Don't claim something "works in game" unless chase tested it;
  say "builds clean".

### Release file names (chase's rule)
- `.3dsx` = debug only: `3DMH Dev Debug Build Vx.y.z.3dsx`, built with
  `make APP_DESCRIPTION="3DMH Dev Debug Build Vx.y.z"`.
  Published next to the .cia for people who want to debug test; the in-game updater only ever uses the .cia (chase, Dec 21).
- `.cia` = real play: `MinersHaven3D Vx.y.z.cia`, normal description.
- Agents can't publish GitHub Releases; chase does that by hand. Patch notes
  are SLIM: a few short player-facing lines, no technical detail.

## Versioning

- The version lives ONLY in the `Makefile`: `APP_VER_MAJOR/MINOR/MICRO`.
  It feeds the app description, the title-screen text and the CIA version.
  Don't edit the version anywhere else.
- **Don't bump the version on your branch** unless chase asks. Batches of
  work are squashed into one release commit with one bump:
  big feature batches bump MINOR (V1.6.0), small fixes bump MICRO (V1.5.4).
- **The in-game updater depends on this:** the release tag must be the version
  (`v1.8.1`), the attached `.cia`'s name must start with `MinersHaven3D`, and the
  `.cia` must be built from that same version, or players' games will ignore it.
  MICRO stops at 15 and MINOR at 63 (3DS limit).
- Keep the `APP_DESCRIPTION` wording exactly as it is (chase's words).

## Commits and PRs

- Commit messages: a short title line, then a few plain bullet lines on what
  changed for the player. chase likes patch-notes style.
- A batch of work lands on `3D` as ONE squashed commit with a patch-notes
  message (chase's standing routine). Your branch can have several commits;
  they get squashed at merge.
- PR into `3D`. In the PR say: the to-do item numbers, what changed, which
  files, "builds clean with devkitARM, no warnings", and anything chase should
  test on the 3DS (especially co-op).

## Gotchas (learned the hard way)

- **The screens' depth is only 16 bits** (`C2D_CreateScreenTarget`): two faces closer than about 0.1 apart fight (stripes) when they're
  far from the camera. The PC previews don't show it, the Azahar emulator does. Draw decals with a small `C3D_DepthMap` offset.
- **Buttons can be moved by the player:** test the usual button in world code (`KEY_A` = mine / use) and write hints
  with it too (`uiHint` "{A}Mine", never plain text "A: Mine"): both are translated for you. Read `hidKeysDown()`
  yourself and you skip that.
- **Co-op protocol:** if you change any co-op message struct or meaning, bump
  `NET_PROTO_VERSION` in `net.h` (and add a note to its comment) so old and new builds refuse to connect.
- **Co-op ownership:** the host owns the floor. Guests ask for it
  (`M_REQFLOOR`); a guest's own generated floor never counts.
- **Floor size:** floors are 14 wide x 4 tall x 6-8 long (`COLS` 14, `ROWS` 32 = 4 tall x 8 deep). These must
  match `cave3d.h` and `coop.h` (there's a `_Static_assert`).
- **Boss health** is `BOSS_HP_BLOCKS` (2000) normal blocks of the boss ore,
  x3 for a world's final boss. Don't hard-code a different number.
- **Trades:** ore on your side of an open trade is locked (`coopTradeLocked`,
  `invFree()` in main.c). Anything new that sells or spends ore must use
  `invFree()`, not `inventory[]` directly.
- **GPU vertex formats:** the attributes (`AttrInfo_AddLoader`) must add up to exactly the vertex struct's size, no
  unused bytes. A real 3DS freezes at the first draw otherwise, and emulators don't show it (this froze every Shop in V1.8.2).
- **Performance:** Old 3DS is slow. The Shop rooms and town must stay near
  60 FPS. There's a Graphics detail setting; new decorations should respect it.
- **Art detail:** new models must match the detail of the Wardrobe
  characters (`wardrobe3d.c`, 1/28-scale voxels). No flat billboards.
- **Saves:** save compatibility isn't needed yet (chase resets saves each
  build), but co-op saves must stay separate from single-player saves.
- **Co-op guests have no save:** only the host picks one. A guest writes nothing on their own SD card
  (`guestGame` in main.c, `saveSlotPath()` is empty): their save text goes to the host, who keeps it as
  `coop/<save>.guest-<console>.sav`. Something new in `buildSave` works for guests by itself; anything else you
  write to the SD card while playing must skip guests. Message types with bit 0x80 (`NET_PRIVATE`) go to one
  console only and are never passed on.
- **No balance simulations** (bot playthroughs, economy sims) unless chase
  asks for one.
- **Don't edit the README** (chase's rule).
- The 2D game is a separate branch; never mix 3D work into it.
