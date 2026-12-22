// Facades: the original 2D pixel art (buildings, boards, trees, pets, the
// miner, the mountain skyline) painted on the CPU into one RGBA texture
// atlas, so the 3D town shows exactly the same art as the 2D game.
//
// How: scenery.c and riverside.c are compiled a second time (facades_scn.c,
// facades_riv.c) with C2D_DrawRectSolid swapped for a tiny CPU rasterizer
// and a clock fixed at noon. Lighting is applied later by the 3D renderer
// (vertex colors), so the art is baked at full daylight.
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum {
    FAC_MARKET, FAC_SHOP, FAC_ALCH, FAC_PORTAL, FAC_TEMPLE,
    FAC_QUEST, FAC_QUEST_READY, FAC_STATS, FAC_TROPHY, FAC_WAGON, FAC_CAMP,
    FAC_LAMP, FAC_LAMP_LIT, FAC_TREE_BIG, FAC_TREE, FAC_TREE_SMALL, FAC_BUSH,
    FAC_PET0,                                   // 5 pets x 2 animation frames: FAC_PET0 + pet * 2 + anim
    FAC_MINER = FAC_PET0 + 10,                  // the miner (your Wardrobe look): idle, walk, swing up, swing down
    FAC_PARTNER = FAC_MINER + 4,                // the co-op partner in their own look (same 4 frames)
    FAC_PANORAMA = FAC_PARTNER + 4,             // mountains + treeline (sky is see-through), wraps around the town
    NUM_FACADES
};
#define FAC_MINER_IDLE  0
#define FAC_MINER_WALK  1
#define FAC_MINER_UP    2
#define FAC_MINER_DOWN  3

typedef struct {
    int16_t x, y, w, h;     // in atlas pixels (row 0 = top)
    int16_t foot;           // rows from the top of the rect down to the ground line
    int16_t cx;             // columns from the left of the rect to the art's anchor (x0 / center)
} FacRect;

#define FACADE_ATLAS_W 512
#define FACADE_ATLAS_H 512

typedef struct {
    int  world;             // 0..4 (= curCave)
    int  look[4];           // character, hat, outfit, pickaxe code (the baked sprites don't use it)
    int  partnerLook[4];    // co-op partner's look (FAC_PARTNER frames)
    const bool* trophies;   // achievements done (Trophy Hall art)
    int  nTrophies;
} FacadeInput;

// Paints every facade into pix (FACADE_ATLAS_W x FACADE_ATLAS_H, 0xRRGGBBAA,
// row 0 = top) and fills out[NUM_FACADES]. Takes a few ms; call it when the
// world, the look or the trophies change.
void facadesBake(const FacadeInput* in, uint32_t* pix, FacRect* out);
// One piece again, over its old place (the Hall of Fame's trophies). false = it no longer fits there: bake them all
bool facadesRebake(int id, const FacadeInput* in, uint32_t* pix, FacRect* rects);

// ---- internal (shared by facades.c, facades_scn.c, facades_riv.c) ----
void facBakeScenery(int id, int frame);          // facades_scn.c: draws facade id at its x0 (ground y = 190)
void facBakeRiver(int id, int frame);            // facades_riv.c
void facSetup(int world, const int look[4], const int partnerLook[4], const bool* trophies, int nTrophies);
int  facAnchorX(int id);                         // x0 / center the art was drawn at
