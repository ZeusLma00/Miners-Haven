// The Worlds Portal and the Rebirth portal in the 3D town.
//   Worlds Portal   the stone arch round its swirling red gateway: dressed stones, a red keystone, a
//                   gem for each world, crystal lanterns, and the mine cart heaped with their ore
//   Rebirth portal  a phoenix of amethyst and gold: its wings spread from a ring of rune stones, its
//                   head over the ring, the violet vortex turning inside, on marble steps
// Plain C, drawn into TEX_MISC.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// The part that never moves, for the static town layer (cave3d.c buildPlaced, part 1)
void portals3dBuildStatic(int which, float x, float z, int dir);
// The light, every frame. From cave3d.c buildPlaced: which 0 = Worlds Portal, 1 = Rebirth portal; (x, z) = middle of
// the front at the ground, dir = which way it faces (0 +z, 1 +x, 2 -z, 3 -x). True = drawn.
bool portals3dBuild(int which, float x, float z, int dir, const C3State* s);

// Just the Rebirth vortex (a funnel of violet light, ribbons winding into its white heart),
// for other portals (the Rebirth Room's exit). center = middle of the disc; right / up = unit
// vectors across it; normal = unit vector out of the front (toward the viewer); radius in world
// units (about 0.4 of it deep). camEye = this frame's camera.
void portals3dDrawVortex(const float center[3], const float right[3], const float up[3], const float normal[3],
                         float radius, int frame, const float camEye[3]);
