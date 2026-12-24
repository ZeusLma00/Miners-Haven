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

#include "blockart_layout.h"   // atlas layout + the mine sections (SEC_*, mineSection)

// How a back wall's glow pixels (a / A) move (BackWallArt.anim)
enum { BWA_NONE, BWA_WORMS, BWA_FLOW, BWA_TWINKLE, BWA_PULSE, BWA_DRIP, BWA_SHIFT, BWA_RIPPLE };

typedef struct {
    const char* name;
    unsigned char pal[5][3];  // dark .. light
    unsigned char glow[3], glowHi[3];
    unsigned char anim;       // BWA_*
    const char* rows[64];     // 64x64, wraps at the edges. Letters: tools/cavefinish.py
    unsigned char halo;       // how much light its still glow throws on the rock round it (%)
    unsigned char glints;     // sparkles wandering over it at once (up to GLINT_MAX in blockart.c)
} BackWallArt;

extern const OreArt ORE_ART[ORE_ART_COUNT];
extern const char* const CRACK_ART[BLOCKART_CRACKS][15];   // blockart_cracks.c, tools/crack_gen.py
extern const BackWallArt BACKWALL_ART[NUM_SECTIONS];
extern const char* const ORE_HD[ORE_ART_COUNT][32];   // 32x32 HD ores for the 3D view (blockart_hd.c, tools/orehd_gen.py)
extern const char* const CRACK_HD[BLOCKART_CRACKS][32];

// Call once after C2D_Prepare() (builds the texture atlas), and blockArtExit() at the end.
void blockArtInit(void);
void blockArtExit(void);

// Bake the textures for a world: rgb[i] = ore i's color, tint = the
// world's block tint (same formula as caveTint in main.c), cave = the world
// (its cave types' back walls go into the atlas). Only call it when the world changes.
void blockArtBake(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb);

// Living back walls: the glow in the walls moves (lava flows, crystals twinkle,
// water drips, worms crawl...). Call every frame with the current world + floor:
// the floor's cave type and the ones the 3D view shows (blockArtView) are animated, one wall a frame.
void blockArtAnimate(int cave, int floor, int frame);

// One ore block, 15x15 at (x, y). shadePct darkens it (100 = untouched),
// crackStage 0 = no cracks, 1-7 = more and more cracked (blockCrackStage).
// The blocks are one textured quad each (C2D_TintMult darkens them).
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage);

// Back wall behind one dug-out cell (16x16 at x, y). cx, cy = cell position:
// each cell shows its own 16x16 piece of the section's 64x64 wall, so the
// design flows across neighbors. seed shifts the wall per floor. (Lead-in floors: the wall
// blockArtAnimate made for that floor, already showing some of the next cave type.)
void drawBackWall(int cave, int floor, float x, float y, int cx, int cy, unsigned seed);

// For the 3D view: the atlas pixels (0xRRGGBBAA, row 0 = top) and, on the
// 3DS, the GPU texture itself (NULL before blockArtInit).
const unsigned int* blockArtPixels(void);
#ifndef SCENERY_PREVIEW
C3D_Tex* blockArtTexture(void);
#endif
