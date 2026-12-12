// The 3D boss ore and the Boss Gong. See boss3d.h.
#include "boss3d.h"
#include "vox3d.h"
#include "c3parts.h"
#include "mesh3d.h"
#include "tex3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float clamp1(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static int mini(int a, int b) { return a < b ? a : b; }

// White tile of the misc atlas: every quad here is colored by its vertices
static float WUV[4][2];
static bool  uvReady;
static void readyUV(void) {
    if (uvReady) return;
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    for (int i = 0; i < 4; i++) { WUV[i][0] = cu; WUV[i][1] = cv; }
    uvReady = true;
}

// ===================================================================
//  The boss ore model: 32 x 12 x 13 voxels of 1/4 unit = the boss's box
//  (8 wide, 3 tall, 3 deep) with crystals poking a little out of the front.
//  Grid x = across (+x east), y = up, z = toward the town (+z, the side you
//  walk up to). Voxel (0,0,0) = the box's back-left-bottom corner.
// ===================================================================
#define BW 32
#define BH 12
#define BD 13
#define BS 0.25f
#define YS ((float)CHUNK_H / 3.0f)   // the model is 3 blocks tall: stretched up to the floor's height (4 since V1.1.3)
enum { C_NONE, C_ROCKT, C_ROCKM, C_ROCKB, C_ROCKD, C_ROCKHI, C_CRY, C_CRYD, C_GLINT, NUM_BC };

#define BQ 1600
static VoxQuad bq[BQ];
static VoxMesh bmesh = { bq, 0, BQ };
static bool built;
// crystal glints (model units, from the box corner), for the twinkles
#define MAX_GLINTS 24
static float glint[MAX_GLINTS][3];
static int   nGlints;
// how far crystals poke out of the front / left / right faces (voxels), so cracks run over them
static unsigned char outF[BH][BW], outL[BH][BD], outR[BH][BD];

// The rock body: a box with beveled edges and corners (like the 2D boss's cut corners)
static bool inBody(int x, int y, int z) {
    if (x < 1 || x > 30 || y < 0 || y > 10 || z < 1 || z > 10) return false;
    int ex = mini(x - 1, 30 - x), ey = mini(y, 10 - y), ez = mini(z - 1, 10 - z);
    const int C = 2;
    if (ex + ey < C || ey + ez < C || ex + ez < C) return false;
    if (ex + ey + ez < C + 2) return false;                       // corners a little rounder
    return true;
}
static void addGlint(float x, float y, float z) {
    if (nGlints >= MAX_GLINTS) return;
    glint[nGlints][0] = x; glint[nGlints][1] = y; glint[nGlints][2] = z;
    nGlints++;
}
// A crystal: a diamond of radius r in a face's plane. axis = which way it pokes out
// (0 = +z front, 1 = -z back, 2 = -x left side, 3 = +x right side); (a, b) = position
// on that face (a across, b = height); it sits in the face's outer body layer and pokes
// one voxel out (two for big ones).
static void crystal(int axis, int a, int b, int r) {
    for (int layer = 0; layer < 3; layer++) {
        int rr = layer == 2 ? r - 2 : r;                          // the tip of a big crystal
        if (rr < 0 || (layer == 2 && r < 3)) continue;
        for (int dy = -rr; dy <= rr; dy++) {
            int w = rr - (dy < 0 ? -dy : dy);
            for (int da = -w; da <= w; da++) {
                int col = dy >= 0 ? C_CRY : C_CRYD;
                if (da == 0 && dy == (r >= 2 ? 1 : 0)) col = C_GLINT;
                int x = 0, y = b + dy, z = 0;
                switch (axis) {
                    case 0:  x = a + da; z = 10 + layer; break;    // front: body z 10, out 11, 12
                    case 1:  x = a + da; z = 1 - layer;  break;    // back: body z 1, out 0
                    case 2:  z = a + da; x = 1 - layer;  break;    // left: body x 1, out 0
                    default: z = a + da; x = 30 + layer; break;    // right: body x 30, out 31
                }
                if (layer == 2 && (axis != 0)) continue;           // only the front has room for tips
                voxSet(x, y, z, col);
                if (y < 0 || y >= BH) continue;
                if (axis == 0 && x >= 0 && x < BW && outF[y][x] < layer) outF[y][x] = (unsigned char)layer;
                if (axis == 2 && z >= 0 && z < BD && outL[y][z] < layer) outL[y][z] = (unsigned char)layer;
                if (axis == 3 && z >= 0 && z < BD && outR[y][z] < layer) outR[y][z] = (unsigned char)layer;
            }
        }
    }
    float gx = a + 0.5f, gy = b + (r >= 2 ? 1.5f : 0.5f), gz = 0;
    switch (axis) {
        case 0:  gz = (r >= 3 ? 13.0f : 12.0f); break;
        case 1:  gz = 0.0f; break;
        case 2:  gz = gx; gx = 0.0f; break;
        default: gz = gx; gx = 32.0f; break;
    }
    addGlint(gx * BS, gy * BS, gz * BS);
}

