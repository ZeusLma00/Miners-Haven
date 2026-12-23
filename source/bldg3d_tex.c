// The buildings' texture, painted per world (see bldg3d.h). 32 pixels = 1 world unit.
#include "bldg3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

const BTile BLDG_TILE[NUM_BT] = {
    [BT_STONE]   = {   0,   0, 64, 64 }, [BT_PLANK]  = {  64,   0, 64, 64 }, [BT_PLASTER] = { 128,   0, 64, 64 }, [BT_ROOF_S] = { 192,   0, 64, 64 },
    [BT_ROOF_A]  = {   0,  64, 64, 64 }, [BT_ROOF_M] = {  64,  64, 64, 64 }, [BT_MARBLE]  = { 128,  64, 64, 64 }, [BT_INNER]  = { 192,  64, 64, 64 },
    [BT_DOOR]    = {   0, 128, 32, 64 }, [BT_DOOR_A] = {  32, 128, 32, 64 },
    [BT_WIN]     = {  64, 128, 32, 32 }, [BT_WIN_LIT]   = { 96, 128, 32, 32 },
    [BT_WIN_A]   = {  64, 160, 32, 32 }, [BT_WIN_A_LIT] = { 96, 160, 32, 32 },
    [BT_AWNING]  = { 128, 128, 32, 32 }, [BT_CRATE]  = { 128, 160, 32, 32 }, [BT_BANNER]  = { 160, 128, 32, 64 },
    [BT_BEAM]    = { 192, 128, 64, 16 }, [BT_BEAM2]  = { 192, 144, 64, 16 }, [BT_TRIM]    = { 192, 160, 64, 16 }, [BT_FRIEZE] = { 192, 176, 64, 16 },
    [BT_COLUMN]  = {   0, 192, 32, 64 }, [BT_STEM]   = {  32, 192, 32, 64 }, [BT_COVER]   = {  64, 192, 64, 64 },
    [BT_COIN]    = { 128, 192, 32, 32 }, [BT_EMBLEM] = { 160, 192, 32, 32 }, [BT_POTION]  = { 128, 224, 32, 32 }, [BT_STAR]   = { 160, 224, 32, 32 },
    [BT_PLAIN]   = { 192, 192, 16, 16 }, [BT_CUP]    = { 208, 192, 16, 16 }, [BT_CUP_EMPTY] = { 224, 192, 16, 16 }, [BT_GEM]  = { 240, 192, 16, 16 },
    [BT_LEAVES]  = { 192, 208, 32, 32 }, [BT_WHITE]  = { 224, 208, 16, 16 }, [BT_BARREL]  = { 224, 224, 32, 32 },
};

enum { HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL };
const BLook BLDG_LOOK[5] = {
    {   // Haven
        .stone = { 158, 150, 140 }, .stone2 = { 134, 128, 124 }, .mortar = { 98, 90, 82 },
        .plank = { 160, 112, 70 }, .plank2 = { 132, 88, 54 }, .plaster = { 238, 226, 198 }, .plaster2 = { 214, 196, 160 },
        .roofM = { 188, 84, 58 }, .roofS = { 72, 100, 166 }, .roofA = { 128, 74, 166 },
        .beam = { 104, 68, 42 }, .beam2 = { 176, 126, 78 }, .trim = { 236, 194, 86 }, .marble = { 236, 230, 218 }, .marble2 = { 206, 198, 184 },
        .clothA = { 210, 62, 54 }, .clothB = { 246, 236, 216 }, .door = { 58, 116, 96 }, .doorA = { 104, 60, 124 },
        .glow = { 255, 214, 122 }, .glowA = { 224, 160, 255 }, .cover = { 104, 160, 66 }, .leaf = { 92, 158, 66 },
    },
    {   // Crimson
        .stone = { 84, 72, 78 }, .stone2 = { 66, 56, 62 }, .mortar = { 30, 22, 26 },
        .plank = { 96, 88, 98 }, .plank2 = { 70, 62, 72 }, .plaster = { 152, 74, 58 }, .plaster2 = { 120, 54, 46 },
        .roofM = { 92, 84, 94 }, .roofS = { 158, 50, 40 }, .roofA = { 92, 48, 70 },
        .beam = { 58, 48, 54 }, .beam2 = { 126, 78, 54 }, .trim = { 206, 128, 70 }, .marble = { 92, 80, 90 }, .marble2 = { 66, 56, 66 },
        .clothA = { 52, 40, 48 }, .clothB = { 224, 84, 42 }, .door = { 110, 54, 42 }, .doorA = { 96, 40, 52 },
        .glow = { 255, 158, 66 }, .glowA = { 255, 100, 64 }, .cover = { 54, 46, 50 }, .leaf = { 150, 44, 44 },
    },
    {   // Frost
        .stone = { 160, 178, 202 }, .stone2 = { 136, 154, 182 }, .mortar = { 214, 228, 244 },
        .plank = { 150, 112, 82 }, .plank2 = { 116, 84, 62 }, .plaster = { 226, 234, 244 }, .plaster2 = { 196, 210, 230 },
        .roofM = { 86, 130, 184 }, .roofS = { 74, 104, 150 }, .roofA = { 100, 112, 196 },
        .beam = { 100, 76, 62 }, .beam2 = { 172, 136, 102 }, .trim = { 190, 214, 236 }, .marble = { 200, 222, 244 }, .marble2 = { 158, 190, 224 },
        .clothA = { 66, 132, 200 }, .clothB = { 244, 249, 255 }, .door = { 160, 62, 62 }, .doorA = { 74, 92, 164 },
        .glow = { 255, 218, 142 }, .glowA = { 150, 232, 255 }, .cover = { 244, 249, 255 }, .leaf = { 58, 116, 92 },
    },
    {   // Fungal
        .stone = { 116, 110, 98 }, .stone2 = { 96, 92, 84 }, .mortar = { 74, 112, 54 },
        .plank = { 122, 90, 68 }, .plank2 = { 90, 64, 50 }, .plaster = { 232, 220, 190 }, .plaster2 = { 206, 188, 152 },
        .roofM = { 232, 152, 68 }, .roofS = { 200, 54, 62 }, .roofA = { 132, 82, 188 },
        .beam = { 96, 70, 54 }, .beam2 = { 158, 124, 88 }, .trim = { 186, 196, 98 }, .marble = { 186, 190, 168 }, .marble2 = { 150, 156, 134 },
        .clothA = { 104, 164, 76 }, .clothB = { 240, 230, 194 }, .door = { 118, 74, 50 }, .doorA = { 74, 104, 92 },
        .glow = { 206, 255, 176 }, .glowA = { 134, 255, 232 }, .cover = { 96, 152, 66 }, .leaf = { 88, 150, 62 },
    },
    {   // Celestial
        .stone = { 206, 200, 226 }, .stone2 = { 184, 176, 212 }, .mortar = { 148, 138, 186 },
        .plank = { 72, 66, 132 }, .plank2 = { 54, 48, 104 }, .plaster = { 232, 230, 248 }, .plaster2 = { 204, 200, 232 },
        .roofM = { 74, 72, 170 }, .roofS = { 50, 50, 126 }, .roofA = { 96, 64, 168 },
        .beam = { 66, 60, 122 }, .beam2 = { 126, 112, 196 }, .trim = { 248, 208, 104 }, .marble = { 230, 228, 248 }, .marble2 = { 196, 190, 230 },
        .clothA = { 62, 60, 146 }, .clothB = { 248, 214, 120 }, .door = { 78, 62, 154 }, .doorA = { 126, 74, 172 },
        .glow = { 220, 228, 255 }, .glowA = { 255, 184, 246 }, .cover = { 150, 130, 230 }, .leaf = { 150, 210, 240 },
    },
};

