// Each world's town decorations as real 3D voxel models (chase #38, V1.2.0):
// three props per world, the trees / bushes around town (each world's own kind:
// pines, dead trees, snowy pines, giant mushrooms, crystal spires) and the lamp posts.
// Models are meshed once per world (deco3dBake); what stands still is then baked into mesh3d.h's placed
// models and costs next to nothing per frame. The Celestial World's are in celdeco3d.c.
// Plain C, no 3DS headers (the PC preview builds it too).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

// The models anyone can place (deco3dPlace)
enum { DECO_PROP0, DECO_PROP1, DECO_PROP2, DECO_TREE_BIG, DECO_TREE, DECO_TREE_SMALL, DECO_BUSH, DECO_LAMP,
       DECO_FAR0, DECO_FAR1, DECO_CEL_END,         // two big things a world, far behind the fence and on the hill, their front +z: windmill, cherry
                                                   // tree / basalt and lava, dragon bones / ice spires, frozen waterfall / bell mushroom, fungus trunk
       DECO_ISLAND = DECO_FAR0, DECO_RUIN };       // the Celestial World's: islands floating round its town (their y = the top, not the feet)

// Builds this world's voxel models. Call when the world changes.
void deco3dBake(int world);
// This frame: what moves, and the light on the rest. eye = the camera position.
void deco3dBuild(const C3State* s, const float eye[3]);
// Placing models: between deco3dBakeBegin and deco3dBakeEnd only (cave3d.c townModelsBake), inside meshModelsBegin / End.
void deco3dBakeBegin(void);
void deco3dBakeEnd(void);
void deco3dPlaceAll(void);          // the props and lamp posts
void deco3dPlace(int model, float x, float y, float z, float scale, float yaw);   // one model, feet at x, y, z (the trees cave3d.c scatters round town)
unsigned deco3dVersion(void);       // changes when the models do (another world): place them again
int  deco3dLamps(float at[][3], int cap); // where the lamp posts' lights are; returns how many
// The props and lamp posts block walking.
bool deco3dSolid(int world, float x, float z);

void deco3dForceLod(int lv);        // -1 = by Graphics detail (normal); 0..2 = this copy: full, half, quarter
