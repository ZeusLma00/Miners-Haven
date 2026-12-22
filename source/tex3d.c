#include "tex3d.h"
#include "celdeco3d.h"
#include "toolmat3d.h"
#include <string.h>
#include <stdbool.h>
#include <stdlib.h>
#include <math.h>

_Static_assert(TM_ATLAS == TX_MISC_SIZE, "the tool materials are laid out for the misc atlas size");

static uint32_t h32(uint32_t n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static int clampi(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static uint32_t rgba(int r, int g, int b, int a) {
    return ((uint32_t)clampi(r) << 24) | ((uint32_t)clampi(g) << 16) | ((uint32_t)clampi(b) << 8) | (uint32_t)clampi(a);
}
static uint32_t shade(const uint8_t* c, int pct) { return rgba(c[0] * pct / 100, c[1] * pct / 100, c[2] * pct / 100, 255); }
static uint32_t mix(const uint8_t* a, const uint8_t* b, int t) {   // t 0..100
    return rgba(a[0] + (b[0] - a[0]) * t / 100, a[1] + (b[1] - a[1]) * t / 100, a[2] + (b[2] - a[2]) * t / 100, 255);
}

int tex3dSize(int id) { return id == TX_MISC ? TX_MISC_SIZE : TX_SIZE; }

void tex3dMiscUV(int tile, float* u0, float* v0, float* u1, float* v1) {
    const float s = 1.0f / TX_MISC_SIZE, in = 0.02f;
    int px = (tile % 8) * 16, py = (tile / 8) * 16;
    *u0 = (px + in) * s;       *u1 = (px + 16 - in) * s;
    *v0 = 1.0f - (py + in) * s; *v1 = 1.0f - (py + 16 - in) * s;
}

#define N TX_SIZE
static void grass(uint32_t* o, const Tex3dPalette* p) {
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            uint32_t h = h32(x * 131 + y * 7919 + 17);
            int v = 88 + (int)(h % 18);                                       // speckle
            if (((x / 8) + (y / 8)) % 2 == 0) v += 3;                          // soft checker so distance reads
            o[y * N + x] = shade(p->grass, v);
        }
    for (int i = 0; i < 90; i++) {                                            // blades (2D tufts)
        uint32_t h = h32(i * 977 + 3);
        int x = h % N, y = (h >> 8) % N;
        for (int k = 0; k < 3; k++) o[((y + N - k) % N) * N + x] = shade(i % 2 ? p->tuft : p->grassTop, 100 - k * 6);
    }
    for (int i = 0; i < 7; i++) {                                             // a few flowers
        uint32_t h = h32(i * 4111 + 99);
        int x = h % (N - 2), y = (h >> 9) % (N - 2);
        const uint8_t* c = p->flower[i % 4];
        o[y * N + x + 1] = shade(c, 100); o[(y + 1) * N + x] = shade(c, 100);
        o[(y + 1) * N + x + 2] = shade(c, 100); o[(y + 2) * N + x + 1] = shade(c, 100);
        o[(y + 1) * N + x + 1] = rgba(255, 235, 120, 255);
    }
}
// ---- town floor: cobblestones (rounded stones of a few tones, dark joints, a
// little moss/snow in the cracks), tiling seamlessly every 64 pixels ----
#define CB_CELLS 7                                   // stones per row/column of the tile
static void cobbleSite(int cx, int cy, float* fx, float* fy) {   // jittered stone centre (wraps)
    cx = (cx % CB_CELLS + CB_CELLS) % CB_CELLS; cy = (cy % CB_CELLS + CB_CELLS) % CB_CELLS;
    uint32_t h = h32(cx * 73 + cy * 151 + 11);
    *fx = (cx + 0.5f + ((int)(h % 100) - 50) / 160.0f) * (64.0f / CB_CELLS);
    *fy = (cy + 0.5f + ((int)((h >> 8) % 100) - 50) / 160.0f) * (64.0f / CB_CELLS);
}
static void cobbleAt(float x, float y, int* id, float* edge) {   // which stone, and how far inside its edge
    float c = 64.0f / CB_CELLS;
    int gx = (int)(x / c), gy = (int)(y / c);
    float d1 = 1e9f, d2 = 1e9f; int best = 0;
    for (int j = -2; j <= 2; j++)
        for (int i = -2; i <= 2; i++) {
            float fx, fy;
            cobbleSite(gx + i, gy + j, &fx, &fy);
            fx += (float)((gx + i) - ((gx + i) % CB_CELLS + CB_CELLS) % CB_CELLS) * c;
            fy += (float)((gy + j) - ((gy + j) % CB_CELLS + CB_CELLS) % CB_CELLS) * c;
            float dx = (x - fx) * 1.0f, dy = (y - fy) * 1.15f;          // a bit wider than tall
            float d = dx * dx + dy * dy;
            if (d < d1) { d2 = d1; d1 = d; best = (((gx + i) % CB_CELLS + CB_CELLS) % CB_CELLS) + (((gy + j) % CB_CELLS + CB_CELLS) % CB_CELLS) * CB_CELLS; }
            else if (d < d2) d2 = d;
        }
    *id = best;
    *edge = (sqrtf(d2) - sqrtf(d1));                 // 0 on the joint, grows toward the middle of a stone
}
static void path(uint32_t* o, const Tex3dPalette* p) {
    uint8_t stone[3], stoneB[3], mortar[3];
    for (int k = 0; k < 3; k++) {
        stone[k]  = (uint8_t)clampi((p->mtn[k] * 55 + p->pebble[k] * 45) / 100 * 112 / 100);
        stoneB[k] = (uint8_t)clampi((p->mtnShade[k] * 40 + p->soil1[k] * 60) / 100 * 118 / 100);
        mortar[k] = (uint8_t)clampi(p->soil3[k] * 70 / 100);
    }
    static int ids[TX_SIZE * TX_SIZE];
    static float edges[TX_SIZE * TX_SIZE];
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) cobbleAt(x + 0.5f, y + 0.5f, &ids[y * N + x], &edges[y * N + x]);
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int id = ids[y * N + x];
            float e = edges[y * N + x];
            uint32_t hs = h32(id * 977 + 5);
            if (e < 1.3f) {                                                   // the joint
                uint32_t hm = h32(x * 31 + y * 17 + 3);
                o[y * N + x] = (hm % 9 == 0) ? shade(p->grass, 80 + (int)(hm % 15)) : shade(mortar, 80 + (int)(hm % 20));
                continue;
            }
            int tone = (int)(hs % 4);                                         // a few kinds of stone
            uint32_t c = tone == 3 ? mix(stone, stoneB, 70) : tone == 2 ? mix(stone, stoneB, 30) : shade(stone, 100);
            int v = 92 + (int)(hs >> 8) % 14 - (int)(h32(x * 7 + y * 13) % 7);
            // rounded: lit from the top-left, the far edge in shadow
            int up = ids[((y + N - 1) % N) * N + x] != id || edges[((y + N - 1) % N) * N + x] < 1.3f;
            int lf = ids[y * N + (x + N - 1) % N] != id || edges[y * N + (x + N - 1) % N] < 1.3f;
            int dn = ids[((y + 1) % N) * N + x] != id || edges[((y + 1) % N) * N + x] < 1.3f;
            int rt = ids[y * N + (x + 1) % N] != id || edges[y * N + (x + 1) % N] < 1.3f;
            if (up || lf) v += 16;
            else if (dn || rt) v -= 18;
            else if (e < 2.4f) v -= 4;
            if (h32(x * 131 + y * 71) % 37 == 0) v -= 14;                     // pits and specks
            o[y * N + x] = rgba(((c >> 24) & 255) * v / 100, ((c >> 16) & 255) * v / 100, ((c >> 8) & 255) * v / 100, 255);
        }
}

