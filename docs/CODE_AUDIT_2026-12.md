# Code audit, December 2026

Bug hunt over every file in `source/`, asked for by chase. Audited version: branch `3D` at
`8723b09` (V1.8.3). All line numbers are from that commit.

**Nothing in the game's code has been changed.** Every fix below is a proposal waiting for chase's OK.
All of this was found by reading the code, plus test runs of the drawing code on a PC. None of it was
tried on a console.

## Audit progress

- [x] Save / co-op / net (highest risk): 6 of 6 files
- [x] Core: 15 of 15 files
- [x] World generation and places: 46 of 46 files
- [x] Actors, NPCs and bosses: 20 of 20 files
- [x] Items and economy: 23 of 23 files
- [x] Rendering: 25 of 25 files
- [x] Sound and misc: 12 of 12 files
- [x] The shaders and `MinersHaven3D.rsf`

The full list, file by file, is at the end.

## Where it stands (after session 4: every file is done)

147 of 147 source files done, 116,589 of 116,589 lines (about 10,000 of those are generated picture data, checked with a script).
Next: chase picks which fixes to make.

| | S1 crash / lost save | S2 logic | S3 memory / speed | S4 minor | Total |
|---|---|---|---|---|---|
| Save, co-op, net | 3 | 9 | 1 | 4 | 17 |
| Core | 0 | 1 | 0 | 6 | 7 |
| World generation and places | 0 | 0 | 1 | 5 | 6 |
| Actors, NPCs and bosses | 0 | 0 | 2 | 3 | 5 |
| Items and economy | 0 | 0 | 2 | 2 | 4 |
| Rendering | 0 | 0 | 2 | 2 | 4 |
| Sound and misc | 0 | 0 | 1 | 1 | 2 |
| **Total** | **3** | **10** | **9** | **23** | **45** |

