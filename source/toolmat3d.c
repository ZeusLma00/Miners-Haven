// Tool materials: the textures and finishes of the crafted pickaxes and drills. See toolmat3d.h.
//
// Each tile is 32 x 32 texels, seamless both ways (a tool's faces repeat it every 16 voxels;
// vox3d.c voxMeshCell keeps every quad inside one repeat), painted procedurally with a pixel-art
// eye: shapes 2+ texels big (a voxel is 2 x 2 texels), a few single-texel sparks and scratches.
// Gray tiles are tinted to the part's palette color by the vertex color; the few colored ones
// (nebula clouds, molten cracks, gold-veined marble, white-hot metal) carry their own colors.
// Decal tiles (eyes, gems, orbs) are stretched over a whole face instead of repeating.
#include "toolmat3d.h"
#include "vox3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define TP TM_TILE_PX
#define TWO_PI 6.2831853f

// ===================================================================
//  Tiles
// ===================================================================
enum {
    T_WOOD, T_WOODHEAD, T_ROPE, T_LEATHER, T_HAMMER, T_BRUSH, T_POLISH, T_RIVET, T_FILIGREE, T_PATINA,
    T_FACET, T_GEM, T_CORE, T_EYE, T_ICE, T_FROST, T_SCALE, T_SCALE_S, T_HORN, T_SWIRL, T_RUNES, T_GLASS,
    T_FIBER, T_CAP, T_LIQUID, T_MARBLE, T_LEAF, T_PETAL, T_STARS, T_VELVET, T_ACID,
    T_FROSTMETAL, T_MITHRIL, T_VOIDSTEEL,
    T_NEBULA, T_GOLDMARBLE, T_MOLTEN, T_HOTMETAL,
    NUM_T
};
#define TM_MAX_TILES 48
#define MP (TP / 2)                        // the soft tiles: 1 texel a voxel, four to a tile slot
_Static_assert(NUM_T + (NUM_T + 3) / 4 <= TM_MAX_TILES, "the material tiles (sharp + soft) must fit beside and below the 128 x 128 grid");

static float W[TP][TP][3];                 // the tile being painted (0..1)

static unsigned hs(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(int x, int y, int seed) {  // 0..1
    return (hs((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)seed * 83492791u) & 0xffffff) * (1.0f / 16777216.0f);
}
static int wr(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float smooth(float a, float b, float x) { float t = cl((x - a) / (b - a)); return t * t * (3 - 2 * t); }
// value noise that wraps round the tile: cx x cy lattice cells across it
static float vn(float x, float y, int cx, int cy, int seed) {
    float fx = x * cx / (float)TP, fy = y * cy / (float)TP;
    int ix = (int)floorf(fx), iy = (int)floorf(fy);
    float tx = fx - ix, ty = fy - iy;
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty);
    float a = hf(wr(ix, cx), wr(iy, cy), seed), b = hf(wr(ix + 1, cx), wr(iy, cy), seed);
    float c = hf(wr(ix, cx), wr(iy + 1, cy), seed), d = hf(wr(ix + 1, cx), wr(iy + 1, cy), seed);
    float top = a + (b - a) * tx, bot = c + (d - c) * tx;
    return top + (bot - top) * ty;
}
static float fbm(float x, float y, int c, int oct, int seed) {
    float s = 0, a = 0.5f, n = 0;
    for (int i = 0; i < oct; i++) { s += a * vn(x, y, c << i, c << i, seed + i * 17); n += a; a *= 0.5f; }
    return s / n;
}
static void gray(int x, int y, float v) { v = cl(v); W[wr(y, TP)][wr(x, TP)][0] = v; W[wr(y, TP)][wr(x, TP)][1] = v; W[wr(y, TP)][wr(x, TP)][2] = v; }
static void put(int x, int y, float r, float g, float b) { float* o = W[wr(y, TP)][wr(x, TP)]; o[0] = cl(r); o[1] = cl(g); o[2] = cl(b); }
static float G(int x, int y) { return W[wr(y, TP)][wr(x, TP)][0]; }
static void add(int x, int y, float d) { gray(x, y, G(x, y) + d); }
static float qz(float v, float step) { return floorf(v / step + 0.5f) * step; }   // a few flat shades, like pixel art
// wrapped offset from a to b (shortest way round the tile)
static float wd(float a, float b) { float d = a - b; if (d > TP * 0.5f) d -= TP; if (d < -TP * 0.5f) d += TP; return d; }

typedef struct { float x, y; } P2;
static void scatter(P2* p, int n, int seed) { for (int i = 0; i < n; i++) { p[i].x = hf(i, 1, seed) * TP; p[i].y = hf(i, 2, seed) * TP; } }
// nearest (d1, its offset dx, dy) and second nearest (d2) of n wrapped points
static void worley(float x, float y, const P2* p, int n, float* d1, float* d2, float* ox, float* oy, int* id) {
    *d1 = *d2 = 1e9f; *ox = *oy = 0; *id = 0;
    for (int i = 0; i < n; i++) {
        float dx = wd(x, p[i].x), dy = wd(y, p[i].y), d = sqrtf(dx * dx + dy * dy);
        if (d < *d1) { *d2 = *d1; *d1 = d; *ox = dx; *oy = dy; *id = i; }
        else if (d < *d2) *d2 = d;
    }
}
// a line of texels from (x0, y0) going `len` steps at angle a (wrapping round the tile)
static void stroke(float x0, float y0, float a, int len, float v) {
    for (int i = 0; i <= len; i++) gray((int)floorf(x0 + cosf(a) * i), (int)floorf(y0 + sinf(a) * i), v);
}


// ---- wood ----
// Grain along the tile's x (a handle's length): growth rings that darken into a crisp late-wood
// line, wavy, bending round a knot; pores as short dashes along the grain.
static void woodGrain(int seed, float rings, float wave, int knots, float base) {
    float kx[2], ky[2];
    for (int k = 0; k < knots; k++) { kx[k] = 4.0f + hf(k, 0, seed + 5) * 24.0f; ky[k] = 4.0f + hf(k, 1, seed + 5) * 24.0f; }
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float yy = y + wave * (fbm(x, y, 2, 2, seed) - 0.5f) * 2.0f;
        float knotV = -1.0f;
        for (int k = 0; k < knots; k++) {
            float dx = wd(x + 0.5f, kx[k]), dy = wd(y + 0.5f, ky[k]);
            float e = sqrtf(dx * dx * 0.30f + dy * dy);                 // a knot is long along the grain
            yy += (dy >= 0 ? 1.0f : -1.0f) * 3.2f * expf(-e * e / 9.0f);   // the rings swell round it
            if (e < 2.2f) knotV = e < 1.0f ? 0.42f : 0.56f + 0.12f * (e - 1.0f);
        }
        float ph = yy * rings / TP;
        ph -= floorf(ph);
        float v = base + 0.06f - 0.17f * smooth(0.45f, 0.86f, ph);   // early wood light, late wood darker
        if (ph > 0.86f && ph < 0.95f) v = base - 0.24f;             // the ring's sharp edge
        else if (ph >= 0.95f) v = base + 0.09f;                      // the next ring's first light wood
        v += 0.035f * (vn(x, y, 2, 16, seed + 2) - 0.5f);
        if (hf(x / 3, y, seed + 3) > 0.93f && ph < 0.7f) v -= 0.09f;  // pores
        if (knotV >= 0) v = knotV;
        gray(x, y, qz(v, 0.03f));
    }
}
static void tWood(void) { woodGrain(11, 5.0f, 2.6f, 1, 0.80f); }
static void tWoodHead(void) {   // the Wooden Pickaxe's carved head: wider rings, adze cuts
    woodGrain(21, 3.0f, 3.5f, 1, 0.80f);
    for (int i = 0; i < 6; i++) {
        int x0 = (int)(hf(i, 0, 23) * TP), y0 = (int)(hf(i, 1, 23) * TP);
        for (int k = 0; k < 5; k++) { add(x0 + k, y0 + k / 3, -0.10f); add(x0 + k, y0 + k / 3 + 1, 0.08f); }
    }
}
static void tRope(void) {       // twine: two strands twisting round, fibres, a dark gap between turns
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int s = wr(x + y, 4);
        static const float P[4] = { 0.98f, 0.88f, 0.72f, 0.50f };
        float v = P[s] + 0.05f * (hf(x, y, 31) - 0.5f);
        if (s == 1 && hf(x, y, 32) > 0.8f) v = 0.96f;               // a stray fibre
        gray(x, y, qz(v, 0.03f));
    }
}
static void tLeather(void) {    // a wrapped grip: overlapping diagonal turns, stitched, pebbled hide
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int s = wr(x - y, 8);
        float v = 0.82f - 0.025f * s + 0.06f * (vn(x, y, 16, 16, 41) - 0.5f);
        if (s == 0) v = 0.46f;                                     // the seam
        else if (s == 1) v = 0.97f;                                // the next turn's lit edge
        else if (s == 7) v = 0.62f;
        if (s == 4 && wr(x + y, 4) < 2) v = 0.95f;                 // stitches
        gray(x, y, qz(v, 0.03f));
    }
}

