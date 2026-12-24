# Code audit, December 2026

Bug hunt over every file in `source/`, asked for by chase. Audited version: branch `3D` at
`8723b09` (V1.8.3). All line numbers are from that commit.

**Nothing in the game's code has been changed.** Every fix below is a proposal waiting for chase's OK.
All of this was found by reading the code; none of it was tried on a console.

## Where it stands (session 1)

20 of 147 source files read in full, 18,355 of 116,589 lines. Next: world generation and places.

| | S1 crash / lost save | S2 logic | S3 memory / speed | S4 minor | Total |
|---|---|---|---|---|---|
| Save, co-op, net | 3 | 9 | 1 | 4 | 17 |
| Core | 0 | 1 | 0 | 6 | 7 |
| **So far** | **3** | **10** | **1** | **10** | **24** |

**Fix first:** N1 (co-op may crash on a real 3DS), C1 and C2 (a guest's own floors get replaced by the
host's), C3 (free ore), F1 (a full SD card can destroy a save).

How sure is each one?

- **Read** = the whole path was followed in the code and it does this.
- **Runtime test** = the code looks wrong, but only a console can prove it. The steps are given.
- **Guess** = unverified, look before fixing.

`[co-op/save]` marks a fix in save, co-op or network code: chase reviews that diff closely.

## Save, co-op and network

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S1** N1 Runtime test | `net.c:386-398`, `coop.c:997` | **Co-op may crash on a real 3DS about half a second after it starts.** | `handleFrame` hands messages out straight from the receive buffer. The first one starts at byte 11, an odd address. `coop.c:997` reads money and worth (two 64-bit numbers) from there, and the compiled code uses `ldrd` for it (checked in the V1.8.3 build). A real ARM11 stops with a data abort when `ldrd` gets such an address. Emulators usually don't care. Every console sends this message about twice a second. An older co-op build did run on a real 3DS once, so a test has to settle it. | `[co-op/save]` In `handleFrame`, `memcpy` each message into an 8-byte aligned static buffer and pass that to `handler`. Fixes every message type at once. |
| **S1** F1 Read | `main.c:1974-1980`, `2172-2179`; `saveslots.c:241-252` | **A full SD card can destroy a good save.** | `writeFile` ignores what `fclose` returns. The last part of the file is often only written at `fclose`, so a save can be cut short and still count as OK. `writeSaveFile` then deletes the good save and puts the cut one in its place. Copying a save has the same hole. | `[co-op/save]` `return fclose(f) == 0 && n == len;` in both places. |
| **S1** F2 Read | `saveslots.c:223-229`, `saveslots.h:17` | **With more than 200 saves in one list, New Game can overwrite an existing save.** | The new number is "highest number seen + 1", but only the first 200 files are looked at. Very rare. | `[co-op/save]` In `saveSlotNewId`, keep adding 1 while that file (or its `.tmp`) exists. |
| **S2** C1 Read | `main.c:3867-3870`, `2007`, `3998-4006` | **A guest's own floor in the host's world is replaced by the host's floor, for good.** Works both ways: you can lose floors or skip them. | While you're a guest, `curCave` and `floorNum` are the host's. Every save (at least every 30 s) runs `caveFloor[curCave] = floorNum`. When co-op ends, only the world you were in before is put back. Example: you're in Haven and your Crimson floor is 120. You join a host on Crimson floor 3. Afterwards your Crimson floor is 3. | `[co-op/save]` Remember all of `caveFloor[]` in `mhcSoloSave`, and put it back in `mhcSoloRestore` (unless you were reborn together). |
| **S2** C2 Read | `main.c:11556-11562`, `11449`, `2007-2012` | **A guest who closes the game during co-op keeps the host's world and floor.** Pause > quit, HOME > Close, or an empty battery all do it. | On the way out the game saves first and ends co-op after, so your own floor isn't back yet. `buildSave` writes the host's floor. Loading doesn't check that you unlocked that world, so a new player can wake up in Celestial. | `[co-op/save]` While `coopIsGuest()`, let `buildSave` write the remembered own world and floors (and skip the floor's blocks). That covers crashes and batteries too. Moving `coopExit()` before `saveGame()` only covers a clean quit. |
| **S2** C3 Read | `coop.c:569-585`, `790-802`, `main.c:4390-4440` | **Free ore: an accepted trade survives a rebirth.** | Rebirth empties your bag but leaves the trade open. The finish step takes "what you offered, or what you still have" (now 0) from you and still gives your teammate the full amount. Steps: A offers ore and accepts, everyone is reborn, then B puts up a pet or nothing and accepts. | `[co-op/save]` Call `tradeCancel()` where a group rebirth starts (`coop.c:795` and `1045`). |
| **S2** C4 Runtime test | `coop.c:1474-1492`, `net.c:285`, `502-506` | **Typing in chat for too long can kick you, or end the game if the host types.** | The keyboard stops that console, and the 3-minute grace only covers the time-out. Everyone else's block hits still pile up for it. The list holds 128 messages; when it's full the link is dropped as "too slow". Test: keep the keyboard open for a minute while the others mine with pets out. | `[co-op/save]` While a teammate is typing, don't queue hits for them. They already ask for the whole floor afterwards. |
| **S2** C5 Read, rare | `coop.c:536-540`, `569-571`, `607-632` | **A trade can finish on one side only**, which copies or loses ore or a pet. | You accepted, then change or cancel in the same moment your teammate accepts. They finish with your old "accepted"; your console has already dropped it. The Dec 17 review saw this window too; it's still there. | `[co-op/save]` After you accept, don't allow changes until the other side answers, or add a last "done" message. This changes the protocol, so the version number in `net.h` goes up. |
| **S2** C6 Read | `coop.c:1043-1053` | **"No" can come too late for a group rebirth, or someone is left behind.** | When the go message arrives only "can you rebirth" is checked, not "did you still say yes". Someone who just left the room is reborn anyway. Someone who just fell short on money stays while the rest are reborn. | `[co-op/save]` Let the host send the go only, and check `myReady` before starting. |
| **S2** C7 Read, rare | `coop.c:717-726`, `927-929` | **Damage can be counted twice, or a block comes back, when the floor is sent again.** | A floor that is sent again (a player left, or finished typing) keeps its old number, so hits still on their way are added on top. A block you just broke can come back and give its ore again. | `[co-op/save]` Give every resend a new `floorId`. Hits for the old one are then ignored. |
| **S2** C8 Runtime test | `net.c:23`, `508` | **Opening the HOME Menu or closing the lid for 4 seconds drops you from co-op.** | The game stands still there and sends nothing, and 240 quiet frames count as "gone". Nothing in the game reacts to HOME or sleep (no apt hook). Already in the Dec 17 review. | `[co-op/save]` Tell the others before the pause (an `aptHook`) and use the same grace as the keyboard. The lid may still cut the wireless itself. |
| **S2** C9 Read | `progress_menus.h:337-344`, `main.c:2677-2692` | **"Reset your save" works in the middle of co-op.** | There's no co-op check. If the host does it, everyone is moved to a new Haven floor 1. If a guest does it, their old floor comes back when co-op ends, in an otherwise empty save. | Refuse it while `coopActive()`: "Leave co-op first". |
| **S3** F3 Read | `saveslots.c:200-221`, `main.c:11320-11321` | **The save list reads every save file in full, three times at launch** (twice while starting, once more for the title), and each time the list opens. | Up to 64 KB for each save, one after the other, with the screen frozen. Fine with a few saves, slow with dozens. | `[co-op/save]` At launch only check whether a save exists (`listIds`, no reading). |
| **S4** F4 Read | `main.c:2200`, `2234-2249` | A save that fails while you play says nothing (SD card full or taken out). | The result of `writeSaveFile` is dropped by the save thread. | `[co-op/save]` Keep a "failed" flag and show one toast. |
| **S4** F5 Read | `main.c:2761`, `2783`, `title.c:1043` | A damaged save is overwritten as soon as you open it. | The card does warn "Playing starts fresh", but no copy is kept, so nobody can rescue it later. | `[co-op/save]` Rename the damaged file to `.bad` before the new game is saved. |
| **S4** C10 Read, rare | `coop.c:576-579` | A traded pet can vanish. | If you buy the same pet after you accepted, you keep yours and the one your teammate gave is gone. | `[co-op/save]` Take back your "accepted" when you get a pet that's on the table. |
| **S4** C11 Read | `coop.h:17-20` | Old comment: says every block gives every player its ore. | Since Dec 10 only the player who breaks it gets it. | Fix the comment. |

## Core (main.c, menus, updater, settings, controls, lag log)

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S2** M1 Read | `main.c:2598-2607`, `2123-2130`, `6044-6051` | **A beaten final boss comes back when you reload, with its payout.** | On a world's last floor the boss stays away after you beat it and you dig normal ore. That isn't saved. On load the game finds a boss floor with blocks but no boss, and makes a new floor with the boss on it. Steps: beat the boss on Haven floor 100, dig part of the new floor, go to the title, load. The boss is back and your digging is gone. A guest who comes home to such a floor gets the same (`main.c:3998-4006`). | `[co-op/save]` Save one line, `floor.redig=1`, and keep the saved floor when it's there. |
| **S4** M2 Read | `main.c:8415-8416`, `5506` | The merchant's "Leaves in" time is wrong on a daytime Market Day. | It always counts down to the next day/night change, but on Market Day he leaves when the event ends (4 minutes at most). | Show `wxFrames / 60` when it's Market Day and he isn't also here for the night. |
| **S4** M3 Read | `settings.c:266`, `288` | Changed settings are lost if you close the game from the HOME Menu while Settings is open. | They're only saved by Back / B. | Call `settingsSave()` at shutdown if Settings is open. |
| **S4** M4 Read | `controls.c:48-53`, `91-99` | An action you put on ZL in the release makes the debug build reset all your buttons. | ZL is the cheat menu there, so the check finds it "impossible" and resets everything. Both builds share one settings file, so the next time you save Settings the reset sticks. | In a debug build only move the action that's on ZL. |
| **S4** M5 Read, rare | `main.c:6603-6605` | The Shop's tool rack can show the wrong tools after loading another save. | It only redraws when a number made from tool, world and amount changes, and two different saves can give the same number (amount goes up to 17, but only 8 fit). | Build the number from the owned tools themselves. |
| **S4** M6 Guess | `main.c:6280-6283` | If the host changes world while you're at the Wardrobe, you may end up back in front of it instead of on the plaza. | Closing the Wardrobe puts you back where you stood, after the move. Test: be a guest, open the Wardrobe, let the host switch worlds. | Skip the "back where you stood" step after a world move. |
| **S4** M7 Guess | `update.c:266-271`, `updcore.c:146` | Opening Co-op or quitting could freeze for a few seconds on bad Wi-Fi. | Both wait for the update check to stop. It stops quickly while loading, but maybe not while looking up the address. Test: Wi-Fi with no internet, open Co-op right after launch. | None until a test shows it. |

## Extra compiler warnings

Built in a scratch copy with `-Wextra -Wshadow -Wuninitialized -Wmaybe-uninitialized -Wlogical-op
-Wduplicated-branches -Wduplicated-cond -Wnull-dereference -Wformat-truncation=2` (not committed).
The normal build has zero warnings.

- **No uninitialized variables, no null pointers.**
- **Text that could be cut off** (22, `hud.c`, `ui.c`, `patchnotes.c`, `update.c`, `coop.c`, `main.c`): all of them are
  `snprintf` with the right size, so the worst case is a missing end of a line. No overflow.
- **Same value on both sides of a choice** (16): the ones in `main.c`, `ui.c` and `title.c` do nothing wrong.
  `pets3d.c:295, 629, 711, 818`, `bldg3d.c:357, 714`, `hats3d.h:361` and `fishart.c:309` may be left/right details
  that were meant to mirror. To check when those files are read.
- **Same check twice** (`coop.c:1489`, `main.c:5991`) and **reused names** (18, some inside the 3DS libraries): the ones
  in the files read so far are harmless.

## The Dec 17 review, checked again

- Bugs 1-4 (co-op boss damage, selling traded ore, debug cheats, lost messages): fixed.
- Bugs 5-10 (fish over the bag limit, chests with a full bag, second key from an old boss, floor preview after
  loading, clock trick for idle money, Golden Lure): fixed.
- Still open from its co-op list: the trade race (C5) and the HOME Menu drop (C8).

## Looked wrong, is fine

- Block and boss health can't overflow with 4 players: `main.c:3840` and `3892` cap it.
- Ore on the Gem Cutter's wheel is counted when saving and given back when you leave or change worlds. It can't be used twice.
- Selling, crafting, the cart, potions and gems all respect ore that's locked in a trade.
- The save has room to spare: it can't outgrow its buffer, and an oversized one is refused instead of written.
- The updater checks size, checksum, game id and version before it installs anything.

## Progress

`[x]` = read in full. Line counts in brackets.

**Save / co-op / net (highest risk)** (6 of 6 files)

- [x] `saveslots.c` (266)
- [x] `saveslots.h` (46)
- [x] `coop.c` (2,589)
- [x] `coop.h` (276)
- [x] `net.c` (530)
- [x] `net.h` (75)

**Core** (14 of 15 files)

- [x] `main.c` (11,580)
- [x] `gemcutter.h` (131)
- [x] `gemcut_menu.h` (307)
- [x] `progress_menus.h` (792)
- [x] `update.c` (433)
- [x] `update.h` (33)
- [x] `updcore.c` (226)
- [x] `updcore.h` (48)
- [x] `controls.c` (99)
- [x] `controls.h` (33)
- [x] `laglog.c` (335)
- [x] `laglog.h` (52)
- [x] `settings.c` (455)
- [x] `settings.h` (49)
- [ ] `cacerts.c` (499)

**World generation and places** (0 of 46 files)

- [ ] `cave3d.c` (2,067)
- [ ] `cave3d.h` (233)
- [ ] `c3parts.h` (34)
- [ ] `wall3d.c` (406)
- [ ] `wall3d.h` (29)
- [ ] `blockart.c` (1,003)
- [ ] `blockart.h` (68)
- [ ] `blockart_hd.c` (1,400)
- [ ] `blockart_cracks.c` (366)
- [ ] `blockart_layout.h` (80)
- [ ] `blockart_data.c` (3,762, generated data)
- [ ] `bldg3d.c` (1,626)
- [ ] `bldg3d.h` (56)
- [ ] `bldg3d_tex.c` (635)
- [ ] `townart.c` (90)
- [ ] `townart.h` (35)
- [ ] `townart_data.c` (6,033, generated data)
- [ ] `townart_data.h` (61, generated data)
- [ ] `scenery.c` (4,312)
- [ ] `scenery.h` (138)
- [ ] `room3d.c` (1,660)
- [ ] `room3d.h` (121)
- [ ] `room3d_gpu.c` (166)
- [ ] `room3d_gpu.h` (10)
- [ ] `room3d_tex.c` (473)
- [ ] `plaza3d.c` (126)
- [ ] `plaza3d.h` (50)
- [ ] `plaza3d_rim.c` (139)
- [ ] `plaza3d_tex.c` (1,255)
- [ ] `facades.c` (89)
- [ ] `facades.h` (57)
- [ ] `facades_riv.c` (25)
- [ ] `facades_scn.c` (125)
- [ ] `deco3d.c` (679)
- [ ] `deco3d.h` (29)
- [ ] `celdeco3d.c` (788)
- [ ] `celdeco3d.h` (27)
- [ ] `shroomcaps.h` (18)
- [ ] `amb3d.c` (647)
- [ ] `amb3d.h` (46)
- [ ] `places3d.c` (1,397)
- [ ] `places3d.h` (56)
- [ ] `riverside.c` (475)
- [ ] `riverside.h` (35)
- [ ] `boards3d.c` (812)
- [ ] `boards3d.h` (48)

**Actors, NPCs and bosses** (0 of 20 files)

- [ ] `actors3d.c` (1,216)
- [ ] `actors3d.h` (52)
- [ ] `boss3d.c` (614)
- [ ] `boss3d.h` (24)
- [ ] `bossmech.c` (189)
- [ ] `bossmech.h` (54)
- [ ] `pets3d.c` (2,091)
- [ ] `pets3d.h` (38)
- [ ] `petcorner3d.c` (1,545)
- [ ] `petcorner3d.h` (31)
- [ ] `shopkeep3d.c` (690)
- [ ] `shopkeep3d.h` (29)
- [ ] `npcui.c` (120)
- [ ] `npcui.h` (13)
- [ ] `wardrobe3d.c` (1,142)
- [ ] `wardrobe3d.h` (90)
- [ ] `hats3d.h` (729)
- [ ] `outfits3d.h` (749)
- [ ] `toolmat3d.c` (853)
- [ ] `toolmat3d.h` (41)

**Items and economy** (0 of 23 files)

- [ ] `itemart.c` (228)
- [ ] `itemart.h` (28)
- [ ] `keyart.c` (518)
- [ ] `keyart.h` (37)
- [ ] `wares3d.c` (148)
- [ ] `wares3d.h` (14)
- [ ] `shops3d.c` (253)
- [ ] `shops3d.h` (33)
- [ ] `shoprooms3d.c` (1,916)
- [ ] `shoprooms3d.h` (16)
- [ ] `shopkit3d.c` (335)
- [ ] `shopkit3d.h` (72)
- [ ] `shoptex3d.c` (524)
- [ ] `rebmods.c` (158)
- [ ] `rebmods.h` (35)
- [ ] `battery.c` (69)
- [ ] `battery.h` (5)
- [ ] `patchnotes.c` (297)
- [ ] `patchnotes.h` (23)
- [ ] `bigjob3d.c` (233)
- [ ] `bigjob3d.h` (16)
- [ ] `trophy3d.c` (527)
- [ ] `trophy3d.h` (28)

**Rendering** (0 of 25 files)

- [ ] `gfx3d.c` (695)
- [ ] `gfx3d.h` (54)
- [ ] `mesh3d.c` (840)
- [ ] `mesh3d.h` (176)
- [ ] `vox3d.c` (686)
- [ ] `vox3d.h` (100)
- [ ] `tex3d.c` (418)
- [ ] `tex3d.h` (41)
- [ ] `font.c` (105)
- [ ] `font.h` (26)
- [ ] `font_data.c` (33,304, generated data)
- [ ] `font_data.h` (24, generated data)
- [ ] `hud.c` (366)
- [ ] `hud.h` (36)
- [ ] `ui.c` (593)
- [ ] `ui.h` (110)
- [ ] `ui_data.c` (4,927, generated data)
- [ ] `ui_data.h` (155, generated data)
- [ ] `fish3d.c` (98)
- [ ] `fish3d.h` (31)
- [ ] `fish3d_geom.c` (716)
- [ ] `fish3d_types.h` (73)
- [ ] `fishart.c` (398)
- [ ] `fishart.h` (29)
- [ ] `preview_shim.h` (8)

**Sound and misc** (0 of 12 files)

- [ ] `sound.c` (1,716)
- [ ] `sound.h` (115)
- [ ] `wx3d.c` (493)
- [ ] `wx3d.h` (20)
- [ ] `title.c` (1,264)
- [ ] `title.h` (84)
- [ ] `portals3d.c` (749)
- [ ] `portals3d.h` (22)
- [ ] `cart3d.c` (340)
- [ ] `cart3d.h` (32)
- [ ] `entrance3d.c` (1,250)
- [ ] `entrance3d.h` (31)

**Other**

- [x] `Makefile`
- [ ] the shaders (`*.v.pica`) and `MinersHaven3D.rsf`