static void buildModel(void) {
    voxBegin(BW, BH, BD);
    for (int y = 0; y < BH; y++)
        for (int z = 0; z < BD; z++)
            for (int x = 0; x < BW; x++) {
                if (!inBody(x, y, z)) continue;
                int c = y >= 8 ? C_ROCKT : y <= 2 ? C_ROCKB : C_ROCKM;      // lit from the top, like the 2D boss
                if (hsh((unsigned)((x / 4) * 73 + (y / 3) * 911 + (z / 4) * 5077)) % 5 == 0) c = C_ROCKD;   // darker strata
                if (y == 10) c = C_ROCKHI;                                   // the bright top edge
                voxSet(x, y, z, c);
            }
    nGlints = 0;
    memset(outF, 0, sizeof outF); memset(outL, 0, sizeof outL); memset(outR, 0, sizeof outR);
    // the same idea as the 2D boss: one big crystal in the middle, smaller ones around it
    static const signed char FRONT[][3] = { { 15, 5, 4 }, { 6, 6, 2 }, { 24, 6, 3 }, { 9, 3, 2 }, { 21, 3, 2 },
                                            { 27, 8, 1 }, { 4, 4, 1 }, { 11, 8, 1 }, { 19, 9, 1 } };
    for (unsigned i = 0; i < sizeof FRONT / sizeof FRONT[0]; i++) crystal(0, FRONT[i][0], FRONT[i][1], FRONT[i][2]);
    static const signed char SIDE[][4] = { { 2, 5, 5, 2 }, { 2, 8, 8, 1 }, { 2, 3, 3, 1 },
                                           { 3, 6, 6, 2 }, { 3, 3, 8, 1 }, { 3, 8, 3, 1 },
                                           { 1, 8, 6, 2 }, { 1, 22, 5, 2 } };
    for (unsigned i = 0; i < sizeof SIDE / sizeof SIDE[0]; i++) crystal(SIDE[i][0], SIDE[i][1], SIDE[i][2], SIDE[i][3]);
    bmesh.n = 0;
    voxMesh(&bmesh, 0, 0, 0, BS);
    built = true;
}

// Where the boss's box starts (back-left-bottom corner, world units)
static void boxCorner(const C3State* s, float o[3]) {
    o[0] = -c3HalfW(s->cave, s->floor) + s->bossX0;
    o[1] = 0.0f;
    o[2] = c3FloorFrontZ(s) - (float)(c3CellZ(s->bossY0 + s->bossCells - 1) + 1);
}
void boss3dFront(const C3State* s, float out[3]) {
    float o[3];
    boxCorner(s, o);
    out[0] = o[0] + BW * BS * 0.5f; out[1] = 1.4f; out[2] = o[2] + 11 * BS;
}