// ---- metals ----
static void tHammer(void) {     // hand-hammered: round dents lit inside from the top left, flat between
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, qz(0.84f + 0.03f * (hf(x, y, 51) - 0.5f), 0.03f));
    for (int k = 0; k < 2; k++)                                    // two passes: later dents overlap earlier ones
        for (int i = 0; i < 16; i++) {
            float cx = (i % 4) * 8.0f + 4.0f + (hf(i, k, 52) - 0.5f) * 4.0f + k * 4.0f;
            float cy = (i / 4) * 8.0f + 4.0f + (hf(i, k + 2, 52) - 0.5f) * 4.0f + k * 4.0f;
            float r = 2.6f + hf(i, k + 4, 52) * 1.4f;
            if (k && hf(i, 9, 52) > 0.55f) continue;
            for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
                if (d > r) continue;
                float lit = (dx + dy) / (1.414f * r);              // the far wall faces the light
                gray(x, y, qz(0.80f + 0.17f * lit * (0.4f + 0.6f * d / r), 0.03f));
                if (d > r - 0.8f && dx + dy < -r * 0.5f) gray(x, y, 0.98f);   // the lip catching the light
            }
        }
}
static void tBrush(void) {      // brushed: fine streaks along the length, a few bright scuffs
    for (int y = 0; y < TP; y++) {
        float row = 0.82f + 0.12f * (hf(0, y, 61) - 0.5f);
        for (int x = 0; x < TP; x++) {
            float v = row + 0.08f * (vn(x, y, 4, 32, 62) - 0.5f) + 0.025f * (hf(x, y, 63) - 0.5f);
            if (hf(x / 6, y, 64) > 0.93f) v += 0.10f;
            if (hf(x / 3, y, 65) > 0.975f) v -= 0.14f;
            gray(x, y, qz(v, 0.025f));
        }
    }
}
static void tPolish(void) {     // mirror polish: the pixel-art shine (two bright diagonals), hairline scratches
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int d = wr(x + y, TP);
        float v = 0.84f + 0.04f * sinf((x - y) * (TWO_PI / TP)) + 0.015f * (hf(x, y, 71) - 0.5f);
        if (d == 6 || d == 7) v = 1.0f;
        else if (d == 10) v = 0.95f;
        else if (d == 5 || d == 8) v = 0.91f;
        gray(x, y, v);
    }
    for (int i = 0; i < 4; i++) stroke(hf(i, 0, 72) * TP, hf(i, 1, 72) * TP, -0.3f + 0.6f * hf(i, 2, 72), 5 + (int)(hf(i, 3, 72) * 7), 0.97f);
}
static void tRivet(void) {      // plates with seams and domed rivets
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float v = 0.80f + 0.08f * (fbm(x, y, 4, 2, 81) - 0.5f) + 0.02f * (hf(x, y, 82) - 0.5f);
        int yy = y % 16, xx = x % 8;
        if (yy == 0) v = 0.48f; else if (yy == 1) v = 0.95f;
        if (yy >= 6 && yy <= 9 && xx >= 2 && xx <= 5) {           // a rivet: 2 x 2 voxels, lit top left
            static const float R[4][4] = { { 0.90f, 1.0f, 0.98f, 0.84f }, { 1.0f, 0.97f, 0.90f, 0.74f }, { 0.94f, 0.88f, 0.76f, 0.62f }, { 0.78f, 0.70f, 0.60f, 0.54f } };
            v = R[yy - 6][xx - 2];
        }
        gray(x, y, qz(v, 0.03f));
    }
}
static void tFiligree(void) {   // chased ornament: an engraved lozenge lattice, a punched dot in each
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int p = wr(x + y, 8), q = wr(x - y, 8);
        float v = 0.90f + 0.04f * (vn(x, y, 8, 8, 91) - 0.5f);
        if (p == 0 || q == 0) v = 0.54f;                           // the grooves
        else if (p == 1 || q == 1) v = 1.0f;                       // their lit far walls
        if (wr(x, 8) == 4 && wr(y, 8) == 0) v = 0.60f;             // punched dots in the lozenges
        if (wr(x, 8) == 0 && wr(y, 8) == 4) v = 0.60f;
        gray(x, y, v);
    }
}
static void tPatina(void) {     // verdigris: soft crusty blotches over the metal, grit
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f = fbm(x, y, 4, 3, 101);
        float v = f > 0.52f ? 0.90f + 0.12f * (f - 0.52f) : 0.68f + 0.30f * f;
        float s = hf(x, y, 102);
        if (s > 0.94f) v += 0.10f; else if (s < 0.05f) v -= 0.10f;
        gray(x, y, qz(v, 0.05f));
    }
}

// ---- gems, ice ----
static void tFacet(void) {      // cut crystal: each 4 x 4 voxel cell split into four facets
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int lx = x % 8, ly = y % 8, c = (x / 8) + (y / 8) * 4;
        int tri = lx > ly ? (lx + ly < 7 ? 0 : 1) : (lx + ly < 7 ? 2 : 3);
        static const float B[4] = { 1.0f, 0.74f, 0.56f, 0.86f };
        float v = B[(tri + (int)(hf(c, 0, 111) * 4)) & 3];
        if (lx == ly || lx + ly == 7) v = 1.0f;                    // facet edges
        if (lx == 0 || ly == 0) v = 0.50f;                         // the cell's girdle
        gray(x, y, v);
    }
}
static void tGem(void) {        // decal: a brilliant-cut gem seen face on
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float dx = x + 0.5f - 16.0f, dy = y + 0.5f - 16.0f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
        float v;
        if (r < 6.5f) v = 0.94f + 0.06f * (1.0f - r / 6.5f);                         // the table
        else if (r < 12.5f) {                                                         // crown facets
            int sec = (int)floorf((a + (float)M_PI) / (TWO_PI / 8.0f));
            v = ((sec & 1) ? 0.60f : 0.82f) + 0.14f * cosf(a + 2.36f);
        } else if (r < 14.5f) v = 0.46f;                                              // girdle
        else v = 0.36f;                                                               // the setting
        gray(x, y, v);
    }
    for (int i = -1; i <= 1; i++) { gray(10 + i, 10, 1.0f); gray(10, 10 + i, 1.0f); }  // a sparkle
    gray(20, 19, 1.0f); gray(21, 20, 0.96f);
}
static void tCore(void) {       // decal: a glowing orb
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float dx = x + 0.5f - 16.0f, dy = y + 0.5f - 16.0f, r = sqrtf(dx * dx + dy * dy) / 16.0f;
        float v = 1.0f - 0.5f * powf(r > 1 ? 1 : r, 1.6f);
        if (r > 0.55f && r < 0.68f) v += 0.10f;                    // a ring of light inside
        gray(x, y, qz(v, 0.04f));
    }
    for (int y = 8; y < 12; y++) for (int x = 9; x < 13; x++) gray(x, y, 1.0f);   // the highlight
}
static void tEye(void) {        // decal: a dragon's eye, a black slit in a glowing iris
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float dx = x + 0.5f - 16.0f, dy = y + 0.5f - 16.0f, r = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
        float v = 0.98f - 0.40f * (r / 16.0f) * (r / 16.0f);
        v *= 0.90f + 0.10f * sinf(a * 14.0f);                      // iris fibres
        if (r > 13.5f) v = 0.32f;                                  // the dark rim
        float half = 2.4f * (1.0f - (dy / 14.0f) * (dy / 14.0f));
        if (fabsf(dx) < half) v = 0.05f;                           // the slit
        else if (fabsf(dx) < half + 1.0f) v *= 0.75f;
        gray(x, y, v);
    }
    for (int y = 7; y < 10; y++) for (int x = 9; x < 12; x++) gray(x, y, 1.0f);   // a wet highlight
}
static void tIce(void) {        // ice: cloudy depths, slanted refraction bands, cracks with a lit edge, bubbles
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float v = 0.76f + 0.22f * (fbm(x, y, 4, 3, 121) - 0.5f);
        int s = wr(x - 2 * y, 16);
        if (s < 2) v += 0.10f; else if (s == 2) v += 0.05f;
        gray(x, y, qz(v, 0.03f));
    }
    for (int i = 0; i < 4; i++) {
        float x = hf(i, 0, 122) * TP, y = hf(i, 1, 122) * TP, a = hf(i, 2, 122) * TWO_PI;
        int len = 9 + (int)(hf(i, 3, 122) * 12);
        for (int k = 0; k < len; k++) {
            a += (hf(i, 10 + k, 123) - 0.5f) * 0.9f;
            x += cosf(a); y += sinf(a);
            gray((int)floorf(x), (int)floorf(y), 0.54f);
            gray((int)floorf(x), (int)floorf(y) - 1, 1.0f);
        }
    }
    for (int i = 0; i < 7; i++) {
        int bx = (int)(hf(i, 0, 124) * TP), by = (int)(hf(i, 1, 124) * TP);
        gray(bx, by, 1.0f); gray(bx + 1, by + 1, 0.66f);
    }
}
static void flake(float cx, float cy, int len, float v) {   // a six-armed frost star
    for (int b = 0; b < 6; b++) {
        float a = b * (TWO_PI / 6.0f) + 0.26f;
        stroke(cx, cy, a, len, v);
        if (len >= 3) {
            float tx = cx + cosf(a) * (len - 1), ty = cy + sinf(a) * (len - 1);
            gray((int)floorf(tx + cosf(a + 1.0f)), (int)floorf(ty + sinf(a + 1.0f)), v * 0.95f);
            gray((int)floorf(tx + cosf(a - 1.0f)), (int)floorf(ty + sinf(a - 1.0f)), v * 0.95f);
        }
    }
}
static void tFrost(void) {      // rime: a crust of frost stars and glittering grains
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, qz(0.72f + 0.10f * (fbm(x, y, 4, 2, 131) - 0.5f), 0.04f));
    for (int i = 0; i < 5; i++) flake(hf(i, 0, 132) * TP, hf(i, 1, 132) * TP, 2 + (int)(hf(i, 2, 132) * 3), 1.0f);
    for (int i = 0; i < 26; i++) gray((int)(hf(i, 0, 133) * TP), (int)(hf(i, 1, 133) * TP), i < 16 ? 1.0f : 0.90f);
}