// ---- a small paint kit: everything goes through put(), clipped to the tile being painted ----
static uint32_t* P;
static BTile T;
static const BLook* L;
static int WLD;
static unsigned hh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static unsigned h2(int x, int y, int k) { return hh((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)k * 83492791u); }
static int cl(float v) { return v < 0 ? 0 : v > 255 ? 255 : (int)(v + 0.5f); }
static void tile(int t) { T = BLDG_TILE[t]; }
static void put(int x, int y, float r, float g, float b, int a) {
    if (x < 0 || y < 0 || x >= T.w || y >= T.h) return;
    P[(T.y + y) * BLDG_ATLAS + T.x + x] = ((uint32_t)cl(r) << 24) | ((uint32_t)cl(g) << 16) | ((uint32_t)cl(b) << 8) | (uint32_t)a;
}
static void putc3(int x, int y, const uint8_t c[3], float v) { put(x, y, c[0] * v, c[1] * v, c[2] * v, 255); }
static void mixc(int x, int y, const uint8_t a[3], const uint8_t b[3], float t, float v) {
    put(x, y, (a[0] + (b[0] - a[0]) * t) * v, (a[1] + (b[1] - a[1]) * t) * v, (a[2] + (b[2] - a[2]) * t) * v, 255);
}
static void fill(int x, int y, int w, int h, const uint8_t c[3], float v) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) putc3(i, j, c, v);
}
static float grain(int x, int y, int k, float amt) { return 1.0f + ((float)(h2(x, y, k) % 1000) / 1000.0f - 0.5f) * amt; }
static float lerp(float a, float b, float t) { return a + (b - a) * t; }
static float vnoise(float x, float y, int per, int k) {        // smooth noise that repeats every per cells
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy, c[4];
    for (int i = 0; i < 4; i++) {
        int cx = ((ix + (i & 1)) % per + per) % per, cy = ((iy + (i >> 1)) % per + per) % per;
        c[i] = (float)(h2(cx, cy, k) % 1000) / 1000.0f;
    }
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    return lerp(lerp(c[0], c[1], fx), lerp(c[2], c[3], fx), fy);
}
static const uint8_t EMBER[3] = { 255, 138, 44 }, HOT[3] = { 255, 206, 96 }, WHITE[3] = { 255, 255, 255 }, INK[3] = { 34, 26, 30 };

// ---- masonry: rows of uneven blocks, lit from the top left ----
static void stone(int rowH, int minW, int varW, const uint8_t a[3], const uint8_t b[3], const uint8_t m[3], float soft) {
    for (int y = 0; y < T.h; y++) {
        int row = y / rowH, py = y % rowH;
        int cut[12], n = 0;                                    // this row's joints (the row wraps round)
        for (int x = (int)(h2(row, 7, 1) % (unsigned)minW); x < T.w - minW / 2 && n < 12; x += minW + (int)(h2(row, x, 2) % (unsigned)varW)) cut[n++] = x;
        for (int x = 0; x < T.w; x++) {
            int id = n - 1, px = x + T.w - cut[n - 1], pw = cut[0] + T.w - cut[n - 1];
            for (int i = 0; i < n; i++) if (x >= cut[i]) { id = i; px = x - cut[i]; pw = (i + 1 < n ? cut[i + 1] : cut[0] + T.w) - cut[i]; }
            unsigned h = h2(row, id, 3);
            float t = (float)(h % 100) / 100.0f, v = 0.94f + (float)((h >> 8) % 14) / 100.0f;
            v *= grain(x, y, 5, 0.09f);
            v *= 0.95f + 0.1f * vnoise(x / 6.0f, y / 6.0f, 64, 9);
            bool corner = soft > 0 && (px == 1 || px == pw - 1) && (py == 1 || py == rowH - 1);
            if (px == 0 || py == 0 || corner) { putc3(x, y, m, 0.92f * grain(x, y, 6, 0.16f)); continue; }
            if (py == 1 || px == 1) v *= 1.14f;
            else if (py == rowH - 1 || px == pw - 1) v *= 0.78f;
            else if (py == rowH - 2) v *= 0.92f;
            if (h2(x, y, 8) % 61 == 0) v *= 0.82f;
            mixc(x, y, a, b, t, v);
        }
    }
}
// a glowing or gilded crack wandering over the tile
static void crack(int x, int y, int len, int k, const uint8_t c[3], const uint8_t core[3]) {
    int d = (int)(h2(k, 1, 77) % 4);
    for (int i = 0; i < len; i++) {
        int xx = (x % T.w + T.w) % T.w, yy = (y % T.h + T.h) % T.h;
        putc3(xx, yy, i % 3 ? core : c, 1.0f);
        unsigned h = h2(i, k, 78);
        if (h % 3 == 0) d = (int)((h >> 4) % 4);
        if (h % 5 < 3) x += d & 1 ? 1 : -1;
        if (h % 5 > 1) y += d & 2 ? 1 : -1;
    }
}

static void paintStone(void) {
    tile(BT_STONE);
    switch (WLD) {
    case CRIMSON:
        stone(16, 15, 9, L->stone, L->stone2, L->mortar, 0);
        for (int i = 0; i < 5; i++) crack((int)(h2(i, 1, 40) % 64), (int)(h2(i, 2, 40) % 4) * 16, 14, i, EMBER, HOT);
        break;
    case FROST:                                                // blocks of ice with snow on every course
        stone(16, 18, 10, L->stone, L->stone2, L->mortar, 1);
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            int py = y % 16, drip = 2 + (int)(h2(x / 2, y / 16, 41) % 3);
            if (py < drip) putc3(x, y, L->cover, py == drip - 1 ? 0.9f : 1.0f);
            else if (((x + y * 2) % 23) == 0 && py > 5 && py < 13) putc3(x, y, WHITE, 0.94f);
        }
        break;
    case FUNGAL:
        stone(13, 12, 8, L->stone, L->stone2, L->mortar, 1);
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++)      // moss creeping up out of the joints
            if (vnoise(x / 9.0f, y / 7.0f, 64, 42) + (y % 13 < 3 ? 0.18f : 0) > 0.74f) putc3(x, y, L->cover, 0.82f + 0.3f * grain(x, y, 43, 0.4f) * 0.8f);
        break;
    case CELESTIAL:
        stone(32, 28, 8, L->stone, L->stone2, L->mortar, 0);
        for (int x = 0; x < 64; x++) for (int k = 0; k < 2; k++) { putc3(x, k * 32, L->trim, 0.92f); putc3(x, k * 32 + 1, L->trim, 0.66f); }
        break;
    default:
        stone(13, 13, 11, L->stone, L->stone2, L->mortar, 1);
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++)
            if (vnoise(x / 4.0f, y / 4.0f, 64, 44) > 0.90f) putc3(x, y, L->cover, 0.78f * grain(x, y, 45, 0.3f));
        break;
    }
}