**Fix first:** N1 (co-op may crash on a real 3DS), C1 and C2 (a guest's own floors get replaced by the
host's), C3 (free ore), F1 (a full SD card can destroy a save).

How sure is each one?

- **Read** = the whole path was followed in the code and it does this.
- **PC test** = read, and also shown by running that code on a PC.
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

## World generation and places

The healthiest part so far: no crash, no floor or economy bug. Everything here is about looks.

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S3** W1 Read | `townart.c:14-16`, `50`; `places3d.c:1287` | **If memory is short once, the town menus lose their pictures until you restart the game.** Same for a tool on the Shop's rack. | When the picture sheet (Marketplace, Alchemist, forge, Pet Corner, merchant) doesn't fit, it's marked "failed", and only quitting the game clears that mark. The rack marks a tool the same way. It never tries again, even when there's room later. | Leave the mark at 0 and try again the next time the menu opens (not every frame). |
| **S4** W2 Read, rare | `cave3d.c:275-276` | Two co-op players on exactly the same spot: one jumps 0.38 of a block instead of being eased apart. | The distance is set to 1 first, and the push is worked out from it after, so it comes out as 0.62 - 1 = -0.38. The most it should be is 0.04. | `[co-op/save]` Work out `push` before changing `d`. |
| **S4** W3 Read | `bldg3d.c:1176` | The Hall of Fame trophy case has an almost black back wall instead of the velvet color it was given. | Each panel is drawn twice in the same place, first multiplied with one pixel of the awning cloth, then plain. The first of two equal depths stays on screen. In Haven the blue velvet (58, 74, 128) becomes (43, 16, 25). Look at the back of the case in town to confirm. | Delete the `quadT(BT_AWNING, ...)` call. It also saves 4 faces. |
| **S4** W4 Read | `places3d.c:604`, `649`, `691`; `actors3d.c:916` | Buy a pet, then walk into the Shop or the Rebirth Room before it reaches you: it isn't with you until you go back outside. | The rule "you went into a room, so it pops over" is there, but that code only runs while you're outside. | In `places3dTick`, when you're in a room and a pet is on its way, mark it as arrived. |
| **S4** W5 Read | `room3d.c:1058` | The floating dust in the Rebirth Room is gone once the game has been on for about 4 and a half minutes. | Its height counts down from the frame number. After 15,000 frames it starts going below zero, which is under the floor, and it stays there. | Add 6 when the result is below 0. |
| **S4** W6 Read | `scenery.c:2850`, `2944`; `riverside.c:415` | Same mistake in the flat 2D pictures: the Rebirth Room dust and the Spore Bloom spores disappear. | Only seen if the 3D view couldn't start, so almost never. | Same fix, with 200 / 240 / 200. |

**Tested on a PC** (the game's own drawing code, no console): all five worlds, day and night, every weather
event, three detail levels, the Shop, the Rebirth Room with the whole blast, and floors from all worlds.
With memory and number checks on, it ran clean. No list of faces overflows: the fullest are Celestial's
decorations (4,156 of 4,400 faces, 70 of 72 parts), Fungal's plaza plants (278 of 300) and the blast's
light (2,579 of 2,800). Keep an eye on those when adding art, because extra faces are dropped silently.

## Actors, NPCs and bosses

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S3** A2 Read | `pets3d.c:1739`, `1428` | **If memory is short once, a pet stays invisible until you restart the game.** Same for one of its accessories. | The pet is marked as built before the game knows if the memory was there. With no memory it has 0 faces, and it's never tried again. Same mistake as W1. | Only mark it as built when the memory was there. |
| **S3** A4 Read, rare | `petcorner3d.c:1344-1366`, `177` | **If memory is short while the Pet Corner is built, it can be invisible but still solid**, or miss parts. | `build()` throws the old corner away first. If the memory for the new one isn't there, it still remembers the old world as built. Go back to that world and it thinks the corner is ready. A list that can't grow drops faces and the half corner is kept. | Set `builtWorld = -1` when the old one is thrown away, and set it to the new world only when nothing failed. |
| **S4** A5 PC test | `main.c:6350`, `npcui.c:12`, `35` | **Barnaby's welcome is cut off.** His 4th page ends with "...and I'll forge you a". The words "better PICKAXE." never show. | The box holds 4 lines and drops the rest. I measured all 27 pages of Barnaby, Willow, Opal and the other keepers with the game's own font: only this one needs a 5th line. | Shorten that page by a few words, or split it in two. |
| **S4** A1 PC test | `hats3d.h:212`; hat part in `wardrobe3d.c` | **Three hats lose a piece.** Wool Beanie: the tassels are missing and the strings are cut short. Bucket Hat: the hanging fish has no tail. Viking horns: the outer edge is cut. | A hat is drawn in a box that starts 20 voxels below its top. These pieces hang lower (or stick out 1 voxel at the sides), so they're thrown away: 66, 27 and 40 voxels. | Make the box start lower for hats that hang down (it can be 48 high at most, so check the tall hats), or shorten the pieces. |
| **S4** A3 Read | `pets3d.c:1675` | The Star Whale twitches each time it starts or stops moving. | Its swim position is "time x speed", and the speed changes when it moves, so the position jumps. The longer you play, the bigger the jump. | Use one speed, or add up the position a bit each frame. |

How it was checked: the code that moves and controls things was read. The voxel shapes (body parts, hats, outfits, pet
parts, Pet Corner scenery) were partly skimmed and checked with scripts instead: every character with every hat and
outfit, all 18 tools, all 15 pets with their tricks and accessories, all shopkeepers and all 5 Pet Corners were built on
a PC with a memory checker on. No bad memory use, and no list overflows. 4,000 random pen walks per world: no pet gets stuck.

## Items and economy

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S3** I2 Read, rare | `trophy3d.c:395`, `438-439` | **If memory is short once, a trophy on the Trophy Walk stays invisible** until you put up another one or restart. | The trophy is marked as ready even when there was no memory for it. On High and Medium detail its distance level never changes either, so nothing makes it try again. | Leave the mark off when the memory wasn't there. |
| **S3** I4 Read, rare | `shoprooms3d.c:1903`, `main.c:6745` | **If memory is short when you enter a Shop, the screen stays black** for as long as the memory is missing. | The room can't start building without about 120 KB, and the black screen waits until the room is ready. It tries again each frame, but nothing frees memory in the meantime. | Give up after about 2 seconds and show the room without its props. |
| **S4** I1 PC test | `wares3d.c:17`, `119` | **The big Star Shard on the Merchant's counter is more than half missing.** | The bottles and the star share one list of 3,600 faces, but they need 3,861. The star is made last, so 261 of its 430 faces are dropped and you look through holes. | Make the list 4,000. It costs about 10 KB. |
| **S4** I3 Read, rare | `patchnotes.c:243-250` | A patch note can run off the paper in one long line. | Only when a note starts with "Word:" and the next word is too long for that same line. The length then becomes -1, which means "print everything". | Skip the rest of that line when `e < s`. |

How it was checked: the logic of all files was read. The insides of the 5 Shops (`shoprooms3d.c`), the 40 wall and floor
patterns and the shop pictures are drawing lists: those were partly skimmed, then built for all worlds with a memory checker on.
All trophies, all keys, the menu pictures and the modifier emblems were built the same way. The texts of the Rebirth modifiers match their numbers.

Close to full, but it fits: the Fungal Shop room uses 15,931 of 16,200 faces.

## Rendering

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S3** R1 Read, rare | `gfx3d.c:110-114`, `121-154`, `168` | **If graphics memory is short at launch, the game crashes** instead of falling back to the flat 2D view. | The fallback is there (`ready`), but it's checked too late: the index list is written right after it's asked for, and most textures are filled without looking if they got memory. A few newer ones (boards, shop, plaza) do check. At launch memory is normally free, so I don't expect anyone to have seen this. | Check the index list, the vertex lists and each `C3D_TexInit` before using them, and return with `ready = false`. |
| **S3** R2 Read, rare | `ui.c:16-18` | **If memory is short once, a world's menus keep Haven's look until you restart the game.** | A failed menu sheet is marked "failed" for good. Same mistake as W1. | Don't keep the mark; try again a second later. |
| **S4** R3 Read | `main.c:578`, `6768`, `6823`, `6867` | Co-op with 3 or 4 players: "Waiting for ... to join you in the Rebirth Room" can lose its end. | A notification holds 63 letters. The sentence is 44 without names, and a 3DS name can be 10, so two long names are already too much. | Make `toastText` (and the two texts in `hud.c`) 96 long, or shorten the sentence. |
| **S4** R4 Read | `font.c:62`, `net.c:124`, `230` | Accents and Japanese letters in a teammate's 3DS name show as "??". | The font only has plain letters, and one such letter counts as 2 or 3 unknown ones. | `[co-op/save]` When the name comes in, turn accented letters into plain ones and show one "?" for the rest. |

How it was checked: the drawing engine, voxel builder, textures, both shaders, menu kit, top screen and fishing scene were read.
The font and menu pictures were checked with scripts: every letter and picture lies inside its sheet, and all six sheets
unpack to exactly the right size. All 24 fish were built on a PC with a memory checker on (at most 1,060 of 1,400 faces),
and four players landing Drip fish at once used at most 29,640 of 32,000 corners in the test.

## Sound and misc

| Severity | File:Line | Bug | Evidence / reasoning | Suggested minimal fix |
|---|---|---|---|---|
| **S3** X1 Read, rare | `entrance3d.c:1123-1131` | **If memory is short during a world change, the cave entrance is invisible but still solid**, or has holes. | The world is marked as built even when there was no memory to build it. It stays that way until you go to another world and back. | Only set `bakedWorld` when nothing failed. |
| **S4** X2 Read | `title.c:1002-1009`, `main.c:2771-2772` | "Save copied" shows even when the copy failed, for example on a full SD card. "Save deleted" does the same. | The title shows the message first and the copy happens after. `main.c` gets the result but tells nobody. | `[co-op/save]` Show the message after the copy, with "Couldn't copy: SD card full?" when it returns 0. |

How it was checked: the logic was read. The song texts, and the voxel and picture lists in `entrance3d.c`, `portals3d.c`
and `wx3d.c`, were checked by running them on a PC with a memory checker on. All 46 sound effects and
all 32 songs play without silence or distortion, and every song has the right number of notes. All weather props, both
portals, the cart and all 5 cave entrances fit their lists. Closest to full: the portals, with 4,005 of 4,200 faces and 89 of 96 parts.
The updater's 21 certificates are all readable, and the first one to run out does so in December 2034.

## Extra compiler warnings

Built in a scratch copy with `-Wextra -Wshadow -Wuninitialized -Wmaybe-uninitialized -Wlogical-op
-Wduplicated-branches -Wduplicated-cond -Wnull-dereference -Wformat-truncation=2` (not committed).
The normal build has zero warnings.

- **No uninitialized variables, no null pointers.**
- **Text that could be cut off** (22, `hud.c`, `ui.c`, `patchnotes.c`, `update.c`, `coop.c`, `main.c`): all of them are
  `snprintf` with the right size, so the worst case is a missing end of a line. No overflow.
- **Same value on both sides of a choice** (16): the ones in `main.c`, `ui.c` and `title.c` do nothing wrong.
  In `pets3d.c:295, 629, 711, 818`, `bldg3d.c:357, 714` and `hats3d.h:361` they're harmless too. In `fishart.c:309`
  it only means a mushroom cap on the Sporecap Carp sits one voxel off center.
- **Same check twice** (`coop.c:1489`, `main.c:5991`) and **reused names** (18, some inside the 3DS libraries): all
  harmless.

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

World generation and places:

- The Market Day props need more faces than their own list holds (up to 4,066 of 3,072), but the rest goes to
  a second list on purpose (`voxTownBatch`). Nothing goes missing.
- `c3KeepOut` moves you 100 blocks at most, but it runs every frame, so it catches up.
- The cave textures, cracks, back walls and pet drawings: every row has the right length and only known
  letters. The town menus' packed pictures unpack to exactly the right size.
- The Stats Board has room for 8 lines, and the game writes 8.
- `bldg3d.c:357` and `:714` pick between two equal values. Harmless leftovers.

Actors, NPCs, bosses and items:

- The boss's weak spot moves every 4 seconds, but 1 time in 8 it lands in the same column again. That's just chance.
- Teammates' swings are seen every time: a swing lasts longer than the gap between two messages.
- Looks and pet tricks that come from a teammate are kept within limits before they're used.
- The Shop room is built over about 10 frames behind a black screen. That is on purpose.

Rendering, sound and misc:

- The fish, portals and ring lists drop what doesn't fit instead of writing past the end.
- Two notifications in the same moment: only the last one shows. That is on purpose (`hud.c`).
- World textures are repainted while the last picture may still be on its way to the screen. At worst that's one odd
  frame during a world change.

## Progress, file by file

`[x]` = done: read, with two exceptions. Generated data (pictures as numbers) was checked with a script. In `wardrobe3d.c`,
`hats3d.h`, `outfits3d.h`, `pets3d.c`, `petcorner3d.c`, `toolmat3d.c`, `shoprooms3d.c`, `shoptex3d.c`, `fishart.c`, `entrance3d.c`
and `portals3d.c` the long lists of shapes were
partly skimmed and tested by building them on a PC. Line counts in brackets.

**Save / co-op / net (highest risk)** (6 of 6 files)

- [x] `saveslots.c` (266)
- [x] `saveslots.h` (46)
- [x] `coop.c` (2,589)
- [x] `coop.h` (276)
- [x] `net.c` (530)
- [x] `net.h` (75)

**Core** (15 of 15 files)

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
- [x] `cacerts.c` (499)

**World generation and places** (46 of 46 files)

- [x] `cave3d.c` (2,067)
- [x] `cave3d.h` (233)
- [x] `c3parts.h` (34)
- [x] `wall3d.c` (406)
- [x] `wall3d.h` (29)
- [x] `blockart.c` (1,003)
- [x] `blockart.h` (68)
- [x] `blockart_hd.c` (1,400)
- [x] `blockart_cracks.c` (366)
- [x] `blockart_layout.h` (80)
- [x] `blockart_data.c` (3,762, generated data)
- [x] `bldg3d.c` (1,626)
- [x] `bldg3d.h` (56)
- [x] `bldg3d_tex.c` (635)
- [x] `townart.c` (90)
- [x] `townart.h` (35)
- [x] `townart_data.c` (6,033, generated data)
- [x] `townart_data.h` (61, generated data)
- [x] `scenery.c` (4,312)
- [x] `scenery.h` (138)
- [x] `room3d.c` (1,660)
- [x] `room3d.h` (121)
- [x] `room3d_gpu.c` (166)
- [x] `room3d_gpu.h` (10)
- [x] `room3d_tex.c` (473)
- [x] `plaza3d.c` (126)
- [x] `plaza3d.h` (50)
- [x] `plaza3d_rim.c` (139)
- [x] `plaza3d_tex.c` (1,255)
- [x] `facades.c` (89)
- [x] `facades.h` (57)
- [x] `facades_riv.c` (25)
- [x] `facades_scn.c` (125)
- [x] `deco3d.c` (679)
- [x] `deco3d.h` (29)
- [x] `celdeco3d.c` (788)
- [x] `celdeco3d.h` (27)
- [x] `shroomcaps.h` (18)
- [x] `amb3d.c` (647)
- [x] `amb3d.h` (46)
- [x] `places3d.c` (1,397)
- [x] `places3d.h` (56)
- [x] `riverside.c` (475)
- [x] `riverside.h` (35)
- [x] `boards3d.c` (812)
- [x] `boards3d.h` (48)

**Actors, NPCs and bosses** (20 of 20 files)

- [x] `actors3d.c` (1,216)
- [x] `actors3d.h` (52)
- [x] `boss3d.c` (614)
- [x] `boss3d.h` (24)
- [x] `bossmech.c` (189)
- [x] `bossmech.h` (54)
- [x] `pets3d.c` (2,091)
- [x] `pets3d.h` (38)
- [x] `petcorner3d.c` (1,545)
- [x] `petcorner3d.h` (31)
- [x] `shopkeep3d.c` (690)
- [x] `shopkeep3d.h` (29)
- [x] `npcui.c` (120)
- [x] `npcui.h` (13)
- [x] `wardrobe3d.c` (1,142)
- [x] `wardrobe3d.h` (90)
- [x] `hats3d.h` (729)
- [x] `outfits3d.h` (749)
- [x] `toolmat3d.c` (853)
- [x] `toolmat3d.h` (41)

**Items and economy** (23 of 23 files)

- [x] `itemart.c` (228)
- [x] `itemart.h` (28)
- [x] `keyart.c` (518)
- [x] `keyart.h` (37)
- [x] `wares3d.c` (148)
- [x] `wares3d.h` (14)
- [x] `shops3d.c` (253)
- [x] `shops3d.h` (33)
- [x] `shoprooms3d.c` (1,916)
- [x] `shoprooms3d.h` (16)
- [x] `shopkit3d.c` (335)
- [x] `shopkit3d.h` (72)
- [x] `shoptex3d.c` (524)
- [x] `rebmods.c` (158)
- [x] `rebmods.h` (35)
- [x] `battery.c` (69)
- [x] `battery.h` (5)
- [x] `patchnotes.c` (297)
- [x] `patchnotes.h` (23)
- [x] `bigjob3d.c` (233)
- [x] `bigjob3d.h` (16)
- [x] `trophy3d.c` (527)
- [x] `trophy3d.h` (28)

**Rendering** (25 of 25 files)

- [x] `gfx3d.c` (695)
- [x] `gfx3d.h` (54)
- [x] `mesh3d.c` (840)
- [x] `mesh3d.h` (176)
- [x] `vox3d.c` (686)
- [x] `vox3d.h` (100)
- [x] `tex3d.c` (418)
- [x] `tex3d.h` (41)
- [x] `font.c` (105)
- [x] `font.h` (26)
- [x] `font_data.c` (33,304, generated data)
- [x] `font_data.h` (24, generated data)
- [x] `hud.c` (366)
- [x] `hud.h` (36)
- [x] `ui.c` (593)
- [x] `ui.h` (110)
- [x] `ui_data.c` (4,927, generated data)
- [x] `ui_data.h` (155, generated data)
- [x] `fish3d.c` (98)
- [x] `fish3d.h` (31)
- [x] `fish3d_geom.c` (716)
- [x] `fish3d_types.h` (73)
- [x] `fishart.c` (398)
- [x] `fishart.h` (29)
- [x] `preview_shim.h` (8)

**Sound and misc** (12 of 12 files)

- [x] `sound.c` (1,716)
- [x] `sound.h` (115)
- [x] `wx3d.c` (493)
- [x] `wx3d.h` (20)
- [x] `title.c` (1,264)
- [x] `title.h` (84)
- [x] `portals3d.c` (749)
- [x] `portals3d.h` (22)
- [x] `cart3d.c` (340)
- [x] `cart3d.h` (32)
- [x] `entrance3d.c` (1,250)
- [x] `entrance3d.h` (31)

**Other**

- [x] `Makefile`
- [x] the shaders (`*.v.pica`) and `MinersHaven3D.rsf`
