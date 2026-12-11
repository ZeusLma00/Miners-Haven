#include "mesh3d.h"
#include <stdlib.h>
#include <math.h>

const int MESH_CAP[NUM_TEX3] = {
    4096,   // TEX_ORES: ore faces, cracks, cave walls/floor/ceiling, debris
    768,    // TEX_FACADE
    96,     // TEX_SKYLINE
    1024, 512, 1024, 1024, 256, 512, // grass, path, rock, plank, water, darkwood (big faces are cut into 4-unit tiles)
    6144,   // TEX_MISC: chests, lanterns, rails, particles, voxel people/pets/portals (actors3d.c, portals3d.c)
    64,     // TEX_BOARD: board writing, shop signs
    512, 512, 256,   // TEX_WALL, TEX_STONE, TEX_ROOF
    8,      // TEX_DECO: the medallion
    4096,   // TEX_VOXW: voxel town models (deco3d.c)
};
static Vtx3* arr[NUM_TEX3];              // the set being built / last built
static int   cnt[NUM_TEX3];
static Batch3 bat[NUM_TEX3];
// Two sets when gfx3d.c hands over its GPU vertex buffers: each frame is built
// straight into the set the GPU isn't drawing (no copy). One set otherwise (PC preview).
static Vtx3* sets[2][NUM_TEX3];
static int   nSets, curSet;
static unsigned buildId;

void meshInit(void) {
    if (nSets == 2) return;
    for (int t = 0; t < NUM_TEX3; t++)
        if (!sets[0][t]) sets[0][t] = (Vtx3*)malloc(sizeof(Vtx3) * 4 * MESH_CAP[t]);
    nSets = 1;
}
void meshSetBuffers(Vtx3* const a[NUM_TEX3], Vtx3* const b[NUM_TEX3]) {
    for (int t = 0; t < NUM_TEX3; t++) { sets[0][t] = a[t]; sets[1][t] = b[t]; }
    nSets = 2;
}
void meshReset(void) {
    if (nSets == 2) curSet ^= 1;
    for (int t = 0; t < NUM_TEX3; t++) { arr[t] = sets[curSet][t]; cnt[t] = 0; }
    buildId++;
}
unsigned meshBuildId(void) { return buildId; }
Batch3* meshBatch(int tex) { bat[tex].v = arr[tex]; bat[tex].n = cnt[tex]; return &bat[tex]; }
int meshQuadCount(int tex) { return cnt[tex] / 4; }

// ---- view culling: quads that can't be on screen are never stored ----
static bool  vOn;
static float vEye[3], vCy, vSy, vCp, vSp, vTx, vTy;
#define VIEW_MARGIN 0.6f            // world units of slack: stereo eye offset, the 3D skew, rounding
void meshSetView(const float eye[3], float yaw, float pitch, float fovyDeg, float aspect) {
    vEye[0] = eye[0]; vEye[1] = eye[1]; vEye[2] = eye[2];
    vCy = cosf(-yaw); vSy = sinf(-yaw); vCp = cosf(-pitch); vSp = sinf(-pitch);
    vTy = tanf(fovyDeg * 3.14159265f / 360.0f) * 1.15f;     // 15% wider than the real view
    vTx = vTy * aspect;
    vOn = true;
}
void meshNoView(void) { vOn = false; }
// Which sides of the view a point is outside of (bit per side; 0 = maybe visible)
static int outside(const float p[3]) {
    float dx = p[0] - vEye[0], dy = p[1] - vEye[1], dz = p[2] - vEye[2];
    float x1 = vCy * dx + vSy * dz, z1 = -vSy * dx + vCy * dz;   // same turn as gfx3d.c's view matrix
    float y2 = vCp * dy - vSp * z1, d = -(vSp * dy + vCp * z1);  // d = distance in front of the camera
    float hx = d * vTx + VIEW_MARGIN, hy = d * vTy + VIEW_MARGIN;
    return (d < 0.05f) | (x1 > hx) << 1 | (x1 < -hx) << 2 | (y2 > hy) << 3 | (y2 < -hy) << 4;
}
// Portal: seen from outside the cave, the floors are only visible through the hole at the
// inner end of the entrance tunnel. Points beyond it (z < pZ) are projected from the eye onto
// that plane: anything whose projection misses the hole can't be seen.
static bool  pOn;
static float pZ, pX0, pX1, pY0, pY1;
void meshSetPortal(float z, float x0, float x1, float y0, float y1) {
    if (!vOn || vEye[2] <= z + 0.05f) { pOn = false; return; }     // eye not in front of the hole
    pZ = z; pX0 = x0; pX1 = x1; pY0 = y0; pY1 = y1; pOn = true;
}
void meshNoPortal(void) { pOn = false; }
static int throughPortal(const float p[3]) {
    if (p[2] >= pZ) return 0;                                      // this side of the hole
    float t = (vEye[2] - pZ) / (vEye[2] - p[2]);
    float x = vEye[0] + (p[0] - vEye[0]) * t, y = vEye[1] + (p[1] - vEye[1]) * t;
    return (x < pX0) << 5 | (x > pX1) << 6 | (y < pY0) << 7 | (y > pY1) << 8;
}
static int codeOf(const float p[3]) { return outside(p) | (pOn ? throughPortal(p) : 0); }

// True if the whole quad is outside one side of the view (so it can't be seen)
bool meshHidden(const float p[4][3]) {
    if (!vOn) return false;
    int c = codeOf(p[0]);
    if (!c) return false;
    c &= codeOf(p[1]); if (!c) return false;
    c &= codeOf(p[2]); if (!c) return false;
    return (c & codeOf(p[3])) != 0;
}

// A whole box of geometry at once: 0 = all off screen, 1 = all on screen, 2 = partly
int meshBoxView(float x0, float y0, float z0, float x1, float y1, float z1) {
    if (!vOn) return 1;
    int all = ~0, any = 0;
    for (int i = 0; i < 8; i++) {
        float p[3] = { i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0 };
        int c = codeOf(p);
        all &= c; any |= c;
    }
    return all ? 0 : any ? 2 : 1;
}
// Turn the per-quad test off while building something meshBoxView said is all on screen
static bool vSaved;
void meshViewSkip(bool skip) {
    if (skip) { vSaved = vOn; vOn = false; }
    else vOn = vSaved;
}

void meshQuadC(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (meshHidden(p)) return;
    meshQuadSeen(tex, p, uv, c);
}
void meshQuadSeen(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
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
