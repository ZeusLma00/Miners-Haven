// Voxel-model kit: scratch grid, greedy mesher, transforms, drawing. See vox3d.h.
#include "vox3d.h"
#include "mesh3d.h"
#include "tex3d.h"
#include <math.h>
#include <string.h>

// ===================================================================
//  Scratch grid
// ===================================================================
static unsigned char G[VOX_MAX * VOX_MAX * VOX_MAX];
static int GW, GH, GD;
static int fillLo[3], fillHi[3];                 // the box of cells that were set (x, y, z; hi is one past): all voxMesh looks at

void voxBegin(int w, int h, int d) {
    GW = w > VOX_MAX ? VOX_MAX : w;
    GH = h > VOX_MAX ? VOX_MAX : h;
    GD = d > VOX_MAX ? VOX_MAX : d;
    memset(G, 0, (size_t)(GW * GH * GD));
    fillLo[0] = GW; fillLo[1] = GH; fillLo[2] = GD;
    fillHi[0] = fillHi[1] = fillHi[2] = 0;
}
void voxSet(int x, int y, int z, int col) {
    if (x < 0 || y < 0 || z < 0 || x >= GW || y >= GH || z >= GD) return;
    G[(y * GD + z) * GW + x] = (unsigned char)col;
    if (x < fillLo[0]) fillLo[0] = x;
    if (x >= fillHi[0]) fillHi[0] = x + 1;
    if (y < fillLo[1]) fillLo[1] = y;
    if (y >= fillHi[1]) fillHi[1] = y + 1;
    if (z < fillLo[2]) fillLo[2] = z;
    if (z >= fillHi[2]) fillHi[2] = z + 1;
}
int voxGet(int x, int y, int z) {
    if (x < 0 || y < 0 || z < 0 || x >= GW || y >= GH || z >= GD) return 0;
    return G[(y * GD + z) * GW + x];
}
const unsigned char* voxRow(int y, int z) { return &G[(y * GD + z) * GW]; }
void voxBox(int x0, int y0, int z0, int x1, int y1, int z1, int col) {
    for (int y = y0; y < y1; y++)
        for (int z = z0; z < z1; z++)
            for (int x = x0; x < x1; x++) voxSet(x, y, z, col);
}

// In place: a cell is always written before (or at) the voxels it was made from
void voxHalve(int* w, int* h, int* d) {
    int W = GW, H = GH, D = GD, w2 = (W + 1) / 2, h2 = (H + 1) / 2, d2 = (D + 1) / 2, out = 0;
    for (int y = 0; y < h2; y++) for (int z = 0; z < d2; z++) for (int x = 0; x < w2; x++) {
        int cs[8], n = 0;
        if (x * 2 + 1 >= fillLo[0] && x * 2 < fillHi[0] && y * 2 + 1 >= fillLo[1] && y * 2 < fillHi[1] && z * 2 + 1 >= fillLo[2] && z * 2 < fillHi[2])
            for (int k = 0; k < 8; k++) {
                int c = voxGet(x * 2 + (k & 1), y * 2 + ((k >> 1) & 1), z * 2 + (k >> 2));
                if (c) cs[n++] = c;
            }
        int best = 0, bestN = 0;
        if (n >= 3)
            for (int i = 0; i < n; i++) {
                int cnt = 0;
                if (cs[i] == best) continue;
                for (int j = i; j < n; j++) cnt += cs[j] == cs[i];
                if (cnt > bestN) { bestN = cnt; best = cs[i]; }
                if (bestN * 2 >= n) break;
            }
        G[out++] = (unsigned char)best;
    }
    memset(G + out, 0, sizeof G - out);
    GW = w2; GH = h2; GD = d2;
    for (int i = 0; i < 3; i++) { fillLo[i] /= 2; fillHi[i] = (fillHi[i] + 1) / 2; }
    *w = w2; *h = h2; *d = d2;
}

// Cutting quads into cells (voxMeshCell): faces of color c on axis a may not grow across model
// coordinate x when cellEdge says so (colors with a repeating material only, if a palette was given)
static VoxMat MATS[VOX_MATS];
static int meshCell;
static const VoxCol* cellPal;
void voxMeshCell(int n, const VoxCol* pal) { meshCell = n > 0 ? n : 0; cellPal = pal; }
static bool cutsCol(int c, int a) {
    if (!meshCell) return false;
    if (!cellPal) return true;
    int g = cellPal[c].glow;
    if (g < 2 || !MATS[g].model) return false;
    return !(MATS[g].decal && a == 0);           // a decal is stretched over a whole side (x) face
}
static bool cellEdge(int x) { return ((x % meshCell) + meshCell) % meshCell == 0; }
static int cellShift(int c) { return cellPal && cellPal[c].glow >= 2 ? MATS[cellPal[c].glow].shift : 0; }

