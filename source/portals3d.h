// The Worlds Portal and the Rebirth portal in the 3D town, as real 3D
// models animated like their 2D versions (scenery.c drawCavePortal and
// drawRebirthTemple): the swirling red gateway in its stone arch with the
// mine cart beside it, and the rune ring with its spinning violet vortex,
// pulsing runes, bobbing crystals, orbiting runes and rising sparks.
// Plain C, drawn into TEX_MISC through vox3d.c.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// From cave3d.c buildPlaced: which 0 = Worlds Portal, 1 = Rebirth portal; (x, z) = middle of
// the front at the ground, dir = which way it faces (0 +z, 1 +x, 2 -z, 3 -x). True = drawn.
bool portals3dBuild(int which, float x, float z, int dir, const C3State* s);

// Just the Rebirth vortex (dark disc, 3 spinning spiral arms that sink into it, pulsing core),
// for other portals (the Rebirth Room's exit). center = middle of the disc; right / up = unit
// vectors across it; normal = unit vector out of the front (toward the viewer); radius in world
// units (the town portal uses 17/14). camEye = this frame's camera.
void portals3dDrawVortex(const float center[3], const float right[3], const float up[3], const float normal[3],
                         float radius, int frame, const float camEye[3]);
