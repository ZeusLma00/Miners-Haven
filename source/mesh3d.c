#include "mesh3d.h"
#include <stdlib.h>
#include <math.h>
#include <string.h>

const int MESH_CAP[NUM_TEX3] = {
    4096,   // TEX_ORES: ore faces, cracks, cave walls/floor/ceiling, debris
    768,    // TEX_FACADE
    96,     // TEX_SKYLINE
    1024, 512, 1024, 1024, 256, 512, // grass, path, rock, plank, water, darkwood (big faces are cut into 4-unit tiles)
    6144,   // TEX_MISC: chests, lanterns, rails, particles, voxel people/pets/portals (actors3d.c, portals3d.c)
    64,     // TEX_BOARD: board writing, shop signs
    512, 512, 256,   // TEX_WALL, TEX_STONE, TEX_ROOF
    8,      // TEX_DECO: the medallion
    10240,  // TEX_VOXW: voxel town models (deco3d.c)
    1,      // TEX_SHOP: only ever drawn from a room layer
};
static Vtx3* arr[NUM_TEX3];              // the set being built / last built
static int   cnt[NUM_TEX3];
static Batch3 bat[NUM_TEX3];
// Two sets when gfx3d.c hands over its GPU vertex buffers: each frame is built
// straight into the set the GPU isn't drawing (no copy). One set otherwise (PC preview).
static Vtx3* sets[2][NUM_TEX3];
static int   nSets, curSet;
static unsigned buildId;
static float originZ, nextOriginZ;       // see meshSetOriginZ
static bool  recOn;                      // recording (meshRecBegin)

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
static void layerFrame(void);
void meshReset(void) {
    layerFrame();
    if (nSets == 2) curSet ^= 1;
    for (int t = 0; t < NUM_TEX3; t++) { arr[t] = sets[curSet][t]; cnt[t] = 0; }
    originZ = nextOriginZ;
    buildId++;
}
unsigned meshBuildId(void) { return buildId; }
Batch3* meshBatch(int tex) { bat[tex].v = arr[tex]; bat[tex].n = cnt[tex]; return &bat[tex]; }
int meshQuadCount(int tex) { return cnt[tex] / 4; }