// Greedy meshing: for each of the 6 directions and each slice, the faces
// between a solid voxel and air form a 2D mask of colors; same-colored
// rectangles in the mask become one quad.
int voxMesh(VoxMesh* m, float ox, float oy, float oz, float scale) {
    static unsigned char mask[VOX_MAX * VOX_MAX], open[VOX_MAX];      // (open: the rows of the slice with any faces)
    int dims[3] = { GW, GH, GD };
    int added = 0;
    // where voxel 0 is in whole model units (cells are counted from the model's origin)
    int io[3] = { (int)floorf(ox / scale + 0.5f), (int)floorf(oy / scale + 0.5f), (int)floorf(oz / scale + 0.5f) };
    for (int a = 0; a < 3; a++) {
        int u = (a + 1) % 3, v = (a + 2) % 3;
        for (int sg = 0; sg < 2; sg++) {                  // 0: face toward +a, 1: toward -a
            int dir = a * 2 + sg;
            int x[3];
            const int step[3] = { 1, GW * GD, GW };          // one voxel along x, y, z in G
            const int i0 = fillLo[u], i1 = fillHi[u], j0 = fillLo[v], j1 = fillHi[v];
            for (x[a] = fillLo[a]; x[a] < fillHi[a]; x[a]++) {
                // the slice's open faces. (Models are built during play, when something new comes into
                // view, so this is kept quick: no bounds checks, and empty slices stop here)
                bool edge = sg ? x[a] == 0 : x[a] == dims[a] - 1, any = false;
                int nb = sg ? -step[a] : step[a];
                for (int jv = j0; jv < j1; jv++) {
                    unsigned char* mk = &mask[jv * dims[u] + i0];
                    const unsigned char* g = &G[x[a] * step[a] + jv * step[v] + i0 * step[u]];
                    unsigned char row = 0;
                    const int du = step[u];
                    if (edge) for (int iu = i0; iu < i1; iu++, g += du) row |= *mk++ = *g;      // (nothing beyond the grid)
                    else for (int iu = i0; iu < i1; iu++, g += du) {
                        unsigned char c = g[nb] ? 0 : *g;
                        *mk++ = c;
                        row |= c;
                    }
                    open[jv] = row != 0;
                    any |= row != 0;
                }
                if (!any) continue;
                for (int j = j0; j < j1; j++) if (open[j])
                    for (int i = i0; i < i1;) {
                        int c = mask[j * dims[u] + i];
                        if (!c) { i++; continue; }
                        int w = 1;
                        bool cut = cutsCol(c, a);
                        int cs = cut ? cellShift(c) : 0;
                        while (i + w < i1 && mask[j * dims[u] + i + w] == c && !(cut && cellEdge(io[u] + i + w + cs))) w++;
                        int h = 1;
                        for (; j + h < j1; h++) {
                            if (cut && cellEdge(io[v] + j + h + cs)) break;
                            bool ok = true;
                            for (int k = 0; k < w; k++)
                                if (mask[(j + h) * dims[u] + i + k] != c) { ok = false; break; }
                            if (!ok) break;
                        }
                        for (int jj = 0; jj < h; jj++)
                            for (int k = 0; k < w; k++) mask[(j + jj) * dims[u] + i + k] = 0;
                        if (m->n < m->cap) {
                            VoxQuad* q = &m->q[m->n++];
                            float plane = (float)(x[a] + (sg ? 0 : 1));
                            const float o[3] = { ox, oy, oz };
                            float p[3];
                            p[a] = plane; p[u] = (float)i; p[v] = (float)j;
                            for (int e = 0; e < 3; e++) q->p[e] = o[e] + p[e] * scale;
                            q->w = w * scale; q->h = h * scale;
                            q->col = (unsigned char)c;
                            q->dir = (unsigned char)dir;
                            added++;
                        }
                        i += w;
                    }
            }
        }
    }
    return added;
}

static const unsigned char AXU[3] = { 1, 2, 0 }, AXV[3] = { 2, 0, 1 };      // a face's own two axes: (a + 1) % 3, (a + 2) % 3
void voxCorners(const VoxQuad* q, float p[4][3]) {
    int a = q->dir >> 1, u = AXU[a], v = AXV[a];
    for (int k = 0; k < 4; k++) { p[k][0] = q->p[0]; p[k][1] = q->p[1]; p[k][2] = q->p[2]; }
    p[1][u] += q->w; p[2][u] += q->w;
    p[2][v] += q->h; p[3][v] += q->h;
}

// ===================================================================
//  Transforms
// ===================================================================
void voxXfIdent(VoxXf* x) {
    static const float I[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 };
    memcpy(x->m, I, sizeof I);
    x->t[0] = x->t[1] = x->t[2] = 0;
}
void voxXfMul(VoxXf* out, const VoxXf* a, const VoxXf* b) {
    VoxXf r;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            r.m[i * 3 + j] = a->m[i * 3] * b->m[j] + a->m[i * 3 + 1] * b->m[3 + j] + a->m[i * 3 + 2] * b->m[6 + j];
        r.t[i] = a->m[i * 3] * b->t[0] + a->m[i * 3 + 1] * b->t[1] + a->m[i * 3 + 2] * b->t[2] + a->t[i];
    }
    *out = r;
}
void voxXfTrans(VoxXf* x, float tx, float ty, float tz) {
    VoxXf b; voxXfIdent(&b);
    b.t[0] = tx; b.t[1] = ty; b.t[2] = tz;
    voxXfMul(x, x, &b);
}
void voxXfRotX(VoxXf* x, float a) {
    VoxXf b; voxXfIdent(&b);
    float c = cosf(a), s = sinf(a);
    b.m[4] = c; b.m[5] = -s; b.m[7] = s; b.m[8] = c;
    voxXfMul(x, x, &b);
}
void voxXfRotY(VoxXf* x, float a) {
    VoxXf b; voxXfIdent(&b);
    float c = cosf(a), s = sinf(a);
    b.m[0] = c; b.m[2] = s; b.m[6] = -s; b.m[8] = c;
    voxXfMul(x, x, &b);
}
void voxXfRotZ(VoxXf* x, float a) {
    VoxXf b; voxXfIdent(&b);
    float c = cosf(a), s = sinf(a);
    b.m[0] = c; b.m[1] = -s; b.m[3] = s; b.m[4] = c;
    voxXfMul(x, x, &b);
}
void voxXfScale(VoxXf* x, float s) {
    VoxXf b; voxXfIdent(&b);
    b.m[0] = b.m[4] = b.m[8] = s;
    voxXfMul(x, x, &b);
}
void voxXfApply(const VoxXf* x, const float p[3], float out[3]) {
    for (int i = 0; i < 3; i++)
        out[i] = x->m[i * 3] * p[0] + x->m[i * 3 + 1] * p[1] + x->m[i * 3 + 2] * p[2] + x->t[i];
}

