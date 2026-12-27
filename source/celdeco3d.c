// The Celestial World's town decorations. See celdeco3d.h.
#include "celdeco3d.h"
#include "deco3d.h"
#include "mesh3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

static unsigned hs(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(int x, int y, int seed) {          // 0..1
    return (hs((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)seed * 83492791u) & 0xffffff) * (1.0f / 16777216.0f);
}
static int   wr(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// ===================================================================
//  Tiles: 2 texels a voxel, painted with a pixel-art eye (shapes of 2+
//  texels, a few single sparks). Gray ones take the part's color, the
//  marble and the two friezes carry their own.
// ===================================================================
enum { T_FLAT, T_CRYSTAL, T_ROCK, T_CLOUD, T_MOON, T_BARK, T_MARBLE, T_PHASES, T_CHART, NUM_T };
typedef struct { unsigned char x, y, w, h; } TileAt;    // in the misc atlas, from the top left
static const TileAt AT[NUM_T] = {
    { 0, 0, 0, 0 }, { 0, 64, 32, 64 }, { 32, 64, 32, 32 }, { 64, 64, 32, 32 }, { 96, 64, 32, 32 },
    { 32, 96, 32, 32 }, { 64, 96, 32, 32 }, { 96, 96, 32, 16 }, { 96, 112, 32, 16 },
};
static float tileAvg[NUM_T][3];

static float px[64][32][3];                       // the tile being painted (0..1)
static int   tw, th;
static void put(int x, int y, float r, float g, float b) { float* o = px[wr(y, th)][wr(x, tw)]; o[0] = cl(r); o[1] = cl(g); o[2] = cl(b); }
static void gray(int x, int y, float v) { put(x, y, v, v, v); }
static void mulp(int x, int y, float k) { float* o = px[wr(y, th)][wr(x, tw)]; for (int i = 0; i < 3; i++) o[i] = cl(o[i] * k); }
static float vn(float x, float y, int cx, int cy, int seed) {      // value noise, cx x cy cells, wraps round the tile
    float fx = x * cx / tw, fy = y * cy / th;
    int ix = (int)floorf(fx), iy = (int)floorf(fy);
    float u = fx - ix, v = fy - iy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = hf(wr(ix, cx), wr(iy, cy), seed), b = hf(wr(ix + 1, cx), wr(iy, cy), seed);
    float c = hf(wr(ix, cx), wr(iy + 1, cy), seed), d = hf(wr(ix + 1, cx), wr(iy + 1, cy), seed);
    return (a + (b - a) * u) * (1 - v) + (c + (d - c) * u) * v;
}
static float qz(float v, float s) { return floorf(v / s + 0.5f) * s; }
static float wd(float a, float b, float n) { float d = a - b; if (d > n * 0.5f) d -= n; if (d < -n * 0.5f) d += n; return d; }
static void star4(int x, int y, int r, float R, float G, float B) {   // a four-pointed star
    put(x, y, R, G, B);
    for (int i = 1; i <= r; i++) { put(x + i, y, R, G, B); put(x - i, y, R, G, B); put(x, y + i, R, G, B); put(x, y - i, R, G, B); }
}
static void craters(int n, int seed, float rMin, float rMax, float deep, float rim) {
    for (int i = 0; i < n; i++) {
        float cx = hf(i, 0, seed) * tw, cy = hf(i, 1, seed) * th, r = rMin + (rMax - rMin) * hf(i, 2, seed);
        for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
            float dx = wd(x + 0.5f, cx, tw), dy = wd(y + 0.5f, cy, th), d = sqrtf(dx * dx + dy * dy);
            if (d < r) mulp(x, y, dx + dy < -r * 0.35f ? deep * 0.86f : deep);           // the bowl, darkest under the lit rim
            else if (d < r + 1.1f) mulp(x, y, dx + dy > 0 ? rim : 0.94f);                 // the far lip catches the light
        }
    }
}
static void paintTile(int t) {
    tw = AT[t].w; th = AT[t].h;
    switch (t) {
    case T_CRYSTAL:              // a cut face: a lit bevel, a ridge, a shaded side, slanted fractures, sparks deep inside
        for (int y = 0; y < 64; y++) for (int x = 0; x < 32; x++) {
            int ridge = 15 + (y > 40 ? 1 : 0) - (y < 14 ? 1 : 0);
            float v = x < ridge ? 0.86f : 0.66f;
            if (x == ridge || x == ridge + 1) v = 1.0f;
            float slope = (x < ridge ? x : 2 * ridge - x) * 0.7f + y;                     // facets meeting at the ridge
            int band = (int)floorf(slope / 13.0f);
            v += 0.10f * (hf(band, x < ridge, 3) - 0.5f) * 2.0f;
            if (slope - band * 13.0f < 1.0f) v += 0.16f;                                 // a facet's bright edge
            else if (slope - band * 13.0f < 2.0f) v -= 0.10f;
            v += 0.05f * (vn(x, y, 4, 8, 5) - 0.5f);
            gray(x, y, qz(v, 0.04f));
        }
        for (int i = 0; i < 5; i++) {                                                    // fractures
            int x0 = 5 + (int)(hf(i, 0, 9) * 20), y0 = 4 + (int)(hf(i, 1, 9) * 52), len = 4 + (int)(hf(i, 2, 9) * 5);
            for (int k = 0; k < len; k++) { gray(x0 + k / 2, wr(y0 + k, 64), 1.0f); mulp(x0 + k / 2 + 1, y0 + k, 0.84f); }
        }
        for (int i = 0; i < 6; i++) star4(8 + (int)(hf(i, 3, 9) * 16), 5 + i * 10, i % 3 == 0, 1, 1, 1);
        break;
    case T_ROCK:                 // meteor iron: blocky plates, pits, a few flecks of star metal
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            float n = 0.6f * vn(x, y, 4, 4, 11) + 0.4f * vn(x, y, 8, 8, 12);
            gray(x, y, qz(0.56f + 0.42f * n, 0.07f));
        }
        craters(9, 13, 1.4f, 4.2f, 0.72f, 1.32f);
        for (int i = 0; i < 7; i++) { int x = (int)(hf(i, 4, 14) * 32), y = (int)(hf(i, 5, 14) * 32); gray(x, y, 1); if (i < 3) gray(x + 1, y, 1); }
        break;
    case T_CLOUD: {              // a crown of soft round puffs, lit from above, with stars caught in it
        float bx[14], by[14], br[14];
        for (int i = 0; i < 14; i++) { bx[i] = hf(i, 0, 21) * 32; by[i] = (i + hf(i, 1, 21)) * 32 / 14; br[i] = 4.5f + 3.0f * hf(i, 2, 21); }
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            float v = 0.55f;
            for (int i = 0; i < 14; i++) {                                               // (lower puffs overlap the ones above)
                float dx = wd(x + 0.5f, bx[i], 32), dy = wd(y + 0.5f, by[i], 32), d = sqrtf(dx * dx + dy * dy) / br[i];
                if (d < 1) v = 0.80f - 0.24f * (dy / br[i]) - (d > 0.86f ? 0.12f : 0) + (d < 0.45f && dy < 0 ? 0.08f : 0);
            }
            gray(x, y, qz(v, 0.06f));
        }
        for (int i = 0; i < 9; i++) star4((int)(hf(i, 3, 22) * 32), (int)(hf(i, 4, 22) * 32), i < 3, 1, 1, 1);
        break;
    }
    case T_MOON:                 // pearl with seas and craters
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            float n = vn(x, y, 3, 3, 31), v = 0.93f - (n > 0.58f ? 0.13f : 0) - 0.05f * vn(x, y, 8, 8, 32);
            gray(x, y, qz(v, 0.03f));
        }
        craters(8, 33, 1.5f, 4.0f, 0.84f, 1.12f);
        break;
    case T_BARK:                 // twisting cords with beads of light running up between them
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            int s = wr(x + y / 2 + (int)(1.8f * vn(x, y, 4, 4, 41)), 8);
            static const float P[8] = { 0.46f, 0.66f, 0.84f, 0.96f, 0.86f, 0.78f, 0.68f, 0.56f };
            gray(x, y, qz(P[s] + 0.08f * (hf(x / 2, y / 3, 42) - 0.5f), 0.04f));
            if (s == 0 && hf(x / 3, y / 2, 43) > 0.72f) gray(x, y, 1.0f);
        }
        break;
    case T_MARBLE:               // midnight marble: violet drifts, stars, a thin vein of gold
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            float n = 0.65f * vn(x, y, 3, 3, 51) + 0.35f * vn(x, y, 8, 8, 52), k = qz(n, 0.09f);
            put(x, y, 0.23f + 0.30f * k, 0.19f + 0.22f * k, 0.44f + 0.36f * k);
            float vein = fabsf(vn(x, y, 4, 4, 53) - 0.5f);
            if (vein < 0.022f) put(x, y, 0.95f, 0.76f, 0.40f);
        }
        for (int i = 0; i < 9; i++) star4((int)(hf(i, 0, 54) * 32), (int)(hf(i, 1, 54) * 32), i < 2, 0.92f, 0.94f, 1);
        break;
    case T_PHASES: case T_CHART: // carved bands: the moon's phases / a constellation, between gold rails
        for (int y = 0; y < 16; y++) for (int x = 0; x < 32; x++) {
            float k = qz(vn(x, y, 4, 2, 61), 0.15f);
            put(x, y, 0.15f + 0.07f * k, 0.12f + 0.05f * k, 0.32f + 0.12f * k);
            if (y < 2 || y > 13) put(x, y, y == 0 || y == 14 ? 1.0f : 0.80f, y == 0 || y == 14 ? 0.86f : 0.58f, y == 0 || y == 14 ? 0.52f : 0.26f);
        }
        if (t == T_PHASES) {
            for (int m = 0; m < 4; m++) for (int y = -3; y < 3; y++) for (int x = -3; x < 3; x++) {
                float dx = x + 0.5f, dy = y + 0.5f, off = m == 0 ? -9 : m == 1 ? -2.2f : m == 2 ? 9 : 2.2f;
                if (dx * dx + dy * dy > 9.5f) continue;
                bool dark = m != 0 && m != 2 ? (dx - off) * (dx - off) + dy * dy < 8.5f : m == 2;
                if (dark) put(4 + m * 8 + x, 8 + y, 0.32f, 0.27f, 0.55f); else put(4 + m * 8 + x, 8 + y, 1.0f, 0.95f, 0.80f);
            }
        } else {
            static const signed char S[7][2] = { { 2, 10 }, { 7, 5 }, { 13, 8 }, { 18, 4 }, { 22, 10 }, { 27, 7 }, { 34, 10 } };
            for (int i = 0; i < 6; i++) for (int k = 0; k <= 16; k++)
                put(S[i][0] + (S[i + 1][0] - S[i][0]) * k / 16, S[i][1] + (S[i + 1][1] - S[i][1]) * k / 16, 0.40f, 0.44f, 0.80f);
            for (int i = 0; i < 6; i++) star4(S[i][0], S[i][1], 1, 0.80f, 0.95f, 1);
        }
        break;
    }
}
void celDecoTiles(uint32_t* atlas) {
    static uint32_t cache[64 * 128];              // (the atlas is painted again for every world)
    static bool ready;
    if (!ready) {
        tileAvg[T_FLAT][0] = tileAvg[T_FLAT][1] = tileAvg[T_FLAT][2] = 1;
        for (int t = 1; t < NUM_T; t++) {
            paintTile(t);
            float s[3] = { 0, 0, 0 };
            for (int y = 0; y < th; y++) for (int x = 0; x < tw; x++) {
                const float* c = px[y][x];
                for (int i = 0; i < 3; i++) s[i] += c[i];
                cache[(AT[t].y - 64 + y) * 128 + AT[t].x + x] =
                    ((uint32_t)(c[0] * 255) << 24) | ((uint32_t)(c[1] * 255) << 16) | ((uint32_t)(c[2] * 255) << 8) | 255u;
            }
            for (int i = 0; i < 3; i++) tileAvg[t][i] = s[i] / (tw * th);
        }
        ready = true;
    }
    for (int y = 0; y < 64; y++) memcpy(&atlas[(64 + y) * TX_MISC_SIZE], &cache[y * 128], sizeof(uint32_t) * 128);
}