// ---- view culling: quads that can't be on screen are never stored ----
static bool  vOn;
static float vEye[3], vCy, vSy, vCp, vSp, vTx, vTy, vFar;
#define VIEW_MARGIN 0.6f            // world units of slack: stereo eye offset, the 3D skew, rounding
void meshSetView(const float eye[3], float yaw, float pitch, float fovyDeg, float aspect) {
    vEye[0] = eye[0]; vEye[1] = eye[1]; vEye[2] = eye[2];
    vCy = cosf(-yaw); vSy = sinf(-yaw); vCp = cosf(-pitch); vSp = sinf(-pitch);
    vTy = tanf(fovyDeg * 3.14159265f / 360.0f) * 1.15f;     // 15% wider than the real view
    vTx = vTy * aspect;
    vFar = 1e9f;
    vOn = true;
}
void meshSetFar(float dist) { vFar = dist; }
void meshNoView(void) { vOn = false; }
// Which sides of the view a point is outside of (bit per side; 0 = maybe visible)
static int outside(const float p[3]) {
    float dx = p[0] - vEye[0], dy = p[1] - vEye[1], dz = p[2] - vEye[2];
    float x1 = vCy * dx + vSy * dz, z1 = -vSy * dx + vCy * dz;   // same turn as gfx3d.c's view matrix
    float y2 = vCp * dy - vSp * z1, d = -(vSp * dy + vCp * z1);  // d = distance in front of the camera
    float hx = d * vTx + VIEW_MARGIN, hy = d * vTy + VIEW_MARGIN;
    return (d < 0.05f) | (x1 > hx) << 1 | (x1 < -hx) << 2 | (y2 > hy) << 3 | (y2 < -hy) << 4 | (d > vFar) << 9;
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
// What a plane at depth z (past the hole) can show through it: the hole's edges seen from the eye
// and carried on to that depth. Lets the cave skip whole rows of wall before testing each quad.
bool meshPortalRange(float z, float* x0, float* x1, float* y0, float* y1) {
    if (!vOn || !pOn || z >= pZ) return false;
    float t = (vEye[2] - z) / (vEye[2] - pZ);
    *x0 = vEye[0] + (pX0 - vEye[0]) * t; *x1 = vEye[0] + (pX1 - vEye[0]) * t;
    *y0 = vEye[1] + (pY0 - vEye[1]) * t; *y1 = vEye[1] + (pY1 - vEye[1]) * t;
    return true;
}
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

// How far a box reaches past one side of the view, n . p < d being inside: 0 = all of it outside, 1 = all inside, 2 = both
static inline int sideOf(float nx, float ny, float nz, float d, const float c[3], const float h[3]) {
    float m = nx * c[0] + ny * c[1] + nz * c[2] - d;
    float r = fabsf(nx) * h[0] + fabsf(ny) * h[1] + fabsf(nz) * h[2];
    return m - r > 0 ? 0 : m + r <= 0 ? 1 : 2;
}
// A whole box of geometry at once: 0 = all off screen, 1 = all on screen, 2 = partly.
// Tested against each side of the view as a whole (same answer as testing its 8 corners, far cheaper).
int meshBoxView(float x0, float y0, float z0, float x1, float y1, float z1) {
    if (!vOn) return 1;
    const float c[3] = { (x0 + x1) * 0.5f - vEye[0], (y0 + y1) * 0.5f - vEye[1], (z0 + z1) * 0.5f - vEye[2] };
    const float h[3] = { fabsf(x1 - x0) * 0.5f, fabsf(y1 - y0) * 0.5f, fabsf(z1 - z0) * 0.5f };
    // the camera's axes: right, up, forward (see outside())
    const float rx = vCy, rz = vSy, ux = vSp * vSy, uy = vCp, uz = -vSp * vCy, fx = vCp * vSy, fy = -vSp, fz = -vCp * vCy;
    int part = 0, k;
    if (!(k = sideOf(-fx, -fy, -fz, -0.05f, c, h))) return 0;
    part |= k & 2;
    if (!(k = sideOf(rx - fx * vTx, -fy * vTx, rz - fz * vTx, VIEW_MARGIN, c, h))) return 0;
    part |= k & 2;
    if (!(k = sideOf(-rx - fx * vTx, -fy * vTx, -rz - fz * vTx, VIEW_MARGIN, c, h))) return 0;
    part |= k & 2;
    if (!(k = sideOf(ux - fx * vTy, uy - fy * vTy, uz - fz * vTy, VIEW_MARGIN, c, h))) return 0;
    part |= k & 2;
    if (!(k = sideOf(-ux - fx * vTy, -uy - fy * vTy, -uz - fz * vTy, VIEW_MARGIN, c, h))) return 0;
    part |= k & 2;
    if (!(k = sideOf(fx, fy, fz, vFar, c, h))) return 0;
    part |= k & 2;
    if (pOn && (z0 < pZ || z1 < pZ)) {               // the tunnel's hole: corner by corner (only the cave's few boxes get here)
        int all = ~0, any = 0;
        for (int i = 0; i < 8; i++) {
            float p[3] = { i & 1 ? x1 : x0, i & 2 ? y1 : y0, i & 4 ? z1 : z0 };
            int o = throughPortal(p);
            all &= o; any |= o;
        }
        if (all) return 0;
        if (any) part = 2;
    }
    return part ? 2 : 1;
}
// meshHidden for builders that share corners between quads: a quad is hidden when its 4 corners' codes have a bit in common
int meshPointCode(const float p[3]) { return vOn ? codeOf(p) : 0; }
// Turn the per-quad test off while building something meshBoxView said is all on screen
static bool vSaved, vSkipped;
void meshViewSkip(bool skip) {
    if (skip) { vSaved = vOn; vOn = false; vSkipped = vSaved; }
    else { vOn = vSaved; vSkipped = false; }
}

void meshQuadC(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (meshHidden(p)) return;
    meshQuadSeen(tex, p, uv, c);
}
static bool stCapture(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]);
static int stPass;
#define ST_LAYER 3                        // stPass: capturing for a room layer (meshLayerBegin)
static void layCapture(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]);
void meshQuadSeen(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (stPass) { if (stPass == ST_LAYER) layCapture(tex, p, uv, c); else stCapture(tex, p, uv, c); return; }
    if (tex < 0 || tex >= NUM_TEX3 || !arr[tex] || cnt[tex] + 4 > 4 * MESH_CAP[tex]) return;
    Vtx3* v = &arr[tex][cnt[tex]];
    const float oz = recOn ? 0.0f : originZ;
    for (int i = 0; i < 4; i++) {
        v[i].x = p[i][0]; v[i].y = p[i][1]; v[i].z = p[i][2] - oz;
        v[i].u = uv[i][0]; v[i].v = uv[i][1];
        v[i].r = c[i][0]; v[i].g = c[i][1]; v[i].b = c[i][2];
    }
    cnt[tex] += 4;
}
// Builders with a lot of quads (the voxel models) write straight into the batch: room for quads at
// *v (NULL while the static town is baked: use meshQuadSeen), then meshRunEnd says how many were used
int meshRun(int tex, Vtx3** v) {
    *v = NULL;
    if (stPass || tex < 0 || tex >= NUM_TEX3 || !arr[tex]) return 0;
    *v = &arr[tex][cnt[tex]];
    return MESH_CAP[tex] - cnt[tex] / 4;
}
void meshRunEnd(int tex, int quads) { cnt[tex] += quads * 4; }
void meshQuad(int tex, const float p[4][3], const float uv[4][2], const float c[3]) {
    float cc[4][3];
    for (int i = 0; i < 4; i++) { cc[i][0] = c[0]; cc[i][1] = c[1]; cc[i][2] = c[2]; }
    meshQuadC(tex, p, uv, cc);
}