// ===================================================================
//  Drawing
// ===================================================================
static float eyeX, eyeY, eyeZ;
static float wuv[4][2];
static bool  uvReady;
static bool  hideOn;
static float hideN[3];
void voxHideFacing(const float n[3]) {
    hideOn = n != NULL;
    if (n) { hideN[0] = n[0]; hideN[1] = n[1]; hideN[2] = n[2]; }
}
static int   voxTex = TEX_MISC;      // TEX_MISC, or TEX_VOXW for deco3d's town models (same texture)
void voxSetBatch(int tex) { voxTex = tex; }
void voxTownBatch(int quads) { voxTex = MESH_CAP[TEX_VOXW] - meshQuadCount(TEX_VOXW) >= quads ? TEX_VOXW : TEX_MISC; }

void voxFrame(const float camEye[3]) {
    eyeX = camEye[0]; eyeY = camEye[1]; eyeZ = camEye[2];
    if (!uvReady) {
        float u0, v0, u1, v1;
        tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
        float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;      // the middle of the white tile
        for (int i = 0; i < 4; i++) { wuv[i][0] = cu; wuv[i][1] = cv; }
        uvReady = true;
    }
}

static const float NRM[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

// Soft "sun from above, a little from the side" shading, like cave3d's FSHADE
static float shadeFor(const float n[3]) {
    float s = 0.70f + 0.30f * n[1] + 0.07f * n[0] - 0.03f * n[2];
    return s < 0.35f ? 0.35f : s;
}

// ===================================================================
//  Materials (vox3d.h): the crafted tools' surfaces
// ===================================================================
static const VoxMatFx MFX_STILL = { 0.0f, { 0, 0, 0 }, 0.0f, 0.0f, 2, false };
static VoxMatFx MFX = { 0.0f, { 0, 0, 0 }, 0.0f, 0.0f, 2, false };
void voxMatSet(int slot, const VoxMat* m) { if (slot >= 2 && slot < VOX_MATS && m) MATS[slot] = *m; }
const VoxMat* voxMatGet(int slot) { return slot >= 2 && slot < VOX_MATS && MATS[slot].model ? &MATS[slot] : NULL; }
void voxMatFx(const VoxMatFx* fx) { MFX = fx ? *fx : MFX_STILL; }

static float SINT[256];
static bool  sinReady;
static float fsin(float a) {                     // a sine good enough for glows (256 steps)
    if (!sinReady) { for (int i = 0; i < 256; i++) SINT[i] = sinf(i * (6.2831853f / 256.0f)); sinReady = true; }
    return SINT[(int)(a * (256.0f / 6.2831853f) + 4096.0f * 256.0f) & 255];
}
// What a shiny surface shows in direction r (ry = up, rk = toward the key light): a dark floor, a
// soft sky, a bright line where they meet, and a hot spot from a light up and to the left
static const float KEYL[3] = { -0.45f, 0.77f, 0.45f };
static float envOf(float ry, float rk) {
    float e = ry > 0.0f ? 0.30f + 0.30f * ry : 0.08f + 0.22f * (1.0f + ry);
    float h = (ry - 0.08f) * 7.0f;
    h = 1.0f - h * h;
    if (h > 0.0f) e += 0.45f * h;
    if (rk > 0.80f) { float t = (rk - 0.80f) * 5.0f; e += 1.6f * t * t; }
    return e;
}
static void hueOf(float h, float out[3]) {       // h in turns: a soft rainbow
    h -= floorf(h);
    for (int i = 0; i < 3; i++) {
        float x = h * 6.0f + (i == 0 ? 0.0f : i == 1 ? 4.0f : 2.0f);
        x -= floorf(x / 6.0f) * 6.0f;
        float v = fabsf(x - 3.0f) - 1.0f;
        out[i] = v < 0 ? 0 : v > 1 ? 1 : v;
    }
}
static unsigned qhash(unsigned n) { n ^= n >> 15; n *= 0x2c1b3c6du; n ^= n >> 12; n *= 0x297a2d39u; n ^= n >> 15; return n; }

// What each palette color with a material needs, worked out once per voxDraw call (a tool
// repeats a handful of colors over hundreds of quads): its flat color for each of the six face
// directions, the color its reflections take, and how strong they, the glint and a flash are
// (whole = the finished color of a face direction, when nothing changes along it: bit per direction in have)
// quick = every quad facing the same way has one color (matWhole), and needs nothing else but its
// place on the tile (from ub, vb, k16 uv a voxel): voxDraw writes them straight out
typedef struct { float flat[6][3], tint[3], shine, glintK, flashK, waveK, whole[6][3], ub, vb, k16; unsigned stamp, have; bool quick; } MatCol;
static MatCol   mcol[256];
static unsigned mcolDraw;
static float    dirE[6], dirRy[6], dirRk[6];   // reflections per face direction, seen from the model's middle
static unsigned dirDraw;

static void matPrep(MatCol* o, const VoxMat* m, const VoxCol* col, const float light[3], int texLod, const float wn[6][3], bool oneShine) {
    float kr = col->r * (1.0f / 255.0f), kg = col->g * (1.0f / 255.0f), kb = col->b * (1.0f / 255.0f);
    float base[3] = { kr * m->inv[0], kg * m->inv[1], kb * m->inv[2] };
    float invGray = m->invGray;
    if (texLod == 0) { base[0] = kr; base[1] = kg; base[2] = kb; invGray = 1.0f; }   // plain: no texel to make up for
    int model = m->model;
    o->have = 0;
    bool self = model == VM_GLOW || model == VM_HOT || model == VM_AURORA;
    for (int d = 0; d < 6; d++) {
        float s = shadeFor(wn[d]), diff[3];
        switch (model) {
        case VM_METAL: case VM_IRID: { float k = 0.20f + 0.40f * s; for (int i = 0; i < 3; i++) diff[i] = k * light[i]; } break;
        case VM_GEM: { float k = 0.52f + 0.30f * s; for (int i = 0; i < 3; i++) diff[i] = k * (light[i] < 0.6f ? 0.6f : light[i]); } break;
        case VM_GLOW:   diff[0] = diff[1] = diff[2] = 0.84f + 0.16f * s; break;
        case VM_HOT:    diff[0] = diff[1] = diff[2] = 0.66f + 0.34f * s; break;
        case VM_AURORA: diff[0] = diff[1] = diff[2] = 0.86f + 0.14f * s; break;
        default:        for (int i = 0; i < 3; i++) diff[i] = s * light[i]; break;   // MATTE, SATIN
        }
        for (int i = 0; i < 3; i++) o->flat[d][i] = base[i] * diff[i];
    }
    // the color a reflection takes: white (chrome) .. the palette color brought up to full brightness (gold, copper)
    float km = kr > kg ? (kr > kb ? kr : kb) : (kg > kb ? kg : kb);
    if (km < 0.05f) km = 0.05f;
    o->tint[0] = 1.0f + (kr / km - 1.0f) * m->tint; o->tint[1] = 1.0f + (kg / km - 1.0f) * m->tint; o->tint[2] = 1.0f + (kb / km - 1.0f) * m->tint;
    float lAvg = (light[0] + light[1] + light[2]) * (1.0f / 3.0f);
    float envL = 0.42f + 0.58f * (lAvg > 1.0f ? 1.0f : lAvg);           // reflections dim in the dark, never all the way
    o->shine = (model == VM_SATIN ? 0.28f : 0.5f) * m->sheen * invGray * envL;
    o->glintK = 0.7f * m->glint * invGray * (self ? 0.6f : envL);
    o->flashK = m->twinkle * invGray;
    o->waveK = m->pulseLen > 0.0f ? 6.2831853f / m->pulseLen : 0.0f;
    const float du = texLod == 2 ? m->du : m->mdu, in = 0.03f / TX_MISC_SIZE;      // (as in matQuad)
    o->ub = (texLod == 2 ? m->u0 : m->mu0) + in; o->vb = (texLod == 2 ? m->v0 : m->mv0) - du + in; o->k16 = (du - 2.0f * in) * (1.0f / 16.0f);
    o->quick = texLod > 0 && !m->decal && m->twinkle <= 0.0f && !(self && m->pulse > 0.0f) && model != VM_AURORA && model != VM_IRID && !(MFX.sweepW > 0.0f && m->glint > 0.0f)
            && (oneShine || m->sheen <= 0.0f || model == VM_GLOW);
}
// The one color of a quick material's faces in direction d (as matQuad works it out for a whole face); e = the reflection there
static void matWhole(MatCol* o, const VoxMat* m, int d, float e) {
    float sh = m->sheen > 0.0f && m->model != VM_GLOW ? (m->model == VM_GEM ? e * e * 1.6f : e) * o->shine : 0.0f;
    for (int i = 0; i < 3; i++) {
        float c = o->flat[d][i] + o->tint[i] * sh;
        o->whole[d][i] = c < 0.0f ? 0.0f : c > 2.0f ? 2.0f : c;
    }
    o->have |= 1u << d;
}
static void dirPrep(const VoxXf* xf, const float wn[6][3]) {
    float v[3] = { xf->t[0] - eyeX, xf->t[1] - eyeY, xf->t[2] - eyeZ };
    float il = 1.0f / sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + 1e-6f);
    for (int i = 0; i < 3; i++) v[i] *= il;
    for (int d = 0; d < 6; d++) {
        const float* n = wn[d];
        float dn = v[0] * n[0] + v[1] * n[1] + v[2] * n[2];
        float r[3] = { v[0] - 2.0f * dn * n[0], v[1] - 2.0f * dn * n[1], v[2] - 2.0f * dn * n[2] };
        dirRy[d] = r[1];
        dirRk[d] = r[0] * KEYL[0] + r[1] * KEYL[1] + r[2] * KEYL[2];
        dirE[d] = envOf(dirRy[d], dirRk[d]);
    }
}

