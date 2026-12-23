// Where things sit in the block art atlas, and the mine sections (cave types).
// Plain C, no 3DS headers: cave3d.c, wall3d.c and the PC previews use it too.
//
// The atlas is 512 x 512 RGBA8 (row 0 = top):
//   x   0..255, y  0.. 63: 16x16 slots, 16 per row: ores (15x15, the bottom screen), 7 crack stages
//   x   0..255, y 64..255: the CURRENT world's back walls, 64x64 each, 4 per row (up to 12)
//   x 256..511, y  0..191: HD ores for the 3D view, 32x32 slots, 8 per row (41 ores + 7 cracks)
//   y 256..511: more 64x64 walls, 8 per row (blockArtSlotXY): the world's finale wall, the bottom
//             screen's lead-in wall, then the seam walls: one cave type growing into the next (blockArtView)
#pragma once
#include <stdbool.h>

#define BLOCKART_W       512
#define BLOCKART_H       512
#define BLOCKART_HD      32          // HD ore size
#define BLOCKART_HD_X0   256         // HD slots start here
#define BLOCKART_WALL_Y0 64
#define BLOCKART_ORES    41          // = ORE_ART_COUNT
#define BLOCKART_CRACK   BLOCKART_ORES   // first crack slot
#define BLOCKART_CRACKS  7           // crack stages (tools/crack_gen.py)

// How cracked a block looks: 0 = untouched, 1 (first hit) .. BLOCKART_CRACKS (about to break).
// Only from its health, so both screens and every player in co-op show the same stage.
static inline int blockCrackStage(int hp, int maxHp) {
    if (maxHp <= 0 || hp >= maxHp) return 0;
    if (hp < 0) hp = 0;
    return 1 + (int)((long long)(maxHp - hp) * BLOCKART_CRACKS / ((long long)maxHp + 1));
}

// Mine sections: every world has its own cave type for each 25-floor band,
// so the cave changes after every boss. Haven 4, Crimson 6, Frost 8, Fungal 10, Celestial 12.
// A world's very last floor (its final boss) is a finale cave.
enum {
    SEC_TOPSOIL, SEC_STONE, SEC_CRYSTAL, SEC_MAGMA,                                  // Haven World
    SEC_ASHEN, SEC_CRIMSON, SEC_BLOODSTONE, SEC_OBSIDIAN, SEC_VOID, SEC_HELLFORGE,   // Crimson World
    SEC_FROST, SEC_SNOWDRIFT, SEC_ICICLE, SEC_GLACIER, SEC_RIME, SEC_AURORA,
    SEC_PERMAFROST, SEC_ABSZERO,                                                     // Frost World
    SEC_FUNGAL, SEC_MOSS, SEC_SPORE, SEC_TOXIC, SEC_ROOTWOOD, SEC_GLOWCAP, SEC_HIVE,
    SEC_LICHEN, SEC_MARROW, SEC_MOTHER,                                              // Fungal World
    SEC_RIFT, SEC_MOONSTONE, SEC_COMET, SEC_STARFORGE, SEC_PRISM, SEC_GRAVITY,
    SEC_CONSTELLATION, SEC_SOLAR, SEC_REEF, SEC_ECLIPSE, SEC_QUASAR, SEC_HORIZON,    // Celestial World
    SEC_FINALE,                      // the last boss floor of each world has a cave of its own: SEC_FINALE + world
    SEC_FINALE_LAST = SEC_FINALE + 4,
    NUM_SECTIONS
};
#define SEC_FLOORS     25            // floors per section (a boss ends each one)
#define WALL_SLOTS_MAX 12            // walls of one world in the atlas at once

int  mineSection(int cave, int floor);         // which section a floor of a world is
int  blockArtWallSlot(int section);            // its wall's slot in the atlas (0..11) while its world is baked

// Wall slots past the world's own
#define WALL_SLOT_FINALE WALL_SLOTS_MAX       // the world's finale cave (its last boss floor)
#define WALL_SLOT_LEAD  (WALL_SLOTS_MAX + 1)  // bottom screen: the wall of a lead-in floor
#define WALL_SLOT_SEAM  (WALL_SLOTS_MAX + 2)  // the seam walls: 4 ways a wall can face x SEAM_TILES down the mine
static inline void blockArtSlotXY(int slot, int* px, int* py) {      // a wall slot's place in the atlas
    if (slot < WALL_SLOTS_MAX) { *px = (slot % 4) * 64; *py = BLOCKART_WALL_Y0 + (slot / 4) * 64; }
    else { slot -= WALL_SLOTS_MAX; *px = (slot % 8) * 64; *py = 256 + (slot / 8) * 64; }
}

// How one cave type turns into the next (chase V1.8.1): the last LEAD_FLOORS floors of every
// SEC_FLOORS show more and more of the next type, which takes over in the first SEAM_LAST blocks after.
enum { SEAM_LEFT, SEAM_RIGHT, SEAM_FLOOR, SEAM_CEIL, NUM_SEAM_DIRS };
#define LEAD_FLOORS 2
#define SEAM_LAST   4                // blocks
#define SEAM_TILE   4                // blocks in one 64 pixel wall
#define SEAM_TILES  4                // enough for the longest: a floor of 8 + a boss floor of 4 + SEAM_LAST
#define NUM_SEAMS   (NUM_SEAM_DIRS * SEAM_TILES)
static inline float seamMix(float t) {        // t = 0..1 along the way: how much of the next type shows
    return t <= 0 ? 0 : t >= 1 ? 1 : t * (0.4f + 0.6f * t);
}
// The finale cave is one floor, so the LEAD_FLOORS before it do the whole change.
// The cave type a floor's walls turn into if it's a lead-in floor, else -1. *last: the last lead-in floor before it.
int  mineLeadsTo(int cave, int floor, int* last);
// What the 3D view shows this frame (cave3d.c): the cave type round the eye, and the change of cave
// type in or near view, if any: secA turns into secB (secA = -1: none) from z0 down, over len blocks.
// These walls are the ones that move. hurry 2: it's in view, have the seam walls ready when this returns;
// 0: they're worked out a piece a frame, ahead of time; 1: two pieces (riding the cart).
void blockArtView(int secEye, int secA, int secB, int z0, int len, float eyeZ, int hurry);
const char* mineSectionName(int section);