// ===================================================================
//  Inks: what a voxel is made of
// ===================================================================
// How it takes the light
enum { L_LIT, L_GEM, L_MOON, L_GLOW, L_STAR0, L_STAR1, L_STAR2, NUM_L };     // (= mesh3d.h's kinds for placed models)
_Static_assert(L_LIT == MESH_MK_LIT && L_GLOW == MESH_MK_GLOW && NUM_L <= MESH_MK_KINDS, "placed models' kinds of light");
//  GEM: softer shadows by day, lights itself at night (breathing slowly). MOON: the same, paler.
//  GLOW: always lights itself. STAR0..2: glows and twinkles, each in its own time.
typedef struct { unsigned char lo[3], hi[3], tile, light; } Ink;    // the color runs lo -> hi up the part
#define MAX_INK 16
static Ink inks[MAX_INK];
static int nInk;
static int ink(int lo, int hi, int tile, int light) {               // 0xRRGGBB
    if (nInk >= MAX_INK) return MAX_INK - 1;
    Ink* k = &inks[nInk];
    k->lo[0] = lo >> 16; k->lo[1] = lo >> 8 & 255; k->lo[2] = lo & 255;
    k->hi[0] = hi >> 16; k->hi[1] = hi >> 8 & 255; k->hi[2] = hi & 255;
    k->tile = tile; k->light = light;
    return nInk++;
}
#define C_GOLD   0xeebc58
#define C_GOLDLO 0xb87c30

// ===================================================================
//  Models: parts, each a voxel grid with its own transform
// ===================================================================
// One face: corner p (in voxels), w along the axis after the one it faces, h along the next (vox3d.h VoxQuad)
typedef struct { float p[3], w, h; unsigned char rgb[4][3], uv[4], light, tile; } CQ;
// A face's colors and tile, ready to use: two corners of the tile (0 = the lowest on both its axes, 2 = the highest)
typedef struct { float rgb[4][3], uv[4]; unsigned char light, tile, zFace, plain; } Skin;      // plain: all four corners alike
static void skinOf(Skin* k, const CQ* q, int axis) {
    const float in = 0.04f / TX_MISC_SIZE, px1 = 1.0f / TX_MISC_SIZE;
    int most = 0;
    for (int i = 0; i < 4; i++) for (int e = 0; e < 3; e++) {
        int d = (int)q->rgb[i][e] - q->rgb[0][e];
        if (d < 0) d = -d;
        if (d > most) most = d;
        k->rgb[i][e] = q->rgb[i][e] / 255.0f;
    }
    k->uv[0] = q->uv[0] * px1 + in; k->uv[1] = 1.0f - q->uv[1] * px1 + in;
    k->uv[2] = q->uv[2] * px1 - in; k->uv[3] = 1.0f - q->uv[3] * px1 - in;
    k->light = q->light; k->tile = q->tile; k->zFace = axis == 2; k->plain = most < 6;
}
typedef struct { int q0; short n[6]; } Faces;                     // per direction (nearest the grid's origin first)
enum { A_NONE, A_HOVER, A_ORBIT, A_SWAY };
typedef struct { Faces f[3]; VoxXf xf, grid; unsigned char anim; int skin[3]; float a0, a1, a2; } Part;   // xf: where it stands; grid: voxels -> the part's own space
#define MAX_CQ 6600
#define MAX_PART 100
static CQ    cq[MAX_CQ];
static int   nCq;
static Part  parts[MAX_PART];
#define MAX_SKIN 700
static Skin  skins[MAX_SKIN];                                    // of the parts that move (P->skin[lod] on)
static int   nSkin;
static int   nPart;
static void moves(Part* P, int anim, float a0, float a1, float a2) {
    for (int l = 0; l < 3; l++) {
        const Faces* F = &P->f[l];
        const CQ* q = &cq[F->q0];
        if (l && F->q0 == P->f[l - 1].q0) { P->skin[l] = P->skin[l - 1]; continue; }
        P->skin[l] = nSkin;
        for (int d = 0; d < 6; d++) for (int i = 0; i < F->n[d]; i++, q++) {
            if (nSkin >= MAX_SKIN) return;                          // (no room: it stays put)
            skinOf(&skins[nSkin++], q, d >> 1);
        }
    }
    P->anim = anim; P->a0 = a0; P->a1 = a1; P->a2 = a2;
}
static struct { int p0, n; float half, height; } MOD[DECO_CEL_END];   // parts [p0, p0 + n)
static int   gw, gh, gd;

