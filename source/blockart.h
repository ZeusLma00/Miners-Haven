// Pixel-art ore blocks and mine back walls (bottom screen).
// The art is plain text maps in blockart_data.c, made by tools/blockart_gen.py.
// The maps are painted into one small texture at startup (256x256 RGBA8), so
// every block and back-wall cell is a single textured quad: a full field costs
// about 210 quads instead of thousands of rectangles.
#pragma once
#include "scenery.h"          // brings in citro2d (or the PC preview shim)

#define ORE_ART_COUNT 41      // must match NUM_TYPES in main.c (Dirt + 40 ores)

typedef struct {
    unsigned char host[3];    // the rock the ore sits in
    unsigned char accent[3];  // glow / patina / rune color
    const char* rows[15];
} OreArt;

// Mine sections: each has its own back wall behind dug-out blocks
enum {
    SEC_TOPSOIL, SEC_STONE, SEC_CRYSTAL, SEC_MAGMA,     // Haven World, floors 1-25 / 26-50 / 51-75 / 76-100
    SEC_CRIMSON, SEC_VOID,                              // Crimson World, 1-75 / 76-150
    SEC_FROST, SEC_GLACIER,                             // Frost World, 1-50 / 51-100
    SEC_FUNGAL, SEC_TOXIC,                              // Fungal World, 1-50 / 51-100
    SEC_RIFT, SEC_STARFORGE,                            // Celestial World, 1-50 / 51-100
    NUM_SECTIONS
};

typedef struct {
    const char* name;
    unsigned char pal[5][3];  // dark .. light
    unsigned char glow[3], glowHi[3];
    const char* rows[64];     // 64x64, wraps at the edges
} BackWallArt;

extern const OreArt ORE_ART[ORE_ART_COUNT];
extern const char* const CRACK_ART[3][15];
extern const BackWallArt BACKWALL_ART[NUM_SECTIONS];

// Call once after C2D_Prepare() (builds the texture atlas), and blockArtExit() at the end.
void blockArtInit(void);
void blockArtExit(void);

// Bake the ore textures for a world: rgb[i] = ore i's color, tint = the
// world's block tint (same formula as caveTint in main.c). Cheap; only call
// it when the world changes.
void blockArtBake(const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb);

// Living back walls: the Fungal Hollows worms crawl along their squiggles.
// Call every frame with the current world (does nothing outside the Fungal world).
void blockArtAnimate(int cave, int frame);

// One ore block, 15x15 at (x, y). shadePct darkens it (100 = untouched),
// crackStage 0 = no cracks, 1-3 = more and more cracked.
// The blocks are one textured quad each (C2D_TintMult darkens them).
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage);

int  mineSection(int cave, int floor);                 // which back wall a floor uses
const char* mineSectionName(int section);
// Back wall behind one dug-out cell (16x16 at x, y). cx, cy = cell position:
// each cell shows its own 16x16 piece of the section's 64x64 wall, so the
// design flows across neighbors. seed shifts the wall per floor.
void drawBackWall(int section, float x, float y, int cx, int cy, unsigned seed);

// For the 3D view: the atlas pixels (0xRRGGBBAA, row 0 = top) and, on the
// 3DS, the GPU texture itself (NULL before blockArtInit).
const unsigned int* blockArtPixels(void);
#ifndef SCENERY_PREVIEW
C3D_Tex* blockArtTexture(void);
#endif