static const float DSHADE[6] = { 0.84f, 0.78f, 1.0f, 0.5f, 0.72f, 0.62f };   // = cave3d's FSHADE (+x -x +y -y +z -z)
static const float DNRM[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

// One quad, lit per corner (glow > 0: lights itself), whitened by flash (0..1)
static void litQuad(const float p[4][3], const float col[3], float shade, float glow, float flash) {
    if (meshHidden(p)) return;                    // off screen: don't light it
    float c[4][3];
    for (int k = 0; k < 4; k++) {
        float L[3];
        if (glow > 0) { L[0] = L[1] = L[2] = glow; }
        else c3pLight(p[k][0], p[k][1], p[k][2], shade, L);
        for (int i = 0; i < 3; i++) {
            float v = col[i] * L[i];
            c[k][i] = v + (1.0f - v) * flash;
        }
    }
    meshQuadC(TEX_MISC, p, WUV, c);
}
// A small square on a face, for cracks. o = middle, U/V = half edges
static void facePix(const float o[3], const float U[3], const float V[3], const float col[3], float shade, float glow) {
    float p[4][3];
    for (int i = 0; i < 3; i++) {
        p[0][i] = o[i] - U[i] + V[i]; p[1][i] = o[i] + U[i] + V[i];
        p[2][i] = o[i] + U[i] - V[i]; p[3][i] = o[i] - U[i] - V[i];
    }
    litQuad(p, col, shade, glow, 0);
}

// Cracks spread across a face as the boss loses health (the 2D boss's cracks,
// walking from fixed spots on the edge toward the middle). The face is nx x ny
// crack pixels of 1/8 unit; at(i, j) gives a pixel's middle.
typedef struct { float o[3], ax[3], ay[3], n[3]; int nx, ny; float shade; int kind; } CrackFace;   // kind 0 front, 1 left, 2 right
// Crack pixel (px, py) of a face -> how many voxels a crystal pokes out there
static int crackOut(int kind, int px, int py) {
    int vy = 8 - py / 2;
    if (vy < 0 || vy >= BH) return 0;
    if (kind == 0) { int vx = 3 + px / 2; return vx >= 0 && vx < BW ? outF[vy][vx] : 0; }
    int vz = kind == 1 ? 3 + px / 2 : 8 - px / 2;
    if (vz < 0 || vz >= BD) return 0;
    return kind == 1 ? outL[vy][vz] : outR[vy][vz];
}
static void cracks(const CrackFace* f, float hpFrac, unsigned seed, const float glowCol[3]) {
    static const signed char CRK[8][2] = { { 16, 0 }, { 31, 12 }, { 3, 26 }, { 27, 30 }, { 0, 9 }, { 20, 31 }, { 31, 22 }, { 9, 1 } };
    int n = (int)((1.0f - hpFrac) * 9.0f);
    const float dark[3] = { 18 / 255.0f, 14 / 255.0f, 12 / 255.0f };
    const float hp = 1.0f / 16.0f;                                      // half a crack pixel
    float U[3], V[3], U2[3], V2[3];
    bool glowing = hpFrac < 0.35f;
    float edge = glowing ? 1.7f : 1.0f;                                   // glowing: a dark rim around a bright line
    for (int i = 0; i < 3; i++) { U[i] = f->ax[i] * hp * edge; V[i] = f->ay[i] * hp * edge; U2[i] = f->ax[i] * hp; V2[i] = f->ay[i] * hp; }
    for (int c = 0; c < n && c < 8; c++) {
        int x = CRK[(c + seed) % 8][0] * (f->nx - 1) / 31, y = CRK[(c + seed) % 8][1] * (f->ny - 1) / 31;
        int len = (8 + (int)((1.0f - hpFrac) * 10)) * 3 / 2;
        unsigned t = hsh((unsigned)c * 31u + seed * 977u);
        int cx = f->nx / 2 + ((int)(t % 9) - 4) * f->nx / 24;            // each crack heads for a spot near the middle
        int cy = f->ny / 2 + ((int)((t >> 8) % 5) - 2);
        for (int s = 0; s < len; s++) {
            unsigned h = hsh((unsigned)(c * 1000 + s) + seed * 7919u);
            int dx = cx - x, dy = cy - y, p = (int)(h % 8);
            if (dx == 0 && dy == 0) break;
            bool alongX = (dx < 0 ? -dx : dx) * 2 >= (dy < 0 ? -dy : dy) * 5;   // the face is wide: weigh x less
            int sx = dx > 0 ? 1 : dx < 0 ? -1 : (h & 16 ? 1 : -1), sy = dy > 0 ? 1 : dy < 0 ? -1 : (h & 32 ? 1 : -1);
            if (p < 5) { if (alongX) x += sx; else y += sy; }               // mostly the long way
            else if (p < 7) { if (alongX) y += sy; else x += sx; }          // sometimes across
            else { if (alongX) y -= sy; else x -= sx; }                     // and a jag the other way
            if (x < 0 || x >= f->nx || y < 0 || y >= f->ny) break;
            float o[3], up = crackOut(f->kind, x, y) * BS + 0.012f;   // over a crystal: on its face
            for (int i = 0; i < 3; i++) o[i] = f->o[i] + f->ax[i] * (x + 0.5f) / 8.0f + f->ay[i] * (y + 0.5f) / 8.0f + f->n[i] * up;
            facePix(o, U, V, dark, f->shade, 0);
            if (glowing) {                                            // glowing from inside
                for (int i = 0; i < 3; i++) o[i] += f->n[i] * 0.006f;
                facePix(o, U2, V2, glowCol, f->shade, 1.05f);
            }
        }
    }
}

// ===================================================================
//  Signature mechanics (chase #49, bossmech.c): each world's boss looks the
//  part of its own fight. Haven: a glowing weak vein down one column.
//  Crimson: the rock heats up red-hot as you keep swinging. Frost: frost
//  creeps over it and it freezes into ice plates and icicles. Fungal: every
//  spore you plant sprouts a glowing mushroom on it. Celestial: the boss goes
//  dark inside a violet corona, then stars rain down on it.
// ===================================================================
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static void mechPalette(const C3State* s, float pal[NUM_BC][3], float glw[NUM_BC]) {
    if (s->bossMech == 1 && s->bossHeat > 0.02f) {                       // Crimson: red-hot rock
        static const float HOT[3] = { 1.0f, 0.42f, 0.1f }, CHAR[3] = { 0.22f, 0.07f, 0.04f };
        float h = s->bossHeat, flick = 0.9f + 0.1f * sinf(s->frame * 0.5f);
        for (int c = C_ROCKT; c <= C_ROCKHI; c++) {
            const float* to = c == C_ROCKD ? CHAR : HOT;                  // dark strata char, the rest glows
            for (int i = 0; i < 3; i++) pal[c][i] = lerpf(pal[c][i], to[i], h * 0.85f);
            if (h > 0.3f && c != C_ROCKD) glw[c] = (0.6f + 0.55f * (h - 0.3f)) * flick;   // glows from inside
        }
        for (int c = C_CRY; c <= C_GLINT; c++)                            // crystals go yellow-white
            for (int i = 0; i < 3; i++) pal[c][i] = lerpf(pal[c][i], i == 2 ? 0.55f : 1.0f, h * 0.7f);
    }
    if (s->bossMech == 2 && s->bossIce > 0.02f) {                         // Frost: frozen over
        static const float ICE[3] = { 0.72f, 0.9f, 1.0f };
        for (int c = 0; c < NUM_BC; c++)
            for (int i = 0; i < 3; i++) pal[c][i] = lerpf(pal[c][i], ICE[i] * (c >= C_CRY ? 1.0f : 0.85f), s->bossIce * 0.6f);
    }
    if (s->bossMech == 4) {
        float dk = s->bossDark;
        if (dk > 0.01f)                                                   // Celestial: the eclipse swallows its light
            for (int c = 0; c < NUM_BC; c++) {
                pal[c][0] *= 1.0f - 0.82f * dk; pal[c][1] *= 1.0f - 0.86f * dk; pal[c][2] *= 1.0f - 0.7f * dk;
                if (glw[c] > 0) glw[c] *= 1.0f - 0.75f * dk;
            }
        if (s->bossStar > 0.01f)                                          // starfall: the crystals blaze gold
            for (int c = C_CRY; c <= C_GLINT; c++) {
                pal[c][0] = lerpf(pal[c][0], 1.0f, s->bossStar * 0.6f); pal[c][1] = lerpf(pal[c][1], 0.86f, s->bossStar * 0.6f);
                pal[c][2] = lerpf(pal[c][2], 0.45f, s->bossStar * 0.6f); glw[c] = 1.0f + 0.25f * s->bossStar;
            }
    }
}
// A lit box (mushroom stems, caps, ice plates)
static void boxLit(float x0, float y0, float z0, float x1, float y1, float z1, const float col[3], float glow) {
    float p[4][3];
    #define Q(a,b,c,d,e,f,g,h,i,j,k,l, sh) do { \
        p[0][0]=a;p[0][1]=b;p[0][2]=c; p[1][0]=d;p[1][1]=e;p[1][2]=f; p[2][0]=g;p[2][1]=h;p[2][2]=i; p[3][0]=j;p[3][1]=k;p[3][2]=l; \
        litQuad(p, col, sh, glow, 0); } while (0)
    Q(x0,y1,z1, x1,y1,z1, x1,y0,z1, x0,y0,z1, DSHADE[4]);   // +z
    Q(x1,y1,z0, x0,y1,z0, x0,y0,z0, x1,y0,z0, DSHADE[5]);   // -z
    Q(x0,y1,z0, x1,y1,z0, x1,y1,z1, x0,y1,z1, DSHADE[2]);   // top
    Q(x1,y1,z1, x1,y1,z0, x1,y0,z0, x1,y0,z1, DSHADE[0]);   // +x
    Q(x0,y1,z0, x0,y1,z1, x0,y0,z1, x0,y0,z0, DSHADE[1]);   // -x
    #undef Q
}
static void mechOverlay(const C3State* s, const float o[3]) {
    const float H = BH * BS * YS * (10.5f / 12.0f);                        // the body's height (top edge at voxel 10)
    const float zf = o[2] + 11 * BS;                                      // the front face
    float pulse = 0.5f + 0.5f * sinf(s->frame * 0.16f);
    switch (s->bossMech) {
    case 0: {                                                             // Haven: the weak vein
        if (s->bossWeakCol < 0) break;
        float x0 = o[0] + s->bossWeakCol + 0.5f;
        float vc[3] = { 1.0f, 0.93f, 0.55f };
        float k = 1.05f + 0.35f * pulse + 0.6f * s->bossWeakFresh;
        const int SEG = 10;
        float px = x0, py = H - 0.1f;
        for (int i = 0; i < SEG; i++) {                                   // a jagged glowing crack, top to bottom
            unsigned h = hsh((unsigned)(s->floor * 97 + s->bossWeakCol * 13 + i));
            float nx = x0 + ((int)(h % 5) - 2) * 0.09f, ny = H - 0.1f - (H - 0.25f) * (i + 1) / SEG;
            float w = 0.09f + 0.05f * pulse, z = zf + 2 * BS + 0.04f;     // over the crystals
            float p[4][3] = { { px - w, py, z }, { px + w, py, z }, { nx + w, ny, z }, { nx - w, ny, z } };
            float c[3] = { vc[0] * k, vc[1] * k, vc[2] * k };
            meshQuad(TEX_MISC, p, WUV, c);
            float q[4][3] = { { px - w * 2.6f, py, z - 0.01f }, { px + w * 2.6f, py, z - 0.01f },
                              { nx + w * 2.6f, ny, z - 0.01f }, { nx - w * 2.6f, ny, z - 0.01f } };
            float d[3] = { 0.55f * k * 0.6f, 0.32f * k * 0.6f, 0.08f };   // a darker molten rim
            meshQuad(TEX_MISC, q, WUV, d);
            px = nx; py = ny;
        }
        for (int i = 0; i < 6; i++) {                                     // sparks spitting out of it
            float t = fmodf(s->frame * 0.02f + i / 6.0f, 1.0f);
            unsigned h = hsh((unsigned)i * 7u + 3u);
            float sc[3] = { 1.5f, 1.25f, 0.6f };
            c3pSprite(MT_SPARK, x0 + ((int)(h % 7) - 3) * 0.08f, H * (0.15f + 0.8f * ((h >> 4) % 100) / 100.0f) + t * 0.3f,
                      zf + 2 * BS + 0.1f + t * 0.5f, 0.09f * (1.0f - t) + 0.25f * s->bossWeakFresh, sc);
        }
        float ac[3] = { 1.6f, 1.3f, 0.5f };                               // a bobbing marker over it
        c3pSprite(MT_SPARK, x0, H + 0.35f + 0.12f * sinf(s->frame * 0.12f), zf + 0.3f, 0.22f, ac);
        break;
    }
    case 1: {                                                             // Crimson: embers rise as it heats
        int n = (int)(s->bossHeat * 26);
        for (int i = 0; i < n; i++) {
            unsigned h = hsh((unsigned)i * 2654435761u + 5u);
            float t = fmodf(s->frame * (0.012f + (h % 5) * 0.003f) + (h % 1000) / 1000.0f, 1.0f);
            float ec[3] = { 1.6f, 0.55f + 0.3f * (1.0f - t), 0.15f };
            c3pSprite(MT_SPARK, o[0] + 0.3f + ((h >> 10) % 740) / 100.0f, H * 0.3f + t * 2.8f,
                      o[2] + 1.2f + ((h >> 20) % 250) / 100.0f, 0.12f * (1.0f - t * 0.7f), ec);
        }
        break;
    }
    case 2: {                                                             // Frost: ice plates + icicles
        if (s->bossIce <= 0.02f) break;
        float ic[3] = { 0.78f, 0.93f, 1.0f }, id[3] = { 0.6f, 0.8f, 0.97f };
        const float zz = zf + 2 * BS + 0.03f;
        for (int gx = 0; gx < 16; gx++)
            for (int gy = 0; gy < 4; gy++) {
                unsigned h = hsh((unsigned)(gx * 31 + gy * 977 + s->floor));
                if ((h % 1000) / 1000.0f > s->bossIce) continue;          // frost creeps in plate by plate
                float x0 = o[0] + 0.25f + gx * 0.47f, y0 = H * gy / 4.0f + 0.05f;
                float x1 = x0 + 0.38f + (h >> 12) % 8 * 0.01f, y1 = y0 + H / 4.0f - 0.12f;
                boxLit(x0, y0, zz - 0.05f, x1, y1, zz + 0.04f + ((h >> 6) % 4) * 0.02f, (h & 64) ? ic : id, 0);
            }
        for (int i = 0; i < 12; i++) {                                    // icicles along the top front edge
            unsigned h = hsh((unsigned)i * 131u + 7u);
            float x = o[0] + 0.35f + i * 0.65f + ((h % 20) - 10) * 0.01f;
            float len = (0.3f + (h >> 8) % 40 / 100.0f) * s->bossIce, w = 0.09f;
            float p[4][3] = { { x - w, H + 0.02f, zz + 0.05f }, { x + w, H + 0.02f, zz + 0.05f }, { x, H - len, zz + 0.05f }, { x, H - len, zz + 0.05f } };
            litQuad(p, ic, DSHADE[4], 0.95f, 0);
        }
        for (int i = 0; i < 6; i++) {                                     // frost glints
            int tw = (s->frame / 5 + i * 9) % 30;
            if (tw >= 4) continue;
            unsigned h = hsh((unsigned)(i + s->frame / 150) * 77u);
            float wc[3] = { 1.2f, 1.4f, 1.6f };
            c3pSprite(MT_SPARK, o[0] + 0.4f + (h % 720) / 100.0f, 0.3f + (h >> 10) % 300 / 100.0f, zz + 0.1f, 0.14f, wc);
        }
        break;
    }
    case 3: {                                                             // Fungal: a mushroom per spore
        int n = (int)(s->bossSpores * 12 + 0.5f);
        float stem[3] = { 0.86f, 0.82f, 0.7f };
        for (int i = 0; i < n; i++) {
            unsigned h = hsh((unsigned)i * 53u + 11u);
            float cc[3] = { (h & 1) ? 0.66f : 0.4f, (h & 1) ? 0.32f : 0.9f, (h & 1) ? 0.9f : 0.45f };   // violet / toxic green
            float sp[3] = { 1.0f, 0.95f, 0.75f };                         // pale spots
            float gk = 0.8f + 0.25f * pulse;
            if (i % 4 != 3) {                                             // bracket fungi: shelves out of the front face
                float x = o[0] + 0.5f + (i * 2.37f + (h % 100) / 100.0f) - (float)((int)((i * 2.37f + (h % 100) / 100.0f) / 7.0f)) * 7.0f;
                float y = 0.45f + ((h >> 8) % 280) / 100.0f, z = zf + 2 * BS - 0.05f;
                float w = 0.26f + ((h >> 20) % 10) * 0.02f, d = 0.34f + ((h >> 16) % 8) * 0.02f;
                boxLit(x - w, y - 0.07f, z, x + w, y + 0.05f, z + d, cc, gk);                     // the shelf
                boxLit(x - w * 0.7f, y + 0.05f, z, x + w * 0.7f, y + 0.11f, z + d * 0.7f, cc, gk * 0.85f);   // a smaller shelf on it
                boxLit(x - w * 0.25f, y + 0.051f, z + d * 0.75f, x - w * 0.05f, y + 0.07f, z + d * 0.9f, sp, 1.0f);
                boxLit(x + w * 0.2f, y + 0.051f, z + d * 0.5f, x + w * 0.38f, y + 0.07f, z + d * 0.62f, sp, 1.0f);
            } else {                                                      // toadstools on top
                float x = o[0] + 0.6f + (h % 680) / 100.0f, z = o[2] + 0.6f + ((h >> 10) % 200) / 100.0f;
                float sz = 0.24f + ((h >> 20) % 10) * 0.015f;
                boxLit(x - sz * 0.3f, H, z - sz * 0.3f, x + sz * 0.3f, H + sz * 1.3f, z + sz * 0.3f, stem, 0);
                boxLit(x - sz, H + sz * 1.3f, z - sz, x + sz, H + sz * 1.8f, z + sz, cc, gk);
                boxLit(x - sz * 0.6f, H + sz * 1.8f, z - sz * 0.6f, x + sz * 0.6f, H + sz * 2.1f, z + sz * 0.6f, cc, gk);
            }
        }
        for (int i = 0; i < n + 3; i++) {                                 // spores drifting off it
            unsigned h = hsh((unsigned)i * 977u + 1u);
            float t = fmodf(s->frame * 0.008f + (h % 1000) / 1000.0f, 1.0f);
            float sc[3] = { 0.6f, 1.3f, 0.5f };
            c3pSprite(MT_SPARK, o[0] + (h >> 10) % 800 / 100.0f + sinf(t * 6 + i) * 0.3f, 0.4f + t * 3.4f,
                      o[2] + 1.0f + (h >> 20) % 300 / 100.0f, 0.06f * (1.0f - t), sc);
        }
        break;
    }
    case 4: {                                                             // Celestial: corona + starfall
        float cx = o[0] + 4.0f, cy = H * 0.5f, z = zf + 2 * BS + 0.15f;
        if (s->bossDark > 0.02f) {
            float rc[3] = { 0.7f, 0.35f, 1.25f };
            float k = s->bossDark * (0.8f + 0.3f * pulse) + (s->bossShrug > 0 ? s->bossShrug / 20.0f : 0.0f);
            const int SEG = 24;
            for (int i = 0; i < SEG; i++) {
                float a0 = i * 2 * M_PI / SEG + s->frame * 0.01f, a1 = a0 + 2 * M_PI / SEG;
                float r0 = 2.15f, r1 = 2.15f + 0.22f + 0.15f * sinf(i * 1.7f + s->frame * 0.2f);
                float p[4][3] = { { cx + sinf(a0) * r1, cy + cosf(a0) * r1 * 0.9f, z }, { cx + sinf(a1) * r1, cy + cosf(a1) * r1 * 0.9f, z },
                                  { cx + sinf(a1) * r0, cy + cosf(a1) * r0 * 0.9f, z }, { cx + sinf(a0) * r0, cy + cosf(a0) * r0 * 0.9f, z } };
                float c[3] = { rc[0] * k, rc[1] * k, rc[2] * k };
                meshQuad(TEX_MISC, p, WUV, c);
            }
        }
        if (s->bossStar > 0.02f)
            for (int i = 0; i < 14; i++) {                                // stars rain down onto it
                unsigned h = hsh((unsigned)i * 389u + 17u);
                float t = fmodf(s->frame * (0.025f + (h % 5) * 0.004f) + (h % 1000) / 1000.0f, 1.0f);
                float x = o[0] + (h >> 10) % 800 / 100.0f, zz = zf + 2 * BS + 0.3f + (h >> 20) % 100 / 100.0f;
                float y = H + 1.2f - t * (H + 1.0f);
                float sc[3] = { 1.7f * s->bossStar, 1.45f * s->bossStar, 0.6f * s->bossStar };
                c3pSprite(MT_SPARK, x, y, zz, 0.26f, sc);
                for (int k = 1; k <= 3; k++)                               // its tail
                    c3pSprite(MT_SPARK, x - 0.09f * k, y + 0.22f * k, zz, 0.2f - 0.05f * k, sc);
            }
        break;
    }
    }
}

