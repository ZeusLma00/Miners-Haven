// The writing on the 3D town's boards and signs, painted on the CPU into one
// texture (TEX_BOARD): the Stats Board (chalk on the green board), the Quest
// Board (three pinned notes), the Big Job's poster and the wooden signs of the Shop, Pet Corner and
// Wardrobe. Letters come from the game font's atlas (font_data.c), so the
// boards use the same Nunito letters as the menus. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BOARDS_TEX_W 512
#define BOARDS_TEX_H 512

enum { BOARD_STATS, BOARD_QUEST, SIGN_SHOP, SIGN_PETS, SIGN_WARD, SIGN_PETARROW,
       SIGN_UPGRADES, SIGN_PICKAXES, SIGN_EXIT, SIGN_CAVE, SIGN_SHOPFRONT, BOARD_BIGJOB, NUM_BOARD_AREAS };

#define BOARD_MAX_STATS 14
typedef struct { char label[24]; char value[40]; bool gold; } BoardStat;
typedef struct {
    char  text[48];        // "Mine 40 Copper"
    char  reward[48];      // "$12.5K" / "Ingredients for a Speed Potion"
    char  count[56];       // "12 / 40"
    float frac;            // progress 0..1
    int   state;           // 0 open, 1 ready to claim, 2 claimed
    bool  hasOre; unsigned char ore[3];   // ore swatch next to the heading
} BoardQuest;
typedef struct {
    BoardStat  stats[BOARD_MAX_STATS]; int nStats;
    char       statsFoot[48];             // "A: ore collection"
    BoardQuest quests[3]; int nQuests;
    char       questFoot[48];             // "New quests in 5h 12m"
    BoardQuest big;                       // the weekly Big Job, on its own poster (bigjob3d.c's post)
    char       bigTitle[24], bigShards[24], bigFoot[24];   // "Giant Hunt", "+5 Star Shards", "4 days left"
} BoardsInput;

void boardsInit(void);                                    // paints the boards' backgrounds and the signs
// Repaints the boards whose writing changed. True if pixels changed; *y0..*y1 = rows to upload.
// All of it the first time; after that one piece per call (a note takes a few ms), so while it's true, ask again soon.
bool boardsUpdate(const BoardsInput* in, int* y0, int* y1);
void boardsColumns(int* x0, int* x1);                     // the columns the last boardsUpdate touched
// The sign over the cave mouth reads "<world>" / "CAVE" (world in capitals, e.g. "FUNGAL").
// True if it changed; *y0..*y1 = rows to upload.
bool boardsSetCaveSign(int world, const char* name, int* y0, int* y1);   // world 0..4: what the sign is made of
const uint32_t* boardsPixels(void);                       // 0xRRGGBBAA, row 0 = top
void boardsArea(int area, int* x, int* y, int* w, int* h);
void boardsUV(int area, float* u0, float* v0, float* u1, float* v1);   // u0,v0 = top-left (v = 1 is row 0)

// Each world's Shop has its own signs (name, motto, labels, the board over the door in
// town), painted in that world's style: 0 Haven wood, 1 ember iron, 2 frosted wood,
// 3 mossy fungus, 4 starry marble. Returns true (and the rows to upload) when it changed.
bool boardsSetShopWorld(int world, const char* name, const char* motto, int* y0, int* y1);