static void grid(int w, int h, int d) { gw = w; gh = h; gd = d; voxBegin(w, h, d); nInk = 1; }

// The corner's shade from the voxels round it: darker in a nook
static float nook(const VoxQuad* q, const float c[3], int s) {
    int a = q->dir >> 1, u = (a + 1) % 3, v = (a + 2) % 3, n = 0;
    int at[3];
    at[a] = (int)c[a] / s - (q->dir & 1 ? 1 : 0);
    for (int i = -1; i <= 0; i++) for (int j = -1; j <= 0; j++) {
        at[u] = (int)c[u] / s + i; at[v] = (int)c[v] / s + j;
        n += voxGet(at[0], at[1], at[2]) != 0;
    }
    static const float K[5] = { 1.0f, 0.86f, 0.74f, 0.64f, 0.6f };
    return K[n];
}
// Meshes the grid into a part whose voxel (ox, oy, oz) sits at xf's origin
static Part* part(const VoxXf* xf, float vs, float ox, float oy, float oz) {
    static VoxQuad tmp[900];
    if (nPart >= MAX_PART) return &parts[MAX_PART - 1];
    Part* P = &parts[nPart++];
    memset(P, 0, sizeof *P);
    P->xf = *xf;
    voxXfIdent(&P->grid); voxXfScale(&P->grid, vs); voxXfTrans(&P->grid, -ox, -oy, -oz);
    int w = gw, h = gh, d = gd, full = 0;
    float H = (float)gh, cx = gw * 0.5f, cz = gd * 0.5f;
    for (int lod = 0; lod < 3; lod++) {
        VoxMesh m = { tmp, 0, 900 };
        int s = 1 << lod;
        if (lod) voxHalve(&w, &h, &d);
        voxMeshCell(16, NULL);                                    // no face crosses the edge of a repeating tile
        voxMesh(&m, 0, 0, 0, (float)s);
        voxMeshCell(0, NULL);
        if (lod && m.n * 8 < full) { P->f[lod] = P->f[lod - 1]; continue; }     // (thin parts vanish when halved)
        if (!lod) full = m.n;
        P->f[lod].q0 = nCq;
        for (int i = 0; i < m.n && nCq < MAX_CQ; i++) {
            const VoxQuad* q = &tmp[i];
            const Ink* k = &inks[q->col < nInk ? q->col : 0];
            const TileAt* t = &AT[k->tile];
            CQ* o = &cq[nCq++];
            P->f[lod].n[q->dir]++;
            memcpy(o->p, q->p, sizeof o->p);
            o->w = q->w; o->h = q->h; o->light = k->light; o->tile = k->tile;
            float c[4][3], jit = 1.0f - 0.06f * hf(i, q->dir, 71);
            voxCorners(q, c);
            for (int j = 0; j < 4; j++) {
                float f = cl(c[j][1] / H), sh = jit * (k->light >= L_GLOW ? 1.0f : nook(q, c[j], s));
                if (k->light == L_GEM) sh = 0.5f + 0.5f * sh;            // light runs through a crystal
                if (k->light == L_GEM) f = cl(f * 1.12f), f = f * f * (3 - 2 * f);
                for (int e = 0; e < 3; e++) o->rgb[j][e] = (unsigned char)((k->lo[e] + (k->hi[e] - k->lo[e]) * f) * sh);
            }
            if (!k->tile) continue;
            // the face's two axes on the tile: across (x or z), up (y; z on the flat faces)
            int a = q->dir >> 1, U = a == 0 ? 2 : 0, V = a == 1 ? 2 : 1;
            for (int j = 0; j < 4; j += 2) {                      // corners 0 and 2 are opposite, 0 the lowest
                float x = c[j][U], y = c[j][V], uu, vv;
                if (k->tile == T_CRYSTAL) {                         // stretched over the whole crystal, its ridge in the middle
                    uu = 16 + (x - (U ? cz : cx)) * (a == 1 ? 0.8f : 2); vv = a == 1 ? 32 - (y - cz) * 2 : 64 - y * 64 / H;
                    if (a == 1) uu -= 8;                               // (flat tops: the bright side of the ridge)
                } else {
                    float bx = floorf((c[0][U] + 0.01f) / 16) * 16, by = floorf((c[0][V] + 0.01f) / 16) * 16;
                    uu = (x - bx) * 2; vv = t->h - (y - by) * 2;
                }
                uu = uu < 0 ? 0 : uu > t->w ? t->w : uu; vv = vv < 0 ? 0 : vv > t->h ? t->h : vv;
                o->uv[j] = (unsigned char)(t->x + uu); o->uv[j + 1] = (unsigned char)(t->y + vv);
            }
        }
    }
    return P;
}
static VoxXf at(float x, float y, float z) { VoxXf t; voxXfIdent(&t); voxXfTrans(&t, x, y, z); return t; }
static VoxXf lean(float x, float y, float z, float dir, float tilt, float spin) {     // leans over toward dir (radians)
    VoxXf t = at(x, y, z);
    voxXfRotY(&t, -dir); voxXfRotZ(&t, -tilt); voxXfRotY(&t, spin);
    return t;
}

// ---- shapes ----
static void slab(int r2, int cut, int y0, int y1, int c) {        // an eight-sided block, r2 wide, its corners cut in steps of 2
    int x0 = (gw - r2) / 2, z0 = (gd - r2) / 2;
    for (int z = 0; z < r2; z++) for (int x = 0; x < r2; x++) {
        int ex = x < r2 - 1 - x ? x : r2 - 1 - x, ez = z < r2 - 1 - z ? z : r2 - 1 - z;
        if ((ex & ~1) + (ez & ~1) < cut) continue;
        for (int y = y0; y < y1; y++) voxSet(x0 + x, y, z0 + z, c);
    }
}
static void ball(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
        if (dx * dx + dy * dy + dz * dz <= 1.0f) voxSet(x, y, z, c);
    }
}
// A crystal w voxels wide and H tall whose point is cut in tip steps (a little lopsided, like a real
// one); foot > 0: it narrows to a point below too, over that many voxels
static Part* crystal(VoxXf xf, float vs, int w, int H, int tipH, int foot, int lo, int hi, float sink) {
    grid(w, H, w);
    int c = ink(lo, hi, T_CRYSTAL, L_GEM), n = (w + 1) / 2;
    for (int y = 0; y < H; y++) {
        int i = 0, j = 0;
        if (y >= H - tipH) i = 1 + (y - (H - tipH)) * (n - 1) / tipH;
        if (y < foot) i = (foot - y) * (n - 1) / foot;
        j = i > 1 && w > 4 ? i - 1 : i;                              // two sides slope later than the others
        for (int z = j; z < w - i; z++) for (int x = i; x < w - j; x++) voxSet(x, y, z, c);
        if (i == 0 && w >= 6) { voxSet(0, y, 0, 0); voxSet(w - 1, y, 0, 0); voxSet(0, y, w - 1, 0); voxSet(w - 1, y, w - 1, 0); }
    }
    return part(&xf, vs, w * 0.5f, sink / vs, w * 0.5f);
}
// A little star, 5 voxels across (glows, twinkling in its own time), on `thread` voxels of thread
static void star(VoxXf xf, float vs, int color, int light, int thread) {
    grid(5, 5 + thread, 3);
    int c = ink(color, color, T_FLAT, light);
    voxBox(2, 5, 1, 3, 5 + thread, 2, ink(0xc8b8ff, 0xc8b8ff, T_FLAT, L_MOON));
    voxBox(2, 0, 1, 3, 5, 2, c); voxBox(0, 2, 1, 5, 3, 2, c);
    part(&xf, vs, 2.5f, thread ? 5 + thread : 2.5f, 1.5f);
}
static void post(VoxXf xf, float vs, int w, int H, int lo, int hi, int tile, int light) {     // a square beam
    grid(w, H, w);
    voxBox(0, 0, 0, w, H, w, ink(lo, hi, tile, light));
    part(&xf, vs, w * 0.5f, 0, w * 0.5f);
}
// A boulder: an ellipsoid in 2-voxel blocks with a few knocked off
static void boulder(float cx, float cy, float cz, float rx, float ry, float rz, int c, int seed) {
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float dx = ((x & ~1) + 1 - cx) / rx, dy = ((y & ~1) + 1 - cy) / ry, dz = ((z & ~1) + 1 - cz) / rz;
        if (dx * dx + dy * dy + dz * dz <= 1.0f - 0.22f * (hf(x / 4 + y / 4 * 7, z / 4, seed) > 0.6f)) voxSet(x, y, z, c);
    }
}

