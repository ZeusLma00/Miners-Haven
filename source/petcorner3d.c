// Willow's Pet Corner, a different one in every world. See petcorner3d.h.
#include "petcorner3d.h"
#include "c3parts.h"
#include "plaza3d.h"
#include "boards3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define PI_ ((float)M_PI)
#define AZ PC_ALLEY_Z

static unsigned hs(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(int a, int b, int c) { return (hs((unsigned)a * 73856093u ^ (unsigned)b * 19349663u ^ (unsigned)c * 83492791u) & 0xffff) / 65536.0f; }   // 0..1
static float cl(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

// ===================================================================
//  Inks: what a voxel is made of. A color (running lo -> hi up the model), maybe one of the
//  town's repeating textures under it, and how it takes the light
// ===================================================================
enum { K_LIT, K_GLOW, K_NIGHT };              // lit like the town / always lights itself / lights itself at night
typedef struct { float lo[3], hi[3], night[3], uvs; unsigned char tex, kind, rot, over; } Ink;
#define MAX_INK 256                           // as many as a voxel can name (one byte)
static Ink inks[MAX_INK];
static int nInk, W;                           // W: the world being built
// the textures' average colors, so an ink comes out the color it says
static const unsigned char AVG[5][3] = { { 128, 89, 51 }, { 84, 55, 33 }, { 166, 148, 123 }, { 156, 149, 141 }, { 76, 79, 99 } };   // plank, dark wood, wall, stone, roof
static const unsigned char AVG_W[3][5][3] = {                                                    // grass, path, rock: per world
    { { 84, 156, 66 }, { 136, 31, 40 }, { 227, 235, 243 }, { 72, 141, 102 }, { 223, 209, 240 } },
    { { 98, 90, 92 }, { 85, 39, 43 }, { 135, 156, 184 }, { 82, 69, 91 }, { 170, 150, 174 } },
    { { 87, 96, 135 }, { 80, 34, 43 }, { 132, 151, 181 }, { 72, 61, 90 }, { 123, 105, 180 } },
};
static const unsigned char* texAvg(int tex) {
    switch (tex) {
    case TEX_PLANK: return AVG[0];
    case TEX_DARKWOOD: return AVG[1];
    case TEX_WALL: return AVG[2];
    case TEX_STONE: return AVG[3];
    case TEX_ROOF: return AVG[4];
    case TEX_GRASS: return AVG_W[0][W];
    case TEX_PATH: return AVG_W[1][W];
    case TEX_ROCK: return AVG_W[2][W];
    default: return NULL;
    }
}
static void rgbOf(int c, const unsigned char* av, float out[3]) {
    for (int i = 0; i < 3; i++) {
        out[i] = (float)(c >> (16 - 8 * i) & 255) / (av ? av[i] : 255.0f);
        if (out[i] > 1.95f) out[i] = 1.95f;                       // (a vertex color goes up to 2)
    }
}
static int ink(int lo, int hi, int tex, float uvs, int rot, int kind, int night) {      // 0xRRGGBB
    if (nInk >= MAX_INK) {                                        // full: the ink most like it
        const unsigned char* av = texAvg(tex);
        float want[3], best = 1e9f;
        int at = 0;
        rgbOf(lo, av, want);
        for (int i = 1; i < MAX_INK; i++) {
            float d = (inks[i].tex != tex) * 100.0f + (inks[i].kind != kind) * 10.0f;
            for (int j = 0; j < 3; j++) d += fabsf(inks[i].lo[j] - want[j]);
            if (d < best) { best = d; at = i; }
        }
        return at;
    }
    Ink* k = &inks[nInk];
    const unsigned char* av = texAvg(tex);
    rgbOf(lo, av, k->lo); rgbOf(hi, av, k->hi); rgbOf(night, NULL, k->night);
    k->tex = (unsigned char)tex; k->uvs = uvs; k->rot = (unsigned char)rot; k->kind = (unsigned char)kind; k->over = 0;
    return nInk++;
}
static int c1(int c)                 { return ink(c, c, TEX_MISC, 0, 0, K_LIT, 0); }
static int c2(int lo, int hi)        { return ink(lo, hi, TEX_MISC, 0, 0, K_LIT, 0); }
static int ct(int c, int tex, float uvs) { return ink(c, c, tex, uvs, 0, K_LIT, 0); }
static int cr(int c, int tex, float uvs) { return ink(c, c, tex, uvs, 1, K_LIT, 0); }     // the texture turned 90 degrees
static int cg(int c)                 { return ink(c, c, TEX_MISC, 0, 0, K_GLOW, 0); }
static int cn(int day, int night)    { return ink(day, day, TEX_MISC, 0, 0, K_NIGHT, night); }

// An ink painted ONTO another one (spots, cracks, stars): the surface under it stays in one piece, and
// the marks are laid just over it. Far fewer quads than cutting the surface up round every mark
static int on(int mark, int base)    { if (nInk < MAX_INK) inks[mark].over = (unsigned char)base; return mark; }

// ===================================================================
//  Shapes on vox3d's scratch grid (x = toward the plaza, y = up, z = south)
// ===================================================================
static int gw, gh, gd;
static void grid(int w, int h, int d) {
    gw = w > VOX_MAX ? VOX_MAX : w; gh = h > VOX_MAX ? VOX_MAX : h; gd = d > VOX_MAX ? VOX_MAX : d;
    voxBegin(gw, gh, gd);
    nInk = 1;
}
static void ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)floorf(cy - ry); y <= (int)(cy + ry); y++) for (int z = (int)floorf(cz - rz); z <= (int)(cz + rz); z++) for (int x = (int)floorf(cx - rx); x <= (int)(cx + rx); x++) {
        float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
        if (dx * dx + dy * dy + dz * dz <= 1.0f) voxSet(x, y, z, c);
    }
}
static void cyl(float cx, float cz, float r, int y0, int y1, int c) {
    for (int z = (int)floorf(cz - r); z <= (int)(cz + r); z++) for (int x = (int)floorf(cx - r); x <= (int)(cx + r); x++) {
        float dx = x + 0.5f - cx, dz = z + 0.5f - cz;
        if (dx * dx + dz * dz <= r * r) for (int y = y0; y < y1; y++) voxSet(x, y, z, c);
    }
}
static void cylX(float cy, float cz, float r, int x0, int x1, int c) {                // lying along x
    for (int z = (int)floorf(cz - r); z <= (int)(cz + r); z++) for (int y = (int)floorf(cy - r); y <= (int)(cy + r); y++) {
        float dy = y + 0.5f - cy, dz = z + 0.5f - cz;
        if (dy * dy + dz * dz <= r * r) for (int x = x0; x < x1; x++) voxSet(x, y, z, c);
    }
}
static void cylZ(float cx, float cy, float r, int z0, int z1, int c) {                // lying along z
    for (int x = (int)floorf(cx - r); x <= (int)(cx + r); x++) for (int y = (int)floorf(cy - r); y <= (int)(cy + r); y++) {
        float dy = y + 0.5f - cy, dx = x + 0.5f - cx;
        if (dy * dy + dx * dx <= r * r) for (int z = z0; z < z1; z++) voxSet(x, y, z, c);
    }
}
static void rock(float cx, float cy, float cz, float rx, float ry, float rz, int c, int seed) {      // an ellipsoid with knocks, in 2-voxel blocks
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float dx = ((x & ~1) + 1 - cx) / rx, dy = ((y & ~1) + 1 - cy) / ry, dz = ((z & ~1) + 1 - cz) / rz;
        if (dx * dx + dy * dy + dz * dz <= 1.0f - 0.24f * (hf(x / 6 + y / 6 * 7, z / 6, seed) > 0.55f)) voxSet(x, y, z, c);
    }
}
static void line(float x0, float y0, float z0, float x1, float y1, float z1, float r, int c) {
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
    int n = (int)(sqrtf(dx * dx + dy * dy + dz * dz) * 2) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n, x = x0 + dx * t, y = y0 + dy * t, z = z0 + dz * t;
        if (r < 0.75f) voxSet((int)floorf(x), (int)floorf(y), (int)floorf(z), c); else ell(x, y, z, r, r, r, c);
    }
}
static void caps(int from, int to) {                                 // open tops of `from` become `to`
    for (int y = gh - 1; y >= 0; y--) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++)
        if (voxGet(x, y, z) == from && !voxGet(x, y + 1, z)) voxSet(x, y, z, to);
}
static void lay(int to, int pct, int seed) {                         // a layer on every open top (snow, moss)
    for (int y = gh - 2; y >= 0; y--) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        int v = voxGet(x, y, z);
        if (v && v != to && !voxGet(x, y + 1, z) && hf(x / 2 + y * 5, z / 2, seed) * 100 < pct) voxSet(x, y + 1, z, to);
    }
}
static bool openAt(int x, int y, int z) { return !voxGet(x + 1, y, z) || !voxGet(x - 1, y, z) || !voxGet(x, y + 1, z) || !voxGet(x, y, z + 1) || !voxGet(x, y, z - 1); }
static void art(const char* const* rows, int n, int x, int yTop, int zR, int c) {      // a picture on a face toward +x ('#')
    for (int j = 0; j < n; j++) for (int i = 0; rows[j][i]; i++) if (rows[j][i] == '#') voxSet(x, yTop - j, zR - i, c);
}
static const char* const PAW[8] = { "..#..#..", ".##..##.", ".##..##.", "#......#", "#.####.#", ".######.", ".######.", "..#..#.." };
#define PAW_ART(x, yTop, zR, c) art(PAW, 8, x, yTop, zR, c)

// ===================================================================
//  Meshing: a grid becomes a list of quads, ready to be baked (or drawn: the parts that move)
// ===================================================================
typedef struct {
    float p[4][3], uv[4][2];
    unsigned char rgb[4][3], night[3];         // 127 = 1.0
    signed char n[3];
    unsigned char tex, kind, lod;
} PQ;
static PQ*  pq;
static int  nPq, capPq;
static int  curLod;                             // MESH_ST_*: small things aren't drawn from across town
static int  builtWorld = -1;
static int  shortWorld = -1;                    // there wasn't enough memory for this world's corner (petCorner3dRetry)
static unsigned builds;
static bool lost;                               // a list couldn't grow: faces are missing
#define TMPQ 3000
static VoxQuad* tmp;

static float nook(const VoxQuad* q, const float c[3]) {              // darker where voxels crowd the corner
    int a = q->dir >> 1, u = (a + 1) % 3, v = (a + 2) % 3, n = 0, at[3];
    at[a] = (int)c[a] - (q->dir & 1 ? 1 : 0);
    for (int i = -1; i <= 0; i++) for (int j = -1; j <= 0; j++) { at[u] = (int)c[u] + i; at[v] = (int)c[v] + j; n += voxGet(at[0], at[1], at[2]) != 0; }
    static const float K[5] = { 1.0f, 0.86f, 0.74f, 0.64f, 0.6f };
    return K[n];
}
static PQ* newQ(void) {
    if (nPq >= capPq) {
        int cap = capPq ? capPq + 1024 : 3072;
        PQ* np = (PQ*)realloc(pq, sizeof(PQ) * cap);
        if (!np) { lost = true; return NULL; }
        pq = np; capPq = cap;
    }
    return &pq[nPq++];
}
static unsigned char u7(float v) { return (unsigned char)cl(v * 127.0f + 0.5f, 0, 255); }
static VoxXf at(float x, float y, float z) { VoxXf t; voxXfIdent(&t); voxXfTrans(&t, x, y, z); return t; }
static VoxXf atYaw(float x, float y, float z, float dir) { VoxXf t = at(x, y, z); voxXfRotY(&t, -dir); return t; }   // the grid's +x turned toward dir (0 = +x, PI/2 = +z)
static VoxXf lean(float x, float y, float z, float dir, float tilt, float spin) { VoxXf t = atYaw(x, y, z, dir); voxXfRotZ(&t, -tilt); voxXfRotY(&t, spin); return t; }