// One quad with a material: its tile's uv from where its corners are on the model, and a color per
// corner (the tile x the palette color x how the material takes the light). p = world corners.
// texLod: 2 sharp tile, 1 soft tile, 0 plain color. shineLod: 2 reflections per corner, 1 per face
// (perDir: per face direction, for small models), 0 none
static void matQuad(const VoxMat* m, MatCol* mc, const VoxQuad* q, int qi, const float p[4][3], const float n[3],
                    int texLod, int shineLod, bool perDir, Vtx3* out) {
    float uv[4][2], cc[4][3];
    // ---- uv: the face's two axes on the model (x faces: z, y; y faces: z, x; z faces: x, y) ----
    int a = q->dir >> 1, U = a == 2 ? 0 : 2, V = a == 1 ? 0 : 1;
    float m4[4][3];
    voxCorners(q, m4);
    if (m->rot) { int t = U; U = V; V = t; }
    float mu = m4[0][U], xu = m4[2][U], mv = m4[0][V], xv = m4[2][V];   // (corners 0 and 2 are opposite, 0 the lowest)
    // the tile's bottom row sits at the bottom of the face (v = 1 is the atlas's top row)
    const float du = texLod == 2 ? m->du : m->mdu, in = 0.03f / TX_MISC_SIZE, span = du - 2.0f * in;
    const float ub = (texLod == 2 ? m->u0 : m->mu0) + in, vb = (texLod == 2 ? m->v0 : m->mv0) - du + in;
    if (texLod == 0) { for (int k = 0; k < 4; k++) { uv[k][0] = wuv[k][0]; uv[k][1] = wuv[k][1]; } }
    else if (m->decal && a == 0) {               // stretched over a side face
        float su = xu - mu > 0.01f ? span / (xu - mu) : 0, sv = xv - mv > 0.01f ? span / (xv - mv) : 0;
        for (int k = 0; k < 4; k++) {
            uv[k][0] = ub + (m4[k][U] - mu) * su;
            uv[k][1] = vb + (m4[k][V] - mv) * sv;
        }
    } else {                                     // repeating every 16 voxels (voxMeshCell keeps each quad inside one)
        float sh = m->shift;
        float ou = (float)((int)((mu + sh) * (1.0f / 16.0f) + 1024.001f) - 1024) * 16.0f - sh;   // floor(), cheaply
        float ov = (float)((int)((mv + sh) * (1.0f / 16.0f) + 1024.001f) - 1024) * 16.0f - sh;
        float k16 = span * (1.0f / 16.0f);
        for (int k = 0; k < 4; k++) {
            uv[k][0] = ub + (m4[k][U] - ou) * k16;
            uv[k][1] = vb + (m4[k][V] - ov) * k16;
        }
    }
    // ---- colors ----
    int model = m->model;
    bool self = model == VM_GLOW || model == VM_HOT || model == VM_AURORA;
    bool reflect = m->sheen > 0.0f && model != VM_GLOW && model != VM_AURORA;
    bool pulse = self && m->pulse > 0.0f, sweep = MFX.sweepW > 0.0f && m->glint > 0.0f;
    // one color for the whole face unless something changes along it (a reflection per corner, or a
    // big face with a wave, the aurora or the glint running along it)
    bool big = (xu - mu) + (xv - mv) > 2.5f && MFX.detail >= 2;   // (low detail: always one color)
    bool shineC = reflect && shineLod >= 2 && (xu - mu) + (xv - mv) > 2.5f;   // (a reflection barely changes over a face of 1 or 2 voxels)
    bool corner = shineC || (big && ((pulse && mc->waveK > 0.0f) || model == VM_AURORA || sweep));
    int ncol = corner ? 4 : 1;
    float ctr[3] = { (m4[0][0] + m4[2][0]) * 0.5f, (m4[0][1] + m4[2][1]) * 0.5f, (m4[0][2] + m4[2][2]) * 0.5f };
    float e0 = 0.62f, ry0 = 0.3f, rk0 = 0.3f;     // a reflection for the whole face
    if (reflect && shineLod >= 1 && !shineC) {
        if (perDir && shineLod == 1) { e0 = dirE[q->dir]; ry0 = dirRy[q->dir]; rk0 = dirRk[q->dir]; }
        else {
            float cx = (p[0][0] + p[2][0]) * 0.5f - eyeX, cy = (p[0][1] + p[2][1]) * 0.5f - eyeY, cz = (p[0][2] + p[2][2]) * 0.5f - eyeZ;
            float dn = cx * n[0] + cy * n[1] + cz * n[2];
            float il = 1.0f / sqrtf(cx * cx + cy * cy + cz * cz + 1e-6f);
            ry0 = (cy - 2.0f * dn * n[1]) * il;
            rk0 = ((cx * KEYL[0] + cy * KEYL[1] + cz * KEYL[2]) - 2.0f * dn * (n[0] * KEYL[0] + n[1] * KEYL[1] + n[2] * KEYL[2])) * il;
            e0 = envOf(ry0, rk0);
        }
    }
    float flash = 0.0f;
    if (m->twinkle > 0.0f) {                     // a facet catches the light now and then
        float x = MFX.time * 0.011f + (qhash((unsigned)qi * 2654435761u + q->col) & 1023) * (1.0f / 1024.0f);
        x -= (float)(int)x;
        if (x < 0.06f) flash = mc->flashK * (1.0f - x * (1.0f / 0.06f));
    }
    const float* flat = mc->flat[q->dir];
    const float* sd = MFX.sweepDir;
    float nk = n[0] * KEYL[0] + n[1] * KEYL[1] + n[2] * KEYL[2];
    // small models, plain surfaces: every quad facing this way has the same color (but for the glint or a flash)
    bool same = !pulse && model != VM_AURORA && (!reflect || (shineLod == 1 && perDir));
    if (same && !sweep && flash <= 0.0f && (mc->have >> q->dir & 1)) {
        const float* w = mc->whole[q->dir];
        for (int k = 0; k < 4; k++, out++) {
            out->x = p[k][0]; out->y = p[k][1]; out->z = p[k][2];
            out->u = uv[k][0]; out->v = uv[k][1];
            out->r = w[0]; out->g = w[1]; out->b = w[2];
        }
        return;
    }
    for (int k = 0; k < ncol; k++) {
        const float* mp = corner ? m4[k] : ctr;             // where on the model (waves, the glint)
        float along = mp[0] * sd[0] + mp[1] * sd[1] + mp[2] * sd[2];
        float c[3] = { flat[0], flat[1], flat[2] };
        if (pulse) {                                          // breathing, or a wave running along the tool
            float g = 1.0f + m->pulse * fsin(MFX.time * m->pulseSpd + along * mc->waveK);
            c[0] *= g; c[1] *= g; c[2] *= g;
        }
        if (model == VM_AURORA) {                 // aurora glass: soft colors drifting through it
            float h[3], lum = (flat[0] + flat[1] + flat[2]) * (1.0f / 3.0f) * 1.25f;
            hueOf(0.30f + 0.22f * fsin(MFX.time * 0.021f + along * 0.35f), h);
            for (int i = 0; i < 3; i++) c[i] = (0.35f + 0.65f * h[i]) * lum;
        }
        if (reflect) {
            float e = e0, ry = ry0, rk = rk0;
            if (shineC) {
                float dx = p[k][0] - eyeX, dy = p[k][1] - eyeY, dz = p[k][2] - eyeZ;
                float dn = dx * n[0] + dy * n[1] + dz * n[2];
                float il = 1.0f / sqrtf(dx * dx + dy * dy + dz * dz + 1e-6f);
                ry = (dy - 2.0f * dn * n[1]) * il;
                rk = ((dx * KEYL[0] + dy * KEYL[1] + dz * KEYL[2]) - 2.0f * dn * nk) * il;
                e = envOf(ry, rk);
            }
            if (model == VM_GEM) e = e * e * 1.6f;       // gems: darker between the flashes, brighter in them
            float sh = e * mc->shine;
            if (model == VM_IRID) {                     // a rainbow sheen that shifts as it turns
                float h[3];
                hueOf(ry * 0.9f + rk * 0.6f + MFX.time * 0.004f, h);
                for (int i = 0; i < 3; i++) c[i] += (0.62f + 0.38f * h[i]) * sh;
            } else { c[0] += mc->tint[0] * sh; c[1] += mc->tint[1] * sh; c[2] += mc->tint[2] * sh; }
        }
        if (sweep) {                              // the glint running along the tool
            float d = along - MFX.sweepPos;
            float g = 1.0f - (d < 0 ? -d : d) / MFX.sweepW;
            if (g > 0.0f) { g *= mc->glintK; c[0] += g; c[1] += g * 0.97f; c[2] += g * 0.9f; }
        }
        if (flash > 0.0f) { c[0] += flash; c[1] += flash; c[2] += flash; }
        for (int i = 0; i < 3; i++) cc[k][i] = c[i] < 0.0f ? 0.0f : c[i] > 2.0f ? 2.0f : c[i];
    }
    if (same && !sweep && flash <= 0.0f && !corner) { memcpy(mc->whole[q->dir], cc[0], sizeof cc[0]); mc->have |= 1u << q->dir; }
    for (int k = 0; k < 4; k++, out++) {
        const float* c = cc[corner ? k : 0];
        out->x = p[k][0]; out->y = p[k][1]; out->z = p[k][2];
        out->u = uv[k][0]; out->v = uv[k][1];
        out->r = c[0]; out->g = c[1]; out->b = c[2];
    }
}