// ---- the models ----
#ifdef DECO_STATS
#include <stdio.h>
void celDecoStats(void) {
    for (int k = 0; k < DECO_CEL_END; k++) {
        int n[3] = { 0, 0, 0 };
        for (int i = MOD[k].p0; i < MOD[k].p0 + MOD[k].n; i++) for (int l = 0; l < 3; l++) for (int d = 0; d < 6; d++) n[l] += parts[i].f[l].n[d];
        printf("  cel %d: %d / %d / %d quads, %d parts\n", k, n[0], n[1], n[2], MOD[k].n);
    }
    for (int i = 0; i < nPart; i++) { int n = 0; for (int d = 0; d < 6; d++) n += parts[i].f[0].n[d]; printf("%d ", n); }
    printf("  total %d quads, %d parts, %d skins\n", nCq, nPart, nSkin);
}
#endif
static void open_(int model) { MOD[model].p0 = nPart; }
static void close_(int model, float half, float height) { MOD[model].n = nPart - MOD[model].p0; MOD[model].half = half; MOD[model].height = height; }

static void shrine(void) {
    const float V = 0.07f;
    VoxXf t = at(0, 0, 0);
    grid(20, 13, 20);
    {
        int marble = ink(0xffffff, 0xffffff, T_MARBLE, L_LIT), band = ink(0xffffff, 0xffffff, T_PHASES, L_MOON);
        int gold = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON), pool = ink(0x7fe8ff, 0x9ff2ff, T_FLAT, L_STAR0);
        slab(16, 4, 0, 8, band);                                  // the carved band (it starts at the ground: the tile's first row)
        slab(20, 2, 0, 2, marble);                                // the step round it
        slab(18, 4, 8, 10, marble); slab(18, 4, 10, 11, gold);    // the top, with a gold lip round a pool of light
        slab(14, 4, 10, 11, pool);
    }
    part(&t, V, 10, 0, 10);
    Part* c = crystal(at(0, 1.62f, 0), V, 9, 22, 8, 7, 0x7a2fe0, 0x9ff6ff, 0.77f);
    moves(c, A_HOVER, 0.012f, 0.07f, 0);
    grid(24, 2, 24);                                              // the gold ring, tipped over
    {
        int gold = ink(C_GOLD, C_GOLD, T_FLAT, L_MOON);
        for (int z = 0; z < 24; z++) for (int x = 0; x < 24; x++) {
            float dx = (x & ~1) + 1 - 12, dz = (z & ~1) + 1 - 12, d = dx * dx + dz * dz;
            if (d < 11.6f * 11.6f && d > 9.2f * 9.2f) voxBox(x, 0, z, x + 1, 1, z + 1, gold);
        }
    }
    VoxXf r = at(0, 1.62f, 0);
    voxXfRotZ(&r, 0.38f);
    part(&r, V, 12, 0.5f, 12);
    for (int k = 0; k < 2; k++) {                                 // two moons riding it
        grid(4, 4, 4);
        int m = k ? ink(0xff8fd0, 0xffd0f0, T_FLAT, L_MOON) : ink(0xc8d4ff, 0xffffff, T_MOON, L_MOON);
        voxBox(0, 1, 1, 4, 3, 3, m); voxBox(1, 0, 1, 3, 4, 3, m); voxBox(1, 1, 0, 3, 3, 4, m);
        Part* o = part(&r, V, 2, 2, 2);
        moves(o, A_ORBIT, 0.02f, 10.8f * V, k * (float)M_PI);
    }
    crystal(lean(0.60f, 0, 0.36f, 0.6f, 0.38f, 0.3f), V, 4, 9, 4, 0, 0xb03cd8, 0xffb4ee, 0.05f);     // a few growing at its foot
    crystal(lean(-0.52f, 0, 0.52f, 2.3f, 0.30f, 0.8f), V, 4, 11, 4, 0, 0x4a48e0, 0x9ff6ff, 0.05f);
    close_(DECO_PROP0, 0.95f, 2.6f);
}

static void moonLantern(void) {
    const float V = 0.08f;
    VoxXf t = at(0, 0, 0);
    grid(14, 12, 14);
    {
        int marble = ink(0xffffff, 0xffffff, T_MARBLE, L_LIT), gold = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON);
        int band = ink(0xffffff, 0xffffff, T_CHART, L_MOON);
        slab(8, 2, 0, 8, band);
        slab(12, 2, 0, 2, marble);
        slab(10, 2, 8, 10, gold);
    }
    part(&t, V, 7, 0, 7);
    grid(22, 22, 4);                                              // the crescent
    {
        int moon = ink(0xffc458, 0xffffff, T_MOON, L_MOON), rim = ink(0xffc850, 0xfff0b8, T_FLAT, L_MOON);
        for (int y = 0; y < 22; y++) for (int x = 0; x < 22; x++) {
            float dx = x + 0.5f - 11, dy = y + 0.5f - 11, ix = dx - 3.8f, iy = dy - 2.6f;
            float d = sqrtf(dx * dx + dy * dy), in = sqrtf(ix * ix + iy * iy);
            if (d > 11 || in < 8.6f) continue;
            bool edge = in < 9.7f;
            voxBox(x, y, edge ? 1 : 0, x + 1, y + 1, edge ? 3 : 4, edge ? rim : moon);
        }
    }
    t = at(0, 0.80f, 0);
    part(&t, 0.095f, 11, 0.6f, 2);
    grid(9, 14, 5);                                               // the star on its chain, hanging from the top horn
    {
        int chain = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON), s = ink(0xffc850, 0xfff0a0, T_FLAT, L_STAR1), c = ink(0xffffff, 0xffffff, T_FLAT, L_STAR1);
        voxBox(4, 9, 2, 5, 14, 3, chain);
        voxBox(4, 0, 2, 5, 9, 3, s); voxBox(0, 4, 2, 9, 5, 3, s);
        voxBox(3, 2, 1, 6, 7, 4, s); voxBox(2, 3, 1, 7, 6, 4, s); voxBox(3, 3, 0, 6, 6, 5, c);
    }
    t = at(0.07f, 2.80f, 0);
    Part* s = part(&t, V, 4.5f, 14, 2.5f);
    moves(s, A_SWAY, 0.045f, 0.09f, 0);
    crystal(lean(-0.42f, 0, 0.36f, 2.5f, 0.42f, 0.5f), V, 4, 9, 4, 0, 0x4a48e0, 0x9ff6ff, 0.05f);
    crystal(lean(0.46f, 0, -0.30f, -0.6f, 0.36f, 0.2f), V, 3, 7, 3, 0, 0xb03cd8, 0xffb4ee, 0.05f);
    close_(DECO_PROP1, 1.1f, 2.95f);
}