void boss3dBuild(const C3State* s) {
    if (!s->bossActive) return;
    readyUV();
    if (!built) buildModel();
    float o[3], eye[3];
    boxCorner(s, o);
    c3pCamera(eye, NULL, NULL);
    float hpFrac = clamp1(s->bossHpFrac);

    // hit: a shake and a white flash (2D: shifts half an art pixel left/right, white at flash*14)
    float flash = 0;
    if (s->bossFlash > 0) {
        o[0] += ((s->frame & 1) ? 1.0f : -1.0f) * 0.035f * (s->bossFlash > 3 ? 2.0f : 1.0f);
        flash = s->bossFlash * 14 / 255.0f;
    }

    // palette from the ore color (the 2D boss's rock formula, a little brighter for the dark cave)
    float r = s->bossRgb[0], g = s->bossRgb[1], b = s->bossRgb[2];
    float rr = (r + 70 * 3) / 4 * 0.7f / 255.0f, rg = (g + 64 * 3) / 4 * 0.7f / 255.0f, rb = (b + 60 * 3) / 4 * 0.7f / 255.0f;
    float pal[NUM_BC][3];
    float glw[NUM_BC];
    #define PC(i, k, gl) do { pal[i][0] = clamp1(rr * (k)); pal[i][1] = clamp1(rg * (k)); pal[i][2] = clamp1(rb * (k)); glw[i] = (gl); } while (0)
    PC(C_ROCKT, 1.95f, 0); PC(C_ROCKM, 1.65f, 0); PC(C_ROCKB, 1.3f, 0); PC(C_ROCKD, 1.15f, 0); PC(C_ROCKHI, 2.6f, 0);
    #undef PC
    float pulse = 0.5f + 0.5f * sinf(s->frame * 0.07f);                  // the 2D aura's pulse
    float cr = r / 255.0f, cg = g / 255.0f, cb = b / 255.0f;
    pal[C_CRY][0] = cr; pal[C_CRY][1] = cg; pal[C_CRY][2] = cb; glw[C_CRY] = 0.95f + 0.15f * pulse;
    pal[C_CRYD][0] = cr * 0.75f; pal[C_CRYD][1] = cg * 0.75f; pal[C_CRYD][2] = cb * 0.75f; glw[C_CRYD] = 0.8f;
    pal[C_GLINT][0] = clamp1(cr + 0.35f); pal[C_GLINT][1] = clamp1(cg + 0.35f); pal[C_GLINT][2] = clamp1(cb + 0.35f); glw[C_GLINT] = 1.12f;

    mechPalette(s, pal, glw);                                            // heat, ice, eclipse (chase #49)

    // the model, culled against the camera (the GPU draws both sides)
    for (int k = 0; k < bmesh.n; k++) {
        const VoxQuad* q = &bq[k];
        float p[4][3];
        for (int v = 0; v < 4; v++) for (int i = 0; i < 3; i++) p[v][i] = o[i] + q->p[v][i] * (i == 1 ? YS : 1.0f);
        const float* nn = DNRM[q->dir];
        if ((eye[0] - p[0][0]) * nn[0] + (eye[1] - p[0][1]) * nn[1] + (eye[2] - p[0][2]) * nn[2] < 0.0f) continue;
        litQuad(p, pal[q->col], DSHADE[q->dir], glw[q->col], flash);
    }

    // cracks on the front and both sides (the flat part inside the bevel)
    float glowCol[3] = { cr + (1 - cr) * 0.55f, cg + (1 - cg) * 0.55f, cb + (1 - cb) * 0.55f };   // white-hot ore light
    CrackFace front = { { o[0] + 0.75f, o[1] + 2.25f * YS, o[2] + 11 * BS }, { 1, 0, 0 }, { 0, -YS, 0 }, { 0, 0, 1 }, 52, 14, DSHADE[4], 0 };
    cracks(&front, hpFrac, (unsigned)(s->floor * 3), glowCol);
    if (eye[0] < o[0] + 0.25f) {
        CrackFace left = { { o[0] + 0.25f, o[1] + 2.25f * YS, o[2] + 0.75f }, { 0, 0, 1 }, { 0, -YS, 0 }, { -1, 0, 0 }, 12, 14, DSHADE[1], 1 };
        cracks(&left, hpFrac, (unsigned)(s->floor * 3 + 1), glowCol);
    }
    if (eye[0] > o[0] + 7.75f) {
        CrackFace right = { { o[0] + 7.75f, o[1] + 2.25f * YS, o[2] + 2.25f }, { 0, 0, -1 }, { 0, -YS, 0 }, { 1, 0, 0 }, 12, 14, DSHADE[0], 2 };
        cracks(&right, hpFrac, (unsigned)(s->floor * 3 + 2), glowCol);
    }

    // twinkles on the crystals (2D: a white cross that grows and shrinks for 4 frames in 40)
    for (int i = 0; i < nGlints; i++) {
        int tw = (s->frame / 6 + i * 7) % 40;
        if (tw >= 4) continue;
        float sz = 0.1f + 0.09f * (tw < 2 ? tw + 1 : 4 - tw);
        float wc[3] = { 1.4f, 1.4f, 1.4f };
        c3pSprite(MT_SPARK, o[0] + glint[i][0], o[1] + glint[i][1] * YS, o[2] + glint[i][2] + 0.03f, sz, wc);
    }
    mechOverlay(s, o);                                                   // the world's mechanic on top
    // the aura: motes of its ore rising around it, brighter as it pulses
    for (int i = 0; i < 14; i++) {
        unsigned h = hsh((unsigned)i * 2654435761u + 99u);
        float t = fmodf(s->frame * (0.006f + (h % 7) * 0.001f) + (h % 1000) / 1000.0f, 1.0f);
        float side = (float)(h >> 10 & 1023) / 1023.0f;
        float px, pz;
        if (i % 3 == 0) { px = o[0] + side * 8.0f; pz = o[2] + 3.15f; }                 // in front
        else { px = (i & 1) ? o[0] - 0.12f : o[0] + 8.12f; pz = o[2] + side * 3.0f; }   // the sides
        float col[3] = { cr * 1.3f, cg * 1.3f, cb * 1.3f };
        float sz = (0.05f + 0.05f * pulse) * (1.0f - t * 0.6f);
        c3pSprite(MT_SPARK, px, 0.2f + t * 2.6f * YS, pz, sz, col);
    }
}

