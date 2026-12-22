// Ambient particles for the 3D town (3D beta, V1.1.1): a little life in the
// air around you in every world, by day and by night.
//   Haven:     dandelion fluff, butterflies and falling leaves by day; fireflies at night
//   Crimson:   embers rising, ash flakes tumbling down, heat sparks
//   Frost:     snowflakes of every size; diamond-dust glints in the sun
//   Fungal:    glowing spores drifting up, puff seeds, bioluminescent motes at night
//   Celestial: twinkling stardust, slow rising light orbs, falling petals
// Particles live in the world (V1.3.1): the ground is cut into squares, each with its own hashed
// slots, so a mote stays put while you walk; only squares in front of the camera within ~15 units
// are made (turn round and the ones behind you go, the ones ahead are already in place).
// Cost: at most AMB3D_MAX camera-facing quads a frame. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

#define AMB3D_MAX 160
extern float amb3dKeep;      // how much of every layer to show (1 = all): main.c thins them out while stereo 3D is on

// tile = tex3d.h MT_*; w/h = quad size (w shrinks for a butterfly's flap), rot = spin in the
// view plane (radians), col = color multiplier (already lit; may go over 1 for glowing ones)
// flat = lies on the ground (w along x, h along z, turned by rot round the up axis)
typedef struct { float x, y, z, w, h, rot, col[3]; int tile; int flat; } AmbMote;

// world = 0 Haven .. 4 Celestial; daylight 0 (night) .. 1 (day); light = outdoor light 0..1 (rgb)
// eye = camera; fwdX/fwdZ = look direction. Returns how many of out[AMB3D_MAX] are filled.
// Nothing spawns where z < minZ (the cliff / cave side of town).
int amb3dMotes(int world, int frame, float daylight, const float light[3],
               const float eye[3], float fwdX, float fwdZ, float minZ, AmbMote* out);

// Town weather events in 3D (V1.1.2), world-anchored like the motes above:
//   Gold Rush (kind 1):     spinning gold coins rain down, bounce and lie glinting on the ground,
//                           golden shimmer rising, sparkles on the cobbles
//   Meteor Shower (kind 2): meteorites streak down into town, flash, throw sparks, leave a
//                           glowing rock that cools and smokes on a scorch mark; star sparkles fall
// and one signature event per world (V1.7):
//   Ember Storm (3, Crimson):  sparks torn sideways by the wind, burning flakes landing and glowing out
//   Aurora Night (4, Frost):   colored light flecks hanging in waves, frost stars opening on the ground
//   Spore Bloom (5, Fungal):   puffs swelling on the ground, floating up and bursting into spores
//   Starfall (6, Celestial):   little stars drifting down with a dotted trail, twinkling out on the ground
//   Market Day (7, Haven):     paper confetti tumbling over the plaza
// (their voxel props around the plaza are in wx3d.c)
// strength 0..1 fades it in/out. blocked(x, z) = a building / the river there (no impact), may be NULL.
// The sky part (meteors streaking from a radiant, golden sunbeams) is scenery.c drawSky3D.
#define AMB3D_EV_MAX 128
int amb3dEventMotes(int kind, float strength, int frame, const float light[3],
                    const float eye[3], float fwdX, float fwdZ, float minZ,
                    bool (*blocked)(float x, float z), AmbMote* out);
