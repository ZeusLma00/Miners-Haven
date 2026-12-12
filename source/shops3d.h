// Every world's Shop is its own place (chase, Dec 12): Haven keeps Barnaby's
// timber shop (places3d.c); the rebirth worlds get their own room, shop front
// dressing, name and keeper (shopkeep3d.c):
//   1 Crimson   THE EMBER FORGE        a smithy: basalt, iron, a roaring forge
//   2 Frost     FROSTBITE OUTFITTERS   a log cabin trading post: furs, a stove, ice
//   3 Fungal    SPORE & SPROUT         a mushroom grotto: glowing caps, roots, jars
//   4 Celestial STARFALL EMPORIUM      an observatory: marble, stars, an orrery
// All rooms share the Shop's layout (same walls, counter, rack and collision),
// only what fills it changes. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// The Shop room (its own coordinates, far from the town)
#define SHOP_Z0    294.0f                  // back wall (counter side)
#define SHOP_Z1    302.0f                  // front wall (door)
#define SHOP_HX      5.0f                  // half width
#define SHOP_H       3.6f
#define COUNTER_Z0 295.6f
#define COUNTER_Z1 296.5f
#define COUNTER_HX   3.0f
#define BARNABY_Z  295.0f                  // where the keeper stands...
#define BARNABY_STEP 0.42f                 // ...on a step behind the counter

const char* shops3dName(int world);        // "THE SHOP", "THE EMBER FORGE", ...
const char* shops3dMotto(int world);       // the line under the name on the sign

// ---- the room (worlds 1..4; called from places3d.c's room build) ----
void shops3dBuildRoom(int world, const C3State* s, const C3Camera* cam);
void shops3dLight(int world, const C3State* s, float x, float y, float z, float shade, float out[3]);
void shops3dFog(int world, float out[3]);
void shops3dRackTint(int world, float frame[3], float board[3]);   // the tool rack's wood, per world

// ---- the shop front in town (the facade stays; props stand around it) ----
// part 1: what never moves (baked into the static town), 2: what moves (fire, spores, orbs)
void shops3dBuildOutside(const C3State* s, int part);
bool shops3dOutsideSolid(int world, float x, float z);