// ---- scales, horn ----
// Overlapping scales, round end down, each row over the one below: a scale is a 2R-wide box R
// tall with a half disc under it; rows are R apart and offset by R, so each shows a peak between
// the two scales above it and its round end (the classic scale pattern)
static void scales(int R, int seed) {
    int rows = TP / R;
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float v = 0.45f;
        int r0 = (int)floorf((float)y / R);
        for (int rr = r0 - 1; rr <= r0 + 1; rr++) {
            float dy = y + 0.5f - rr * (float)R;                       // 0 = where the round end starts
            float off = (wr(rr, rows) & 1) ? (float)R : 0.0f;
            float dx = x + 0.5f - off;
            dx -= floorf(dx / (2.0f * R) + 0.5f) * 2.0f * R;           // -R..R from the scale's middle
            float d = sqrtf(dx * dx + (dy > 0 ? dy * dy : 0.0f));
            if (dy < -R || d > R) continue;
            float c = 0.94f - 0.20f * ((dy + R) / (2.0f * R)) - 0.08f * (dx / R);
            if (dy > 0.0f && d > R - 1.1f) c = dx < -R * 0.55f ? 0.70f : 0.44f;   // the round edge, in shadow
            else if (fabsf(dx) < 0.7f && dy > -R * 0.5f) c += 0.06f;    // the keel
            else if (dy < -R + 1.2f) c += 0.04f;
            v = c + 0.03f * (hf(x, y, seed) - 0.5f);
            break;                                                      // the higher row is on top
        }
        gray(x, y, qz(v, 0.03f));
    }
}
static void tScale(void) { scales(4, 141); }
static void tScaleS(void) {     // snake / lizard skin: a lattice of small diamond scales
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int u = wr(x + y, 8), v = wr(x - y, 8);
        float c = 0.86f - 0.035f * (u + v) * 0.5f;
        if (u == 0 || v == 0) c = 0.46f;
        else if (u == 1 || v == 1) c = 0.97f;
        c += 0.03f * (hf(x, y, 142) - 0.5f);
        gray(x, y, qz(c, 0.03f));
    }
}
static void tHorn(void) {       // horn and bone: wavy growth ridges
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float ph = (y + 2.0f * (vn(x, y, 4, 4, 151) - 0.5f) * 2.0f) / 4.0f;
        ph -= floorf(ph);
        float v = 0.82f + 0.06f * (vn(x, y, 4, 32, 152) - 0.5f);
        if (ph < 0.25f) v += 0.12f; else if (ph > 0.75f) v -= 0.12f;
        gray(x, y, qz(v, 0.035f));
    }
}

// ---- energy ----
static void tSwirl(void) {      // void energy: four whirlpools, spiral arms of light round dark eyes
    static const float C[4][3] = { { 8, 8, 1 }, { 24, 8, -1 }, { 8, 24, -1 }, { 24, 24, 1 } };
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int best = 0; float bd = 1e9f, bx = 0, by = 0;
        for (int i = 0; i < 4; i++) {
            float dx = wd(x + 0.5f, C[i][0]), dy = wd(y + 0.5f, C[i][1]), d = dx * dx + dy * dy;
            if (d < bd) { bd = d; best = i; bx = dx; by = dy; }
        }
        float r = sqrtf(bd), a = atan2f(by, bx);
        float arm = sinf(a * 2.0f + r * 0.95f * C[best][2]);
        float v = 0.38f + 0.62f * powf(arm > 0 ? arm : 0, 2.5f);
        v *= 1.0f - 0.3f * (r / 11.0f > 1 ? 1 : r / 11.0f);
        if (r < 1.5f) v = 0.25f;                                   // the eye of each whirl: dark
        gray(x, y, qz(v, 0.04f));
    }
    for (int i = 0; i < 8; i++) gray((int)(hf(i, 0, 161) * TP), (int)(hf(i, 1, 161) * TP), 1.0f);
}
static void tRunes(void) {      // frost runes: eight glyphs, lines of light with a soft halo
    static const char* GL[8][5] = {
        { "x.x", "xx.", "x..", "xx.", "x.x" }, { ".x.", "xxx", ".x.", ".x.", ".x." }, { "x..", "xx.", "x.x", "xx.", "x.." }, { "x.x", "x.x", ".x.", "x.x", "x.x" },
        { "xxx", "x..", "xx.", "x..", "x.." }, { ".x.", "x.x", "x.x", ".x.", ".x." }, { "x..", "x.x", "xxx", "x.x", "..x" }, { "xx.", "x.x", "xx.", "x..", "x.." } };
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, 0.34f + 0.06f * (vn(x, y, 8, 8, 171) - 0.5f));
    for (int g = 0; g < 8; g++) {
        int ox = (g % 4) * 8 + 1, oy = (g / 4) * 16 + 3;
        for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) if (GL[g][r][c] == 'x') {
            for (int k = 0; k < 4; k++) {                          // the halo
                static const int N[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                int hx = ox + c * 2 + N[k][0], hy = oy + r * 2 + N[k][1];
                if (G(hx, hy) < 0.55f) gray(hx, hy, 0.58f);
            }
        }
        for (int r = 0; r < 5; r++) for (int c = 0; c < 3; c++) if (GL[g][r][c] == 'x') {
            gray(ox + c * 2, oy + r * 2, 1.0f);                    // strokes join up between the glyph's cells
            if (c < 2 && GL[g][r][c + 1] == 'x') gray(ox + c * 2 + 1, oy + r * 2, 1.0f);
            if (r < 4 && GL[g][r + 1][c] == 'x') gray(ox + c * 2, oy + r * 2 + 1, 1.0f);
            if (r < 4 && c < 2 && GL[g][r + 1][c + 1] == 'x' && GL[g][r][c + 1] != 'x' && GL[g][r + 1][c] != 'x') gray(ox + c * 2 + 1, oy + r * 2 + 1, 1.0f);
            if (r < 4 && c > 0 && GL[g][r + 1][c - 1] == 'x' && GL[g][r][c - 1] != 'x' && GL[g][r + 1][c] != 'x') gray(ox + c * 2 - 1, oy + r * 2 + 1, 1.0f);
        }
    }
}
static void tGlass(void) {      // smooth glass / light: long diagonal highlight streaks
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        int s = wr(x + y, 16);
        float v = 0.80f + 0.06f * sinf(y * (TWO_PI / TP)) + 0.03f * (vn(x, y, 4, 4, 181) - 0.5f);
        if (s == 0 || s == 1) v = 0.99f; else if (s == 3) v = 0.92f;
        gray(x, y, v);
    }
}