static void emit(const VoxQuad* q, const VoxXf* t, float vs, const float wuv[2], bool mark, int seed) {
    const Ink* k = &inks[q->col < nInk ? q->col : 0];
    int a = q->dir >> 1;
    float n[3], c[4][3], w[4][3], top = -1e9f, far = -1e9f;
    for (int e = 0; e < 3; e++) n[e] = t->m[a + e * 3] * (q->dir & 1 ? -1.0f : 1.0f) / vs;
    voxCorners(q, c);
    for (int j = 0; j < 4; j++) {
        voxXfApply(t, c[j], w[j]);
        if (mark) for (int e = 0; e < 3; e++) w[j][e] += n[e] * 0.008f;
        if (w[j][1] > top) top = w[j][1];
        if (w[j][0] > far) far = w[j][0];
    }
    // undersides near the ground, and backs along the west edge of town: nobody can see those
    if (curLod >= 0 && ((n[1] < -0.9f && top < 0.8f) || (n[0] < -0.6f && far < -23.0f))) return;
    PQ* o = newQ();
    if (!o) return;
    memcpy(o->p, w, sizeof w);
    float sh = 0.70f + 0.30f * n[1] + 0.07f * n[0] - 0.03f * n[2];          // (vox3d.c's shading)
    if (sh < 0.4f) sh = 0.4f;
    if (k->kind == K_GLOW) sh = 1;
    sh *= 1.0f - 0.06f * hf(seed, q->dir, 71);
    for (int j = 0; j < 4; j++) {
        float f = cl(c[j][1] / gh, 0, 1), l = k->kind == K_GLOW ? 1.0f : sh * nook(q, c[j]);
        for (int e = 0; e < 3; e++) o->rgb[j][e] = u7((k->lo[e] + (k->hi[e] - k->lo[e]) * f) * l);
        if (k->uvs > 0) {
            float u = (a == 0 ? c[j][2] : c[j][0]) * vs * k->uvs, v = (a == 1 ? c[j][2] : c[j][1]) * vs * k->uvs;
            o->uv[j][0] = k->rot ? v : u; o->uv[j][1] = k->rot ? u : v;
        } else { o->uv[j][0] = wuv[0]; o->uv[j][1] = wuv[1]; }
    }
    for (int e = 0; e < 3; e++) { o->night[e] = u7(k->night[e]); o->n[e] = (signed char)(n[e] * 127); }
    o->tex = k->tex; o->kind = k->kind; o->lod = (unsigned char)(curLod < 0 ? 0 : curLod);
}
// The mesher: like voxMesh, but a face may run on behind whatever touches it (a rail behind its pickets, a
// post behind its ivy), and marks don't cut what they're painted on. That takes a third to half off the quads
#define PADDED (VOX_MAX + 2)
static unsigned char* pad;                      // the grid with an empty border, for quick lookups
static bool marked[VOX_MAX];                    // the slices that have a mark showing (filled in by the pass without marks)
#define HID 255
static int runMesh(int a, int sg, bool marks, unsigned char* mask, VoxQuad* out, int cap) {
    const int dims[3] = { gw, gh, gd }, st[3] = { 1, (gw + 2) * (gd + 2), gw + 2 };
    const int u = (a + 1) % 3, v = (a + 2) % 3, nu = dims[u], nv = dims[v];
    int n = 0;
    for (int x = 0; x < dims[a]; x++) {
        const unsigned char* g0 = pad + st[0] + st[1] + st[2] + x * st[a];
        const int nb = sg ? -st[a] : st[a];
        bool any = false;
        if (marks && !marked[x]) continue;
        if (!marks) marked[x] = false;
        bool row[VOX_MAX];                                           // the rows with a face in them
        for (int j = 0; j < nv; j++) {
            const unsigned char* g = g0 + j * st[v];
            unsigned char* mk = mask + j * nu;
            int seen = 0;
            for (int i = 0; i < nu; i++, g += st[u]) {
                int c = *g;
                if (c) {
                    int over = inks[c].over;
                    if (g[nb]) c = HID;
                    else { if (marks) c = over ? c : 0; else if (over) { c = over; marked[x] = true; } seen |= c; }
                }
                mk[i] = (unsigned char)c;
            }
            row[j] = seen != 0; any |= row[j];
        }
        if (!any) continue;
        for (int j = 0; j < nv; j++) for (int i = 0; row[j] && i < nu; i++) {
            int c = mask[j * nu + i];
            if (!c || c == HID) continue;
            #define OK(I, J) (mask[(J) * nu + (I)] == c || mask[(J) * nu + (I)] == HID)
            int bw = 1, bh = 1, best = 0;
            for (int way = 0; way < 2; way++) {                        // wide first, or tall first: whichever covers more
                int w = 1, h = 1, lw = 1, lh = 1;
                if (!way) while (i + w < nu && OK(i + w, j)) { if (mask[j * nu + i + w] == c) lw = w + 1; w++; }
                else      while (j + h < nv && OK(i, j + h)) { if (mask[(j + h) * nu + i] == c) lh = h + 1; h++; }
                w = lw; h = lh;
                for (;;) {
                    bool ok = true, some = false;
                    if (!way) { if (j + h >= nv) break; for (int k = 0; k < w && ok; k++) { ok = OK(i + k, j + h); some |= mask[(j + h) * nu + i + k] == c; } }
                    else      { if (i + w >= nu) break; for (int k = 0; k < h && ok; k++) { ok = OK(i + w, j + k); some |= mask[(j + k) * nu + i + w] == c; } }
                    if (!ok) break;
                    if (!way) { h++; if (some) lh = h; } else { w++; if (some) lw = w; }
                }
                int got = 0;
                for (int q = 0; q < lh; q++) for (int k = 0; k < lw; k++) got += mask[(j + q) * nu + i + k] == c;
                if (got > best) { best = got; bw = lw; bh = lh; }
            }
            #undef OK
            for (int q = 0; q < bh; q++) for (int k = 0; k < bw; k++) if (mask[(j + q) * nu + i + k] != HID) mask[(j + q) * nu + i + k] = 0;
            if (n >= cap) return n;
            VoxQuad* o = &out[n++];
            o->p[a] = x + (sg ? 0 : 1); o->p[u] = i; o->p[v] = j;
            o->w = bw; o->h = bh; o->col = (unsigned char)c; o->dir = (unsigned char)(a * 2 + sg);
        }
    }
    return n;
}
// The grid as a model: voxel (ox, oy, oz) at xf's origin, vs units a voxel
static void put(VoxXf xf, float vs, float ox, float oy, float oz) {
    if (!tmp) return;
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    const float wuv[2] = { (u0 + u1) * 0.5f, (v0 + v1) * 0.5f };
    VoxXf t = xf;
    voxXfScale(&t, vs); voxXfTrans(&t, -ox, -oy, -oz);
    bool marks = false;
    for (int i = 1; i < nInk; i++) marks |= inks[i].over != 0;
    memset(pad, 0, (size_t)((gw + 2) * (gh + 2) * (gd + 2)));
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) memcpy(&pad[((y + 1) * (gd + 2) + z + 1) * (gw + 2) + 1], voxRow(y, z), (size_t)gw);
    unsigned char* mask = pad + PADDED * PADDED * PADDED;
    for (int dir = 0; dir < 6; dir++) for (int k = 0; k <= (marks ? 1 : 0); k++) {
        int n = runMesh(dir >> 1, dir & 1, k == 1, mask, tmp, TMPQ);
        for (int i = 0; i < n; i++) emit(&tmp[i], &t, vs, wuv, k == 1, i);
    }
}
// ---- parts that move: their own quads, drawn every frame ----
enum { D_GATE, D_A, D_B, D_C, D_D, NUM_D };
static struct { int q0, n; float r; } dyn[NUM_D];            // r: how far it reaches from its middle
static void dynBegin(int d) { curLod = -1; dyn[d].q0 = nPq; }
static void dynEnd(int d) {
    dyn[d].n = nPq - dyn[d].q0; curLod = MESH_ST_ALL;
    float r2 = 0;
    for (int i = dyn[d].q0; i < nPq; i++) for (int j = 0; j < 4; j++) {
        const float* p = pq[i].p[j];
        r2 = fmaxf(r2, p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
    }
    dyn[d].r = sqrtf(r2);
}
static const float* EYE;
static bool NIGHT;
static void drawDyn(int d, VoxXf xf) {
    const float r = dyn[d].r, *M = xf.m, *T = xf.t;
    int view = meshBoxView(T[0] - r, T[1] - r, T[2] - r, T[0] + r, T[1] + r, T[2] + r);
    if (!view) return;
    float l[3], tint[2][3], e[3], s2 = M[0] * M[0] + M[3] * M[3] + M[6] * M[6];
    c3pLight(T[0], T[1], T[2], 1.0f, l);
    for (int i = 0; i < 3; i++) {
        tint[0][i] = l[i] / 127.0f; tint[1][i] = 1.0f / 127.0f;
        e[i] = M[i] * (EYE[0] - T[0]) + M[i + 3] * (EYE[1] - T[1]) + M[i + 6] * (EYE[2] - T[2]);      // the camera as the part sees it
    }
    for (int i = dyn[d].q0; i < dyn[d].q0 + dyn[d].n; i++) {
        const PQ* q = &pq[i];
        const float* o = q->p[0];
        if ((e[0] - s2 * o[0]) * q->n[0] + (e[1] - s2 * o[1]) * q->n[1] + (e[2] - s2 * o[2]) * q->n[2] <= 0) continue;   // turned away
        float p[4][3], c[4][3];
        const float* k = tint[q->kind == K_GLOW || (q->kind == K_NIGHT && NIGHT)];
        for (int j = 0; j < 4; j++) {
            voxXfApply(&xf, q->p[j], p[j]);
            for (int g = 0; g < 3; g++) c[j][g] = (q->kind == K_NIGHT && NIGHT ? q->night[g] : q->rgb[j][g]) * k[g];
        }
        if (view == 1) meshQuadSeen(q->tex, p, q->uv, c); else meshQuadC(q->tex, p, q->uv, c);
    }
}

// ===================================================================
//  Things every corner has, dressed for its world
// ===================================================================
#define FV 0.05f                                // a fence voxel
static void bloom(int x, int y, int z, int c, int mid) {              // a little flower facing up
    voxSet(x - 1, y, z, c); voxSet(x + 1, y, z, c); voxSet(x, y, z - 1, c); voxSet(x, y, z + 1, c); voxSet(x, y, z, mid);
}
static void tinyCap(float x, float z, int y0, int h, float r, int stem, int cap) {      // a small mushroom
    cyl(x, z, r > 2.4f ? 1.1f : 0.6f, y0, y0 + h, stem);
    cyl(x, z, r, y0 + h, y0 + h + 1, cap); cyl(x, z, r - 0.7f, y0 + h + 1, y0 + h + 2, cap);
    if (r > 2.4f) cyl(x, z, r - 1.6f, y0 + h + 2, y0 + h + 3, cap);
}
// One stretch of fence, L voxels long, its post at the start (grid: along x, z = 3 is the middle)
static void fenceGrid(int L, int i, bool gate) {
    grid(L + 4, 27, 8);
    switch (W) {
    case 0: {
        int post = cr(0x8a5a32, TEX_PLANK, 1.6f), rail = ct(0xb07a44, TEX_PLANK, 1.0f), cap = c1(0xf0e6d0), leaf = c1(0x4c8c38), leaf2 = c1(0x6cb24a);
        if (!gate) { voxBox(0, 0, 1, 4, 19, 5, post); voxBox(0, 19, 1, 4, 20, 5, cap); voxBox(1, 20, 2, 3, 21, 4, cap); }
        int x0 = gate ? 0 : 4, x1 = L;
        voxBox(x0, 6, 2, x1, 9, 4, rail); voxBox(x0, 13, 2, x1, 16, 4, rail);
        for (int x = x0 + 1; x + 2 < x1; x += 6) {       // round-topped pickets
            voxBox(x, 3, 5, x + 4, 17, 6, cap); voxBox(x + 1, 17, 5, x + 3, 18, 6, cap);
        }
        if (!gate) {
            static const int FL[4] = { 0xff8aa8, 0xffd84e, 0xffffff, 0x9c8cff };
            int f = c1(FL[i & 3]), mid = on(c1(0xffc030), f);
            for (int k = 0; k < 3; k++) { int x = (int)(hf(i, k, 5) * L), y = (int)(hf(i, k, 6) * 5); voxBox(x, 0, 6, x + 2, y + 1, 7, k & 1 ? leaf : leaf2); }
            for (int k = 0; k < 2; k++) { int x = 5 + k * 9 + (int)(hf(i, k, 7) * 5), y = 4 + (int)(hf(i, k, 8) * 3); voxBox(x, 0, 6, x + 1, y, 7, leaf); voxBox(x - 1, y - 1, 6, x + 2, y + 2, 7, f); voxSet(x, y, 6, mid); }
        }
        break;
    }
    case 1: {
        int iron = c2(0x2c2830, 0x5a5460), lt = c1(0x7c7484), hot = cg(0xff7a24), hot2 = cg(0xffc860), base = ct(0x4c3034, TEX_ROCK, 0.8f);
        if (!gate) {
            voxBox(0, 0, 1, 5, 3, 6, base); voxBox(1, 3, 2, 4, 5, 5, iron);
            voxBox(1, 5, 2, 3, 19, 4, iron); voxBox(0, 18, 1, 4, 19, 5, lt); voxBox(1, 19, 2, 3, 22, 4, hot); voxBox(1, 22, 2, 2, 24, 3, hot2);
        }
        if (gate) { voxBox(0, 3, 2, L, 5, 4, iron); voxBox(0, 14, 2, L, 16, 4, iron); }
        for (int x = gate ? 1 : 7; x + 1 < L; x += 5) {              // spears between two bars
            voxBox(x, gate ? 1 : 0, 3, x + 1, 17, 4, iron); voxBox(x - 1, 17, 3, x + 2, 18, 4, lt); voxSet(x, 18, 3, lt); voxSet(x, 19, 3, lt);
        }
        if (!gate) {
            voxBox(3, 4, 3, L, 5, 4, iron);
            for (int x = 3; x < L; x += 3) { float t = (x - 2.0f) / (L - 3); int y = 14 - (int)(4.6f * sinf(t * PI_)); voxBox(x, y, 2, x + (x % 2 ? 3 : 2), y + (x % 2 ? 1 : 2), 3, lt); }     // a chain
        }
        break;
    }
    case 2: {
        int log = cr(0x7a5a44, TEX_PLANK, 1.4f), bark = ct(0x8c6a50, TEX_DARKWOOD, 1.2f), snow = c1(0xf4f9ff), ice = cn(0xbfe6fb, 0x7cc4ee), wire = c1(0x3a4458);
        if (!gate) { voxBox(0, 0, 1, 4, 15, 5, log); voxBox(0, 15, 0, 5, 17, 6, snow); voxBox(1, 17, 1, 4, 18, 5, snow); }
        int x0 = gate ? 0 : 4;
        voxBox(x0, 4, 2, L, 7, 4, bark); voxBox(x0, 10, 2, L, 13, 4, bark);
        voxBox(x0, 13, 2, L, 14, 4, snow); voxBox(x0 + 2, 14, 2, L - 3, 15, 4, snow);
        for (int k = 0; k < 4; k++) { int x = x0 + 1 + (int)(hf(i, k, 9) * (L - x0 - 2)), l = 1 + (int)(hf(i, k, 10) * 3); voxBox(x, 10 - l, 3, x + 1, 10, 4, ice); }
        if (gate) voxBox(L / 2 - 1, 2, 4, L / 2 + 1, 15, 5, log);
        else {
            static const int BD[4] = { 0xd84848, 0xe8b838, 0x48a858, 0x4880d8 }, BN[4] = { 0xff6450, 0xffd860, 0x70ff90, 0x70b8ff };
            for (int x = 4; x < L; x++) { float t = (x - 4.0f) / (L - 4); voxSet(x, 13 - (int)(3.2f * sinf(t * PI_)), 5, wire); }
            for (int k = 0; k < 3; k++) { int x = 7 + k * 5, b = (i + k) & 3; float t = (x - 4.0f) / (L - 4); int y = 13 - (int)(3.2f * sinf(t * PI_)); voxBox(x, y - 2, 5, x + 2, y, 6, cn(BD[b], BN[b])); }   // a string of lights
            voxBox(0, 0, 0, 7, 1, 7, snow); voxBox(9, 0, 1, 16, 1, 6, snow);
        }
        break;
    }
    case 3: {
        int root = c2(0x5a4030, 0x8c6a48), root2 = c2(0x4a3428, 0x74563c), moss = c1(0x5c9a48), stem = c1(0xe6dabc);
        static const int CD[3] = { 0x3cb0a0, 0xb458b4, 0xd86a50 }, CN[3] = { 0x78ffe0, 0xff90f4, 0xffa078 };
        int cap = cn(CD[i % 3], CN[i % 3]);
        if (!gate) { voxBox(1, 0, 2, 4, 9, 5, root); voxBox(1, 9, 1, 4, 19, 4, root); voxBox(0, 0, 1, 5, 2, 6, root); voxBox(1, 19, 1, 4, 20, 4, moss); voxBox(0, 13, 2, 1, 17, 3, moss); }
        float p = i * 1.7f;
        for (int x = gate ? 0 : 3; x < L; x += 3) {                   // two roots wound round each other
            int a = 9 + (int)roundf(3.4f * sinf(x * 0.33f + p)), b = 10 - (int)roundf(3.6f * sinf(x * 0.33f + p + 0.6f));
            voxBox(x, a, 2, x + 3, a + 2, 4, root); voxBox(x, b, 3, x + 3, b + 2, 5, root2);
        }
        if (gate) { for (int x = 3; x < L; x += 5) voxBox(x, 2, 2, x + 2, 16, 4, root); tinyCap(L / 2.0f, 5, 12, 1, 2.0f, stem, cap); }
        else {
            for (int x = 9; x < L; x += 7) { int h = 12 + (int)(4 * hf(i, x, 3)); voxBox(x, 0, 2, x + 2, h, 4, root); voxBox(x, h, 2, x + 2, h + 1, 4, moss); }
            tinyCap(6 + hf(i, 1, 4) * 8, 5, 0, 2 + (int)(hf(i, 2, 4) * 3), 1.9f, stem, cap);
            for (int k = 0; k < 2; k++) { int x = (int)(hf(i, k, 12) * (L - 3)); voxBox(x, 0, 4, x + 3, 1 + (k & 1), 6, moss); }
        }
        break;
    }
    default: {
        int mar = c2(0xb8acd8, 0xf2ecff), lo = c1(0x8478b8), gold = c2(0xc08a38, 0xf4c868), star = cn(0xffe9a0, 0xfff0b8), gem = cn(0x9c7cf0, 0xc8a8ff);
        int x0 = gate ? 0 : 5;
        voxBox(x0, 1, 1, L, 3, 6, mar); voxBox(x0, 14, 1, L, 16, 6, mar); voxBox(x0, 16, 2, L, 17, 5, gold);
        for (int x = x0 + 1; x + 2 < L; x += 5) {                    // turned balusters
            voxBox(x + 1, 3, 3, x + 2, 14, 4, lo); voxBox(x, 5, 2, x + 3, 9, 5, mar); voxBox(x, 12, 2, x + 3, 14, 5, mar);
        }
        if (!gate) {
            voxBox(0, 0, 0, 6, 2, 7, lo); voxBox(0, 2, 0, 5, 18, 6, mar); voxBox(0, 18, 0, 6, 19, 7, gold);
            if (i & 1) { voxBox(1, 19, 1, 4, 22, 4, gem); voxBox(2, 22, 2, 3, 23, 3, gem); }
            else { voxBox(2, 19, 2, 3, 24, 3, star); voxBox(0, 21, 2, 5, 22, 3, star); voxBox(2, 21, 0, 3, 22, 5, star); }
            voxBox(5, 8, 2, 6, 12, 5, gem);
        } else { voxBox(L / 2 - 2, 6, 5, L / 2 + 2, 11, 6, gold); voxBox(L / 2 - 1, 7, 5, L / 2 + 1, 10, 7, gem); }
    }
    }
}
static void fences(bool houseWest) {
    const float X0 = PC_PEN_X0, X1 = PC_PEN_X1, Z0 = PC_PEN_Z0, Z1 = PC_PEN_Z1;
    int k = 0;
    curLod = MESH_ST_ALL;
    for (int i = 0; i < 5; i++) { fenceGrid(22, k++, false); put(atYaw(X1, 0, Z0 + i * PC_GATE_W, PI_ / 2), FV, 2, 0, 3); }      // east (the gate is the last stretch)
    for (int i = 0; i < 3; i++) { fenceGrid(21, k++, false); put(atYaw(X1 - i * (X1 - X0) / 3, 0, Z1, PI_), FV, 2, 0, 3); }        // south
    for (int i = 0; i < 3; i++) { fenceGrid(21, k++, false); put(atYaw(X0 + i * (X1 - X0) / 3, 0, Z0, 0), FV, 2, 0, 3); }          // north
    for (int i = houseWest ? 3 : 0; i < 6; i++) { fenceGrid(22, k++, false); put(atYaw(X0, 0, Z1 - (5 - i) * PC_GATE_W, -PI_ / 2), FV, 2, 0, 3); }
    fenceGrid(3, 2, false); put(atYaw(X1, 0, Z1 - PC_GATE_W, PI_ / 2), FV, 2, 0, 3);                                              // the latch post
    dynBegin(D_GATE);
    fenceGrid(19, 1, true); put(at(0, 0, 0), FV, 0, 0, 3);
    dynEnd(D_GATE);
}
// The pen's floor: patches of a few tones of ground, in 0.2-unit squares
static void floorPatch(float x0, float z0, int w, int d, int a, int b, int c, int tex, float uvs, int seed) {
    grid(w, 1, d);
    int k[3]; k[0] = ct(a, tex, uvs); k[1] = on(ct(b, tex, uvs), k[0]); k[2] = on(ct(c, tex, uvs), k[0]);
    for (int z = 0; z < d; z++) for (int x = 0; x < w; x++) {
        float n = 0.6f * hf(x / 4, z / 4, seed) + 0.4f * hf(x / 2, z / 2, seed + 1);
        voxSet(x, 0, z, k[n < 0.42f ? 0 : n < 0.68f ? 1 : 2]);
    }
    put(at(x0, 0.0f, z0), 0.2f, 0, 0.93f, 0);                          // (sticks out of the ground by 0.014)
}
static void round_(float cx, float cz, float r, int c, int seed) {     // a ragged disc on the grid's floor
    for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float dx = x + 0.5f - cx, dz = z + 0.5f - cz, a = atan2f(dz, dx);
        if (sqrtf(dx * dx + dz * dz) < r * (0.88f + 0.12f * sinf(a * 5 + seed))) voxSet(x, 0, z, c);
    }
}
// The counter Willow's things stand on, in front of her (front at x -17.95), and what she sits on
static void stall(void) {
    const float V = 0.05f;                                               // 16 x 16 x 32
    curLod = MESH_ST_ALL;
    grid(17, 18, 34);
    switch (W) {
    case 0: {
        int w = ct(0xa8703c, TEX_PLANK, 1.1f), top = ct(0xd8a868, TEX_PLANK, 0.8f), edge = c1(0x74482a), paw = on(c1(0xfff2d8), w), hang = c1(0xc83c3c), hang2 = c1(0xfaf0dc);
        voxBox(1, 0, 1, 14, 14, 33, w); voxBox(0, 14, 0, 16, 16, 34, top);
        for (int z = 1; z < 33; z += 31) voxBox(1, 0, z == 1 ? 1 : 30, 15, 14, z == 1 ? 4 : 33, edge);
        voxBox(14, 0, 1, 15, 2, 33, edge);
        PAW_ART(13, 10, 20, paw);
        for (int z = 0; z < 34; z += 2) voxBox(16, z % 4 ? 13 : 12, z, 17, 16, z + 2, z % 4 ? hang2 : hang);
        break;
    }
    case 1: {
        int w = ct(0x54383a, TEX_ROCK, 0.7f), top = c2(0x3a3440, 0x68606e), iron = c1(0x3a343e), hot = on(cg(0xff7220), w), riv = c1(0x988ea0);
        voxBox(1, 0, 1, 14, 14, 33, w); voxBox(0, 14, 0, 16, 16, 34, top);
        for (int z = 0; z < 3; z++) voxBox(14, 0, 1 + z * 15, 15, 14, 3 + z * 15, iron);
        voxBox(14, 12, 1, 15, 14, 33, iron); voxBox(14, 0, 1, 15, 1, 33, cg(0xff7220));
        PAW_ART(13, 10, 13, hot); voxBox(13, 3, 21, 14, 4, 30, hot); voxBox(13, 4, 24, 14, 7, 25, hot); voxBox(13, 7, 24, 14, 8, 28, hot); voxBox(13, 8, 27, 14, 11, 28, hot);
        for (int z = 2; z < 34; z += 4) voxSet(16, 14, z, riv);
        break;
    }
    case 2: {
        int log = c2(0x8a6448, 0xa87c58), end = c1(0xe0bc8c), ring = c1(0xb88c5c), top = ct(0xc8a078, TEX_PLANK, 0.8f), snow = c1(0xf6faff), fur = c1(0xe8e4dc), fur2 = c1(0xc4bcb4);
        for (int k = 0; k < 3; k++) { cylZ(11, 2.5f + k * 4.6f, 2.6f, 1, 33, log); cylZ(11, 2.5f + k * 4.6f, 1.6f, 0, 34, end); cylZ(11, 2.5f + k * 4.6f, 0.8f, 0, 34, ring); }
        voxBox(1, 0, 2, 11, 14, 32, log); voxBox(0, 14, 0, 16, 16, 34, top);
        voxBox(5, 16, 1, 17, 17, 14, fur); voxBox(16, 9, 2, 17, 16, 13, fur); voxBox(16, 7, 4, 17, 9, 11, fur); voxBox(16, 12, 5, 17, 14, 8, fur2); voxBox(16, 9, 8, 17, 11, 11, fur2);     // a hide over it
        voxBox(12, 16, 26, 17, 17, 34, snow); voxBox(16, 14, 27, 17, 16, 33, snow); voxBox(0, 16, 30, 8, 17, 34, snow);
        break;
    }
    case 3: {
        int bark = cr(0x6c4c34, TEX_PLANK, 1.3f), gro = c1(0x4c3426), cut = c1(0xd8b480), ring = c1(0xb48854), moss = c1(0x5ea04a), stem = c1(0xeadfc0), cap = cn(0x3cb8a4, 0x78ffe0);
        for (int s = 0; s < 2; s++) {                                       // two great stumps side by side
            float cz = s ? 25.5f : 8.5f, r = s ? 7.8f : 8.2f;
            cyl(8, cz, r + 0.6f, 0, 2, bark); cyl(8, cz, r, 0, 14, bark);
            for (int a = 0; a < 5; a++) { float t = a * 0.6f - 1.2f; int x = (int)(8 + cosf(t) * (r - 0.3f)), z = (int)(cz + sinf(t) * (r - 0.3f)); voxBox(x, 0, z, x + 1, 13, z + 1, gro); }
            cyl(8, cz, r, 14, 15, cut); cyl(8, cz, r - 2.2f, 14, 15, ring); cyl(8, cz, r - 3.4f, 14, 15, cut); cyl(8, cz, r - 5.6f, 14, 15, ring);
        }
        voxBox(0, 15, 2, 5, 16, 7, moss); voxBox(1, 15, 29, 6, 16, 33, moss); voxBox(10, 15, 14, 14, 16, 18, moss);
        voxBox(14, 7, 6, 18, 8, 10, cap); voxBox(14, 4, 25, 17, 5, 28, cap); tinyCap(14.5f, 17, 0, 4, 2.2f, stem, cap);
        break;
    }
    default: {
        int mar = c2(0xa498cc, 0xeee8ff), dk = c1(0x3a2f78), top = c1(0xf6f0ff), gold = c2(0xc08a38, 0xf4c868), paw = on(cn(0xffe08a, 0xfff0b0), dk);
        voxBox(2, 0, 2, 13, 14, 32, dk); voxBox(0, 14, 0, 16, 16, 34, top); voxBox(0, 13, 0, 15, 14, 34, gold); voxBox(1, 0, 1, 15, 2, 33, mar);
        for (int k = 0; k < 4; k++) { int z = 1 + (int)(k * 9.7f); voxBox(12, 2, z, 15, 12, z + 3, mar); voxBox(12, 12, z, 15, 13, z + 3, gold); }
        PAW_ART(12, 10, 20, paw);
        static const signed char ST[6][2] = { { 5, 10 }, { 7, 5 }, { 9, 8 }, { 24, 10 }, { 27, 6 }, { 29, 9 } };
        for (int i = 0; i < 6; i++) voxSet(12, ST[i][1], ST[i][0], paw);
    }
    }
    put(at(-18.72f, 0, AZ), V, 0, 0, 17);
    // her seat (its top at 0.57), with a cushion
    grid(16, 12, 16);
    {
        static const int SEAT[5] = { 0x9a6a3c, 0x4a4048, 0x7a5a44, 0x6c4c34, 0xa498cc }, CU[5] = { 0xd84c4c, 0xc89030, 0x3c78c8, 0x7a4cb0, 0x4a3ca0 }, TR[5] = { 0x6a4426, 0xff7a24, 0xf4f9ff, 0x5ea04a, 0xf0c060 };
        int s = W == 0 || W == 2 || W == 3 ? ct(SEAT[W], TEX_PLANK, 1.2f) : W == 1 ? ct(0x54383a, TEX_ROCK, 0.8f) : c1(SEAT[W]), t = W == 1 ? cg(TR[W]) : c1(TR[W]), c = c1(CU[W]);
        if (W == 3) { cyl(8, 8, 5.0f, 0, 7, c1(0xe6dabc)); cyl(8, 8, 7.9f, 7, 9, c1(0xb84848)); cyl(8, 8, 7.0f, 9, 10, c1(0xb84848)); voxBox(13, 8, 5, 16, 9, 8, c1(0xfff0dc)); voxBox(13, 8, 11, 15, 9, 13, c1(0xfff0dc)); }
        else { voxBox(1, 0, 1, 15, 10, 15, s); voxBox(0, 0, 0, 2, 10, 2, t); voxBox(14, 0, 0, 16, 10, 2, t); voxBox(0, 0, 14, 2, 10, 16, t); voxBox(14, 0, 14, 16, 10, 16, t); }
        voxBox(2, 10, 2, 14, 11, 14, c); voxBox(3, 11, 3, 13, 12, 13, c);
    }
    put(at(PC_WILLOW_X, 0, AZ), 0.0476f, 8, 0, 8);
}
// The things on the counter: a jar of treats, a bell, and something of this world's
static void counterThings(void) {
    const float V = 0.035f;
    static const int TREAT[5] = { 0xc88848, 0xff8030, 0x8cd0f0, 0x70e0a0, 0xffe070 }, LID[5] = { 0xb83c3c, 0x3a343e, 0x3c78c8, 0x7a4cb0, 0xe8b850 };
    curLod = MESH_ST_NEAR;
    grid(9, 13, 9);
    {
        int gl = c2(0xb8d4dc, 0xe8f6fa), tr = W == 0 || W == 2 ? c1(TREAT[W]) : cn(TREAT[W], TREAT[W]), lid = c1(LID[W]), nub = c1(0xf0d080);
        cyl(4.5f, 4.5f, 4.3f, 0, 9, gl); voxBox(1, 1, 1, 8, 6, 8, tr);
        for (int k = 0; k < 10; k++) { int y = 1 + k % 5, u = 2 + (int)(hf(k, 1, W + 40) * 5); if (k & 1) voxSet(8, y, u, tr); else voxSet(u, y, 8, tr); }
        cyl(4.5f, 4.5f, 4.4f, 9, 10, lid); cyl(4.5f, 4.5f, 3.2f, 10, 11, lid); voxBox(4, 11, 4, 5, 13, 5, nub);
    }
    put(at(-18.32f, 0.8f, AZ + 0.48f), V, 4.5f, 0, 4.5f);
    grid(8, 8, 8);
    { int g = c2(0xb88830, 0xffe080), b = c1(0x5a3c24); cyl(4, 4, 4.0f, 0, 1, b); cyl(4, 4, 3.3f, 1, 2, g); cyl(4, 4, 2.7f, 2, 5, g); cyl(4, 4, 1.6f, 5, 6, g); voxBox(3, 6, 3, 5, 8, 5, b); }
    put(at(-18.2f, 0.8f, AZ + 0.08f), V, 4, 0, 4);
    grid(16, 16, 16);
    switch (W) {
    case 0: {                                                             // a basket of apples
        int bk = c1(0xb88648), bk2 = c1(0x94683a), r = c1(0xd83c34), g = c1(0x88b83c), l = c1(0x4c8c38);
        cyl(8, 8, 6.4f, 0, 2, bk2); cyl(8, 8, 7.0f, 2, 4, bk); cyl(8, 8, 7.4f, 4, 6, bk2); cyl(8, 8, 6.0f, 5, 6, r);
        ell(5, 7, 5, 2.4f, 2.2f, 2.4f, r); ell(10.5f, 7, 6, 2.4f, 2.2f, 2.4f, g); ell(7.5f, 7, 11, 2.4f, 2.2f, 2.4f, r); ell(8, 9, 8, 2.2f, 2.0f, 2.2f, r); voxSet(8, 11, 8, l);
        break;
    }
    case 1: {                                                             // a dragon egg in a gold cup
        int g = c2(0xa87428, 0xffd060), e = c2(0x7a1c20, 0xd84830), s = cg(0xffb040);
        cyl(8, 8, 4.0f, 0, 1, g); cyl(8, 8, 1.6f, 1, 3, g); cyl(8, 8, 4.4f, 3, 5, g); ell(8, 9.4f, 8, 4.2f, 5.4f, 4.2f, e);
        for (int k = 0; k < 9; k++) { int y = 6 + k; for (int x = 15; x > 0; x--) if (voxGet(x, y, 5 + (int)(hf(k, 2, 9) * 6)) == e) { voxSet(x, y, 5 + (int)(hf(k, 2, 9) * 6), s); break; } }
        break;
    }
    case 2: {                                                             // a mug of cocoa and a fish on ice
        int m = c1(0xc83c3c), w = c1(0xfaf6f0), c = c1(0x6a4028), f = c2(0x4878a8, 0x88b8d8), ice = c1(0xd8f0ff);
        cyl(4.5f, 11.5f, 3.4f, 0, 7, m); cyl(4.5f, 11.5f, 3.4f, 3, 4, w); cyl(4.5f, 11.5f, 2.5f, 6, 7, c); voxBox(4, 7, 11, 6, 8, 13, w); voxBox(4, 1, 15, 5, 5, 16, m);
        voxBox(2, 0, 1, 16, 2, 7, ice); ell(8, 3.4f, 4, 5.0f, 1.8f, 1.8f, f); voxBox(13, 2, 2, 15, 5, 4, f); voxBox(13, 2, 5, 15, 5, 6, f); voxSet(4, 4, 5, w);
        break;
    }
    case 3: {                                                             // a potted glowcap
        int p = c2(0x8c4c38, 0xc07050), s = c1(0xe6dabc), k = cn(0xb458b4, 0xff90f4), d = c1(0x3a2a20), w = cn(0xffe8ff, 0xffffff);
        cyl(8, 8, 3.4f, 0, 4, p); cyl(8, 8, 4.2f, 4, 6, p); cyl(8, 8, 3.2f, 5, 6, d); cyl(8, 8, 1.2f, 6, 10, s);
        cyl(8, 8, 5.4f, 10, 12, k); cyl(8, 8, 4.4f, 12, 13, k); cyl(8, 8, 2.6f, 13, 14, k); voxBox(12, 11, 7, 14, 12, 9, w); voxBox(8, 11, 12, 10, 12, 14, w); voxBox(7, 13, 7, 9, 14, 9, w);
        break;
    }
    default: {                                                            // a brass telescope
        int g = c2(0xa87428, 0xffd878), d = c1(0x3a2f78);
        line(8, 7, 8, 4, 0, 4, 0.5f, g); line(8, 7, 8, 12, 0, 4, 0.5f, g); line(8, 7, 8, 8, 0, 13, 0.5f, g);
        line(3, 6, 8, 12, 12, 8, 1.6f, d); line(3, 6, 8, 5, 7, 8, 1.9f, g); line(11, 11, 8, 13, 12, 8, 2.0f, g);
    }
    }
    put(at(-18.35f, 0.8f, AZ - 0.42f), V, 8, 0, 8);
}
// The arch: two posts, the beam, and the roof over the sign (sign at y 2.18 .. 2.82)
#define ARCH_X (-19.8f)
#define ARCH_HZ 1.45f
#define SIGN_TOP 2.84f
#define SIGN_H   0.62f
static void archPost(float x, float z, int h, int k) {                 // h voxels of 0.063
    grid(12, h + 2, 12);
    switch (W) {
    case 0: {
        int w = cr(0x8a5a32, TEX_PLANK, 1.2f), b = ct(0x9a9086, TEX_STONE, 0.9f), l = c1(0x4c8c38), l2 = c1(0x6cb24a), f = c1(k & 1 ? 0xff8aa8 : 0xfff4f4), m = c1(0xffd040);
        voxBox(3, 0, 3, 9, 4, 9, b); voxBox(4, 4, 4, 8, h, 8, w);
        for (int y = 3; y < h - 6; y += 2) {                               // ivy winding up
            float a = y * 0.34f + k; int px = (int)(6 + cosf(a) * 2.9f), pz = (int)(6 + sinf(a) * 2.9f);
            voxBox(px, y, pz, px + 1, y + 2, pz + 1, y & 2 ? l : l2);
            if (y % 11 == 5) { px = (int)(6 + cosf(a) * 4.0f); pz = (int)(6 + sinf(a) * 4.0f); voxBox(px, y, pz, px + 2, y + 2, pz + 2, f); voxSet(px + 1, y + 2, pz + 1, m); }
        }
        break;
    }
    case 1: {
        int r = ct(0x4c3034, TEX_ROCK, 0.8f), i = c2(0x2c2830, 0x68606e), hot = on(cg(0xff7a24), i), g = c1(0xc89038);
        voxBox(2, 0, 2, 10, 7, 10, r); voxBox(3, 7, 3, 9, 10, 9, r); voxBox(4, 10, 4, 8, h, 8, i);
        voxBox(3, 16, 3, 9, 18, 9, g); voxBox(3, h - 8, 3, 9, h - 6, 9, g);
        for (int y = 20; y < h - 10; y += 6) { voxBox(7, y, 5, 8, y + 3, 7, hot); voxBox(5, y + 2, k ? 4 : 7, 7, y + 5, k ? 5 : 8, hot); }    // runes
        break;
    }
    case 2: {
        int l = cr(0x8c6a50, TEX_PLANK, 1.2f), s = c1(0xf4f9ff), r = c1(0xc84040), r2 = c1(0xf4ece0);
        cyl(6, 6, 2.9f, 0, h, l); cyl(6, 6, 5.0f, 0, 2, s); cyl(6, 6, 4.0f, 2, 3, s);
        for (int y = 12; y < h - 8; y += 9) cyl(6, 6, 3.4f, y, y + 3, r);                 // ribbon, like a candy cane
        for (int y = 15; y < h - 8; y += 9) cyl(6, 6, 3.4f, y, y + 1, r2);
        break;
    }
    case 3: {
        int r = c2(0x4a3428, 0x8c6a48), r2 = c2(0x5a4030, 0xa07c54), m = c1(0x5c9a48), s = c1(0xe6dabc), c = cn(0x3cb8a4, 0x78ffe0);
        for (int y = 0; y < h; y++) {                                      // two roots twisted together
            float a = (y / 6) * 0.6f + k * 2, q = 1.5f + (y < 3 ? 1.6f : 0);
            cyl(6 + cosf(a) * q, 6 + sinf(a) * q, 1.9f, y, y + 1, r); cyl(6 - cosf(a) * q, 6 - sinf(a) * q, 1.7f, y, y + 1, r2);
        }
        voxBox(3, h / 2, 8, 6, h / 2 + 3, 9, m); voxBox(8, h - 9, 5, 9, h - 5, 7, m);
        for (int j = 0; j < 3; j++) { int y = 9 + j * 13; voxBox(8, y, 4 + j, 11, y + 1, 7 + j, c); voxBox(8, y + 1, 5 + j, 10, y + 2, 6 + j, c); }
        (void)s;
        break;
    }
    default: {
        int m = c2(0xb0a4d4, 0xf4eeff), g = c2(0xc08a38, 0xf4c868), d = c1(0x9c90c8), v = cn(0x8c74e8, 0xb8a0ff);
        voxBox(1, 0, 1, 11, 3, 11, m); voxBox(2, 3, 2, 10, 4, 10, g); cyl(6, 6, 3.3f, 4, h - 5, m);
        for (int a = 0; a < 6; a++) { float t = a * 1.047f; int px = (int)(6 + cosf(t) * 3.0f), pz = (int)(6 + sinf(t) * 3.0f); voxBox(px, 5, pz, px + 1, h - 6, pz + 1, d); }    // fluted
        voxBox(2, h - 5, 2, 10, h - 4, 10, g); voxBox(1, h - 4, 1, 11, h, 11, m); voxBox(11, h - 3, 5, 12, h - 1, 7, v);
    }
    }
    put(at(x, 0, z), 0.063f, 6, 0, 6);
}
static void arch(void) {
    curLod = MESH_ST_ALL;
    archPost(ARCH_X, AZ - ARCH_HZ, 46, 0);
    archPost(ARCH_X, AZ + ARCH_HZ, 46, 1);
    // the beam behind the sign (and its backing), 0.08 voxels: 40 long
    grid(6, 13, 42);
    static const int BEAM[5] = { 0x74482a, 0x3a343e, 0x7a5a44, 0x5a4030, 0xcfc4ee };
    int b = W == 1 || W == 4 ? c1(BEAM[W]) : ct(BEAM[W], TEX_DARKWOOD, 0.9f);
    voxBox(1, 10, 0, 4, 12, 42, b); voxBox(1, 2, 4, 2, 10, 38, b); voxBox(1, 1, 2, 3, 2, 40, b);
    if (W == 4) voxBox(0, 12, 0, 5, 13, 42, c1(0xf0c060));
    put(at(ARCH_X, 2.02f, AZ), 0.08f, 2, 0, 21);
    // the roof
    if (W == 3) {                                                          // a giant mushroom cap
        grid(18, 9, 32);
        int c = c2(0x6c2c8c, 0xc868cc), sp = on(cn(0xffe4ff, 0xffd8ff), c), gl = c1(0xd8c8a8), gl2 = on(c1(0xb8a488), gl);
        for (int y = 1; y < 9; y++) { float f = (y - 1) / 8.6f, r = sqrtf(1 - f * f); ell(9, y + 0.5f, 16, 8.9f * r, 0.6f, 15.9f * r, c); }
        ell(9, 0.5f, 16, 7.8f, 0.6f, 14.6f, gl);
        for (int z = 3; z < 30; z += 2) voxBox(3, 0, z, 15, 1, z + 1, voxGet(3, 0, z) ? gl2 : 0);
        for (int z = 0; z < 32; z++) for (int x = 0; x < 18; x++) { float dx = (x + 0.5f - 9) / 7.8f, dz = (z + 0.5f - 16) / 14.6f; if (dx * dx + dz * dz > 1) voxSet(x, 0, z, 0); else if (!voxGet(x, 0, z)) voxSet(x, 0, z, gl); }
        static const signed char SP[9][3] = { { 17, 3, 8 }, { 17, 3, 17 }, { 15, 5, 24 }, { 13, 7, 12 }, { 12, 7, 19 }, { 16, 2, 27 }, { 16, 2, 3 }, { 5, 7, 10 }, { 4, 6, 22 } };
        for (int i = 0; i < 9; i++) for (int y = 1; y < 9; y++) for (int x = 0; x < 18; x++) for (int z = 0; z < 32; z++) {
            int dx = x - SP[i][0], dy = y - SP[i][1], dz = z - SP[i][2];
            if (dx * dx + dy * dy * 2 + dz * dz < 3 + i % 3 && voxGet(x, y, z) == c && openAt(x, y, z)) voxSet(x, y, z, sp);
        }
        put(at(ARCH_X + 0.15f, 2.96f, AZ), 0.13f, 9, 0, 16);
        return;
    }
    // two slopes of cloth (or slate) off a ridge, with a scalloped edge
    static const int CA[5] = { 0xd44040, 0x7a1c22, 0x3c78c8, 0, 0x33286e }, CB[5] = { 0xfaf0dc, 0x541418, 0xf4f9ff, 0, 0x443888 };
    for (int side = 0; side < 2; side++) {
        const int L = side ? 9 : 14;
        grid(L + 1, 5, 42);
        int a = c1(CA[W]), c = c1(CB[W]), trim = W == 1 ? c1(0xc89038) : W == 4 ? c1(0xf0c060) : 0, star = on(cn(0xffe9a0, 0xfff0b8), c), snow = c1(0xf8fbff), ice = cn(0xbfe6fb, 0x8cd0f4);
        on(a, c);                                                       // stripes on the lighter cloth
        voxBox(0, 3, 0, L, 4, 42, c);
        for (int k = 0; k < 14; k++) {
            int z = k * 3, q = k & 1 ? a : c;
            if (k & 1) voxBox(0, 3, z, L, 4, z + 3, a);
            voxBox(L, k & 1 ? 1 : 0, z, L + 1, 4, z + 3, q);
            if (trim) voxBox(L, k & 1 ? 1 : 0, z, L + 1, k & 1 ? 2 : 1, z + 3, trim);
        }
        if (W == 4) for (int i = 0; i < 8; i++) { int x = 2 + (int)(hf(i, 1, 60) * (L - 3)), z = 2 + i * 5; voxSet(x, 3, z, star); if (i & 1) { voxBox(x - 1, 3, z, x + 2, 4, z + 1, star); voxBox(x, 3, z - 1, x + 1, 4, z + 2, star); } }
        if (W == 2) {
            for (int z = 0; z < 42; z++) { int d = 5 + (int)(4 * hf(z / 6, 1, 61)); voxBox(0, 4, z, d < L ? d : L, 5, z + 1, snow); }
            for (int z = 1; z < 42; z += 4) { int l = 1 + (int)(hf(z, 2, 62) * 3); voxBox(L, 2 - (l > 2 ? 2 : l), z, L + 1, 2, z + 1, ice); }
        }
        VoxXf t = atYaw(ARCH_X - 0.02f, 3.40f, AZ, side ? PI_ : 0);
        voxXfRotZ(&t, -0.42f);
        put(t, 0.085f, 0, 3, 21);
    }
    grid(5, 15, 44);                                                       // the ridge, and what sits on it
    switch (W) {
    case 0: {
        int w = ct(0x74482a, TEX_DARKWOOD, 1), g = c1(0xf0c050), l = c1(0x58a040), f = c1(0xff8aa8), f2 = c1(0xfff4f4);
        voxBox(1, 0, 0, 4, 2, 44, w); voxBox(1, 2, 21, 4, 4, 23, g); voxBox(1, 4, 20, 4, 6, 24, g);
        for (int z = 1; z < 43; z += 3) { voxBox(1, 2, z, 4, 3, z + 2, l); if (z % 2) voxBox(2, 3, z, 3, 4, z + 1, z % 4 == 1 ? f : f2); }
        break;
    }
    case 1: {
        int i = c2(0x2c2830, 0x68606e), b = c2(0xb89c80, 0xf4e8d0), g = c1(0xc89038), e = cg(0xff8a30);
        voxBox(1, 0, 0, 4, 2, 44, i); voxBox(1, 2, 18, 4, 7, 26, b); voxBox(1, 7, 19, 4, 9, 25, b);                       // a horned skull
        voxBox(3, 4, 19, 5, 6, 21, e); voxBox(3, 4, 23, 5, 6, 25, e); voxBox(4, 1, 20, 5, 4, 24, b); voxSet(4, 2, 21, i); voxSet(4, 2, 23, i);
        for (int s = 0; s < 2; s++) for (int k = 0; k < 9; k++) { int z = s ? 26 + k : 17 - k, y = 6 + k * k / 11; voxBox(1, y, z, k > 5 ? 3 : 4, y + (k > 5 ? 1 : 2), z + 1, b); }
        voxBox(1, 2, 2, 4, 4, 4, g); voxBox(1, 2, 40, 4, 4, 42, g);
        break;
    }
    case 2: {
        int s = c1(0xf8fbff), w = ct(0x7a5a44, TEX_DARKWOOD, 1), y = cn(0xf0c850, 0xffe070);
        voxBox(1, 0, 0, 4, 2, 44, w); voxBox(0, 2, 0, 5, 3, 44, s); voxBox(1, 3, 4, 4, 4, 17, s); voxBox(1, 3, 27, 4, 4, 41, s);
        voxBox(2, 3, 21, 3, 10, 22, y); voxBox(2, 6, 18, 3, 7, 25, y); voxSet(2, 8, 20, y); voxSet(2, 8, 22, y); voxSet(2, 5, 20, y); voxSet(2, 5, 22, y); voxBox(2, 7, 20, 3, 8, 23, y); voxBox(2, 5, 20, 3, 6, 23, y);
        break;
    }
    default: {
        int g = c2(0xc08a38, 0xffd878), m = cn(0xfff2c0, 0xfff4c8), v = cn(0x9c7cf0, 0xc8a8ff);
        voxBox(1, 0, 0, 4, 2, 44, g);
        for (int y = 2; y < 15; y++) for (int z = 14; z < 30; z++) {                                                      // a crescent moon
            float dz = z + 0.5f - 22, dy = y + 0.5f - 8.5f, ez = dz - 2.4f, ey = dy - 1.8f;
            if (dz * dz + dy * dy < 40 && ez * ez + ey * ey > 24) voxBox(1, y, z, 4, y + 1, z + 1, m);
        }
        voxBox(2, 8, 24, 3, 11, 25, v); voxBox(2, 9, 23, 3, 10, 26, v);
        voxBox(1, 2, 1, 4, 5, 4, v); voxBox(1, 2, 40, 4, 5, 43, v);
    }
    }
    put(at(ARCH_X, 3.34f, AZ), 0.08f, 2.5f, 0, 22);
}
// A lamp of this world's own (a flame, a jar of light, a star), its light at y
static void lampModel(VoxXf t, float V) {                                // hangs from (0, 0, 0) down 14 voxels
    grid(10, 16, 10);
    static const int FR[5] = { 0x5a4632, 0x2c2830, 0x3c4a60, 0x5a4030, 0xf0c060 }, GD[5] = { 0xffe6a0, 0xffa040, 0xffe0a0, 0xa8f0c8, 0xd8ccff }, GN[5] = { 0xffd060, 0xff8c30, 0xffd070, 0x90ffc0, 0xf4e8ff };
    int f = c1(FR[W]), g = cn(GD[W], GN[W]), hi = cn(0xfff4d0, 0xffffff);
    voxBox(4, 12, 4, 6, 16, 6, f); voxBox(2, 10, 2, 8, 11, 8, f); voxBox(3, 11, 3, 7, 12, 7, f);
    voxBox(3, 3, 3, 7, 10, 7, g); voxBox(4, 4, 6, 6, 8, 8, hi); voxBox(6, 4, 4, 8, 8, 6, hi);
    for (int k = 0; k < 4; k++) voxBox(k & 1 ? 7 : 2, 3, k & 2 ? 7 : 2, k & 1 ? 8 : 3, 10, k & 2 ? 8 : 3, f);
    voxBox(2, 2, 2, 8, 3, 8, f); voxBox(4, 1, 4, 6, 2, 6, f);
    put(t, V, 5, 16, 5);
}
static void lampPost(float x, float z, float arm) {                      // stands at (x, z), the lamp hangs at z + arm
    curLod = MESH_ST_ALL;
    grid(8, 44, 20);
    static const int P[5] = { 0x7a5030, 0x3a343e, 0x7a5a44, 0x6a4c36, 0xd4c8f0 };
    int p = W == 1 || W == 4 ? c2(P[W], P[W]) : cr(P[W], TEX_PLANK, 1.4f), t = c1(W == 0 ? 0x9a9086 : W == 1 ? 0xc89038 : W == 2 ? 0xf4f9ff : W == 3 ? 0x5c9a48 : 0xf0c060);
    voxBox(1, 0, 1, 7, 2, 7, t); voxBox(2, 2, 2, 6, 42, 6, p); voxBox(2, 39, 6, 6, 42, 15, p); voxBox(3, 34, 6, 5, 37, 8, p); voxBox(3, 36, 8, 5, 39, 10, p);
    voxBox(1, 42, 1, 7, 43, 16, t);
    put(atYaw(x, 0, z, arm > 0 ? 0 : PI_), 0.05f, 4, 0, 4);
    lampModel(at(x, 1.95f, z + arm), 0.045f);
}
// The path down the alley and the signpost on the plaza
#define POST_X  (-9.6f)
#define POST_Z  10.6f
#define BOARD_V 0.05f                    // the signpost's board: 36 x 13 voxels, the writing fills all but the rim
#define BOARD_Y 1.635f                   // its middle
#define BOARD_Z (POST_Z + 0.19f)         // its back, against the post
static void pathAndSignpost(void) {
    curLod = MESH_ST_NEAR;
    static const int ST[5] = { 0xa89c90, 0x54303a, 0xe4eef8, 0x5a8c50, 0xe0d4f8 };
    for (int i = 0; i < 16; i++) {                                       // edging
        int s = i & 1;
        grid(8, 5, 5);
        int c = c1(ST[W]);
        { int l = 6 + (int)(hf(i, 1, 21) * 3), h = 2 + (int)(hf(i, 2, 21) * 2); voxBox(0, 0, 0, l, h, 5, c); voxBox(1, h, 1, l - 1, h + 1, 4, c); }
        if (W == 1 && i % 3 == 0) voxBox(3, 0, 0, 4, 4, 5, cg(0xff7a24));
        if (W == 3 && i % 3 == 0) tinyCap(4, 2.5f, 1, 2, 1.7f, c1(0xe6dabc), cn(0x3cb8a4, 0x78ffe0));
        if (W == 4 && i % 3 == 0) voxBox(3, 1, 2, 5, 5, 4, cn(0x9c7cf0, 0xc8a8ff));
        if (W == 0 && i % 3 == 0) { voxBox(4, 0, 2, 5, 4, 3, c1(0x4c8c38)); bloom(4, 4, 2, c1(i % 2 ? 0xffd84e : 0xffffff), c1(0xffa030)); }
        put(atYaw(-17.4f + (i / 2) * 1.08f + 0.2f * hf(i, 3, 21), 0, AZ + (s ? 0.78f : -0.78f), hf(i, 4, 21) * 0.8f - 0.4f), 0.045f, 4, 0, 2.5f);
    }
    curLod = MESH_ST_ALL;
    archPost(POST_X, POST_Z, W == 4 ? 36 : 33, 0);                         // (the marble capital sits above the board)
    // its board: a slab with a raised rim round the writing (petCorner3dBuildDynamic), screwed to the front of the post
    static const int WOOD[5] = { 0x8a5a32, 0x4a4450, 0x8c6a50, 0x6a4a34, 0x3c3478 }, RIM[5] = { 0x6a4224, 0x2c2830, 0x6e503a, 0x4a3428, 0xe8bc58 };
    grid(36, 13, 4);
    int metal = W == 1 || W == 4, b = metal ? c1(WOOD[W]) : ct(WOOD[W], TEX_PLANK, 1.2f), r = metal ? c1(RIM[W]) : ct(RIM[W], TEX_DARKWOOD, 0.9f);
    voxBox(0, 0, 1, 36, 13, 4, r);
    voxBox(1, 1, 1, 35, 12, 3, b); voxBox(1, 1, 3, 35, 12, 4, 0);          // the slab, set back in its rim
    voxBox(4, 1, 0, 6, 12, 1, r); voxBox(30, 1, 0, 32, 12, 1, r);          // two battens across the back
    put(at(POST_X, BOARD_Y, BOARD_Z), BOARD_V, 18, 6.5f, 1);
}

