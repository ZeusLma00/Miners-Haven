// Where things sit in the block art atlas, and the mine sections (cave types).
// Plain C, no 3DS headers: cave3d.c, wall3d.c and the PC previews use it too.
//
// The atlas is 512 x 256 RGBA8 (row 0 = top):
//   x   0..255, y  0.. 63: 16x16 slots, 16 per row: ores (15x15, the bottom screen), 3 crack stages
//   x   0..255, y 64..255: the CURRENT world's back walls, 64x64 each, 4 per row (up to 12)
//   x 256..511, y  0..191: HD ores for the 3D view, 32x32 slots, 8 per row (41 ores + 3 cracks)
#pragma once

#define BLOCKART_W       512
#define BLOCKART_H       256
#define BLOCKART_HD      32          // HD ore size
#define BLOCKART_HD_X0   256         // HD slots start here
#define BLOCKART_WALL_Y0 64
#define BLOCKART_ORES    41          // = ORE_ART_COUNT
#define BLOCKART_CRACK   BLOCKART_ORES   // first crack slot (3 stages)

// Mine sections: every world has its own cave type for each 25-floor band,
// so the cave changes after every boss. Haven 4, Crimson 6, Frost 8, Fungal 10, Celestial 12.
enum {
    SEC_TOPSOIL, SEC_STONE, SEC_CRYSTAL, SEC_MAGMA,                                  // Haven World
    SEC_ASHEN, SEC_CRIMSON, SEC_BLOODSTONE, SEC_OBSIDIAN, SEC_VOID, SEC_HELLFORGE,   // Crimson World
    SEC_FROST, SEC_SNOWDRIFT, SEC_ICICLE, SEC_GLACIER, SEC_RIME, SEC_AURORA,
    SEC_PERMAFROST, SEC_ABSZERO,                                                     // Frost World
    SEC_FUNGAL, SEC_MOSS, SEC_SPORE, SEC_TOXIC, SEC_ROOTWOOD, SEC_GLOWCAP, SEC_HIVE,
    SEC_LICHEN, SEC_MARROW, SEC_MOTHER,                                              // Fungal World
    SEC_RIFT, SEC_MOONSTONE, SEC_COMET, SEC_STARFORGE, SEC_PRISM, SEC_GRAVITY,
    SEC_CONSTELLATION, SEC_SOLAR, SEC_REEF, SEC_ECLIPSE, SEC_QUASAR, SEC_HORIZON,    // Celestial World
    NUM_SECTIONS
};
#define SEC_FLOORS     25            // floors per section (a boss ends each one)
#define WALL_SLOTS_MAX 12            // walls of one world in the atlas at once

int  mineSection(int cave, int floor);         // which section a floor of a world is
int  blockArtWallSlot(int section);            // its wall's slot in the atlas (0..11) while its world is baked
const char* mineSectionName(int section);