// ===================================================================
//  The Boss Gong: a bronze gong on a dark wooden frame against the left
//  wall, 2.5 blocks in front of the floor you dig. The disc faces the
//  middle of the tunnel (+x). It glows while it waits to be rung and
//  swings + rings out in waves when it is.
// ===================================================================
// The gong stands against the left wall of the floor it's on (floors are 6-8 wide, chase #63)
static float gongX(const C3State* s) {
    float z = c3FloorFrontZ(s) + 2.5f;
    if (z > -ENTRY_LEN) return -ENTRY_HALF_W + 0.95f;
    int f = s->minFloor + (int)((-ENTRY_LEN - z) / CHUNK_D);
    if (f > s->floor) f = s->floor;
    return -c3HalfW(s->cave, f) + 0.95f;
}
#define GONG_X    gongX(s)
#define GONG_BACK 2.5f
#define GONG_HALF 0.8f            // half the frame's length (along z)

bool boss3dGongPos(const C3State* s, float* x, float* z) {
    if (!s->bossGong) return false;
    if (x) *x = GONG_X;
    if (z) *z = c3FloorFrontZ(s) + GONG_BACK;
    return true;
}
bool boss3dGongSolid(const C3State* s, float x, float z) {
    if (!s->bossGong || s->room) return false;
    float gz = c3FloorFrontZ(s) + GONG_BACK;
    return x < GONG_X + 0.35f && fabsf(z - gz) < GONG_HALF + 0.12f;
}