// ---- living things ----
static void tFiber(void) {      // mushroom flesh: soft fibres running up, a few pores
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float v = 0.84f + 0.14f * (vn(x, y, 32, 4, 191) - 0.5f) + 0.03f * (hf(x, y, 192) - 0.5f);
        if (hf(x, y / 2, 193) > 0.95f) v = 0.62f;
        gray(x, y, qz(v, 0.03f));
    }
}
static void tCap(void) {        // a mushroom cap's skin: glossy, mottled, white spots
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, qz(0.80f + 0.12f * (fbm(x, y, 4, 2, 201) - 0.5f), 0.03f));
    for (int i = 0; i < 6; i++) {
        float cx = hf(i, 0, 202) * TP, cy = hf(i, 1, 202) * TP, r = 1.6f + hf(i, 2, 202) * 1.6f;
        for (int y = (int)(cy - r - 1); y <= (int)(cy + r + 1); y++) for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
            float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (y + 0.5f - cy) * (y + 0.5f - cy));
            if (d < r - 0.6f) gray(x, y, 1.0f); else if (d < r + 0.3f) gray(x, y, 0.93f);
        }
    }
}
static void tLiquid(void) {     // venom: a murky glow with rising bubbles
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, qz(0.72f + 0.18f * (fbm(x, y, 4, 2, 211) - 0.5f), 0.03f));
    for (int i = 0; i < 8; i++) {
        float bx = hf(i, 0, 212) * TP, by = hf(i, 1, 212) * TP, r = 1.3f + hf(i, 2, 212) * 1.8f;
        for (int y = (int)(by - r - 1); y <= (int)(by + r + 1); y++) for (int x = (int)(bx - r - 1); x <= (int)(bx + r + 1); x++) {
            float d = sqrtf((x + 0.5f - bx) * (x + 0.5f - bx) + (y + 0.5f - by) * (y + 0.5f - by));
            if (fabsf(d - r) < 0.6f) gray(x, y, 1.0f); else if (d < r) gray(x, y, 0.82f);
        }
        gray((int)(bx - r * 0.4f), (int)(by - r * 0.4f), 1.0f);
    }
}
static void tMarble(void) {     // rose quartz: milky depths, a few straight fractures, glints
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f = fbm(x, y, 2, 3, 221);
        float g = fbm(x + 9.0f * f, y + 9.0f * f, 2, 3, 222);
        float ridge = 1.0f - fabsf(2.0f * g - 1.0f);
        float v = 0.84f + 0.12f * (f - 0.5f);
        if (ridge > 0.94f) v = 0.97f; else if (ridge > 0.88f) v = 0.91f;
        gray(x, y, qz(v, 0.03f));
    }
    for (int i = 0; i < 3; i++) stroke(hf(i, 0, 223) * TP, hf(i, 1, 223) * TP, hf(i, 2, 223) * TWO_PI, 4 + (int)(hf(i, 3, 223) * 6), 1.0f);
    for (int i = 0; i < 8; i++) gray((int)(hf(i, 0, 224) * TP), (int)(hf(i, 1, 224) * TP), 1.0f);
}
static void tLeaf(void) {       // a wrap of overlapping leaves, each with a midrib and veins
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) gray(x, y, 0.56f);
    for (int i = 0; i < 10; i++) {
        float cx = (i % 4) * 8.0f + 4.0f + (i / 4) * 4.0f + (hf(i, 0, 231) - 0.5f) * 2.0f, cy = (i / 4) * 11.0f + 5.0f;
        float a = -0.7f + (hf(i, 1, 231) - 0.5f) * 0.6f, ca = cosf(a), sa = sinf(a);
        for (int y = (int)cy - 8; y <= (int)cy + 8; y++) for (int x = (int)cx - 8; x <= (int)cx + 8; x++) {
            float dx = wd(x + 0.5f, cx), dy = wd(y + 0.5f, cy);
            float u = dx * ca + dy * sa, v = -dx * sa + dy * ca;     // u along the leaf
            float hw = 2.8f * (1.0f - (u / 7.0f) * (u / 7.0f));
            if (fabsf(u) > 7.0f || fabsf(v) > hw) continue;
            float c = 0.84f - 0.10f * (v / 3.0f) + 0.04f * (hf(x, y, 232) - 0.5f);
            if (fabsf(v) < 0.55f) c = 0.98f;                         // the midrib
            else if (fabsf(v) > hw - 0.7f) c = 0.66f;                 // the leaf's edge
            else if (wr((int)floorf(u * 1.4f + fabsf(v)), 3) == 0) c += 0.06f;   // veins
            gray(x, y, qz(c, 0.03f));
        }
    }
}
static void tPetal(void) {      // petals: soft streaks from the base, a pale tip
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++)
        gray(x, y, qz(0.84f + 0.08f * sinf(x * (TWO_PI / 8.0f) + 1.6f * vn(x, y, 4, 4, 241)) + 0.05f * cosf(y * (TWO_PI / TP)), 0.03f));
}
static void tStars(void) {      // pearl with star flecks: soft swirling sheen, four-point stars
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f = fbm(x, y, 2, 3, 251), g = fbm(x + 7.0f * f, y + 7.0f * f, 2, 2, 253);
        gray(x, y, qz(0.80f + 0.16f * (g - 0.5f), 0.03f));
    }
    for (int i = 0; i < 16; i++) {
        int x = (int)(hf(i, 0, 252) * TP), y = (int)(hf(i, 1, 252) * TP);
        gray(x, y, 1.0f);
        if (i < 6) { gray(x - 1, y, 0.94f); gray(x + 1, y, 0.94f); gray(x, y - 1, 0.94f); gray(x, y + 1, 0.94f); }
        if (i < 2) { gray(x - 2, y, 0.88f); gray(x + 2, y, 0.88f); gray(x, y - 2, 0.88f); gray(x, y + 2, 0.88f); }
    }
}
static void tVelvet(void) {     // soft wrap: fine nap and a faint sheen
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++)
        gray(x, y, qz(0.82f + 0.05f * (hf(x, y, 261) - 0.5f) + 0.06f * (vn(x, y, 8, 8, 262) - 0.5f) + 0.04f * sinf((x + y) * (TWO_PI / TP)), 0.025f));
}
static void tAcid(void) {       // acid-eaten metal: pits and drip stains
    P2 p[12]; scatter(p, 12, 271);
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float d1, d2, dx, dy; int id;
        worley(x + 0.5f, y + 0.5f, p, 12, &d1, &d2, &dx, &dy, &id);
        float v = 0.82f + 0.06f * (vn(x, y, 8, 8, 272) - 0.5f);
        if (d1 < 1.3f) v = 0.50f;
        else if (d1 < 2.1f) v = dx + dy > 0 ? 0.96f : 0.70f;
        gray(x, y, qz(v, 0.03f));
    }
    for (int i = 0; i < 5; i++) {
        int x = (int)(hf(i, 0, 273) * TP), y0 = (int)(hf(i, 1, 273) * TP), len = 3 + (int)(hf(i, 2, 273) * 7);
        for (int k = 0; k < len; k++) gray(x, y0 + k, 0.66f);
        gray(x, y0 + len, 0.56f);
    }
}

// ---- signature metals ----
static void tFrostMetal(void) {      // Everfrost: brushed steel, frost grains and faint engraved runes
    tBrush();
    for (int i = 0; i < 18; i++) gray((int)(hf(i, 0, 281) * TP), (int)(hf(i, 1, 281) * TP), 1.0f);
    for (int c = 0; c < 4; c++) {
        int ox = (c & 1) * 16 + 5, oy = (c >> 1) * 16 + 4;
        for (int i = 0; i < 7; i++) { add(ox + 3, oy + i, -0.16f); add(ox + 4, oy + i, 0.08f); }
        for (int i = 0; i < 3; i++) { add(ox + 3 + i, oy + 1 + i, -0.14f); add(ox + 3 - i, oy + 3 + i, -0.14f); }
    }
}
static void tMithril(void) {         // mithril: mirror-bright with an elven vine etched along it
    tPolish();
    for (int x = 0; x < TP; x++) {
        float yc = 16.0f + 6.0f * sinf(x * (TWO_PI / TP)) + 2.0f * sinf(x * (TWO_PI * 2.0f / TP) + 1.0f);
        int y = (int)floorf(yc);
        gray(x, y, 0.66f); gray(x, y + 1, 1.0f);
        if (x % 8 == 3) {                                          // a leaf on the vine
            int s = (x % 16 == 3) ? -1 : 1;
            for (int k = 1; k <= 3; k++) { gray(x + k / 2, y + s * k, 0.70f); gray(x + k / 2 + 1, y + s * k, 0.98f); }
        }
    }
}
static void tVoidsteel(void) {       // voidsteel: dark brushed metal with veins of violet light
    tBrush();
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float g = fbm(x, y, 2, 3, 291), ridge = 1.0f - fabsf(2.0f * g - 1.0f);
        if (ridge > 0.95f) gray(x, y, 1.0f); else if (ridge > 0.90f) gray(x, y, G(x, y) + 0.06f);
        else gray(x, y, G(x, y) - 0.05f);
    }
}

