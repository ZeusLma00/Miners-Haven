# Miner's Haven 3D: logo and CIA assets (3D beta)

This is the 3D beta's own art: the logo, icon and banner say **Miner's Haven 3D** (gold extruded letters plus a crystal-blue 3D). The Makefile already uses these files (ICON, BANNER_IMAGE, BANNER_AUDIO) and `make cia` builds MinersHaven3D.cia.

Everything here is drawn and synthesized in code, the same way as the game's
scenery and sounds. The icon and the banner picture are rendered from the game's
own voxel models, so they match what you see in the game.

| File | What it is |
|---|---|
| `icon.png` | 48x48 HOME Menu icon (Max with his Diamond Pickaxe, gold and diamond ore, crystal 3D badge) |
| `banner.png` | 256x128 CIA banner image (logo, Max, a gold ore block, the Mine Cart, ore of all five worlds) |
| `banner_jingle.wav` | 2.85 s banner tune: three pickaxe strikes, the rock breaks, the title song's hook, the Mine Cart's bell. 44.1 kHz, 16-bit **stereo** PCM (banner audio must be under 3 s; keep it stereo 16-bit, the first mono 32 kHz version played as noise on the HOME Menu) |
| `logo.png` | Full logo for sharing (6x the native pixel art) |
| `logo_transparent.png` | Same logo with no cave background, for putting on other art |
| `logo_native.png` | The logo at 1:1 pixels (248x156), for scaling yourself |
| `previews/` | Enlarged previews and a HOME Menu mock-up |
| `tools/make_home_art.sh` | Regenerates the icon, banner picture, previews and jingle in one go (needs gcc, python3, numpy, Pillow) |
| `tools/icon_art.py` | Draws the icon and banner from the models that `tools/home_art_dump.c` (repo folder `tools/`) writes out |
| `tools/banner_jingle.c` | The jingle |
| `tools/logo_art.py` | Regenerates the three logo files: `python3 tools/logo_art.py assets` (needs Pillow) |

The sound when the game opens isn't a file: it's `SFX_GAME_START` in `source/sound.c`.

## 1. Put the icon on the .3dsx (do this whenever you like)

The Makefile already supports a custom icon, it just isn't pointed at one.
Add one line next to `APP_AUTHOR`:

```make
APP_AUTHOR  := Chase Belmont
ICON        := assets/icon.png
```

You might also want to bump `APP_DESCRIPTION` (it still says v.4.2). Then run
`make clean && make`. The icon goes into `MinersHaven.smdh`, which is baked into
the .3dsx, so the Homebrew Launcher will show the miner instead of the default icon.

## 2. Build a CIA later

A CIA needs two extra tools besides devkitPro:
[bannertool](https://github.com/Steveice10/bannertool) and makerom from
[Project_CTR](https://github.com/3DSGuy/Project_CTR) (put both on your PATH).

**a. Make the banner and the CIA icon** (from the `MinersHaven` folder):

```sh
bannertool makebanner -i assets/banner.png -a assets/banner_jingle.wav -o build/banner.bnr
bannertool makesmdh -s "Miner's Haven" -l "Miner's Haven: 3DS Edition" -p "Chase Belmont" \
    -i assets/icon.png -o build/icon.icn
```

**b. RSF file:** `MinersHaven.rsf` is now included in the project folder (Dec 6), so you can skip this step. For reference, what it does: This sets the title, product code and a
unique ID so it doesn't clash with other installed titles. Start from the
standard homebrew template that ships with most 3DS CIA projects (for example the
`template.rsf` in [buildtools](https://github.com/Steveice10/buildtools/tree/master/3ds)),
then set:

- `Title: MinersHaven`
- `ProductCode: CTR-H-MNHV` (any code works for homebrew)
- `UniqueId: 0xF4A21` (pick any value in the 0xF0000 to 0xFFFFF homebrew range; keep it the same forever so updates install over the old one)

**c. Build the CIA** after a normal `make`:

```sh
makerom -f cia -o MinersHaven.cia -target t -exefslogo \
    -elf MinersHaven.elf -rsf MinersHaven.rsf \
    -icon build/icon.icn -banner build/banner.bnr
```

Install `MinersHaven.cia` with FBI. The HOME Menu will show `icon.png` as the
app icon and, when it's selected, `banner.png` on the top screen with the jingle.

Once this works, the three commands can become a `cia` target in the Makefile so
`make cia` does it all.

**Saves:** the game saves to `sdmc:/3ds/MinersHaven.sav` on the SD card, so the
CIA and the .3dsx share the same save file.
