// The 24 fish: one voxel model per species, used for everything that shows a
// fish. fish3d_geom.c draws the model (on the line, the catch leap, the Fish
// Log showcase) and the 2D icons are the same model seen from the side.
// Species order = FISH[] in main.c. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "vox3d.h"

#define FISHART_COUNT 24        // = FISH_SPECIES in main.c
#define FA_W 36                 // model grid: x 0 tail .. 35 head, y 0 belly .. 23 back, z 0..19 across
#define FA_H 24
#define FA_D 20
#define FA_PAL 13               // palette entries (index 0 = empty)

typedef struct {
    VoxCol pal[FA_PAL];
    float eyeX, eyeY, eyeZ;     // eye center, and how far out from the middle it sits (Drip shades)
    float neckX, neckUp, neckDown, neckZ, neckY;   // where the gold chain goes, and how thick the body is there
    float size;                 // blocks per voxel for the catch leap (big fish are bigger)
    int   wag;                  // FW_*
    bool  flat;                 // a ray: its icon is seen from above
} FishArt;
enum { FW_TAIL, FW_EEL, FW_RAY, FW_PUFF };             // how it swims

const FishArt* fishArtBuild(int species);              // paints the model into vox3d's scratch grid (then voxMesh it)
// The model from the side (rays: from above) with a dark outline, RGBA, row 0 = top.
#define FI_W (FA_W + 2)
#define FI_H (FA_H + 2)
void fishArtIcon(int species, unsigned char out[FI_H][FI_W][4]);