// ---- colored ----
static void tNebula(void) {     // purple space, pink and blue clouds, dust lanes, stars
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f1 = fbm(x, y, 2, 4, 301), f2 = fbm(x, y, 2, 4, 302), f3 = fbm(x, y, 4, 3, 303);
        float c[3] = { 0.24f, 0.10f, 0.38f };
        float w1 = smooth(0.42f, 0.72f, f1) * 0.85f, w2 = smooth(0.52f, 0.80f, f2) * 0.75f;
        static const float PINK[3] = { 0.95f, 0.40f, 0.82f }, BLUE[3] = { 0.40f, 0.62f, 1.0f };
        for (int i = 0; i < 3; i++) { c[i] += (PINK[i] - c[i]) * w1; c[i] += (BLUE[i] - c[i]) * w2; }
        if (f3 < 0.36f) for (int i = 0; i < 3; i++) c[i] *= 0.6f;
        float s = hf(x, y, 304);
        if (s > 0.975f) { c[0] = c[1] = c[2] = 1.0f; }
        else if (s > 0.955f) { c[0] = 0.8f; c[1] = 0.86f; c[2] = 1.0f; }
        put(x, y, c[0], c[1], c[2]);
    }
}
static void tGoldMarble(void) {      // white marble with gold veins (Celestium)
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f = fbm(x, y, 2, 3, 311), g = fbm(x + 8.0f * f, y + 8.0f * f, 2, 3, 312);
        float ridge = 1.0f - fabsf(2.0f * g - 1.0f), soft = 1.0f - fabsf(2.0f * fbm(x, y, 4, 2, 313) - 1.0f);
        float c[3] = { 0.96f, 0.94f, 0.89f };
        if (soft > 0.9f) { c[0] = 0.84f; c[1] = 0.83f; c[2] = 0.80f; }
        if (ridge > 0.95f) { c[0] = 1.0f; c[1] = 0.86f; c[2] = 0.46f; }
        else if (ridge > 0.89f) { c[0] = 0.90f; c[1] = 0.70f; c[2] = 0.28f; }
        put(x, y, c[0], c[1], c[2]);
    }
}
static void tMolten(void) {     // blackened plates, cracks glowing orange to yellow
    P2 p[9]; scatter(p, 9, 321);
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float d1, d2, dx, dy; int id;
        worley(x + 0.5f, y + 0.5f, p, 9, &d1, &d2, &dx, &dy, &id);
        float e = d2 - d1;
        float n = 0.06f * (vn(x, y, 8, 8, 322) - 0.5f) + 0.03f * (hf(x, y, 323) - 0.5f);
        float c[3] = { 0.26f + n, 0.25f + n, 0.27f + n };
        if (e < 0.9f) { c[0] = 1.0f; c[1] = 0.86f; c[2] = 0.42f; }
        else if (e < 1.7f) { c[0] = 1.0f; c[1] = 0.48f; c[2] = 0.12f; }
        else if (e < 2.4f) { c[0] = 0.52f; c[1] = 0.20f; c[2] = 0.10f; }
        if (hf(x, y, 324) > 0.985f) { c[0] = 1.0f; c[1] = 0.62f; c[2] = 0.22f; }
        put(x, y, c[0], c[1], c[2]);
    }
}
static void tHotMetal(void) {   // white-hot star metal: flowing bands from deep orange to white
    static const float PAL5[5][3] = { { 0.70f, 0.20f, 0.05f }, { 1.0f, 0.46f, 0.12f }, { 1.0f, 0.66f, 0.24f }, { 1.0f, 0.86f, 0.50f }, { 1.0f, 0.98f, 0.86f } };
    for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
        float f = fbm(x, y, 2, 3, 331);
        float b = 0.5f + 0.5f * sinf((x + y) * (TWO_PI / 16.0f) + 5.0f * f);
        int i = (int)(b * 4.99f);
        put(x, y, PAL5[i][0], PAL5[i][1], PAL5[i][2]);
    }
}

static void (*const PAINT[NUM_T])(void) = {
    tWood, tWoodHead, tRope, tLeather, tHammer, tBrush, tPolish, tRivet, tFiligree, tPatina,
    tFacet, tGem, tCore, tEye, tIce, tFrost, tScale, tScaleS, tHorn, tSwirl, tRunes, tGlass,
    tFiber, tCap, tLiquid, tMarble, tLeaf, tPetal, tStars, tVelvet, tAcid,
    tFrostMetal, tMithril, tVoidsteel,
    tNebula, tGoldMarble, tMolten, tHotMetal,
};

// where tile t sits in the misc atlas (texels): first right of the 128 x 128 grid, then below it
static void tileXY(int t, int* x, int* y) {
    if (t < 16) { *x = 128 + (t % 4) * TP; *y = (t / 4) * TP; }
    else { int j = t - 16; *x = (j % 8) * TP; *y = 128 + (j / 8) * TP; }
}

// the soft version of tile t: after the sharp ones, four to a slot
static void mipXY(int t, int* x, int* y) { tileXY(NUM_T + t / 4, x, y); *x += (t & 1) * MP; *y += ((t >> 1) & 1) * MP; }

static uint32_t* cache;                    // the painted tiles, NUM_T x TP x TP, then the soft ones NUM_T x MP x MP (0xRRGGBBAA)
static float avg[NUM_T][3], avgGray[NUM_T];
static uint32_t rgbaOf(const float c[3]) {
    int r = (int)(cl(c[0]) * 255 + 0.5f), g = (int)(cl(c[1]) * 255 + 0.5f), b = (int)(cl(c[2]) * 255 + 0.5f);
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 0xFFu;
}
static void paintAll(void) {
    if (cache) return;
    cache = (uint32_t*)malloc(sizeof(uint32_t) * NUM_T * (TP * TP + MP * MP));
    if (!cache) return;
    uint32_t* soft = cache + NUM_T * TP * TP;
    for (int t = 0; t < NUM_T; t++) {
        memset(W, 0, sizeof W);
        PAINT[t]();
        double s[3] = { 0, 0, 0 };
        for (int y = 0; y < TP; y++) for (int x = 0; x < TP; x++) {
            cache[(t * TP + y) * TP + x] = rgbaOf(W[y][x]);
            for (int i = 0; i < 3; i++) s[i] += cl(W[y][x][i]);
        }
        for (int i = 0; i < 3; i++) avg[t][i] = (float)(s[i] / (TP * TP));
        avgGray[t] = (avg[t][0] + avg[t][1] + avg[t][2]) / 3.0f;
        // soft: each voxel's 2 x 2 texels averaged, the pattern's contrast lifted a little to make
        // up for the fine lines it loses
        for (int y = 0; y < MP; y++) for (int x = 0; x < MP; x++) {
            float c[3];
            for (int i = 0; i < 3; i++) {
                float v = (W[2 * y][2 * x][i] + W[2 * y][2 * x + 1][i] + W[2 * y + 1][2 * x][i] + W[2 * y + 1][2 * x + 1][i]) * 0.25f;
                c[i] = avg[t][i] + (v - avg[t][i]) * 1.3f;
            }
            soft[(t * MP + y) * MP + x] = rgbaOf(c);
        }
    }
}

