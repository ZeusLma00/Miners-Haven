// The Trophy Walk (V1.7, idea 7): eight marble pedestals flanking the way to the Hall of Fame,
// each showing a trophy you've earned:
//   boss statues   a little boss ore golem per world, with that world's trick (nuggets, lava, ice, mushrooms, stars)
//   world keys     the key each final boss drops, bow up (keyart.c's models)
//   Drip fish      your catch mounted on a wooden shield, shades and gold chain on
//   tools          any pickaxe or drill you own
//   golden pets    a gold statue of a pet you raised to the top level
// Every trophy floats just over its cushion, slowly turning and lit from below in its own color.
// The pedestals never move and are baked with the town's trees and lamp posts (mesh3d.h, placed models); the trophies are meshed when
// they're placed (1/28-block voxels like the Wardrobe characters, with simpler copies further off).
// Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

#define TROPHY_SLOTS 8                  // 0-3 the west side (hall end first), 4-7 the east side
enum { TROPHY_NONE = -1, TROPHY_BOSS, TROPHY_KEY, TROPHY_DRIP, TROPHY_TOOL, TROPHY_PET, NUM_TROPHY_KINDS };   // saved: keep the order
typedef struct {
    int kind, idx;                      // TROPHY_* + world / FISH[] index / PICKS[] index / PETS[] index
} Trophy;

void trophy3dSet(int slot, const Trophy* t);         // what stands there now (call every frame, cheap when unchanged)
void trophy3dFocus(int slot);                        // the pedestal the menu is on: a ring of sparks goes round it (-1 = none)
void trophy3dPlaceAll(void);                         // the pedestals, among the town's placed models (cave3d.c townModelsMake)
void trophy3dBuild(const C3State* s, const float eye[3]);   // the trophies, every frame
bool trophy3dSolid(float x, float z);
int  trophy3dNear(float x, float z, float dist);     // the closest pedestal within dist, -1 = none
// Where the camera looks from while you arrange slot s
void trophy3dCamera(int slot, float eye[3], float target[3]);
