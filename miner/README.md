# Miner's Haven: 3DS Edition

Welcome to Miner's Haven! This is a 2D mining game that was vibe coded with Claude, written by Chase Belmont.

This game is meant to be taken half seriously but I would actually like to try and make something long term thats fun, I'm going to try to get animations, proper sprites, balancing, and content to the best that I can do (with Claude). Right now it only works on 3DS but since it is so simple I can potentially make it a crossplay experience with DSi.

## What's new (December 2026)

### Sound and music
- Sound effects for mining (3 variations), breaking blocks, selling, drinking potions and using the portal, plus the rebirth explosion.
- Three music tracks: Haven (town), Rebirth Room, and Rebirth Cave 1.
- All audio is generated in code (source/sound.c), so there are no sound files to ship with the game.

### Pixel art and day/night
- Pixel art scenery for the town: sky, sun, moon, stars, clouds, mountains, trees, buildings, lamp posts and fireflies.
- A proper miner sprite that faces the way you walk.
- Mine walls change theme as you go deeper: topsoil, stone, crystal and magma in the first cave, and crimson and void in the Rebirth Cave.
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
- A new Hall of Fame area to the left of town, with a Stats Board, a Trophy Hall for achievements, and an empty plot saved for a future building.

### Saves
- New save format (version 4) that remembers things by name, so adding new ores, upgrades, pets or achievements won't break old saves. Old v4.2 saves are converted automatically, and a backup is kept.

## Known issues
- Debug cheats are still on (L = +$100k, ZL = skip floor, ZR = +1 minute on the clock, Select = free ores). Turn off DEBUG_CHEATS in main.c before a release.
- There's only one Rebirth Cave so far, so rebirthing a second time doesn't unlock anything new yet.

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

10: Add a second Rebirth Cave so later rebirths unlock something new.

11: Playtest and tune the new faster progression numbers.
