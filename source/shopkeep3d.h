// The shopkeepers of the rebirth worlds (chase, Dec 12: every world's Shop is
// its own place). Haven keeps Barnaby (places3d.c); the other four worlds get
// their own keeper, built at the Wardrobe's detail (1 voxel = 1/28 block):
//   1 Crimson   Cinda, the smith of The Ember Forge
//   2 Frost     Sigrid, the fur trader of Frostbite Outfitters
//   3 Fungal    Granny Morel, the herbalist of Spore & Sprout
//   4 Celestial Astra, the stargazer of the Starfall Emporium
// Opal, who runs the Gem Cutter in every world's plaza, is built here too (SK_OPAL).
// So is Fizzwick, the Alchemist (SK_ALCH), who stands by the lab's door.
// Plain C (vox3d.h), no 3DS headers.
#pragma once
#include <stdbool.h>
#include "vox3d.h"

#define SK_PX (1.0f / 28.0f)
#define SK_OPAL 5                 // SK_OPAL + world (0..4): Opal of the plaza's Gem Cutter, dressed for that world. Same functions.
#define SK_ALCH 10                // SK_ALCH + world (0..4): Fizzwick, the Alchemist, the same way.

// Name ("Cinda") and the 8 x 8 dialogue portrait (rows of palette letters) of world w's keeper.
// World 0 is Barnaby: places3d.c answers for him.
const char* shopkeep3dName(int world);
const char* const* shopkeep3dFace(int world);
bool shopkeep3dFaceColor(int world, char c, unsigned char rgb[3]);

// Draws world w's keeper (worlds 1..4) standing at (x, y, z), facing yaw (c3 style, 0 = -z).
// headYaw turns the head (relative to the body), wave raises the right arm, talking moves the
// arms and head. light = c3pLight at the keeper. Into the current vox3d batch.
void shopkeep3dDraw(int world, float x, float y, float z, float yaw, float headYaw, bool wave, bool talking,
                    int frame, const float light[3]);
// Model quads of world w's keeper (for the preview / budget checks)
int  shopkeep3dQuads(int world);