// ---- recorded geometry (see mesh3d.h) ----
#define REC_CHUNK 24                      // quads per chunk: small enough to cull well
static int  recStart[NUM_TEX3];
static bool recViewWas;
bool meshAllSides(void) { return recOn || stPass != 0; }
void  meshSetOriginZ(float z) { nextOriginZ = z; }
float meshOriginZ(void) { return meshAllSides() ? 0.0f : originZ; }
int meshBoxSides(float x0, float y0, float z0, float x1, float y1, float z1, bool closed) {
    if (recOn || stPass || !(x0 <= x1 && y0 <= y1 && z0 <= z1)) return 63;
    if (!vOn && !vSkipped) return 63;
    if (!meshBoxView(x0, y0, z0, x1, y1, z1)) return 0;
    const float E = 0.15f;                                         // the two eyes of the 3D slider are a little apart
    if (!closed && vEye[1] < y0 + E) return 63;                    // no bottom: from below you look inside it
    int m = (vEye[2] > z1 - E) | (vEye[2] < z0 + E) << 1 | (vEye[0] > x1 - E) << 2 | (vEye[0] < x0 + E) << 3
          | (vEye[1] > y1 - E) << 4 | (vEye[1] < y0 + E) << 5;
    return m ? m : 63;
}
void meshRecBegin(void) {
    for (int t = 0; t < NUM_TEX3; t++) recStart[t] = cnt[t];
    recViewWas = vOn; vOn = false; recOn = true;
}
void meshRecEnd(MeshRec* r) {
    vOn = recViewWas; recOn = false;
    r->quads = 0; r->nCh = 0;
    int need = 0, needCh = 0;
    for (int t = 0; t < NUM_TEX3; t++) { int q = (cnt[t] - recStart[t]) / 4; need += q; needCh += (q + REC_CHUNK - 1) / REC_CHUNK; }
    if (need > r->capQuads) { free(r->v); r->v = (Vtx3*)malloc(sizeof(Vtx3) * 4 * need); r->capQuads = r->v ? need : 0; }
    if (needCh > r->capCh)  { free(r->ch); r->ch = (MeshRecChunk*)malloc(sizeof(MeshRecChunk) * needCh); r->capCh = r->ch ? needCh : 0; }
    if (!r->v || !r->ch) return;
    for (int t = 0; t < NUM_TEX3; t++) {
        int q0 = recStart[t] / 4, q1 = cnt[t] / 4;
        for (int q = q0; q < q1; q += REC_CHUNK) {
            int n = q1 - q < REC_CHUNK ? q1 - q : REC_CHUNK;
            MeshRecChunk* c = &r->ch[r->nCh++];
            c->tex = t; c->first = r->quads; c->quads = n;
            const Vtx3* src = &arr[t][q * 4];
            memcpy(&r->v[r->quads * 4], src, sizeof(Vtx3) * 4 * n);
            c->box[0] = c->box[3] = src[0].x; c->box[1] = c->box[4] = src[0].y; c->box[2] = c->box[5] = src[0].z;
            for (int i = 1; i < n * 4; i++) {
                const float* xyz = &src[i].x;
                for (int k = 0; k < 3; k++) {
                    if (xyz[k] < c->box[k]) c->box[k] = xyz[k];
                    if (xyz[k] > c->box[k + 3]) c->box[k + 3] = xyz[k];
                }
            }
            r->quads += n;
        }
    }
    for (int t = 0; t < NUM_TEX3; t++) cnt[t] = recStart[t];   // out of the batches again: meshRecPlay puts back what's in view
}
void meshRecPlay(const MeshRec* r) {
    if (!r || !r->v || stPass) return;
    for (int i = 0; i < r->nCh; i++) {
        const MeshRecChunk* c = &r->ch[i];
        int t = c->tex;
        if (!arr[t] || cnt[t] + 4 * c->quads > 4 * MESH_CAP[t]) continue;
        if (!meshBoxView(c->box[0], c->box[1], c->box[2], c->box[3], c->box[4], c->box[5])) continue;
        memcpy(&arr[t][cnt[t]], &r->v[c->first * 4], sizeof(Vtx3) * 4 * c->quads);
        if (originZ != 0.0f)
            for (int k = 0; k < 4 * c->quads; k++) arr[t][cnt[t] + k].z -= originZ;
        cnt[t] += 4 * c->quads;
    }
}
void meshRecFree(MeshRec* r) {
    free(r->v); free(r->ch);
    memset(r, 0, sizeof *r);
}

