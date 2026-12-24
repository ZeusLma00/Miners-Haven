// The cave entrances: one of a kind for every world, built round the 4 x 3 mouth in the cliff.
//   Haven      an old timber mine: fieldstone, a shingled porch, the headframe with its turning wheel
//   Crimson    a horned skull of black rock with lava eyes, the mouth between its fangs, two lava falls
//   Frost      a frozen waterfall behind rune pillars, a crown of ice shards
//   Fungal     a giant glowing mushroom: you walk in through its trunk
//   Celestial  a midnight marble gate with gold trim and a turning star ring
//
// Everything that stands still is a list of finished quads (entrance3dBake, once per world) that goes
// into mesh3d's static town layer, so it costs no CPU time per frame; far away a simpler copy is
// drawn. Only the few moving pieces are built every frame. The surfaces are painted tiles in their own
// small atlas (TEX_GATE). Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

#define GATE_ATLAS 128            // 128 x 128 RGBA, 4 x 4 tiles of 32 x 32, row 0 = top

// Paints this world's tiles into pix (GATE_ATLAS^2, 0xRRGGBBAA) and builds its entrance. Call when the world changes.
void entrance3dBake(int world, uint32_t* pix);
// Every frame in town: an entrance there was no memory for is tried again, less and less often. When it works out,
// entrance3dVersion changes and the town has to be baked again
void entrance3dRetry(int world);
unsigned entrance3dVersion(void);
// Adds what never moves (called while the static town layer is baked)
void entrance3dBuildStatic(const C3State* s);
// This frame's moving pieces: the wheel, the lava, the star ring, sparks
void entrance3dBuild(const C3State* s, const float eye[3]);
// Walking and the third-person camera
bool entrance3dSolid(int world, float x, float z);
bool entrance3dCamSolid(int world, float x, float y, float z);
// Where the world's name hangs: the middle of the sign, its width (half as high) and how far it leans back
void entrance3dSign(int world, float* y, float* z, float* w, float* lean);
// The color of the light at the mouth (times a warm lantern's brightness)
const float* entrance3dLight(int world);