// ===================================================================
//  Haven: the Meadow Pen
// ===================================================================
static void bowl(float x, float z, int body, int food, int rim) {
    grid(12, 5, 12);
    int b = c1(body), f = c1(food), r = c1(rim);
    cyl(6, 6, 5.0f, 0, 2, b); cyl(6, 6, 5.8f, 2, 4, b); cyl(6, 6, 5.8f, 3, 4, r); cyl(6, 6, 4.6f, 3, 4, f); voxBox(4, 4, 5, 7, 5, 8, f); voxBox(11, 1, 5, 12, 2, 7, r);
    put(at(x, 0, z), 0.045f, 6, 0, 6);
}
static void barn(void) {
    const float V = 0.1f, X = -23.35f, Z = 10.35f;                         // its front, its middle
    grid(26, 42, 36);
    int w = cr(0xb27c48, TEX_PLANK, 0.8f), tr = c1(0xf4ead6), dk = c1(0x2c1c14), hay = c2(0xd0a040, 0xf8d878), hay2 = c1(0xb88830), st = ct(0x9a9086, TEX_STONE, 0.7f), in = cn(0x5a3820, 0xe8a048), red = cr(0xb43a34, TEX_PLANK, 0.8f);
    for (int y = 0; y < 40; y++) {
        float hw = y < 20 ? 16 : y < 29 ? 16 - (y - 20) * 0.62f : 10.4f - (y - 29) * 1.0f;
        voxBox(0, y, (int)(18 - hw + 0.5f), 24, y + 1, (int)(18 + hw + 0.5f), w);
    }
    voxBox(0, 0, 1, 25, 3, 35, st);
    // the doorway: straw inside, light at night
    for (int y = 0; y < 14; y++) { float hw = y < 9 ? 5 : sqrtf(25 - (y - 9) * (y - 9.0f)); for (int x = 14; x < 26; x++) voxBox(x, y, (int)(18 - hw), x + 1, y + 1, (int)(18 + hw + 0.5f), 0); }
    for (int y = 0; y < 16; y++) for (int z = 10; z < 26; z++) {           // its white frame
        float d = y < 9 ? fabsf(z + 0.5f - 18) : sqrtf((z + 0.5f - 18) * (z + 0.5f - 18) + (y + 0.5f - 9) * (y + 0.5f - 9));
        if (d > 5 && d < 6.8f) voxBox(24, y, z, 26, y + 1, z + 1, tr);
    }
    voxBox(14, 0, 13, 15, 14, 23, in); voxBox(15, 0, 13, 24, 1, 23, hay); voxBox(15, 1, 13, 18, 3, 23, hay); voxBox(18, 1, 20, 22, 2, 23, hay2);
    // the doors, thrown open against the wall
    for (int s = 0; s < 2; s++) {
        int z0 = s ? 25 : 3;
        voxBox(24, 1, z0, 25, 15, z0 + 8, red);
        voxBox(24, 1, z0, 26, 2, z0 + 8, tr); voxBox(24, 14, z0, 26, 15, z0 + 8, tr); voxBox(24, 1, z0, 26, 15, z0 + 1, tr); voxBox(24, 1, z0 + 7, 26, 15, z0 + 8, tr);
        for (int k = 0; k < 12; k++) { voxBox(24, 2 + k, z0 + 1 + k / 2, 26, 3 + k, z0 + 2 + k / 2, tr); voxBox(24, 2 + k, z0 + 6 - k / 2, 26, 3 + k, z0 + 7 - k / 2, tr); }
    }
    // the hayloft
    voxBox(20, 22, 14, 25, 30, 22, 0); voxBox(20, 22, 14, 21, 30, 22, dk);
    voxBox(24, 21, 13, 26, 22, 23, tr); voxBox(24, 30, 13, 26, 31, 23, tr); voxBox(24, 22, 13, 26, 30, 14, tr); voxBox(24, 22, 22, 26, 30, 23, tr);
    voxBox(21, 22, 14, 25, 25, 22, hay); voxBox(21, 25, 15, 24, 27, 20, hay); voxBox(25, 20, 16, 26, 23, 20, hay2); voxBox(25, 18, 17, 26, 20, 18, hay);
    cylX(35.5f, 18, 1.6f, 24, 26, c1(0xf0c050));                          // the gold boss on the gable
    voxBox(18, 5, 34, 20, 6, 36, tr);
    // a window in the south wall
    voxBox(10, 8, 33, 17, 15, 35, tr); voxBox(11, 9, 33, 16, 14, 35, 0); voxBox(11, 9, 33, 16, 14, 34, cn(0x6a98b0, 0xffd070)); voxBox(13, 9, 34, 14, 14, 35, tr); voxBox(11, 11, 34, 16, 12, 35, tr);
    put(at(X, 0, Z), V, 24, 0, 18);
    // the roof: four slopes of red shingles, white boards along the edges
    for (int s = 0; s < 2; s++) for (int u = 0; u < 2; u++) {
        int len = u ? 16 : 12;
        grid(29, 2, len);
        int r = cr(0xc8443c, TEX_ROOF, 0.55f), e = c1(0xf4ead6);
        voxBox(0, 0, 0, 29, 1, len, r); voxBox(28, 0, 0, 29, 2, len, e); if (!u) voxBox(0, 0, len - 1, 29, 1, len, e);
        VoxXf t = at(X - 2.4f, u ? 3.98f : 3.02f, Z + (s ? 1 : -1) * (u ? 0.0f : 1.05f));
        if (!s) voxXfRotY(&t, PI_);
        voxXfRotX(&t, u ? 0.76f : 1.02f);
        put(t, V, s ? 0 : 29, 0, 0);
        (void)e;
    }
    grid(30, 2, 3); voxBox(0, 0, 0, 30, 2, 3, c1(0x8c2c2a)); put(at(X - 2.45f, 3.95f, Z), V, 0, 0, 1.5f);
    // the weather vane (turns with the wind)
    dynBegin(D_A);
    grid(24, 20, 3);
    {
        int g = c2(0xa87428, 0xffd870), b = c1(0x4a4038), r = c1(0xd84040);
        voxBox(11, 0, 1, 12, 8, 2, b); voxBox(4, 5, 1, 20, 6, 2, b); voxBox(19, 4, 1, 21, 7, 2, g); voxBox(21, 5, 1, 22, 6, 2, g); voxBox(3, 4, 1, 5, 7, 2, g);
        voxBox(8, 9, 0, 15, 13, 3, g); voxBox(9, 8, 1, 14, 9, 2, g); voxBox(14, 12, 1, 17, 16, 2, g); voxBox(17, 13, 1, 19, 14, 2, c1(0xf09030)); voxBox(15, 16, 1, 17, 18, 2, r); voxBox(16, 12, 1, 17, 13, 2, r);
        voxBox(5, 12, 1, 8, 17, 2, g); voxBox(4, 14, 1, 5, 18, 2, g); voxBox(7, 15, 1, 9, 16, 2, g);
    }
    put(at(0, 0, 0), 0.04f, 11.5f, 0, 1.5f);
    dynEnd(D_A);
}
static void appleTree(float x, float z) {
    curLod = MESH_ST_ALL;
    grid(26, 30, 26);
    int bk = cr(0x7a5636, TEX_PLANK, 0.7f), l1 = c2(0x2c6c2c, 0x58a83c), l2 = c2(0x3c8434, 0x7cc850), a = c1(0xe03c34);
    cyl(13, 13, 2.6f, 0, 2, bk); cyl(13, 13, 1.7f, 0, 13, bk); line(13, 9, 13, 19, 14, 15, 1.0f, bk); line(13, 8, 13, 7, 13, 11, 1.0f, bk);
    ell(13, 20, 13, 8.5f, 7.0f, 8.5f, l1); ell(20, 16, 16, 5.0f, 4.0f, 5.0f, l1); ell(7, 16, 10, 5.0f, 4.0f, 5.0f, l1); ell(12, 25, 12, 5.4f, 4.4f, 5.4f, l2);
    for (int y = 10; y < 30; y++) for (int q = 0; q < 26; q++) for (int p = 0; p < 26; p++) if (voxGet(p, y, q) == l1 && !voxGet(p, y + 1, q)) voxSet(p, y, q, l2);
    for (int i = 0, k = 0; i < 300 && k < 13; i++) {                      // apples
        int px = 5 + (int)(hf(i, 1, 31) * 20), py = 12 + (int)(hf(i, 2, 31) * 12), pz = (int)(hf(i, 3, 31) * 26), v = voxGet(px, py, pz);
        if ((v == l1 || v == l2) && !voxGet(px + 1, py, pz)) { voxSet(px + 1, py, pz, a); k++; }
    }
    put(at(x, 0, z), 0.155f, 13, 0, 13);
    curLod = MESH_ST_NEAR;                                                  // the bat's box, hanging from a branch
    grid(10, 16, 10);
    { int w = ct(0xc08850, TEX_PLANK, 1.6f), r = c1(0x6c50a0), d = c1(0x20141c), rp = c1(0xd8c8a0); voxBox(1, 0, 1, 9, 9, 9, w); voxBox(8, 0, 4, 10, 5, 6, d); voxBox(0, 9, 0, 10, 10, 10, r); voxBox(1, 10, 1, 9, 11, 9, r); voxBox(3, 11, 3, 7, 12, 7, r); voxBox(5, 12, 5, 6, 16, 6, rp); voxBox(9, 6, 3, 10, 8, 4, r); voxBox(9, 6, 6, 10, 8, 7, r); voxBox(9, 7, 4, 10, 8, 6, r); }
    put(at(x + 1.25f, 2.05f, z - 0.2f), 0.05f, 5, 16, 5);
}
static void meadow(void) {
    curLod = MESH_ST_ALL;
    floorPatch(PC_PEN_X0, PC_PEN_Z0, 16, 33, 0x58a03c, 0x68b448, 0x7cc454, TEX_GRASS, 0.5f, 3);
    barn();
    appleTree(-24.95f, 15.9f);
    curLod = MESH_ST_NEAR;
    grid(34, 2, 30);                                                         // straw spilling out of the barn
    { int a = c1(0xe0b858), b = on(c1(0xf4d47c), a), c = on(c1(0xc49a40), a); round_(10, 15, 13, a, 2); for (int i = 0; i < 26; i++) { int x = (int)(hf(i, 1, 33) * 22), z = 3 + (int)(hf(i, 2, 33) * 24); if (voxGet(x, 0, z)) voxBox(x, 0, z, x + (i & 1 ? 4 : 1), 1, z + (i & 1 ? 1 : 4), i % 3 ? b : c); } }
    put(at(-23.4f, 0.01f, 10.35f), 0.06f, 0, 0, 15);
    // the pond: stones round it, lily pads, reeds
    grid(34, 14, 34);
    {
        int wa = c1(0x3a88c8), wa2 = on(c1(0x58a8e0), wa), s = c1(0xa8a098), s2 = c1(0x888078), pad = c1(0x48a040), pk = c1(0xffa0c8), yl = c1(0xffe060), rd = c1(0x5c9438), ct_ = c1(0x7a4c28);
        round_(17, 17, 14, wa, 1); round_(14, 15, 6, wa2, 3);
        for (int i = 0; i < 17; i++) { float a = i * 0.37f, r = 13.4f + 0.9f * sinf(a * 5 + 1); ell(17 + cosf(a) * r, 0.6f, 17 + sinf(a) * r, 2.0f + hf(i, 1, 34), 1.7f + hf(i, 2, 34) * 1.2f, 2.0f + hf(i, 3, 34), i % 3 ? s : s2); }
        cyl(20, 21, 2.8f, 1, 2, pad); voxBox(21, 1, 21, 24, 2, 22, wa); cyl(11, 22, 2.2f, 1, 2, pad); cyl(22, 12, 2.2f, 1, 2, pad); bloom(20, 2, 21, pk, yl); bloom(22, 2, 12, c1(0xffffff), yl);
        for (int i = 0; i < 6; i++) { int x = 5 + i * 2 % 7, z = 7 + i * 3 % 8, h = 7 + i % 3 * 2; voxBox(x, 0, z, x + 1, h, z + 1, rd); if (i & 1) voxBox(x, h, z, x + 1, h + 3, z + 1, ct_); }
    }
    put(at(-22.72f, 0.012f, 14.55f), 0.045f, 17, 0, 17);
    // molehills with a door for the mole
    for (int i = 0; i < 2; i++) {
        grid(18, 8, 18);
        int e = c2(0x5c3c24, 0x8c6240), d = c1(0x1c120c), g = c1(0x68b448);
        rock(9, 0, 9, 8.4f, 7.0f, 8.4f, e, 41 + i); cylX(1.6f, 9, 2.6f, 11, 18, d); voxBox(16, 0, 4, 18, 6, 14, 0); lay(g, 12, 42);
        put(atYaw(i ? -21.1f : -22.9f, 0, i ? 13.45f : 12.55f, i ? -0.6f : 0.4f), i ? 0.036f : 0.05f, 9, 0, 9);
    }
    // the golem's rock garden
    grid(18, 22, 18);
    { int a = ct(0x8c8e98, TEX_STONE, 1.4f), b = c2(0x74767e, 0xa4a6ae), m = c1(0x68b448); rock(9, 2, 9, 8, 5.4f, 7.4f, b, 45); rock(8, 9, 9, 5.8f, 4.0f, 5.2f, a, 46); rock(9, 14, 8, 3.8f, 3.4f, 3.8f, b, 47); lay(m, 26, 48); }
    put(at(-20.95f, 0, 9.75f), 0.045f, 9, 0, 9);
    // hay bales, a ball, the bowls
    for (int i = 0; i < 2; i++) {
        grid(12, 12, 18);
        int h = c2(0xd0a040, 0xf4d070), h2 = on(c1(0xb88830), h), r = on(c1(0xc84848), h);
        voxBox(0, 0, 0, 12, 12, 18, h); for (int k = 0; k < 14; k++) { int y = 1 + (int)(hf(k, 1, 35 + i) * 9), z = (int)(hf(k, 2, 35) * 14); voxBox(11, y, z, 12, y + 1, z + 4, h2); }
        voxBox(0, 0, 4, 12, 12, 5, r); voxBox(0, 0, 13, 12, 12, 14, r); 
        put(atYaw(i ? -22.3f : -22.95f, 0, i ? 9.68f : 9.6f, i ? 0.35f : -0.1f), 0.046f, 6, 0, 9);
    }
    grid(10, 10, 10); { int r = c1(0xe04848), w = c1(0xfaf4e8), b = c1(0x4888e0); ell(5, 5, 5, 4.6f, 4.6f, 4.6f, r); for (int z = 0; z < 10; z++) for (int y = 0; y < 10; y++) for (int x = 0; x < 10; x++) if (voxGet(x, y, z)) { if (y == 4 || y == 5) voxSet(x, y, z, w); else if (y > 5) voxSet(x, y, z, b); } }
    put(at(-21.3f, 0, 11.35f), 0.042f, 5, 0, 5);
    bowl(-20.95f, 12.35f, 0xc84040, 0x9a6038, 0xf4ead6);
    // baskets of flowers under the arch's roof, sacks and a crate by the stall
    for (int i = 0; i < 2; i++) {
        grid(14, 18, 14);
        int b = c1(0x94683a), l = c1(0x58a040), l2 = c1(0x3c7c30), rp = c1(0xd8c8a0); static const int FC[4] = { 0xff7898, 0xffd84e, 0xffffff, 0xb088ff };
        cyl(7, 7, 3.4f, 3, 5, b); cyl(7, 7, 4.4f, 5, 8, b); ell(7, 8.6f, 7, 6.0f, 2.6f, 6.0f, l);
        for (int k = 0; k < 9; k++) { float a = k * 0.698f; int x = (int)(7 + cosf(a) * 5.6f), z = (int)(7 + sinf(a) * 5.6f); voxBox(x, 4 + k % 3, z, x + 1, 8, z + 1, l2); if (k & 1) voxSet(x, 9, z, c1(FC[k / 2 % 4])); }
        for (int k = 0; k < 4; k++) bloom(5 + k % 2 * 4, 11, 5 + k / 2 * 4, c1(FC[k]), c1(0xffa030));
        line(7, 11, 7, 7, 17, 7, 0.5f, rp);
        put(at(ARCH_X + 0.62f, 3.02f, AZ + (i ? 1.52f : -1.52f)), 0.045f, 7, 18, 7);
    }
    grid(28, 18, 26);
    {
        int w = ct(0xb8844c, TEX_PLANK, 1.2f), e = c1(0x7a5030), s = c2(0xc8a878, 0xe8d0a0), s2 = c1(0x9c7c50), a = c1(0xe03c34), g = c1(0x90c040), pw = c1(0x7a5030);
        voxBox(0, 0, 0, 14, 10, 14, w); for (int k = 0; k < 4; k++) voxBox(k & 1 ? 12 : 0, 0, k & 2 ? 12 : 0, k & 1 ? 14 : 2, 11, k & 2 ? 14 : 2, e);
        for (int i = 0; i < 16; i++) ell(2.6f + i % 4 * 3, 10.4f, 2.6f + i / 4 * 3, 1.6f, 1.6f, 1.6f, i % 3 ? a : g);                          // apples
        ell(18, 6, 18, 6.6f, 7.0f, 6.0f, s); cyl(18, 18, 2.4f, 12, 14, s2); cyl(18, 18, 3.4f, 14, 16, s); voxBox(24, 4, 16, 25, 7, 20, pw); voxBox(24, 7, 15, 25, 8, 16, pw); voxBox(24, 8, 17, 25, 9, 19, pw); voxBox(24, 7, 20, 25, 8, 21, pw);
        for (int y = 0; y < 18; y++) for (int z = 0; z < 26; z++) for (int x = 0; x < 28; x++) if (y == 0 && voxGet(x, 1, z) == s) voxSet(x, 0, z, s);
    }
    put(at(-19.1f, 0, 10.45f), 0.045f, 14, 0, 13);
}

