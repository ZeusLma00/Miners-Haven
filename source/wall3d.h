// Living cave walls (3D beta): a subtle animation on every mine section's
// back wall, on top of the wall's own texture and the normal cave lighting.
//   - a per-vertex glow that moves over the wall (flowing magma, a crimson
//     heartbeat, an icy shimmer, bioluminescent breathing...), and
//   - a few small sprites near the camera (crystal glints, embers, spores,
//     drips, snow, bubbles).
// The texture is never changed: the glow only scales/adds to the vertex
// color, so each wall keeps its look. Cost: a table sine per wall corner and
// at most WALL3D_MAX_MOTES extra quads per frame. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

#define WALL3D_MAX_MOTES 40

// The glow on one wall corner: its lit color becomes color * (*mul) + add.
// section = blockart.h SEC_*, x/y/z = the corner, frame = game frame (60 / s).
void wall3dGlow(int section, float x, float y, float z, int frame, float* mul, float add[3]);

// A camera-facing sprite (tile = tex3d.h MT_*, col = color multiplier, may go over 1)
typedef struct { float x, y, z, size, col[3]; int tile; } WallMote;
// Where the walls are, for wall3dMotes (filled by cave3d.c):
//   sectionAt(z, &halfW): the section of the dug-out cave at z (-1 = not in the open cave),
//                         halfW = the side walls' x (they stand at -halfW and +halfW)
//   open(x, y, z):        that wall spot is bare rock you can see (not covered by an ore block)
typedef int  (*Wall3dSectionAt)(float z, float* halfW);
typedef bool (*Wall3dOpen)(float x, float y, float z);
// Fills out[] (WALL3D_MAX_MOTES) with this frame's sprites around the eye; fwdX/fwdZ = look direction.
int wall3dMotes(int frame, const float eye[3], float fwdX, float fwdZ,
                Wall3dSectionAt sectionAt, Wall3dOpen open, WallMote* out);