// ===================================================================
//  Static layer (town geometry that never moves), see mesh3d.h
// ===================================================================
typedef struct { Vtx3 v[4]; unsigned char tex, lod; unsigned short cell; } StQ;
static StQ*  stA;   static int stAN, stACap;      // pass A: built with full outdoor light
static float* stB;  static int stBN, stBCap;      // pass B: colors only, built with half light
static int   stLod;                               // MESH_ST_ALL / NEAR / FAR for what's built now
static Vtx3* stBuf;  static int stQuads;          // the baked layer (sorted by bucket, then cell)
static Vtx3* stOld;  static int stOldAge;         // the one before (the GPU may still read it for a frame)
static void* (*stAlloc)(unsigned) ;
static void  (*stFree)(void*);
static unsigned stVersion;
// bucket = (tex, class, lod); per bucket the quads of each cell are one run
#define ST_BUCKETS (NUM_TEX3 * 2 * 3)
static int   stStart[ST_BUCKETS][MESH_ST_CELLS + 1];
static float stBox[MESH_ST_CELLS][6];
static unsigned char stVis[MESH_ST_CELLS];        // bit 0 seen, bit 1 near (full-detail models)
static bool  stOn;

static void* defAlloc(unsigned n) { return malloc(n); }
static void  defFree(void* p) { free(p); }
void meshStaticSetAlloc(void* (*alloc)(unsigned bytes), void (*fr)(void* p)) { stAlloc = alloc; stFree = fr; }

