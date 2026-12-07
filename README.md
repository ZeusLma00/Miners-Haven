# Miner's Haven: 3DS Edition

Welcome to Miner's Haven! This is a 2D mining game that was vibe coded with Claude, written by Chase Belmont.

This game is meant to be taken half seriously but I would actually like to try and make something long term thats fun, I'm going to try to get animations, proper sprites, balancing, and content to the best that I can do (with Claude). Right now it only works on 3DS but since it is so simple I can potentially make it a crossplay experience with DSi.

## What's new (December 2026)

### Sound and music
- Sound effects for mining (3 variations), breaking blocks, selling, drinking potions and using the portal, plus the rebirth explosion.
- 32 music tracks (31 + the title song). Every world has its own rotation of 6 songs that starts when you switch to it (town and Haven World share one), and the Rebirth Room has its own theme.
- All audio is generated in code (source/sound.c), so there are no sound files to ship with the game.

### Pixel art and day/night
- Pixel art scenery for the town: sky, sun, moon, stars, clouds, mountains, trees, buildings, lamp posts and fireflies.
- A proper miner sprite that faces the way you walk.
- Mine walls change theme as you go deeper: topsoil, stone, crystal and magma in Haven World, and crimson and void in Crimson World.
- A decorated Rebirth Room with banners and a red carpet.
- A day/night cycle: 10 minutes of day, then 10 minutes of night, with a sunset and sunrise fade in between.
- All art is drawn in code (source/scenery.c), no image files needed.

### Faster progression
- Upgrades are cheaper and their prices grow more slowly.
- The backpack starts bigger (40 slots, +8 per level).
- Deep blocks are softer, so later floors don't drag as much.
- Ore Value upgrades and lucky drops are stronger, and rebirths get pricier more gently.
- These numbers haven't been playtested yet, so they may still need tuning.

### Pickaxes, pets, achievements and the Hall of Fame
- 7 pickaxe tiers (Wooden up to Eternium), crafted from ores in the Shop's Pickaxes tab. Each tier boosts damage and adds a perk (lucky drops, crits, Auto-Miner, Shockwave, Double Haul, Master). Pickaxes reset when you rebirth.
- 4 pets (Mole, Bat, Rock Golem, Baby Dragon), adopted in the Shop's Pets tab. Your active pet follows you around town and mines blocks on its own. Pets are kept when you rebirth.
- 25 achievements, each adding +2% to ore sell value.
- A new Hall of Fame area to the left of town, with a Stats Board, a Trophy Hall for achievements, and (now) the Quest Board.

### Saves
- New save format (version 4) that remembers things by name, so adding new ores, upgrades, pets or achievements won't break old saves. Old v4.2 saves are converted automatically, and a backup is kept.

### Worlds
- The caves are now called worlds, picked at the Worlds portal: Haven World (the normal mine, floors 1-100) and Crimson World (the old Rebirth Cave 1, floors 1-150).
- Three new worlds, unlocked by your 2nd, 3rd and 4th rebirth: Frost World, Fungal World and Celestial World, floors 1-100 each. Each has its own wall art, tint and 6 new ores (18 in all), and harder but more valuable ore. The portal shows the next locked world so you know what's coming.
- Old saves keep their floors after the rename.
- Debug cheat menu (ZL) has "Unlock all worlds" for testing.

### Treasure chests
- About 3 in 10 floors hide a treasure chest block. Mine it open for cash, a potion, or both.
- Five rarities with more money the rarer they are: Basic, Silver (x2.5 cash), Gold (x6), Elite (x15) and Godly (x40). Rarer chests are tougher to break and glow or twinkle more, and Elite and Godly chests always hold cash and a potion.
- Double potions drop anywhere; Triple potions can drop from floor 76 on and in Crimson World and beyond.

### Pet levels
- Pets that are following you earn XP from every block you mine, and extra XP for blocks they break themselves. They level up to Lv 10, and each level adds +10% pet damage.
- At Lv 5 each pet learns a special ability: Mole (Treasure Nose: chests show up twice as often), Bat (Echo Screech: hits also chip the 4 blocks around it), Rock Golem (Boulder Smash: every 4th hit does 5x damage), Baby Dragon (Fire Breath: hits also burn the blocks left and right) and Crystal Fox (Gem Sense: blocks it breaks drop 2 ore).
- The Shop's Pets tab shows each pet's level, XP bar and ability, and the HUD shows your pet's level.
- Cheat menu (ZL) has "Spawn treasure chest" and "+1,000 pet XP" for testing.