static void geode(void) {                                         // half a meteorite, its cut face (+x) tipped up to show the crystals inside
    const float V = 0.09f;
    grid(14, 20, 22);
    {
        int rock = ink(0x8264dc, 0xd0b8ff, T_ROCK, L_LIT), rind = ink(0x9c4cac, 0xcc80cc, T_FLAT, L_GEM);
        int band = ink(0x4a90d8, 0x74c8e8, T_FLAT, L_GEM), deep = ink(0x6a1cb0, 0xa038d0, T_FLAT, L_GEM);
        for (int y = 0; y < 20; y++) for (int z = 0; z < 22; z++) for (int x = 0; x < 14; x++) {
            float dx = ((x & ~1) + 1 - 14) / 12.0f, dy = ((y & ~1) + 1 - 10) / 9.8f, dz = ((z & ~1) + 1 - 11) / 10.8f;
            float r = sqrtf(dy * dy + dz * dz), d = sqrtf(dx * dx + r * r);
            if (d > 1.0f || (d > 0.90f && hf(x / 4, y / 4 * 9 + z / 4, 83) > 0.72f)) continue;
            int c = d > 0.80f ? rock : x < 10 ? (d < 0.70f ? deep : rock) : d > 0.68f ? rind : d > 0.58f ? band : deep;
            if (x >= 9 && r < 0.56f) continue;                       // the hollow
            voxSet(x, y, z, c);
        }
    }
    VoxXf t = at(-0.10f, 0.62f, 0);
    voxXfRotZ(&t, 0.42f);
    part(&t, V, 9, 9, 11);
    static const struct { float x, y, z, dir, tilt; int w, h, lo, hi; } CR[8] = {
        { 0.02f, 0.62f, 0.00f, 0.0f, 0.95f, 5, 15, 0x9a2ee8, 0xff9cf0 }, { 0.05f, 0.75f, -0.24f, -0.5f, 0.70f, 4, 11, 0x4a50f0, 0x8cecff },
        { 0.05f, 0.72f, 0.26f, 0.6f, 0.75f, 4, 11, 0xd83cc0, 0xffa8e0 }, { 0.10f, 0.42f, 0.16f, 0.5f, 1.20f, 4, 9, 0x4a50f0, 0x8cecff },
        { 0.10f, 0.46f, -0.18f, -0.6f, 1.25f, 3, 8, 0xd83cc0, 0xffa8e0 }, { -0.02f, 0.90f, 0.04f, 0.2f, 0.45f, 3, 9, 0x7a40f0, 0xc8b0ff },
        { -0.72f, 0.62f, 0.30f, 2.7f, 0.90f, 4, 9, 0x4a50f0, 0x8cecff }, { -0.62f, 0.50f, -0.42f, -2.5f, 1.05f, 3, 7, 0xd83cc0, 0xffa8e0 },   // (and through the back)
    };
    for (int i = 0; i < 8; i++)
        crystal(lean(CR[i].x, CR[i].y, CR[i].z, CR[i].dir, CR[i].tilt, i * 0.7f), V, CR[i].w, CR[i].h, CR[i].w, 0, CR[i].lo, CR[i].hi, 0.05f);
    static const float ST[4][4] = { { 0.98f, 0.62f, 0.4f, 3 }, { 0.90f, -0.74f, 1.1f, 2 }, { -0.35f, 1.15f, 0.2f, 3 }, { -0.95f, -0.72f, 0.8f, 3 } };
    for (int i = 0; i < 4; i++) {                                  // pieces it threw out
        VoxXf p = lean(ST[i][0], -0.03f, ST[i][1], ST[i][2] * 3, 0.25f, ST[i][2]);
        post(p, V, (int)ST[i][3], (int)ST[i][3], 0x8264dc, 0xc8b4ff, T_ROCK, L_LIT);
    }
    close_(DECO_PROP2, 1.25f, 1.55f);
}

// The background's crystals and rock: deep violet at the foot, lit where they catch the galaxy (V1.8.3)
#define C_ROCKLO 0x3a2888
#define C_ROCKHI 0x9c7ef0
#define C_VIOLET 0x2c0e80, 0xc684ff
#define C_INDIGO 0x1a1c84, 0x7cc4ff
#define C_ROSE   0x5a0c88, 0xff86e4

static void crystalTree(void) {                                   // the great spire: its tip has broken free and floats over it
    grid(18, 6, 18);
    boulder(9, 0, 9, 9, 6, 9, ink(C_ROCKLO, C_ROCKHI, T_ROCK, L_LIT), 91);
    VoxXf t = at(0, -0.05f, 0);
    part(&t, 0.21f, 9, 0, 9);
    static const struct { float x, z, dir, tilt; int w, h, tip, lo, hi; } CR[6] = {
        { 0.00f,  0.00f, 0.4f, 0.05f, 9, 29, 9, C_VIOLET }, { 0.75f,  0.30f, 0.4f, 0.26f, 6, 24, 9, C_INDIGO },
        { -0.65f, 0.55f, 2.4f, 0.30f, 6, 19, 8, C_ROSE }, { -0.35f, -0.80f, -2.0f, 0.24f, 5, 24, 9, C_VIOLET },
        { 0.70f, -0.65f, -0.8f, 0.48f, 4, 15, 6, C_ROSE }, { -1.05f, -0.15f, 3.2f, 0.62f, 4, 12, 5, C_INDIGO },
    };
    for (int i = 0; i < 6; i++)
        crystal(lean(CR[i].x, 0.5f, CR[i].z, CR[i].dir, CR[i].tilt, 0.3f + i * 0.5f), 0.20f, CR[i].w, CR[i].h, CR[i].tip, 0, CR[i].lo, CR[i].hi, 0.2f);
    crystal(lean(0.35f, 6.75f, 0.12f, 0.4f, 0.12f, 1.0f), 0.17f, 6, 15, 8, 5, 0x9a4cf0, 0xffd8ff, 0);     // the tip, and the bits that broke off with it
    crystal(lean(-0.75f, 6.35f, 0.35f, 2.6f, 0.5f, 0.2f), 0.13f, 4, 8, 4, 3, C_ROSE, 0);
    crystal(lean(1.15f, 5.95f, -0.45f, -0.6f, 0.6f, 0.7f), 0.11f, 4, 7, 3, 3, C_INDIGO, 0);
    close_(DECO_TREE_BIG, 2.7f, 9.4f);
}