// ---- building outsides ----
// Timber-framed plaster (shop, alchemist, market): cream plaster panels between
// dark oak beams, one storey per 32 pixels, cross braces in every other panel.
static void wall(uint32_t* o, const Tex3dPalette* p) {
    (void)p;
    static const uint8_t plaster[3] = { 226, 212, 182 }, oak[3] = { 96, 64, 40 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            uint32_t h = h32(x * 19 + y * 113 + 5);
            int v = 92 + (int)(h % 9);
            if (h32(x / 3 + y * 7 + 77) % 11 == 0) v -= 6;                    // patchy plaster
            uint32_t c = shade(plaster, v);
            int px = x % 32, py = y % 32, panel = (x / 32 + y / 32) & 1;
            bool beam = py < 4 || px < 4;
            bool brace = !beam && panel && (abs(px - py) < 3 || abs(px - (31 - py) - 1) < 3) && py < 28;
            if (beam || brace) {
                int bv = 84 + (int)(h % 12) + ((x + y * 3) % 9 < 2 ? -10 : 0);  // grain
                if (py == 0 || px == 0) bv = 60;                               // joint
                else if (py == 1 && !brace) bv += 14;                          // lit top edge
                c = shade(oak, bv);
            } else if (py == 4 || px == 4) c = shade(plaster, 70);           // shadow under the beam
            o[y * N + x] = c;
        }
}
// Dressed stone (portal, temple, Trophy Hall): pale blocks in a running bond.
static void stone(uint32_t* o, const Tex3dPalette* p) {
    (void)p;
    static const uint8_t st[3] = { 178, 170, 160 }, st2[3] = { 156, 150, 146 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int row = y / 12, py = y % 12;
            int off = (row & 1) * 11;
            int bx = (x + off) % 64 / 22, px = (x + off) % 22;
            uint32_t hb = h32(row * 37 + bx * 11 + 1);
            uint32_t h = h32(x * 29 + y * 61 + 9);
            int v = 90 + (int)(hb % 12) + (int)(h % 7);
            uint32_t c = (hb >> 4) % 3 == 0 ? shade(st2, v) : shade(st, v);
            if (py == 0 || px == 0) c = rgba(96, 88, 84, 255);                // mortar
            else if (py == 1 || px == 1) c = shade(st, 112);                  // bevel catches the light
            else if (py == 11 || px == 21) c = shade(st2, 72);
            else if (h % 41 == 0) c = shade(st2, 76);                         // chips
            o[y * N + x] = c;
        }
}
// Roof slates: overlapping rounded rows, each row's tiles offset by half.
static void roof(uint32_t* o, const Tex3dPalette* p) {
    (void)p;
    static const uint8_t sl[3] = { 84, 92, 118 }, sl2[3] = { 104, 84, 82 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int row = y / 8, py = y % 8;
            int off = (row & 1) * 4, px = (x + off) % 8;
            uint32_t ht = h32(row * 41 + (x + off) / 8 * 7);
            int v = 86 + (int)(ht % 16) + (int)(h32(x * 3 + y * 5) % 6);
            bool round = py >= 6 && (px == 0 || px == 7);                   // rounded bottom corners
            uint32_t c = (ht >> 6) % 5 == 0 ? shade(sl2, v) : shade(sl, v);
            if (px == 0 || round) c = shade(sl, 52);
            else if (py == 7) c = shade(sl, 46);                              // shadow of the row below
            else if (py == 0) c = shade(sl, 112);
            o[y * N + x] = c;
        }
}