static void glowQuad(const float p[4][3], const float col[3], float k) {
    float c[3] = { col[0] * k, col[1] * k, col[2] * k };
    meshQuad(TEX_MISC, p, WUV, c);
}

void boss3dBuildGong(const C3State* s) {
    float gx, gz;
    if (!boss3dGongPos(s, &gx, &gz)) return;
    readyUV();
    // frame: two posts, the crossbar, little feet
    c3pBox(TEX_DARKWOOD, gx - 0.12f, 0.0f, gz - GONG_HALF - 0.1f, gx + 0.12f, 2.35f, gz - GONG_HALF + 0.1f, 0.5f, 0);
    c3pBox(TEX_DARKWOOD, gx - 0.12f, 0.0f, gz + GONG_HALF - 0.1f, gx + 0.12f, 2.35f, gz + GONG_HALF + 0.1f, 0.5f, 0);
    c3pBox(TEX_DARKWOOD, gx - 0.14f, 2.22f, gz - GONG_HALF - 0.16f, gx + 0.14f, 2.42f, gz + GONG_HALF + 0.16f, 0.5f, 0);
    c3pBox(TEX_DARKWOOD, gx - 0.3f, 0.0f, gz - GONG_HALF - 0.16f, gx + 0.3f, 0.12f, gz - GONG_HALF + 0.16f, 0.5f, 0);
    c3pBox(TEX_DARKWOOD, gx - 0.3f, 0.0f, gz + GONG_HALF - 0.16f, gx + 0.3f, 0.12f, gz + GONG_HALF + 0.16f, 0.5f, 0);

    // the disc swings from the bar when it's rung, then settles
    int t = s->bossGongRing;
    float swing = t < 240 ? sinf(t * 0.22f) * 0.32f * expf(-t / 55.0f) : 0.0f;
    const float cy = 1.32f, R = 0.62f, hang = 2.22f;                  // disc middle height, radius, bar height
    float ca = cosf(swing), sa = sinf(swing);
    // point on the disc: (dz across, dy up) from its middle, d = in front (+x) of its plane
    #define GP(out, dz, dy, d) do { float ly = cy + (dy) - hang, lx = (d); \
        out[0] = gx + lx * ca - ly * sa; out[1] = hang + lx * sa + ly * ca; out[2] = gz + (dz); } while (0)
    // ropes from the bar to the rim
    float lc[3];
    c3pLight(gx, 1.8f, gz, 0.8f, lc);
    float rope[3] = { 0.55f * lc[0], 0.42f * lc[1], 0.28f * lc[2] };
    for (int sd = -1; sd <= 1; sd += 2) {
        float p[4][3];
        GP(p[0], sd * 0.38f - 0.025f, hang - cy, 0.02f); GP(p[1], sd * 0.38f + 0.025f, hang - cy, 0.02f);
        GP(p[2], sd * 0.36f + 0.025f, R * 0.7f, 0.02f);  GP(p[3], sd * 0.36f - 0.025f, R * 0.7f, 0.02f);
        meshQuad(TEX_MISC, p, WUV, rope);
    }
    // bronze disc: rim, a darker ring, the raised middle; lit like everything else
    float light[3];
    c3pLight(gx + 0.6f, cy, gz, 0.9f, light);
    const float BRONZE[3] = { 0.85f, 0.58f, 0.25f }, DARK[3] = { 0.52f, 0.33f, 0.14f }, BOSSC[3] = { 1.0f, 0.78f, 0.4f };
    const int SEG = 16;
    for (int i = 0; i < SEG; i++) {
        float a0 = i * 2 * M_PI / SEG, a1 = (i + 1) * 2 * M_PI / SEG;
        static const float RING[4][3] = { { 1.0f, 0.82f, 0.03f }, { 0.82f, 0.62f, 0.05f }, { 0.62f, 0.3f, 0.07f }, { 0.3f, 0.0f, 0.1f } };
        for (int k = 0; k < 4; k++) {                                   // rings from the rim inward (outer, inner, d)
            const float* col = k == 0 ? BRONZE : k == 1 ? DARK : k == 2 ? BRONZE : BOSSC;
            float p[4][3];
            GP(p[0], sinf(a0) * R * RING[k][0], cosf(a0) * R * RING[k][0], RING[k][2]);
            GP(p[1], sinf(a1) * R * RING[k][0], cosf(a1) * R * RING[k][0], RING[k][2]);
            GP(p[2], sinf(a1) * R * RING[k][1], cosf(a1) * R * RING[k][1], RING[k][2]);
            GP(p[3], sinf(a0) * R * RING[k][1], cosf(a0) * R * RING[k][1], RING[k][2]);
            float c[3];
            float sh = 0.8f + 0.25f * cosf(a0 - 0.6f);                     // light from the top-left
            for (int j = 0; j < 3; j++) c[j] = col[j] * light[j] * sh;
            meshQuad(TEX_MISC, p, WUV, c);
        }
        float p[4][3];                                                  // the rim's edge and back
        GP(p[0], sinf(a0) * R, cosf(a0) * R, 0.03f); GP(p[1], sinf(a1) * R, cosf(a1) * R, 0.03f);
        GP(p[2], sinf(a1) * R, cosf(a1) * R, -0.06f); GP(p[3], sinf(a0) * R, cosf(a0) * R, -0.06f);
        float c[3] = { DARK[0] * light[0], DARK[1] * light[1], DARK[2] * light[2] };
        meshQuad(TEX_MISC, p, WUV, c);
        GP(p[0], sinf(a0) * R, cosf(a0) * R, -0.06f); GP(p[1], sinf(a1) * R, cosf(a1) * R, -0.06f);
        GP(p[2], 0, 0, -0.06f); GP(p[3], 0, 0, -0.06f);
        meshQuad(TEX_MISC, p, WUV, c);
    }
    // waiting to be rung: a slow red-gold glow ring around the rim (brighter once you rang it in co-op)
    float pulse = 0.5f + 0.5f * sinf(s->frame * 0.09f);
    float gcol[3] = { 1.0f, 0.42f, 0.22f };
    float gk = s->bossGongVoted ? 1.15f : 0.55f + 0.5f * pulse;
    for (int i = 0; i < SEG; i++) {
        float a0 = i * 2 * M_PI / SEG, a1 = (i + 1) * 2 * M_PI / SEG;
        float p[4][3];
        GP(p[0], sinf(a0) * R * 1.16f, cosf(a0) * R * 1.16f, 0.0f); GP(p[1], sinf(a1) * R * 1.16f, cosf(a1) * R * 1.16f, 0.0f);
        GP(p[2], sinf(a1) * R * 1.03f, cosf(a1) * R * 1.03f, 0.0f); GP(p[3], sinf(a0) * R * 1.03f, cosf(a0) * R * 1.03f, 0.0f);
        glowQuad(p, gcol, gk);
    }
    // rung: rings of sound spread out from it and fade
    if (t < 70) {
        for (int w = 0; w < 2; w++) {
            float tt = (t - w * 14) / 56.0f;
            if (tt < 0 || tt > 1) continue;
            float rad = R * (1.2f + tt * 2.2f), fade = (1.0f - tt) * 0.9f;
            float wc[3] = { 1.0f, 0.85f, 0.5f };
            for (int i = 0; i < 20; i++) {
                float a0 = i * 2 * M_PI / 20, a1 = (i + 1) * 2 * M_PI / 20;
                float p[4][3];
                GP(p[0], sinf(a0) * rad, cosf(a0) * rad, 0.1f + tt * 0.5f); GP(p[1], sinf(a1) * rad, cosf(a1) * rad, 0.1f + tt * 0.5f);
                GP(p[2], sinf(a1) * (rad - 0.05f), cosf(a1) * (rad - 0.05f), 0.1f + tt * 0.5f);
                GP(p[3], sinf(a0) * (rad - 0.05f), cosf(a0) * (rad - 0.05f), 0.1f + tt * 0.5f);
                glowQuad(p, wc, fade);
            }
        }
    }
    #undef GP
    // sparks drifting up off it while it waits
    if (!s->bossGongVoted)
        for (int i = 0; i < 4; i++) {
            float tt = fmodf(s->frame * 0.01f + i * 0.25f, 1.0f);
            float col[3] = { 1.3f, 0.6f, 0.3f };
            c3pSprite(MT_SPARK, gx + 0.15f, cy + R * 0.9f + tt * 0.8f, gz + sinf(i * 2.1f + s->frame * 0.03f) * 0.5f, 0.05f * (1.0f - tt), col);
        }
}