// A spiral galaxy, two arms round a bright heart, n voxels across (in 2-voxel blocks)
static void spiral(int n, int heart, int inner, int arm, int tip) {
    float c = n * 0.5f;
    for (int z = 0; z < n; z++) for (int x = 0; x < n; x++) {
        float dx = (x & ~1) + 1 - c, dz = (z & ~1) + 1 - c, r = sqrtf(dx * dx + dz * dz), k = r / c;
        if (k > 1.02f) continue;
        float wind = cosf(2 * (atan2f(dz, dx) - 2.1f * logf(k + 0.12f)));
        if (k > 0.36f && wind < (k > 0.8f ? 0.45f : 0.0f)) continue;
        voxBox(x, 1, z, x + 1, k < 0.36f ? 3 : 2, z + 1, k < 0.36f ? inner : k < 0.74f ? arm : tip);
    }
    voxBox((int)c - 2, 0, (int)c - 2, (int)c + 2, 4, (int)c + 2, heart);
}
static void starTree(void) {                                      // a bent trunk that holds up a galaxy, clouds of it on the branches
    const int lo = 0x3a2688, mid = 0x6a4cc4, hi = 0xa884f0;
    grid(8, 3, 8);
    slab(8, 2, 0, 2, ink(lo, lo, T_BARK, L_LIT)); slab(6, 2, 2, 3, 1);
    VoxXf t = at(0, 0, 0);
    part(&t, 0.13f, 4, 0, 4);
    post(lean(0, 0.1f, 0, 0.3f, 0.16f, 0.4f), 0.13f, 4, 15, lo, mid, T_BARK, L_LIT);                         // the trunk, in three bends
    post(lean(0.28f, 1.95f, 0.09f, 3.3f, 0.26f, 0.9f), 0.12f, 3, 17, mid, hi, T_BARK, L_LIT);
    post(lean(0.26f, 2.0f, 0.09f, 0.1f, 0.85f, 0.2f), 0.10f, 2, 13, mid, hi, T_BARK, L_LIT);                 // branches
    post(lean(-0.02f, 2.7f, 0.05f, 2.2f, 0.80f, 0.2f), 0.10f, 2, 11, mid, hi, T_BARK, L_LIT);
    grid(18, 4, 18);
    spiral(18, ink(0xfff2ff, 0xffffff, T_FLAT, L_GLOW), ink(0xff9cf0, 0xffc4f8, T_CLOUD, L_MOON), ink(0xb04cf0, 0xc870ff, T_CLOUD, L_MOON), ink(0x5a48f0, 0x7c80ff, T_CLOUD, L_MOON));
    part((t = lean(-0.15f, 4.35f, 0.02f, 0.7f, 0.42f, 0.5f), &t), 0.28f, 9, 2, 9);
    static const struct { float x, y, z, r, h; int lo, hi; } PF[2] = {
        { 1.30f, 3.05f, 0.15f, 2.8f, 1.8f, 0x3c2cc0, 0x9c8cff }, { -1.00f, 3.20f, 0.95f, 2.4f, 1.6f, 0x7a1cb0, 0xf08cf0 },
    };
    for (int i = 0; i < 2; i++) {
        int W = (int)(PF[i].r * 2 + 0.99f), H = (int)(PF[i].h * 2 + 0.99f);
        grid(W, H, W);
        ball(W * 0.5f, H * 0.5f, W * 0.5f, PF[i].r, PF[i].h, PF[i].r, ink(PF[i].lo, PF[i].hi, T_CLOUD, L_MOON));
        t = at(PF[i].x, PF[i].y, PF[i].z);
        voxXfRotY(&t, i * 0.45f);
        part(&t, 0.32f, W * 0.5f, H * 0.5f, W * 0.5f);
    }
    static const float SP[4][3] = { { 1.75f, 2.75f, 0.45f }, { -1.35f, 2.95f, 1.35f }, { -1.45f, 4.0f, -0.9f }, { 1.05f, 4.35f, -1.1f } };
    for (int i = 0; i < 4; i++) {                                  // stars on threads
        t = at(SP[i][0], SP[i][1], SP[i][2]);
        voxXfRotY(&t, i * 1.3f);
        star(t, 0.085f, i & 1 ? 0xa8f4ff : 0xffe28a, L_STAR0 + i % 3, 5 + i % 2 * 3);
    }
    close_(DECO_TREE, 2.6f, 5.6f);
}

static void smallCluster(void) {
    grid(12, 4, 12);
    boulder(6, 0, 6, 6, 4, 6, ink(C_ROCKLO, C_ROCKHI, T_ROCK, L_LIT), 95);
    VoxXf t = at(0, -0.04f, 0);
    part(&t, 0.14f, 6, 0, 6);
    static const struct { float x, z, dir, tilt; int w, h, tip, lo, hi; } CR[4] = {
        { 0.00f, 0.00f, 1.0f, 0.08f, 6, 25, 9, C_ROSE }, { 0.36f, 0.12f, 0.2f, 0.36f, 5, 16, 7, C_VIOLET },
        { -0.30f, 0.22f, 2.5f, 0.42f, 4, 13, 5, C_INDIGO }, { -0.05f, -0.36f, -1.7f, 0.34f, 4, 15, 6, C_VIOLET },
    };
    for (int i = 0; i < 4; i++)
        crystal(lean(CR[i].x, 0.25f, CR[i].z, CR[i].dir, CR[i].tilt, 0.4f + i * 0.6f), 0.13f, CR[i].w, CR[i].h, CR[i].tip, 0, CR[i].lo, CR[i].hi, 0.1f);
    close_(DECO_TREE_SMALL, 1.2f, 3.6f);
}

// The rock an island floats on: widest just under its top, down to a point, in 2-voxel blocks
static void islandRock(int w, int h, int seed) {
    grid(w, h, w);
    int rock = ink(0x2a1a6c, C_ROCKHI, T_ROCK, L_LIT), moss = ink(0x9c5cf0, 0xd8a4ff, T_CLOUD, L_MOON);
    float c = w * 0.5f;
    for (int y = 0; y < h; y++) for (int z = 0; z < w; z++) for (int x = 0; x < w; x++) {
        int by = y & ~1, bx = x / 3, bz = z / 3;
        float k = (float)(by + 2) / h, dx = bx * 3 + 1.5f - c, dz = bz * 3 + 1.5f - c;
        float r = c * (y >= h - 2 ? 0.97f : 0.14f + 0.92f * powf(k, 1.5f)) * (0.80f + 0.34f * hf(bx + bz * 9, y >= h - 2 ? 99 : by / 4, seed));
        if (dx * dx + dz * dz * 1.35f <= r * r) voxSet(x, y, z, y >= h - 2 ? moss : rock);
    }
    VoxXf t = at(0, 0, 0);
    part(&t, 0.30f, c, h, c);                                       // (its top is the model's y = 0)
}
static void crystalIsland(void) {                                 // crystals on top, and down from its roots
    islandRock(27, 16, 131);
    static const struct { float x, z, dir, tilt; int w, h, tip, lo, hi; } CR[5] = {
        { 0.10f, 0.00f, 1.0f, 0.06f, 8, 28, 10, C_VIOLET }, { 1.05f, 0.35f, 0.3f, 0.28f, 6, 18, 7, C_ROSE },
        { -0.95f, 0.45f, 2.6f, 0.30f, 5, 20, 7, C_INDIGO }, { -0.10f, -1.05f, -1.6f, 0.34f, 5, 13, 5, C_ROSE }, { -2.3f, -0.5f, 3.3f, 0.2f, 4, 10, 4, C_VIOLET },
    };
    for (int i = 0; i < 5; i++)
        crystal(lean(CR[i].x, 0.0f, CR[i].z, CR[i].dir, CR[i].tilt, 0.4f + i * 0.6f), 0.20f, CR[i].w, CR[i].h, CR[i].tip, 0, CR[i].lo, CR[i].hi, 0.2f);
    crystal(lean(0.3f, -5.2f, 0.1f, 0.4f, 0.1f, 0.3f), 0.20f, 5, 12, 4, 7, 0xd8c0ff, 0x5a2cc8, 0);
    crystal(lean(-1.5f, -3.6f, 0.6f, 2.4f, 0.15f, 0.9f), 0.17f, 4, 10, 3, 6, 0xffc0f4, 0x8a1cb0, 0);
    close_(DECO_ISLAND, 4.3f, 6.2f);
}
static void ruinIsland(void) {                                    // what's left of an old observatory: marble, gold, a star still burning
    islandRock(24, 12, 177);
    VoxXf t = at(0, 0, 0);
    grid(18, 3, 18);
    slab(18, 4, 0, 2, ink(0xffffff, 0xffffff, T_MARBLE, L_LIT)); slab(14, 4, 2, 3, ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON));
    part(&t, 0.22f, 9, 0, 9);
    static const float PX[4][3] = { { 1.35f, 1.35f, 15 }, { -1.35f, 1.35f, 11 }, { -1.35f, -1.35f, 15 }, { 1.35f, -1.35f, 6 } };
    for (int i = 0; i < 4; i++) {
        int h = (int)PX[i][2];
        grid(4, h, 4);
        int m = ink(0xb8a8ee, 0xf4eeff, T_FLAT, L_LIT), g = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON);
        voxBox(1, 0, 1, 3, h, 3, m); voxBox(1, 0, 0, 3, h, 4, m); voxBox(0, 0, 1, 4, h, 3, m);
        voxBox(0, 0, 0, 4, 1, 4, g); if (h == 15) voxBox(0, h - 2, 0, 4, h - 1, 4, g);
        t = at(PX[i][0], 0.44f, PX[i][1]);
        part(&t, 0.20f, 2, 0, 2);
    }
    grid(4, 4, 19);                                                // the one beam still up, from pillar to pillar
    voxBox(0, 0, 0, 4, 2, 19, ink(0xffffff, 0xffffff, T_MARBLE, L_LIT)); voxBox(0, 2, 0, 4, 3, 19, ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON));
    t = at(0, 3.44f, 0);
    voxXfRotY(&t, 0.7854f);
    part(&t, 0.20f, 2, 0, 9.5f);
    t = at(0, 1.9f, 0);
    star(t, 0.24f, 0xffe28a, L_STAR0, 0);
    crystal(lean(-0.2f, -4.2f, 0.2f, 0.4f, 0.1f, 0.3f), 0.18f, 5, 11, 4, 6, 0xb8e4ff, 0x2a2cb0, 0);
    close_(DECO_RUIN, 3.8f, 4.6f);
}

