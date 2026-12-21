// Small procedural textures for the 3D town and cave (grass, paths, cliff
// rock, planks, water, beams) plus a misc atlas (chests, lanterns, rails,
// particles). Colors come from the world's 2D palette (sceneryWorldColors),
// so each world's 3D town matches its 2D town. Plain C, no 3DS headers.
#pragma once
#include <stdint.h>

enum { TX_GRASS, TX_PATH, TX_ROCK, TX_PLANK, TX_WATER, TX_DARKWOOD, TX_MISC,
       TX_WALL, TX_STONE, TX_ROOF,      // building outsides: timber-framed plaster, dressed stone, roof slates
       NUM_TX };
#define TX_SIZE       64      // the repeating textures are 64x64
#define TX_MISC_SIZE  256     // misc atlas: 8x8 tiles of 16x16 in the top-left 128x128, the tool materials
                              // (toolmat3d.c, 32x32 tiles) to the right of and below them

// Misc atlas tiles
enum {
    MT_WHITE = 0,
    MT_CHEST_FRONT = 1,       // + rarity (5)
    MT_CHEST_SIDE = 6,        // + rarity (5)
    MT_LANTERN = 11, MT_RAIL = 12, MT_SPARK = 13, MT_DOT = 14, MT_SIGN = 15,
    MT_TENT = 16, MT_FLAG = 17, MT_CART = 18, MT_ROPE = 19, MT_GLOW = 20,
    // ambient particles (amb3d.c): white/grey shapes, tinted by the vertex color
    MT_LEAF = 21, MT_FLAKE = 22, MT_WING = 23, MT_FLUFF = 24, MT_ORB = 25, MT_PETAL = 26,
    // town weather events (amb3d.c amb3dEventMotes): a gold coin, in its own colors
    MT_COIN = 27,
    // a pickaxe's swing trail (actors3d.c): white, see-through (alpha 250 at u = 0 down to a dither at u = 1)
    MT_TRAIL = 28,
};

typedef struct {
    uint8_t grass[3], grassTop[3], tuft[3], soil1[3], soil2[3], soil3[3], pebble[3];
    uint8_t mtn[3], mtnShade[3], cap[3], trunk[3];
    uint8_t flower[4][3];
    uint8_t waterDeep[3], waterMid[3], waterTop[3], waterShine[3];
    uint8_t chestWood[5][3], chestTrim[5][3];
} Tex3dPalette;

int  tex3dSize(int id);
void tex3dBuild(int id, uint32_t* out, const Tex3dPalette* p);   // out: size*size, 0xRRGGBBAA, row 0 = top
// uv rectangle of a misc tile (u0,v0 = top-left; v = 1 at the top row)
void tex3dMiscUV(int tile, float* u0, float* v0, float* u1, float* v1);