static void rock(uint32_t* o, const Tex3dPalette* p) {
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            uint32_t h = h32(x * 53 + y * 101 + 7);
            int band = (y + (int)(h32(x / 6) % 5)) / 9;                       // rough horizontal strata
            int v = 82 + (band % 3) * 7 + (int)(h % 10);
            o[y * N + x] = shade(band % 4 == 1 ? p->mtnShade : p->mtn, v);
        }
    for (int i = 0; i < 14; i++) {                                            // cracks
        uint32_t h = h32(i * 313 + 5);
        int x = h % N, y = (h >> 8) % N;
        for (int k = 0; k < 8; k++) {
            o[(y % N) * N + (x % N)] = shade(p->mtnShade, 55);
            x += (int)(h32(i * 17 + k) % 3) - 1 + N;
            y += 1;
        }
    }
}
static void plank(uint32_t* o, const Tex3dPalette* p) {
    uint8_t wood[3] = { 150, 104, 60 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            int row = y / 8;
            int seamX = (int)(h32(row * 19) % 32) + (row % 2) * 32;
            uint32_t h = h32(x * 3 + y * 977);
            int v = 86 + (int)(h % 8) + ((x + row * 11) % 13 < 2 ? -8 : 0);    // grain
            if (y % 8 == 0) v = 58;                                           // gap between boards
            else if (y % 8 == 1) v += 10;
            if (x % 32 == seamX % 32) v = 64;
            o[y * N + x] = shade(wood, v);
        }
}
static void water(uint32_t* o, const Tex3dPalette* p) {
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            uint32_t h = h32(x * 17 + y * 23);
            int w = (x + (y / 4) * 7) % 16;
            o[y * N + x] = (w < 2 && y % 8 < 2) ? mix(p->waterTop, p->waterShine, 40)
                         : mix(p->waterDeep, p->waterMid, 40 + (int)(h % 25));
        }
}
static void darkwood(uint32_t* o, const Tex3dPalette* p) {
    uint8_t wood[3] = { 96, 64, 38 };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            uint32_t h = h32(x * 5 + y * 331);
            int v = 84 + (int)(h % 10) + ((x % 16) < 2 ? 12 : (x % 16) > 13 ? -14 : 0);
            if (y % 16 == 0) v -= 20;                                         // iron band / joint
            o[y * N + x] = shade(wood, v);
        }
}
#undef N

