// The town's buildings as real 3D models, a different build in every world (chase, V1.8.2):
// the Marketplace, the Shop, the Alchemist, the Hall of Fame, the frames of the Quest Board and
// the Stats Board, the Wardrobe's pavilion and the Gem Cutter. They used to be flat 2D art on a box.
//   Haven      storybook village: timber frames, clay and slate tiles, flower boxes
//   Crimson    a foundry: basalt, riveted iron, brick stacks, molten seams
//   Frost      log cabins under thick snow, icicles, carved ice
//   Fungal     houses grown out of mushrooms: caps for roofs, stems for posts, moss
//   Celestial  marble and midnight tiles, gold trim, domes, an observatory
//
// bldg3d.c builds the geometry, bldg3d_tex.c paints its texture (TEX_BLDG: one 256 x 256 atlas per
// world, 32 pixels per world unit). All of it is baked into the static town layer (mesh3d.h), so it
// costs the CPU nothing per frame; only smoke, sparks and the like are built every frame
// (bldg3dBuildDynamic). Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

#define BLDG_ATLAS 256                      // RGBA, row 0 = top
enum { BLDG_MARKET, BLDG_SHOP, BLDG_ALCH, BLDG_HALL, BLDG_QUEST, BLDG_STATS, BLDG_WARDROBE, BLDG_GEMS, NUM_BLDG };

void  bldg3dPaint(int world, uint32_t* pix);            // paints the atlas (0xRRGGBBAA); call when the world changes
// One building's model, its front's middle at ground level at (x, z), facing dir (0 +z, 1 +x, 2 -z, 3 -x).
// Only while cave3d.c bakes the static town.
void  bldg3dBuild(int bldg, const C3State* s, float x, float z, int dir);
void  bldg3dBuildDynamic(const C3State* s, const float eye[3]);   // smoke, sparks, the Quest Board's "!"
// The solid part (cave3d.c PLACED): width along the front, height for the camera, how high its name floats
void  bldg3dSize(int bldg, float* w, float* bodyH, float* labelY);
// Where a board's writing goes, in the board's own space: x0..x1 to the viewer's right, y0 bottom..y1 top, how far out
void  bldg3dBoardRect(int bldg, float r[4], float* out);
// The Hall of Fame's glass case: one cup per achievement. True if it changed (the town needs a new bake: bldg3dVersion)
bool  bldg3dSetTrophies(const bool* done, int n);
unsigned bldg3dVersion(void);

// ---- the atlas (bldg3d_tex.c) ----
typedef struct { short x, y, w, h; } BTile;             // in pixels
enum {
    BT_STONE, BT_PLANK, BT_PLASTER, BT_ROOF_S,          // 64 x 64, repeating (2 x 2 units)
    BT_ROOF_A, BT_ROOF_M, BT_MARBLE, BT_INNER,
    BT_DOOR, BT_DOOR_A,                                 // 32 x 64
    BT_WIN, BT_WIN_LIT, BT_WIN_A, BT_WIN_A_LIT,         // 32 x 32
    BT_AWNING, BT_CRATE, BT_BANNER,                     // 32 x 32 (the awning's lower quarter is its scalloped edge), 32 x 32, 32 x 64
    BT_BEAM, BT_BEAM2, BT_TRIM, BT_FRIEZE,              // 64 x 16, grain along x
    BT_COLUMN, BT_STEM, BT_COVER,                       // 32 x 64, 32 x 64, 64 x 64 (snow, moss, slag... what lies on top of things)
    BT_COIN, BT_EMBLEM, BT_POTION, BT_STAR,             // 32 x 32 signs: Marketplace, Shop, Alchemist, Hall
    BT_PLAIN, BT_CUP, BT_CUP_EMPTY, BT_GEM, BT_WHITE,   // 16 x 16
    BT_LEAVES, BT_BARREL,                               // 32 x 32
    NUM_BT
};
extern const BTile BLDG_TILE[NUM_BT];
typedef struct {
    uint8_t stone[3], stone2[3], mortar[3], plank[3], plank2[3], plaster[3], plaster2[3];
    uint8_t roofM[3], roofS[3], roofA[3], beam[3], beam2[3], trim[3], marble[3], marble2[3];
    uint8_t clothA[3], clothB[3], door[3], doorA[3], glow[3], glowA[3], cover[3], leaf[3];
} BLook;
extern const BLook BLDG_LOOK[5];