static void woodRow(int y0, int h, const uint8_t c[3], int k, bool round) {      // one board, grain along x
    float tone = 0.9f + (float)(h2(k, 1, 50) % 18) / 100.0f;
    int knot = (int)(h2(k, 2, 50) % 64), joint = (int)(h2(k, 3, 50) % 64);
    for (int y = y0; y < y0 + h; y++)
        for (int x = 0; x < T.w; x++) {
            int py = y - y0;
            float v = tone * (0.92f + 0.16f * vnoise(x / 11.0f, y * 1.3f, T.w > 32 ? 64 : 32, 51)) * grain(x, y, 52, 0.05f);
            if (round) { float t = (py + 0.5f) / h * 2 - 1; v *= 1.12f - 0.5f * t * t - 0.16f * t; }
            else if (py == 0) v *= 1.16f;
            else if (py == h - 1) v *= 0.62f;
            int kx = x - knot, ky = py - h / 2;
            if (!round && kx * kx + ky * ky * 3 < 7) v *= kx * kx + ky * ky * 3 < 2 ? 0.6f : 0.8f;
            if (!round && x == joint) v *= 0.62f;
            if (!round && py == h / 2 && (x == (joint + 2) % T.w || x == (joint + T.w - 2) % T.w)) v *= 0.6f;   // nails
            putc3(x, y, c, v);
        }
}
static void rivet(int x, int y, const uint8_t c[3]) {
    putc3(x, y, c, 1.35f); putc3(x + 1, y, c, 1.1f); putc3(x, y + 1, c, 1.0f); putc3(x + 1, y + 1, c, 0.55f);
}
static void ironPlates(int w, int h, const uint8_t a[3], const uint8_t b[3]) {
    for (int y = 0; y < T.h; y++)
        for (int x = 0; x < T.w; x++) {
            int row = y / h, px = (x + (row & 1) * w / 2) % w, py = y % h, id = (x + (row & 1) * w / 2) % T.w / w;
            float v = 0.92f + (float)(h2(row, id, 53) % 16) / 100.0f;
            v *= 0.9f + 0.2f * vnoise(x / 7.0f, y / 5.0f, 64, 54);
            if (px == 0 || py == 0) v *= 1.2f; else if (px == w - 1 || py == h - 1) v *= 0.52f;
            mixc(x, y, a, b, vnoise(x / 13.0f, y / 13.0f, 64, 55), v);
        }
    for (int y = 0; y < T.h; y += h)
        for (int x = 0; x < T.w; x += w)
            for (int k = 0; k < 4; k++) rivet((x + (y / h & 1) * w / 2 + (k & 1 ? w - 4 : 2)) % T.w, y + (k & 2 ? h - 4 : 2), a);
}
static void paintPlank(void) {
    tile(BT_PLANK);
    switch (WLD) {
    case CRIMSON: ironPlates(32, 32, L->plank, L->plank2); break;
    case FROST:                                                // round logs, moss and snow between them
        for (int i = 0; i < 4; i++) woodRow(i * 16, 16, i & 1 ? L->plank : L->plank2, i, true);
        for (int i = 0; i < 4; i++) for (int x = 0; x < 64; x++) {
            putc3(x, i * 16 + 15, INK, 1.2f);
            if (h2(x / 3, i, 56) % 3) putc3(x, i * 16, L->cover, 0.94f);
            if (h2(x / 3, i, 56) % 5 == 0) putc3(x, i * 16 + 1, L->cover, 0.86f);
        }
        break;
    case FUNGAL:                                               // bark: ropes of wood running up
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            float w = x + 2.6f * sinf(y * 0.0982f * 2 + (x / 8) * 1.7f), f = fmodf(w + 64, 8) / 8, v = 0.72f + 0.42f * sinf(f * 3.1416f);
            mixc(x, y, L->plank, L->plank2, vnoise(x / 5.0f, y / 16.0f, 64, 57), v * grain(x, y, 58, 0.1f));
            if (vnoise(x / 10.0f, y / 10.0f, 64, 59) > 0.82f) putc3(x, y, L->cover, 0.7f + 0.3f * f);
        }
        break;
    case CELESTIAL:                                            // lacquered panels with a gold line
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            int px = x % 32, py = y % 32, e = px < py ? px : py, f = 31 - (px > py ? px : py);
            if (f < e) e = f;
            float v = (0.96f + 0.1f * vnoise(x / 9.0f, y / 5.0f, 64, 60)) * (e == 0 ? 0.6f : e == 1 ? 1.24f : e < 4 ? 1.08f : 1.0f);
            if (e == 5) putc3(x, y, L->trim, px + py < 31 ? 1.0f : 0.8f);
            else mixc(x, y, L->plank, L->plank2, e > 5 ? 0.55f : 0.1f, v);
        }
        for (int k = 0; k < 4; k++) for (int d = -3; d <= 3; d++) { int cx = 16 + (k & 1) * 32, cy = 16 + (k >> 1) * 32; putc3(cx + d, cy, L->trim, 1.0f); putc3(cx, cy + d, L->trim, 1.0f); }
        break;
    default:
        for (int i = 0; i < 8; i++) woodRow(i * 8, 8, i % 3 == 1 ? L->plank2 : L->plank, i, false);
        break;
    }
}
static void paintPlaster(void) {
    tile(BT_PLASTER);
    if (WLD == CRIMSON) {                                      // soot-stained brick
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            int row = y / 8, px = (x + (row & 1) * 8) % 16, py = y % 8, id = (x + (row & 1) * 8) % 64 / 16;
            float v = 0.88f + (float)(h2(row, id, 61) % 24) / 100.0f;
            v *= (py == 1 || px == 1 ? 1.12f : py == 7 || px == 15 ? 0.82f : 1.0f) * grain(x, y, 62, 0.08f);
            if (px == 0 || py == 0) putc3(x, y, L->mortar, 1.5f);
            else mixc(x, y, L->plaster, L->plaster2, (float)(h2(row, id, 63) % 100) / 100.0f, v * (1.0f - 0.4f * (vnoise(x / 16.0f, y / 8.0f, 64, 64) > 0.7f)));
        }
        return;
    }
    if (WLD == CELESTIAL) {                                    // polished marble, gold inlay
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            float n = vnoise(x / 8.0f, y / 8.0f, 8, 65), m = fabsf(sinf((x + y) * 0.0982f + n * 5.0f));
            mixc(x, y, L->plaster, L->plaster2, m < 0.12f ? 0.95f : m < 0.2f ? 0.5f : 0.08f, 0.98f * grain(x, y, 66, 0.03f));
        }
        return;
    }
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float n = 0.6f * vnoise(x / 9.0f, y / 6.0f, 64, 67) + 0.4f * vnoise(x / 4.0f, y / 3.0f, 64, 68);
        mixc(x, y, L->plaster, L->plaster2, n > 0.66f ? 0.5f : n > 0.56f ? 0.22f : 0, 0.99f * grain(x, y, 69, 0.05f));
        if (WLD == FUNGAL) {                                   // stem flesh: fine fibres and pores
            if (h2(x, 0, 70) % 7 == 0 && h2(x, y / 9, 71) % 3) mixc(x, y, L->plaster, L->plaster2, 0.6f, 1.0f);
            if (h2(x / 2, y / 2, 72) % 97 == 0) putc3(x, y, L->plaster2, 0.78f);
        }
    }
    if (WLD == HAVEN)                                          // plaster gone in places: the bricks show
        for (int k = 0; k < 1; k++) {
            int cx = 40, cy = 44;
            for (int r = -2; r < 2; r++) for (int b = -1; b < 1; b++) {
                if (h2(r, b, 73 + k) % 4 == 0) continue;
                int x0 = cx + b * 9 + (r & 1) * 4, y0 = cy + r * 5;
                for (int y = 0; y < 4; y++) for (int x = 0; x < 8; x++) put(x0 + x, y0 + y, 186 - y * 10, 112 - y * 7, 82 - y * 5, 255);
                for (int x = 0; x < 8; x++) putc3(x0 + x, y0 + 4, L->plaster2, 0.8f);
            }
        }
    if (WLD == FROST) for (int x = 0; x < 64; x++) for (int y = 0; y < 64; y++) if (vnoise(x / 6.0f, y / 6.0f, 64, 74) > 0.83f) putc3(x, y, WHITE, 1.0f);
}