// ===================================================================
//  Crimson: the Ember Den
// ===================================================================
static void basalt(float x, float z, int n, float r, float hMin, float hMax, int seed, bool hot) {     // a clump of six-sided columns
    for (int i = 0; i < n; i++) {
        float a = i * 2.4f, d = r * sqrtf(i / (float)n), h = hMax - (hMax - hMin) * (i / (float)n) - 0.2f * hf(i, 1, seed);
        grid(7, (int)(h / 0.09f), 7);
        int c = ink(0x30222a, 0x5e4a54, TEX_ROCK, 0.6f, 1, K_LIT, 0), t = c1(0x7c6872), g = cg(0xff7a24);
        voxBox(0, 0, 1, 7, gh, 6, c); voxBox(1, 0, 0, 6, gh, 7, c); voxBox(1, gh - 1, 1, 6, gh, 6, t);
        if (hot && i % 3 == 1) { voxBox(6, 0, 3, 7, gh * 2 / 3, 4, g); voxBox(6, gh / 3, 4, 7, gh / 3 + 2, 5, g); }
        put(atYaw(x + cosf(a) * d, 0, z + sinf(a) * d, hf(i, 3, seed) * 0.6f), 0.09f, 3.5f, 0, 3.5f);
    }
}
static void horn(float x, float y, float z, float dirZ, float len, float V) {                  // curves out along z and up
    grid(8, 34, 34);
    int b = c2(0x8c7060, 0xf8ecd4), rg = c1(0x6a5046);
    for (int i = 0; i <= 40; i++) { float t = i / 40.0f, r = 3.2f * (1 - t) + 0.6f; float pz = 4 + 20 * sinf(t * 1.45f), py = 3 + 28 * t * t; ell(4, py, pz, r, r, r, i % 9 == 4 && t < 0.7f ? rg : b); }
    VoxXf t = at(x, y, z);
    if (dirZ < 0) voxXfRotY(&t, PI_);
    put(t, V * len, 4, 3, 4);
}
static void den(void) {
    const float V = 0.115f, X = -23.3f, Z = 10.3f;
    curLod = MESH_ST_ALL;
    grid(24, 34, 42);
    int r = ink(0x3a2830, 0x6c545e, TEX_ROCK, 0.5f, 0, K_LIT, 0), top = c1(0x7e6670), hot = cg(0xff7a24), hot2 = cg(0xffc050), in = cg(0x8c2412), in2 = cg(0xd84a18), bone = c2(0xc8ac90, 0xfcf0dc), ash = c1(0x2a1c22), ck = on(cg(0xff7a24), r), ck2 = on(cg(0xffc050), r);
    rock(10, 0, 21, 13.5f, 31, 20.5f, r, 51); rock(11, 0, 7, 11, 17, 7.5f, r, 52); rock(11, 0, 36, 11, 20, 7, r, 53);
    caps(r, top);
    // the mouth: an arch of heat with fangs round it
    for (int y = 0; y < 19; y++) for (int z = 10; z < 32; z++) {
        float d = sqrtf((z + 0.5f - 21) * (z + 0.5f - 21) / 64.0f + (y + 0.5f) * (y + 0.5f) / 240.0f);
        if (d < 1) voxBox(13, y, z, 24, y + 1, z + 1, 0);
        if (d < 1) voxSet(12, y, z, d < 0.55f ? in2 : in);
        else if (d < 1.17f) for (int x = 23; x > 12; x--) if (voxGet(x, y, z)) { voxSet(x, y, z, d < 1.08f ? ck2 : ck); break; }
    }
    voxBox(13, 0, 13, 22, 1, 29, ash); voxBox(13, 1, 15, 16, 2, 27, hot); voxBox(14, 1, 18, 17, 3, 23, hot2);
    for (int k = 0; k < 5; k++) { int z = 14 + k * 3, y = 14 - (k == 0 || k == 4 ? 4 : k == 2 ? -2 : 0), x0 = 19; voxBox(x0, y - 4, z, x0 + 2, y, z + 2, bone); voxBox(x0, y - 6, z, x0 + 1, y - 4, z + 1, bone); voxBox(x0 - 1, y, z - 1, x0 + 2, y + 2, z + 3, r); }
    for (int s = 0; s < 2; s++) { int z = s ? 28 : 12; voxBox(20, 0, z, 22, 5, z + 2, bone); voxBox(20, 5, z, 21, 7, z + 1, bone); }
    // cracks of lava running down it
    for (int k = 0; k < 7; k++) {
        float z = 4 + k * 5.4f + 2 * hf(k, 1, 54);
        for (int y = 30; y >= 0; y--) {
            if (y % 3 == 0) z += (hf(k, y, 55) - 0.5f) * 4.4f;
            if (y > 28 - 6 * hf(k, 2, 56) || y < 3) continue;
            for (int x = 23; x > 5; x--) { int v = voxGet(x, y, (int)z); if (v == r || v == top) { voxSet(x, y, (int)z, hf(k, y / 3, 57) > 0.5f ? ck2 : ck); break; } if (v) break; }
        }
    }
    put(at(X, 0, Z), V, 21, 0, 21);
    horn(X - 1.0f, 2.7f, Z + 1.3f, 1, 1.0f, 0.055f);
    horn(X - 1.0f, 2.7f, Z - 1.3f, -1, 1.0f, 0.055f);
}
static void emberDen(void) {
    curLod = MESH_ST_ALL;
    floorPatch(PC_PEN_X0, PC_PEN_Z0, 16, 33, 0x3a2a30, 0x4a363c, 0x56404a, TEX_PATH, 0.45f, 7);
    den();
    basalt(-24.75f, 15.55f, 11, 1.0f, 1.3f, 4.3f, 61, true);
    basalt(-24.5f, 13.1f, 5, 0.5f, 0.9f, 2.0f, 62, false);
    basalt(-23.6f, 7.9f, 5, 0.45f, 0.5f, 1.3f, 63, true);
    curLod = MESH_ST_NEAR;
    grid(48, 1, 48);                                                         // glowing cracks in the ash
    { int g = cg(0xff6a1c), g2 = cg(0xffb040); for (int k = 0; k < 5; k++) { float x = 20 + 12 * hf(k, 1, 64), z = 2 + k * 9, a = 0.6f + k * 1.9f; for (int i = 0; i < 17; i++) { voxSet((int)x, 0, (int)z, i % 5 ? g : g2); x += cosf(a) * 0.95f; z += sinf(a) * 0.95f; a += (hf(k, i, 65) - 0.5f) * 1.3f; if (x > 46 || x < 14) a = PI_ - a; } } }
    put(at(-23.4f, 0.004f, 10.0f), 0.062f, 0, 0, 0);
    // the lava pool under the lavafall
    grid(36, 8, 36);
    {
        int l = cg(0xff6a18), l2 = on(cg(0xff9a30), l), l3 = on(cg(0xffd868), l), s = c2(0x34242c, 0x6a525c), s2 = c1(0x86707a);
        round_(18, 18, 15, l, 1); round_(16, 17, 10, l2, 2); round_(13, 17, 5, l3, 4);
        for (int i = 0; i < 18; i++) { float a = i * 0.35f, r = 14.2f + 0.9f * sinf(a * 5 + 1); rock(18 + cosf(a) * r, 0, 18 + sinf(a) * r, 2.6f + hf(i, 1, 66), 2.6f + hf(i, 2, 66) * 3, 2.6f + hf(i, 3, 66), i % 4 ? s : s2, i); }
        voxBox(20, 1, 24, 25, 2, 28, s); voxBox(24, 1, 11, 27, 2, 14, s);
    }
    put(at(-22.75f, 0.012f, 14.6f), 0.046f, 18, 0, 18);
    // the nest: dragon eggs on a hoard of gold
    grid(26, 16, 26);
    {
        int s = c2(0x4a343c, 0x7a5c62), b = c1(0xe8d8c0), g = c2(0xb87c28, 0xffe078), g2 = c1(0xffd048), e1 = c2(0x8c2020, 0xf05838), e2 = c2(0x4c2a6a, 0x9c5cc8), e3 = c2(0xa06820, 0xf8c050), sp = cg(0xffb048), gem = cn(0x48d8b0, 0x70ffd8);
        for (int i = 0; i < 15; i++) { float a = i * 0.419f; rock(13 + cosf(a) * 10, 0, 13 + sinf(a) * 10, 3.0f, 3.2f + 2 * hf(i, 1, 67), 3.0f, s, i + 3); }
        for (int i = 0; i < 6; i++) { float a = i * 1.05f + 0.3f; line(13 + cosf(a) * 8, 3, 13 + sinf(a) * 8, 13 + cosf(a + 0.5f) * 12, 7, 13 + sinf(a + 0.5f) * 12, 0.5f, b); }
        cyl(13, 13, 8.6f, 0, 2, g); cyl(13, 13, 6.4f, 2, 3, g); for (int i = 0; i < 14; i++) voxSet(6 + (int)(hf(i, 1, 68) * 14), 3, 6 + (int)(hf(i, 2, 68) * 14), i % 4 ? g2 : gem);
        ell(10, 7, 15, 3.4f, 4.8f, 3.4f, e1); ell(16, 6.6f, 16, 3.0f, 4.2f, 3.0f, e2); ell(14, 6.2f, 9.5f, 2.9f, 4.0f, 2.9f, e3);
        for (int i = 0; i < 26; i++) { int x = 6 + (int)(hf(i, 3, 69) * 14), y = 4 + (int)(hf(i, 4, 69) * 7), z = 6 + (int)(hf(i, 5, 69) * 14), v = voxGet(x, y, z); if ((v == e1 || v == e2 || v == e3) && openAt(x, y, z)) voxSet(x, y, z, v == e1 ? sp : i & 1 ? g2 : b); }
    }
    put(at(-21.15f, 0, 9.95f), 0.046f, 13, 0, 13);
    // the imp's coal heap and little pitchfork, gnawed bones, the bowl
    grid(20, 22, 20);
    { int c = c1(0x2c2228), c3 = c1(0x443840), h = on(cg(0xff7a24), c), i_ = c1(0x7c7484), w = c1(0x6a3a28); rock(9, 0, 10, 8, 7, 8, c, 70); caps(c, c3); for (int i = 0; i < 26; i++) { int x = 2 + (int)(hf(i, 1, 71) * 15), y = (int)(hf(i, 2, 71) * 6), z = 2 + (int)(hf(i, 3, 71) * 16), v = voxGet(x, y, z); if (v && openAt(x, y, z)) voxSet(x, y, z, h); }
      line(9, 4, 9, 13, 16, 8, 0.5f, w); voxBox(12, 16, 5, 14, 17, 12, i_); voxBox(13, 17, 5, 14, 21, 6, i_); voxBox(13, 17, 8, 14, 21, 9, i_); voxBox(13, 17, 11, 14, 21, 12, i_); }
    put(at(-22.95f, 0, 12.85f), 0.045f, 10, 0, 10);
    grid(20, 5, 14); { int b = c1(0xf0e2cc), b2 = c1(0xc8b498); line(3, 1, 3, 15, 1, 9, 0.8f, b); ell(3, 1.4f, 2, 1.6f, 1.4f, 1.6f, b); ell(2, 1.4f, 4.6f, 1.6f, 1.4f, 1.6f, b); ell(16, 1.4f, 8, 1.6f, 1.4f, 1.6f, b); ell(15, 1.4f, 11, 1.6f, 1.4f, 1.6f, b); line(13, 0, 2, 18, 0, 4, 0.5f, b2); }
    put(at(-21.45f, 0, 12.2f), 0.036f, 10, 0, 7);
    bowl(-20.95f, 13.4f, 0x3a343e, 0xff8030, 0xc89038);
    // fire baskets under the arch's roof, a cage of embers and a chest by the stall
    for (int i = 0; i < 2; i++) {
        grid(12, 20, 12);
        int ir = c2(0x2c2830, 0x68606e), h = cg(0xff8028), h2 = cg(0xffd060);
        cyl(6, 6, 2.6f, 0, 1, ir); cyl(6, 6, 4.2f, 1, 4, h); cyl(6, 6, 2.6f, 3, 5, h2); for (int k = 0; k < 8; k++) { float a = k * 0.785f; int x = (int)(6 + cosf(a) * 4.6f), z = (int)(6 + sinf(a) * 4.6f); voxBox(x, 1, z, x + 1, 7, z + 1, ir); }
        for (int k = 0; k < 4; k++) { float a = k * 1.571f; line(6 + cosf(a) * 4.4f, 7, 6 + sinf(a) * 4.4f, 6, 14, 6, 0.5f, ir); } voxBox(5, 14, 5, 7, 20, 7, ir);
        put(at(ARCH_X + 0.62f, 3.0f, AZ + (i ? 1.52f : -1.52f)), 0.045f, 6, 20, 6);
    }
    grid(28, 18, 22);
    {
        int w = ct(0x5a3430, TEX_PLANK, 1.2f), ir = c1(0x4a434e), g = c1(0xe0a840), co = c1(0xffd048), h = cg(0xff7a24), c = c1(0x2c2228);
        voxBox(2, 0, 2, 16, 8, 20, w); voxBox(2, 8, 2, 14, 11, 20, w); voxBox(2, 11, 3, 12, 13, 19, w);
        for (int z = 4; z < 20; z += 6) { voxBox(16, 0, z, 17, 8, z + 1, ir); voxBox(14, 8, z, 15, 11, z + 1, ir); voxBox(2, 13, z, 12, 14, z + 1, ir); } voxBox(16, 7, 2, 17, 8, 20, ir); voxBox(16, 5, 9, 18, 9, 12, g);
        for (int i = 0; i < 9; i++) voxBox(18 + (int)(hf(i, 1, 72) * 7), 0, 3 + (int)(hf(i, 2, 72) * 14), 20 + (int)(hf(i, 1, 72) * 7), 1, 5 + (int)(hf(i, 2, 72) * 14), co);
        rock(22, 0, 17, 4, 4, 4, c, 73); voxSet(23, 3, 17, h); voxSet(24, 1, 16, h); voxSet(22, 3, 15, h);
    }
    put(at(-19.1f, 0, 10.45f), 0.045f, 14, 0, 11);
}

