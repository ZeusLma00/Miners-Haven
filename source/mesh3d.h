// 3D vertex batches, rebuilt every frame by cave3d.c and drawn by gfx3d.c
// (or by the PC preview's software rasterizer). Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

// One vertex = what the vertex shader (world3d.v.pica) reads:
// v0 = position, v1 = texcoord, v2 = color (r, g, b) lighting multiplier.
typedef struct { float x, y, z, u, v, r, g, b; } Vtx3;

// Textures. Each batch is one draw call.
enum {
    TEX_ORES,        // blockart.c atlas: ore blocks, cracks, mine back walls (clamped)
    TEX_FACADE,      // facades.c atlas: buildings, boards, trees, pets, miner (alpha-tested)
    TEX_SKYLINE,     // same atlas, drawn without fog (the mountain panorama)
    TEX_GRASS, TEX_PATH, TEX_ROCK, TEX_PLANK, TEX_WATER, TEX_DARKWOOD,   // tex3d.c, repeating
    TEX_MISC,        // tex3d.c misc atlas (chests, lanterns, rails, particles, signs)
    TEX_BOARD,       // boards3d.c: the writing on the Stats + Quest Boards and shop signs (painted on the CPU)
    TEX_WALL, TEX_STONE, TEX_ROOF,   // tex3d.c, repeating: building outsides (plaster + timber, dressed stone, slates)
    TEX_DECO,        // deco3d.c atlas: each world's extra decorations + the plaza medallion (alpha-tested)
    NUM_TEX3
};

#define MESH_MAX_QUADS 4096          // biggest batch (indices are u16: 4 vertices per quad)
extern const int MESH_CAP[NUM_TEX3];  // quads each batch can hold

typedef struct { Vtx3* v; int n; } Batch3;

void    meshInit(void);              // allocates the CPU-side arrays
// gfx3d.c's two GPU vertex buffer sets: meshReset then switches sets every frame and the
// batches are built right where the GPU reads them (meshBatch = the last built set).
void    meshSetBuffers(Vtx3* const a[NUM_TEX3], Vtx3* const b[NUM_TEX3]);
void    meshReset(void);             // empty every batch (start of a frame)
unsigned meshBuildId(void);          // goes up by one at every meshReset
// View culling: after meshSetView, quads wholly outside the camera's view are dropped
// (meshQuad/meshQuadC skip them; builders can ask meshHidden before lighting a quad).
void    meshSetView(const float eye[3], float yaw, float pitch, float fovyDeg, float aspect);
void    meshNoView(void);
bool    meshHidden(const float p[4][3]);
Batch3* meshBatch(int tex);
int     meshQuadCount(int tex);

// A quad: p[4] corners in order (any winding, culling is off), uv per corner,
// one color for all corners or per-corner colors.
void meshQuad(int tex, const float p[4][3], const float uv[4][2], const float c[3]);
void meshQuadC(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]);