int meshStaticCellOf(float x, float z) {
    int cx = (int)floorf((x - MESH_ST_X0) / MESH_ST_CELL), cz = (int)floorf((z - MESH_ST_Z0) / MESH_ST_CELL);
    if (cx < 0) cx = 0;
    if (cx >= MESH_ST_NX) cx = MESH_ST_NX - 1;
    if (cz < 0) cz = 0;
    if (cz >= MESH_ST_NZ) cz = MESH_ST_NZ - 1;
    return cz * MESH_ST_NX + cx;
}
void meshStaticBegin(int pass) {
    stPass = pass;
    stLod = MESH_ST_ALL;
    if (pass == 1) stAN = 0;
    if (pass == 2) stBN = 0;
}
void meshStaticLod(int lod) { stLod = lod; }
bool meshStaticCapturing(void) { return stPass != 0; }
static bool stCapture(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (stPass == 2) {
        if (stBN >= stBCap) {
            int cap = stBCap ? stBCap * 2 : 4096;
            float* nb = (float*)realloc(stB, sizeof(float) * 12 * cap);
            if (!nb) return true;
            stB = nb; stBCap = cap;
        }
        float* d = &stB[stBN++ * 12];
        for (int i = 0; i < 4; i++) { d[i * 3] = c[i][0]; d[i * 3 + 1] = c[i][1]; d[i * 3 + 2] = c[i][2]; }
        return true;
    }
    if (stAN >= stACap) {
        int cap = stACap ? stACap * 2 : 4096;
        StQ* na = (StQ*)realloc(stA, sizeof(StQ) * cap);
        if (!na) return true;
        stA = na; stACap = cap;
    }
    StQ* q = &stA[stAN++];
    for (int i = 0; i < 4; i++) {
        q->v[i].x = p[i][0]; q->v[i].y = p[i][1]; q->v[i].z = p[i][2];
        q->v[i].u = uv[i][0]; q->v[i].v = uv[i][1];
        q->v[i].r = c[i][0]; q->v[i].g = c[i][1]; q->v[i].b = c[i][2];
    }
    q->tex = (unsigned char)tex; q->lod = (unsigned char)stLod;
    q->cell = (unsigned short)meshStaticCellOf((p[0][0] + p[2][0]) * 0.5f, (p[0][2] + p[2][2]) * 0.5f);
    return true;
}
static int bucketOf(int tex, int cls, int lod) { return (tex * 2 + cls) * 3 + lod; }
bool meshStaticFinish(void) {
    stPass = 0;
    if (!stAlloc) { stAlloc = defAlloc; stFree = defFree; }
    if (stAN != stBN || stAN == 0) return false;      // the two passes must build the same quads
    // class per quad: 1 = glows (same color at half light), 0 = lit (scales with the outdoor light)
    static int count[ST_BUCKETS][MESH_ST_CELLS];
    memset(count, 0, sizeof count);
    unsigned char* cls = (unsigned char*)malloc(stAN);
    if (!cls) return false;
    for (int k = 0; k < stAN; k++) {
        const StQ* q = &stA[k];
        const float* b = &stB[k * 12];
        float d = 0, m = 0;
        for (int i = 0; i < 4; i++) {
            d += fabsf(q->v[i].r - b[i * 3]) + fabsf(q->v[i].g - b[i * 3 + 1]) + fabsf(q->v[i].b - b[i * 3 + 2]);
            m += q->v[i].r + q->v[i].g + q->v[i].b;
        }
        cls[k] = d < m * 0.05f ? 1 : 0;
        count[bucketOf(q->tex, cls[k], q->lod)][q->cell]++;
    }
    Vtx3* buf = (Vtx3*)stAlloc(sizeof(Vtx3) * 4 * (unsigned)stAN);
    if (!buf) { free(cls); return false; }
    int at = 0;
    for (int bk = 0; bk < ST_BUCKETS; bk++) {
        for (int c = 0; c < MESH_ST_CELLS; c++) { stStart[bk][c] = at; at += count[bk][c]; }
        stStart[bk][MESH_ST_CELLS] = at;
    }
    static int fill[ST_BUCKETS][MESH_ST_CELLS];
    memset(fill, 0, sizeof fill);
    for (int c = 0; c < MESH_ST_CELLS; c++) { stBox[c][0] = stBox[c][1] = stBox[c][2] = 1e9f; stBox[c][3] = stBox[c][4] = stBox[c][5] = -1e9f; }
    for (int k = 0; k < stAN; k++) {
        const StQ* q = &stA[k];
        int bk = bucketOf(q->tex, cls[k], q->lod);
        int dst = stStart[bk][q->cell] + fill[bk][q->cell]++;
        memcpy(&buf[dst * 4], q->v, sizeof q->v);
        float* bx = stBox[q->cell];
        for (int i = 0; i < 4; i++) {
            const float* p = &q->v[i].x;
            for (int a = 0; a < 3; a++) {
                if (p[a] < bx[a]) bx[a] = p[a];
                if (p[a] > bx[3 + a]) bx[3 + a] = p[a];
            }
        }
    }
    free(cls);
    if (stOld) stFree(stOld);                         // two bakes ago: long done on the GPU
    stOld = stBuf; stOldAge = 0;
    stBuf = buf; stQuads = stAN;
    stVersion++;
    // the scratch arrays are kept (reused by the next bake)
    return true;
}
void meshStaticDrop(void) {
    if (stOld) stFree(stOld);
    stOld = NULL;
    if (stBuf) stFree(stBuf);
    stBuf = NULL; stQuads = 0; stVersion++;
    stOn = false;
}
int meshStaticQuads(void) { return stQuads; }

