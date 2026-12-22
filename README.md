# Miner's Haven 3D

![Miner's Haven 3D logo](assets/logo.png)

A 3D mining game for the Nintendo 3DS, written by Chase Belmont and vibe coded with Claude. It's meant to be taken half seriously, but the goal is a fun long-term game.

Walk into the cave, break blocks floor by floor, sell your ore in town, buy upgrades, beat the bosses, then rebirth into a new world.

**[Download the latest version](https://github.com/ZeusLma00/Miners-Haven/releases/latest)**

## Install

You need a 3DS with custom firmware, or the Azahar emulator.

1. Download the `MinersHaven3D` `.cia` from the latest release.
2. Install it with FBI.
3. From V1.8.1 on, the title screen tells you when there's a new version and installs it for you.

No sound? The game needs `dspfirm.cdc` on your SD card (`sdmc:/3ds/`). The DSP1 homebrew app makes it for you.

The "Dev Debug Build" `.3dsx` runs from the Homebrew Launcher and has a cheat menu (ZL, New 3DS only). It's there for testing.

The game is still in development, so a new version may not load your old saves. Saves are in `sdmc:/3ds/MinersHaven3D/`.

## Controls

| Button | What it does |
|---|---|
| Circle Pad | Walk |
| D-Pad, or C-Stick on New 3DS | Look around |
| A | Mine, talk, open doors and menus (hold to mine fast once you have Fast Clicks) |
| ZR (New 3DS) | Mine |
| B | Jump, or go back in menus |
| L (hold) | Sprint |
| R | Backpack |
| X | Ride the Mine Cart |
| Y | Choose what to sell at the Marketplace, or open the Fish Log at the dock |
| Select | Mine Cart auto-sell on/off |
| START | Pause, Settings, save and quit |
| L + D-Pad (co-op) | Ping a block or send a quick message |

The bottom screen has tabs for Home (with teleport buttons), Bag, Floor (tap blocks to mine them), Quests and Pets. First person view, 3D depth and graphics detail are in Settings.

## What's in the game

- **Five worlds:** Haven (100 floors), Crimson (150), Frost (200), Fungal (250) and Celestial (300), each with its own ores, music, Shop, pets and weather.
- **Bosses:** every 25th floor, with 60 seconds to win. A world's final boss drops the key you need to rebirth.
- **Rebirth:** pay the cost to start over with 2x damage, 1.5x ore value and the next world open. You keep your tools and pets, and pick a modifier for the new run.
- **Tools and upgrades:** 18 pickaxes and drills to forge, plus Shop upgrades, including a Mine Cart that sells your ore for you.
- **Pets:** 15 to adopt. They mine with you, level up and learn abilities.
- **Fishing:** 24 kinds of fish, each with a rare Drip version.
- **Around town:** daily quests and a weekly Big Job, potions, a traveling merchant, achievements, a Trophy Walk, and characters, hats and outfits to unlock.
- **Treasure:** chests in five rarities and rare golden floors.
- **Idle money:** you earn 2% of your cash for every hour you're away, up to 24 hours.

## Co-op

2 to 4 players can mine the same floor over local wireless, no internet needed. Pick Co-op on the title screen, then one player hosts and the others join.

- Everyone needs their own 3DS and the same version of the game.
- Co-op saves are separate from your single-player saves.
- Blocks and bosses get tougher with more players, and whoever breaks a block gets its ore.
- You can trade ores and pets, and chat.
- Rebirths and boss rematches need everyone to agree.

## Build it yourself

You need [devkitPro](https://devkitpro.org/wiki/Getting_Started) with devkitARM, libctru, citro2d and citro3d, plus `3ds-curl 3ds-mbedtls 3ds-jansson 3ds-zlib`.

```sh
make        # MinersHaven3D.3dsx, debug build with cheats
make cia    # MinersHaven3D.cia, no cheats (also needs python3, bannertool and makerom)
```

The code is in `source/`, and the art and sound are made in code too. [AGENTS.md](AGENTS.md) has the code map and the rules for contributing. The older 2D game is on the [`2D` branch](https://github.com/ZeusLma00/Miners-Haven/tree/2D).

## License

[GPL-3.0](LICENSE)