// ---- roofs: four courses of 16 px; the geometry lifts each course's lower edge (bldg3d.c roofGable) ----
static void paintRoof(int t, const uint8_t c[3], int kind) {
    tile(t);
    uint8_t dk[3], lt[3];
    for (int i = 0; i < 3; i++) { dk[i] = (uint8_t)(c[i] * 0.72f); lt[i] = (uint8_t)cl(c[i] * 1.12f + 14); }
    if (WLD == FUNGAL) {                                       // the skin of a mushroom cap: glossy, faintly streaked
        for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
            float n = vnoise(x / 3.0f, y / 16.0f, 64, 80 + kind), m = vnoise(x / 11.0f, y / 11.0f, 64, 83);
            mixc(x, y, c, n > 0.5f ? lt : dk, fabsf(n - 0.5f) * 0.9f, (0.93f + 0.14f * m) * grain(x, y, 84, 0.05f));
        }
        return;
    }
    if (WLD == CRIMSON && kind != 1) { ironPlates(kind ? 16 : 32, 16, c, dk); return; }
    int tw = WLD == FROST ? 8 : kind == 2 ? 8 : 11;            // width of a tile
    if (WLD == CELESTIAL || kind == 1) tw = 8;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        int row = y / 16, py = y % 16;
        int w = 64 / (64 / tw), n = 64 / w, xx = (x + (row & 1) * w / 2) % 64, id = xx / w % n, px = xx - id * w;
        if (px >= w) px = w - 1;
        unsigned h = h2(row, id, 85 + kind);
        float v = 0.9f + (float)(h % 20) / 100.0f;
        v *= grain(x, y, 86, 0.06f) * lerp(0.9f, 1.08f, py / 15.0f);
        float cx = (px + 0.5f) / w * 2 - 1;
        if (WLD == HAVEN && kind == 0) {                       // round clay tiles
            v *= 1.12f - 0.42f * cx * cx - 0.12f * cx;
            if (py >= 14 && fabsf(cx) > 0.62f) v = 0.4f;
        } else {
            bool cut = WLD == CELESTIAL || (WLD == HAVEN && kind == 2) ? py - 9 > 6.5f * sqrtf(fmaxf(0, 1 - cx * cx)) : (py >= 14 && (px == 0 || px == w - 1));   // fish scales / slates
            if (px == 0) v *= 0.66f; else if (px == 1) v *= 1.1f;
            if (cut) v = 0.42f;
        }
        if (py == 15 && v > 0.45f) v *= 1.1f;
        if (py == 0) v *= 0.7f;                                // in the shadow of the course above
        mixc(x, y, c, (h >> 9) % 4 == 0 ? dk : lt, (h >> 9) % 4 == 0 ? 0.5f : 0.2f, v);
        if (WLD == FROST && py > 12 - (int)(h % 4) && px > 0) putc3(x, y, L->cover, 0.9f + (py == 15 ? 0.1f : 0));
        if (WLD == CRIMSON && py > 13 && h % 5 == 0) putc3(x, y, EMBER, 1.0f);
        if (WLD == HAVEN && (h >> 5) % 9 == 0 && py > 12 - (int)(h2(x, row, 87) % 3)) putc3(x, y, L->cover, 0.8f);     // a little moss on the lips
    }
    if (WLD == CELESTIAL)                                      // stars set in the tiles
        for (int i = 0; i < 7; i++) {
            int x = (int)(h2(i, kind, 88) % 60) + 2, y = (int)(h2(i, kind, 89) % 60) + 2;
            putc3(x, y, HOT, 1.1f);
            if (i % 2) for (int k = -1; k <= 1; k += 2) { putc3(x + k, y, L->trim, 0.9f); putc3(x, y + k, L->trim, 0.9f); }
        }
}
static void paintMarble(void) {
    tile(BT_MARBLE);
    static const uint8_t VEIN[5][3] = { { 188, 178, 166 }, { 255, 130, 48 }, { 236, 246, 255 }, { 96, 140, 70 }, { 248, 208, 104 } };
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        int row = y / 16, px = (x + (row & 1) * 16) % 32, py = y % 16, id = (x + (row & 1) * 16) % 64 / 32;
        float n = vnoise(x / 8.0f, y / 8.0f, 8, 90), m = fabsf(sinf((x * 2 - y) * 0.0982f + n * 6.0f + id * 2 + row)), v = 0.96f + (float)(h2(row, id, 91) % 9) / 100.0f;
        v *= grain(x, y, 92, 0.035f);
        if (px == 0 || py == 0) { putc3(x, y, L->marble2, 0.68f); continue; }
        if (px == 1 || py == 1) v *= 1.07f; else if (px == 31 || py == 15) v *= 0.84f;
        if (m < (WLD == CRIMSON ? 0.05f : 0.10f) && n > 0.35f) putc3(x, y, VEIN[WLD], 1.0f);
        else mixc(x, y, L->marble, L->marble2, n * 0.7f, v);
    }
}
static void paintInner(void) {                                 // dim boards at the back of open rooms, shelves drawn on
    tile(BT_INNER);
    for (int i = 0; i < 8; i++) woodRow(i * 8, 8, WLD == CRIMSON ? L->plank2 : L->beam, i + 20, false);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        uint32_t* p = &P[(T.y + y) * BLDG_ATLAS + T.x + x];
        put(x, y, (*p >> 24) * 0.62f, ((*p >> 16) & 255) * 0.6f, ((*p >> 8) & 255) * 0.62f, 255);
    }
}