static float stLight[3] = { 1, 1, 1 };
void meshStaticLight(float out[3]) { out[0] = stLight[0]; out[1] = stLight[1]; out[2] = stLight[2]; }
void meshStaticFrame(bool on, const float eye[3], float nearDist, const float outside[3]) {
    stOn = on && stBuf;
    if (outside) { stLight[0] = outside[0]; stLight[1] = outside[1]; stLight[2] = outside[2]; }
    if (stOld && ++stOldAge > 3) { stFree(stOld); stOld = NULL; }
    if (!stOn) return;
    for (int c = 0; c < MESH_ST_CELLS; c++) {
        const float* b = stBox[c];
        stVis[c] = 0;
        if (b[0] > b[3]) continue;                    // empty cell
        if (!meshBoxView(b[0], b[1], b[2], b[3], b[4], b[5])) continue;
        float cx = (b[0] + b[3]) * 0.5f - eye[0], cz = (b[2] + b[5]) * 0.5f - eye[2];
        // distance to the cell's box, not its middle (big cells)
        float hx = (b[3] - b[0]) * 0.5f, hz = (b[5] - b[2]) * 0.5f;
        float dx = fabsf(cx) - hx, dz = fabsf(cz) - hz;
        if (dx < 0) dx = 0;
        if (dz < 0) dz = 0;
        stVis[c] = 1 | ((dx * dx + dz * dz < nearDist * nearDist) ? 2 : 0);
    }
}
bool meshStaticOn(void) { return stOn; }
void meshStaticBuffer(Vtx3** v, int* quads, unsigned* version) { *v = stBuf; *quads = stQuads; *version = stVersion; }
int meshStaticRuns(int tex, int cls, int* first, int* count, int maxRuns) {
    if (!stOn) return 0;
    int n = 0;
    for (int lod = 0; lod < 3; lod++) {
        const int* st = stStart[bucketOf(tex, cls, lod)];
        if (st[MESH_ST_CELLS] == st[0]) continue;
        int runA = -1, runB = -1;
        for (int c = 0; c <= MESH_ST_CELLS; c++) {
            bool use = false;
            if (c < MESH_ST_CELLS && st[c + 1] > st[c]) {
                int v = stVis[c];
                use = (v & 1) && (lod == MESH_ST_ALL || (lod == MESH_ST_NEAR) == ((v & 2) != 0));
            }
            if (use) {
                if (runA >= 0 && runB == st[c]) runB = st[c + 1];
                else {
                    if (runA >= 0 && runB > runA && n < maxRuns) { first[n] = runA; count[n] = runB - runA; n++; }
                    runA = st[c]; runB = st[c + 1];
                }
            } else if (c < MESH_ST_CELLS && st[c + 1] == st[c]) {
                // empty cell: a run can go straight on through it
            } else {
                if (runA >= 0 && runB > runA && n < maxRuns) { first[n] = runA; count[n] = runB - runA; n++; }
                runA = runB = -1;
            }
        }
    }
    return n;
}

