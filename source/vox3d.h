// Tiny voxel-model kit for the 3D beta (the miner, the pets, the portals).
// Models are small voxel grids painted pixel-for-pixel from the 2D art's
// palettes, greedy-meshed once into quads, then drawn every frame with a
// transform per body part (so arms, legs, wings and tails can move).
// Drawn into the TEX_MISC batch on its plain white tile, colored by vertex
// colors, so no new textures are needed. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

typedef struct { unsigned char r, g, b, glow; } VoxCol;   // glow: 1 = lights itself (not dimmed by night / cave)

typedef struct { float p[4][3]; unsigned char col, dir; } VoxQuad;   // dir: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z

typedef struct { VoxQuad* q; int n, cap; } VoxMesh;

// ---- building: one scratch grid at a time (max VOX_MAX per side) ----
#define VOX_MAX 48
void voxBegin(int w, int h, int d);                       // empty grid
void voxSet(int x, int y, int z, int col);                // col 0 = empty; outside the grid is ignored
int  voxGet(int x, int y, int z);                         // 0 outside the grid
void voxBox(int x0, int y0, int z0, int x1, int y1, int z1, int col);     // half-open box
// Halves the grid (w, h, d in/out), for a far-away copy: each 2x2x2 block becomes its most common
// color (empty unless at least 3 of the 8 are filled). Mesh it with twice the scale.
void voxHalve(int* w, int* h, int* d);
// Greedy-meshes the grid and appends the quads to m. Voxel (0,0,0)'s min
// corner lands at (ox, oy, oz); each voxel is `scale` model units. Returns quads added.
int  voxMesh(VoxMesh* m, float ox, float oy, float oz, float scale);

// ---- transforms: world = m * p + t (m row-major 3x3) ----
typedef struct { float m[9]; float t[3]; } VoxXf;
void voxXfIdent(VoxXf* x);
void voxXfMul(VoxXf* out, const VoxXf* a, const VoxXf* b);   // out = a after b (apply b first)
void voxXfTrans(VoxXf* x, float tx, float ty, float tz);     // x = x * T
void voxXfRotX(VoxXf* x, float a);                           // x = x * Rx(a)
void voxXfRotY(VoxXf* x, float a);
void voxXfRotZ(VoxXf* x, float a);
void voxXfScale(VoxXf* x, float s);
void voxXfApply(const VoxXf* x, const float p[3], float out[3]);

// ---- drawing (into mesh3d.h's TEX_MISC batch) ----
void voxHideFacing(const float n[3]);                     // voxDraw skips faces turned toward n (into a wall); NULL = off
void voxSetBatch(int tex);                                   // batch voxDraw/cubes go into (default TEX_MISC)
void voxTownBatch(int quads);                               // the town's TEX_VOXW, or TEX_MISC when it has no room left for this many quads
void voxFrame(const float camEye[3]);                        // the camera, for back-face culling (call once per frame / view)
// Quads [q0, q1) of m with transform xf. pal[col] colors; light = lighting multiplier
// at the model (c3LightAt), applied to everything that doesn't glow.
void voxDraw(const VoxMesh* m, int q0, int q1, const VoxXf* xf, const VoxCol* pal, const float light[3]);
// A glowing (unlit) cube / quad, for sparks, runes and portal swirls
void voxGlowCube(const float c[3], float half, const float rgb[3]);
void voxGlowQuad(const float p[4][3], const float rgb[3]);
// A cube lit like the models (shade per face)
void voxLitCube(const float c[3], float half, const float rgb[3], const float light[3]);

// Models placed once and kept in world space (a static prop): bake its quads [q0, q1) with xf into
// out (returns how many), then draw them every frame without transforming anything again.
typedef struct { float p[4][3]; float n[3], d, shade; unsigned char col; } VoxWQ;
int  voxBakeWorld(const VoxMesh* m, int q0, int q1, const VoxXf* xf, VoxWQ* out);
void voxDrawWorld(const VoxWQ* q, int n, const VoxCol* pal, const float light[3]);