static void moonBush(void) {                                      // long arching blades with lit tips, moonflowers between them
    VoxXf t;
    for (int i = 0; i < 13; i++) {
        float a = i * 2.4f, r = 0.10f + 0.022f * i, tilt = 0.18f + 0.075f * i;
        int H = 11 - i / 3;
        t = lean(cosf(a) * r, -0.02f, sinf(a) * r, a, tilt, 0);
        grid(2, H, 3);
        int c = i % 3 == 2 ? ink(0x5a30b0, 0xe8a0ff, T_FLAT, L_MOON) : ink(0x1f4a90, 0x90f4e8, T_FLAT, L_MOON);
        voxBox(0, 0, 0, 1, H - 3, 3, c); voxBox(0, H - 3, 1, 1, H, 2, c);     // a blade that narrows to its tip
        part(&t, 0.085f, 0.5f, 0, 1.5f);
    }
    static const float FL[3][4] = { { 0.36f, 0.62f, 0.24f, 0.6f }, { -0.42f, 0.70f, 0.10f, 2.8f }, { 0.06f, 0.52f, -0.44f, -1.4f } };
    for (int i = 0; i < 3; i++) {                                  // glowing petals, facing up and out
        grid(5, 2, 5);
        int c = i & 1 ? ink(0xff9ee8, 0xffd4f6, T_FLAT, L_MOON) : ink(0xb8ecff, 0xffffff, T_FLAT, L_MOON), y = ink(0xffe070, 0xffe070, T_FLAT, L_GLOW);
        voxBox(1, 0, 0, 4, 1, 5, c); voxBox(0, 0, 1, 5, 1, 4, c); voxBox(2, 0, 2, 3, 2, 3, y);
        VoxXf f = lean(FL[i][0], FL[i][1], FL[i][2], FL[i][3], 0.6f, i * 0.4f);
        part(&f, 0.075f, 2.5f, 0, 2.5f);
    }
    close_(DECO_BUSH, 1.05f, 0.95f);
}

static void starLamp(void) {                                      // as tall as the other worlds' (Market Day hangs its strings from it)
    const float V = 0.08f;
    grid(10, 5, 10);
    {
        int marble = ink(0xffffff, 0xffffff, T_MARBLE, L_LIT), gold = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON);
        voxBox(1, 0, 1, 9, 2, 9, marble); voxBox(2, 2, 2, 8, 4, 8, marble); voxBox(3, 4, 3, 7, 5, 7, gold);
    }
    VoxXf t = at(0, 0, 0);
    part(&t, V, 5, 0, 5);
    t = at(0, 0.36f, 0);
    post(t, V, 2, 34, 0x7a6ac8, 0xa898f0, T_BARK, L_LIT);
    grid(8, 12, 8);
    {
        int gold = ink(C_GOLDLO, C_GOLD, T_FLAT, L_MOON), glass = ink(0xffcf6a, 0xfff6cc, T_FLAT, L_STAR2), frame = ink(0x4a3e86, 0x6a5ab0, T_FLAT, L_LIT);
        voxBox(1, 0, 1, 7, 2, 7, gold); voxBox(1, 2, 1, 7, 8, 7, frame);
        voxBox(2, 3, 1, 6, 7, 7, glass); voxBox(1, 3, 2, 7, 7, 6, glass);
        voxBox(0, 8, 0, 8, 9, 8, gold); voxBox(2, 9, 2, 6, 11, 6, frame);
    }
    t = at(0, 3.0f, 0);
    part(&t, V, 4, 0, 4);
    t = at(0, 4.08f, 0);
    star(t, 0.085f, 0xffe28a, L_STAR1, 0);
    close_(DECO_LAMP, 0.6f, 4.4f);
}

void celDecoBake(void) {
    if (nPart) return;
    open_(DECO_PROP0); shrine();
    open_(DECO_PROP1); moonLantern();
    open_(DECO_PROP2); geode();
    open_(DECO_TREE_BIG); crystalTree();
    open_(DECO_TREE); starTree();
    open_(DECO_TREE_SMALL); smallCluster();
    open_(DECO_BUSH); moonBush();
    open_(DECO_LAMP); starLamp();
    open_(DECO_ISLAND); crystalIsland();
    open_(DECO_RUIN); ruinIsland();
}
void celDecoSize(int model, float* half, float* height) { *half = MOD[model].half; *height = MOD[model].height; }

// ===================================================================
//  Drawing
// ===================================================================
static float EYE[3], CLOCK, lamp[NUM_L][3];       // each kind of light's color this frame
void celDecoBegin(const float eye[3], const float light[3], bool night, int frame) {
    CLOCK = (float)frame;
    for (int i = 0; i < 3; i++) {
        float day = light[i] < 0.55f ? 0.55f : light[i];
        EYE[i] = eye[i];
        lamp[L_LIT][i] = light[i];
        lamp[L_GEM][i] = night ? 1.45f + 0.14f * sinf(frame * 0.035f) : 1.40f * day;     // (over 1: it makes up for the tiles' grays)
        lamp[L_MOON][i] = night ? 1.12f : 1.22f * day;
        lamp[L_GLOW][i] = 1.1f;
        for (int k = 0; k < 3; k++) lamp[L_STAR0 + k][i] = 1.0f + 0.14f * sinf(frame * (0.06f + 0.017f * k) + k * 2.1f);
    }
    for (int k = 0; k < NUM_L; k++) meshModelsLight(k, lamp[k]);
}
// How much of its light a face turned to n gets, per kind
static void facing(const float n[3], float k[NUM_L]) {
    float shade = 0.70f + 0.30f * n[1] + 0.07f * n[0] - 0.03f * n[2];                    // (the voxel models' shading, vox3d.c)
    if (shade < 0.35f) shade = 0.35f;
    k[L_LIT] = shade;
    k[L_GEM] = k[L_MOON] = 0.52f + 0.48f * shade;
    for (int g = L_GLOW; g < NUM_L; g++) k[g] = 1.0f;
}

