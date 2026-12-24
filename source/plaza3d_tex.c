// The plaza floors' texture, painted per world (see plaza3d.h). 64 pixels = 3 world units.
// Every world has a painter for each piece of the sheet (plaza3d.h PZ_*). A painter gets the pixel inside
// its piece and returns the color; GA is the pixel's alpha: PZ_CLEAR (the grass shows), PZ_SOLID or
// PZ_GLOW (lights itself at night). Light falls from the top left, like in the other textures.
#include "plaza3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const PzRect PZ[NUM_PZ] = {
    [PZ_MEDAL]  = {   0,   0, 256, 256 }, [PZ_FIELD]  = { 256,   0, 128, 128 },
    [PZ_LANE]   = { 384,   0,  64, 128 }, [PZ_PATH]   = { 448,   0,  64, 128 },
    [PZ_EDGE]   = { 256, 128, 128,  32 }, [PZ_RILL]   = { 256, 160, 128,  32 },
    [PZ_CORNER] = { 384, 128,  64,  64 }, [PZ_GATE]   = { 448, 128,  64,  32 },
    [PZ_PLATE0] = { 256, 192,  64,  64 }, [PZ_PLATE1] = { 320, 192,  64,  64 },
    [PZ_PLATE2] = { 384, 192,  64,  64 }, [PZ_PLATE3] = { 448, 192,  64,  64 },
};

typedef struct { float r, g, b; } V;                // 0..255
static int GA;                                      // the pixel's alpha
static int PX, PY;                                  // the pixel being painted (for the grain)
#define PI 3.14159265f

// ===================================================================
//  Colors and noise
// ===================================================================
static V hx(int rgb) { return (V){ (float)(rgb >> 16 & 255), (float)(rgb >> 8 & 255), (float)(rgb & 255) }; }
static V mul(V c, float k) { return (V){ c.r * k, c.g * k, c.b * k }; }
static V mix(V a, V b, float t) { return (V){ a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; }
static float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float qz(float v, float n) { return floorf(v * n + 0.5f) / n; }                 // in steps: pixel art, not airbrush
static float fr(float v) { return v - floorf(v); }
static unsigned hh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static float hf(int a, int b, int s) { return (float)(hh((unsigned)a * 73856093u ^ (unsigned)b * 19349663u ^ (unsigned)s * 83492791u) % 1024) / 1024.0f; }
// Quick stand-ins for sinf, cosf and atan2f: the sheet has 130,000 pixels, and an Old 3DS paints them while you wait
static float SN[258];
static void layWaves(void) { for (int i = 0; i < 258; i++) SN[i] = sinf(i * (2 * PI / 256)); }
static float sn(float a) { float f = a * (256 / (2 * PI)); int i = (int)f - (f < 0); f -= i; i &= 255; return SN[i] + (SN[i + 1] - SN[i]) * f; }
static float cs(float a) { return sn(a + PI * 0.5f); }
static float ang(float y, float x) {
    float ax = fabsf(x), ay = fabsf(y), hi = ax > ay ? ax : ay, t = hi > 0 ? (ax > ay ? ay : ax) / hi : 0, t2 = t * t;
    float a = t * (0.99997726f + t2 * (-0.33262347f + t2 * (0.19354346f + t2 * (-0.11643287f + t2 * (0.05265332f - t2 * 0.01172120f)))));
    if (ay > ax) a = PI * 0.5f - a;
    if (x < 0) a = PI - a;
    return y < 0 ? -a : a;
}
static int wrap(int a, int n) { a %= n; return a < 0 ? a + n : a; }
// smooth noise that repeats every px, py cells. Its last cells are kept: the next pixel is mostly in the same one
static float vn(float x, float y, int px, int py, int s) {
    static struct { int ix, iy, s, p; float a, b, c, d; } last[16];                       // (all 0 = never used: s is never 0)
    int ix = (int)floorf(x), iy = (int)floorf(y), p = px << 16 | py, k = (s ^ iy << 3) & 15;
    if (last[k].ix != ix || last[k].iy != iy || last[k].s != s || last[k].p != p) {
        int x0 = wrap(ix, px), x1 = wrap(ix + 1, px), y0 = wrap(iy, py), y1 = wrap(iy + 1, py);
        last[k].ix = ix; last[k].iy = iy; last[k].s = s; last[k].p = p;
        last[k].a = hf(x0, y0, s); last[k].b = hf(x1, y0, s); last[k].c = hf(x0, y1, s); last[k].d = hf(x1, y1, s);
    }
    const float a = last[k].a, b = last[k].b, c = last[k].c, d = last[k].d;
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return a + (b - a) * fx + (c + (d - c) * fx - a - (b - a) * fx) * fy;
}
static V glowing(V c) { GA = PZ_GLOW; return c; }
static V grain(V c, float amt) { return mul(c, 1 + (hf(PX, PY, 9) - 0.5f) * amt); }

// ===================================================================
//  Paving: which stone a pixel is on, how far inside its edge (e), and which way that edge is (nx, ny)
// ===================================================================
typedef struct { int id; float e, nx, ny; } Cell;

static Cell cBox(int id, float l, float t, float r, float b) {          // distances to its four sides
    Cell c = { id, l, -1, 0 };
    if (t < c.e) { c.e = t; c.nx = 0; c.ny = -1; }
    if (r < c.e) { c.e = r; c.nx = 1; c.ny = 0; }
    if (b < c.e) { c.e = b; c.nx = 0; c.ny = 1; }
    return c;
}
static Cell cBrick(float x, float y, float w, float h, float shift, int perRow, int seed) {     // running bond
    int row = (int)floorf(y / h);
    float xx = x + (row & 1) * shift;
    int col = (int)floorf(xx / w);
    float fx = xx - col * w, fy = y - row * h;
    return cBox(wrap(col, perRow) * 57 + row * 131 + seed, fx, fy, w - fx, h - fy);
}
// Herringbone of w x 2w bricks (repeats every 4w)
static Cell cHerring(float x, float y, float w) {
    int i = (int)floorf(x / w), j = (int)floorf(y / w), k = wrap(i - j, 4);
    float fx = x - i * w, fy = y - j * w;
    if (k < 2) return cBox(wrap(i - k, 8) * 31 + wrap(j, 8) * 7 + 3, fx + k * w, fy, w * 2 - fx - k * w, w - fy);      // lying
    k = 3 - k;                                                                                                     // standing
    return cBox(wrap(i, 8) * 17 + wrap(j - k, 8) * 67 + 5, fx, fy + k * w, w - fx, w * 2 - fy - k * w);
}
// Irregular flags: n x m of them in a piece w x h pixels big (repeats)
static Cell cFlags(float x, float y, float w, float h, int n, int m, float jit, int seed) {
    float cw = w / n, ch = h / m;
    int gx = (int)floorf(x / cw), gy = (int)floorf(y / ch);
    static struct { int at[6]; float x[25], y[25]; int id[25]; } near[16];      // the flags round this one, kept for the next row
    const int k0 = (gx ^ gy << 2) & 15, now[6] = { gx, gy, n * 100 + m, seed + 1, (int)(jit * 100), (int)w * 1000 + (int)h };
    if (memcmp(near[k0].at, now, sizeof now)) {
        memcpy(near[k0].at, now, sizeof now);
        for (int j = -2, k = 0; j <= 2; j++) for (int i = -2; i <= 2; i++, k++) {
            int cx = wrap(gx + i, n), cy = wrap(gy + j, m);
            near[k0].x[k] = (gx + i + 0.5f + (hf(cx, cy, seed) - 0.5f) * jit) * cw;
            near[k0].y[k] = (gy + j + 0.5f + (hf(cx, cy, seed + 1) - 0.5f) * jit) * ch;
            near[k0].id[k] = cy * n + cx;
        }
    }
    const float *sx = near[k0].x, *sy = near[k0].y;
    float d[25], bd = 1e9f; int best = 0;
    for (int k = 0; k < 25; k++) {
        d[k] = (sx[k] - x) * (sx[k] - x) + (sy[k] - y) * (sy[k] - y);
        if (d[k] < bd) { bd = d[k]; best = k; }
    }
    Cell c = { near[k0].id[best] + seed * 1000, 1e9f, 0, 0 };
    for (int k = 0; k < 25; k++) {                                      // the nearest border line with a neighbor
        if (k == best) continue;
        float nx = sx[k] - sx[best], ny = sy[k] - sy[best], l2 = nx * nx + ny * ny, f = d[k] - bd;      // it's f / (2 l) away
        if (c.e < 1e8f && f * f >= 4 * l2 * c.e * c.e) continue;
        float l = sqrtf(l2);
        c.e = f / (2 * l); c.nx = nx / l; c.ny = ny / l;
    }
    return c;
}
// Six-sided columns, n across and m rows in w x h
static Cell cHex(float x, float y, float w, float h, int n, int m, int seed) {
    float cw = w / n, ch = h / m;
    int gy = (int)floorf(y / ch);
    float sx[15], sy[15], bd = 1e9f; int k = 0, best = 0, id = 0;
    for (int j = -1; j <= 1; j++) {
        float off = (wrap(gy + j, 2)) * 0.5f;
        int gx = (int)floorf(x / cw - off);
        for (int i = -2; i <= 2; i++, k++) {
            sx[k] = (gx + i + 0.5f + off) * cw; sy[k] = (gy + j + 0.5f) * ch;
            float d = (sx[k] - x) * (sx[k] - x) + (sy[k] - y) * (sy[k] - y);
            if (d < bd) { bd = d; best = k; id = wrap(gy + j, m) * n + wrap(gx + i, n); }
        }
    }
    Cell c = { id + seed * 1000, 1e9f, 0, 0 };
    for (k = 0; k < 15; k++) {
        if (k == best) continue;
        float nx = sx[k] - sx[best], ny = sy[k] - sy[best], l = sqrtf(nx * nx + ny * ny);
        if (l > cw * 1.9f || l < 0.01f) continue;
        nx /= l; ny /= l;
        float e = ((sx[k] + sx[best]) * 0.5f - x) * nx + ((sy[k] + sy[best]) * 0.5f - y) * ny;
        if (e < c.e) { c.e = e; c.nx = nx; c.ny = ny; }
    }
    return c;
}
// A ring of n stones between two radii
static Cell cRing(float dx, float dy, float d, float a, float r0, float r1, int n, float turn, int seed) {
    float f = fr(a / (2 * PI) + 1 + turn / n) * n;
    int i = (int)f; f -= i;
    float w = 2 * PI * d / n, l = f * w, r = (1 - f) * w, ux = dx / (d + 0.01f), uy = dy / (d + 0.01f);
    Cell c = { i + seed * 100, d - r0, -ux, -uy };
    if (r1 - d < c.e) { c.e = r1 - d; c.nx = ux; c.ny = uy; }
    if (l < c.e) { c.e = l; c.nx = uy; c.ny = -ux; }
    if (r < c.e) { c.e = r; c.nx = -uy; c.ny = ux; }
    return c;
}
// Flags of mixed sizes laid on a 16 x 16 grid of 8 pixels (repeats): laid out once, for all worlds
static unsigned char slabId[16][16];
static struct { signed char x, y, w, h; } slab[128];
static void layFlags(void) {
    static const unsigned char SZ[9][2] = { { 4, 3 }, { 3, 4 }, { 3, 3 }, { 4, 2 }, { 2, 3 }, { 3, 2 }, { 2, 2 }, { 1, 2 }, { 2, 1 } };
    int n = 0;
    memset(slabId, 255, sizeof slabId);
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        if (slabId[y][x] != 255) continue;
        int w = 1, h = 1, from = (int)(hf(x, y, 77) * 7);
        for (int k = 0; k < 9; k++) {
            const unsigned char* s = SZ[k < 7 ? (from + k) % 7 : k];
            bool ok = true;
            for (int j = 0; j < s[1] && ok; j++) for (int i = 0; i < s[0]; i++) if (slabId[(y + j) & 15][(x + i) & 15] != 255) { ok = false; break; }
            if (ok) { w = s[0]; h = s[1]; break; }
        }
        for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) slabId[(y + j) & 15][(x + i) & 15] = (unsigned char)n;
        slab[n].x = x; slab[n].y = y; slab[n].w = w; slab[n].h = h;
        if (n < 127) n++;
    }
}
static Cell cSlabs(int x, int y) {
    int id = slabId[(y >> 3) & 15][(x >> 3) & 15];
    float fx = (float)wrap(x - slab[id].x * 8, 128) + 0.5f, fy = (float)wrap(y - slab[id].y * 8, 128) + 0.5f;
    return cBox(id, fx, fy, slab[id].w * 8 - fx, slab[id].h * 8 - fy);
}

// A stone of the paving: tone per stone, a lit and a shaded edge, a little grain and the odd pit
static V stoneK(Cell c, V base, float jw, float var, float bev) {
    float k = 1 + var * (hf(c.id, 3, 5) - 0.5f) * 2, d = c.e - jw, n = -(c.nx * 0.55f + c.ny * 0.83f);
    if (d < 1.1f) k += bev * n; else if (d < 2.2f) k += bev * 0.4f * n;
    k += (hf(PX, PY, 9) - 0.5f) * 0.06f;
    if (hf(PX, PY, 10) > 0.985f) k -= 0.10f;
    return mul(base, k);
}
static V stone(Cell c, V base, V joint, float jw, float var, float bev) {
    return c.e < jw ? mul(joint, 0.86f + 0.28f * hf(PX, PY, 8)) : stoneK(c, base, jw, var, bev);
}

