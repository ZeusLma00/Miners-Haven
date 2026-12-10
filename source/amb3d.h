// Ambient particles for the 3D town (3D beta, V1.1.1): a little life in the
// air around you in every world, by day and by night.
//   Haven:     dandelion fluff, butterflies and falling leaves by day; fireflies at night
//   Crimson:   embers rising, ash flakes tumbling down, heat sparks
//   Frost:     snowflakes of every size; diamond-dust glints in the sun
//   Fungal:    glowing spores drifting up, puff seeds, bioluminescent motes at night
//   Celestial: twinkling stardust, slow rising light orbs, falling petals
// Particles live in a box that wraps round the camera (world-fixed while you
// walk, recycled at the edges, shrunk near them so nothing pops). Cost: at
// most AMB3D_MAX camera-facing quads a frame. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

#define AMB3D_MAX 96

// tile = tex3d.h MT_*; w/h = quad size (w shrinks for a butterfly's flap), rot = spin in the
// view plane (radians), col = color multiplier (already lit; may go over 1 for glowing ones)
typedef struct { float x, y, z, w, h, rot, col[3]; int tile; } AmbMote;

// world = 0 Haven .. 4 Celestial; daylight 0 (night) .. 1 (day); light = outdoor light 0..1 (rgb)
// eye = camera; fwdX/fwdZ = look direction. Returns how many of out[AMB3D_MAX] are filled.
// Nothing spawns where z < minZ (the cliff / cave side of town).
int amb3dMotes(int world, int frame, float daylight, const float light[3],
               const float eye[3], float fwdX, float fwdZ, float minZ, AmbMote* out);