// ===================================================================
//  Room layers (see mesh3d.h)
// ===================================================================
#define LAYER_CELL 2048                   // (ROOMV_POS steps) a layer is cut into 2 x 2 x 2 unit cells, each a chunk that's drawn or not
#define MAX_RUNS   160
static MeshLayerRun run[MAX_RUNS];
static int nRun;
static struct { void* p; int age; } grave[6];   // replaced buffers: the GPU may still be reading them for a frame or two
static struct { const void* p; unsigned bytes; } fresh[4];
static int nFresh;
static void bury(void* p) {
    if (!p) return;
    for (int i = 0; i < 6; i++) if (!grave[i].p) { grave[i].p = p; grave[i].age = 0; return; }
    // (no slot: six layers replaced within three frames never happens; keeping it is safer than freeing it under the GPU)
}
static void layerFrame(void) {
    nRun = 0;
    for (int i = 0; i < 6; i++) if (grave[i].p && ++grave[i].age > 3) { stFree(grave[i].p); grave[i].p = NULL; }
}
void meshLayerFlushed(void (*flush)(const void* p, unsigned bytes)) {
    for (int i = 0; i < nFresh; i++) flush(fresh[i].p, fresh[i].bytes);
    nFresh = 0;
}
void meshLayerVertex(const RoomVtx* s, float oz, Vtx3* o) {
    o->x = s->x * ROOMV_POS; o->y = s->y * ROOMV_POS; o->z = s->z * ROOMV_POS + oz;
    o->u = s->u * ROOMV_UV; o->v = s->v * ROOMV_UV;
    o->r = s->r * ROOMV_RGB; o->g = s->g * ROOMV_RGB; o->b = s->b * ROOMV_RGB;
}
// (stored rounded down from + 0.5; the + 32768 keeps it off floorf, which is slow on the 3DS)
static int16_t packS(float v, float perUnit) {
    v = v * perUnit + 32768.5f;
    return (int16_t)((int)(v < 1.0f ? 1.0f : v > 65535.0f ? 65535.0f : v) - 32768);
}
static uint8_t packC(float v) { v = v * (1.0f / ROOMV_RGB) + 0.5f; return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
// What's captured since meshLayerBegin, packed right away
typedef struct { RoomVtx v[4]; int tex; } LayQ;
static LayQ* lay;
static int   layN, layCap;
static float layOz;
static void layCapture(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (layN >= layCap) {
        int cap = layCap + 4096;
        LayQ* n = (LayQ*)realloc(lay, sizeof(LayQ) * (unsigned)cap);
        if (!n) return;
        lay = n; layCap = cap;
    }
    LayQ* q = &lay[layN++];
    float u0 = uv[0][0], v0 = uv[0][1];
    for (int i = 1; i < 4; i++) { if (uv[i][0] < u0) u0 = uv[i][0]; if (uv[i][1] < v0) v0 = uv[i][1]; }
    if (u0 < 0 || u0 >= 1) u0 = floorf(u0); else u0 = 0;  // (a repeating texture: start from its first copy)
    if (v0 < 0 || v0 >= 1) v0 = floorf(v0); else v0 = 0;
    for (int i = 0; i < 4; i++) {
        RoomVtx* o = &q->v[i];
        o->x = packS(p[i][0], 1.0f / ROOMV_POS); o->y = packS(p[i][1], 1.0f / ROOMV_POS); o->z = packS(p[i][2] - layOz, 1.0f / ROOMV_POS);
        o->u = packS(uv[i][0] - u0, 1.0f / ROOMV_UV); o->v = packS(uv[i][1] - v0, 1.0f / ROOMV_UV);
        o->r = packC(c[i][0]); o->g = packC(c[i][1]); o->b = packC(c[i][2]);
        memset(o->pad, 0, sizeof o->pad);
    }
    q->tex = tex;
}
void meshLayerBegin(float oz, bool more) {
    if (!more) layN = 0;
    layOz = oz;
    recViewWas = vOn; vOn = false;
    stPass = ST_LAYER;
}
void meshLayerPause(void) { stPass = 0; vOn = recViewWas; }
void meshLayerReserve(MeshLayer* L, int quads) {
    if (!stAlloc) { stAlloc = defAlloc; stFree = defFree; }
    L->v = (RoomVtx*)stAlloc(sizeof(RoomVtx) * 4 * (unsigned)quads);
    L->cap = L->reserved = L->v ? quads : 0;
}
bool meshLayerEnd(MeshLayer* L) {
    meshLayerPause();
    if (!stAlloc) { stAlloc = defAlloc; stFree = defFree; }
    L->quads = L->nCh = 0;
    if (layN <= 0) return false;
    if (layN > L->reserved) {                             // a new buffer, the GPU may still be reading the old one
        RoomVtx* v = (RoomVtx*)stAlloc(sizeof(RoomVtx) * 4 * (unsigned)layN);
        if (v) { bury(L->v); L->v = v; L->cap = layN; L->reserved = 0; }
        else if (!L->reserved) return false;
        else layN = L->reserved;                          // (no memory left: what fits the reserved one)
    }
    // the box round it all, cut into cells
    int lo[3] = { 32767, 32767, 32767 }, hi[3] = { -32768, -32768, -32768 }, n[3];
    for (int k = 0; k < layN; k++) for (int i = 0; i < 4; i++) {
        const int16_t* p = &lay[k].v[i].x;
        for (int a = 0; a < 3; a++) { if (p[a] < lo[a]) lo[a] = p[a]; if (p[a] > hi[a]) hi[a] = p[a]; }
    }
    for (int a = 0; a < 3; a++) { n[a] = (hi[a] - lo[a]) / LAYER_CELL + 1; if (n[a] > 12) n[a] = 12; }
    int cells = n[0] * n[1] * n[2], buckets = cells * NUM_TEX3;
    int* at = (int*)calloc((size_t)buckets + 1, sizeof(int));
    if (!at) return false;
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1) {                                  // the counts become where each bucket starts
            int sum = 0, used = 0, next = 0;
            for (int b = 0; b < buckets; b++) used += at[b] > 0;
            if (used > L->capCh) { free(L->ch); L->ch = (MeshRecChunk*)malloc(sizeof(MeshRecChunk) * used); L->capCh = L->ch ? used : 0; }
            if (!L->ch) { free(at); return false; }
            for (int b = 0; b < buckets; b++) {           // ...and at[b] = the bucket's chunk
                int quads = at[b];
                if (quads <= 0) continue;
                MeshRecChunk* c = &L->ch[next];
                c->tex = b / cells; c->first = sum; c->quads = 0;        // (filled up below)
                for (int a = 0; a < 3; a++) { c->box[a] = 1e9f; c->box[a + 3] = -1e9f; }
                sum += quads; at[b] = next++;
            }
            L->nCh = used;
        }
        for (int k = 0; k < layN; k++) {
            const LayQ* q = &lay[k];
            const int16_t *p0 = &q->v[0].x, *p2 = &q->v[2].x;
            int c[3];
            for (int a = 0; a < 3; a++) { c[a] = ((p0[a] + p2[a]) / 2 - lo[a]) / LAYER_CELL; if (c[a] >= n[a]) c[a] = n[a] - 1; }
            int b = q->tex * cells + (c[1] * n[2] + c[2]) * n[0] + (c[2] & 1 ? n[0] - 1 - c[0] : c[0]);
            if (pass == 0) { at[b]++; continue; }
            MeshRecChunk* ch = &L->ch[at[b]];
            memcpy(&L->v[(ch->first + ch->quads++) * 4], q->v, sizeof q->v);
            for (int i = 0; i < 4; i++) {
                const int16_t* p = &q->v[i].x;
                for (int a = 0; a < 3; a++) {
                    float f = p[a] * ROOMV_POS + (a == 2 ? layOz : 0);
                    if (f < ch->box[a]) ch->box[a] = f;
                    if (f > ch->box[a + 3]) ch->box[a + 3] = f;
                }
            }
        }
    }
    free(at);
    L->quads = layN; L->oz = layOz;
    if (nFresh < 4) { fresh[nFresh].p = L->v; fresh[nFresh++].bytes = (unsigned)(sizeof(RoomVtx) * 4 * (unsigned)layN); }
    layN = 0;
    if (layCap > 4096) { free(lay); lay = NULL; layCap = 0; }
    return true;
}
void meshLayerShow(const MeshLayer* L) {
    if (!L || !L->v || stPass) return;
    for (int i = 0; i < L->nCh; i++) {
        const MeshRecChunk* c = &L->ch[i];
        if (!meshBoxView(c->box[0], c->box[1], c->box[2], c->box[3], c->box[4], c->box[5])) continue;
        MeshLayerRun* r = nRun ? &run[nRun - 1] : NULL;
        if (r && r->v == L->v && r->tex == c->tex && r->first + r->count == c->first) r->count += c->quads;
        else if (nRun < MAX_RUNS) { run[nRun].v = L->v; run[nRun].tex = c->tex; run[nRun].first = c->first; run[nRun].count = c->quads; run[nRun++].oz = L->oz; }
    }
}
int meshLayerRuns(const MeshLayerRun** r) { *r = run; return nRun; }