// The static town is being baked: quads go through meshQuadSeen one by one
static void putQuad(const Vtx3* o) {
    float p[4][3], uv[4][2], c[4][3];
    for (int k = 0; k < 4; k++, o++) {
        p[k][0] = o->x; p[k][1] = o->y; p[k][2] = o->z;
        uv[k][0] = o->u; uv[k][1] = o->v;
        c[k][0] = o->r; c[k][1] = o->g; c[k][2] = o->b;
    }
    meshQuadSeen(voxTex, p, uv, c);
}
static float U8F[256];                           // n / 255

void voxDraw(const VoxMesh* m, int q0, int q1, const VoxXf* xf, const VoxCol* pal, const float light[3]) {
    if (!uvReady) return;
    if (q1 > m->n) q1 = m->n;
    // world normal per direction (uniform scale: normalise once)
    float wn[6][3];
    for (int d = 0; d < 6; d++) {
        float n[3] = { 0, 0, 0 }, l;
        for (int i = 0; i < 3; i++) n[i] = xf->m[i * 3] * NRM[d][0] + xf->m[i * 3 + 1] * NRM[d][1] + xf->m[i * 3 + 2] * NRM[d][2];
        l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l < 1e-6f) l = 1;
        for (int i = 0; i < 3; i++) wn[d][i] = n[i] / l;
    }
    bool capt = meshAllSides();                      // static town bake / recording: seen from every side
    // materials: how much detail fits, from how big a model voxel is on screen (240 px over the
    // top screen's 62 degree view: 200 px for a unit 1 unit away). Under 4 px a voxel (or on low
    // detail), a face direction shares one reflection (the model is small: it barely changes over it)
    float su = sqrtf(xf->m[0] * xf->m[0] + xf->m[3] * xf->m[3] + xf->m[6] * xf->m[6]);
    float ex = xf->t[0] - eyeX, ey = xf->t[1] - eyeY, ez = xf->t[2] - eyeZ;
    float ppv = 200.0f * su / sqrtf(ex * ex + ey * ey + ez * ez + 1e-4f);
    int texLod = ppv >= 4.0f ? 2 : ppv >= 1.3f ? 1 : 0, shineLod = ppv >= 4.0f ? 2 : ppv >= 1.0f ? 1 : 0;
    bool perDir = ppv < 4.0f || MFX.detail < 2;         // (low detail: always)
    if (texLod > MFX.detail) texLod = MFX.detail;
    if (shineLod > MFX.detail) shineLod = MFX.detail;
    if (MFX.faceShine && shineLod > 1) { shineLod = 1; perDir = true; }
    bool mats = texLod > 0 || shineLod > 0;             // (far off: plain colors)
    if (++mcolDraw == 0) { for (int i = 0; i < 256; i++) mcol[i].stamp = 0; mcolDraw = 1; }
    if (U8F[255] == 0.0f) for (int i = 0; i < 256; i++) U8F[i] = i / 255.0f;

    // This runs over thousands of quads a frame, so what's the same for a whole face direction is
    // worked out first: its light, and where the camera is along the model's axis (the back-face
    // test is then one comparison: the GPU draws both sides, so faces turned away are skipped)
    float lit[6][3], eyeAt[6];
    for (int d = 0; d < 6; d++) {
        int a = d >> 1;
        const float* n = wn[d];
        float s = shadeFor(n);
        for (int i = 0; i < 3; i++) lit[d][i] = light[i] * s;
        float c0 = xf->m[a], c1 = xf->m[a + 3], c2 = xf->m[a + 6], ll = c0 * c0 + c1 * c1 + c2 * c2;
        float e = ll > 1e-12f ? -(ex * c0 + ey * c1 + ez * c2) / ll : 0.0f;
        eyeAt[d] = capt ? 1e9f : d & 1 ? -e : e;
        if (hideOn && n[0] * hideN[0] + n[1] * hideN[1] + n[2] * hideN[2] > 0.5f) eyeAt[d] = -1e9f;   // (voxHideFacing)
    }
    const float* M = xf->m;
    const float tx = xf->t[0], ty = xf->t[1], tz = xf->t[2], wu = wuv[0][0], wv = wuv[0][1];
    const float oz = meshOriginZ();                     // (vertices are stored from here: mesh3d.h)
    Vtx3 one[4], *run;
    int room = meshRun(voxTex, &run), used = 0;
    const VoxQuad* q = &m->q[q0];
    for (int k = q0; k < q1; k++, q++) {
        int d = q->dir, a = d >> 1;
        const float* p0 = q->p;
        if ((d & 1 ? -p0[a] : p0[a]) > eyeAt[d]) continue;
        if (run && used >= room) break;
        Vtx3* o = run ? run + used * 4 : one;
        used++;
        // corner 0, then along the face's two edges
        int u = AXU[a], v = AXV[a];
        float w = q->w, h = q->h;
        float x = M[0] * p0[0] + M[1] * p0[1] + M[2] * p0[2] + tx;
        float y = M[3] * p0[0] + M[4] * p0[1] + M[5] * p0[2] + ty;
        float z = M[6] * p0[0] + M[7] * p0[1] + M[8] * p0[2] + tz;
        float ux = M[u] * w, uy = M[u + 3] * w, uz = M[u + 6] * w;
        float vx = M[v] * h, vy = M[v + 3] * h, vz = M[v + 6] * h;
        const VoxCol* col = &pal[q->col];
        int g = col->glow, model = g >= 2 ? MATS[g].model : 0;
        if (model && mats) {
            MatCol* mc = &mcol[q->col];
            if (mc->stamp != mcolDraw) { matPrep(mc, &MATS[g], col, light, texLod, wn, shineLod == 0 || (shineLod == 1 && perDir)); mc->stamp = mcolDraw; }
            if (perDir && shineLod == 1 && dirDraw != mcolDraw) { dirPrep(xf, wn); dirDraw = mcolDraw; }
            if (mc->quick) {                                // most of a figure's quads
                if (!(mc->have >> d & 1)) matWhole(mc, &MATS[g], d, shineLod == 1 ? dirE[d] : 0.62f);
                float sh = MATS[g].shift, tu = p0[u] + sh, tv = p0[v] + sh, k16 = mc->k16;
                tu -= (float)((int)(tu * (1.0f / 16.0f) + 1024.001f) - 1024) * 16.0f;
                tv -= (float)((int)(tv * (1.0f / 16.0f) + 1024.001f) - 1024) * 16.0f;
                bool turn = (a == 0) != (MATS[g].rot != 0);        // which of the face's edges runs along the tile
                float s0 = (turn ? tv : tu) * k16 + mc->ub, t0 = (turn ? tu : tv) * k16 + mc->vb;
                float s1 = s0 + (turn ? h : w) * k16, t1 = t0 + (turn ? w : h) * k16;
                const float r = mc->whole[d][0], gr = mc->whole[d][1], b = mc->whole[d][2];
                z -= oz;
                o[0].x = x;           o[0].y = y;           o[0].z = z;           o[0].u = s0;             o[0].v = t0;             o[0].r = r; o[0].g = gr; o[0].b = b;
                x += ux; y += uy; z += uz;
                o[1].x = x;           o[1].y = y;           o[1].z = z;           o[1].u = turn ? s0 : s1; o[1].v = turn ? t1 : t0; o[1].r = r; o[1].g = gr; o[1].b = b;
                x += vx; y += vy; z += vz;
                o[2].x = x;           o[2].y = y;           o[2].z = z;           o[2].u = s1;             o[2].v = t1;             o[2].r = r; o[2].g = gr; o[2].b = b;
                x -= ux; y -= uy; z -= uz;
                o[3].x = x;           o[3].y = y;           o[3].z = z;           o[3].u = turn ? s1 : s0; o[3].v = turn ? t0 : t1; o[3].r = r; o[3].g = gr; o[3].b = b;
                if (!run) putQuad(o);
                continue;
            }
            float p[4][3] = { { x, y, z }, { x + ux, y + uy, z + uz }, { x + ux + vx, y + uy + vy, z + uz + vz }, { x + vx, y + vy, z + vz } };
            matQuad(&MATS[g], mc, q, k, p, wn[d], texLod, shineLod, perDir, o);
            for (int i = 0; i < 4; i++) o[i].z -= oz;
            if (!run) putQuad(o);
        } else {
            float r = U8F[col->r], gr = U8F[col->g], b = U8F[col->b];
            if (g == 1 || model == VM_GLOW || model == VM_HOT || model == VM_AURORA) {   // (a self-lit material far off still glows)
                r *= 1.12f; gr *= 1.12f; b *= 1.12f;     // a touch over, like the 2D emissive pixels
            } else { const float* l = lit[d]; r *= l[0]; gr *= l[1]; b *= l[2]; }
            z -= oz;
            o[0].x = x;           o[0].y = y;           o[0].z = z;           o[0].u = wu; o[0].v = wv; o[0].r = r; o[0].g = gr; o[0].b = b;
            x += ux; y += uy; z += uz;
            o[1].x = x;           o[1].y = y;           o[1].z = z;           o[1].u = wu; o[1].v = wv; o[1].r = r; o[1].g = gr; o[1].b = b;
            x += vx; y += vy; z += vz;
            o[2].x = x;           o[2].y = y;           o[2].z = z;           o[2].u = wu; o[2].v = wv; o[2].r = r; o[2].g = gr; o[2].b = b;
            x -= ux; y -= uy; z -= uz;
            o[3].x = x;           o[3].y = y;           o[3].z = z;           o[3].u = wu; o[3].v = wv; o[3].r = r; o[3].g = gr; o[3].b = b;
            if (!run) putQuad(o);
        }                                               // (callers box-test whole models; the GPU clips the rest)
    }
    if (run) meshRunEnd(voxTex, used);
}