static void paintDoor(int t, const uint8_t c[3], bool alch) {
    tile(t);
    const uint8_t* fr = L->beam;
    for (int y = 0; y < 64; y++) for (int x = 0; x < 32; x++) {
        float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy);
        bool in = y >= 16 ? (x >= 2 && x < 30) : r < 14.0f, rim = y >= 16 ? true : r < 16.2f;
        if (!in) { if (rim) putc3(x, y, fr, (x < 2 || r > 15.2f ? 1.2f : 0.8f) * grain(x, y, 100, 0.08f)); else put(x, y, 0, 0, 0, 0); continue; }
        int px = (x - 2) % 7;
        float v = (0.92f + (float)(h2((x - 2) / 7, 0, 101) % 14) / 100.0f) * (0.94f + 0.12f * vnoise(x * 1.1f, y / 9.0f, 64, 102));
        if (px == 0) v *= 0.62f; else if (px == 1) v *= 1.12f;
        if (y >= 16 ? (x == 2 || x == 3) : r > 12.4f) v *= 0.66f;                                  // shadow of the frame
        putc3(x, y, c, v);
    }
    for (int k = 0; k < 2; k++) {                              // strap hinges
        int y = k ? 48 : 22;
        for (int x = 3; x < 22; x++) {
            int half = x < 16 ? 1 : x < 19 ? 2 : 1;
            for (int j = -half; j <= half; j++) putc3(x, y + j, L->trim, (j == -half ? 1.05f : 0.62f) * (WLD == HAVEN ? 0.5f : 0.9f));
        }
        rivet(6, y - 1, L->trim); rivet(12, y - 1, L->trim);
    }
    for (int y = -3; y <= 3; y++) for (int x = -3; x <= 3; x++) {  // ring handle
        int d = x * x + y * y;
        if (d >= 4 && d <= 10) putc3(24 + x, 37 + y, L->trim, y < 0 ? 1.1f : 0.85f);
    }
    fill(23, 32, 3, 3, L->trim, 1.0f);
    for (int y = -5; y <= 5; y++) for (int x = -5; x <= 5; x++) {  // the little window up top
        int d = x * x + y * y;
        if (d > 27) continue;
        if (d > 16 || x == 0 || y == 0) putc3(15 + x, 13 + y, L->trim, d > 16 ? 0.8f : 0.6f);
        else put(15 + x, 13 + y, alch ? 206 : 255, alch ? 170 : 222, alch ? 236 : 150, 255);
    }
    if (WLD == FROST) for (int x = 2; x < 30; x++) for (int y = 60 - (int)(h2(x / 2, 3, 103) % 4); y < 64; y++) putc3(x, y, L->cover, 1.0f);
}
// windows: day (sky in the glass, dark room, curtains) and lit from inside
static void paintWin(int t, bool lit, bool alch) {
    tile(t);
    const uint8_t* g = alch ? L->glowA : L->glow;
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float r, gg, b;
        if (lit) {
            float dx = (x - 15.5f) / 16, dy = (y - 18.0f) / 16, v = 1.06f - 0.34f * (dx * dx + dy * dy);
            r = g[0] * v; gg = g[1] * v; b = g[2] * v;
        } else {
            float v = 0.62f + 0.5f * (1 - y / 31.0f);
            r = 96 * v + 24; gg = 138 * v + 28; b = 176 * v + 30;
            if (alch) { r = 118 * v + 26; gg = 92 * v + 20; b = 168 * v + 30; }
            int s = x + y;
            if ((s > 14 && s < 20) || (s > 23 && s < 26)) { r += 62; gg += 66; b += 62; }              // the sky's reflection
        }
        if (!alch) {                                           // curtains, tied back
            int w = y < 6 ? 9 : y < 18 ? 9 - (y - 6) / 2 : 3 + (y - 18) / 4, e = x < 16 ? x : 31 - x;
            if (e < w || y < 3) { float f = 0.7f + 0.22f * ((x + y / 5) % 3 == 0) + (lit ? 0.22f : 0); r = L->clothA[0] * f; gg = L->clothA[1] * f; b = L->clothA[2] * f; if (lit) { r += 40; gg += 20; } }
        } else if (y > 21) {                                   // bottles on the sill
            static const uint8_t BC[4][3] = { { 240, 90, 130 }, { 110, 230, 130 }, { 120, 150, 255 }, { 255, 200, 90 } };
            int k = x / 8, px = x % 8;
            bool neck = y < 25 && (px == 3 || px == 4), body = y >= 25 && px > 0 && px < 7;
            if (neck || body) { float f = (lit ? 0.92f : 0.66f) * (px == 2 ? 1.25f : 1.0f); r = BC[k][0] * f; gg = BC[k][1] * f; b = BC[k][2] * f; }
        }
        put(x, y, r, gg, b, 255);
    }
    for (int i = 0; i < 32; i++) {                             // glazing bars
        if (alch) {                                            // leaded diamonds
            for (int k = -32; k < 64; k += 11) { int x = i, y = i + k; putc3(x, y, INK, 1.4f); putc3(x, 31 - y, INK, 1.4f); }
        } else {
            for (int k = 0; k < 2; k++) { putc3(15 + k, i, L->beam2, k ? 0.8f : 1.1f); putc3(i, 13 + k, L->beam2, k ? 0.75f : 1.1f); }
        }
    }
    for (int i = 0; i < 32; i++) if (!lit) { putc3(i, 0, INK, 1.3f); putc3(0, i, INK, 1.3f); }
}
static void paintCloth(void) {
    tile(BT_AWNING);                                           // four stripes a unit, 24 px of cloth + 8 px of scallops
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        int s = x / 8, px = x % 8;
        const uint8_t* c = s & 1 ? L->clothB : L->clothA;
        float v = 0.94f + 0.08f * vnoise(x / 2.0f, y / 8.0f, 32, 110) - (px == 0 ? 0.1f : 0) + (px == 3 ? 0.05f : 0);
        if (y >= 24) {
            static const int CUT[8] = { 3, 5, 6, 7, 7, 6, 5, 3 };
            if (y - 24 > CUT[px]) { put(x, y, 0, 0, 0, 0); continue; }
            v *= y == 24 ? 0.62f : y - 24 == CUT[px] ? 0.78f : 0.92f;
            if (y == 25 || y == 26) { putc3(x, y, L->trim, y == 25 ? 1.0f : 0.8f); continue; }
        }
        putc3(x, y, c, v);
    }
    tile(BT_BANNER);                                           // a long flag with a swallow tail
    for (int y = 0; y < 64; y++) for (int x = 0; x < 32; x++) {
        int e = x < 16 ? x : 31 - x;
        if (y > 63 - (16 - e) * 12 / 16) { put(x, y, 0, 0, 0, 0); continue; }
        float v = 0.9f + 0.12f * sinf(x * 0.7f + y * 0.05f);
        if (y < 3) putc3(x, y, L->beam2, y ? 0.8f : 1.1f);
        else if (e < 2 || e == 4) putc3(x, y, L->trim, v);
        else putc3(x, y, L->clothA, v);
    }
    for (int k = 0; k < 2; k++)                                // crossed picks
        for (int i = 0; i < 16; i++) {
            int x = k ? 23 - i : 8 + i, y = 20 + i;
            putc3(x, y, L->clothB, 1.0f); putc3(x + 1, y, L->clothB, 0.8f);
        }
    for (int x = 5; x < 27; x++) { int y = 18 + (int)(0.05f * (x - 15.5f) * (x - 15.5f)); if (abs(x - 15) > 3) { putc3(x, y, L->trim, 1.1f); putc3(x, y + 1, L->trim, 0.8f); } }
}
static void paintCrate(void) {
    tile(BT_CRATE);
    for (int i = 0; i < 4; i++) woodRow(i * 8, 8, i & 1 ? L->beam2 : L->plank, i + 30, false);
    if (WLD == CRIMSON || WLD == CELESTIAL) for (int i = 0; i < 4; i++) woodRow(i * 8, 8, L->beam2, i + 30, false);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        int e = x < y ? x : y, f = 31 - (x > y ? x : y);
        if (f < e) e = f;
        bool diag = abs(x - y) < 3;
        if (e >= 4 && !diag) { if (e == 4 || abs(x - y) == 3) { uint32_t p = P[(T.y + y) * BLDG_ATLAS + T.x + x]; put(x, y, (p >> 24) * 0.62f, ((p >> 16) & 255) * 0.62f, ((p >> 8) & 255) * 0.62f, 255); } continue; }
        float v = (e == 0 ? 1.12f : e == 3 ? 0.82f : 1.0f) * (0.94f + 0.12f * vnoise(x / 6.0f, y / 6.0f, 32, 111));
        if (diag && e >= 4) v *= x == y + 2 ? 0.78f : 1.02f;
        putc3(x, y, L->beam2, v * 1.05f);
    }
    for (int k = 0; k < 4; k++) rivet(k & 1 ? 28 : 2, k & 2 ? 28 : 2, L->trim);
    tile(BT_BARREL);                                           // staves + hoops, wraps round
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        int px = x % 4;
        float v = (px == 0 ? 0.66f : 1.0f) * (0.9f + (float)(h2(x / 4, 0, 112) % 20) / 100.0f) * (0.94f + 0.1f * vnoise(x * 1.0f, y / 6.0f, 32, 113));
        bool hoop = (y >= 3 && y < 6) || (y >= 26 && y < 29) || (y >= 14 && y < 16);
        if (hoop) putc3(x, y, WLD == CELESTIAL ? L->trim : L->stone2, y == 3 || y == 26 || y == 14 ? 1.2f : 0.72f);
        else putc3(x, y, L->plank2, v * 1.12f);
    }
}
static void paintBeams(void) {
    tile(BT_BEAM);
    if (WLD == CRIMSON) ironPlates(16, 16, L->beam, L->plank2);
    else woodRow(0, 16, L->beam, 40, false);
    if (WLD == HAVEN || WLD == FUNGAL) for (int x = 0; x < 64; x++) for (int k = 0; k < 3; k++) { uint32_t h = h2(x / 9, k, 120); if (h % 3 == 0) { int y = 3 + k * 4 + (int)(h >> 5) % 3; uint32_t p = P[(T.y + y) * BLDG_ATLAS + T.x + x]; put(x, y, (p >> 24) * 0.8f, ((p >> 16) & 255) * 0.8f, ((p >> 8) & 255) * 0.8f, 255); } }
    if (WLD == CELESTIAL) for (int x = 0; x < 64; x++) { putc3(x, 2, L->trim, 1.0f); putc3(x, 13, L->trim, 0.85f); }
    tile(BT_BEAM2);
    woodRow(0, 16, L->beam2, 41, false);
    if (WLD == CELESTIAL || WLD == CRIMSON) for (int x = 0; x < 64; x++) { putc3(x, 1, L->trim, 1.0f); putc3(x, 14, L->trim, 0.7f); }
    tile(BT_TRIM);                                             // polished metal, lit from above
    for (int y = 0; y < 16; y++) for (int x = 0; x < 64; x++) {
        float t = y / 15.0f, v = y == 0 ? 1.18f : y == 15 ? 0.52f : 1.06f - 0.34f * t + (y == 4 || y == 5 ? 0.16f : 0);
        putc3(x, y, L->trim, v * grain(x, y, 121, 0.03f));
    }
    tile(BT_FRIEZE);                                           // carved band: a motif per world
    for (int y = 0; y < 16; y++) for (int x = 0; x < 64; x++) {
        int px = x % 16, py = y;
        float v = y < 2 ? 1.12f : y > 13 ? 0.7f : 0.82f;
        const uint8_t* c = L->beam2;
        if (WLD == CELESTIAL || WLD == FROST) c = L->marble;
        if (WLD == CRIMSON) c = L->plank;
        bool on = false;
        float dx = px - 7.5f, dy = py - 7.5f;
        switch (WLD) {
        case HAVEN:     on = (fabsf(dx) + fabsf(dy) < 5.2f && fabsf(dx) + fabsf(dy) > 2.6f) || (fabsf(dx) < 1 && fabsf(dy) < 1); break;     // diamonds
        case CRIMSON:   on = py > 3 && py < 13 && fabsf(dx) < (12 - py) * 0.62f; break;                                                     // flames
        case FROST:     on = (px == 7 || py == 7 || px - py == 0 || px + py == 14) && dx * dx + dy * dy < 30; break;                        // snowflakes
        case FUNGAL:    on = (py > 3 && py < 8 && fabsf(dx) < 5.6f - (7 - py) * 1.0f) || (py >= 8 && py < 13 && fabsf(dx) < 1.6f); break;   // mushrooms
        default:        on = fabsf(dx) * fabsf(dy) < 1.6f && fabsf(dx) + fabsf(dy) < 6.4f; break;                                          // stars
        }
        if (on && y >= 2 && y <= 13) {
            const uint8_t* m = WLD == CRIMSON ? EMBER : WLD == FROST ? L->clothA : WLD == FUNGAL ? (py < 8 ? L->roofS : L->plaster) : L->trim;
            putc3(x, y, m, 0.86f + (7 - py) * 0.03f);
        } else putc3(x, y, c, v * grain(x, y, 122, 0.05f));
    }
}
static void paintColumns(void) {
    tile(BT_COLUMN);                                           // fluted, wraps round
    for (int y = 0; y < 64; y++) for (int x = 0; x < 32; x++) {
        float f = (x % 8 + 0.5f) / 8, v = 0.8f + 0.26f * sinf(f * 3.1416f), n = vnoise(x / 4.0f, y / 8.0f, 32, 130);
        mixc(x, y, L->marble, L->marble2, n * 0.5f, v);
        if (WLD == CRIMSON && x % 8 == 0 && vnoise(x * 1.0f, y / 10.0f, 32, 131) > 0.5f) putc3(x, y, EMBER, 1.0f);
        if (WLD == FUNGAL && vnoise(x / 5.0f, y / 9.0f, 32, 132) > 0.78f) putc3(x, y, L->cover, 0.9f);
        if (WLD == CELESTIAL && x % 8 == 0) putc3(x, y, L->trim, 0.95f);
    }
    tile(BT_STEM);                                             // a mushroom stem / a round post
    for (int y = 0; y < 64; y++) for (int x = 0; x < 32; x++) {
        float n = vnoise(x / 1.5f, y / 14.0f, 32, 133), v = 0.88f + 0.2f * n;
        if (WLD == FUNGAL) { mixc(x, y, L->plaster, L->plaster2, n * 0.7f, v * lerp(0.92f, 1.04f, y / 63.0f)); if (y > 52 && vnoise(x / 4.0f, y / 4.0f, 32, 134) > 0.45f) putc3(x, y, L->cover, 0.85f * v); }
        else mixc(x, y, L->beam2, L->beam, n * 0.8f, v);
    }
    tile(BT_COVER);
    for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
        float n = vnoise(x / 7.0f, y / 7.0f, 64, 135), v = 0.92f + 0.12f * n;
        if (WLD == FROST) v = 0.95f + 0.06f * n;
        putc3(x, y, L->cover, v * grain(x, y, 136, WLD == FROST ? 0.03f : 0.22f));
        if (WLD == FROST && h2(x, y, 137) % 83 == 0) putc3(x, y, WHITE, 1.0f);
        if (WLD == CRIMSON && vnoise(x / 5.0f, y / 5.0f, 64, 138) > 0.8f) putc3(x, y, EMBER, 1.0f);
        if (WLD == HAVEN && h2(x / 2, y / 2, 139) % 41 == 0) putc3(x, y, HOT, 1.0f);
    }
    if (WLD == CELESTIAL) for (int i = 0; i < 14; i++) putc3((int)(h2(i, 1, 140) % 64), (int)(h2(i, 2, 140) % 64), WHITE, 1.0f);
}