// ===================================================================
//  Recipes: a tile + how it takes the light
// ===================================================================
typedef struct {
    unsigned char tile, model, decal, rot;
    float sheen, tint, glint, twinkle, pulse, pulseSpd, pulseLen;
} Recipe;
enum {
    R_WOOD, R_WOODHEAD, R_ROPE, R_LEATHER, R_COPPER, R_PATINA, R_COPPERBAND, R_ARDITE, R_IRON, R_STEEL, R_DIAMOND,
    R_GEMGLOW, R_DRAGONSCALE, R_HORN, R_DRAGONHIDE, R_DRAGONEYE, R_SILVERSHAFT, R_MITHRIL, R_GOLD, R_ORB,
    R_VOIDHANDLE, R_VOIDSTEEL, R_VOIDCORE, R_ETERNHANDLE, R_ETERNIUM, R_EDGEGLOW, R_SILVER,
    R_COLDHANDLE, R_ICE, R_FROSTSILVER, R_ICESPIKE, R_RIME, R_COLDSTEEL, R_AURORA, R_DARKIRON, R_FROSTMETAL,
    R_ICICLE, R_RUNES,
    R_ROOTGRIP, R_TWINE, R_SHROOM, R_BRONZE, R_SPOREGLOW, R_CAP, R_CHITIN,
    R_RUBBER, R_SERPENT, R_ACIDMETAL, R_VENOM, R_TANKGLASS, R_VENOMBIT,
    R_VINE, R_QUARTZ, R_LEAF, R_FLOWERGLOW, R_PETAL, R_PINKCRYSTAL,
    R_VELVET, R_STARSILVER, R_PEARL, R_DARKMETAL, R_BANDGLOW, R_STARGLOW, R_LAVCRYSTAL,
    R_NEBULA, R_PINKGLOW, R_RINGICE, R_PINKBIT,
    R_IVORY, R_DIVINEGOLD, R_GOLDMARBLE, R_SUNGLOW, R_HALO, R_WHITEGOLD,
    R_SCORCHED, R_MOLTEN, R_BLACKIRON, R_HOTBAND, R_VENT, R_HOTBIT,
    R_CLOTH0,                                   // the clothes' own: R_CLOTH0 + CM_* - CM_CLOTH
    NUM_R = R_CLOTH0 + CM_NUM - CM_CLOTH
};
_Static_assert(NUM_R + 2 <= VOX_MATS, "every recipe needs a vox3d material slot");
static const Recipe REC[NUM_R] = {
    //               tile        model     dc rot sheen tint  glint twnk  pulse spd    len
    [R_WOOD]        = { T_WOOD,       VM_SATIN, 0, 0, 0.35f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    [R_WOODHEAD]    = { T_WOODHEAD,   VM_SATIN, 0, 1, 0.30f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    [R_ROPE]        = { T_ROPE,       VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    [R_LEATHER]     = { T_LEATHER,    VM_SATIN, 0, 0, 0.28f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    [R_COPPER]      = { T_HAMMER,     VM_METAL, 0, 0, 0.85f, 0.85f, 0.9f, 0.0f, 0, 0, 0 },
    [R_PATINA]      = { T_PATINA,     VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    [R_COPPERBAND]  = { T_RIVET,      VM_METAL, 0, 0, 0.70f, 0.85f, 0.6f, 0.0f, 0, 0, 0 },
    [R_ARDITE]      = { T_BRUSH,      VM_METAL, 0, 1, 0.80f, 0.75f, 1.0f, 0.0f, 0, 0, 0 },
    [R_IRON]        = { T_RIVET,      VM_METAL, 0, 0, 0.50f, 0.25f, 0.4f, 0.0f, 0, 0, 0 },
    [R_STEEL]       = { T_POLISH,     VM_METAL, 0, 1, 1.10f, 0.15f, 1.2f, 0.0f, 0, 0, 0 },
    [R_DIAMOND]     = { T_FACET,      VM_GEM,   0, 0, 1.00f, 0.6f, 1.0f, 1.2f, 0, 0, 0 },
    [R_GEMGLOW]     = { T_GEM,        VM_GLOW,  1, 0, 0, 0, 0.8f, 0.0f, 0.18f, 0.06f, 0 },
    [R_DRAGONSCALE] = { T_SCALE,      VM_METAL, 0, 0, 0.80f, 0.9f, 0.8f, 0.0f, 0, 0, 0 },
    [R_HORN]        = { T_HORN,       VM_SATIN, 0, 0, 0.35f, 0.3f, 0.0f, 0.0f, 0, 0, 0 },
    [R_DRAGONHIDE]  = { T_SCALE_S,    VM_SATIN, 0, 0, 0.30f, 0.8f, 0.0f, 0.0f, 0, 0, 0 },
    [R_DRAGONEYE]   = { T_EYE,        VM_GLOW,  1, 0, 0, 0, 0.0f, 0.0f, 0.12f, 0.05f, 0 },
    [R_SILVERSHAFT] = { T_BRUSH,      VM_METAL, 0, 0, 0.90f, 0.1f, 0.8f, 0.0f, 0, 0, 0 },
    [R_MITHRIL]     = { T_MITHRIL,    VM_METAL, 0, 1, 1.00f, 0.6f, 1.4f, 0.0f, 0, 0, 0 },
    [R_GOLD]        = { T_FILIGREE,   VM_METAL, 0, 0, 0.95f, 0.95f, 1.0f, 0.0f, 0, 0, 0 },
    [R_ORB]         = { T_CORE,       VM_GLOW,  1, 0, 0, 0, 0.0f, 0.0f, 0.20f, 0.07f, 0 },
    [R_VOIDHANDLE]  = { T_BRUSH,      VM_METAL, 0, 0, 0.60f, 0.7f, 0.4f, 0.0f, 0, 0, 0 },
    [R_VOIDSTEEL]   = { T_VOIDSTEEL,  VM_METAL, 0, 1, 0.85f, 0.9f, 1.1f, 0.0f, 0, 0, 0 },
    [R_VOIDCORE]    = { T_SWIRL,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.30f, 0.09f, 10.0f },
    [R_ETERNHANDLE] = { T_POLISH,     VM_METAL, 0, 0, 1.00f, 0.1f, 0.9f, 0.0f, 0, 0, 0 },
    [R_ETERNIUM]    = { T_POLISH,     VM_IRID,  0, 1, 1.10f, 0.0f, 1.4f, 0.0f, 0, 0, 0 },
    [R_EDGEGLOW]    = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.22f, 0.12f, 12.0f },
    [R_SILVER]      = { T_FILIGREE,   VM_METAL, 0, 0, 0.90f, 0.15f, 0.9f, 0.0f, 0, 0, 0 },
    [R_COLDHANDLE]  = { T_BRUSH,      VM_METAL, 0, 0, 0.70f, 0.4f, 0.5f, 0.0f, 0, 0, 0 },
    [R_ICE]         = { T_ICE,        VM_GEM,   0, 1, 0.90f, 0.5f, 1.0f, 0.6f, 0, 0, 0 },
    [R_FROSTSILVER] = { T_FROST,      VM_METAL, 0, 0, 0.80f, 0.2f, 0.7f, 0.0f, 0, 0, 0 },
    [R_ICESPIKE]    = { T_FACET,      VM_GEM,   0, 0, 1.00f, 0.4f, 1.0f, 1.0f, 0, 0, 0 },
    [R_RIME]        = { T_FROST,      VM_GEM,   0, 0, 0.50f, 0.2f, 0.5f, 0.8f, 0, 0, 0 },
    [R_COLDSTEEL]   = { T_BRUSH,      VM_METAL, 0, 1, 0.95f, 0.55f, 1.1f, 0.0f, 0, 0, 0 },
    [R_AURORA]      = { T_GLASS,      VM_AURORA, 0, 0, 0, 0, 0.0f, 0.0f, 0.10f, 0.05f, 0 },
    [R_DARKIRON]    = { T_RIVET,      VM_METAL, 0, 0, 0.40f, 0.5f, 0.3f, 0.0f, 0, 0, 0 },
    [R_FROSTMETAL]  = { T_FROSTMETAL, VM_METAL, 0, 1, 1.00f, 0.75f, 1.2f, 0.0f, 0, 0, 0 },
    [R_ICICLE]      = { T_ICE,        VM_GEM,   0, 0, 1.00f, 0.5f, 1.0f, 1.0f, 0, 0, 0 },
    [R_RUNES]       = { T_RUNES,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.35f, 0.07f, 9.0f },
    [R_ROOTGRIP]    = { T_LEATHER,    VM_SATIN, 0, 0, 0.20f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    [R_TWINE]       = { T_ROPE,       VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    [R_SHROOM]      = { T_FIBER,      VM_SATIN, 0, 0, 0.25f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    [R_BRONZE]      = { T_HAMMER,     VM_METAL, 0, 0, 0.60f, 0.8f, 0.5f, 0.0f, 0, 0, 0 },
    [R_SPOREGLOW]   = { T_STARS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.30f, 0.05f, 8.0f },
    [R_CAP]         = { T_CAP,        VM_SATIN, 0, 0, 0.60f, 0.4f, 0.0f, 0.0f, 0, 0, 0 },
    [R_CHITIN]      = { T_HORN,       VM_SATIN, 0, 0, 0.45f, 0.4f, 0.0f, 0.0f, 0, 0, 0 },
    [R_RUBBER]      = { T_LEATHER,    VM_SATIN, 0, 0, 0.30f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    [R_SERPENT]     = { T_SCALE_S,    VM_METAL, 0, 0, 0.70f, 0.85f, 0.7f, 0.0f, 0, 0, 0 },
    [R_ACIDMETAL]   = { T_ACID,       VM_METAL, 0, 0, 0.45f, 0.6f, 0.3f, 0.0f, 0, 0, 0 },
    [R_VENOM]       = { T_LIQUID,     VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.25f, 0.08f, 6.0f },
    [R_TANKGLASS]   = { T_GLASS,      VM_GEM,   0, 0, 1.00f, 0.3f, 0.6f, 0.3f, 0, 0, 0 },
    [R_VENOMBIT]    = { T_POLISH,     VM_METAL, 0, 0, 1.00f, 0.8f, 1.0f, 0.0f, 0, 0, 0 },
    [R_VINE]        = { T_LEAF,       VM_SATIN, 0, 0, 0.20f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    [R_QUARTZ]      = { T_MARBLE,     VM_SATIN, 0, 0, 0.90f, 0.5f, 0.6f, 0.0f, 0, 0, 0 },
    [R_LEAF]        = { T_LEAF,       VM_SATIN, 0, 0, 0.30f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    [R_FLOWERGLOW]  = { T_STARS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.15f, 0.05f, 0 },
    [R_PETAL]       = { T_PETAL,      VM_SATIN, 0, 0, 0.35f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    [R_PINKCRYSTAL] = { T_FACET,      VM_GEM,   0, 0, 1.00f, 0.7f, 1.0f, 1.0f, 0, 0, 0 },
    [R_VELVET]      = { T_VELVET,     VM_SATIN, 0, 0, 0.20f, 0.8f, 0.0f, 0.0f, 0, 0, 0 },
    [R_STARSILVER]  = { T_FILIGREE,   VM_METAL, 0, 0, 0.80f, 0.5f, 0.8f, 0.0f, 0, 0, 0 },
    [R_PEARL]       = { T_STARS,      VM_IRID,  0, 0, 0.75f, 0.0f, 1.0f, 0.9f, 0, 0, 0 },
    [R_DARKMETAL]   = { T_BRUSH,      VM_METAL, 0, 0, 0.55f, 0.6f, 0.4f, 0.0f, 0, 0, 0 },
    [R_BANDGLOW]    = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.25f, 0.08f, 14.0f },
    [R_STARGLOW]    = { T_STARS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.30f, 0.11f, 0 },
    [R_LAVCRYSTAL]  = { T_FACET,      VM_GEM,   0, 0, 1.00f, 0.6f, 1.1f, 1.2f, 0, 0, 0 },
    [R_NEBULA]      = { T_NEBULA,     VM_HOT,   0, 0, 0.35f, 0.3f, 0.6f, 0.6f, 0.12f, 0.03f, 16.0f },
    [R_PINKGLOW]    = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.25f, 0.09f, 10.0f },
    [R_RINGICE]     = { T_ICE,        VM_GEM,   0, 0, 1.00f, 0.5f, 0.8f, 0.8f, 0, 0, 0 },
    [R_PINKBIT]     = { T_FACET,      VM_GEM,   0, 0, 0.90f, 0.8f, 0.9f, 1.0f, 0, 0, 0 },
    [R_IVORY]       = { T_VELVET,     VM_SATIN, 0, 0, 0.30f, 0.3f, 0.0f, 0.0f, 0, 0, 0 },
    [R_DIVINEGOLD]  = { T_FILIGREE,   VM_METAL, 0, 0, 1.00f, 0.95f, 1.3f, 0.0f, 0, 0, 0 },
    [R_GOLDMARBLE]  = { T_GOLDMARBLE, VM_SATIN, 0, 0, 0.80f, 0.3f, 0.8f, 0.0f, 0, 0, 0 },
    [R_SUNGLOW]     = { T_STARS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.15f, 0.05f, 0 },
    [R_HALO]        = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.15f, 0.05f, 12.0f },
    [R_WHITEGOLD]   = { T_POLISH,     VM_METAL, 0, 0, 1.10f, 0.5f, 1.3f, 0.0f, 0, 0, 0 },
    [R_SCORCHED]    = { T_LEATHER,    VM_SATIN, 0, 0, 0.25f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    [R_MOLTEN]      = { T_MOLTEN,     VM_HOT,   0, 0, 0.35f, 0.2f, 0.0f, 0.0f, 0.22f, 0.10f, 9.0f },
    [R_BLACKIRON]   = { T_RIVET,      VM_METAL, 0, 0, 0.45f, 0.3f, 0.35f, 0.0f, 0, 0, 0 },
    [R_HOTBAND]     = { T_BRUSH,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.15f, 0.07f, 12.0f },
    [R_VENT]        = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.30f, 0.21f, 5.0f },
    [R_HOTBIT]      = { T_HOTMETAL,   VM_HOT,   0, 0, 0, 0, 0.0f, 0.0f, 0.20f, 0.12f, 7.0f },
    // ---- clothes and hats ----
#define C(m) [R_CLOTH0 + (m) - CM_CLOTH]
    C(CM_CLOTH)     = { T_VELVET,     VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_CANVAS)    = { T_VELVET,     VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_KNIT)      = { T_FIBER,      VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_ROPE)      = { T_ROPE,       VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_VELVET)    = { T_VELVET,     VM_SATIN, 0, 0, 0.45f, 0.9f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_SILK)      = { T_PETAL,      VM_SATIN, 0, 0, 0.75f, 0.6f, 0.5f, 0.0f, 0, 0, 0 },
    C(CM_FUR)       = { T_FROST,      VM_MATTE, 0, 0, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_FEATHER)   = { T_PETAL,      VM_SATIN, 0, 0, 0.25f, 0.4f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_LEATHER)   = { T_LEATHER,    VM_SATIN, 0, 0, 0.35f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_WOOD)      = { T_WOOD,       VM_SATIN, 0, 0, 0.35f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_LEAF)      = { T_LEAF,       VM_SATIN, 0, 0, 0.25f, 0.6f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_BARK)      = { T_WOOD,       VM_MATTE, 0, 1, 0, 0, 0, 0, 0, 0, 0 },
    C(CM_PAINT)     = { T_POLISH,     VM_SATIN, 0, 0, 0.85f, 0.3f, 0.9f, 0.0f, 0, 0, 0 },
    C(CM_IRON)      = { T_RIVET,      VM_METAL, 0, 0, 0.60f, 0.3f, 0.6f, 0.0f, 0, 0, 0 },
    C(CM_STEEL)     = { T_POLISH,     VM_METAL, 0, 0, 1.00f, 0.15f, 1.1f, 0.0f, 0, 0, 0 },
    C(CM_BRUSHED)   = { T_BRUSH,      VM_METAL, 0, 0, 0.75f, 0.4f, 0.8f, 0.0f, 0, 0, 0 },
    C(CM_GOLD)      = { T_FILIGREE,   VM_METAL, 0, 0, 1.05f, 0.95f, 1.2f, 0.0f, 0, 0, 0 },
    C(CM_SHINE)     = { T_POLISH,     VM_METAL, 0, 0, 1.15f, 0.90f, 1.3f, 0.0f, 0, 0, 0 },
    C(CM_HAMMER)    = { T_HAMMER,     VM_METAL, 0, 0, 0.75f, 0.8f, 0.8f, 0.0f, 0, 0, 0 },
    C(CM_MAIL)      = { T_SCALE_S,    VM_METAL, 0, 0, 0.70f, 0.3f, 0.6f, 0.0f, 0, 0, 0 },
    C(CM_SCALE)     = { T_SCALE,      VM_METAL, 0, 0, 0.75f, 0.9f, 0.8f, 0.0f, 0, 0, 0 },
    C(CM_HORN)      = { T_HORN,       VM_SATIN, 0, 1, 0.45f, 0.3f, 0.4f, 0.0f, 0, 0, 0 },
    C(CM_GEM)       = { T_FACET,      VM_GEM,   0, 0, 1.10f, 0.7f, 1.2f, 1.2f, 0, 0, 0 },
    C(CM_ICE)       = { T_ICE,        VM_GEM,   0, 1, 0.95f, 0.5f, 1.1f, 0.8f, 0, 0, 0 },
    C(CM_RIME)      = { T_FROST,      VM_GEM,   0, 0, 0.45f, 0.2f, 0.5f, 0.6f, 0, 0, 0 },
    C(CM_GLASS)     = { T_GLASS,      VM_GEM,   0, 0, 1.00f, 0.3f, 1.0f, 0.2f, 0, 0, 0 },
    C(CM_PEARL)     = { T_STARS,      VM_IRID,  0, 0, 0.75f, 0.0f, 1.0f, 0.6f, 0, 0, 0 },
    C(CM_CAP)       = { T_CAP,        VM_SATIN, 0, 0, 0.65f, 0.4f, 0.4f, 0.0f, 0, 0, 0 },
    C(CM_FLESH)     = { T_FIBER,      VM_SATIN, 0, 0, 0.25f, 0.5f, 0.0f, 0.0f, 0, 0, 0 },
    C(CM_HOLO)      = { T_POLISH,     VM_IRID,  0, 0, 0.95f, 0.0f, 1.2f, 0.0f, 0, 0, 0 },
    C(CM_LIGHT)     = { T_GLASS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.16f, 0.06f, 0 },
    C(CM_SPARKLE)   = { T_STARS,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.25f, 0.07f, 9.0f },
    C(CM_MOLTEN)    = { T_MOLTEN,     VM_HOT,   0, 0, 0.35f, 0.2f, 0.0f, 0.0f, 0.22f, 0.10f, 9.0f },
    C(CM_FLAME)     = { T_PETAL,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.24f, 0.19f, 7.0f },
    C(CM_NEBULA)    = { T_NEBULA,     VM_HOT,   0, 0, 0.35f, 0.3f, 0.6f, 0.6f, 0.10f, 0.03f, 16.0f },
    C(CM_RUNES)     = { T_RUNES,      VM_GLOW,  0, 0, 0, 0, 0.0f, 0.0f, 0.35f, 0.07f, 9.0f },
#undef C
};

// Which recipe each palette key of each tool uses (-1: plain color). Pickaxes: keys
// 0 H 1 h (handle), 2 M 3 m 4 L (head, shade, light), 5..11 accents a..g. Drills: 0 grip,
// 1 grip band, 2 3 4 housing (+ shade, light), 5 dark metal, 6 band, 7 glow, 8 trim, 9 bit,
// 10 bit groove, 11 bit edge (wardrobe3d.c).
#define _ -1
static const signed char USE[TM_TOOLS][12] = {
    // H / grip      h / band      M / housing     m             L             a / dark      b / band      c / glow      d / trim      e / bit       f / groove    g / edge
    { R_WOOD,        R_WOOD,       R_WOODHEAD,     R_WOODHEAD,   R_WOODHEAD,   R_ROPE,       R_ROPE,       _,            _,            _,            _,            _ },          // Wooden
    { R_WOOD,        R_WOOD,       R_COPPER,       R_COPPER,     R_COPPER,     R_PATINA,     R_LEATHER,    R_COPPERBAND, _,            _,            _,            _ },          // Copper
    { R_WOOD,        R_WOOD,       R_ARDITE,       R_ARDITE,     R_ARDITE,     R_IRON,       R_IRON,       R_LEATHER,    _,            _,            _,            _ },          // Ardite
    { R_WOOD,        R_WOOD,       R_STEEL,        R_STEEL,      R_STEEL,      R_STEEL,      R_DIAMOND,    R_DIAMOND,    R_DIAMOND,    R_GEMGLOW,    _,            _ },          // Diamond
    { R_DRAGONHIDE,  R_DRAGONHIDE, R_DRAGONSCALE,  R_DRAGONSCALE, R_DRAGONSCALE, R_HORN,     R_LEATHER,    _,            _,            R_DRAGONHIDE, R_DRAGONEYE,  _ },          // Draconium
    { R_SILVERSHAFT, R_SILVERSHAFT, R_MITHRIL,     R_MITHRIL,    R_MITHRIL,    R_GOLD,       _,            _,            _,            R_ORB,        _,            _ },          // Mithril
    { R_VOIDHANDLE,  R_VOIDHANDLE, R_VOIDSTEEL,    R_VOIDSTEEL,  R_VOIDSTEEL,  R_IRON,       R_VOIDCORE,   R_VOIDCORE,   R_ORB,        _,            _,            _ },          // Voidsteel
    { R_ETERNHANDLE, R_ETERNHANDLE, R_ETERNIUM,    R_ETERNIUM,   R_ETERNIUM,   R_GOLD,       R_EDGEGLOW,   R_EDGEGLOW,   _,            R_EDGEGLOW,   R_SILVER,     _ },          // Eternium
    { R_COLDHANDLE,  R_COLDHANDLE, R_ICE,          R_ICE,        R_ICE,        R_FROSTSILVER, R_ICESPIKE,  R_ORB,        R_ICESPIKE,   R_RIME,       _,            _ },          // Frostite
    { R_WOOD,        R_WOOD,       R_COLDSTEEL,    R_COLDSTEEL,  R_COLDSTEEL,  R_FROSTSILVER, R_DARKIRON,  _,            R_RIME,       R_AURORA,     R_LEATHER,    _ },          // Rimesteel
    { R_LEATHER,     R_LEATHER,    R_FROSTMETAL,   R_FROSTMETAL, R_FROSTMETAL, R_SILVER,     R_DARKIRON,   R_ICICLE,     _,            R_RUNES,      R_RUNES,      R_SILVER },   // Everfrost
    { R_ROOTGRIP,    R_TWINE,      R_SHROOM,       R_SHROOM,     R_SHROOM,     R_BRONZE,     R_LEATHER,    R_SPOREGLOW,  R_CAP,        R_CHITIN,     R_CHITIN,     R_CHITIN },   // Mycelite Drill
    { R_RUBBER,      R_RUBBER,     R_SERPENT,      R_SERPENT,    R_SERPENT,    R_ACIDMETAL,  R_ACIDMETAL,  R_VENOM,      R_TANKGLASS,  R_VENOMBIT,   R_VENOMBIT,   R_EDGEGLOW }, // Venom Drill
    { R_VINE,        R_VINE,       R_QUARTZ,       R_QUARTZ,     R_QUARTZ,     R_QUARTZ,     R_LEAF,       R_FLOWERGLOW, R_PETAL,      R_PINKCRYSTAL, R_PINKCRYSTAL, R_EDGEGLOW }, // Bloomstone Drill
    { R_VELVET,      R_STARSILVER, R_PEARL,        R_PEARL,      R_PEARL,      R_DARKMETAL,  R_BANDGLOW,   R_STARGLOW,   R_LAVCRYSTAL, R_LAVCRYSTAL, R_LAVCRYSTAL, R_EDGEGLOW }, // Astral Drill
    { R_VELVET,      R_STARSILVER, R_NEBULA,       R_NEBULA,     R_NEBULA,     R_DARKMETAL,  R_PINKGLOW,   R_STARGLOW,   R_RINGICE,    R_PINKBIT,    R_PINKBIT,    R_EDGEGLOW }, // Nebula Drill
    { R_IVORY,       R_DIVINEGOLD, R_GOLDMARBLE,   R_GOLDMARBLE, R_GOLDMARBLE, R_DIVINEGOLD, R_DIVINEGOLD, R_SUNGLOW,    R_HALO,       R_WHITEGOLD,  R_WHITEGOLD,  R_EDGEGLOW }, // Celestium Drill
    { R_SCORCHED,    R_SCORCHED,   R_MOLTEN,       R_MOLTEN,     R_MOLTEN,     R_BLACKIRON,  R_HOTBAND,    R_VENT,       R_VENT,       R_HOTBIT,     R_HOTBIT,     R_HOTBIT },   // Starforge Drill
};
#undef _

static bool slotsReady;
static void setupSlots(void) {
    paintAll();
    if (!cache) return;
    for (int r = 0; r < NUM_R; r++) {
        const Recipe* rc = &REC[r];
        VoxMat m;
        memset(&m, 0, sizeof m);
        int tx, ty;
        tileXY(rc->tile, &tx, &ty);
        m.model = rc->model; m.decal = rc->decal; m.rot = rc->rot; m.shift = r >= R_CLOTH0 ? 8 : 0;
        m.u0 = tx / (float)TM_ATLAS; m.v0 = 1.0f - ty / (float)TM_ATLAS; m.du = TP / (float)TM_ATLAS;
        mipXY(rc->tile, &tx, &ty);
        m.mu0 = tx / (float)TM_ATLAS; m.mv0 = 1.0f - ty / (float)TM_ATLAS; m.mdu = MP / (float)TM_ATLAS;
        for (int i = 0; i < 3; i++) m.inv[i] = 1.0f / (avg[rc->tile][i] > 0.04f ? avg[rc->tile][i] : 0.04f);
        m.invGray = 1.0f / (avgGray[rc->tile] > 0.04f ? avgGray[rc->tile] : 0.04f);
        m.sheen = rc->sheen; m.tint = rc->tint; m.glint = rc->glint; m.twinkle = rc->twinkle;
        m.pulse = rc->pulse; m.pulseSpd = rc->pulseSpd; m.pulseLen = rc->pulseLen;
        voxMatSet(2 + r, &m);
    }
    slotsReady = true;
}

void toolmat3dBake(uint32_t* atlas) {
    if (!slotsReady) setupSlots();
    if (!cache || !atlas) return;
    const uint32_t* soft = cache + NUM_T * TP * TP;
    for (int t = 0; t < NUM_T; t++) {
        int tx, ty;
        tileXY(t, &tx, &ty);
        for (int y = 0; y < TP; y++) memcpy(&atlas[(ty + y) * TM_ATLAS + tx], &cache[(t * TP + y) * TP], sizeof(uint32_t) * TP);
        mipXY(t, &tx, &ty);
        for (int y = 0; y < MP; y++) memcpy(&atlas[(ty + y) * TM_ATLAS + tx], &soft[(t * MP + y) * MP], sizeof(uint32_t) * MP);
    }
}

int toolmat3dGlow(int tool, int key, int glow) {
    if (tool < 0 || tool >= TM_TOOLS || key < 0 || key >= 12) return glow;
    int r = USE[tool][key];
    if (r < 0) return glow;
    if (!slotsReady) setupSlots();
    return slotsReady ? 2 + r : glow;
}


int toolmat3dCloth(int cm) {
    if (cm <= CM_GLOW || cm >= CM_NUM) return cm == CM_GLOW;
    if (!slotsReady) setupSlots();
    if (slotsReady) return 2 + R_CLOTH0 + cm - CM_CLOTH;
    return cm >= CM_LIGHT;                       // no memory for the tiles: plain, or lit by itself
}