static void cube(const float c[3], float h, const float rgb[3], const float* light) {
    if (!uvReady) return;
    static const float S[6] = { 0.77f, 0.63f, 1.0f, 0.4f, 0.67f, 0.73f };
    for (int d = 0; d < 6; d++) {
        const float* n = NRM[d];
        float fc[3] = { c[0] + n[0] * h, c[1] + n[1] * h, c[2] + n[2] * h };
        if (!meshAllSides() && (eyeX - fc[0]) * n[0] + (eyeY - fc[1]) * n[1] + (eyeZ - fc[2]) * n[2] < 0.0f) continue;
        int a = d / 2, u = (a + 1) % 3, v = (a + 2) % 3;
        float p[4][3];
        static const float CU[4] = { -1, 1, 1, -1 }, CV[4] = { -1, -1, 1, 1 };
        for (int k = 0; k < 4; k++) {
            p[k][a] = fc[a];
            p[k][u] = c[u] + CU[k] * h;
            p[k][v] = c[v] + CV[k] * h;
        }
        float col[3];
        if (light) for (int i = 0; i < 3; i++) col[i] = rgb[i] * light[i] * S[d];
        else       for (int i = 0; i < 3; i++) col[i] = rgb[i] * (0.82f + 0.18f * S[d]);
        meshQuad(voxTex, p, wuv, col);
    }
}
void voxGlowCube(const float c[3], float half, const float rgb[3]) { cube(c, half, rgb, NULL); }
void voxLitCube(const float c[3], float half, const float rgb[3], const float light[3]) { cube(c, half, rgb, light); }
void voxGlowQuad(const float p[4][3], const float rgb[3]) {
    if (!uvReady) return;
    meshQuad(voxTex, p, wuv, rgb);
}