// ===================================================================
//  Frost: the Frost Kennel
// ===================================================================
static void igloo(void) {
    const float V = 0.17f, X = -23.95f, Z = 10.3f;
    curLod = MESH_ST_ALL;
    grid(21, 20, 33);
    int s = ct(0xe4effa, TEX_STONE, 0.62f), s2 = c1(0xfafdff), dr = c1(0xf0f6fe), warm = cg(0xffb860), warm2 = cg(0xffe0a0), ic = cn(0xa8dcf8, 0x74c0f0), rug = c1(0xb84040), wn = on(cn(0x78c0ec, 0xffd888), s);
    ell(7, 0, 16.5f, 13.6f, 17.0f, 13.6f, s);
    caps(s, s2);
    cylX(0, 16.5f, 8.6f, 10, 20, s);                                          // the tunnel
    for (int x = 10; x < 21; x++) for (int z = 0; z < 33; z++) for (int y = 0; y < 10; y++) { float d = (z + 0.5f - 16.5f) * (z + 0.5f - 16.5f) + (y + 0.5f) * (y + 0.5f); if (d < 5.9f * 5.9f) voxSet(x, y, z, 0); else if (d < 8.6f * 8.6f && y > 5 && !voxGet(x, y + 1, z)) voxSet(x, y, z, s2); }
    for (int z = 10; z < 23; z++) for (int y = 0; y < 7; y++) if ((z + 0.5f - 16.5f) * (z + 0.5f - 16.5f) + (y + 0.5f) * (y + 0.5f) < 38) voxSet(10, y, z, y < 3 ? warm2 : warm);
    voxBox(11, 0, 12, 21, 1, 21, rug);
    for (int z = 12; z < 22; z += 2) { int top = (int)sqrtf(35 - (z + 0.5f - 16.5f) * (z + 0.5f - 16.5f)), l = 1 + (int)(hf(z, 1, 81) * 3); voxBox(19, top - l, z, 20, top + 1, z + 1, ic); }   // icicles over the door
    for (int k = 0; k < 2; k++) { int z = k ? 23 : 0; voxBox(k ? 13 : 9, 0, z + (k ? 0 : 1), k ? 18 : 15, 2, z + 9, dr); voxBox(k ? 13 : 9, 2, z + 2, k ? 16 : 13, 3, z + 7, dr); }      // drifts
    // two round windows of blue ice, lit at night
    for (int k = 0; k < 2; k++) { int cz = k ? 27 : 6; for (int y = 6; y < 10; y++) for (int z = cz - 2; z < cz + 2; z++) if (!((y == 6 || y == 9) && (z == cz - 2 || z == cz + 1))) for (int x = 20; x > 4; x--) if (voxGet(x, y, z)) { voxSet(x, y, z, wn); break; } }
    put(at(X, 0, Z), V, 14, 0, 16.5f);
    curLod = MESH_ST_NEAR;                                                  // a banner with a paw over the door
    grid(3, 26, 20);
    { int b = c1(0x3464b8), t = c1(0xf0c850), w = c1(0xf8fbff), p = c1(0x7a5a44); voxBox(0, 23, 0, 2, 25, 20, p); voxBox(0, 7, 2, 1, 23, 18, b); for (int z = 2; z < 18; z++) { int d = z < 10 ? z - 2 : 17 - z; voxBox(0, 7 - d / 2, z, 1, 7, z + 1, b); voxBox(0, 6 - d / 2, z, 1, 7 - d / 2, z + 1, t); } PAW_ART(1, 19, 13, w); }
    put(at(X + 1.0f, 1.56f, Z), 0.055f, 0, 2, 10);
}
static void litPine(float x, float z) {
    curLod = MESH_ST_ALL;
    grid(28, 36, 28);
    int bk = cr(0x6a4c38, TEX_PLANK, 0.8f), g = c2(0x1c5450, 0x3c8c78), g2 = c1(0x2c6c64), s = on(c1(0xf6faff), g);
    cyl(14, 14, 2.2f, 0, 8, bk);
    for (int t = 0; t < 4; t++) { int y0 = 5 + t * 7; float R = 12.6f - t * 2.7f; for (int y = 0; y < 10; y++) { float r = R * (1 - (y & ~1) / 11.0f); cyl(14, 14, r, y0 + y, y0 + y + 1, y ? g : g2); } }
    for (int y = 6; y < 35; y++) for (int q = 0; q < 28; q++) for (int p = 0; p < 28; p++) if (voxGet(p, y, q) == g && !voxGet(p, y + 1, q) && hf(p / 5, q / 5 + y / 7 * 5, 84) > 0.45f) voxSet(p, y, q, s);
    static const int BD[4] = { 0xe05048, 0xf0c040, 0x50b868, 0x5890e8 }, BN[4] = { 0xff6450, 0xffd860, 0x70ff90, 0x70b8ff };
    int b[4]; for (int i = 0; i < 4; i++) b[i] = on(cn(BD[i], BN[i]), g);
    for (int t = 0; t < 4; t++) { float R = 12.2f - t * 2.7f; int n = 13 - t * 2; for (int i = 0; i < n; i++) { float a = i * 6.283f / n + t; int px = (int)(14 + cosf(a) * R), pz = (int)(14 + sinf(a) * R), py = 5 + t * 7 + (i & 1); voxBox(px, py - 1, pz, px + 1, py + 1, pz + 1, b[(i + t) & 3]); } }
    put(at(x, 0, z), 0.125f, 14, 0, 14);
    grid(9, 11, 3); { int st = cn(0xffd850, 0xffe878); voxBox(4, 0, 1, 5, 9, 2, st); voxBox(0, 5, 1, 9, 6, 2, st); voxBox(2, 4, 0, 7, 7, 3, st); voxBox(3, 3, 0, 6, 8, 3, st); voxSet(2, 2, 1, st); voxSet(6, 2, 1, st); voxSet(2, 8, 1, st); voxSet(6, 8, 1, st); }
    put(atYaw(x, 4.3f, z, 1.571f), 0.06f, 4.5f, 0, 1.5f);
    curLod = MESH_ST_NEAR;                                                  // the owl's house
    grid(12, 17, 12);
    { int w = ct(0x9a7454, TEX_PLANK, 1.6f), d = cn(0x20202c, 0xe0a040), sn = c1(0xf8fbff), p = c1(0x5a4030); voxBox(1, 0, 1, 10, 10, 11, w); for (int k = 0; k < 6; k++) voxBox(0, 10 + k, k, 11, 11 + k, 12 - k, k < 1 ? w : sn); cylX(6, 6, 2.6f, 9, 11, d); voxBox(10, 2, 5, 12, 3, 7, p); }
    put(at(x + 1.55f, 1.75f, z - 0.25f), 0.05f, 6, 0, 6);
}
static void frostKennel(void) {
    curLod = MESH_ST_ALL;
    floorPatch(PC_PEN_X0, PC_PEN_Z0, 16, 33, 0xc4d6ea, 0xd4e2f2, 0xe6f0fa, TEX_GRASS, 0.5f, 9);
    igloo();
    litPine(-25.0f, 15.9f);
    curLod = MESH_ST_NEAR;
    // the frozen pond: skate marks, a fishing hole
    grid(38, 5, 38);
    {
        int i1 = cn(0x5cb0e8, 0x4c94d8), i2 = on(cn(0x84ccf4, 0x68b0ec), i1), i3 = on(c1(0xf0faff), i1), s = c1(0xf4f9ff), dk = on(c1(0x285c94), i1);
        round_(19, 19, 16.4f, i1, 1); round_(16, 20, 9, i2, 3);
        for (int k = 0; k < 4; k++) { float x = 8 + k * 6, z = 8 + (k * 11) % 17, a = 0.5f + k * 1.3f; for (int i = 0; i < 13; i++) { if (voxGet((int)x, 0, (int)z)) voxSet((int)x, 0, (int)z, i3); x += cosf(a) * 0.9f; z += sinf(a) * 0.9f; a += 0.09f; } }
        for (int i = 0; i < 16; i++) { float a = i * 0.393f, r = 16.6f + 0.9f * sinf(a * 5 + 1); ell(19 + cosf(a) * r, 0.3f, 19 + sinf(a) * r, 2.0f + 1.4f * hf(i, 1, 85), 1.4f + 1.2f * hf(i, 2, 85), 2.0f + hf(i, 3, 85), s); }
        cyl(25, 24, 3.2f, 0, 1, dk); for (int i = 0; i < 9; i++) { float a = i * 0.7f; voxBox((int)(25 + cosf(a) * 3.9f), 0, (int)(24 + sinf(a) * 3.9f), (int)(25 + cosf(a) * 3.9f) + 2, 2, (int)(24 + sinf(a) * 3.9f) + 1, s); }
    }
    put(at(-22.65f, 0.012f, 14.5f), 0.046f, 19, 0, 19);
    // the fox's crystals
    static const struct { float x, z, dir, tilt; int w, h; } CR[6] = { { 0, 0, 0, 0.06f, 5, 21 }, { 0.17f, 0.10f, 0.5f, 0.34f, 4, 14 }, { -0.12f, 0.17f, 2.2f, 0.42f, 4, 12 }, { -0.12f, -0.16f, -2.3f, 0.36f, 4, 15 }, { 0.13f, -0.15f, -0.8f, 0.55f, 3, 10 }, { 0.02f, 0.27f, 1.5f, 0.7f, 3, 8 } };
    for (int i = 0; i < 6; i++) {
        grid(CR[i].w, CR[i].h, CR[i].w);
        int c = ink(0x4c94d8, 0xd8f6ff, TEX_MISC, 0, 0, K_NIGHT, 0x8cdcff), hi = ink(0xb8ecff, 0xffffff, TEX_MISC, 0, 0, K_NIGHT, 0xd0f6ff), n = CR[i].w;
        voxBox(0, 0, 0, n, gh - 4, n, c); voxBox(n / 2, 0, n - 1, n / 2 + 1, gh - 4, n, hi); voxBox(n - 1, 0, n / 2, n, gh - 4, n / 2 + 1, hi);
        for (int k = 0; k < 4; k++) voxBox(k * (n - 1) / 8, gh - 4 + k, k * (n - 1) / 8, n - k * (n - 1) / 8, gh - 3 + k, n - k * (n - 1) / 8, k > 1 ? hi : c);
        if (n > 3) voxBox(1, gh - 1, 1, 3, gh, 3, hi);
        put(lean(-20.95f + CR[i].x, -0.03f, 9.8f + CR[i].z, CR[i].dir, CR[i].tilt, i * 0.5f), 0.048f, n * 0.5f, 0, n * 0.5f);
    }
    // the cub's snow yeti, with a scarf and a hat
    grid(24, 30, 22);
    {
        int s = c2(0xd4e2f2, 0xffffff), f = c1(0x88b8e0), e = c1(0x24283c), r = c1(0xd04040), r2 = c1(0xf4ece0), h = c1(0xf4e8d0), n_ = c1(0xf09030);
        ell(11, 5, 11, 8, 7, 8.4f, s); ell(11, 14, 11, 6.4f, 5.6f, 6.6f, s); ell(12, 9, 3, 2.4f, 4.6f, 2.4f, s); ell(12, 9, 19, 2.4f, 4.6f, 2.4f, s);
        voxBox(15, 11, 7, 18, 17, 15, f); voxBox(17, 14, 8, 19, 16, 10, e); voxBox(17, 14, 12, 19, 16, 14, e); voxBox(18, 13, 10, 20, 14, 12, n_); voxBox(17, 11, 9, 19, 12, 13, e); voxSet(18, 11, 9, h); voxSet(18, 11, 12, h);
        cyl(11, 11, 6.8f, 8, 10, r); voxBox(17, 3, 13, 19, 9, 16, r); voxBox(17, 4, 13, 19, 5, 16, r2);
        cyl(11, 11, 5.4f, 18, 21, r); cyl(11, 11, 5.8f, 18, 20, r2); cyl(11, 11, 4.0f, 21, 23, r); cyl(11, 11, 2.2f, 23, 25, r); ell(11, 26, 11, 1.8f, 1.8f, 1.8f, r2);
    }
    put(atYaw(-22.95f, 0, 12.7f, 0.1f), 0.044f, 11, 0, 11);
    // a bucket of fish, logs, the bowl
    grid(12, 16, 12); { int w = ct(0x8c6a50, TEX_PLANK, 1.8f), b = c1(0x64707c), f = c2(0x4878a8, 0x98c8e4), t = c1(0x3c6890); cyl(6, 6, 5.0f, 0, 9, w); cyl(6, 6, 5.4f, 2, 3, b); cyl(6, 6, 5.4f, 7, 8, b); voxBox(3, 8, 4, 5, 13, 7, f); voxBox(3, 13, 3, 5, 15, 8, t); voxBox(7, 8, 6, 9, 12, 9, f); voxBox(7, 12, 5, 9, 14, 10, t); }
    put(at(-21.0f, 0, 12.05f), 0.042f, 6, 0, 6);
    grid(14, 14, 20); { int b = c2(0x6a4c38, 0x8c6a50), e = c1(0xe0bc8c), r = c1(0xb88c5c), s = c1(0xf8fbff); for (int k = 0; k < 3; k++) { float cx = k == 2 ? 7 : 3.5f + k * 7, cy = k == 2 ? 9.2f : 3.4f; cylZ(cx, cy, 3.4f, 1, 19, b); cylZ(cx, cy, 2.6f, 0, 20, e); cylZ(cx, cy, 1.2f, 0, 20, r); } voxBox(4, 12, 2, 10, 13, 17, s); voxBox(0, 6, 4, 3, 7, 14, s); }
    put(atYaw(-22.4f, 0, 9.65f, 1.45f), 0.045f, 7, 0, 10);
    bowl(-20.95f, 13.35f, 0x3c78c8, 0x98c8e4, 0xf4f9ff);
    for (int i = 0; i < 2; i++) lampModel(at(ARCH_X + 0.62f, 2.98f, AZ + (i ? 1.52f : -1.52f)), 0.045f);
    // a sled loaded with parcels by the stall
    grid(28, 20, 22);
    {
        int w = ct(0xb8844c, TEX_PLANK, 1.2f), ir = c1(0x6c7888), r = c1(0xd04848), g = c1(0x48a060), b = c1(0x4880d0), y = c1(0xf8d860), s = c1(0xf8fbff);
        for (int k = 0; k < 2; k++) { int z = k ? 17 : 3; voxBox(2, 0, z, 26, 1, z + 1, ir); voxBox(26, 1, z, 27, 4, z + 1, ir); voxBox(4, 1, z, 6, 4, z + 1, w); voxBox(20, 1, z, 22, 4, z + 1, w); }
        voxBox(1, 4, 2, 25, 5, 19, w); voxBox(3, 5, 3, 13, 13, 12, r); voxBox(3, 5, 7, 14, 14, 8, y); voxBox(8, 5, 3, 9, 14, 12, y); voxBox(14, 5, 4, 22, 11, 16, g); voxBox(14, 5, 9, 23, 12, 11, r); voxBox(4, 5, 13, 12, 10, 19, b); voxBox(4, 5, 15, 13, 11, 16, s); voxBox(7, 14, 6, 10, 16, 9, y); voxBox(15, 11, 12, 21, 12, 16, s);
    }
    put(at(-19.1f, 0, 10.45f), 0.045f, 14, 0, 11);
}

