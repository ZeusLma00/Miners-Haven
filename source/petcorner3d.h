// Willow's Pet Corner in the 3D town, one of its own for every world (chase, Dec 23 2026). Each is
// the pen you see in Willow's menu, built for real:
//   Haven      The Meadow Pen       a little red-roofed barn, an apple tree, a lily pond, molehills
//   Crimson    The Ember Den        a horned basalt den full of embers, a lavafall, a nest of dragon eggs
//   Frost      The Frost Kennel     an igloo, a pine strung with lights, a frozen pond, a snow yeti
//   Fungal     The Mushroom Burrow  a toadstool house, glowcaps, a toad pond, root fences
//   Celestial  The Star Nursery     a domed shrine, an orrery, a moon pool, a marble balustrade
// Everything that stands still is voxel models meshed once per world and baked into the static town
// layer (no CPU work per frame); only the gate, fire, water, lights and the like are drawn each frame.
// Willow, the pets and the adopting walk stay in places3d.c. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

#define PC_ALLEY_Z   12.45f          // the alley between the Marketplace and the Shop
#define PC_WILLOW_X (-19.3f)
#define PC_PEN_X0   (-23.6f)
#define PC_PEN_X1   (-20.4f)
#define PC_PEN_Z0     9.2f
#define PC_PEN_Z1    15.8f
// the gate: the last stretch of the east fence, hinged on the corner post
#define PC_GATE_W   ((PC_PEN_Z1 - PC_PEN_Z0) / 6)
#define PC_GATE_Z   (PC_PEN_Z1 - PC_GATE_W * 0.5f)

void petCorner3dBuildStatic(const C3State* s);                       // while the static town layer is baked
void petCorner3dRetry(int world);                                    // every frame in town: if memory was short, tries again
unsigned petCorner3dVersion(void);                                   // changes when that worked: bake the town again
void petCorner3dBuildDynamic(const C3State* s, const float eye[3], float gateOpen);   // every frame (gateOpen 0 shut .. 1 wide)
bool petCorner3dSolid(int world, float x, float z);
bool petCorner3dKeepClear(float x, float z);                         // no trees or bushes here
// A pet walking in the pen from (*x, *z) toward (tx, tz): keeps it off the ponds, nests and rocks
void petCorner3dKeepOff(int world, float* x, float* z, float tx, float tz, float step);
bool petCorner3dFree(int world, float x, float z);                   // a good spot in the pen for a pet to go to