// ---- misc atlas ----
static uint32_t* M;
static void mp(int tile, int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x > 15 || y > 15) return;
    M[((tile / 8) * 16 + y) * TX_MISC_SIZE + (tile % 8) * 16 + x] = c;
}
static void mfill(int tile, uint32_t c) { for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) mp(tile, x, y, c); }

static void misc(uint32_t* o, const Tex3dPalette* p) {
    M = o;
    memset(o, 0, sizeof(uint32_t) * TX_MISC_SIZE * TX_MISC_SIZE);
    mfill(MT_WHITE, rgba(255, 255, 255, 255));
    for (int r = 0; r < 5; r++) {
        const uint8_t* w = p->chestWood[r]; const uint8_t* t = p->chestTrim[r];
        for (int side = 0; side < 2; side++) {
            int tile = (side ? MT_CHEST_SIDE : MT_CHEST_FRONT) + r;
            for (int y = 0; y < 16; y++)
                for (int x = 0; x < 16; x++) {
                    int v = 90 + (int)(h32(x * 7 + y * 31 + r) % 12);
                    uint32_t c = (y % 5 == 0) ? shade(w, 62) : shade(w, v);   // boards
                    if (x < 2 || x > 13 || y < 2 || y > 13) c = shade(t, 100); // metal frame
                    if (y == 6 || y == 7) c = shade(t, y == 6 ? 110 : 80);     // lid line
                    if (!side && x >= 6 && x <= 9 && y >= 5 && y <= 10) c = shade(t, 120);   // lock
                    if (!side && (x == 7 || x == 8) && y == 8) c = rgba(20, 16, 12, 255);
                    mp(tile, x, y, c);
                }
        }
    }
    // lantern: iron cage around a warm flame (emissive look)
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint32_t c = 0;
            if (y < 2 && x >= 6 && x <= 9) c = rgba(50, 46, 54, 255);
            else if (y >= 2 && y <= 13 && x >= 3 && x <= 12) {
                bool cage = x == 3 || x == 12 || y == 2 || y == 13 || x == 7 || x == 8;
                int dx = x - 7, dy = y - 8;
                int d = dx * dx + dy * dy;
                c = cage ? rgba(60, 54, 62, 255) : d < 6 ? rgba(255, 250, 200, 255) : rgba(255, 196, 90, 255);
            }
            if (c) mp(MT_LANTERN, x, y, c);
        }
    // rails seen from above: two steel rails on wooden ties (see-through between ties)
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            uint32_t c = 0;
            if (y % 8 < 3 && x >= 1 && x <= 14) c = rgba(110, 76, 46, 255);
            if (x == 3 || x == 12) c = rgba(170, 176, 186, 255);
            if (x == 4 || x == 13) c = rgba(110, 114, 124, 255);
            if (c) mp(MT_RAIL, x, y, c);
        }
    // spark: a 4-point star
    for (int i = 0; i < 16; i++) {
        int a = 255 - (i < 8 ? (7 - i) : (i - 8)) * 30;
        mp(MT_SPARK, i, 7, rgba(255, 255, 255, a)); mp(MT_SPARK, i, 8, rgba(255, 255, 255, a));
        mp(MT_SPARK, 7, i, rgba(255, 255, 255, a)); mp(MT_SPARK, 8, i, rgba(255, 255, 255, a));
    }
    for (int y = 0; y < 16; y++)          // dot: a round particle
        for (int x = 0; x < 16; x++) {
            int dx = 2 * x - 15, dy = 2 * y - 15;
            if (dx * dx + dy * dy < 15 * 15) mp(MT_DOT, x, y, rgba(255, 255, 255, 255));
        }
    for (int y = 0; y < 16; y++)          // sign board
        for (int x = 0; x < 16; x++) {
            uint32_t c = (x == 0 || x == 15 || y == 0 || y == 11) ? rgba(90, 60, 36, 255) : rgba(176, 130, 80, 255);
            if (y > 11) c = (x >= 6 && x <= 9) ? rgba(90, 60, 36, 255) : 0;
            if (c) mp(MT_SIGN, x, y, c);
        }
    for (int y = 0; y < 16; y++)          // tent canvas (co-op camp): stripes
        for (int x = 0; x < 16; x++)
            mp(MT_TENT, x, y, ((x / 4) % 2) ? rgba(230, 220, 190, 255) : rgba(70, 140, 200, 255));
    for (int y = 0; y < 16; y++)          // flag
        for (int x = 0; x < 16; x++)
            if (x == 0 || (y < 9 && x < 14 - y / 2)) mp(MT_FLAG, x, y, x == 0 ? rgba(80, 60, 40, 255) : rgba(240, 200, 60, 255));
    for (int y = 0; y < 16; y++)          // mine cart side: riveted iron
        for (int x = 0; x < 16; x++) {
            uint32_t c = rgba(96, 100, 112, 255);
            if (y < 2) c = rgba(140, 146, 158, 255);
            if ((x == 2 || x == 13) && y % 4 == 2) c = rgba(170, 176, 186, 255);
            if (y > 13) c = rgba(60, 62, 70, 255);
            mp(MT_CART, x, y, c);
        }
    for (int y = 0; y < 16; y++)          // rope
        for (int x = 6; x < 10; x++) mp(MT_ROPE, x, y, ((x + y) % 4 < 2) ? rgba(190, 160, 110, 255) : rgba(150, 120, 80, 255));
    for (int y = 0; y < 16; y++)          // soft glow square (alpha-tested: a round blob)
        for (int x = 0; x < 16; x++) {
            int dx = 2 * x - 15, dy = 2 * y - 15;
            int d = dx * dx + dy * dy;
            if (d < 225) mp(MT_GLOW, x, y, rgba(255, 255, 255, 255 - d));
        }
    // ---- ambient particle shapes (amb3d.c), drawn in greys so the vertex color tints them ----
    for (int y = 0; y < 16; y++)          // leaf: a pointed oval with a center vein
        for (int x = 0; x < 16; x++) {
            float u = (x - 7.5f) / 4.6f, v = (y - 7.5f) / 7.5f;
            float wv = 1.0f - v * v;                       // narrows to points top and bottom
            if (u * u < wv * wv && y > 0 && y < 15) {
                int g = (x == 7 || x == 8) ? 170 : (x < 7 ? 255 : 215);
                if (y > 11 && (x == 7 || x == 8)) g = 140;
                mp(MT_LEAF, x, y, rgba(g, g, g, 255));
            }
            if (y == 15 && x == 8) mp(MT_LEAF, x, y, rgba(120, 120, 120, 255));   // stalk
        }
    for (int arm = 0; arm < 6; arm++) {   // snowflake: 6 arms, each with a little V branch
        float an = arm * 1.0472f, ca = cosf(an), sa = sinf(an);
        for (int r = 0; r <= 7; r++) {
            int x = (int)floorf(7.5f + ca * r + 0.5f), y = (int)floorf(7.5f + sa * r + 0.5f);
            if (x >= 0 && x < 16 && y >= 0 && y < 16) mp(MT_FLAKE, x, y, rgba(255, 255, 255, 255));
        }
        for (int sd = -1; sd <= 1; sd += 2)
            for (int r = 1; r <= 2; r++) {
                float bn = an + sd * 0.9f;
                int x = (int)floorf(7.5f + ca * 4.5f + cosf(bn) * r + 0.5f), y = (int)floorf(7.5f + sa * 4.5f + sinf(bn) * r + 0.5f);
                if (x >= 0 && x < 16 && y >= 0 && y < 16) mp(MT_FLAKE, x, y, rgba(225, 235, 255, 255));
            }
    }
    for (int y = 6; y < 10; y++) for (int x = 6; x < 10; x++) mp(MT_FLAKE, x, y, rgba(255, 255, 255, 255));
    for (int y = 0; y < 16; y++)          // butterfly: two pairs of wings and a dark body
        for (int x = 0; x < 16; x++) {
            float ux = fabsf(x - 7.5f);
            bool up = y < 9, in = false;
            if (up) { float a = (ux - 4.5f) / 3.6f, b = (y - 4.5f) / 4.2f; in = a * a + b * b < 1.0f; }
            else    { float a = (ux - 3.5f) / 2.8f, b = (y - 11.0f) / 3.4f; in = a * a + b * b < 1.0f; }
            if (in) {
                int g = up ? 255 : 220;
                if (up && ux > 6.5f && y > 2 && y < 6) g = 120;            // wing spots
                mp(MT_WING, x, y, rgba(g, g, g, 255));
            }
            if ((x == 7 || x == 8) && y > 2 && y < 14) mp(MT_WING, x, y, rgba(60, 50, 50, 255));
        }
    for (int y = 0; y < 16; y++)          // fluff: a dandelion seed (a tuft of fine hairs on a stem)
        for (int x = 0; x < 16; x++) {
            float dx = x - 7.5f, dy = y - 6.0f;
            float d = sqrtf(dx * dx + dy * dy);
            if (d < 5.5f && ((x + y) % 2 == 0 || d < 2.2f)) mp(MT_FLUFF, x, y, rgba(255, 255, 255, 255));
            if ((x == 7 || x == 8) && y >= 11 && y <= 14) mp(MT_FLUFF, x, y, rgba(190, 180, 160, 255));
        }
    for (int y = 0; y < 16; y++)          // orb: a bright core in a paler shell
        for (int x = 0; x < 16; x++) {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            if (d < 15 * 15) mp(MT_ORB, x, y, d < 6 * 6 ? rgba(255, 255, 255, 255) : d < 11 * 11 ? rgba(220, 220, 230, 255) : rgba(160, 160, 175, 255));
        }
    for (int y = 0; y < 16; y++)          // petal: a rounded teardrop
        for (int x = 0; x < 16; x++) {
            float u = (x - 7.5f) / 5.0f, v = (y - 9.0f) / 6.0f;
            float wv = 1.0f - (v < 0 ? v * v * 0.9f : v * v);
            if (u * u < wv && y > 2) mp(MT_PETAL, x, y, rgba(x < 7 ? 255 : 225, x < 7 ? 255 : 225, x < 7 ? 255 : 225, 255));
        }
    for (int y = 0; y < 16; y++)          // coin: a gold disc with a dark rim, a raised star and a shine
        for (int x = 0; x < 16; x++) {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            if (d >= 15 * 15) continue;
            uint32_t c = rgba(236, 178, 40, 255);                              // face
            if (d >= 12 * 12) c = rgba(170, 108, 22, 255);                      // rim
            else if (d >= 10 * 10) c = rgba(255, 214, 84, 255);                 // raised edge
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
            if (d < 9 * 9 && (ax <= 1 || ay <= 1 || ax == ay) && d < 7 * 7) c = rgba(255, 236, 140, 255);   // star
            if (dx < -2 && dy < -2 && d < 11 * 11 && d > 6 * 6 && dx > dy - 6) c = rgba(255, 250, 215, 255);  // shine
            mp(MT_COIN, x, y, c);
        }
    for (int y = 0; y < 16; y++)                 // the swing trail: bright along the tip's edge (row 0), see-through
        for (int x = 0; x < 16; x++) {           // inside, fading along u and dithered away at the end
            int a = 232 - 80 * x / 15 - 5 * y - (y == 0 ? 30 : 0);
            if (x >= 11 && ((x + y) & 1)) a = 0;
            int v = 255 - 45 * x / 15 - 50 * y / 15;
            mp(MT_TRAIL, x, y, a > 128 ? rgba(v, v, v, a) : 0);
        }
    celDecoTiles(o);                           // the Celestial World's decorations (celdeco3d.c)
    toolmat3dBake(o);                          // the crafted tools' materials fill the rest of the atlas
}

void tex3dBuild(int id, uint32_t* out, const Tex3dPalette* p) {
    switch (id) {
    case TX_GRASS:    grass(out, p); break;
    case TX_PATH:     path(out, p); break;
    case TX_ROCK:     rock(out, p); break;
    case TX_PLANK:    plank(out, p); break;
    case TX_WATER:    water(out, p); break;
    case TX_DARKWOOD: darkwood(out, p); break;
    case TX_WALL:     wall(out, p); break;
    case TX_STONE:    stone(out, p); break;
    case TX_ROOF:     roof(out, p); break;
    default:          misc(out, p); break;
    }
}