### Boss floors
- Every 25th floor is a boss: one giant ore (the floor's most valuable ore) with a health bar on the bottom screen.
- Pets, the Auto-Miner and crits all hit the boss, and it doesn't need any backpack room.
- Beating it pays cash worth 250 of that ore, plus pet XP. Boss floors have no treasure chest.

### Quest Board
- Stands on the old empty plot in the Hall of Fame (walk left from town and press A).
- 3 new quests every real day: mine a number of a certain ore, break blocks or clear floors, or earn money at the Marketplace.
- Claim finished quests at the board for cash or a potion's worth of ingredients.

### Cave hazards (decoration only)
- Gas pockets from floor 41, cave-ins (falling dust and pebbles) from floor 51, and lava from floor 76 (but not in the ice cave).
- They show up in dug-out spots and on the cave walls, and never hurt you. The code is in source/cavefx.c.

Screenshots of these are in art-previews/ (boss_floor_*, quest_board_*, cave_hazards_*).

### Riverside: fishing, weather and the traveling merchant
- A new Riverside area to the right of town (walk past the Rebirth Room door). The river and its plants match the world you're in.
- Fishing dock: stand at the end of the dock and press A. Cast, wait for the bobber to dip, press A to hook it, then hold A to keep the green zone on the fish until the catch bar fills. 7 fish, from the Pebble Perch up to the rare Golden Carp, and each one brings up potion ingredients (Tin, Lead, Ardite, Titanium, Osmium, Uranium, Draconium). A Golden Carp gives ingredients for a whole Double and a Triple potion. Fishing is also how you can still brew Triple potions in the later worlds, where those ores don't spawn.
- Weather events: every 12-24 minutes of play a Gold Rush (ore sells for +50% for 3 minutes) or a Meteor Shower (ore sells for double for 90 seconds) hits town. The sky shows it, and the top HUD and the bottom screen show a timer, so it's a good time to sell.
- Traveling merchant: on about 4 nights in 10 a merchant wagon sets up at the Riverside (town says "MERCHANT TONIGHT!"). Each visit has 4 one-night deals: Quadruple and Quintuple potions (x4 / x5 for 15 minutes), plus two of an Ingredient Crate, a Pet Treat (+1,500 pet XP) and a Golden Lure (rare fish bite 3x as often for 20 casts). Prices are a few minutes of your current income, so they stay fair at every stage. The merchant leaves at sunrise.
- x4 / x5 potions are drunk from the Alchemist's new Merchant Potions tab (Left/Right switches tabs).
- Cheat menu (ZL) has "Start a weather event" and "Bring the merchant now" for testing.
- Balance: the playthrough bot (which never fishes or shops) finishes 100% in 18.1-18.5 hours on relaxed (it was 18.5-18.8) and 11.1-11.2 on fast, because some of its sales land during weather events. Playing the weather and the merchant on purpose adds roughly another 5-10% income.

Screenshots: art-previews/riverside_*.png and town_goldrush.png / town_meteors_day.png.

### Fish Log
- 5 new fish, 12 in all. 3 only bite at night (Moonfin, Lantern Eel, Ghost Pike), the Gilded Goby only bites during a Gold Rush (it coughs up 2 minutes' worth of cash), and the Starfall Ray only bites during a Meteor Shower. The fishing panel tells you when night or weather fish are biting.
- Press Y at the dock (or between casts) to open the Fish Log: every fish with how many you've caught, when it bites, and what it brings up. Fish you haven't caught show as a dark silhouette marked ???.
- Rewards for filling the log: 4 species gives a Golden Lure, 8 species gives a Quintuple Money Potion, and all 12 makes you a Master Angler (ore sells for +5% forever, and you get a gold fishing rod).
- The Golden Lure now boosts all rare fish, including the rare night and weather fish.

### Golden floors, combo meter, Mine Cart and the depth view
- Golden floors: about 1 in 25 normal floors (from floor 3, never a boss floor) is made entirely of one of that floor's 3 most valuable ores. The mine gets a shimmering gold frame and sparkles, and the toast says which ore it is. No treasure chest on a golden floor.
- Combo meter: a bar on the left wall of the mine. Fast, steady tapping fills it and it drains on its own; stop for under a second and it drops to zero. Tiers give x1.1, x1.2 and x1.3 tap damage (about 3, 5 and 7 taps a second). Held Fast Clicks taps count half. The Next Floor screen doesn't break your combo.
- Mine Cart: a new Shop upgrade (Lv 1-5, from $2,750). When your backpack fills, the cart hauls the ore up and sells it for 80% of its price at Lv 1, up to 100% at Lv 5. It leaves the ores your next pickaxe needs and enough of each potion ingredient for a brew. Select turns it on or off (the HUD shows which).
- Depth view: after you've mined for a moment without pressing a town button, the top screen slides down from town into a cross-section of the world that follows you floor by floor, a bit like Terraria. You see the sky and the mine's headframe near the top, then the rock layers of each world (Topsoil, Stone, Crystal Caverns, Magma Depths, Crimson Depths, The Void, Frozen Deep, Fungal Hollows, Celestial Rift), floor signs every 5 floors, the layer name and depth, and a depth gauge with boss floors marked. Your chamber glitters on golden floors and shows the boss ore on boss floors, and with the Mine Cart the rails run up the shaft and the cart rides to the surface each time it sells. Any town button brings the town back; L turns the depth view off or on.
- Cheat menu (ZL) has "Golden floor" for testing.
- Balance: the playthrough bot finishes 100% in 18.4 hours on relaxed (18.1-18.5 before) and 11.0 on fast (11.1-11.2 before). If it buys the Mine Cart and leaves it on, relaxed is 18.6 hours, because the cart sells for less than the Marketplace until Lv 5.

Screenshots: art-previews/depth_view_*.png.

### Ore textures, back walls, and every world starts at floor 1
- Every ore has its own pixel-art block texture instead of a flat colored square: coal chunks, copper veins with green patina, faceted diamonds, quartz crystals, glowing uranium, dragon-scale Draconium, rune-carved Mithril, cracked ice, mushroom spots, starry Astralite, a little sun for Solarium, moon craters for Lunarite and so on (40 in all). Blocks also crack as you damage them.
- Dug-out blocks show a back wall that flows across the open space, different for every world and depth section (12 in all): roots in the Topsoil, stone courses, crystal clusters, basalt with glowing cracks, crimson veins, void swirls, ice blocks and the Glacier Heart, mycelium and glowing toadstools, a starry rift and the Starforge nebula. Frost, Fungal and Celestial World now have an upper and a lower section (split at floor 51), and the depth view names them.
- Frost, Fungal and Celestial World now start at floor 1 and go to floor 100. Under the hood they are still as deep as before (floor 1 of Frost World is as hard and pays as well as the old floor 101), so the balance is unchanged, except that each world's own ores now show up from floor 1 (rare at first, common by the middle) and its second set from floor 51. A world's ores never show up in an earlier world.
- The Stats Board shows "Max depth" (Celestial World floor 100 = 300), and "Edge of the Stars" now reads "Reach Celestial World floor 100".
- The art is text maps in source/blockart_data.c, made by tools/blockart_gen.py and painted into one small texture at startup, so each block is a single quad on the GPU. tools/blockart_preview.c renders screenshots on a PC.

Screenshots: art-previews/blocks/.

### Wardrobe: characters, hats, outfits and pickaxe skins
- (3D beta: the Wardrobe is now its own place by the plaza, see below.) The Shop has a 4th tab, WARDROBE. A tall mirror shows your miner, with four slots next to it: Character, Hat, Outfit and Pickaxe Skin. Up/Down picks a slot, A or R shows the next look, Y or L the previous one. An unlocked look is worn right away; a locked one is tried on in the mirror (marked LOCKED - TRY-ON ONLY) and tells you how to get it.
- 36 looks, all cosmetic (no stat changes), unlocked by progress you already make. A toast tells you when you get a new one.
  - Characters (7): Max the Miner (start), Ruby the Prospector (reach floor 50), Brokk the Dwarf (rebirth once), Yuki the Yeti (reach Frost World), Spore the Shroomling (reach Fungal World), Bolt the Robot (defeat 10 bosses), Nova the Star Knight (reach Celestial World).
  - Hats (10): Miner Helmet and No Hat (start), Cowboy Hat (floor 25), Wool Beanie ($1M earned), Viking Helm (first boss), Wizard Hat (25 potions), Fox Ears (every pet), Top Hat ($100M earned), Royal Crown (50 bosses), Halo (Celestial World floor 100).
  - Outfits (10): Classic Overalls (start), Forest Ranger (1,000 blocks), Fisher's Raincoat (25 fish), Diamond Suit (50 Diamonds), Shadow Ninja (1,000 crits), Dragon Scale (25 Draconium), Speedrunner (rebirth within 45 minutes), Golden Suit (10 golden floors), Royal Robes (5 rebirths), Starweave (25 Celestium).
  - Pickaxe skins (9): Iron (start), Golden (first crafted pickaxe), Candy Cane (adopt a pet), Crystal (floor 100), Flame (100 crits), Bone (25 bosses), Eternium Edge (Eternium Pickaxe), Starfall ($1 trillion earned), Prism (every achievement; its head cycles through the rainbow).
- Your look shows everywhere the miner does: in town, the Hall of Fame and Riverside (pickaxe slung on your back), in the depth view (your pickaxe skin swings at the rock) and in the Rebirth Room. Only the Miner Helmet has the night-time head lamp.
- Cheat menu (ZL) has "Unlock all looks" for testing (not saved).
- The art is text maps in source/scenery.c (CHARS, HATS, OUTFITS, PICKSKINS); names and unlocks are the LOOK_* tables in main.c, in the same order. tools/wardrobe_preview.c renders screenshots on a PC.

Screenshots: art-previews/wardrobe/.

### Logo and CIA assets
- A new assets/ folder has a game logo, a 48x48 HOME Menu icon, a 256x128 CIA banner and a short banner jingle, all generated in code.
- The icon is on the .3dsx (ICON in the Makefile). `make cia` builds an installable CIA with the banner and jingle; MinersHaven.rsf (the CIA settings file) is now included, so you only need bannertool and makerom. See the CIA guide.

### Title screen and intro
- The game now opens on a title screen with an animated intro (about 4 seconds; press any button or touch the screen to skip it):
  - Three pickaxe strikes crack a rock wall on the top screen (sparks, screen shake, light leaking through the cracks) while the miner swings below.
  - The wall shatters, rocks tumble down into the cave on the bottom screen, and your world's sky shows through, at the real time of day.
  - The gold MINER'S letters drop in one by one, HAVEN slams down with a boom and a dust burst, the "3DS EDITION" plank drops in on ropes and a shine sweeps across the logo.
- Then the title: the logo ripples gently over your current world's sky while your miner strolls by, and the bottom screen shows the miner (in your Wardrobe look) in a lantern-lit mine chamber with an ore from every world, a "Press A / START" sign and "Continue - <world> - Floor N" (or "New Game").
- A, START or a touch starts the game: the sign flashes, the screen fades to black and the game fades in. START only quits once you are in the game.
- New title song, "Into the Haven" (the Haven hook, grand and hopeful), plus 6 new sounds: pickaxe strike, wall shatter, letter clink, logo slam chord, shine glitter and start chime. All generated in source/sound.c like the rest.
- Code: source/title.c/.h. tools/title_preview.c renders screenshots on a PC and counts the GPU rectangles (top screen at most ~3,830, under the town's ~4,060).

Screenshots: art-previews/title/. Sounds: sound-previews/ (music_title_into_the_haven.wav, sfx_intro_*.wav, sfx_title_start.wav, and title_intro_full_mix.wav, the whole intro as you hear it).

### 3D walkaround (3D beta)
This folder is the **3D beta** (builds `MinersHaven3D.3dsx`, its own CIA id and its own saves). The stable 2D game is untouched in the MinersHaven folder.
- **Walk around a 3D town.** The Marketplace, Shop and Alchemist line the west side of the plaza, the Worlds portal and Rebirth temple the east side, the Hall of Fame (Quest Board, Stats Board, Trophy Hall) is at the south end, and the river with the fishing dock and the merchant's wagon is to the east. Every building, tree, lamp, pet and your miner is the original pixel art, turned into 3D billboards, and each world (Haven, Crimson, Frost, Fungal, Celestial) keeps its own sky, colors, trees and weather. The day/night cycle lights the town and the lamps glow at night.
- **Walk into the cave.** A timber-framed cave mouth sits in the cliff at the north end of town. Each floor is a 3D chunk of rock (14 wide, 3 tall, 5 deep) at the end of the tunnel: the same 14 x 15 blocks as the 2D game, so pets, crits, chests, golden floors, bosses and saves all work the same. **Every floor you clear makes the tunnel 5 blocks longer**, so the deeper you dig, the further you walk to get back to the Marketplace. The walls change with depth (the same back-wall art as the 2D mine), lanterns hang on the support beams between floors, and your helmet lamp lights the rock around you.
- **Mining:** aim the crosshair at a block and press A (hold A with Fast Clicks). Chips, sparks and debris fly off, crits shake the screen, and a "+1 Coal" floats up from each broken block. Cleared the floor? Press A (or tap Next Floor) and the next chunk appears deeper in.
- **The bottom screen is a map of the floor.** Every 3 rows are one step deeper into the rock (the lines). Tap a block to mine it, but only blocks you can reach: blocks you can't reach yet are shaded, and the block under your crosshair is outlined. If you're not at the dig face it tells you how far the floor is.
- **Mine Cart rides:** with the Mine Cart upgrade, rails run down the tunnel. Stand on them in the cave and press X to ride up to town or back down to the dig.
- **3D slider:** the world is drawn in stereo 3D when the slider is up (menus are flat). The building names, the crosshair and "+ore" texts sit at the depth of what they point at.
- **Controls:** Circle Pad walk, D-Pad or C-Stick (New 3DS) look, B jump, L (hold) sprint, A use / mine, X doors, portal and cart, Y Marketplace sell menu / Fish Log, anywhere else Y switches between third and first person, R backpack, Select Mine Cart on/off, ZL cheats, START quit. In co-op, L + D-Pad and L + X are pings, quick-chat and Haven Rush.
- Code: `source/cave3d.c/.h` (world, collision, camera, building the meshes), `gfx3d.c/.h` + `world3d.v.pica` (GPU, shader, stereo), `mesh3d.c/.h`, `tex3d.c/.h` (textures in the worlds' colors), `facades.c` + `facades_scn.c` / `facades_riv.c` (bake the original scenery.c and riverside.c art into a texture at startup). In main.c the 3D block sits just before `updateRoom()` and the drawing before `drawTop()`. `tools/world3d_preview.c` renders the 3D world on a PC (`art-previews/3d/`).
- Building: the folder name has a space in it, so the Makefile only uses relative paths. Just run `make` in the folder as usual.

### Bottom screen pages (3D beta)
The bottom screen is now an info screen with five pages. Tap the tabs on the right edge to switch:
- **Home** (the dashboard): world, floor and how deep you are, your backpack (fill bar, your 9 most valuable ores, what it's all worth), a small map of this floor (blocks left, chest, golden floor, boss health, the block you're aiming at), your pet's level, active potions and weather boosts, the combo meter, and your next quest.
- **Bag**: every ore you carry as a card with its count and what it sells for, most valuable first.
- **Floor**: the touch-to-mine grid from before (tap any block you can reach). Only this page takes mining taps.
- **Quests**: today's 3 quests with progress bars and rewards, and when new ones arrive.
- **Pets**: every pet you've adopted, its level, XP and ability, and which ones are out.
- A tab blinks gold when it needs you (a quest is ready, or the backpack is full). The "Floor cleared" box and its Next Floor button show on every page. In co-op the tabs leave room for the co-op strip at the bottom.

### Pause menu and Settings (3D beta)
- **START pauses** the game: Resume, Settings, Save & quit to title, Save & quit game. In co-op it's a soft pause. Your partner keeps playing and your side of the world keeps running, you just can't act, and the menu says "Leave co-op" in place of quitting to the title.
- **Settings** (the same screen from the title menu and the pause menu, saved for all slots in sdmc:/3ds/MinersHaven3D/settings.cfg): Show controls (the hint line), Building names, Ore pop-ups, Crosshair, Screen shake, Look speed (1-5), Invert look, 3D depth (50-150%), Music volume, Sound volume, Reset to defaults. Up/Down to choose, Left/Right or A to change (or tap the row), B to go back.
- The top-screen HUD has no dark bands any more. The text has its own outline.
- Fixed: the ground broke into lines at some camera angles. Big ground, path, rock and water faces are now cut into small tiles. The 3DS GPU draws huge triangles that reach behind the camera badly.
- Code: source/settings.c/.h. The pause menu is just above main() in main.c.

### Save slots (3D beta)
- Three save slots, so you can keep up to three separate miners. After "Press A" on the title screen the bottom screen slides in one card per slot: your miner in their Wardrobe look, the world, floor, rebirths, money and time played, plus that world's ore. Empty slots say "New Game".
- The sky on the top screen switches to the highlighted slot's world as you scroll, and your miner walks by in that slot's outfit.
- Controls: Up/Down (or tap a card) to pick, A / START (or tap it again) to play, X to delete (asks first, Y to confirm), Y to copy a save into another slot (asks before overwriting), B to go back.
- The title opens on the slot you played last ("Last played: Slot 2 - Frost World").
- Saves live in sdmc:/3ds/MinersHaven3D/ (slot1.sav, slot2.sav, slot3.sav, slots.cfg). The beta never reads or writes the stable game's sdmc:/3ds/MinersHaven.sav. Wiping your save on the Stats Board only wipes the slot you are playing.
- Code: source/saveslots.c/.h (files), the picker is in source/title.c. tools/slots_preview.c renders screenshots on a PC (art-previews/saveslots/).

### Title menu (3D beta)
After "Press A" the title shows four buttons: **Play** (your save slots), **Co-op**, **Settings** and **Quit**. B goes back.

### Co-op mining (3D beta, 2 players, local wireless)
Two 3DS systems mine the same floor together over the 3DS's own local wireless (no internet needed). On the title screen, pick **Co-op**. One player picks **Host a game** and the other picks **Join a game**.
- **Its own save file**: co-op uses a separate game (sdmc:/3ds/MinersHaven3D/coop.sav) on each 3DS, so your solo save slots are never touched. Leaving co-op (or your partner leaving) saves the co-op game and returns you to the title.
- **Ores have x3 health** in co-op by default. The host can set it to x2, x3 or x4 before hosting.
- **Your own progress**: each player keeps their own backpack, upgrades, pickaxe, pets, potions, money and rebirths. Block health is shared as a percentage, so each player's own upgrades decide how hard they hit.
- **Shared haul**: every block that breaks gives BOTH players its ore. Each 3DS rolls its own lucky drops, chest loot and perks. With a full backpack you can keep hitting blocks to help (Assist), but you won't get the ore until you sell.
- **Tandem Strike**: hit the same block within half a second of your partner and that hit does double damage, with a spark.
- **Link meter and Haven Rush**: every block broken and every Tandem Strike fills a shared Link meter. When it's full, either player presses **L + X** (or taps the meter) to start a 15-second Haven Rush with double damage and bonus ore for both players.
- **Buddy Boost**: a newer player's taps always chip at least 35% of what their stronger partner's taps do, so a friend who just started can still help.
- **Pings and quick-chat**: L + Up pings the block you're aiming at ("Over here!"). L + Left says "Nice!", L + Right says "Thanks!" and L + Down says "Sell run!". The bottom strip also has touch buttons for all four.
- **Host leads**: the host picks the world and floor, and either player can go to the next floor once it's cleared. When you leave co-op, the guest goes back to their own world and floor.
- **Bosses** have shared health (x3 too), and both players get the full boss payout.
- **Rebirth together**: in co-op you can only rebirth when BOTH players have met the requirements (floor 100 cleared and enough money). Both players say yes, and then you rebirth at the same moment.
- Code: source/net.c (wireless link with resends and timeouts) and source/coop.c (lobby, sync, co-op rules). main.c has one-line hooks plus a small "Co-op bridge" block.

### 3D fishing and Drip fish (3D beta)
- Fishing at the Riverside dock is now in 3D on the top screen. Cast and the bobber plops out over the river, a fish shadow circles closer and closer, the bobber gets pulled under when it bites, and the hooked fish thrashes under the water while you reel. When you land it, it leaps out of the river in an arc, then hangs in front of the camera so you can see your catch up close.
- The fish are the original 8x5 pixel fish turned into 3D blocks, in the same colors as their Fish Log icons. Other fish shadows swim around the river while you wait.
- A ripple ring around the bobber turns green while the fish is inside your zone and red while it's pulling free. A gold ring grows as you reel it in.
- The reel bar and fishing text are on the bottom screen now. You can hold A or touch the screen to push the green zone.
- **Drip fish:** every one of the 12 fish has a rare Drip version, with shades, a gold chain with a diamond, rainbow scales and sparkles. About 1 in 17 bites is a Drip fish (1 in 10 with a Golden Lure on). They're a bit harder to reel in (smaller zone, faster), and they give 3x the ingredients or cash, plus their gold chain is worth 1 minute of income. A Drip Golden Carp gives 4 potions of ingredients and a Drip Ghost Pike gives 3 Triple recipes. You'll know you've hooked one because the bottom screen gets a gold frame and says "Something FLASHY is on the line!"
- **Drip Log:** press L/R (or tap the tabs) in the Fish Log to switch to the Drip Log. Rewards: 3 Drip species get you 2 Golden Lures, 6 get you the new **Drip Cap** hat in the Wardrobe, and all 12 make you **Drip Lord**, which means ore sells for another +5% forever and you get a rainbow fishing rod.
- Drip fish still count toward their normal species in the Fish Log.
- Files: `source/fish3d.c/.h` (3D drawing, own shader `fish3d.v.pica`), `source/fish3d_geom.c` (the 3D models and animation), `tools/fish3d_preview.c` (renders `art-previews/fishing3d/`).

### New logo and title for Miner's Haven 3D (3D beta)
- **New logo:** the same chunky gold MINER'S / HAVEN pixel letters, now as solid extruded blocks, with a big crystal-blue **3D** beside HAVEN, a glowing perspective floor and an ore cube from every world. The HOME Menu icon gets a small crystal 3D badge and the CIA banner says MINER'S HAVEN 3D. Files in assets/ (regenerate with `python3 assets/tools/logo_art.py assets`).
- **New intro:** the same three pickaxe strikes and shattering wall, but the middle of the wall now flies out at you. MINER'S drops in, HAVEN slams, then the crystal **3D** zooms out of the screen and lands with a crystal chord (new sound), and all the letters pop from flat into solid 3D blocks. The "3DS EDITION" plank is gone.
- **The title is in stereo 3D** with the slider up: the logo floats in front, the sky sits far behind, and the rock chunks and sparkles fly between them.
- The title menu (Play / Co-op / Settings / Quit) uses raised wooden plank buttons.
- Screenshots: art-previews/title/ (title_stereo_anaglyph.png shows both eyes).

### Skies, ground, buildings and decorations (3D beta)
- **Every world's animated sky is back** as a full 360-degree skybox: day/night gradients, sun and moon, drifting clouds all around the horizon, stars and shooting stars at night, and each world's own extras: birds and geese (Haven), the erupting volcano, red haze and bats (Crimson), the aurora (Frost), floating jellies (Fungal), and the nebula, ringed planet, floating islands and comets (Celestial). The sky is drawn at infinity in stereo 3D.
- **New ground:** the plaza and paths are now hand-laid cobblestones with moss in the cracks, tinted for each world, and a stone medallion sits in the middle of the plaza.
- **Buildings have their own walls now:** the Marketplace, Shop and Alchemist are timber-framed plaster houses with slate gable roofs, and the Worlds portal, Rebirth temple and Trophy Hall are pale cut stone.
- **3 new decorations per world** around town, in the same pixel style: barrels, flower planters and haystacks (Haven), lava rocks, braziers and thorn bramble (Crimson), snowmen, ice crystals and snowy rocks (Frost), glowcaps, puffballs and mossy stumps (Fungal), floating star shards, star lanterns and a smoking meteorite (Celestial). They are solid, so you walk around them.
- Code: drawSky3D at the end of source/scenery.c, source/deco3d.c/.h (decorations), new textures in source/tex3d.c, gableRoof in source/cave3d.c. Screenshots: art-previews/3d/.

### 3D players, pets and portals (3D beta)
- The miner is a real 3D model now, facing forward instead of a flat side-view sprite. It's built from the same pixel art and palettes as your Wardrobe look: an 8x8x8 head with the character's face and hair (Ruby's ponytail, Brokk's beard, Yuki's fur, Spore's cap, Bolt's antenna, Nova's starry hair), a body in your outfit, your hat in 3D and your pickaxe skin held in the right hand.
- Animations: a walk cycle with swinging arms, idle breathing, a jump pose, and a full pickaxe swing (wind up overhead, strike toward the crosshair). The miner turns to face where you walk, and faces the block while you mine.
- First person (Y) shows your arm and pickaxe swinging in the corner of the screen.
- The co-op partner uses the same 3D model in their own look.
- All 5 pets are 3D with their own animations: the Mole waddles and digs with its claws, the Bat flaps and dives, the Rock Golem stomps and pounds with both fists, the Baby Dragon beats its wings and breathes fire, and the Crystal Fox trots, swishes its glowing tail and pounces.
- Pets no longer follow you while they're working: each pet walks or flies to the block it is mining and works it from the open side nearest you. It only strikes once it's actually there. With nothing to mine (floor cleared, or you're inside a room) they come back to you, and they pop over with a puff when the trip is very long.
- The Worlds Portal and the Rebirth portal are 3D models animated like their 2D versions: the stone arch with its swirling red bands, pulsing keystone gem, drifting embers and the mine cart beside it; and the rune ring on its stepped base with a spinning violet vortex that sinks into the ring, a pulsing core, glowing runes, two bobbing crystals, runes orbiting the ring and sparks rising.
- Code: source/vox3d.c (voxel models), source/actors3d.c (miner, partner, pets), source/portals3d.c (portals). PC preview: tools/actors3d_preview.c, pictures in art-previews/actors3d/.

### The Rebirth Room in 3D (3D beta)
- The Rebirth Room no longer switches to 2D. Walking through the Rebirth portal takes you into a separate 3D room built from the 2D design: a long purple stone hall with fluted pillars (glowing rune bands, star braziers on top), wall torches, purple banners with pulsing diamond runes, and the red carpet with gold diamonds running up a stone dais.
- Halfway up the hall the carpet crosses the rune circle. Light shafts fall onto it through an opening in the ceiling, under a starry night sky, and three crystals float above it.
- The guide waits on the dais in 3D: a hooded, star-woven dark purple robe with gold trim and cuffs, glowing eyes that blink, and a star orb hovering above. The guide floats, turns to face you and raises a hand while speaking.
- Walk and look with the same controls as the town. A at the foot of the dais speaks to the guide (A: yes, B: no, or tap the buttons on the touch screen). Walk back into the swirling portal, or press X next to it, to leave.
- Co-op: both players must be in the Rebirth Room and both must say yes. Leaving the room takes back your answer. You can see each other in the room, and the guide tells you when your partner is waiting.
- Bottom screen: the 2D room is now a live map of the 3D one, showing where you (and your partner) stand, the rebirth cost and the next bonuses.
- Code: source/room3d.c (layout, light, collision, the guide), room3d_tex.c (the room's pixel art atlas), room3d_gpu.c (GPU side). PC preview: tools/room3d_preview.c, pictures in art-previews/rebirth3d/.

### Walk into the Shop, Wardrobe, Pet Corner and the Hall boards (3D beta)
- The Shop is a room you walk into. Press A at its door: inside is a timber shop with lanterns, shelves of goods, a pickaxe rack (the tiers you've crafted shine in color) and Barnaby the shopkeeper behind the counter. Walk up to the counter and press A to talk to him.
- The first time, Barnaby explains the shop and the game (mining, the Marketplace, boss floors, Rebirth, Willow's pets, the Wardrobe, the Quest Board). After that it never repeats: A at the counter opens the shop right away. The flag is saved as "shopIntro". Leave by walking to the door and pressing A (or B).
- The Shop menu now has two tabs: Upgrades and Pickaxes.
- Wardrobe: a dressing corner on a wooden deck by the plaza (where the Co-op Camp used to be), with a coat stand, an open wardrobe cabinet and a tall mirror. Press A there to change your look (same screen as before).
- Pet Corner: a signpost on the plaza points down the alley behind the Shop. Willow sits on a crate by a fenced pen where all five pets play. She waves and calls out when you walk by. Press A at her stall to adopt pets, call them, rest them or buy the Second Pet Slot.
- The Stats Board in the Hall of Fame shows your stats in chalk on the board itself, and the Quest Board shows today's three quests as pinned notes with progress bars, rewards and a "Claim!" tab. A still opens the full screens (ore collection, claiming rewards).
- Code: source/places3d.c (Shop room, Wardrobe, Pet Corner, Barnaby and Willow), boards3d.c (board writing and signs, painted with the game font), npcui.c (dialogue box). PC preview: tools/places3d_preview.c, pictures in art-previews/places3d/.

### Economy, rebirths and upgrades (tuned with a playthrough bot)
- A bot that plays the real game code (playthrough-sim/rebalance-proposal/) was used to tune the pacing: 100% (every achievement, every pet at max level, floor 100 of Celestial World cleared) takes about 21 hours for a relaxed player.
- Money has no $1.5B cap any more; big amounts show as $1.25M, $3.4B, $7T.
- Rebirths: blocks get 1.6x tougher each rebirth (your damage still doubles). Rebirth costs: $100K, $100M, $2B, $15B, $100B, $400B, then 1.65x more each time. Upgrade prices rise 1.75x per rebirth.
- No boss when you re-dig a world's last floor (it used to be a money farm).
- 9 new achievements (34 total): break 250K blocks, reach floor 300 depth, earn $1 trillion, mine 25 Celestium, defeat 10 and 50 bosses, raise one pet / every pet to max level, rebirth 15 times. Speedrunner is now "Rebirth within 1 hour".
- Idle money: every hour the game is off adds 2% of the money you hold (up to 24 hours, so +48% at most), shown when you load.
- Damage is 10% lower overall (PLAYER_DMG_PCT 90), never below 1.0.
- Every ore sells for 15% less (ORE_VALUE_PCT 85). This also lowers chest cash, boss payouts and quest rewards, which are all based on ore value. Achievements still add +2% each.
- Upgrades are pricier and there are more of them (playtest: money piled up too fast early):
  - All upgrade prices x4 (UPGRADE_COST_PCT 400).
  - Click Damage: +0.5 damage per level instead of +1, max Lv 80 (+20 per rebirth, up to 400).
  - Ore Value: +10% per level instead of +25%, max Lv 15 (+3 per rebirth, up to 60), from $2,000.
  - New: Lucky Find (+0.5% lucky drops per level, Lv 20), Crit Power (crits start at x20 instead of x30, +2 per level up to x50, Lv 15), Pet Training (+5% pet damage per level, Lv 20) and Treasure Hunter (+2% chest chance per floor per level, Lv 15).
  - The Shop's upgrade list scrolls (7 rows show at a time).

## Known issues
- Co-op (3D beta): not yet tested on real hardware. Both 3DS systems need the same build.
- Debug cheats are still on (ZL opens the cheat menu). Turn off DEBUG_CHEATS in main.c before a release. L and Select are now game buttons (depth view and Mine Cart).
- 3D beta: the 2D depth view is not used in the 3D beta.
- Rebirth 5 and beyond don't unlock a new world yet (there are 4 worlds after Haven World).

## Tasklist

Items marked DONE are in the game's code.

1 (DONE, drawn in code instead of imported images): Learn if importing sprites / pixel art is possible. (For Decoration purposes)

2 (DONE): Learn if sound effects are possible. And include in game music as well. 

3 (DONE): Rebind Cheat commands to L and zL  and allow the user to jump with B just for fun, maybe we can use that in the future.

4 (DONE): For Rebirthing, There should be a soft non instrusive notification saying "rebirthing has been unlocked", the character needs to walk to the right of the screen and press X to enter the "Rebirth Room" screen. 
4a: Top Screen becomes a new new screen with design of a cool rebirth room. Bottom Screen becomes a room with a red carpet following up to an NPC, once you walk up to the NPC a prompt pops up asking the user if they would like to rebirth or not. It Requires 100k cash to do so.

If Yes: Reset all user stats but give permanent, non eraseable, Rebirth Stats, which include 2x Click Damage, and 1.5x Ore Value bonus. These stats are stackable with each rebirth.

If No: Send user back to level 76 but allow them to rebirth at anytime afterwards. 

After the user says yes, do an explosion effect with sound and it makes the screen go black, then it warps everything back and your back to level 1 but now you can go to the right and go to the first Rebirth Cave.
The first Rebirth Cave has 2.25x ore health, but 1.75x ore value increase as well. the ores can retain the same generation scheme, but have a slight red tint to them all, this should be more of a dark red cave.

5 (DONE): Switching upgrades: The Click Damage Upgrade needs to be for single clicks only. When the user unlocks Fast Clicks, this upgrade will not affect holding clicks via Fast Clicks. Instead, When the user unlocks Fast Clicks, a new upgrade appears called Fast Clicks Damage, this will increase the damage of the fast clicks only. The Singular click should by default be stronger than the hold clicks, the user does not need to singular tap if they do not want to once they have unlocked Fast Clicks. 

6 (DONE): Balancing / Level Generation: To Accomodate the new upgrades, the levels should be slightly harder. I am noticing that as soon as you switch sections every single new ore appears, you should see gradually see the new ores as you get through the levels. Example: Most expensive ore is more prominent in the last 15 levels, than the beginning section levels.

7 (DONE): Add potions to craft with the Ores. Double Fast Clicks Potion(2x fast clicks speed), Triple Fast Clicks Potion(3x fast clicks speed), Double Money Potion(2x money), Triple Money Potion(3x money), Double Luck Potion(2x chance for higher valued ores), Triple Luck Potion(3x chance for higher valued ores) The double potions should be craftable within levels 26-50 and triple at 76-100. It should not be super easy to make though, it should take the user sometime to acquire them.

8 (DONE, autosaves to sdmc:/3ds/MinersHaven.sav): Add saves / savestates so the player can close the game and come back right where they just were.

9 (DONE): Pickaxe tiers, pets, achievements, and the Hall of Fame area left of town with stats.

10 (DONE): Add more worlds (Frost, Fungal, Celestial) so later rebirths unlock something new, each with 6 songs.

11 (DONE): Boss floors every 25 floors, a daily Quest Board, and decorative cave hazards.

12: Playtest and tune the new faster progression numbers.

13: Hook up the new icon (Makefile ICON line) and, later, build a CIA with the banner and jingle. Steps are in assets/README.md.

14 (DONE): Fishing at the Riverside, town weather events (gold rush, meteor shower) and a traveling merchant that sells x4 / x5 potions on some nights.

15 (DONE): Golden floors, a combo meter, a Mine Cart that auto-sells, and a top-screen depth view that follows you down.

15 (DONE): Fish Log with night-only and weather-only fish and completion rewards.
