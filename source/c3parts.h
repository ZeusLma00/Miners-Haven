// Builders other files use to add geometry to cave3d.c's batches (rooms you
// walk into, places3d.c). Only call them while cave3d.c is building a frame
// (from a C3Room build() or places3dBuildTown): they light every vertex with
// the frame's lighting (cave3d.c lightAt, or the room's own light()).
// Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "cave3d.h"
#include "facades.h"
#include "mesh3d.h"

// A quad: o = top-left corner, U = right edge, V = down edge (texture space).
// Repeating textures (TEX_GRASS..TEX_DARKWOOD) are cut into tiles automatically.
void c3pFace(int tex, const float o[3], const float U[3], const float V[3],
             float u0, float v0, float u1, float v1, float shade, float glow);
void c3pFaceTint(int tex, const float o[3], const float U[3], const float V[3],
                 float u0, float v0, float u1, float v1, float shade, const float tint[3]);
// Axis-aligned box with a repeating texture (uvScale = repeats per unit)
void c3pBox(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvScale, float glow);
// Any 4 corners, lit (glow > 0: fixed brightness instead), times tint (may be NULL)
void c3pQuadTint(int tex, const float p[4][3], const float uv[4][2], float shade, const float tint[3], float glow);
// Facade-atlas sprite turned toward the camera (feet at x, y, z)
void c3pBillboard(int fac, float x, float y, float z, float scale, bool flip, float glow);
// Misc-atlas particle sprite (MT_*) facing the camera
void c3pSprite(int tile, float x, float y, float z, float size, const float col[3]);
// A soft round light added to the picture (it can only brighten, day or night), size across. Counted in mesh3d.c's cap of TEX_GLOW
void c3pHalo(float x, float y, float z, float size, const float col[3]);
void c3pLight(float x, float y, float z, float shade, float out[3]);
const FacRect* c3pFacRect(int fac);                       // this frame's facade rects (NULL outside a build)
void c3pCamera(float eye[3], float* rightX, float* rightZ); // camera of the frame being built
// Where a town building / board (FAC_*) stands: center of its front at the ground, facing dir
// (0 = +z, 1 = +x, 2 = -z, 3 = -x). False if it isn't placed in the town.
bool c3pPlaced(int fac, float* x, float* z, int* dir);
// Can't stand here (the town's buildings, river and decorations, the cave walls, a room's
// walls): the player's own feet test, for pets walking about (any time, not only while building)
bool c3pFeetSolid(const C3State* s, float x, float z);