// ===================================================================
//  Fungal: the Mushroom Burrow
// ===================================================================
static void bigShroom(float x, float z, float V, int H, float stemR, float R, int day0, int day1, int nightRim, int seed) {      // a glowing one
    grid((int)(R * 2 + 2), H + 1, (int)(R * 2 + 2));
    float c = gw * 0.5f;
    int st = c2(0xb0a07c, 0xf0e6cc), st2 = c1(0xa08e6c), cap = c2(day0, day1), gl = cn(0x8cd8c4, nightRim), sp = on(cn(0xe8fff4, 0xffffff), cap);
    int ch = (int)(R * 0.72f);
    cyl(c, c, stemR + 1, 0, 2, st); cyl(c, c, stemR, 0, H - ch + 1, st); cyl(c, c, stemR + 1.0f, H - ch - 5, H - ch - 4, st2);
    for (int y = 0; y < ch; y++) { float f = (float)y / ch; cyl(c, c, R * sqrtf(1 - f * f * 0.95f), H - ch + y, H - ch + y + 1, cap); }
    cyl(c, c, R - 0.8f, H - ch, H - ch + 1, gl);
    for (int i = 0; i < 34; i++) {
        float a = hf(i, 1, seed) * 6.283f; int y = H - ch + 1 + (int)(hf(i, 2, seed) * (ch - 1));
        for (float r = R; r > 0; r -= 0.5f) { int px = (int)(c + cosf(a) * r), pz = (int)(c + sinf(a) * r); if (voxGet(px, y, pz) == cap) { if (i % 3 == 0) { voxSet(px, y, pz, sp); if (voxGet(px, y, pz + 1) == cap) voxSet(px, y, pz + 1, sp); } break; } }
    }
    put(at(x, 0, z), V, c, 0, c);
}
static void toadstool(void) {
    const float V = 0.15f, X = -23.4f, Z = 10.3f;
    curLod = MESH_ST_ALL;
    grid(31, 29, 31);
    int st = c2(0xc8b890, 0xf4ead0), st2 = on(c1(0xc4b48c), st), cap = c2(0x8c2428, 0xe85844), sp = on(c1(0xfff2dc), cap), gl = c1(0xe8d8b4), gl2 = on(c1(0xb89c78), gl), dk = cn(0x241814, 0x3c7c58), fr = ct(0x7a5030, TEX_DARKWOOD, 1.2f), win = on(cn(0xa8e8c0, 0xb8ffd0), st), fw = on(c1(0x6a4428), st), moss = c1(0x5c9a48), door = cr(0x4c8c5c, TEX_PLANK, 1.2f), knob = c1(0xf0c050);
    const float C = 15.5f;
    cyl(C, C, 10.8f, 0, 3, st); cyl(C, C, 10.0f, 3, 7, st); cyl(C, C, 9.2f, 7, 10, st); cyl(C, C, 8.4f, 10, 14, st);
    for (int i = 0; i < 8; i++) { float a = -1.25f + i * 0.35f; int h = 4 + (int)(hf(i, 1, 91) * 6); for (float r = 11; r > 8; r -= 0.5f) { int x = (int)(C + cosf(a) * r), z = (int)(C + sinf(a) * r); if (voxGet(x, h, z)) { voxBox(x, 0, z, x + 1, h, z + 1, st2); break; } } }
    for (int y = 0; y < 16; y++) { float f = (y & ~1) / 16.0f; cyl(C, C, 15.3f * sqrtf(1 - f * f * 0.97f), 12 + y, 13 + y, cap); }
    cyl(C, C, 14.4f, 12, 13, gl); for (int k = 0; k < 16; k++) { float a = k * 0.3927f; line(C + cosf(a) * 9, 12, C + sinf(a) * 9, C + cosf(a) * 13.6f, 12, C + sinf(a) * 13.6f, 0.5f, gl2); }
    static const float SP[13][3] = { { -0.55f, 0.30f, 2.9f }, { 0.25f, 0.24f, 3.3f }, { 0.95f, 0.36f, 2.6f }, { -1.25f, 0.22f, 2.4f }, { -0.15f, 0.66f, 2.9f }, { 0.75f, 0.76f, 2.3f }, { -0.95f, 0.72f, 2.3f }, { 1.5f, 0.2f, 2.5f }, { 0.2f, 0.92f, 2.7f }, { 2.0f, 0.5f, 2.7f }, { -2.0f, 0.5f, 2.6f }, { -0.15f, 0.06f, 1.5f }, { 0.62f, 0.05f, 1.5f } };
    for (int i = 0; i < 13; i++) {
        float f = SP[i][1], r = 15.2f * sqrtf(1 - f * f * 0.97f), cx = C + cosf(SP[i][0]) * r, cz = C + sinf(SP[i][0]) * r, cy = 12.5f + f * 16;
        for (int y = (int)cy - 3; y < cy + 3; y++) for (int z = (int)cz - 3; z < cz + 3; z++) for (int x = (int)cx - 3; x < cx + 3; x++) { float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz; if (dx * dx + dy * dy + dz * dz < SP[i][2] * SP[i][2] && y > 12 && voxGet(x, y, z) == cap && openAt(x, y, z)) voxSet(x, y, z, sp); }
    }
    // a round door, ajar, a lit window either side and a step
    for (int y = 0; y < 12; y++) for (int z = 8; z < 23; z++) {
        float d = sqrtf((z + 0.5f - C) * (z + 0.5f - C) + (y + 0.5f - 5) * (y + 0.5f - 5));
        if (d < 4.8f) { voxBox(20, y, z, 31, y + 1, z + 1, 0); voxSet(19, y, z, dk); }
        else if (d < 6.1f) voxBox(21, y, z, 27, y + 1, z + 1, fr);
    }
    for (int y = 1; y < 10; y++) for (int k = 0; k < 7; k++) { float d = (k - 3) * (k - 3.0f) + (y - 5) * (y - 5.0f); if (d < 19) voxSet(26 + k * 2 / 3, y, 20 + k / 2, door); }
    voxBox(29, 5, 22, 31, 6, 23, knob);
    voxBox(25, 0, 10, 29, 1, 21, c1(0x9c9488)); voxBox(27, 0, 12, 31, 1, 19, c1(0x847c74));
    for (int k = 0; k < 2; k++) { float a = k ? 1.10f : -1.05f; for (int y = 5; y < 10; y++) for (int j = -4; j <= 4; j++) { float t = a + j * 0.085f, d = sqrtf(j * j * 0.7f + (y - 7) * (y - 7.0f)); if (d > 2.8f) continue; for (float r = 12; r > 7; r -= 0.5f) { int px = (int)(C + cosf(t) * r), pz = (int)(C + sinf(t) * r); if (voxGet(px, y, pz)) { voxSet(px, y, pz, d > 2.1f || y == 7 ? fw : win); break; } } } }
    voxBox(12, 28, 12, 17, 29, 16, moss); voxBox(6, 26, 18, 10, 27, 22, moss);
    put(at(X, 0, Z), V, 24.7f, 0, C);
    grid(8, 14, 8); { int b = ct(0x8c7c74, TEX_STONE, 1.6f), t = c1(0x6a5a54); voxBox(1, 0, 1, 7, 11, 7, b); voxBox(0, 11, 0, 8, 13, 8, t); }        // a crooked chimney
    put(lean(X - 1.4f, 3.35f, Z + 1.05f, 1.2f, 0.16f, 0), 0.08f, 4, 0, 4);
}
static void mushroomBurrow(void) {
    curLod = MESH_ST_ALL;
    floorPatch(PC_PEN_X0, PC_PEN_Z0, 16, 33, 0x3c7448, 0x4c8c50, 0x68a85c, TEX_GRASS, 0.5f, 11);
    toadstool();
    bigShroom(-25.1f, 15.2f, 0.18f, 25, 1.7f, 8.6f, 0x1c6c70, 0x70e4c8, 0xa0ffe4, 101);
    bigShroom(-24.5f, 17.2f, 0.15f, 18, 1.3f, 6.3f, 0x6c2480, 0xdc7cd4, 0xffa8f4, 102);
    bigShroom(-24.35f, 13.35f, 0.115f, 13, 1.0f, 4.7f, 0x6c2480, 0xdc7cd4, 0xffa8f4, 103);
    bigShroom(-23.75f, 7.75f, 0.115f, 14, 1.1f, 5.0f, 0x1c6c70, 0x70e4c8, 0xa0ffe4, 104);
    curLod = MESH_ST_NEAR;
    // the toad's pond
    grid(36, 14, 36);
    {
        int w = cn(0x2c7c6c, 0x2ca088), w2 = on(cn(0x48a890, 0x58d8b0), w), s = c1(0x6c6470), s2 = c1(0x887e8a), pad = c1(0x5cb848), pad2 = c1(0x78d058), pk = cn(0xff98d8, 0xffa8e4), y = c1(0xfff0a0), m = c1(0x5c9a48), rd = c1(0x4c8840), bulb = cn(0xffd870, 0xffe890);
        round_(18, 18, 15, w, 1); round_(15, 16, 7, w2, 3);
        for (int i = 0; i < 17; i++) { float a = i * 0.37f, r = 14.4f + 0.9f * sinf(a * 5 + 1); ell(18 + cosf(a) * r, 0.6f, 18 + sinf(a) * r, 2.0f + hf(i, 1, 105), 1.6f + 1.4f * hf(i, 2, 105), 2.0f + hf(i, 3, 105), i % 3 == 0 ? m : i & 1 ? s : s2); }
        cyl(21, 22, 3.9f, 1, 2, pad); voxBox(22, 1, 22, 26, 2, 23, w); cyl(12, 22, 2.6f, 1, 2, pad2); cyl(22, 12, 3.1f, 1, 2, pad2); bloom(21, 2, 21, pk, y); bloom(21, 3, 21, pk, y);
        for (int i = 0; i < 5; i++) { int x = 5 + i * 2 % 7, z = 8 + i * 3 % 9, h = 7 + i % 3 * 2; voxBox(x, 0, z, x + 1, h, z + 1, rd); voxBox(x, h, z, x + 2, h + 2, z + 2, bulb); }
    }
    put(at(-22.75f, 0.012f, 14.6f), 0.046f, 18, 0, 18);
    // clumps of caps for the shroomling to hide in
    static const struct { float x, z; int seed; float v; } CL[3] = { { -22.95f, 12.75f, 1, 0.05f }, { -20.95f, 9.75f, 2, 0.052f }, { -18.1f, 15.3f, 4, 0.05f } };
    for (int i = 0; i < 3; i++) {
        grid(20, 20, 20);
        int s = c1(0xe6dabc), k[3] = { cn(0x3cb8a4, 0x78ffe0), cn(0xb458b4, 0xff90f4), cn(0xe07850, 0xffa078) }, m = c1(0x5c9a48), m2 = c1(0x74b45c), d = cn(0xfff8e8, 0xffffff);
        cyl(10, 10, 8.4f, 0, 1, m); cyl(9, 11, 5.4f, 1, 2, m2);
        for (int j = 0; j < 3; j++) {
            static const float P[5][4] = { { 10, 10, 9, 5.2f }, { 15, 14, 5, 3.4f }, { 5, 14, 6, 3.6f }, { 14, 5, 4, 2.8f }, { 5, 6, 2, 2.3f } };
            int c = k[(j + i) % 3], h = (int)P[j][2]; tinyCap(P[j][0], P[j][1], 1, h, P[j][3], s, c);
            if (P[j][3] > 3) { cyl(P[j][0], P[j][1], P[j][3] - 0.4f, h + 2, h + 3, c); cyl(P[j][0], P[j][1], P[j][3] - 1.8f, h + 3, h + 5, c); voxSet((int)(P[j][0] + P[j][3] - 0.8f), h + 2, (int)P[j][1], d); voxSet((int)P[j][0], h + 4, (int)P[j][1], d); voxSet((int)P[j][0] + 1, h + 2, (int)(P[j][1] + P[j][3] - 1.0f), d); }
        }
        put(atYaw(CL[i].x, 0, CL[i].z, CL[i].seed * 1.3f), CL[i].v, 10, 0, 10);
    }
    // a hollow log, ferns, the bowl
    grid(34, 14, 14);
    { int b = ct(0x6c4c34, TEX_PLANK, 1.2f), e = c1(0xc8a070), in = c1(0x281a14), m = c1(0x5c9a48), c = cn(0xe07850, 0xffa078); cylX(6, 7, 6.2f, 1, 33, b); cylX(6, 7, 5.6f, 0, 34, e); cylX(6, 7, 4.4f, 0, 34, in); cylX(6, 7, 4.4f, 0, 2, 0); cylX(6, 7, 4.4f, 32, 34, 0); lay(m, 34, 107); voxBox(10, 7, 12, 14, 8, 14, c); voxBox(18, 5, 12, 21, 6, 14, c); }
    put(atYaw(-21.2f, 0, 11.75f, 1.95f), 0.034f, 17, 0, 7);
    for (int i = 0; i < 4; i++) {
        static const float FP[5][2] = { { -23.25f, 13.7f }, { -22.9f, 15.5f }, { -21.6f, 9.5f }, { -18.6f, 16.0f }, { -17.6f, 9.6f } };
        for (int k = 0; k < 4; k++) { grid(9, 2, 3); int f = c2(0x3c7c44, 0x3c7c44), f2 = c1(0x74b85c); voxBox(0, 0, 1, 9, 1, 2, f); for (int x = 2; x < 8; x += 3) voxBox(x, 0, 0, x + 2, 1, 3, x > 4 ? f2 : f); VoxXf t = atYaw(FP[i][0], 0.03f, FP[i][1], k * 1.571f + i); voxXfRotZ(&t, 0.75f); put(t, 0.05f, 0, 0, 1.5f); }
    }
    bowl(-20.95f, 13.4f, 0x7a4cb0, 0x90e0a0, 0xe8d8b4);
    // vines with glowing bulbs under the big cap
    for (int i = 0; i < 7; i++) {
        int h = 9 + (int)(hf(i, 1, 108) * 9);
        grid(5, h, 5);
        int v = c1(0x4c8840), b = cn(0xffd870, 0xffe890), l = c1(0x68b050);
        voxBox(2, 3, 2, 3, h, 3, v); voxBox(1, 0, 1, 4, 3, 4, b); voxBox(2, 3, 2, 3, 4, 3, l); voxSet(1, h - 3, 2, l); voxSet(3, h - 5, 2, l); voxSet(2, h - 7, 3, l);
        put(at(ARCH_X + 0.55f + 0.25f * hf(i, 2, 108), 3.0f, AZ + (i < 4 ? -1.75f + i * 0.17f : 1.24f + (i - 4) * 0.2f)), 0.04f, 2.5f, h, 2.5f);
    }
    // a barrel of spore dew and a basket of caps by the stall
    grid(28, 18, 26);
    {
        int w = ct(0x7a5a3c, TEX_PLANK, 1.4f), b = c1(0x5c9a48), d = cn(0x58d8b0, 0x78ffd8), bk = c1(0x94683a), bk2 = c1(0xb88648), s = c1(0xe6dabc), k0 = c1(0xd85848), k1 = cn(0x3cb8a4, 0x78ffe0);
        cyl(8, 8, 6.6f, 0, 14, w); cyl(8, 8, 7.2f, 3, 4, b); cyl(8, 8, 7.2f, 10, 11, b); cyl(8, 8, 5.4f, 13, 14, d); voxBox(12, 13, 5, 16, 14, 8, d);
        cyl(20, 18, 5.4f, 0, 2, bk); cyl(20, 18, 6.2f, 2, 6, bk2); cyl(20, 18, 6.6f, 5, 6, bk); tinyCap(18, 16, 5, 2, 2.6f, s, k0); tinyCap(22.5f, 19, 5, 1, 2.6f, s, k1); tinyCap(18, 21, 5, 1, 2.2f, s, k1);
    }
    put(at(-19.1f, 0, 10.45f), 0.045f, 14, 0, 13);
}

