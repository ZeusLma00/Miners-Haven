#include "mesh3d.h"
#include <stdlib.h>

const int MESH_CAP[NUM_TEX3] = {
    4096,   // TEX_ORES: ore faces, cracks, cave walls/floor/ceiling, debris
    768,    // TEX_FACADE
    96,     // TEX_SKYLINE
    1024, 512, 1024, 1024, 256, 512, // grass, path, rock, plank, water, darkwood (big faces are cut into 4-unit tiles)
    4096,   // TEX_MISC: chests, lanterns, rails, particles, voxel people/pets/portals (actors3d.c, portals3d.c)
    64,     // TEX_BOARD: board writing, shop signs
    512, 512, 256,   // TEX_WALL, TEX_STONE, TEX_ROOF
    384,    // TEX_DECO
};
static Vtx3* arr[NUM_TEX3];
static int   cnt[NUM_TEX3];
static Batch3 bat[NUM_TEX3];

void meshInit(void) {
    for (int t = 0; t < NUM_TEX3; t++)
        if (!arr[t]) arr[t] = (Vtx3*)malloc(sizeof(Vtx3) * 4 * MESH_CAP[t]);
}
void meshReset(void) { for (int t = 0; t < NUM_TEX3; t++) cnt[t] = 0; }
Batch3* meshBatch(int tex) { bat[tex].v = arr[tex]; bat[tex].n = cnt[tex]; return &bat[tex]; }
int meshQuadCount(int tex) { return cnt[tex] / 4; }

void meshQuadC(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (tex < 0 || tex >= NUM_TEX3 || !arr[tex] || cnt[tex] + 4 > 4 * MESH_CAP[tex]) return;
    Vtx3* v = &arr[tex][cnt[tex]];
    for (int i = 0; i < 4; i++) {
        v[i].x = p[i][0]; v[i].y = p[i][1]; v[i].z = p[i][2];
        v[i].u = uv[i][0]; v[i].v = uv[i][1];
        v[i].r = c[i][0]; v[i].g = c[i][1]; v[i].b = c[i][2];
    }
    cnt[tex] += 4;
}
void meshQuad(int tex, const float p[4][3], const float uv[4][2], const float c[3]) {
    float cc[4][3];
    for (int i = 0; i < 4; i++) { cc[i][0] = c[0]; cc[i][1] = c[1]; cc[i][2] = c[2]; }
    meshQuadC(tex, p, uv, cc);
}