static float wu, wv;                               // the plain white tile
static void whiteUV(void) {
    if (wu > 0) return;
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    wu = (u0 + u1) * 0.5f; wv = (v0 + v1) * 0.5f;
}
static const float WHITE[NUM_L][3] = { { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 }, { 1, 1, 1 } };
// flat: too far off to make out the tiles (a voxel is under a pixel), so their average color
// instead, and they don't shimmer
static inline void paint(Vtx3* o, const Skin* q, const float k[NUM_L], bool flat, const float light[NUM_L][3]) {
    const float f = k[q->light], *l = light[q->light];
    float r = l[0] * f, g = l[1] * f, b = l[2] * f;
    if (!q->tile || flat) {
        const float* av = tileAvg[q->tile];
        r *= av[0]; g *= av[1]; b *= av[2];
        o[0].u = o[1].u = o[2].u = o[3].u = wu;
        o[0].v = o[1].v = o[2].v = o[3].v = wv;
    } else {
        const float u0 = q->uv[0], v0 = q->uv[1], u1 = q->uv[2], v1 = q->uv[3];
        o[0].u = u0; o[0].v = v0; o[2].u = u1; o[2].v = v1;
        if (q->zFace) { o[1].u = u1; o[1].v = v0; o[3].u = u0; o[3].v = v1; }   // z faces run across, then up
        else          { o[1].u = u0; o[1].v = v1; o[3].u = u1; o[3].v = v0; }   // the others the other way round
    }
    const float* c = q->rgb[0];
    if (q->plain) {
        r *= c[0]; g *= c[1]; b *= c[2];
        o[0].r = r; o[0].g = g; o[0].b = b; o[1].r = r; o[1].g = g; o[1].b = b;
        o[2].r = r; o[2].g = g; o[2].b = b; o[3].r = r; o[3].g = g; o[3].b = b;
        return;
    }
    o[0].r = c[0] * r; o[0].g = c[1] * g; o[0].b = c[2] * b;
    o[1].r = c[3] * r; o[1].g = c[4] * g; o[1].b = c[5] * b;
    o[2].r = c[6] * r; o[2].g = c[7] * g; o[2].b = c[8] * b;
    o[3].r = c[9] * r; o[3].g = c[10] * g; o[3].b = c[11] * b;
}
static bool farOff(float vs, float dx, float dy, float dz) { return 200.0f * 200.0f * vs * vs < dx * dx + dy * dy + dz * dz; }   // (200 px for a unit 1 unit away)

// A part that moves: transformed every frame
static void drawPart(int tex, const Part* P, const VoxXf* xf, int lod) {
    Vtx3* run;
    int room = meshRun(tex, &run), used = 0;
    if (!run) return;
    const float* M = xf->m;
    const float tx = xf->t[0], ty = xf->t[1], tz = xf->t[2] - meshOriginZ();
    float ex = EYE[0] - xf->t[0], ey = EYE[1] - xf->t[1], ez = EYE[2] - xf->t[2];
    float ll = M[0] * M[0] + M[3] * M[3] + M[6] * M[6], vs = sqrtf(ll);
    bool flat = farOff(vs, ex, ey, ez);
    const Faces* F = &P->f[lod];
    const CQ* q0 = &cq[F->q0];
    const Skin* s0 = &skins[P->skin[lod]];
    for (int d = 0; d < 6; d++) {
        int n = F->n[d], a = d >> 1, u = (a + 1) % 3, v = (a + 2) % 3;
        const CQ* q = q0;
        const Skin* sk = s0;
        q0 += n; s0 += n;
        // the eye along the face's axis, in voxels: only faces turned toward it are drawn. They're
        // stored plane by plane, so the ones to skip are all at one end
        float eye = (ex * M[a] + ey * M[a + 3] + ez * M[a + 6]) / ll, sg = (d & 1 ? -1.0f : 1.0f) / vs, k[NUM_L];
        if (d & 1) { while (n && q->p[a] <= eye) { q++; sk++; n--; } }
        else       { while (n && q[n - 1].p[a] >= eye) n--; }
        if (!n) continue;
        facing((const float[3]){ M[a] * sg, M[a + 3] * sg, M[a + 6] * sg }, k);
        const float ax = M[u], ay = M[u + 3], az = M[u + 6], bx = M[v], by = M[v + 3], bz = M[v + 6];
        for (; n > 0 && used < room; n--, q++, sk++, used++) {
            Vtx3* o = run + used * 4;
            const float* p = q->p;
            float x = M[0] * p[0] + M[1] * p[1] + M[2] * p[2] + tx;
            float y = M[3] * p[0] + M[4] * p[1] + M[5] * p[2] + ty;
            float z = M[6] * p[0] + M[7] * p[1] + M[8] * p[2] + tz;
            float ux = ax * q->w, uy = ay * q->w, uz = az * q->w, vx = bx * q->h, vy = by * q->h, vz = bz * q->h;
            o[0].x = x;           o[0].y = y;           o[0].z = z;
            o[1].x = x + ux;      o[1].y = y + uy;      o[1].z = z + uz;
            o[2].x = x + ux + vx; o[2].y = y + uy + vy; o[2].z = z + uz + vz;
            o[3].x = x + vx;      o[3].y = y + vy;      o[3].z = z + vz;
            paint(o, sk, k, flat, lamp);
        }
    }
    meshRunEnd(tex, used);
}

static VoxXf stand(float x, float y, float z, float scale, float yaw) {
    VoxXf t = at(x, y, z);
    voxXfRotY(&t, yaw); voxXfScale(&t, scale);
    return t;
}
// The parts that stand still go into mesh3d's placed models, lit per kind each frame (celDecoBegin).
// Close by they wear their tiles, far off the tiles' average colors. True if the model has parts that move
bool celDecoStatic(int model, float x, float y, float z, float scale, float yaw, int lod) {
    whiteUV();
    const VoxXf W = stand(x, y, z, scale, yaw);
    bool moving = false;
    for (int i = MOD[model].p0, e = i + MOD[model].n; i < e; i++) {
        const Part* P = &parts[i];
        if (P->anim) { moving = true; continue; }
        VoxXf t;
        voxXfMul(&t, &W, &P->xf); voxXfMul(&t, &t, &P->grid);
        const CQ* q = &cq[P->f[lod].q0];
        const float vs = sqrtf(t.m[0] * t.m[0] + t.m[3] * t.m[3] + t.m[6] * t.m[6]);
        for (int d = 0; d < 6; d++) {
            const int a = d >> 1;
            float n[3], k[NUM_L];
            for (int j = 0; j < 3; j++) n[j] = t.m[a + j * 3] * (d & 1 ? -1.0f : 1.0f) / vs;
            facing(n, k);
            for (int j = 0; j < P->f[lod].n[d]; j++, q++) {
                VoxQuad vq = { { q->p[0], q->p[1], q->p[2] }, q->w, q->h, 0, (unsigned char)d };
                float mc[4][3], p[4][3], uv[4][2], c[4][3];
                Skin s;
                voxCorners(&vq, mc);
                for (int m = 0; m < 4; m++) voxXfApply(&t, mc[m], p[m]);
                skinOf(&s, q, a);
                for (int flat = 0; flat < (s.tile ? 2 : 1); flat++) {
                    Vtx3 o[4];
                    paint(o, &s, k, flat, WHITE);
                    for (int m = 0; m < 4; m++) { uv[m][0] = o[m].u; uv[m][1] = o[m].v; c[m][0] = o[m].r; c[m][1] = o[m].g; c[m][2] = o[m].b; }
                    meshModelQuad(s.light, !s.tile ? MESH_MW_ALWAYS : flat ? MESH_MW_FAR : MESH_MW_NEAR, p, uv, c, n);
                }
            }
        }
    }
    return moving;
}

void celDecoDraw(int tex, int model, float x, float y, float z, float scale, float yaw, int lod) {
    whiteUV();
    VoxXf W = stand(x, y, z, scale, yaw);
    float ph = x * 1.7f + z * 0.9f;                                // every one in its own time
    for (int i = MOD[model].p0, e = i + MOD[model].n; i < e; i++) {
        const Part* P = &parts[i];
        if (!P->anim) continue;
        VoxXf t;
        voxXfMul(&t, &W, &P->xf);
        switch (P->anim) {
        case A_HOVER: voxXfTrans(&t, 0, P->a1 * sinf(CLOCK * 0.04f + ph), 0); voxXfRotY(&t, CLOCK * P->a0); break;   // bobs and turns
        case A_ORBIT: voxXfRotY(&t, CLOCK * P->a0 + P->a2); voxXfTrans(&t, P->a1, 0, 0); break;
        case A_SWAY:  voxXfRotZ(&t, P->a1 * sinf(CLOCK * P->a0 + ph)); break;                                        // swings from where it hangs
        }
        voxXfMul(&t, &t, &P->grid);
        drawPart(tex, P, &t, lod);
    }
}