// ===================================================================
//  Celestial: the Star Nursery
// ===================================================================
static void shrine(void) {
    const float V = 0.105f, X = -23.2f, Z = 10.3f;
    curLod = MESH_ST_ALL;
    grid(32, 46, 44);
    int m = ink(0xc4b8e4, 0xf6f0ff, TEX_MISC, 0, 0, K_LIT, 0), m2 = c1(0xa498cc), g = c1(0xf0c060), g2 = c1(0xc08a38), d1 = c2(0x3c2f86, 0x8c78e8), nv = cn(0x2c2264, 0x4c3c9c), st = on(cn(0xffeaa0, 0xfff2c0), nv), sd = on(cn(0xffeaa0, 0xfff2c0), d1), gr = on(c1(0xf0c060), d1), gl = cn(0xe8c878, 0xffe49c);
    voxBox(0, 0, 0, 31, 2, 44, m2); voxBox(0, 2, 1, 29, 4, 43, m);                        // steps
    voxBox(0, 4, 5, 10, 22, 39, nv);                                                       // the night kept inside
    for (int i = 0; i < 22; i++) { int z = 11 + (int)(hf(i, 1, 111) * 22), y = 6 + (int)(hf(i, 2, 111) * 14); voxSet(9, y, z, st); if (i % 5 == 0) { voxSet(9, y + 1, z, st); voxSet(9, y - 1, z, st); voxSet(9, y, z + 1, st); voxSet(9, y, z - 1, st); } }
    static const signed char CP[4][2] = { { 24, 6 }, { 24, 38 }, { 25, 14 }, { 25, 30 } };
    for (int i = 0; i < 4; i++) {                                                          // columns
        int x = CP[i][0], z = CP[i][1];
        voxBox(x - 3, 4, z - 3, x + 3, 5, z + 3, g); cyl(x, z, 2.4f, 5, 20, m); voxBox(x - 1, 5, z - 3, x + 1, 20, z - 2, m2); voxBox(x + 2, 5, z - 1, x + 3, 20, z + 1, m2); voxBox(x - 3, 20, z - 3, x + 3, 22, z + 3, g);
    }
    voxBox(0, 22, 2, 29, 24, 42, m); voxBox(0, 24, 1, 30, 25, 43, g); voxBox(29, 22, 12, 30, 24, 32, g2);
    for (int z = 5; z < 41; z += 4) voxBox(29, 22, z, 30, 24, z + 1, g2);
    PAW_ART(29, 24, 25, 0);
    for (int y = 0; y < 17; y++) {                                                          // the dome, gold ribs up it
        float r = 17.6f * sqrtf(1 - y * y / 306.0f);
        cyl(11, 22, r, 25 + y, 26 + y, d1);
        for (int k = 0; k < 7; k++) { float a = -1.45f + k * 0.483f; for (float q = r + 0.8f; q > 1; q -= 0.4f) { int x = (int)(11 + cosf(a) * q), z = (int)(22 + sinf(a) * q); if (voxGet(x, 25 + y, z)) { voxSet(x, 25 + y, z, gr); break; } } }
    }
    for (int i = 0, k = 0; i < 200 && k < 16; i++) { int y = 27 + (int)(hf(i, 3, 112) * 13), z = 5 + (int)(hf(i, 4, 112) * 34); for (int x = 31; x > 8; x--) { int v = voxGet(x, y, z); if (v == d1 && voxGet(x, y, z + 1) != gr && voxGet(x, y, z - 1) != gr) { voxSet(x, y, z, sd); k++; } if (v) break; } }
    voxBox(8, 42, 19, 14, 43, 25, g); voxBox(10, 43, 21, 12, 45, 23, g);
    // the cradle inside: a moon full of cushions
    for (int z = 13; z < 32; z++) for (int y = 4; y < 14; y++) { float dz = z + 0.5f - 22, dy = y + 0.5f - 13, r = dz * dz + dy * dy, e = dz * dz * 0.9f + (dy - 3.2f) * (dy - 3.2f); if (r < 81 && e > 62) voxBox(12, y, z, 20, y + 1, z + 1, gl); }
    voxBox(13, 5, 17, 19, 8, 27, cn(0xff9cd8, 0xffa8e0)); voxBox(13, 8, 15, 19, 9, 19, cn(0x9cdcff, 0xa8e4ff)); voxBox(13, 8, 24, 19, 9, 29, cn(0xc8a0ff, 0xd0b0ff));
    put(at(X, 0, Z), V, 31, 0, 22);
    grid(13, 14, 5); { int s = cn(0xffd860, 0xfff0a0); voxBox(6, 0, 2, 7, 13, 3, s); voxBox(0, 6, 2, 13, 7, 3, s); voxBox(4, 4, 1, 9, 9, 4, s); voxBox(5, 2, 1, 8, 11, 4, s); voxBox(2, 5, 1, 11, 8, 4, s); }
    put(atYaw(X - 2.1f, 4.66f, Z, 1.571f), 0.06f, 6.5f, 0, 2.5f);
}
static void starNursery(void) {
    curLod = MESH_ST_ALL;
    // a marble floor, gold set between the tiles
    grid(23, 1, 48);
    {
        int a = c1(0xb4a6dc), b = on(c1(0x8878c0), a), a2 = on(c1(0xc4b8e8), a), g = on(c1(0xd8a850), a);
        for (int z = 0; z < 48; z++) for (int x = 0; x < 23; x++) { int tx = x / 8, tz = z / 8; voxSet(x, 0, z, x % 8 == 0 || z % 8 == 0 ? g : (tx + tz) & 1 ? b : hf(tx, tz, 113) > 0.5f ? a : a2); }
    }
    put(at(PC_PEN_X0, 0.0f, PC_PEN_Z0), 0.1375f, 0, 0.90f, 0);
    shrine();
    // the orrery's stand (its planets turn: drawn every frame)
    grid(22, 34, 22);
    {
        int m = c2(0xb0a4d4, 0xf4eeff), g = c2(0xc08a38, 0xffd878), d = c1(0x3c2f86), v = cn(0x9c7cf0, 0xc8a8ff);
        cyl(11, 11, 10.4f, 0, 2, m); cyl(11, 11, 8.6f, 2, 4, g); cyl(11, 11, 7.4f, 4, 6, m); cyl(11, 11, 4.0f, 6, 14, d); for (int k = 0; k < 8; k++) { float a = k * 0.785f; int x = (int)(11 + cosf(a) * 4.0f), z = (int)(11 + sinf(a) * 4.0f); voxBox(x, 6, z, x + 1, 14, z + 1, g); }
        cyl(11, 11, 5.6f, 14, 16, g); cyl(11, 11, 3.0f, 16, 18, m); cyl(11, 11, 1.1f, 18, 34, g); voxBox(14, 9, 10, 16, 12, 12, v);
    }
    put(at(-24.75f, 0, 15.4f), 0.075f, 11, 0, 11);
    dynBegin(D_A); grid(9, 9, 9); { int a = cn(0xe08cc0, 0xf8a8d8), b = cn(0xa860b0, 0xc078d0), c = cn(0xf8c8d0, 0xffdce4); static const float R[9] = { 2.0f, 3.2f, 4.0f, 4.0f, 4.5f, 4.0f, 4.0f, 3.2f, 2.0f }; for (int y = 0; y < 9; y++) cyl(4.5f, 4.5f, R[y], y, y + 1, y == 2 || y == 6 ? b : y == 4 ? c : a); } put(at(0, 0, 0), 0.15f, 4.5f, 4.5f, 4.5f); dynEnd(D_A);
    dynBegin(D_B); grid(16, 1, 16); { int g = c2(0xf0c060, 0xffe4a0); for (int z = 0; z < 16; z++) for (int x = 0; x < 16; x++) { float r = sqrtf((x - 7.5f) * (x - 7.5f) + (z - 7.5f) * (z - 7.5f)); if (r < 7.9f && r > 5.7f) voxSet(x, 0, z, g); } } put(at(0, 0, 0), 0.148f, 8, 0.5f, 8); dynEnd(D_B);
    dynBegin(D_C); grid(5, 5, 5); { int a = cn(0x70d0f0, 0x98ecff), b = on(cn(0x4890d0, 0x68b4f0), a); voxBox(0, 1, 1, 5, 4, 4, a); voxBox(1, 0, 1, 4, 5, 4, a); voxBox(1, 1, 0, 4, 4, 5, a); voxBox(1, 3, 0, 3, 4, 5, b); } put(at(0, 0, 0), 0.085f, 2.5f, 2.5f, 2.5f); dynEnd(D_C);
    dynBegin(D_D); grid(9, 9, 3); { int s = cn(0xffe078, 0xfff0a8); voxBox(4, 0, 1, 5, 9, 2, s); voxBox(0, 4, 1, 9, 5, 2, s); voxBox(3, 3, 0, 6, 6, 3, s); } put(at(0, 0, 0), 0.04f, 4.5f, 4.5f, 1.5f); dynEnd(D_D);
    curLod = MESH_ST_NEAR;
    // the moon pool
    grid(36, 6, 36);
    {
        int w = cn(0x3c3498, 0x4c48c8), w2 = on(cn(0x6c68d8, 0x7c80f0), w), mo = on(cn(0xfff4d0, 0xfff8dc), w), s = on(cn(0xe8ecff, 0xffffff), w), m = c1(0xeae2ff), m2 = c1(0xb8acd8), g = c1(0xf0c060);
        cyl(18, 18, 17.4f, 0, 2, m); cyl(18, 18, 16.6f, 2, 3, g); cyl(18, 18, 15.4f, 1, 3, 0); cyl(18, 18, 15.4f, 0, 1, w); round_(17, 20, 10, w2, 2);
        for (int z = 0; z < 36; z++) for (int x = 0; x < 36; x++) { float a = x + 0.5f - 15, b = z + 0.5f - 16, c = a - 3.0f, d = b - 2.4f; if (a * a + b * b < 40 && c * c + d * d > 26) voxSet(x, 0, z, mo); }
        for (int i = 0; i < 11; i++) { int x = 6 + (int)(hf(i, 1, 114) * 24), z = 6 + (int)(hf(i, 2, 114) * 24), v = voxGet(x, 0, z); if (v == w || v == w2) voxSet(x, 0, z, s); }
        for (int k = 0; k < 8; k++) { float a = k * 0.785f; int x = (int)(18 + cosf(a) * 16.2f), z = (int)(18 + sinf(a) * 16.2f); voxBox(x - 1, 0, z - 1, x + 2, 4, z + 2, m2); voxBox(x, 4, z, x + 1, 5, z + 1, g); }
    }
    put(at(-22.7f, 0.014f, 14.55f), 0.046f, 18, 0, 18);
    // the rabbit's moon-carrots
    grid(24, 13, 18);
    { int b = c1(0x5a4a98), t = c1(0xeae2ff), e = c1(0x3c2f6c), l = cn(0x70e0c0, 0x90ffd8), l2 = c1(0x48b098), c = cn(0xffd890, 0xffe4a0); voxBox(0, 0, 0, 24, 4, 18, t); voxBox(1, 3, 1, 23, 4, 17, e); voxBox(0, 1, 0, 24, 2, 18, b); for (int i = 0; i < 8; i++) { int x = 3 + i % 4 * 5, z = 4 + i / 4 * 8, h = 3 + (int)(hf(i, 1, 115) * 3); voxBox(x, 4, z, x + 2, 5, z + 2, c); voxBox(x, 5, z, x + 1, 5 + h, z + 1, l); voxBox(x + 1, 5, z + 1, x + 2, 4 + h, z + 2, l2); voxSet(x - 1, 4 + h, z, l); voxSet(x + 2, 3 + h, z + 1, l2); } }
    put(atYaw(-22.45f, 0, 9.68f, 0), 0.043f, 12, 0, 9);
    // the phoenix's perch: a gold ring over a bowl of starfire
    grid(24, 40, 24);
    { int g = c2(0xc08a38, 0xffd878), m = c1(0xeae2ff), f = cg(0xb870ff), f2 = cg(0xffa8f0); cyl(12, 12, 6.0f, 0, 2, m); cyl(12, 12, 4.6f, 2, 3, g); cyl(12, 12, 1.6f, 3, 12, g); cyl(12, 12, 3.6f, 12, 13, g); cyl(12, 12, 5.0f, 13, 15, g); cyl(12, 12, 4.0f, 14, 15, f); cyl(12, 12, 2.0f, 15, 16, f2);
      for (int i = 0; i < 64; i++) { float a = i * 0.0982f; voxBox(11, (int)(26 + sinf(a) * 10.5f), (int)(12 + cosf(a) * 10.5f), 13, (int)(26 + sinf(a) * 10.5f) + 1, (int)(12 + cosf(a) * 10.5f) + 1, g); } voxBox(10, 36, 10, 14, 39, 14, cn(0xff9cd8, 0xffa8e0)); }
    put(at(-20.98f, 0, 9.8f), 0.042f, 12, 0, 12);
    // fallen stars to play with, crystals, the bowl
    for (int i = 0; i < 2; i++) { grid(11, 11, 4); int s = i ? cn(0x9ce4ff, 0xb0ecff) : cn(0xffe078, 0xfff0a8); voxBox(5, 0, 1, 6, 11, 3, s); voxBox(0, 5, 1, 11, 6, 3, s); voxBox(3, 2, 0, 8, 8, 4, s); voxBox(2, 4, 0, 9, 7, 4, s); put(lean(i ? -21.0f : -22.9f, i ? 0.13f : 0.2f, i ? 11.9f : 12.6f, i * 2.0f, 0.5f, 0.4f), i ? 0.034f : 0.05f, 5.5f, 5, 2); }
    for (int i = 0; i < 5; i++) { static const float CP2[5][5] = { { -23.2f, 13.25f, 0.4f, 0.3f, 15 }, { -23.05f, 13.0f, -0.5f, 0.5f, 10 }, { -23.3f, 13.05f, 2.2f, 0.2f, 12 }, { -18.2f, 15.6f, 0.6f, 0.25f, 14 }, { -18.0f, 15.75f, 1.4f, 0.55f, 9 } }; grid(4, (int)CP2[i][4], 4); int c = ink(i & 1 ? 0xb030d0 : 0x5a40e8, i & 1 ? 0xffd0f6 : 0xa8f8ff, TEX_MISC, 0, 0, K_NIGHT, i & 1 ? 0xf0a0f0 : 0xa0d8ff); voxBox(0, 0, 0, 4, gh - 3, 4, c); voxBox(0, gh - 3, 1, 3, gh - 2, 4, c); voxBox(1, gh - 2, 1, 3, gh, 3, c); put(lean(CP2[i][0], -0.02f, CP2[i][1], CP2[i][2], CP2[i][3], i), 0.05f, 2, 0, 2); }
    bowl(-20.95f, 13.4f, 0xeae2ff, 0xffe078, 0xf0c060);
    for (int i = 0; i < 2; i++) lampModel(at(ARCH_X + 0.62f, 2.98f, AZ + (i ? 1.52f : -1.52f)), 0.045f);
    // a chest of stardust and rolled star charts by the stall
    grid(28, 20, 22);
    {
        int b = c1(0x443888), g = c1(0xf0c060), s = cn(0xffeaa0, 0xfff4c8), s2 = cn(0xb8a0ff, 0xd0c0ff), p = c1(0xf4ead0), p2 = c1(0xd0b888), m = c1(0xeae2ff);
        voxBox(1, 0, 1, 16, 9, 15, b); voxBox(1, 8, 1, 17, 9, 15, g); voxBox(1, 0, 1, 17, 1, 15, g); for (int k = 0; k < 2; k++) voxBox(16, 0, k ? 14 : 1, 17, 9, k ? 15 : 2, g); voxBox(16, 5, 7, 18, 8, 9, g); voxBox(1, 9, 1, 3, 17, 15, b); voxBox(3, 9, 1, 4, 17, 2, g); voxBox(3, 9, 14, 4, 17, 15, g); voxBox(3, 16, 1, 4, 17, 15, g);
        voxBox(3, 9, 3, 15, 10, 13, s2); for (int i = 0; i < 12; i++) voxSet(4 + (int)(hf(i, 1, 116) * 10), 10, 3 + (int)(hf(i, 2, 116) * 10), s);
        cyl(21, 17, 4.0f, 0, 9, m); cyl(21, 17, 4.4f, 7, 8, g); for (int k = 0; k < 4; k++) { float a = k * 1.571f + 0.4f; int x = (int)(20.5f + cosf(a) * 2), z = (int)(16.5f + sinf(a) * 2); voxBox(x, 8, z, x + 2, 15 + k, z + 2, p); voxBox(x, 13, z, x + 2, 14, z + 2, p2); }
    }
    put(at(-19.1f, 0, 10.45f), 0.045f, 14, 0, 11);
}

// ===================================================================
//  Lights: what a corner's lamps and fires throw on it at night (baked in)
// ===================================================================
typedef struct { float x, y, z, r, c[3]; } Lamp;
#define MAX_LAMP 7
static const Lamp LAMPS[5][MAX_LAMP] = {
    { { -18.2f, 1.7f, 13.9f, 3.2f, { 1.0f, 0.70f, 0.30f } }, { -22.6f, 0.8f, 10.35f, 2.6f, { 0.9f, 0.55f, 0.2f } } },
    { { -22.5f, 0.7f, 10.3f, 3.6f, { 1.2f, 0.42f, 0.12f } }, { -22.7f, 0.4f, 14.6f, 3.4f, { 1.2f, 0.45f, 0.12f } }, { -19.18f, 2.2f, 10.93f, 3.0f, { 1.0f, 0.45f, 0.15f } }, { -19.18f, 2.2f, 13.97f, 3.0f, { 1.0f, 0.45f, 0.15f } }, { -18.2f, 1.7f, 13.9f, 2.8f, { 1.0f, 0.5f, 0.16f } } },
    { { -22.5f, 0.6f, 10.3f, 3.0f, { 1.1f, 0.72f, 0.34f } }, { -19.18f, 2.4f, 10.93f, 2.8f, { 0.9f, 0.62f, 0.3f } }, { -19.18f, 2.4f, 13.97f, 2.8f, { 0.9f, 0.62f, 0.3f } }, { -23.4f, 2.2f, 15.6f, 2.8f, { 0.55f, 0.5f, 0.4f } }, { -20.95f, 0.6f, 9.8f, 2.0f, { 0.2f, 0.5f, 0.7f } }, { -18.2f, 1.7f, 13.9f, 2.8f, { 0.9f, 0.6f, 0.28f } } },
    { { -22.3f, 0.9f, 10.3f, 2.8f, { 0.35f, 0.9f, 0.5f } }, { -24.4f, 2.8f, 15.2f, 3.6f, { 0.2f, 0.8f, 0.65f } }, { -23.9f, 1.4f, 17.0f, 2.4f, { 0.7f, 0.25f, 0.65f } }, { -19.1f, 2.4f, 11.0f, 2.6f, { 0.8f, 0.65f, 0.28f } }, { -19.1f, 2.4f, 13.9f, 2.6f, { 0.8f, 0.65f, 0.28f } }, { -22.8f, 0.4f, 12.75f, 1.8f, { 0.3f, 0.7f, 0.55f } }, { -20.95f, 0.5f, 9.75f, 1.8f, { 0.6f, 0.3f, 0.55f } } },
    { { -22.9f, 1.3f, 10.3f, 3.4f, { 0.95f, 0.75f, 0.42f } }, { -24.0f, 2.9f, 15.4f, 3.2f, { 0.7f, 0.42f, 0.62f } }, { -22.7f, 0.4f, 14.55f, 2.4f, { 0.36f, 0.36f, 0.85f } }, { -20.98f, 0.9f, 9.8f, 2.4f, { 0.65f, 0.35f, 0.8f } }, { -19.18f, 2.4f, 10.93f, 2.8f, { 0.6f, 0.55f, 0.75f } }, { -19.18f, 2.4f, 13.97f, 2.8f, { 0.6f, 0.55f, 0.75f } }, { -18.2f, 1.7f, 13.9f, 2.8f, { 0.6f, 0.55f, 0.75f } } },
};
static void lampLight(int w, const float p[3], const float n[3], float out[3]) {
    static const float AMB[3] = { 0.37f, 0.41f, 0.64f };               // the town's light at night: what's baked gets multiplied by it
    out[0] = out[1] = out[2] = 1;
    for (int i = 0; i < MAX_LAMP && LAMPS[w][i].r > 0; i++) {
        const Lamp* l = &LAMPS[w][i];
        float d[3] = { l->x - p[0], l->y - p[1], l->z - p[2] }, d2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        if (d2 >= l->r * l->r) continue;
        float a = 1 - d2 / (l->r * l->r), f = (d[0] * n[0] + d[1] * n[1] + d[2] * n[2]) / sqrtf(d2 + 0.01f);
        a *= a * 1.4f * (0.55f + 0.45f * (f > 0 ? f : 0));
        for (int e = 0; e < 3; e++) out[e] += l->c[e] * a / AMB[e];
    }
}

