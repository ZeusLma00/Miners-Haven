// Each world's town decorations as real 3D voxel models (chase #38, V1.2.0):
// three props per world, the trees / bushes around town (each world's own kind:
// pines, dead trees, snowy pines, giant mushrooms, crystal spires) and the lamp
// posts, plus a painted stone medallion in the middle of the plaza (TEX_DECO).
// Models are meshed once per world (deco3dBake) and drawn into TEX_VOXW. The Celestial World's are in celdeco3d.c.
// Plain C, no 3DS headers (the PC preview builds it too).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

#define DECO_ATLAS 128            // 128 x 128 RGBA, row 0 = top (just the medallion now)
#define DECO_LOD_DIST 4.5f        // Graphics detail Low: past twice this (world units) models use their quarter-resolution copy

// The models anyone can place (deco3dPlace)
enum { DECO_PROP0, DECO_PROP1, DECO_PROP2, DECO_TREE_BIG, DECO_TREE, DECO_TREE_SMALL, DECO_BUSH, DECO_LAMP };

// Paints the medallion into pix (DECO_ATLAS^2, 0xRRGGBBAA) and builds this world's voxel models.
// Call when the world changes.
void deco3dBake(int world, uint32_t* pix);
// Adds this frame's medallion, props and lamps. eye = the camera position.
void deco3dBuild(const C3State* s, const float eye[3]);
// One model (feet at x, y, z), e.g. the trees cave3d.c scatters round town. Call after deco3dBuild.
void deco3dPlace(int model, float x, float y, float z, float scale, float yaw);
// The props and lamp posts block walking.
bool deco3dSolid(int world, float x, float z);

// part: 0 = everything, 1 = only what never moves (baked into the static town layer), 2 = only what moves
void deco3dBuildPart(const C3State* s, const float eye[3], int part);
void deco3dForceLod(int lv);        // -1 = pick detail by distance (normal); 0..2 = always that level