// ---- models placed once, kept in world space (static town props: deco3d.c) ----
int voxBakeWorld(const VoxMesh* m, int q0, int q1, const VoxXf* xf, VoxWQ* out) {
    if (q1 > m->n) q1 = m->n;
    float wn[6][3];
    for (int d = 0; d < 6; d++) {
        float n[3], l;
        for (int i = 0; i < 3; i++) n[i] = xf->m[i * 3] * NRM[d][0] + xf->m[i * 3 + 1] * NRM[d][1] + xf->m[i * 3 + 2] * NRM[d][2];
        l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (l < 1e-6f) l = 1;
        for (int i = 0; i < 3; i++) wn[d][i] = n[i] / l;
    }
    int k = 0;
    for (int i = q0; i < q1; i++, k++) {
        const VoxQuad* q = &m->q[i];
        VoxWQ* o = &out[k];
        float mp[4][3];
        voxCorners(q, mp);
        for (int c = 0; c < 4; c++) voxXfApply(xf, mp[c], o->p[c]);
        const float* n = wn[q->dir];
        o->n[0] = n[0]; o->n[1] = n[1]; o->n[2] = n[2];
        o->d = n[0] * o->p[0][0] + n[1] * o->p[0][1] + n[2] * o->p[0][2];
        o->shade = shadeFor(n);
        o->col = q->col;
    }
    return k;
}
void voxDrawSpin(const VoxWQ* q, int n, const VoxCol* pal, const float light[3], const VoxSpin* sp) {
    if (!uvReady) return;
    if (U8F[255] == 0.0f) for (int i = 0; i < 256; i++) U8F[i] = i / 255.0f;
    Vtx3 one[4], *run;
    int room = meshRun(voxTex, &run), used = 0;
    const float wu = wuv[0][0], wv = wuv[0][1], oz = meshOriginZ();
    const float c = cosf(sp->yaw), s = sinf(sp->yaw), ax = sp->at[0], ay = sp->at[1], az = sp->at[2];
    const float ex = eyeX - ax, ey = eyeY - ay, ez = eyeZ - az;
    const float lx = c * ex - s * ez, lz = s * ex + c * ez;                       // the camera as the model sees it
    const float fade = sp->underH > 0 ? 1.0f / sp->underH : 0;
    float nx = 9, ny = 9, nz = 9, sr = 0, sg = 0, sb = 0, u = 0;                 // the last face's way, its light, its share of the light from below
    for (int k = 0; k < n; k++, q++) {
        if (lx * q->n[0] + ey * q->n[1] + lz * q->n[2] < q->d) continue;         // turned away from the camera
        if (run && used >= room) break;
        Vtx3* o = run ? run + used * 4 : one;
        used++;
        const VoxCol* col = &pal[q->col];
        const float cr = U8F[col->r], cg = U8F[col->g], cb = U8F[col->b];
        float r, g, b;
        bool lit = false;
        if (col->glow == 1) { r = cr * 1.12f; g = cg * 1.12f; b = cb * 1.12f; }
        else {
            if (q->n[0] != nx || q->n[1] != ny || q->n[2] != nz) {               // (faces come sorted by the way they look)
                nx = q->n[0]; ny = q->n[1]; nz = q->n[2];
                const float wn[3] = { c * nx + s * nz, ny, c * nz - s * nx };
                float f = shadeFor(wn);
                sr = light[0] * f; sg = light[1] * f; sb = light[2] * f;
                u = 0.65f - 0.35f * ny;                                          // (most on what faces down)
            }
            r = cr * sr; g = cg * sg; b = cb * sb;
            lit = q->p[0][1] < sp->underH || q->p[2][1] < sp->underH;
        }
        for (int i = 0; i < 3; i++) {
            const float* p = q->p[i];
            o[i].x = c * p[0] + s * p[2] + ax; o[i].y = p[1] + ay; o[i].z = c * p[2] - s * p[0] + az - oz;
        }
        o[3].x = o[0].x + o[2].x - o[1].x; o[3].y = o[0].y + o[2].y - o[1].y; o[3].z = o[0].z + o[2].z - o[1].z;
        for (int i = 0; i < 4; i++) { o[i].u = wu; o[i].v = wv; o[i].r = r; o[i].g = g; o[i].b = b; }
        if (lit) for (int i = 0; i < 4; i++) {
            float up = 1.0f - q->p[i][1] * fade;
            if (up <= 0) continue;
            up = up > 1 ? u : up * up * u;
            o[i].r += cr * up * sp->under[0]; o[i].g += cg * up * sp->under[1]; o[i].b += cb * up * sp->under[2];
        }
        if (!run) putQuad(one);                         // (deco3d box-tests each model)
    }
    if (run) meshRunEnd(voxTex, used);
}