static void build(int world) {
    if (world == builtWorld || world == shortWorld) return;
    builtWorld = -1; shortWorld = world;                                      // (the old one goes now; put right when nothing failed)
    lost = false;
    W = world < 0 || world > 4 ? 0 : world;
    nPq = 0;
    memset(dyn, 0, sizeof dyn);
    tmp = (VoxQuad*)malloc(sizeof(VoxQuad) * TMPQ);
    pad = (unsigned char*)malloc(PADDED * PADDED * PADDED + VOX_MAX * VOX_MAX);
    if (!tmp || !pad) { free(tmp); free(pad); tmp = NULL; pad = NULL; return; }
    switch (W) {
    case 1: emberDen(); break;
    case 2: frostKennel(); break;
    case 3: mushroomBurrow(); break;
    case 4: starNursery(); break;
    default: meadow(); break;
    }
    fences(true);
    stall();
    counterThings();
    arch();
    lampPost(-18.2f, 14.35f, -0.45f);
    pathAndSignpost();
    free(tmp); free(pad); tmp = NULL; pad = NULL;
    if (nPq) {                                                                // give back what's left over
        PQ* np = (PQ*)realloc(pq, sizeof(PQ) * nPq);
        if (np) { pq = np; capPq = nPq; }
    }
    if (lost) return;
    builtWorld = world; shortWorld = -1;
}
// Every frame in town: a corner there was no memory for is tried again, less and less often. When it works out,
// petCorner3dVersion changes and the town is baked again with it
void petCorner3dRetry(int world) {
    static int wait, pause;
    if (world != shortWorld) { wait = pause = 0; return; }
    if (!pause) { wait = pause = 60; return; }
    if (--wait > 0) return;
    shortWorld = -1;
    build(world);
    if (builtWorld == world) { builds++; pause = 0; return; }
    pause = pause < 600 ? pause * 2 : pause;
    wait = pause;
}
unsigned petCorner3dVersion(void) { return builds; }

static void signFace(int area, const float o[3], const float U[3], const float V[3]) {
    float u0, v0, u1, v1;
    boardsUV(area, &u0, &v0, &u1, &v1);
    float p[4][3], c[4][3], uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    for (int k = 0; k < 4; k++) { c3pLight(p[k][0], p[k][1], p[k][2], 1.0f, c[k]); for (int j = 0; j < 3; j++) if (c[k][j] < 0.45f) c[k][j] = 0.45f; }
    meshQuadC(TEX_BOARD, p, uv, c);
}

void petCorner3dBuildStatic(const C3State* s) {
    build(s->cave);
    bool night = s->night;
    {   // the path down the alley
        plaza3dPath(-18.2f, AZ - 0.7f, -8.6f, AZ + 0.7f, 0.013f);
    }
    int small = c3Detail == C3_DETAIL_LOW;                              // Low detail: just the big things
    for (int i = 0; i < nPq; i++) {
        const PQ* q = &pq[i];
        bool moving = false;
        for (int d = 0; d < NUM_D; d++) if (i >= dyn[d].q0 && i < dyn[d].q0 + dyn[d].n) moving = true;
        if (moving || (small && q->lod == MESH_ST_NEAR)) continue;
        float c[4][3], n[3] = { q->n[0] / 127.0f, q->n[1] / 127.0f, q->n[2] / 127.0f };
        for (int j = 0; j < 4; j++) {
            if (q->kind == K_NIGHT && night) for (int e = 0; e < 3; e++) c[j][e] = q->night[e] / 127.0f;
            else for (int e = 0; e < 3; e++) c[j][e] = q->rgb[j][e] / 127.0f;
            if (q->kind == K_GLOW || (q->kind == K_NIGHT && night)) continue;
            float l[3], k[3] = { 1, 1, 1 };
            c3pLight(q->p[j][0], q->p[j][1], q->p[j][2], 1.0f, l);
            if (night) lampLight(W, q->p[j], n, k);
            for (int e = 0; e < 3; e++) c[j][e] *= l[e] * k[e];
        }
        meshStaticLod(q->lod);
        meshQuadOut(q->tex, q->p, q->uv, c, n);
    }
    meshStaticLod(MESH_ST_ALL);
}

// ===================================================================
//  What moves
// ===================================================================
static int FR;
static void cube(float x, float y, float z, float h, float r, float g, float b) { float p[3] = { x, y, z }, c[3] = { r, g, b }; voxGlowCube(p, h, c); }
static void fire(float x, float y, float z, float s, int seed, bool star) {                    // a flickering stack of glowing cubes
    for (int i = 0; i < 7; i++) {
        float t = fmodf(FR * 0.022f + hf(i, 1, seed), 1.0f), r = s * (0.34f - 0.26f * t), a = i * 2.4f + FR * 0.03f, w = s * 0.30f * (1 - t);
        if (star) cube(x + cosf(a) * w, y + t * s * 1.5f, z + sinf(a) * w, r * 0.5f, 0.75f + 0.25f * t, 0.45f + 0.35f * (1 - t), 1.05f);
        else cube(x + cosf(a) * w, y + t * s * 1.5f, z + sinf(a) * w, r * 0.5f, 1.15f, 0.95f - 0.65f * t, 0.45f - 0.35f * t);
    }
}
void petCorner3dBuildDynamic(const C3State* s, const float eye[3], float gateOpen) {
    float dx = eye[0] - PC_WILLOW_X, dz = eye[2] - AZ, d2 = dx * dx + dz * dz;
    {   // the signs (their texture is painted while you play)
        float o[3] = { ARCH_X + 0.15f, SIGN_TOP, AZ + SIGN_H * 2 }, U[3] = { 0, 0, -SIGN_H * 4 }, V[3] = { 0, -SIGN_H, 0 };
        signFace(SIGN_PETS, o, U, V);
        float so[3] = { POST_X - 17 * BOARD_V, BOARD_Y + 5.5f * BOARD_V, BOARD_Z + 2 * BOARD_V + 0.01f }, sU[3] = { 34 * BOARD_V, 0, 0 }, sV[3] = { 0, -11 * BOARD_V, 0 };
        signFace(SIGN_PETARROW, so, sU, sV);
    }
    if (builtWorld != s->cave || d2 > 26.0f * 26.0f) return;
    if (!meshBoxView(-26.5f, 0, 7.4f, -17.5f, 5.2f, 18.2f)) return;
    EYE = eye; NIGHT = s->night; FR = s->frame;
    bool low = c3Detail == C3_DETAIL_LOW;
    {
        VoxXf t = at(PC_PEN_X1, 0, PC_PEN_Z1 - 0.1f);
        voxXfRotY(&t, PI_ / 2 - gateOpen * 1.45f);
        drawDyn(D_GATE, t);
    }
    switch (W) {
    case 0: {
        drawDyn(D_A, atYaw(-24.3f, 4.12f, 10.35f, 0.7f + 0.8f * sinf(FR * 0.006f) + 0.12f * sinf(FR * 0.041f)));
        for (int i = 0; i < 3 && !NIGHT; i++) {                            // butterflies
            float t = FR * 0.011f + i * 2.1f, x = -21.9f + 1.5f * sinf(t * 1.3f + i), y = 0.95f + 0.3f * sinf(t * 3.1f), z = 12.6f + 2.6f * sinf(t * 0.9f + i * 1.7f), f = fabsf(sinf(FR * 0.24f + i)) * 0.075f + 0.02f;
            static const float C[3][3] = { { 1.0f, 0.68f, 0.25f }, { 0.55f, 0.78f, 1.0f }, { 1.0f, 0.55f, 0.75f } };
            for (int k = -1; k <= 1; k += 2) {
                float p[4][3] = { { x - 0.05f, y, z }, { x + 0.05f, y, z }, { x + 0.06f, y + f, z + k * 0.09f }, { x - 0.06f, y + f, z + k * 0.09f } }, l[3], c[3];
                c3pLight(x, y, z, 1, l); for (int e = 0; e < 3; e++) c[e] = C[i][e] * l[e];
                voxGlowQuad(p, c);
            }
        }
        for (int i = 0; i < 5 && NIGHT; i++) { float t = FR * 0.008f + i * 1.9f, k = 0.5f + 0.5f * sinf(FR * 0.05f + i * 2); cube(-22 + 1.4f * sinf(t), 0.7f + 0.4f * sinf(t * 2.3f), 12.6f + 2.8f * sinf(t * 0.7f + i), 0.018f, 1.0f * k, 1.1f * k, 0.4f * k); }     // fireflies
        break;
    }
    case 1: {
        for (int i = 0; i < 2; i++) { fire(ARCH_X + 0.62f, 2.22f, AZ + (i ? 1.52f : -1.52f), 0.3f, 201 + i, false); }
        for (int k = 0; k < 5; k++) {                                       // the lavafall down the columns
            float y1 = 2.9f - k * 0.58f, y0 = y1 - 0.58f, u = fmodf(FR * 0.02f + k * 0.37f, 1.0f), w = 0.17f + 0.03f * k;
            float q[4][3] = { { -24.0f + k * 0.09f, y1, 14.55f + w }, { -24.0f + k * 0.09f, y1, 14.55f - w }, { -23.91f + k * 0.09f, y0, 14.55f - w }, { -23.91f + k * 0.09f, y0, 14.55f + w } }, c[3] = { 1.15f, 0.45f + 0.3f * u, 0.12f + 0.14f * u };
            voxGlowQuad(q, c);
            float yy = y1 - 0.58f * u; cube(-23.9f + k * 0.09f + 0.03f, yy, 14.45f + 0.2f * hf(k, 1, 203), 0.05f, 1.2f, 1.0f, 0.5f);
        }
        for (int i = 0; i < 4; i++) { float t = fmodf(FR * 0.012f + hf(i, 1, 204), 1.0f); cube(-22.95f + 0.75f * hf(i, FR / 84 + i, 205), 0.05f, 14.3f + 0.7f * hf(i, FR / 84, 206), 0.02f + 0.045f * t, 1.2f, 0.75f, 0.25f); }     // bubbles
        for (int i = 0; i < (low ? 5 : 11); i++) { float t = fmodf(FR * 0.005f + hf(i, 1, 207), 1.0f), a = i * 1.7f + FR * 0.01f; cube(-23 + 1.9f * hf(i, 2, 207) + 0.15f * sinf(a), 0.3f + t * 3.2f, 9.6f + 5.6f * hf(i, 3, 207) + 0.15f * cosf(a), 0.022f * (1.2f - t), 1.15f, 0.7f - 0.4f * t, 0.2f); }
        break;
    }
    case 2: {
        for (int i = 0; i < (low ? 4 : 9); i++) { float t = fmodf(FR * 0.004f + hf(i, 1, 211), 1.0f); cube(-23.2f + 2.6f * hf(i, 2, 211) + 0.2f * sinf(FR * 0.02f + i), 3.0f - t * 3.0f, 9.4f + 6.2f * hf(i, 3, 211), 0.018f, 0.95f, 0.98f, 1.05f); }
        for (int i = 0; i < 3; i++) { float t = fmodf(FR * 0.008f + i / 3.0f, 1.0f); cube(-18.33f + 0.03f * sinf(FR * 0.05f + i * 2), 1.10f + t * 0.3f, AZ - 0.30f, 0.022f * (1 - t), 0.95f, 0.95f, 0.95f); }      // steam off the cocoa
        int sp = FR / 37; float c[3] = { 1.0f, 1.1f, 1.2f }; c3pSprite(MT_SPARK, -20.95f + 0.3f * (hf(sp, 1, 212) - 0.5f), 0.4f + 0.6f * hf(sp, 2, 212), 9.8f + 0.3f * (hf(sp, 3, 212) - 0.5f), 0.3f * sinf(FR % 37 / 37.0f * PI_), c);
        break;
    }
    case 3: {
        for (int i = 0; i < (low ? 6 : 13); i++) { float t = fmodf(FR * 0.003f + hf(i, 1, 221), 1.0f), f = sinf(t * PI_); cube(-24.5f + 4.0f * hf(i, 2, 221) + 0.25f * sinf(FR * 0.015f + i), 0.3f + t * 2.6f, 9.4f + 7.4f * hf(i, 3, 221) + 0.25f * cosf(FR * 0.013f + i), 0.022f * f, 0.6f, 1.05f, 0.8f); }
        for (int i = 0; i < 3; i++) { float t = fmodf(FR * 0.01f + hf(i, 4, 221), 1.0f); cube(-22.9f + 0.6f * hf(i, 5, 222), 0.05f + (t > 0.8f ? (t - 0.8f) * 0.5f : 0), 14.35f + 0.6f * hf(i, 6, 222), 0.015f + 0.025f * t, 0.5f, 0.95f, 0.8f); }
        break;
    }
    default: {
        float a = FR * 0.008f, y = 3.15f + 0.06f * sinf(FR * 0.02f), X = -24.75f, Z = 15.4f;
        VoxXf t = lean(X, y, Z, 0.6f, 0.32f, a);
        drawDyn(D_A, t); drawDyn(D_B, t);
        for (int k = 0; k < 2; k++) { float q = a * (k ? -1.7f : 1.3f) + k * 2.6f; drawDyn(D_C, at(X + cosf(q) * (1.55f + k * 0.1f), y + 0.4f * sinf(q + 0.8f), Z + sinf(q) * (1.55f + k * 0.1f))); }
        for (int i = 0; i < 4; i++) {                                       // stars bobbing over the shrine and the arch
            static const float SP[4][3] = { { -22.75f, 2.7f, 8.6f }, { -22.75f, 2.8f, 12.1f }, { -19.1f, 2.62f, 10.75f }, { -19.1f, 2.62f, 14.15f } };
            VoxXf q = atYaw(SP[i][0], SP[i][1] + 0.08f * sinf(FR * 0.03f + i * 1.6f), SP[i][2], 1.571f + FR * 0.02f + i);
            if (i < 2) drawDyn(D_D, q);
        }
        fire(-20.98f, 0.66f, 9.8f, 0.24f, 231, true);
        for (int i = 0; i < (low ? 5 : 11); i++) { float k = 0.5f + 0.5f * sinf(FR * 0.05f + i * 1.9f); cube(-23.3f + 2.7f * hf(i, 1, 232), 0.35f + 2.0f * hf(i, 2, 232) + 0.1f * sinf(FR * 0.02f + i), 9.4f + 6.2f * hf(i, 3, 232), 0.02f * k, 1.0f, 0.95f, 0.75f + 0.3f * (i & 1)); }
    }
    }
}

// ===================================================================
//  Where you, the trees and the pets can't go
// ===================================================================
bool petCorner3dSolid(int w, float x, float z) {
    static const float R[][4] = {                                            // x0, z0, x1, z1
        { -20.0f, AZ - 0.95f, -17.8f, AZ + 0.95f },                           // Willow, her seat and the counter
        { PC_PEN_X0 - 0.2f, PC_PEN_Z0 - 0.2f, PC_PEN_X1 + 0.2f, PC_PEN_Z1 + 0.2f },   // the pen
        { -20.1f, AZ - 1.75f, -19.5f, AZ - 1.15f }, { -20.1f, AZ + 1.15f, -19.5f, AZ + 1.75f },     // the arch's posts
        { -18.4f, 14.15f, -18.0f, 14.55f },                                   // the lamp post
        { -19.75f, 9.85f, -18.45f, 11.05f },                                  // what stands by the stall
        { -9.8f, 10.4f, -9.4f, 10.8f },                                       // the "PETS" signpost on the plaza
        { -24.5f, 7.6f, -23.0f, 9.2f },                                       // the end of the pets' house
    };
    for (unsigned i = 0; i < sizeof R / sizeof R[0]; i++) if (x >= R[i][0] && z >= R[i][1] && x <= R[i][2] && z <= R[i][3]) return true;
    if (w == 3 && (x + 18.1f) * (x + 18.1f) + (z - 15.3f) * (z - 15.3f) < 0.36f) return true;          // a clump of caps
    if (w == 4 && (x + 18.1f) * (x + 18.1f) + (z - 15.68f) * (z - 15.68f) < 0.12f) return true;        // crystals
    return x < -23.2f && z > 14.0f && z < 17.6f;                              // the tree / columns / caps / orrery behind the fence
}
bool petCorner3dKeepClear(float x, float z) {
    return (x >= -28.6f && x <= -16.3f && z >= 6.4f && z <= 18.8f) || (x >= -16.6f && x <= -9.0f && z >= 10.8f && z <= 14.1f);
}
// The ponds and props in the pens: x, z, how close a pet's middle gets
static const float OBS[5][5][3] = {
    { { -22.72f, 14.55f, 0.98f }, { -22.9f, 12.55f, 0.72f }, { -20.95f, 9.75f, 0.70f }, { -22.6f, 9.6f, 0.75f }, { -21.1f, 13.45f, 0.30f } },
    { { -22.75f, 14.6f, 1.02f }, { -21.15f, 9.95f, 0.92f }, { -22.95f, 12.85f, 0.70f }, { -23.0f, 9.4f, 0.4f } },
    { { -22.95f, 12.7f, 0.78f }, { -20.95f, 9.8f, 0.72f }, { -22.4f, 9.6f, 0.70f }, { -21.0f, 12.05f, 0.40f } },     // (they may skate on the pond)
    { { -22.75f, 14.6f, 1.00f }, { -22.95f, 12.75f, 0.74f }, { -20.95f, 9.75f, 0.76f }, { -21.2f, 11.75f, 0.52f } },
    { { -22.7f, 14.55f, 1.05f }, { -22.45f, 9.68f, 0.78f }, { -20.98f, 9.8f, 0.55f }, { -23.1f, 12.9f, 0.55f }, { -21.0f, 11.9f, 0.30f } },
};
bool petCorner3dFree(int w, float x, float z) {
    if (w < 0 || w > 4) w = 0;
    if (x < PC_PEN_X0 + 0.65f || x > PC_PEN_X1 - 0.6f || z < PC_PEN_Z0 + 0.7f || z > PC_PEN_Z1 - 0.55f) return false;
    for (int i = 0; i < 5 && OBS[w][i][2] > 0; i++) { float dx = x - OBS[w][i][0], dz = z - OBS[w][i][1]; if (dx * dx + dz * dz < OBS[w][i][2] * OBS[w][i][2]) return false; }
    return true;
}
void petCorner3dKeepOff(int w, float* x, float* z, float tx, float tz, float step) {
    if (w < 0 || w > 4) w = 0;
    for (int i = 0; i < 5 && OBS[w][i][2] > 0; i++) {
        const float* o = OBS[w][i];
        float dx = *x - o[0], dz = *z - o[1], d = sqrtf(dx * dx + dz * dz);
        if (d >= o[2]) continue;
        if (d < 0.01f) { dx = 0.01f; dz = 0; d = 0.01f; }
        dx /= d; dz /= d;
        float side = (tx - o[0]) * -dz + (tz - o[1]) * dx < 0 ? -1.0f : 1.0f;       // round it, the short way...
        float open = o[0] < (PC_PEN_X0 + PC_PEN_X1) * 0.5f ? 1.0f : -1.0f;             // ...unless that's between it and the fence
        if ((tx - o[0]) * dx + (tz - o[1]) * dz < 0 && dx * open < 0.5f) side = open * (dz < 0 ? 1.0f : -1.0f);
        float out = o[2] - d < step ? o[2] - d : step;                                // (never a jump)
        *x += dx * out - dz * side * step * 0.8f;
        *z += dz * out + dx * side * step * 0.8f;
    }
    *x = cl(*x, PC_PEN_X0 + 0.45f, PC_PEN_X1 - 0.45f);
    *z = cl(*z, PC_PEN_Z0 + 0.45f, PC_PEN_Z1 - 0.40f);
}