// ---- the four signs: a round plaque in a metal ring ----
static void plaque(int t, const uint8_t bg[3]) {
    tile(t);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float dx = x - 15.5f, dy = y - 15.5f, r = sqrtf(dx * dx + dy * dy);
        if (r > 15.8f) put(x, y, 0, 0, 0, 0);
        else if (r > 12.6f) putc3(x, y, L->trim, 1.0f - 0.028f * (dx + dy) * 0.5f);
        else if (r > 11.6f) putc3(x, y, bg, 0.5f);
        else putc3(x, y, bg, 1.02f - 0.012f * (dx + dy));
    }
}
static void art(const char* const* rows, int n, int x0, int y0, const uint8_t pal[4][3]) {   // letters a..d = colors
    for (int y = 0; y < n; y++) for (int x = 0; rows[y][x]; x++) if (rows[y][x] >= 'a' && rows[y][x] <= 'd') putc3(x0 + x, y0 + y, pal[rows[y][x] - 'a'], 1.0f);
}
static void paintSigns(void) {
    static const uint8_t DEEP[5][3] = { { 92, 58, 36 }, { 46, 36, 42 }, { 52, 84, 124 }, { 62, 78, 48 }, { 36, 34, 88 } };
    plaque(BT_COIN, DEEP[WLD]);
    for (int k = 0; k < 3; k++)                                // a stack of coins and one up front
        for (int y = 0; y < 5; y++) for (int x = 0; x < 13; x++) if (y > 0 || (x > 0 && x < 12)) put(9 + x + (k == 1), 20 - k * 4 + y, y < 2 ? 255 : 214, y < 2 ? 222 : 156, y < 2 ? 116 : 48, 255);
    for (int y = -5; y <= 5; y++) for (int x = -5; x <= 5; x++) { int d = x * x + y * y; if (d <= 27) put(19 + x, 19 + y, d > 16 ? 226 : 255, d > 16 ? 168 : 216, d > 16 ? 56 : 104, 255); }
    fill(19, 16, 1, 7, INK, 1.6f); fill(18, 17, 3, 1, INK, 1.6f); fill(18, 21, 3, 1, INK, 1.6f);
    plaque(BT_EMBLEM, DEEP[WLD]);
    static const char* const PICK[] = { "...aaaaaaaaa...", ".aabbbbbbbbbaa.", "aabb...cc..bbaa", "ab.....cd....ba", "a......cd.....a", ".......cd......", ".......cd......", ".......cd......", ".......cd......", ".......cd......", ".......cd......", ".......cd......", ".......cc......" };
    static const char* const ANVIL[] = { "...............", "aaaaaaaaaaaa...", "bbbbbbbbbbbaaa.", ".bbbbbbbbbb....", "...bbbbbbb.....", "....bbbbb......", "....cbbbc......", "...cbbbbbc.....", "..bbbbbbbbb....", "..bbbbbbbbb....", "...............", ".dd..dd..dd....", "...dd..dd......" };
    static const char* const FLAKE[] = { "......a.a......", ".a.....a.....a.", "..a....a....a..", ".aaa.a.a.a.aaa.", "...a..aaa..a...", "....a..a..a....", ".a...a.a.a...a.", "aaaaaaabaaaaaaa", ".a...a.a.a...a.", "....a..a..a....", "...a..aaa..a...", ".aaa.a.a.a.aaa.", "..a....a....a..", ".a.....a.....a.", "......a.a......" };
    static const char* const SHROOM[] = { ".....aaaaa.....", "...aabbaaaaa...", "..aabbaaaabba..", ".aaaaaaaaabbaa.", ".aabbaaaaaaaaa.", "aaabbaaabbaaaaa", "aaaaaaaabbaaaaa", ".cccccccccccccc", ".....dddd......", ".....dbdd......", ".....dbdd......", ".....dbdd......", "....ddbddd....." };
    static const char* const STARP[] = { ".......a.......", ".......a.......", "......aaa......", "......aba......", ".....aabaa.....", "...aaabbbaaa...", "aaaabbbbbbbaaaa", "...aaabbbaaa...", ".....aabaa.....", "......aba......", "......aaa......", ".......a.......", ".......a......." };
    static const uint8_t PC[5][4][3] = {
        { { 255, 226, 120 }, { 214, 160, 56 }, { 196, 140, 84 }, { 146, 98, 56 } }, { { 216, 214, 224 }, { 150, 146, 160 }, { 96, 90, 104 }, { 255, 150, 50 } },
        { { 238, 250, 255 }, { 150, 214, 255 }, { 0, 0, 0 }, { 0, 0, 0 } }, { { 222, 66, 70 }, { 252, 244, 230 }, { 140, 40, 50 }, { 226, 212, 178 } },
        { { 255, 222, 118 }, { 255, 250, 220 }, { 0, 0, 0 }, { 0, 0, 0 } } };
    switch (WLD) {
    case CRIMSON: art(ANVIL, 13, 9, 9, PC[1]); break;
    case FROST: art(FLAKE, 15, 8, 8, PC[2]); break;
    case FUNGAL: art(SHROOM, 13, 8, 9, PC[3]); break;
    case CELESTIAL: art(STARP, 13, 8, 9, PC[4]); break;
    default: art(PICK, 13, 8, 9, PC[0]); break;
    }
    plaque(BT_POTION, DEEP[WLD]);
    static const char* const FLASK[] = { "....cccc....", "....dddd....", ".....dd.....", ".....dd.....", "....dddd....", "...dd..dd...", "..dd.b..dd..", ".ddaaaaaadd.", ".daabaaaaad.", ".daaaaabaad.", ".ddaaaaaadd.", "..dddddddd.." };
    static const uint8_t FC[5][4][3] = { { { 214, 96, 236 }, { 255, 220, 255 }, { 176, 120, 70 }, { 226, 240, 250 } }, { { 255, 118, 40 }, { 255, 230, 150 }, { 176, 120, 70 }, { 226, 220, 220 } },
        { { 96, 206, 255 }, { 240, 255, 255 }, { 150, 110, 80 }, { 236, 246, 255 } }, { { 122, 240, 150 }, { 236, 255, 220 }, { 150, 110, 80 }, { 236, 246, 230 } }, { { 255, 150, 236 }, { 255, 246, 200 }, { 248, 208, 104 }, { 230, 232, 255 } } };
    art(FLASK, 12, 10, 10, FC[WLD]);
    plaque(BT_STAR, DEEP[WLD]);
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float dx = x - 15.5f, dy = y - 16.0f, a = atan2f(dx, -dy), r = sqrtf(dx * dx + dy * dy), k = fmodf(a + 12.566f + 0.6283f, 1.2566f) - 0.6283f;
        float edge = 10.4f * 0.42f / cosf(0.6283f - fabsf(k)) * 0.81f / 0.42f * 0.52f;
        edge = lerp(10.6f, 4.6f, fabsf(k) / 0.6283f);
        if (r < edge) put(x, y, k < 0 ? 255 : 226, k < 0 ? 224 : 168, k < 0 ? 112 : 54, 255);
    }
}
static void paintSmall(void) {
    tile(BT_PLAIN);                                            // white with a beveled edge: any color box gets a rim of light
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        float v = 0.93f * grain(x, y, 150, 0.05f);
        if (y == 0 || x == 0) v = 1.0f; else if (y == 15 || x == 15) v = 0.74f; else if (y == 14 || x == 14) v = 0.86f;
        putc3(x, y, WHITE, v);
    }
    tile(BT_WHITE);
    fill(0, 0, 16, 16, WHITE, 1.0f);
    for (int e = 0; e < 2; e++) {                              // trophy cup / an empty stand
        tile(e ? BT_CUP_EMPTY : BT_CUP);
        static const char* const CUP[16] = { "................", "...aaaaaaaaaa...", ".bbabaaaaaccbb..", ".b.abaaaaacc.b..", ".b.abaaaaacc.b..", ".bbabaaaaaccbb..", "...abaaaaacc....", "....aaaaacc.....", ".....aaacc......", "......aac.......", "......aac.......", ".....aaacc......", "....dddddddd....", "...ddddddddd....", "...dddddddddd...", "................" };
        for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
            char c = CUP[y][x];
            if (c == '.' || (e && y < 12)) put(x, y, 0, 0, 0, 0);
            else if (c == 'a') put(x, y, 252, 208, 80, 255);
            else if (c == 'b') put(x, y, 255, 244, 178, 255);
            else if (c == 'c') put(x, y, 206, 150, 44, 255);
            else if (e) put(x, y, 120 - (y - 12) * 10, 126 - (y - 12) * 10, 146 - (y - 12) * 10, 255);
            else put(x, y, 128 - (y - 12) * 12, 82 - (y - 12) * 8, 50 - (y - 12) * 6, 255);
        }
    }
    tile(BT_GEM);                                              // facets, tinted by the vertex color
    for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) {
        float dx = x - 7.5f, dy = y - 7.5f, v = fabsf(dx) + fabsf(dy) < 7 ? 0.95f : dx + dy < 0 ? 0.8f : 0.58f;
        if (fabsf(fabsf(dx) + fabsf(dy) - 7) < 0.8f) v = 1.0f;
        if (x > 3 && x < 7 && y > 3 && y < 6) v = 1.0f;
        if (dx + dy > 4 && v > 0.9f) v = 0.8f;
        putc3(x, y, WHITE, v);
    }
    tile(BT_LEAVES);                                           // hanging vines / hoarfrost / chains of light: see-through
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) put(x, y, 0, 0, 0, 0);
    for (int s = 0; s < 5; s++) {
        int len = 14 + (int)(h2(s, 1, 151) % 18), x0 = 3 + s * 6;
        for (int y = 0; y < len; y++) {
            int x = x0 + (int)lroundf(1.2f * sinf(y * 0.35f + s));
            if (WLD == CRIMSON) { putc3(x, y, L->plank, y % 4 < 2 ? 1.3f : 0.7f); if (y % 4 < 2) putc3(x + 1, y, L->plank, 0.9f); continue; }   // chains
            if (WLD == FROST) { int w = y < len / 2 ? 1 : 0; for (int k = -w; k <= w; k++) put(x0 + k, y, 214 + k * 16, 236, 255, 255); continue; }                // icicles
            putc3(x, y, L->leaf, 0.7f);
            if (y % 3 == 1) for (int k = 1; k < 3; k++) { putc3(x + (y % 2 ? k : -k), y, L->leaf, 1.15f); putc3(x + (y % 2 ? k : -k), y + 1, L->leaf, 0.9f); }
            if (h2(s, y, 152) % 11 == 0) putc3(x, y, WLD == HAVEN ? WHITE : L->glowA, 1.0f);
        }
    }
}

void bldg3dPaint(int world, uint32_t* pix) {
    P = pix;
    WLD = world < 0 || world > 4 ? 0 : world;
    L = &BLDG_LOOK[WLD];
    for (int i = 0; i < BLDG_ATLAS * BLDG_ATLAS; i++) pix[i] = 0;
    paintStone(); paintPlank(); paintPlaster();
    paintRoof(BT_ROOF_M, L->roofM, 0); paintRoof(BT_ROOF_S, L->roofS, 1); paintRoof(BT_ROOF_A, L->roofA, 2);
    paintMarble(); paintInner();
    paintDoor(BT_DOOR, L->door, false); paintDoor(BT_DOOR_A, L->doorA, true);
    paintWin(BT_WIN, false, false); paintWin(BT_WIN_LIT, true, false);
    paintWin(BT_WIN_A, false, true); paintWin(BT_WIN_A_LIT, true, true);
    paintCloth(); paintCrate(); paintBeams(); paintColumns(); paintSigns(); paintSmall();
}