// ===================================================================
//  Drawing: distances to simple shapes (pixels)
// ===================================================================
static float dSeg(float x, float y, float ax, float ay, float bx, float by) {
    float vx = bx - ax, vy = by - ay, t = cl(((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy));
    float ex = x - ax - vx * t, ey = y - ay - vy * t;
    return sqrtf(ex * ex + ey * ey);
}
static float dst(float x, float y) { return sqrtf(x * x + y * y); }
static float rayR(float a, int n, float in, float out, float sharp) {           // the outline of an n-pointed star
    float k = fabsf(cs(a * n * 0.5f));
    return in + (out - in) * powf(k, sharp);
}
// The light on a raised ring line of half width w at distance d from its middle (dx, dy = outward)
static float roundK(float off, float w, float ux, float uy) { float t = off / w; return 1.0f - 0.28f * t * (ux * 0.55f + uy * 0.83f) - 0.10f * t * t; }

static const uint32_t* SHEET;
static V paving(int x, int y) {                     // the field, for the pieces that run out into it: it's painted first, so it can be read
    uint32_t c = SHEET[(PZ[PZ_FIELD].y + (y & 127)) * PLAZA_W + PZ[PZ_FIELD].x + (x & 127)];
    GA = (int)(c & 255);
    return hx((int)(c >> 8));
}

static V GRASS, GRASS2, GRASS3;                     // the world's own ground, for what grows in the joints

// ===================================================================
//  Haven: a village square. Honey sandstone, brick lanes, clover and flower beds
// ===================================================================
#define H_SAND   0xd2b284
#define H_SAND2  0xbd9868
#define H_PALE   0xe6d2aa
#define H_BRICK  0xb0603e
#define H_SLATE  0x64708e
#define H_JOINT  0x6e5a42
#define H_GOLD   0xf0bc48
static V hBloom(int k) { static const int F[5] = { 0xf4f0e4, 0xf8d048, 0xe85848, 0x86a8f0, 0xf08cc0 }; return hx(F[k % 5]); }
static V hSand(Cell c, float jw) {
    int t = (int)(hf(c.id, 1, 11) * 7);
    V b = t == 0 ? hx(0xc6a884) : t == 1 ? hx(H_PALE) : t == 2 ? hx(0xb89c84) : t == 3 ? hx(H_SAND2) : hx(H_SAND);
    V o = stoneK(c, b, jw, 0.06f, 0.17f);
    if (vn(PX * 0.09f + hf(c.id, 2, 12) * 9, PY * 0.30f, 64, 64, 13) > 0.72f) o = mul(o, 0.94f);     // layers in the sandstone
    return o;
}
static V hJoint(void) {
    float h = hf(PX, PY, 14), m = vn(PX / 16.0f, PY / 16.0f, 8, 8, 15);
    if (m > 0.52f) { if (h > 0.965f) return hBloom((int)(hf(PX, PY, 16) * 5)); return mul(h > 0.5f ? GRASS : GRASS2, 0.78f + 0.25f * h); }
    return mul(hx(H_JOINT), 0.85f + 0.25f * h);
}
static V hField(int x, int y) { Cell c = cSlabs(x, y); return c.e < 1.1f ? hJoint() : hSand(c, 1.1f); }
static V hBrick(Cell c, float jw) {
    int t = (int)(hf(c.id, 4, 17) * 6);
    V b = t == 0 ? hx(0x8c4632) : t == 1 ? hx(0xc87650) : t == 2 ? hx(0x9e5a48) : hx(H_BRICK);
    return stone(c, b, hx(0xcbb48c), jw, 0.07f, 0.16f);
}
static V hLane(int x, int y) {                       // red herringbone between dressed kerbs with slate studs
    float sx = x < 32 ? x + 0.5f : 63.5f - x;
    if (sx < 10) {
        Cell c = cBox((y >> 4) * 3 + (x >= 32), sx, (y & 15) + 0.5f, 10 - sx, 15.5f - (y & 15));
        if (x >= 32) c.nx = -c.nx;
        float dy = fabsf((y & 15) - 7.5f), dx = fabsf(sx - 5);
        if (dx + dy < 3.4f) return mul(hx(H_SLATE), dx + dy < 2 && (x + y) & 1 ? 1.25f : 1.0f);
        return stone(c, hx(H_PALE), hx(H_JOINT), 0.9f, 0.05f, 0.16f);
    }
    if (sx < 11.5f) return mul(hx(H_JOINT), 0.8f);
    return hBrick(cHerring(x + 0.5f, y + 0.5f, 8), 0.8f);
}
static V hPath(int x, int y) {                       // brick on edge, the grass creeping in from both sides
    float sx = x < 32 ? x + 0.5f : 63.5f - x, bite = 2.2f + 3.6f * vn(y / 8.0f, x < 32 ? 0.5f : 3.5f, 16, 8, 21) + 1.6f * hf(x < 32, y / 2, 22);
    if (sx < bite - 1.6f) { GA = PZ_CLEAR; return GRASS; }
    if (sx < bite) return mul(hf(x, y, 23) > 0.5f ? GRASS : GRASS2, 0.85f);
    if (sx < 11) { Cell c = cFlags(sx, y + 0.5f, 12, 128, 1, 11, 0.35f, 24 + (x >= 32)); c.e = fminf(c.e, 11 - sx); return c.e < 1 ? hJoint() : hSand(c, 1); }
    return hBrick(cBrick(x - 11 + 0.5f, y + 0.5f, 14, 8, 7, 9, 25), 0.8f);
}
static V hEdge(int x, int y) {                       // kerb with bites of grass, a row of bricks, a slate line
    float bite = 3.0f + 5.0f * vn(x / 9.14f, 0.5f, 14, 4, 31) + 2.0f * hf(x / 2, 1, 32);
    if (y < bite - 2) { GA = PZ_CLEAR; return GRASS; }
    if (y < bite) return hf(x, y, 33) > 0.94f ? hBloom(x) : mul(hf(x, y, 34) > 0.5f ? GRASS : GRASS3, 0.8f);
    if (y < 15) { Cell c = cFlags(x + 0.5f, y + 0.5f, 128, 15, 9, 1, 0.3f, 35); c.e = fminf(c.e, 14.6f - y); return c.e < 1 ? hJoint() : stoneK(c, hx(hf(c.id, 1, 36) > 0.5f ? 0xa8a098 : 0x948c88), 1, 0.08f, 0.18f); }
    if (y < 28) return hBrick(cBox(x / 8, (x & 7) + 0.5f, y - 14.5f, 7.5f - (x & 7), 28.5f - y - 0.5f), 0.8f);
    return grain(mul(hx(H_SLATE), y == 28 ? 1.2f : y == 31 ? 0.7f : 1.0f), 0.08f);
}
static V hCorner(int x, int y) {                     // a fan of cobbles round the inner corner
    float dx = 63.5f - x, dy = 63.5f - y, d = dst(dx, dy), a = ang(dy, dx);
    float bite = 60.5f - 5 * vn(a * 8, 0.5f, 64, 4, 41) - 2 * hf((int)(a * 40), 1, 42);
    if (d > bite) { GA = PZ_CLEAR; return GRASS; }
    if (d > bite - 2) return mul(GRASS2, 0.8f);
    if (d > 48) { Cell c = cRing(-dx, -dy, d, a, 48, 62, 28, 0, 43); return stone(c, hx(hf(c.id, 1, 36) > 0.5f ? 0xa8a098 : 0x948c88), hx(H_JOINT), 1, 0.08f, 0.18f); }
    if (d > 36) return hBrick(cRing(-dx, -dy, d, a, 36, 48, 40, 0, 44), 0.8f);
    if (d > 33) return mul(hx(H_SLATE), d > 35 ? 1.2f : 1.0f);
    int r = (int)(d / 8.25f);
    if (r == 0) return stone(cRing(-dx, -dy, d, a, 0, 8.25f, 4, 0, 45), hx(H_GOLD), hx(H_JOINT), 0.8f, 0.04f, 0.2f);
    Cell c = cRing(-dx, -dy, d, a, r * 8.25f, (r + 1) * 8.25f, 8 * r + 4, (r & 1) * 0.5f, 46 + r);
    return c.e < 0.9f ? hJoint() : hSand(c, 0.9f);
}
static V hRill(int x, int y) {                       // a flower bed between two rows of stone, with stepping slabs across it
    float sy = y < 16 ? y + 0.5f : 31.5f - y;
    if (sy < 6) { Cell c = cBrick(x + 0.5f + (y >= 16) * 5, sy, 16, 6, 0, 8, 51 + (y >= 16)); if (y >= 16) c.ny = -c.ny; return c.e < 0.8f ? mul(hx(H_JOINT), 0.9f) : stoneK(c, hx(H_PALE), 0.8f, 0.06f, 0.16f); }
    int sl = x & 63;
    if (sl >= 22 && sl < 42) { Cell c = cBox(x >> 6, sl - 21.5f, sy - 5.5f, 41.5f - sl, 99); if (c.e > 1) return hSand(c, 1); return mul(GRASS3, 0.62f); }
    float h = hf(x, y, 53), m = vn(x / 8.0f, y / 8.0f, 16, 4, 54);
    V g = mul(m > 0.5f ? GRASS : GRASS2, 0.62f + 0.34f * qz(h, 3));
    int bx = x / 5, by = (y - 6) / 5, ox = x - bx * 5 - 1 - (int)(hf(bx, by, 55) * 2), oy = y - 6 - by * 5 - 1 - (int)(hf(bx, by, 56) * 2);   // blossoms
    if (hf(bx, by, 57) > 0.38f && by < 4 && abs(ox) + abs(oy) <= 1) {
        int kind = (int)(vn(x / 21.3f, 0.5f, 6, 4, 58) * 5.99f);
        return ox == 0 && oy == 0 ? hx(kind == 1 ? 0xc87828 : 0xffe27a) : mul(hBloom(kind), oy < 0 || ox < 0 ? 1.0f : 0.86f);
    }
    return g;
}
static V hRoundel(int x, int y, float* dx, float* dy, float* d, bool* out) {      // the round stone a plate's picture sits in
    *dx = x - 31.5f; *dy = y - 31.5f; *d = dst(*dx, *dy);
    float a = ang(*dy, *dx);
    *out = true;
    if (*d > 31) { GA = PZ_CLEAR; return hx(H_JOINT); }
    if (*d > 23.5f) return hBrick(cRing(*dx, *dy, *d, a, 23.5f, 31, 28, 0, 61), 0.9f);
    if (*d > 21) return mul(hx(H_SLATE), roundK(*d - 22.2f, 1.3f, *dx / *d, *dy / *d) * 1.05f);
    *out = false;
    int tx = x >> 2, ty = y >> 2;                                       // small mosaic squares
    return grain(mul(hx(H_PALE), (0.96f + 0.08f * hf(tx, ty, 62)) * ((x & 3) == 3 || (y & 3) == 3 ? 0.93f : 1.0f)), 0.04f);
}
static void pickAt(float x, float y, float s, float flip, int* part) {    // a pickaxe leaning to one side: 1 = on its handle, 2 = its head
    float px = x * flip / s, py = y / s;                                // from bottom left (-1, 1) to top right
    float t = (px - py) * 0.7071f, u = (px + py) * 0.7071f;             // along the handle, across it
    *part = 0;
    if (t > -1.25f && t < 1.02f && fabsf(u) < 0.10f) *part = 1;
    float cx = t - 0.22f, r = dst(cx, u), an = ang(u, cx), w = 0.19f * (1 - fabsf(an) / 0.92f);
    if (fabsf(an) < 0.92f && fabsf(r - 0.74f) < w) *part = 2;
}
static bool picks(float x, float y, float s, V* o) {
    for (int k = 0; k < 2; k++) {
        int part; pickAt(x, y, s, k ? 1 : -1, &part);
        float l = (y + x * (k ? -1 : 1)) < 0 ? 1.12f : 0.86f;
        if (part == 1) { *o = mul(hx(0x8a5630), l); return true; }
        if (part == 2) { *o = mul(hx(0x7c8aa8), l); return true; }
    }
    return false;
}
static V hPlate(int k, int x, int y) {
    float dx, dy, d; bool out;
    V o = hRoundel(x, y, &dx, &dy, &d, &out);
    if (out) return o;
    float a = ang(dy, dx);
    if (k == 0) {                                                       // a sunflower
        float r = 9 + 10 * powf(fabsf(cs(a * 6)), 0.55f), r2 = 8 + 8 * powf(fabsf(sn(a * 6)), 0.55f);
        if (d < 7.5f) return mul(hx((((int)(d * 0.9f + a * 3)) & 1) ? 0x7a4a26 : 0x5c361c), d < 3 ? 1.3f : 1);
        if (d < r) return mul(hx(0xf4c040), sn(a * 12) > 0 ? 1.02f : 0.88f);
        if (d < r2) return hx(0xd08c28);
        if (d < 20 && fabsf(sn(a * 4)) > 0.94f) return mul(GRASS2, 0.95f);
    } else if (k == 1) { V p; if (picks(dx, dy + 1, 15, &p)) return p; if (dst(dx, dy + 1) < 17.4f && picks(dx - 1, dy, 15, &p)) return mul(o, 0.72f); }
    else if (k == 2) {                                                  // a cut gem
        float ax = fabsf(dx), top = -9.0f, mid = -2.5f;
        if (dy > top && dy < 15 && ax < (dy < mid ? 9 + (dy - top) * 0.9f : (15 - dy) * 0.86f)) {
            float f = dy < mid ? (ax < 5 ? 1.25f : dx < 0 ? 1.1f : 0.85f) : ax < (15 - dy) * 0.36f ? 1.0f : dx < 0 ? 1.14f : 0.74f;
            if (fabsf(dy - mid) < 0.6f) f = 1.4f;
            return mul(hx(0x3c8cd8), f);
        }
        if (d > 16 && d < 19 && fabsf(sn(a * 4)) > 0.75f) return hx(H_GOLD);
    } else {                                                            // the mine's winding wheel
        if (fabsf(d - 16) < 2.3f || d < 4) return mul(hx(0x7a4c2c), d < 1.8f ? 1.6f : d > 16 ? 0.85f : 1.1f);
        if (d < 16 && fabsf(sn(a * 4)) * d < 5.0f) return mul(hx(0x9a6438), dy < 0 ? 1.1f : 0.9f);
    }
    return o;
}
static V hMedal(int x, int y) {
    float dx = x - 127.5f, dy = y - 127.5f, d = dst(dx, dy), a = ang(dy, dx), ux = dx / (d + 0.1f), uy = dy / (d + 0.1f);
    if (d > 126) {                                                      // outside the circle: the field, a flower in the angle
        float cx = fabsf(dx) - 113, cy = fabsf(dy) - 113, r = dst(cx, cy), b = ang(cy, cx);
        if (r < 11) {
            if (r > 9.4f) return mul(hx(H_SLATE), 1.0f);
            if (r < 3) return hx(0xffd860);
            if (r < 4.6f + 4.2f * fabsf(cs(b * 2.5f))) return mul(hx(0xf6eee0), cs(b * 5) > 0 ? 1.0f : 0.9f);
            return mul(GRASS2, 0.8f);
        }
        Cell c = cSlabs(x, y); return c.e < 1.1f ? hJoint() : hSand(c, 1.1f);
    }
    if (d > 114) return stone(cRing(dx, dy, d, a, 114, 126, 64, 0, 71), hx(0x9c9490), hx(H_JOINT), 1, 0.12f, 0.18f);
    if (d > 101) return hBrick(cRing(dx, dy, d, a, 101, 114, 88, 0, 72), 0.9f);
    if (d > 98) return mul(hx(H_GOLD), roundK(d - 99.5f, 1.6f, ux, uy));
    if (d > 78) {                                                       // the laurel wreath on slate
        float f = fr(a / (2 * PI) + 1) * 40, i = floorf(f), t = f - i, r = d - 88;
        float side = r < 0 ? -1 : 1, lx = (t - 0.5f) * 13.2f + fabsf(r) * 0.55f - 2.4f, ly = fabsf(r) - 4.4f, in = lx * lx / 22 + ly * ly / 10.5f;
        if (fabsf(r) < 0.8f) return mul(GRASS3, 0.78f);
        if (in < 1) return mul(((int)i & 1) ? GRASS : GRASS2, (fabsf(ly - lx * 0.1f) < 0.55f ? 0.72f : side * uy < 0 ? 1.14f : 0.92f));
        if ((int)i % 5 == 2 && dst((t - 0.5f) * 13.2f, fabsf(r) - 7.6f) < 1.7f) return hx(0xe05a48);
        return grain(mul(hx(0x4c566e), 0.94f + 0.1f * hf((int)(a * 18), (int)(d / 5), 73)), 0.06f);
    }
    if (d > 75) return mul(hx(H_GOLD), roundK(d - 76.5f, 1.6f, ux, uy));
    // inside: a sun of 16 rays in gold, brick and cream over sandstone mosaic
    float r1 = rayR(a, 8, 20, 73, 5.0f), r2 = rayR(a + PI / 8, 8, 20, 57, 4.0f), r3 = rayR(a + PI / 16, 16, 20, 40, 2.0f);
    if (d < 27) {                                                       // the crossed pickaxes in the middle
        V p;
        if (d > 24.5f) return mul(hx(H_GOLD), roundK(d - 25.7f, 1.3f, ux, uy));
        if (d < 22 && picks(dx, dy + 1.5f, 17, &p)) return p;
        return grain(mul(hx(0x3e6c62), (0.95f + 0.1f * hf(x >> 2, y >> 2, 74)) * ((x & 3) == 3 || (y & 3) == 3 ? 0.88f : 1)), 0.05f);
    }
    float s = sn(a * 8);
    if (d < r1) return grain(mul(hx(H_GOLD), s > 0 ? 1.06f : 0.80f), 0.05f);
    if (d < r1 + 1.4f && d > 28) return mul(hx(0x7a5228), 0.9f);
    if (d < r2) return grain(mul(hx(H_BRICK), s < 0 ? 1.12f : 0.86f), 0.06f);
    if (d < r3) return grain(mul(hx(H_SLATE), 1.05f), 0.06f);
    Cell c = cRing(dx, dy, d, a, floorf(d / 8) * 8, floorf(d / 8) * 8 + 8, 24 + 6 * (int)(d / 16), ((int)(d / 8) & 1) * 0.5f, 76 + (int)(d / 8));
    return stone(c, hx(0xf0e0bc), hx(0xb49a70), 0.6f, 0.05f, 0.08f);
}

// ===================================================================
//  Crimson: a forge floor. Basalt columns with lava in the cracks, dragon scales up to the skull
// ===================================================================
#define C_BASALT 0x54464f
#define C_DARK   0x2a2026
#define C_IRON   0x5c5664
#define C_BRONZE 0xc07c40
#define C_BONE   0xd9c9a6
static V lavaCol(float t) {                          // 0 = crusting over .. 1 = white hot
    t = qz(cl(t), 7);
    return t < 0.45f ? mix(hx(0x8c1a0a), hx(0xe8500f), t / 0.45f) : t < 0.8f ? mix(hx(0xe8500f), hx(0xffa928), (t - 0.45f) / 0.35f) : mix(hx(0xffa928), hx(0xffee9a), (t - 0.8f) / 0.2f);
}
static V cBasalt(Cell c, float jw) {
    int t = (int)(hf(c.id, 1, 81) * 5);
    V b = t == 0 ? hx(0x463a44) : t == 1 ? hx(0x64525a) : t == 2 ? hx(0x5a4248) : hx(C_BASALT);
    V o = stoneK(c, b, jw, 0.07f, 0.24f);
    if (c.e > jw + 3.6f && c.e < jw + 4.7f && hf(c.id, 2, 82) > 0.45f) o = mul(o, 0.86f);         // worn rings inside some columns
    return o;
}
static V cSeam(float e, float jw, float heat) {      // what's between the columns: soot, or lava where it's hot
    if (heat > 0) return glowing(lavaCol(0.35f + heat * 0.9f - e / jw * 0.35f));
    return mul(hx(0x1c1418), 0.9f + 0.3f * hf(PX, PY, 83));
}
static V cField(int x, int y) {
    Cell c = cHex(x + 0.5f, y + 0.5f, 128, 128, 5, 6, 84);
    float heat = (vn(x / 16.0f, y / 16.0f, 8, 8, 85) * 0.75f + vn(x / 8.0f, y / 8.0f, 16, 16, 86) * 0.25f - 0.60f) * 3.2f, jw = heat > 0 ? 1.5f + 1.3f * cl(heat) : 1.2f;
    if (c.e < jw) return cSeam(c.e, jw, heat);
    V o = cBasalt(c, jw);
    if (heat > 0 && c.e < jw + 2.2f) o = mix(o, hx(0xb84018), 0.38f * cl(heat * 2));               // the edges catch its light
    return o;
}
static V cScale(float x, float y, float w, float h, int perRow, V base, V rim, int seed) {        // overlapping scales, tips down
    int row = (int)floorf(y / h);
    float top = y - row * h, R = w * 0.5f;
    for (int k = 1; k >= 0; k--) {                                      // the row above hangs over this one
        int r = row - k;
        float xx = x + (wrap(r, 2)) * R;
        int col = (int)floorf(xx / w);
        float cx = xx - (col + 0.5f) * w, d = dst(cx, top * 1.15f);
        if (k && d >= R) continue;
        float in = k ? R - d : fmaxf(R + h - top, 2.5f);                // how far inside its tip
        float tone = 0.92f + 0.18f * hf(wrap(col, perRow), wrap(r, 64), seed);
        if (in < 1.2f) return mul(rim, cx < 0 ? 1.1f : 0.85f);
        if (fabsf(cx) < 0.7f && in > 3) return mul(base, tone * 0.78f);
        return mul(base, tone * (k ? 0.92f + 0.35f * top / h : 0.62f + 0.32f * top / h) * (cx < 0 ? 1.06f : 0.94f));
    }
    return base;
}
static V cRivet(float dx, float dy, V under) {
    float d = dst(dx, dy);
    if (d < 2.3f) return mul(hx(0x9a8f9c), dx + dy < -0.6f ? 1.3f : dx + dy > 1.2f ? 0.7f : 1.0f);
    return d < 3.2f ? mul(under, 0.7f) : under;
}
static V cIron(float along, float across, float w, int every, int seed) {       // a riveted bar, w pixels wide
    float k = across < 1.2f ? 1.35f : across > w - 1.2f ? 0.62f : 1.0f;
    V o = grain(mul(hx(C_IRON), k * (0.94f + 0.1f * vn(along / 8, across / 4, 16, 8, seed))), 0.08f);
    float f = fr(along / every) * every;
    if (f < 1) return mul(o, 0.6f);
    return cRivet(f - every * 0.5f, across - w * 0.5f, o);
}
static V cLane(int x, int y) {
    float sx = x < 32 ? x + 0.5f : 63.5f - x;
    if (sx < 7) return cIron(y + 0.5f, x < 32 ? sx : 7 - sx, 7, 16, 91);
    if (sx < 9) return glowing(lavaCol(0.55f + 0.35f * vn(y / 8.0f, 0.5f, 16, 4, 92)));
    if (sx < 10) return hx(C_DARK);
    return cScale(x - 10 + 0.5f, y + 0.5f, 11, 8, 4, hx(0x9a2c30), hx(0xd08a48), 93);
}
static V cPath(int x, int y) {
    float sx = x < 32 ? x + 0.5f : 63.5f - x, f = fr((y + (x < 32 ? 0 : 5)) / 16.0f), jag = 1 + 7 * fabsf(f - 0.5f) + 2.5f * hf(y >> 4, x < 32, 94);
    if (sx < jag) { GA = PZ_CLEAR; return hx(C_DARK); }
    if (sx < 9) return mul(hx(0x3c3240), f < 0.5f ? 1.25f : 0.85f);                               // splinters of black glass
    if (sx < 14) return cIron(y + 0.5f, x < 32 ? sx - 9 : 14 - sx, 5, 32, 95);
    Cell c = cBrick(x - 14 + 0.5f, y + 0.5f, 12, 8, 6, 4, 96);
    float heat = (vn(x / 16.0f, y / 16.0f, 4, 8, 97) - 0.66f) * 4;
    if (c.e < 0.9f) return heat > 0 ? cSeam(c.e, 0.9f, heat) : hx(0x1e1518);
    return stoneK(c, hx(hf(c.id, 1, 98) > 0.7f ? 0x7c3a34 : hf(c.id, 1, 98) > 0.4f ? 0x642c2e : 0x4c343c), 0.9f, 0.08f, 0.2f);
}
static V cEdge(int x, int y) {
    int i = x >> 3; float f = (x & 7) + 0.5f - 4 + (hf(i, 1, 101) - 0.5f) * 2, tip = 0.5f + 8 * hf(i, 2, 101);     // shards of black glass
    if (y < 15) {
        float half = (y - tip) * 0.55f + 0.4f;
        if (y < tip || (fabsf(f) > half && y < 11)) { GA = PZ_CLEAR; return hx(C_DARK); }
        if (y >= 11 && fabsf(f) > half) return mul(hx(0x241a22), 1);
        return f < -half * 0.2f ? mul(hx(0x5e4e68), y < tip + 2 ? 1.5f : 1.0f) : mul(hx(0x332838), 1);
    }
    if (y < 24) return cIron(x + 0.5f, y - 14.5f, 9, 32, 102);
    if (y < 27) return glowing(lavaCol(0.45f + 0.5f * vn(x / 8.0f, 0.5f, 16, 4, 103) - (y != 25) * 0.18f));
    return mul(hx(C_IRON), y == 27 ? 0.6f : y == 28 ? 1.3f : 0.95f);
}
static V cCorner(int x, int y) {
    float dx = 63.5f - x, dy = 63.5f - y, d = dst(dx, dy), a = ang(dy, dx), f = a / (PI * 0.5f) * 11;
    int i = (int)f; f -= i;
    float tip = 62 - 8 * hf(i, 3, 104), half = (tip - d) * 0.55f + 0.4f, off = (f - 0.5f) * 8;
    if (d > 48.5f) {
        if (d > tip || (fabsf(off) > half && d > 52)) { GA = PZ_CLEAR; return hx(C_DARK); }
        if (fabsf(off) > half) return hx(0x241a22);
        return off < 0 ? hx(0x332838) : hx(0x5e4e68);
    }
    if (d > 40) return cIron(a * 44, 48.5f - d, 8.5f, 23, 105);
    if (d > 37) return glowing(lavaCol(0.45f + 0.5f * vn(a * 7, 0.5f, 64, 4, 106) - (fabsf(d - 38.5f) > 0.6f) * 0.18f));
    if (d > 34) return mul(hx(C_IRON), d > 36 ? 0.6f : 1.1f);
    if (d > 11) { V o = cScale(a * 26, 34 - d, 10.2f, 6, 64, hx(0x862830), hx(C_BRONZE), 107); return o; }
    return d > 8 ? mul(hx(C_BRONZE), 1.05f) : d > 6.5f ? hx(C_DARK) : glowing(lavaCol(1.05f - d * 0.1f));
}
static V cLava(float x, float y, int px, int py, int seed) {     // a lava stream, half crusted over
    Cell c = cFlags(x, y, (float)px, (float)py, px / 12, py > 24 ? py / 12 : 2, 0.9f, seed);
    float hot = vn(x / 16, y / 16, px / 16, 4, seed + 1), w = 1.1f + 2.8f * hot;
    if (c.e < w) return glowing(lavaCol(1.0f - c.e / w * 0.45f - (1 - hot) * 0.2f));
    if (c.e < w + 1.3f) return glowing(lavaCol(0.22f));
    return mul(hx(0x3a2426), 1 + 0.35f * -(c.nx * 0.5f + c.ny * 0.8f) * (c.e < w + 2.6f) + 0.2f * (hf(PX, PY, seed) - 0.5f));
}
static V cRill(int x, int y) {
    float sy = y < 16 ? y + 0.5f : 31.5f - y;
    if (sy < 6.5f) return cIron(x + 0.5f, y < 16 ? sy : 6.5f - sy, 6.5f, 32, 111 + (y >= 16));
    if (sy < 8) return hx(0x1c1216);
    if ((x & 63) >= 28 && (x & 63) < 36) { float f = (x & 63) - 27.5f; return grain(mul(hx(C_IRON), f < 1 ? 1.35f : f > 7 ? 0.6f : f > 3 && f < 5 ? 0.7f : 1.0f), 0.08f); }   // a bar across
    return cLava(x + 0.5f, y - 8, 128, 16, 112);
}
static V cPlate(int k, int x, int y) {
    float dx = x - 31.5f, dy = y - 31.5f, d = dst(dx, dy), a = ang(dy, dx), ax = fabsf(dx), ay = fabsf(dy), m = fmaxf(ax, ay), oct = fmaxf(m, (ax + ay) * 0.7071f);
    if (oct > 31.4f) { GA = PZ_CLEAR; return hx(C_DARK); }
    if (oct > 30.5f) return hx(0x1a1014);
    if (oct > 23.5f) {                                                  // an eight-sided iron frame
        float l = -(dx * 0.55f + dy * 0.83f) / (d + 0.1f), kk = oct > 29.3f ? 1 + 0.35f * l : oct < 24.7f ? 1 - 0.35f * l : 1;
        V o = grain(mul(hx(C_IRON), kk), 0.08f);
        float s = fr(a / (2 * PI) * 8 + 1.0f) - 0.5f;
        return cRivet(s * 21, oct - 27, o);
    }
    if (oct > 22) return hx(0x1a1014);
    if (k == 0) {                                                       // a grate over the forge fire
        float gx = fr((x + 0.5f) / 7) * 7, gy = fr((y + 0.5f) / 7) * 7;
        if (gx < 2.4f || gy < 2.4f) return mul(hx(0x4e4854), gx < 1 || gy < 1 ? 1.4f : 0.9f);
        return glowing(lavaCol(1.05f - d * 0.034f + 0.25f * (vn(x / 6.0f, y / 6.0f, 16, 16, 121) - 0.5f)));
    }
    V floor = mul(hx(0x33262c), 0.95f + 0.1f * hf(x >> 1, y >> 1, 122));
    if (k == 1) {                                                       // a flame
        float yy = (dy + 19) / 36, w = yy < 0 || yy > 1 ? -1 : 12.5f * sn(PI * powf(yy, 1.7f)) + 1.2f, sway = 3.2f * sn(yy * 5.2f + 0.6f) * (1 - yy);
        float e = w - fabsf(dx - sway);
        if (e > 0) return glowing(lavaCol(0.25f + e * 0.075f + yy * 0.25f));
        for (int s = -1; s <= 1; s += 2) { float y2 = (dy + 9) / 24, w2 = y2 < 0 || y2 > 1 ? -1 : 5 * sn(PI * powf(y2, 1.6f)); if (w2 - fabsf(dx - s * (13 - 3 * y2)) > 0) return glowing(lavaCol(0.35f + y2 * 0.3f)); }
    } else if (k == 2) {                                                // a horned skull, like the one over the cave
        float hr = dst(ax - 7, dy + 11), ha = ang(dy + 11, ax - 7);
        if (fabsf(hr - 9.5f) < 2.6f - 1.5f * cl((-ha - 0.2f)) && ha < 0.9f && ha > -1.45f && ax > 7) return mul(hx(0x6a5672), dx < 0 ? 1.25f : 0.9f);
        bool head = (ax * ax / 110 + (dy + 3) * (dy + 3) / 95 < 1) || (ax < 7.2f - (dy - 4) * 0.18f && dy > 3 && dy < 15);
        if (head) {
            if (dst(ax - 5, dy + 1.5f) < 2.9f && dy > ax * 0.45f - 5.4f) return glowing(lavaCol(0.9f - 0.12f * dst(ax - 5, dy + 1.5f)));
            if (ax < 1.6f && dy > 4 && dy < 7) return hx(C_DARK);
            if (dy > 10 && ((int)(ax + 1) % 3) == 0) return hx(0x4a3430);
            return mul(hx(C_BONE), dx + dy < -4 ? 1.08f : dx > 5 ? 0.78f : 0.95f);
        }
    } else {                                                            // three claw marks burning in the stone
        for (int i = -1; i <= 1; i++) {
            float yy = (dy + 17) / 34, cx = i * 10.5f + 5 * (0.5f - yy) + 2.5f * sn(yy * 3), w = yy < 0 || yy > 1 ? -1 : 3.1f * sn(PI * powf(yy, 0.7f)), e = w - fabsf(dx - cx);
            if (e > 0) return glowing(lavaCol(0.42f + e * 0.2f));
            if (e > -1.4f && w > 0.4f) return hx(0x180e12);
        }
    }
    return floor;
}
static V cMedal(int x, int y) {                      // the dragon's eye
    float dx = x - 127.5f, dy = y - 127.5f, d = dst(dx, dy), a = ang(dy, dx), ux = dx / (d + 0.1f), uy = dy / (d + 0.1f);
    if (d > 126) return paving(x, y);
    if (d > 114) {                                                      // iron, a stud every 15 degrees
        float f = fr(a / (2 * PI) * 24 + 1) - 0.5f, k = d > 124.6f ? 1 + 0.4f * -(ux * 0.55f + uy * 0.83f) : d < 115.4f ? 1 + 0.4f * (ux * 0.55f + uy * 0.83f) : 1.0f;
        V o = grain(mul(hx(C_IRON), k), 0.08f);
        if (fabsf(f) * 31 > 14.7f) return mul(o, 0.55f);
        return cRivet((f * 31), d - 120, o);
    }
    if (d > 111) return glowing(lavaCol(0.55f + 0.3f * vn(a * 9 + 32, 0.5f, 64, 4, 131) - (fabsf(d - 112.5f) > 0.7f) * 0.15f));
    if (d > 93) {                                                       // fangs all round, pointing in
        float f = fr(a / (2 * PI) * 30 + 1) - 0.5f, w = 10.4f * (d - 94) / 17, off = f * 2 * PI * d / 30 + (111 - d) * 0.12f;
        if (d > 109.5f) return mul(hx(0x4a2c30), 1);
        if (fabsf(off) < w * 0.5f) return mul(hx(C_BONE), (off * (uy > 0 ? 1 : -1) < 0 ? 1.04f : 0.80f) * (0.80f + 0.2f * (d - 93) / 16));
        return mul(hx(0x24161c), 1);
    }
    if (d > 90) return mul(hx(C_BRONZE), roundK(d - 91.5f, 1.6f, ux, uy));
    // the eye: two arcs, the iris behind a slit
    const float C0 = 45.6f, R0 = 95.6f;
    float lid = R0 - fmaxf(dst(dx, dy - C0), dst(dx, dy + C0));
    if (lid < 0) {                                                      // scales lie round it, smaller toward the lids
        float s = -lid;
        if (s < 5) return mul(hx(0x34222c), s < 1.4f ? 0.7f : dy < 0 ? 1.5f : 1.0f);
        if (s < 6.4f) return mul(hx(C_BRONZE), 0.9f);
        return cScale(dx + 220, dy < 0 ? 200 - s : s + 100, 12, 8, 64, hx(0x8c2830), hx(0xb86c3c), 132);
    }
    if (lid < 2.2f) return hx(0x180c10);
    float ir = dst(dx, dy * 0.96f);
    if (ir < 44) {
        float slit = 8.5f * (1 - dy * dy / (47.0f * 47)), e = fabsf(dx) - slit;
        if (dst(dx + 15, dy + 19) < 5.2f || dst(dx + 7, dy + 28) < 2.3f) return glowing(hx(0xfff8dc));
        if (e < 0) return mul(hx(0x140608), 1);
        if (e < 1.6f) return glowing(hx(0xffe880));
        float ray = vn(a * 11 + 40, ir / 18, 256, 8, 133) * 0.5f + vn(a * 26 + 90, ir / 9, 256, 8, 134) * 0.5f;
        if (ir > 41.5f) return mul(hx(0x401014), 1);
        return glowing(lavaCol(1.02f - ir / 44 * 0.72f + (ray - 0.5f) * 0.55f));
    }
    float vein = fabsf(vn(dx / 11 + 20, dy / 6 + 20, 64, 64, 135) - 0.5f);
    if (vein < 0.035f && lid > 4) return glowing(lavaCol(0.25f));
    return mul(hx(0x5c2024), (0.75f + 0.3f * cl(lid / 16)) * (0.96f + 0.08f * hf(x, y, 136)));
}

// ===================================================================
//  Frost: slabs of lake ice, a log boardwalk, bands in a knitted Nordic pattern, snow blown over the edges
// ===================================================================
#define F_ICE   0x9accec
#define F_DEEP  0x2f6cae
#define F_SNOW  0xf2f7fd
#define F_SHADE 0xc4d8ee
#define F_STONE 0x7f90ae
#define F_WOOD  0x9c704c
#define F_RUNE  0x9cf4ff
static V fSnow(float k) { return mul(mix(hx(F_SHADE), hx(F_SNOW), qz(cl(k), 4)), 0.985f + 0.03f * hf(PX, PY, 141)); }
static V fIce(Cell c, float jw, int px, int py) {    // one slab of ice
    float t = hf(c.id, 1, 142);
    V b = t < 0.25f ? hx(0x86bce4) : t < 0.5f ? hx(0xaedaf2) : t < 0.7f ? hx(0x78aeda) : hx(F_ICE);
    V o = stoneK(c, b, jw, 0.03f, 0.13f);
    float s = fr((PX + PY * 0.8f) / 40 + t * 3);                       // the sky in it
    if (s < 0.10f || (s > 0.16f && s < 0.20f)) o = mix(o, hx(0xffffff), 0.34f);
    float n = vn(PX / 10.0f, PY / 10.0f, px, py, 143 + c.id % 7);
    if (fabsf(n - 0.5f) < 0.022f && c.e > jw + 1 && t > 0.35f) o = mix(o, hx(0xffffff), 0.55f);   // hairline cracks
    return o;
}
static V fField(int x, int y) {
    Cell c = cFlags(x + 0.5f, y + 0.5f, 128, 128, 5, 5, 0.85f, 144);
    float jw = 0.9f + 2.4f * cl((vn(x / 16.0f, y / 16.0f, 8, 8, 145) - 0.45f) * 2.6f);              // snow in the gaps, more in places
    if (c.e < jw) return fSnow(0.35f + c.e * 0.4f);
    return fIce(c, jw, 12, 12);
}
static V fLane(int x, int y) {                       // split logs, side by side, snow left between them
    int i = y >> 4; float ly = (y & 15) + 0.5f, sx = x < 32 ? x + 0.5f : 63.5f - x, cut = 1.0f + 3 * hf(i, x < 32, 151);
    float snow = vn(x / 8.0f, y / 5.33f, 8, 24, 152);
    if (ly < 1.4f || ly > 15.2f) return snow > 0.45f ? fSnow(0.8f) : hx(0x3a2a22);
    if (sx < cut) { return fSnow(0.5f); }
    if (sx < cut + 5) {                                                 // sawn ends with their rings
        float e = dst((sx - cut - 2.5f) * 1.5f, ly - 8);
        return e > 7 ? mul(hx(0x5e3f2a), 1) : mul(hx(0xd6ae7c), fr(e / 2.4f) < 0.35f ? 0.8f : 1.0f);
    }
    float k = 0.70f + 0.42f * sn(PI * powf(ly / 16, 0.75f)), g = vn(x / 9.0f + i * 5, y / 1.6f, 64, 80, 153);
    if (snow > 0.70f && ly < 9) return fSnow(0.9f);
    V o = mul(hx(hf(i, 1, 154) > 0.5f ? F_WOOD : 0x8a6040), k * (g > 0.62f ? 0.88f : 1.0f));
    float kn = dst((x - 14 - 36 * hf(i, 2, 155)) * 0.7f, ly - 8);
    if (kn < 2.4f) return mul(hx(0x5a3c28), kn < 1 ? 0.8f : 1);
    if (fabsf(sx - 14) < 0.9f && fabsf(ly - 7.5f) < 1.2f) return hx(0x4a4e5c);                     // the nails
    return o;
}
static V fPath(int x, int y) {                       // cleared flagstones between two banks of snow
    float sx = x < 32 ? x + 0.5f : 63.5f - x, bank = 10 + 4 * vn(y / 10.67f, x < 32 ? 0.5f : 2.5f, 12, 8, 161), out = 1 + 4 * vn(y / 8.0f, x < 32 ? 4.5f : 6.5f, 16, 8, 162);
    if (sx < out) { GA = PZ_CLEAR; return hx(F_SNOW); }
    if (sx < bank) return fSnow(x < 32 ? 1.1f - (sx - out) / (bank - out) * 0.6f : 0.5f + (sx - out) / (bank - out) * 0.7f);
    if (sx < bank + 1.5f) return mul(hx(0x9fb8d6), 1);
    Cell c = cFlags(x + 0.5f, y + 0.5f, 64, 128, 4, 9, 0.55f, 163);
    if (c.e < 1.1f) return fSnow(0.3f);
    return stoneK(c, hx(hf(c.id, 1, 164) > 0.6f ? 0x8c9cba : hf(c.id, 1, 164) > 0.25f ? F_STONE : 0x6c7c9c), 1.1f, 0.05f, 0.2f);
}
// The knitted band: 11 stitches high, 16 long
static const char* const KNIT[11] = {
    "rrrrrrrrrrrrrrrr", "bbbbbbbbbbbbbbbb", "wbbbbbwbbbbbbwbb", "bwbbbwbwbbbbwbwb", "bbwbwbbbwbbwbbbw",
    "rbbwbbbrbbwwbbbb", "bbwbwbbbwbbwbbbw", "bwbbbwbwbbbbwbwb", "wbbbbbwbbbbbbwbb", "bbbbbbbbbbbbbbbb", "rrrrrrrrrrrrrrrr" };
static V fKnit(int u, int v) {
    char c = v < 0 || v > 10 ? 'b' : KNIT[v][u & 15];
    return grain(c == 'r' ? hx(0xc8484c) : c == 'w' ? hx(0xf6f8fc) : hx(0x3a6cb0), 0.10f);
}
static V fEdge(int x, int y) {
    float out = 1 + 5.5f * vn(x / 10.67f, 0.5f, 12, 4, 171) + 1.2f * hf(x >> 2, 1, 172), in = 11 + 4 * vn(x / 8.0f, 2.5f, 16, 4, 173);
    if (y < out) { GA = PZ_CLEAR; return hx(F_SNOW); }
    if (y < in) return fSnow(1.15f - (y - out) / (in - out) * 0.6f);
    if (y < 17) { Cell c = cBrick(x + 0.5f, y - 8 + 0.5f, 16, 9, 0, 8, 174); return c.e < 0.8f ? fSnow(0.2f) : stoneK(c, hx(F_STONE), 0.8f, 0.07f, 0.2f); }
    if (y < 18 || y > 29) return mul(hx(0xd6e4f4), y == 31 ? 0.78f : 1);
    return fKnit(x, y - 18);
}
static float flake(float dx, float dy, float R) {    // how deep inside a snowflake of radius R (< 0: outside)
    float d = dst(dx, dy), a = ang(dy, dx) + PI / 2;                 // one arm points up
    a = fabsf(fr(a / (PI / 3) + 6.5f) - 0.5f) * (PI / 3);
    float u = d * cs(a), v = d * sn(a), w = R * 0.034f, best = u > R ? -1 : w * 1.25f - v;
    static const float BR[4][2] = { { 0.28f, 0.16f }, { 0.46f, 0.30f }, { 0.65f, 0.24f }, { 0.82f, 0.13f } };
    for (int i = 0; i < 4; i++) { float t = BR[i][0] * R, l = BR[i][1] * R, e = w - dSeg(u, v, t, 0, t + l * 0.62f, l * 0.78f); if (e > best) best = e; }
    float tip = R * 0.07f - fabsf(u - R * 0.96f) - v * 1.2f;
    if (tip > best) best = tip;
    float hex = R * 0.026f - fabsf(u - R * 0.17f);
    if (hex > best) best = hex;
    return best;
}
static float rune(int k, float x, float y) {         // distance to a rune's strokes, in a box -1..1 x -1.4..1.4
    static const signed char S[8][13] = {                               // strokes x0 y0 x1 y1 in tenths
        { 3, -6, 14, -6, -14, -6, -14, 6, -7, -6, -3, 6, 4 }, { 2, 0, -14, 0, 14, 0, -14, 7, -5 }, { 3, -5, -14, -5, 14, -5, -14, 6, -8, 6, -8, -5, 0 },
        { 3, -6, -14, -6, 14, 6, -14, 6, 14, -6, -3, 6, 3 }, { 2, 0, -14, 0, 14, -7, -7, 7, 3 }, { 3, 0, -14, 0, 14, 0, -4, 7, -12, 0, -4, -7, -12 },
        { 3, -6, 14, -6, -14, -6, -14, 5, -4, 5, -4, -6, 5 }, { 3, 0, -14, 7, 0, 7, 0, 0, 14, 0, 14, -7, 0 } };
    const signed char* s = S[k & 7];
    float b = 9;
    for (int i = 0; i < s[0]; i++) b = fminf(b, dSeg(x, y, s[1 + i * 4] * 0.1f, s[2 + i * 4] * 0.1f, s[3 + i * 4] * 0.1f, s[4 + i * 4] * 0.1f));
    if ((k & 7) == 7) b = fminf(b, dSeg(x, y, -0.7f, 0, 0, -1.4f));
    return b;
}
static V fCorner(int x, int y) {
    float dx = 63.5f - x, dy = 63.5f - y, d = dst(dx, dy), a = ang(dy, dx), out = 60.5f - 5 * vn(a * 7, 0.5f, 64, 4, 181), in = 50 - 3 * vn(a * 9, 2.5f, 64, 4, 182);
    if (d > out) { GA = PZ_CLEAR; return hx(F_SNOW); }
    if (d > in) return fSnow(0.55f + (d - in) / (out - in) * 0.6f);
    if (d > 45) { Cell c = cRing(-dx, -dy, d, a, 45, 56, 20, 0, 183); return c.e < 0.8f ? fSnow(0.2f) : stoneK(c, hx(F_STONE), 0.8f, 0.07f, 0.2f); }
    if (d > 44) return hx(0xd6e4f4);
    if (d > 33) return fKnit((int)(a / (PI * 0.5f) * 64), (int)(44 - d));
    if (d > 32) return hx(0xd6e4f4);
    float e = flake(dx, dy, 30);
    if (e > 0) return glowing(hx(0xf0fbff));
    if (flake(dx + 1, dy + 1, 30) > 0) return mul(hx(F_DEEP), 0.8f);
    return grain(mix(hx(0x5a9ad4), hx(F_DEEP), qz(d / 32, 5)), 0.05f);
}
static V fRill(int x, int y) {                       // a frozen brook: bubbles, cracks and a few fish caught in it
    float sy = y < 16 ? y + 0.5f : 31.5f - y, bank = 3.5f + 3.5f * vn(x / 9.14f, y < 16 ? 0.5f : 2.5f, 14, 4, 191);
    if (sy < bank) return fSnow(y < 16 ? 1.0f - sy / bank * 0.3f : 0.55f + sy / bank * 0.4f);
    if (sy < bank + 1.4f) return hx(0xdcf2ff);
    float dep = cl((sy - bank) / 9);
    V o = mix(hx(0x7cbce6), hx(0x2c64a6), qz(dep, 5));
    for (int i = 0; i < 3; i++) {                                       // the fish
        float fx = (i * 43 + 22 - x - 0.5f) * (i & 1 ? -1 : 1), fy = y + 0.5f - 15.5f - (i - 1) * 1.5f;
        if (fx * fx / 42 + fy * fy / 7.5f < 1) return mul(i == 1 ? hx(0xe89050) : hx(0x9fb4cc), fy < -0.5f ? 1.12f : 0.85f);
        if (fx < -5 && fx > -10 && fabsf(fy) < (-fx - 5) * 0.65f + 0.6f) return mul(i == 1 ? hx(0xc86c38) : hx(0x7c92b0), 1);
    }
    float cr = fabsf(vn(x / 10.67f, y / 8.0f, 12, 4, 192) - 0.5f);
    if (cr < 0.03f) return mix(o, hx(0xffffff), 0.75f);
    if (hf(x >> 1, y >> 1, 193) > 0.965f) return mix(o, hx(0xffffff), 0.6f);
    if (fr((x + y * 0.8f) / 42.67f) < 0.08f) o = mix(o, hx(0xffffff), 0.28f);
    return o;
}
static V fPlate(int k, int x, int y) {
    float dx = x - 31.5f, dy = y - 31.5f, d = dst(dx, dy), a = ang(dy, dx), ux = dx / (d + 0.1f), uy = dy / (d + 0.1f);
    if (d > 31) { GA = PZ_CLEAR; return hx(F_SNOW); }
    if (k == 1) {                                                       // the rune stone
        if (d > 28.5f) return fSnow(0.7f - 0.5f * uy);
        if (d > 17) {
            float f = fr(a / (2 * PI) * 8 + 1); int i = (int)(fr(a / (2 * PI) + 1) * 8);
            if (rune(i, (f - 0.5f) * 2 * PI * d / 8 / 4.0f, (23 - d) / 3.1f) < 0.27f) return glowing(hx(F_RUNE));
            return grain(mul(hx(0x66769a), roundK(d - 22.7f, 6, ux, uy)), 0.09f);
        }
        if (d > 15.5f) return hx(0x3c4a6a);
        float e = flake(dx, dy, 14.5f);
        if (e > -0.1f) return glowing(hx(0xe4fbff));
        return grain(mul(hx(0x56688e), 1), 0.09f);
    }
    if (d > 23) {
        if (d > 29.8f || d < 24.2f) return fSnow(0.4f);
        float z = fabsf(fr(a / (2 * PI) * 16 + 1) - 0.5f) * 10.4f - (d - 24.2f);                    // red teeth on white and blue
        return hx(z > 0.9f ? 0xc8484c : z > -0.6f ? 0xf6f8fc : 0x3a6cb0);
    }
    V o = grain(mix(hx(0x74b4e2), hx(0x3a78b8), qz(d / 23, 5)), 0.04f);
    if (fr((x + y * 0.8f) / 30) < 0.12f) o = mix(o, hx(0xffffff), 0.25f);
    if (k == 0) {
        if (flake(dx, dy, 21) > -0.25f) return glowing(hx(0xf4fcff));
        if (flake(dx - 1, dy - 1, 21) > -0.25f) return mul(o, 0.72f);
    } else if (k == 2) {                                                // a bear's paw
        bool paw = dx * dx / 90 + (dy - 6) * (dy - 6) / 52 < 1;
        for (int i = 0; i < 5; i++) { float ta = -PI / 2 + (i - 2) * 0.52f, tx = cs(ta) * 13.5f, ty = 5 + sn(ta) * 14.5f; if (dst(dx - tx, (dy - ty) * 0.85f) < 3.1f) paw = true; }
        if (paw) return fSnow(dy < 0 ? 1.1f : 0.75f);
    } else {                                                            // a snowy pine
        if (fabsf(dx) < 1.8f && dy > 13 && dy < 19) return hx(0x6a4a34);
        for (int i = 2; i >= 0; i--) {
            float top = -18.0f + i * 9, yy = dy - top;
            if (yy > 0 && yy < 13 - (i < 2) * 1.0f && fabsf(dx) < yy * (0.62f + i * 0.14f)) return yy < 4.5f + 2 * hf(x, i, 201) ? fSnow(1) : mul(hx(0x2f7462), dx < 0 ? 1.15f : 0.85f);
        }
    }
    return o;
}
static V fMedal(int x, int y) {                      // a great snowflake in clear ice, ringed with runes
    float dx = x - 127.5f, dy = y - 127.5f, d = dst(dx, dy), a = ang(dy, dx), ux = dx / (d + 0.1f), uy = dy / (d + 0.1f);
    if (d > 126) return paving(x, y);
    if (d > 122.5f - 2 * vn(a * 12 + 64, 0.5f, 256, 4, 211)) return fSnow(0.65f - 0.5f * uy);
    if (d > 100) {
        float f = fr(a / (2 * PI) * 32 + 1); int i = (int)(fr(a / (2 * PI) + 1) * 32);
        float w = 2 * PI * d / 32, u = (f - 0.5f) * w;
        if (rune(i * 5 + 1, u / 4.8f, (111 - d) / 4.6f) < 0.25f) return glowing(hx(F_RUNE));
        Cell c = cRing(dx, dy, d, a, 100, 123, 32, 0, 212);
        return stone(c, hx(i & 1 ? 0x70819f : 0x64749a), hx(0xd6e4f4), 0.9f, 0.05f, 0.2f);
    }
    if (d > 97) return mul(hx(0xe8f2fc), roundK(d - 98.5f, 1.6f, ux, uy));
    if (d > 85) return fKnit((int)(fr(a / (2 * PI) + 1) * 576), (int)(96.9f - d));
    if (d > 83) return mul(hx(0xe8f2fc), 1.0f);
    float e = flake(dx, dy, 80);
    if (e > 0) return e < 0.9f ? hx(0xbfe2f8) : glowing(hx(0xf6fdff));
    V o = mix(hx(0x64aadc), hx(0x1f569a), qz(cl(d / 80 + 0.25f * (vn(x / 16.0f, y / 16.0f, 16, 16, 213) - 0.5f)), 8));
    if (flake(dx - 2, dy - 2, 80) > 0) return mul(o, 0.70f);            // its shadow, down in the ice
    float cr = fabsf(vn(x / 18.0f, y / 18.0f, 32, 32, 214) - 0.5f);
    if (cr < 0.014f) return mix(o, hx(0xffffff), 0.55f);
    if (cr < 0.03f) return mix(o, hx(0xffffff), 0.18f);
    int bx = x / 9, by = y / 9; float br = 0.8f + 1.8f * hf(bx, by, 215), bd = dst(x - bx * 9 - 4.5f, y - by * 9 - 4.5f);     // bubbles
    if (hf(bx, by, 216) > 0.80f && bd < br) return mix(o, hx(0xffffff), bd < br - 1 ? 0.2f : 0.6f);
    float s = fr((x + y * 0.8f) / 120);
    if (s < 0.05f || (s > 0.08f && s < 0.10f)) o = mix(o, hx(0xffffff), 0.20f);
    return o;
}

// ===================================================================
//  Fungal: log slices sunk in moss, carved stepping stones, glowing threads, mushroom caps
// ===================================================================
#define U_WOOD  0xc89e6a
#define U_BARK  0x5a4030
#define U_SOIL  0x2a2430
#define U_GLOW  0x7cffd8
#define U_STONE 0x74688c
static V uMoss(int x, int y, int px, int py) {
    float n = vn(x / 5.33f, y / 5.33f, px, py, 221), h = hf(x, y, 222);
    V o = mul(n > 0.55f ? GRASS3 : n > 0.35f ? GRASS : GRASS2, 0.72f + 0.12f * qz(h, 3) + 0.14f * n);
    if (h > 0.992f) return glowing(hx(U_GLOW));
    return o;
}
static V uSlice(float dx, float dy, float d, float R, int id) {         // a slice of a log: bark, rings, a split
    float a = ang(dy, dx), wob = d + 0.7f * sn(a * 3 + id) + 0.5f * sn(a * 5 + id * 2), k = 0.92f + 0.16f * hf(id, 1, 223), l = -(dx * 0.55f + dy * 0.83f) / (d + 0.1f);
    if (d > R - 1.7f) return mul(hx(U_BARK), 1 + 0.35f * l);
    V b = mix(hx(hf(id, 2, 224) > 0.6f ? 0xb4885c : hf(id, 2, 224) > 0.3f ? 0xd8b484 : U_WOOD), hx(0x9a7048), 0.5f * d / R);
    float r = fr(wob / 3.1f);
    if (d > R - 2.8f) k *= 1 - 0.18f * l;
    if (r < 0.34f) k *= 0.80f;
    float sp = fr((a - id * 1.7f) / (2 * PI) + 2);
    if (R > 6 && fminf(sp, 1 - sp) * 2 * PI * d < 0.9f && d < R * 0.8f) k *= 0.55f;
    return grain(mul(b, k), 0.06f);
}
static V uCap(float dx, float dy, float d, float R, int kind) {         // a mushroom's cap from above: gills at the rim, pale spots
    static const int CAP[5][3] = { { 0xd23c40, 0xf47866, 0xfff4e4 }, { 0x2ca2b6, 0x78dce0, 0xe8fffa }, { 0xe88a34, 0xfcc06c, 0xfff2d0 }, { 0x7c5cd8, 0xac90f8, 0xf0e6ff }, { 0xc84498, 0xf07cc4, 0xffeaf8 } };
    const int* c = CAP[wrap(kind, 5)];
    float t = d / R, l = -(dx * 0.55f + dy * 0.83f) / R;
    if (t > 0.93f) return mul(hx(c[0]), 0.55f);
    float n = R > 20 ? 2.4f : R > 9 ? 1.9f : 1.35f, gx = dx / R * n + kind * 3.3f, gy = dy / R * n + kind * 1.7f, ix = floorf(gx), iy = floorf(gy);
    float sx = gx - ix - 0.5f - (hf((int)ix, (int)iy, 225) - 0.5f) * 0.5f, sy = gy - iy - 0.5f - (hf((int)ix, (int)iy, 226) - 0.5f) * 0.5f, sr = 0.20f + 0.17f * hf((int)ix, (int)iy, 227);
    if (t < 0.84f && sx * sx + sy * sy < sr * sr) return R > 6 ? glowing(mul(hx(c[2]), sx + sy < 0 ? 1 : 0.92f)) : hx(c[2]);
    return mul(mix(hx(c[0]), hx(c[1]), qz(cl(0.35f + l * 0.75f), 4)), 1.0f - 0.22f * t * t);
}
static float uSpiral(float dx, float dy, float R, float turns) {        // distance to a spiral that ends R away from its middle
    float d = dst(dx, dy), a = ang(dy, dx) / (2 * PI) + 0.5f, step = R / turns, k = floorf(d / step - a + 0.5f);
    float r = (k + a) * step;
    return r > R || k < 0 ? 9 : fabsf(d - r);
}
#define DISCS 96
static struct { float x, y, r; } disc[DISCS];
static int nDisc;
static unsigned char discAt[128][128];               // whose pixel it is: a disc's number + 1, 255 = the shadow beside one, 0 = moss
static float torus(float d, float n) { d = fabsf(d); return d > n * 0.5f ? n - d : d; }
static void layLogs(void) {                          // fill 128 x 128 (repeating) with rounds, the big ones first
    nDisc = 0;
    for (int pass = 0; pass < 5; pass++) {
        static const float R[5] = { 17, 12.5f, 9, 6, 3.8f };
        for (int t = 0; t < 260 && nDisc < DISCS; t++) {
            float x = hf(t, pass, 231) * 128, y = hf(t, pass, 232) * 128, r = R[pass] * (0.88f + 0.2f * hf(t, pass, 233));
            bool ok = true;
            for (int i = 0; i < nDisc && ok; i++) { float ex = torus(x - disc[i].x, 128), ey = torus(y - disc[i].y, 128), s = r + disc[i].r + 1.2f; ok = ex * ex + ey * ey > s * s; }
            if (ok) { disc[nDisc].x = x; disc[nDisc].y = y; disc[nDisc++].r = r; }
            if (pass < 2 && t > 40) break;
        }
    }
    memset(discAt, 0, sizeof discAt);
    for (int i = 0; i < nDisc; i++) {
        const float r = disc[i].r;
        for (int y = (int)(disc[i].y - r - 2); y <= disc[i].y + r + 2; y++) for (int x = (int)(disc[i].x - r - 2); x <= disc[i].x + r + 2; x++) {
            float ex = x + 0.5f - disc[i].x, ey = y + 0.5f - disc[i].y, d2 = ex * ex + ey * ey;
            unsigned char* at = &discAt[y & 127][x & 127];
            if (d2 < r * r) *at = (unsigned char)(i + 1);
            else if (!*at && ex + ey > 0 && d2 < (r + 1.6f) * (r + 1.6f)) *at = 255;
        }
    }
}
static V uField(int x, int y) {
    x &= 127; y &= 127;
    int i = discAt[y][x];
    if (i && i != 255) {
        i--;
        float ex = x + 0.5f - disc[i].x, ey = y + 0.5f - disc[i].y, r = disc[i].r;
        ex -= floorf(ex / 128 + 0.5f) * 128; ey -= floorf(ey / 128 + 0.5f) * 128;
        float d = dst(ex, ey);
        return r < 5 && hf(i, 1, 234) > 0.72f ? uCap(ex, ey, d, r, i) : uSlice(ex, ey, d, r, i);
    }
    V o = uMoss(x, y, 24, 24);
    return mul(o, GA == PZ_GLOW ? 1 : i ? 0.72f : 1);
}
static V uStone(Cell c, float jw) {
    float t = hf(c.id, 1, 241);
    V o = stoneK(c, hx(t < 0.3f ? 0x665a80 : t < 0.6f ? 0x82769a : U_STONE), jw, 0.05f, 0.2f);
    if (vn(PX / 6.4f, PY / 6.4f, 20, 20, 242) > 0.74f) o = mix(o, GRASS2, 0.6f);                   // moss on top
    return o;
}
static V uLane(int x, int y) {                       // big stepping stones, one a slab, each with a glowing spiral cut into it
    float sx = x < 32 ? x + 0.5f : 63.5f - x, ed = 4 + 3.5f * vn(y / 8.0f, x < 32 ? 0.5f : 2.5f, 16, 4, 251);
    int i = y >> 5; float cy = i * 32 + 16, cx = 32 + (hf(i, 1, 252) - 0.5f) * 6, dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = dst(dx * 0.62f, dy), a = ang(dy, dx * 0.62f);
    float R = 14.6f + 1.0f * sn(a * 4 + i * 2) + 0.7f * sn(a * 7 + i);
    if (d < R) {
        Cell c = { 500 + i, R - d, dx / (dst(dx, dy) + 0.1f), dy / (dst(dx, dy) + 0.1f) };
        float s = uSpiral((i & 1 ? -dx : dx) * 0.8f, dy, 10.5f, 2.6f);
        if (s < 0.62f) return glowing(hx(U_GLOW));
        V o = uStone(c, 0);
        return s < 1.7f ? mul(o, 0.72f) : o;
    }
    if (sx < ed) return paving(x, y);
    // little caps along the sides
    int k = (y + 8) >> 4; float qx = (hf(k, x < 32, 253) * 3 + 9) - sx, qy = y + 0.5f - k * 16 + (hf(k, x < 32, 254) - 0.5f) * 5, q = dst(qx, qy), qr = 2.6f + 1.6f * hf(k & 7, x < 32, 255);
    if (q < qr) return uCap(qx, qy, q, qr, (k & 7) + (x < 32) * 2);
    return mul(uMoss(x, y, 12, 24), GA == PZ_GLOW ? 1 : d < R + 1.5f ? 0.68f : 0.95f);
}
static V uPath(int x, int y) {                       // a winding line of log slices
    float sx = x < 32 ? x + 0.5f : 63.5f - x, out = 4 + 7 * vn(y / 10.67f, x < 32 ? 0.5f : 2.5f, 12, 4, 261) + 1.5f * hf(x < 32, y / 3, 262);
    int k0 = (int)floorf(y / 21.33f);
    for (int k = k0 - 1; k <= k0 + 1; k++) for (int j = 0; j < 3; j++) {
        int w = wrap(k, 6); float R = j == 0 ? 12.2f : j == 1 ? 7.6f : 5.4f;
        float cx = 32 + (j == 0 ? 7 : j == 1 ? -13 : 20) * (w & 1 ? -1.0f : 1.0f) + (hf(w, j, 263) - 0.5f) * 3, cy = (k + 0.5f) * 21.33f + (j == 0 ? 0 : j == 1 ? 1.5f : -11);
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = dst(dx, dy);
        if (d < R) return uSlice(dx, dy, d, R, w * 3 + j + 40);
    }
    if (sx < out) { GA = PZ_CLEAR; return GRASS; }
    return uMoss(x, y, 12, 24);
}
static V uEdge(int x, int y) {                       // moss creeping out, a root running along it, caps of every color
    for (int k = (x >> 4) - 1; k <= (x >> 4) + 1; k++) {
        int w = wrap(k, 8); float R = 3 + 4.4f * hf(w, 1, 271), cx = k * 16 + 8 + (hf(w, 2, 272) - 0.5f) * 8, cy = 8 + 4 * hf(w, 3, 273), dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = dst(dx, dy);
        if (d < R) return uCap(dx, dy, d, R, w);
        if (d < R + 1.2f && y > cy) return mul(GRASS2, 0.55f);
    }
    float out = 1 + 7.5f * vn(x / 8.0f, 0.5f, 16, 4, 274) + 2 * hf(x >> 1, 1, 275);
    if (y < out) { GA = PZ_CLEAR; return GRASS; }
    float ry = 21.5f + 3 * sn(x * 2 * PI / 64) + 1.2f * sn(x * 2 * PI / 25.6f), e = (y - ry) / (3.4f + 1.2f * sn(x * 2 * PI / 42.67f));
    if (fabsf(e) < 1) return grain(mul(hx(0x7a5a40), 1.02f - 0.38f * e - (fr(x / 7.1f + e) < 0.16f ? 0.2f : 0)), 0.1f);
    float e2 = (y - 21.5f + 3 * sn(x * 2 * PI / 64)) / 1.7f;
    if (fabsf(e2) < 1) return mul(hx(0x634632), 1 - 0.3f * e2);
    return mul(uMoss(x, y, 24, 6), GA == PZ_GLOW ? 1 : e > 0 && e < 1.6f ? 0.72f : 1);
}
static V uCorner(int x, int y) {
    float dx = 63.5f - x, dy = 63.5f - y, d = dst(dx, dy), a = ang(dy, dx);
    static const float CP[5][4] = { { 24, 24, 13, 0 }, { 44, 14, 7.5f, 3 }, { 13, 45, 8, 1 }, { 38, 37, 5.5f, 2 }, { 10, 20, 5, 4 } };
    for (int i = 0; i < 5; i++) {
        float ex = CP[i][0] - dx, ey = CP[i][1] - dy, r = dst(ex, ey);
        if (r < CP[i][2]) return uCap(ex, ey, r, CP[i][2], (int)CP[i][3]);
        if (r < CP[i][2] + 1.6f && ex + ey > 0) return mul(GRASS2, 0.5f);
    }
    float out = 60 - 7 * vn(a * 7, 0.5f, 64, 4, 281) - 2 * hf((int)(a * 32), 1, 282);
    if (d > out) { GA = PZ_CLEAR; return GRASS; }
    float e = (d - 42 - 2.5f * sn(a * 8)) / 4.0f;
    if (fabsf(e) < 1) return grain(mul(hx(0x7a5a40), 1.02f + 0.38f * e - (fr(a * 6 + e) < 0.16f ? 0.2f : 0)), 0.1f);
    return mul(uMoss(x, y, 12, 12), GA == PZ_GLOW ? 1 : e < 0 && e > -1.5f ? 0.72f : 1);
}
static float uThread(float x, float y, int px, int py, int s) {         // glowing threads: 0 on one
    return fminf(fabsf(vn(x / 10.67f, y / 8.0f, px, py, s) - 0.5f), fabsf(vn(x / 16.0f + 3, y / 10.67f, px * 2 / 3, py, s + 1) - 0.5f));
}
static V uRill(int x, int y) {                       // open soil where the threads show, a root on either side
    float sy = y < 16 ? y + 0.5f : 31.5f - y, bank = 5 + 1.6f * sn(x * 2 * PI / 64 + (y >= 16) * 2) + 0.8f * sn(x * 2 * PI / 25.6f);
    if (sy < bank - 3) return mul(uMoss(x, y, 24, 6), 1);
    if (sy < bank) return grain(mul(hx(0x7a5a40), (y < 16 ? 1.25f - (sy - bank + 3) * 0.18f : 0.7f + (sy - bank + 3) * 0.12f)), 0.1f);
    int k = (x + 10) / 21; float R = 2.4f + 1.4f * hf(k % 6, 1, 291), dx = x - k * 21.33f, dy = y - 15.5f - (hf(k % 6, 2, 292) - 0.5f) * 8, d = dst(dx, dy);
    if (d < R) return uCap(dx, dy, d, R, k % 6 + 1);
    float t = uThread((float)x, (float)y, 12, 4, 293);
    if (t < 0.045f) return glowing(hx(t < 0.022f ? 0xb8ffec : 0x3cc8a4));
    V o = mul(hx(U_SOIL), 0.95f + 0.25f * hf(x, y, 294));
    return t < 0.10f ? mix(o, hx(0x2c8c78), 0.45f) : sy < bank + 1.3f ? mul(o, 0.7f) : o;
}
static V uPlate(int k, int x, int y) {
    float dx = x - 31.5f, dy = y - 31.5f, d = dst(dx, dy), a = ang(dy, dx);
    if (k == 3) {                                                       // a curled snail of stone
        float R = 28.5f + 1.2f * sn(a * 5) + 0.8f * sn(a * 8);
        if (d > R) { if (d > R + 1.8f || dx + dy < 0) GA = PZ_CLEAR; return mul(GRASS2, 0.5f); }
        Cell c = { 77, R - d, dx / (d + 0.1f), dy / (d + 0.1f) };
        float s = uSpiral(dx, dy, 25, 3.2f);
        if (s < 1.15f) return glowing(hx(s < 0.6f ? 0xc4fff0 : 0x54e0bc));
        V o = uStone(c, 0);
        return s < 2.6f ? mul(o, 0.68f) : o;
    }
    float R = 29 + 0.5f * sn(a * 3 + k) + 0.3f * sn(a * 5);                             // one great cap
    if (d < R) return uCap(dx, dy, d, R, k == 0 ? 0 : k == 1 ? 3 : 1);
    if (d > R + 2.4f || dx + dy < 0) GA = PZ_CLEAR;
    return mul(GRASS2, 0.5f);
}
static V uMedal(int x, int y) {                      // the stump of the oldest tree, its roots running out through a fairy ring
    float dx = x - 127.5f, dy = y - 127.5f, d = dst(dx, dy), a = ang(dy, dx);
    float wob = 2.4f * sn(a * 3 + 1) + 1.8f * sn(a * 5 + 2) + 1.1f * sn(a * 9), R = 66 + wob * 1.3f;
    if (d < R + 7) {
        float l = -(dx * 0.55f + dy * 0.83f) / (d + 0.1f);
        if (d > R) { float f = fr(a * 11 / PI + 0.15f * sn(d)); return grain(mul(hx(0x6a4a34), (f < 0.2f ? 0.62f : 1.0f) * (1 + 0.35f * l) * (d > R + 5.8f ? 0.75f : 1)), 0.12f); }
        if (d > R - 2) return mul(hx(0x3e2c22), 1);
        if (d < 25) {                                                   // a spiral glows in its heart
            float s = uSpiral(dx, dy, 22, 3.1f);
            if (s < 1.2f) return glowing(hx(s < 0.65f ? 0xd0fff4 : 0x58e4c0));
            V o = mul(hx(0x8e623e), 0.95f + 0.1f * hf(x >> 1, y >> 1, 301));
            return d > 23.6f ? mul(o, 0.6f) : s < 2.6f ? mix(o, hx(0x3c9c84), 0.4f) : o;
        }
        float t = d - wob * d / 66 * 1.2f, r = fr(t / 4.3f), w = hf((int)(t / 4.3f), 3, 302), sp = fr(a / (2 * PI) * 5 + 0.13f * sn(d * 0.2f) + 0.3f), fan = fminf(sp, 1 - sp) * 2 * PI * d / 5;
        V b = mix(hx(0xe0bc8a), hx(0xb0804e), qz(cl((d - 25) / 45), 5));
        if (fan < 1.2f * cl((d - 30) / 14) && hf((int)(a * 0.8f + 9), 1, 303) > 0.2f) return mul(b, 0.5f);
        return grain(mul(b, r < 0.24f + 0.2f * w ? 0.80f : 1.0f + 0.04f * w), 0.06f);
    }
    static float C[9][4];                                               // where they stand
    if (C[0][0] == 0) for (int i = 0; i < 9; i++) { float ca = (i + 0.5f) * 2 * PI / 9; C[i][0] = cs(ca) * 104; C[i][1] = sn(ca) * 104; C[i][2] = cs(ca + 0.17f) * 89; C[i][3] = sn(ca + 0.17f) * 89; }
    {                                                                   // the ring of caps, big and small
        int i = (int)(a / (2 * PI) * 9 + 9) % 9;
        float big = i % 3 == 0 ? 14.5f : i % 3 == 1 ? 10.5f : 8.2f, cx = C[i][0], cy = C[i][1], e = dst(dx - cx, dy - cy);
        if (e < big) return uCap(dx - cx, dy - cy, e, big, i);
        if (e < big + 2.2f && dx - cx + dy - cy > 0) return mul(GRASS2, 0.5f);
        float sx = C[i][2], sy = C[i][3]; e = dst(dx - sx, dy - sy);
        if (e < 4.6f) return uCap(dx - sx, dy - sy, e, 4.6f, i + 2);
    }
    {                                                                   // nine roots, tapering
        float bend = 0.10f * sn(d * 0.09f), f = fr((a + bend) / (2 * PI) * 9 + 9.5f) - 0.5f, off = f * 2 * PI * d / 9, w = 7.6f * (1 - (d - 70) / 58) + 0.4f;
        if (d < 124 && fabsf(off) < w) { float t = off / w, l = t * (dx * 0.83f - dy * 0.55f) / d; return grain(mul(hx(0x785840), 1 + 0.35f * l - 0.16f * t * t - (fr(d / 9 + f * 3) < 0.13f ? 0.16f : 0)), 0.1f); }
        if (d < 124 && fabsf(off) < w + 1.6f) return mul(GRASS2, 0.55f);
    }
    if (d > 126 || (d > 121 && vn(a * 14 + 64, 0.5f, 256, 4, 304) > 0.5f)) return paving(x, y);
    float t = uThread((float)x, (float)y, 24, 32, 305);
    if (t < 0.032f) return glowing(hx(t < 0.016f ? 0xb8ffec : 0x34b896));
    return mul(uMoss(x, y, 48, 48), GA == PZ_GLOW ? 1 : d < R + 10 ? 0.7f : 1);
}

// ===================================================================
//  Celestial: polished marble with gold inlay, the night sky let into it
// ===================================================================
#define S_MARBLE 0xe6e2f4
#define S_LILAC  0xc6bce6
#define S_NAVY   0x26266c
#define S_DEEP   0x181848
#define S_GOLD   0xf2c662
#define S_STAR   0xfff6d4
static V sGold(float k) { return grain(mul(hx(S_GOLD), k), 0.05f); }
static V sMarble(Cell c, V base, float jw, int px, int py) {
    V o = stoneK(c, base, jw, 0.02f, 0.07f);
    int s = 311 + c.id % 5;                                             // the veins break at every slab
    float w = vn(PX / 10.67f, PY / 10.67f, px, py, s), v = fabsf(fr((PX + PY * 0.6f) / 37 + w * 0.8f + hf(c.id, 2, 312)) - 0.5f), v2 = fabsf(fr((PX * 0.5f - PY) / 53 + w * 0.6f + hf(c.id, 3, 313)) - 0.5f);
    if (v < 0.03f) o = mul(o, 0.90f); else if (v < 0.09f) o = mul(o, 0.96f);
    if (v2 < 0.013f && hf(c.id, 4, 314) > 0.4f) o = mix(o, hx(S_GOLD), 0.55f);
    return o;
}
static V sSky(int x, int y, int px, int py, float many) {               // the night sky, stars and all
    float n = vn(x / 16.0f, y / 16.0f, px, py, 321) * 0.65f + vn(x / 8.0f, y / 8.0f, px * 2, py * 2, 322) * 0.35f;
    int cx = x >> 3, cy = y >> 3, sx = x - cx * 8 - 2 - (int)(hf(cx, cy, 323) * 4), sy = y - cy * 8 - 2 - (int)(hf(cx, cy, 324) * 4);
    float h = hf(cx, cy, 325);
    if (h < many) {
        int r = h < many * 0.22f ? 2 : h < many * 0.5f ? 1 : 0;
        if ((sx == 0 && abs(sy) <= r) || (sy == 0 && abs(sx) <= r)) return glowing(sx == 0 && sy == 0 ? hx(S_STAR) : hx(h < many * 0.35f ? 0xf6d890 : 0xa8c8ff));
    }
    return mix(hx(S_DEEP), hx(0x3c3890), qz(cl(n * 1.5f - 0.35f), 5));
}
static float star4(float dx, float dy, float R) {                       // a four-pointed star: < 0 inside
    float ax = fabsf(dx) / R, ay = fabsf(dy) / R;
    return sqrtf(ax) + sqrtf(ay) - 1;
}
static V sField(int x, int y) {
    int i = x >> 5, j = y >> 5; float fx = (x & 31) + 0.5f, fy = (y & 31) + 0.5f;
    float gx = fminf(fx, 32 - fx), gy = fminf(fy, 32 - fy);
    if (gx + gy < 8.2f) {                                               // where four slabs meet
        float ox = fx < 16 ? fx : fx - 32, oy = fy < 16 ? fy : fy - 32;
        if (gx + gy > 6.4f) return sGold(oy + ox < 0 ? 1.08f : 0.84f);
        if (star4(ox, oy, 6.0f) < 0) return glowing(hx(S_STAR));
        return hx(S_NAVY);
    }
    if (gx < 0.9f || gy < 0.9f) return sGold(gx < 0.9f ? (fx < 16 ? 0.9f : 0.74f) : (fy < 16 ? 0.9f : 0.74f));
    return sMarble(cBox(j * 4 + i + 40, fx - 0.9f, fy - 0.9f, 31.1f - fx, 31.1f - fy), hx((i + j) & 1 ? S_LILAC : S_MARBLE), 0, 12, 12);
}
static V sLane(int x, int y) {                       // a strip of night sky, a comet and the constellations on it
    float sx = x < 32 ? x + 0.5f : 63.5f - x;
    if (sx < 1.5f) return sGold(x < 32 ? 1.1f : 0.75f);
    if (sx < 7) return sMarble(cBox((y >> 5) + 60 + (x >= 32) * 5, sx - 1.5f, (y & 31) + 0.5f, 7 - sx, 31.5f - (y & 31)), hx(S_MARBLE), 0.5f, 12, 12);
    if (sx < 9) return sGold(x < 32 ? 0.8f : 1.12f);
    static const signed char ST[9][2] = { { 20, 8 }, { 34, 18 }, { 28, 33 }, { 45, 42 }, { 39, 58 }, { 22, 69 }, { 30, 86 }, { 46, 97 }, { 36, 114 } };
    for (int i = 0; i < 9; i++) {
        float dx = x - ST[i][0], dy = y - ST[i][1];
        dy -= floorf(dy / 128 + 0.5f) * 128;
        if (star4(dx, dy, i % 3 == 1 ? 7.5f : 5.0f) < 0) return glowing(hx(i % 3 == 1 ? 0xffe08a : S_STAR));
    }
    for (int i = 0; i < 9; i++) {
        int j = (i + 1) % 9; float by = ST[j][1] + (j == 0) * 128, e = fminf(dSeg(x, y, ST[i][0], ST[i][1], ST[j][0], by), dSeg(x, y + 128, ST[i][0], ST[i][1], ST[j][0], by));
        if (e < 0.6f) return hx(0x8890e0);
    }
    return sSky(x, y, 4, 8, 0.30f);
}
static V sPath(int x, int y) {
    float sx = x < 32 ? x + 0.5f : 63.5f - x, sc = 6.5f - sqrtf(fmaxf(0, 42.25f - ((y & 15) - 7.5f) * ((y & 15) - 7.5f) * 0.7f));      // a scalloped rim
    if (sx < sc) { GA = PZ_CLEAR; return hx(S_MARBLE); }
    if (sx < sc + 1.6f) return sGold(x < 32 ? 1.1f : 0.8f);
    if (sx < 9) return hx(S_NAVY);
    if (sx < 10.3f) return sGold(x < 32 ? 0.84f : 1.08f);
    int j = y >> 5; float fy = (y & 31) + 0.5f;
    float dx = x - 31.5f, dy = fy - 16;
    if (fabsf(dx) + fabsf(dy) < 8.5f) { if (fabsf(dx) + fabsf(dy) > 7) return sGold(dx + dy < 0 ? 1.1f : 0.82f); return star4(dx, dy, 6.4f) < 0 ? glowing(hx(S_STAR)) : hx(S_NAVY); }
    return sMarble(cBox(j * 2 + (x > 31) + 80, x < 32 ? sx - 10.3f : x - 31.5f, fy, x < 32 ? 32 - sx + 0.5f : sx - 10.3f, 32 - fy), hx((j + (x > 31)) & 1 ? S_LILAC : S_MARBLE), 0.6f, 12, 12);
}
static V sKey(int u, int v) {                        // the gold key pattern: 16 long, 9 high
    static const char* const K[9] = { "################", "...............#", "#########.######", "#.......#.#.....", "#.#####.#.#.####", "#.#...#.#.#.#..#", "#.#.###.#.#.#.##", "#.#.....#.#.#...", "#.#######.#.####" };
    return K[v < 0 ? 0 : v > 8 ? 8 : v][u & 15] == '#' ? sGold(1.0f) : hx(S_NAVY);
}
static V sEdge(int x, int y) {
    float f = (x & 15) - 7.5f, sc = 8.5f - sqrtf(fmaxf(0, 72 - f * f)) ;
    if (y < sc) { GA = PZ_CLEAR; return hx(S_MARBLE); }
    if (y < sc + 1.7f) return sGold(1.1f);
    if (y < 11) { if (star4(f, y - 6.0f, 3.6f) < 0) return glowing(hx(S_STAR)); return hx(S_NAVY); }
    if (y < 12) return sGold(0.8f);
    if (y < 17) return sMarble(cBox((x >> 5) + 90, (x & 31) + 0.5f, y - 11.5f, 31.5f - (x & 31), 17 - y - 0.5f), hx(S_MARBLE), 0.5f, 12, 4);
    if (y < 18) return sGold(1.1f);
    if (y < 29) return y == 18 || y == 28 ? hx(S_NAVY) : sKey(x, y - 19);
    return y == 29 ? sGold(0.8f) : sMarble(cBox(1, 5, 5, 5, 5), hx(S_LILAC), 0, 12, 4);
}
static V sCorner(int x, int y) {                     // a rising sun in the angle
    float dx = 63.5f - x, dy = 63.5f - y, d = dst(dx, dy), a = ang(dy, dx), f = fr(a / (PI * 0.5f) * 6) - 0.5f, sc = 62 - 3.2f * (1 - sqrtf(fmaxf(0, 1 - 4 * f * f * 0.9f)));
    if (d > sc) { GA = PZ_CLEAR; return hx(S_MARBLE); }
    if (d > sc - 1.7f) return sGold(1.1f);
    if (d > 53) return star4(f * 15, d - 57, 3.6f) < 0 ? glowing(hx(S_STAR)) : hx(S_NAVY);
    if (d > 51.5f) return sGold(0.85f);
    if (d > 46) return sMarble(cRing(-dx, -dy, d, a, 46, 51.5f, 16, 0, 95), hx(S_MARBLE), 0.5f, 12, 12);
    if (d > 44.5f) return sGold(1.1f);
    float r = fr(a / (PI * 0.5f) * 5) - 0.5f, ray = 18 + 24 * powf(1 - 2 * fabsf(r), 0.9f);
    if (d < 15) return d > 13 ? sGold(0.78f) : glowing(mul(hx(0xffd878), d < 10 ? 1.0f : 0.93f));
    if (d < ray) return sGold(r > 0 ? 1.1f : 0.82f);
    return sSky(x, y, 4, 4, 0.35f);
}
static V sRill(int x, int y) {                       // the Milky Way
    float sy = y < 16 ? y + 0.5f : 31.5f - y;
    if (sy < 4) return sMarble(cBox((x >> 5) * 3 + (y > 16) + 100, (x & 31) + 0.5f, sy, 31.5f - (x & 31), 4 - sy), hx(S_LILAC), 0.5f, 12, 4);
    if (sy < 5.5f) return sGold(y < 16 ? 1.1f : 0.82f);
    float mid = 15.5f + 3 * sn(x * 2 * PI / 128), g = 1 - fabsf(y - mid) / 9 + (vn(x / 8.0f, y / 5.33f, 16, 6, 331) - 0.5f) * 0.9f;
    V o = sSky(x, y, 8, 2, 0.35f);
    if (GA == PZ_GLOW) return o;
    if (g > 0.85f && hf(x, y, 332) > 0.86f) return glowing(hx(0xffffff));
    return g > 0.3f ? mix(o, g > 0.75f ? hx(0xd8a0f0) : hx(0x7c68d8), 0.35f + 0.35f * qz(cl(g), 4)) : o;
}
static V sPlanet(float dx, float dy, float d, float R, int kind) {      // a little world, lit from the top left
    static const int P[6][2] = { { 0xf0a860, 0xc86c48 }, { 0x7cd0f4, 0x4484d0 }, { 0xf4a8d8, 0xb468c0 }, { 0xa8ecc0, 0x4ca890 }, { 0xf8dc90, 0xd09c50 }, { 0xd8d4f0, 0x9c94c8 } };
    float l = cl(0.62f - (dx * 0.55f + dy * 0.83f) / R * 0.55f), band = sn((dy + dx * 0.35f) / R * 6 + kind);
    return glowing(mul(mix(hx(P[kind % 6][1]), hx(P[kind % 6][0]), band > 0.1f ? 1 : 0.35f), 0.55f + 0.5f * qz(l, 4) - (d > R - 1 ? 0.12f : 0)));
}
static V sPlate(int k, int x, int y) {
    float dx = x - 31.5f, dy = y - 31.5f, d = dst(dx, dy), a = ang(dy, dx);
    if (d > 31) { GA = PZ_CLEAR; return hx(S_GOLD); }
    if (d > 29) return sGold(roundK(d - 30, 1.2f, dx / d, dy / d));
    if (d > 25) return sMarble(cRing(dx, dy, d, a, 25, 29, 12, 0.5f, 110), hx(S_MARBLE), 0.5f, 12, 12);
    if (d > 23.5f) return sGold(roundK(d - 24.2f, 1.0f, -dx / d, -dy / d));
    if (k == 0) {                                                       // the sun
        float r1 = rayR(a, 8, 10, 21.5f, 1.5f), r2 = rayR(a + PI / 8, 8, 10, 17, 1.5f);
        if (d < 9.5f) return glowing(mul(hx(0xffdc80), dx + dy < -5 ? 1.0f : 0.92f));
        if (d < 11) return sGold(0.72f);
        if (d < r1) return sGold(sn(a * 8) > 0 ? 1.12f : 0.9f);
        if (d < r2) return hx(0xe08848);
    } else if (k == 1) {                                                // the moon
        if (d < 18 && dst(dx - 8, dy + 4) > 14.5f) return glowing(mul(hx(0xf4ecd4), hf(x / 3, y / 3, 341) > 0.8f ? 0.88f : 1.0f));
        if (star4(dx - 8, dy + 3, 7.5f) < 0) return glowing(hx(S_STAR));
    } else if (k == 2) {                                                // a planet with its ring
        float u = dx * 0.90f - dy * 0.44f, v = dx * 0.44f + dy * 0.90f, e = dst(u, v * 3.2f);
        if (e > 15 && e < 20.5f && (d > 11 || v > 0)) return fabsf(e - 17.6f) < 0.6f ? hx(0x8c5c9c) : sGold(v > 0 ? 1.1f : 0.85f);
        if (d < 11) return sPlanet(dx, dy, d, 11, 2);
    } else {                                                            // a shooting star
        if (star4(dx + 7, dy - 6, 12) < 0) return glowing(hx(S_STAR));
        float t = (dx + 7 - (dy - 6)) * 0.7071f, u = fabsf((dx + 7) + (dy - 6)) * 0.7071f;
        if (t > 0 && t < 27 && u < 4.6f * (1 - t / 27)) return glowing(mix(hx(0xffe49a), hx(0x7884f0), qz(t / 27, 5)));
    }
    return sSky(x, y, 16, 16, 0.34f);
}
static V sMedal(int x, int y) {                      // the great orrery: planets on golden rings round a sun
    float dx = x - 127.5f, dy = y - 127.5f, d = dst(dx, dy), a = ang(dy, dx), ux = dx / (d + 0.1f), uy = dy / (d + 0.1f);
    if (d > 126) return paving(x, y);
    if (d > 122.5f) return sGold(roundK(d - 124.3f, 1.9f, ux, uy));
    if (d > 101) {                                                      // the moon's phases on marble
        float f = fr(a / (2 * PI) + 1) * 16; int i = (int)f; f -= i;
        float u = (f - 0.5f) * 2 * PI * d / 16, v = d - 111.8f, r = dst(u, v);
        if (i & 1) {
            if (star4(u, v, 8) < 0) return sGold(u + v < 0 ? 1.08f : 0.84f);
        } else if (r < 9.6f) {
            if (r > 8.2f) return sGold(0.88f);
            int p = i >> 1; float lim = cs(p * PI / 4) * sqrtf(fmaxf(0, 67 - v * v));    // which side of it the sun is on
            bool lit = p < 4 ? u > -lim : u < lim;
            if (p == 0) lit = true;
            if (p == 4) lit = false;
            return lit ? glowing(mul(hx(0xfdf2d2), hf(x / 3, y / 3, 351) > 0.82f ? 0.90f : 1)) : hx(0x3a3884);
        }
        Cell c = cRing(dx, dy, d, a, 101, 122.5f, 16, 0, 120);
        return c.e < 0.7f ? sGold(0.8f) : sMarble(c, hx(i & 1 ? S_LILAC : S_MARBLE), 0.7f, 24, 24);
    }
    if (d > 97.5f) return sGold(roundK(d - 99.2f, 1.8f, ux, uy));
    if (d > 92) return fr(a / (2 * PI) * 96) < (fr(a / (2 * PI) * 12) < 0.13f ? 1.0f : 0.25f) ? sGold(1.0f) : hx(S_DEEP);        // degrees
    if (d > 91) return sGold(0.85f);
    static const float PL[6][4] = { { 36, 0.6f, 5.5f, 4 }, { 52, 2.5f, 7, 1 }, { 52, 5.4f, 4, 5 }, { 68, 4.0f, 9.5f, 0 }, { 82, 1.2f, 7.5f, 3 }, { 82, 5.15f, 8.5f, 2 } };
    for (int i = 0; i < 6; i++) {
        float ex = dx - cs(PL[i][1]) * PL[i][0], ey = dy - sn(PL[i][1]) * PL[i][0], e = dst(ex, ey), R = PL[i][2];
        if (i == 3) { float el = dst(ex * 0.95f - ey * 0.3f, (ex * 0.3f + ey * 0.95f) * 3.4f); if (el > 13 && el < 17.5f && (e > R || ey > 0)) return sGold(ey > 0 ? 1.1f : 0.86f); }
        if (e < R) return sPlanet(ex, ey, e, R, (int)PL[i][3]);
        if (e < R + 1.6f) return hx(S_DEEP);
    }
    if (fabsf(d - 36) < 0.8f || fabsf(d - 52) < 0.8f || fabsf(d - 68) < 0.8f || fabsf(d - 82) < 0.8f) return sGold(0.95f);
    if (d < 29) {                                                       // the sun
        float r1 = rayR(a, 12, 15, 29, 1.4f), r2 = rayR(a + PI / 12, 12, 15, 23, 1.4f);
        if (d < 13.5f) return glowing(mul(hx(0xffe08a), d < 9 ? 1.02f : 0.93f));
        if (d < 15) return hx(0xc07830);
        if (d < r1) return glowing(sGold(sn(a * 12) > 0 ? 1.08f : 0.86f));
        if (d < r2) return hx(0xe08848);
    }
    V o = sSky(x, y, 16, 16, 0.24f);
    if (GA == PZ_GLOW) return o;
    float arm = fr(a / PI + d / 58 + 0.1f * vn(x / 12.0f, y / 12.0f, 32, 32, 352)), g = 1 - fabsf(arm - 0.5f) * 4.4f;             // two arms of a galaxy
    if (g > 0) o = mix(o, g > 0.55f ? hx(0xb884e8) : hx(0x6c5cd0), 0.55f * qz(cl(g), 4));
    return o;
}

// ===================================================================
//  The sheet
// ===================================================================
typedef struct { V (*field)(int, int), (*lane)(int, int), (*path)(int, int), (*edge)(int, int), (*rill)(int, int), (*corner)(int, int), (*plate)(int, int, int), (*medal)(int, int), (*fill)(int, int); } Painter;       // fill: beside a path in the border
static V hFill(int x, int y) { float h = hf(x, y, 53); return mul(vn(x / 8.0f, y / 8.0f, 8, 4, 59) > 0.5f ? GRASS : GRASS2, 0.72f + 0.30f * qz(h, 3)); }
static V cFill(int x, int y) { (void)x; (void)y; return grain(hx(0x2c2228), 0.10f); }
static V fFill(int x, int y) { return grain(mix(hx(F_SHADE), hx(F_SNOW), qz(vn(x / 8.0f, y / 8.0f, 8, 4, 59), 3)), 0.03f); }
static V uFill(int x, int y) { return mul(uMoss(x, y, 12, 6), 0.95f); }
static V sFill(int x, int y) { (void)x; (void)y; return grain(hx(S_MARBLE), 0.05f); }
static const Painter PAINT[5] = {
    { hField, hLane, hPath, hEdge, hRill, hCorner, hPlate, hMedal, hFill },
    { cField, cLane, cPath, cEdge, cRill, cCorner, cPlate, cMedal, cFill },
    { fField, fLane, fPath, fEdge, fRill, fCorner, fPlate, fMedal, fFill },
    { uField, uLane, uPath, uEdge, uRill, uCorner, uPlate, uMedal, uFill },
    { sField, sLane, sPath, sEdge, sRill, sCorner, sPlate, sMedal, sFill },
};
static uint32_t pack(V c) {
    float v[3] = { c.r, c.g, c.b }; uint32_t o = 0;
    for (int i = 0; i < 3; i++) o = o << 8 | (uint32_t)(v[i] < 0 ? 0 : v[i] > 255 ? 255 : v[i]);
    return o << 8 | (uint32_t)GA;
}
void plaza3dPaint(int world, const uint8_t grass[3], const uint8_t grassLit[3], uint32_t* pix) {
    const Painter* p = &PAINT[world < 0 || world > 4 ? 0 : world];
    GRASS = (V){ grass[0], grass[1], grass[2] };
    GRASS2 = mul(GRASS, 0.82f);
    GRASS3 = (V){ grassLit[0], grassLit[1], grassLit[2] };
    layWaves(); layFlags();
    if (p->field == uField) layLogs();
    memset(pix, 0, sizeof(uint32_t) * PLAZA_W * PLAZA_H);
    SHEET = pix;
    for (int i = 0; i < NUM_PZ; i++) {
        const int k = i == 0 ? PZ_FIELD : i == PZ_FIELD ? PZ_MEDAL : i;                   // the field first (paving)
        const PzRect* r = &PZ[k];
        for (int y = 0; y < r->h; y++) for (int x = 0; x < r->w; x++) {
            V c;
            PX = x; PY = y; GA = PZ_SOLID;
            switch (k) {
            case PZ_MEDAL:  c = p->medal(x, y); break;
            case PZ_FIELD:  c = p->field(x, y); break;
            case PZ_LANE:   c = p->lane(x, y); break;
            case PZ_PATH:   c = p->path(x, y); break;
            case PZ_EDGE:   c = p->edge(x, y); break;
            case PZ_RILL:   c = p->rill(x, y); break;
            case PZ_CORNER: c = p->corner(x, y); break;
            case PZ_GATE:   c = p->path(x, y); if (GA == PZ_CLEAR) { GA = PZ_SOLID; c = p->fill(x, y); } break;    // a path where it crosses the border
            default:        c = p->plate(k - PZ_PLATE0, x, y); break;
            }
            pix[(r->y + y) * PLAZA_W + r->x + x] = pack(c);
        }
    }
}

// The next smaller copy of the sheet (for far away): each 2 x 2 becomes one pixel
void plaza3dHalf(const uint32_t* from, int w, int h, uint32_t* to) {
    for (int y = 0; y < h / 2; y++) for (int x = 0; x < w / 2; x++) {
        const uint32_t q[4] = { from[y * 2 * w + x * 2], from[y * 2 * w + x * 2 + 1], from[(y * 2 + 1) * w + x * 2], from[(y * 2 + 1) * w + x * 2 + 1] };
        unsigned s[3] = { 0, 0, 0 }, n = 0, glow = 0;
        for (int i = 0; i < 4; i++) {
            unsigned a = q[i] & 255;
            if (a == PZ_CLEAR) continue;
            n++; glow += a == PZ_GLOW;
            for (int k = 0; k < 3; k++) s[k] += q[i] >> (24 - 8 * k) & 255;
        }
        if (n < 2) { to[y * (w / 2) + x] = 0; continue; }
        to[y * (w / 2) + x] = (s[0] / n) << 24 | (s[1] / n) << 16 | (s[2] / n) << 8 | (glow * 2 >= n ? PZ_GLOW : PZ_SOLID);
    }
}
