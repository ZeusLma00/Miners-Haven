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

void voxBegin(int w, int h, int d) {
    GW = w > VOX_MAX ? VOX_MAX : w;
    GH = h > VOX_MAX ? VOX_MAX : h;
    GD = d > VOX_MAX ? VOX_MAX : d;
    memset(G, 0, sizeof G);
}
void voxSet(int x, int y, int z, int col) {
    if (x < 0 || y < 0 || z < 0 || x >= GW || y >= GH || z >= GD) return;
    G[(y * GD + z) * GW + x] = (unsigned char)col;
}
int voxGet(int x, int y, int z) {
    if (x < 0 || y < 0 || z < 0 || x >= GW || y >= GH || z >= GD) return 0;
    return G[(y * GD + z) * GW + x];
}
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
        for (int k = 0; k < 8; k++) {
            int c = voxGet(x * 2 + (k & 1), y * 2 + ((k >> 1) & 1), z * 2 + (k >> 2));
            if (c) cs[n++] = c;
        }
        int best = 0, bestN = 0;
        if (n >= 3)
            for (int i = 0; i < n; i++) {
                int cnt = 0;
                for (int j = 0; j < n; j++) cnt += cs[j] == cs[i];
                if (cnt > bestN) { bestN = cnt; best = cs[i]; }
            }
        G[out++] = (unsigned char)best;
    }
    memset(G + out, 0, sizeof G - out);
    GW = w2; GH = h2; GD = d2;
    *w = w2; *h = h2; *d = d2;
}

// Greedy meshing: for each of the 6 directions and each slice, the faces
// between a solid voxel and air form a 2D mask of colors; same-colored
// rectangles in the mask become one quad.
int voxMesh(VoxMesh* m, float ox, float oy, float oz, float scale) {
    static unsigned char mask[VOX_MAX * VOX_MAX];
    int dims[3] = { GW, GH, GD };
    int added = 0;
    for (int a = 0; a < 3; a++) {
        int u = (a + 1) % 3, v = (a + 2) % 3;
        for (int sg = 0; sg < 2; sg++) {                  // 0: face toward +a, 1: toward -a
            int dir = a * 2 + sg;
            int x[3];
            for (x[a] = 0; x[a] < dims[a]; x[a]++) {
                for (x[v] = 0; x[v] < dims[v]; x[v]++)
                    for (x[u] = 0; x[u] < dims[u]; x[u]++) {
                        int c = voxGet(x[0], x[1], x[2]);
                        int n[3] = { x[0], x[1], x[2] };
                        n[a] += sg ? -1 : 1;
                        mask[x[v] * dims[u] + x[u]] = (unsigned char)((c && !voxGet(n[0], n[1], n[2])) ? c : 0);
                    }
                for (int j = 0; j < dims[v]; j++)
                    for (int i = 0; i < dims[u];) {
                        int c = mask[j * dims[u] + i];
                        if (!c) { i++; continue; }
                        int w = 1;
                        while (i + w < dims[u] && mask[j * dims[u] + i + w] == c) w++;
                        int h = 1;
                        for (; j + h < dims[v]; h++) {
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
                            float cu[4] = { (float)i, (float)(i + w), (float)(i + w), (float)i };
                            float cv[4] = { (float)j, (float)j, (float)(j + h), (float)(j + h) };
                            const float o[3] = { ox, oy, oz };
                            for (int k = 0; k < 4; k++) {
                                float p[3];
                                p[a] = plane; p[u] = cu[k]; p[v] = cv[k];
                                for (int e = 0; e < 3; e++) q->p[k][e] = o[e] + p[e] * scale;
                            }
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
    float p[4][3], c[3];
    bool capt = meshAllSides();                      // static town bake / recording: seen from every side
    for (int k = q0; k < q1; k++) {
        const VoxQuad* q = &m->q[k];
        voxXfApply(xf, q->p[0], p[0]);
        const float* n = wn[q->dir];
        if (hideOn && n[0] * hideN[0] + n[1] * hideN[1] + n[2] * hideN[2] > 0.5f) continue;   // (voxHideFacing)
        // back-face cull: the GPU draws both sides, so skip faces turned away from the camera
        // (one corner decides it, so the other three are only placed for faces that stay)
        if (!capt && (eyeX - p[0][0]) * n[0] + (eyeY - p[0][1]) * n[1] + (eyeZ - p[0][2]) * n[2] < 0.0f) continue;
        for (int i = 1; i < 4; i++) voxXfApply(xf, q->p[i], p[i]);
        const VoxCol* col = &pal[q->col];
        float r = col->r / 255.0f, g = col->g / 255.0f, b = col->b / 255.0f;
        if (col->glow) {
            float k2 = 1.12f;                             // a touch over, like the 2D emissive pixels
            c[0] = r * k2; c[1] = g * k2; c[2] = b * k2;
        } else {
            float s = shadeFor(n);
            c[0] = r * light[0] * s; c[1] = g * light[1] * s; c[2] = b * light[2] * s;
        }
        float cc[4][3] = { { c[0], c[1], c[2] }, { c[0], c[1], c[2] }, { c[0], c[1], c[2] }, { c[0], c[1], c[2] } };
        meshQuadSeen(voxTex, p, wuv, cc);      // (callers box-test whole models; the GPU clips the rest)
    }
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
        for (int c = 0; c < 4; c++) voxXfApply(xf, q->p[c], o->p[c]);
        const float* n = wn[q->dir];
        o->n[0] = n[0]; o->n[1] = n[1]; o->n[2] = n[2];
        o->d = n[0] * o->p[0][0] + n[1] * o->p[0][1] + n[2] * o->p[0][2];
        o->shade = shadeFor(n);
        o->col = q->col;
    }
    return k;
}
void voxDrawWorld(const VoxWQ* q, int n, const VoxCol* pal, const float light[3]) {
    if (!uvReady) return;
    float c[3];
    for (int k = 0; k < n; k++, q++) {
        if (eyeX * q->n[0] + eyeY * q->n[1] + eyeZ * q->n[2] < q->d) continue;   // turned away from the camera
        const VoxCol* col = &pal[q->col];
        float r = col->r * (1.0f / 255.0f), g = col->g * (1.0f / 255.0f), b = col->b * (1.0f / 255.0f);
        if (col->glow) { c[0] = r * 1.12f; c[1] = g * 1.12f; c[2] = b * 1.12f; }
        else { float s = q->shade; c[0] = r * light[0] * s; c[1] = g * light[1] * s; c[2] = b * light[2] * s; }
        float cc[4][3] = { { c[0], c[1], c[2] }, { c[0], c[1], c[2] }, { c[0], c[1], c[2] }, { c[0], c[1], c[2] } };
        meshQuadSeen(voxTex, q->p, wuv, cc);   // (deco3d box-tests each model)
    }
}
