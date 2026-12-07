// Pixel art for the 3D Rebirth Room, baked on the CPU into one 256x256 RGBA
// atlas (room3d_gpu.c uploads it, tools/room3d_preview.c renders with it).
// Every color comes from the 2D room in scenery.c (roomWall, roomFloor,
// roomPillar, roomTorch, the banners, the carpet and GUIDE_SPR), so the 3D
// room is the same room, just walkable. Plain C, no 3DS headers.
#include "room3d.h"
#include <string.h>
#include <math.h>

static uint32_t* P;                          // the atlas being baked

static uint32_t h32(uint32_t n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static int cl(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void px(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= R3_ATLAS || y >= R3_ATLAS) return;
    P[y * R3_ATLAS + x] = ((uint32_t)cl(r) << 24) | ((uint32_t)cl(g) << 16) | ((uint32_t)cl(b) << 8) | (uint32_t)cl(a);
}
static void rc(int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) px(x + i, y + j, r, g, b, a);
}
// pixel inside a tile that wraps (for the repeating tiles)
static void wpx(int ox, int oy, int w, int h, int x, int y, int r, int g, int b) {
    x = ((x % w) + w) % w; y = ((y % h) + h) % h;
    px(ox + x, oy + y, r, g, b, 255);
}

// ---- wall: purple stone bricks (roomWall), 64x64 = 2x2 units, bricks 32x16 ----
static void bakeWall(void) {
    const int ox = R3T_WALL_X, oy = R3T_WALL_Y;
    rc(ox, oy, 64, 64, 14, 8, 24, 255);                                  // mortar
    for (int row = 0; row < 4; row++) {
        int y = row * 16;
        for (int col = -1; col < 3; col++) {
            int x = col * 32 + (row % 2) * 16;
            uint32_t h = h32((uint32_t)(row * 131 + (col & 1) * 17 + 5 + (col < 0 ? 40 : 0)));
            if (col == 2) h = h32((uint32_t)(row * 131 + 0 * 17 + 5 + 40));   // wraps onto the col -1 brick
            int v = (int)(h & 15) - 7;
            int r = 42 + v, g = 28 + v / 2, b = 62 + v;
            for (int j = 0; j < 15; j++)
                for (int i = 0; i < 31; i++) wpx(ox, oy, 64, 64, x + i, y + j, r, g, b);
            for (int i = 0; i < 31; i++) wpx(ox, oy, 64, 64, x + i, y, r + 16, g + 12, b + 18);        // lit top edge
            for (int i = 0; i < 31; i++) wpx(ox, oy, 64, 64, x + i, y + 14, r - 14, g - 10, b - 16);   // shadow
            uint32_t q = h32(h + 977);                                                                  // grit
            wpx(ox, oy, 64, 64, x + 2 + (int)(q % 27), y + 2 + (int)((q >> 8) % 11), r - 12, g - 9, b - 14);
            wpx(ox, oy, 64, 64, x + 9 + (int)((q >> 3) % 17), y + 4 + (int)((q >> 12) % 8), r - 10, g - 8, b - 12);
            if ((h >> 6) % 3 == 0) {                                                                    // hairline crack
                int cx0 = x + 6 + (int)((h >> 10) % 18);
                for (int k = 0; k < 6; k++) {
                    wpx(ox, oy, 64, 64, cx0 + (k % 3 == 2 ? 1 : 0) + k / 3, y + 2 + k * 2, r - 22, g - 16, b - 24);
                    wpx(ox, oy, 64, 64, cx0 + (k % 3 == 2 ? 1 : 0) + k / 3, y + 3 + k * 2, r - 22, g - 16, b - 24);
                }
            }
            if ((h >> 13) % 4 == 0) {                                                                   // violet lichen
                int lx = x + 4 + (int)((h >> 16) % 14);
                for (int i = 0; i < 6; i++) { wpx(ox, oy, 64, 64, lx + i, y + 12, 84, 52, 110); wpx(ox, oy, 64, 64, lx + i, y + 13, 84, 52, 110); }
                for (int i = 0; i < 3; i++) wpx(ox, oy, 64, 64, lx + 2 + i, y + 11, 104, 66, 136);
            }
        }
    }
}

// ---- floor: purple flagstones (roomFloor / the 2D bottom screen), 64x64 = 2x2 units ----
static void bakeFloor(void) {
    const int ox = R3T_FLOOR_X, oy = R3T_FLOOR_Y;
    rc(ox, oy, 64, 64, 16, 10, 28, 255);                                 // grout
    for (int ty = 0; ty < 2; ty++)
        for (int tx = 0; tx < 2; tx++) {
            uint32_t q = h32((uint32_t)(ty * 37 + tx * 101 + 4242));
            int v = (int)(q & 11) - 5;
            int r = 40 + v, g = 28 + v / 2, b = 60 + v;
            int x = tx * 32, y = ty * 32;
            rc(ox + x, oy + y, 31, 31, r, g, b, 255);
            rc(ox + x, oy + y, 31, 1, r + 18, g + 14, b + 22, 255);         // lit edge
            rc(ox + x, oy + y, 1, 31, r + 10, g + 8, b + 12, 255);
            rc(ox + x, oy + y + 29, 31, 1, r - 12, g - 9, b - 14, 255);     // shadow edge
            rc(ox + x + 29, oy + y, 1, 30, r - 9, g - 7, b - 11, 255);
            for (int k = 0; k < 9; k++) {                                   // grit
                uint32_t p = h32(q + 31 + k * 7);
                px(ox + x + 2 + (int)(p % 27), oy + y + 2 + (int)((p >> 8) % 26), r - 10, g - 8, b - 12, 255);
            }
            if ((q >> 5) % 2 == 0) rc(ox + x + 25, oy + y + 1, 4, 3, r - 18, g - 14, b - 20, 255);   // chipped corner
            if ((q >> 9) % 2 == 0) {                                        // crack
                int cx0 = x + 6 + (int)((q >> 12) % 18);
                for (int k = 0; k < 10; k++) px(ox + cx0 + ((k + (int)(q >> 20)) % 3) - 1, oy + y + 3 + k * 2, r - 20, g - 15, b - 22, 255),
                                             px(ox + cx0 + ((k + (int)(q >> 20)) % 3) - 1, oy + y + 4 + k * 2, r - 20, g - 15, b - 22, 255);
            }
        }
}

// ---- red carpet runner with gold edges and gold diamonds (the 2D bottom screen) ----
// 32 x 32 = 2.8 x 2.8 units: two diamonds per tile, so one every 1.4 units
static void bakeCarpet(void) {
    const int ox = R3T_CARPET_X, oy = R3T_CARPET_Y;
    rc(ox, oy, 32, 32, 150, 20, 30, 255);
    for (int y = 0; y < 32; y++)
        for (int x = 3; x < 29; x++) if (h32((uint32_t)(x * 31 + y * 17)) % 9 == 0) px(ox + x, oy + y, 138, 16, 26, 255);   // weave
    rc(ox, oy, 2, 32, 230, 190, 60, 255);                        // gold borders
    rc(ox + 30, oy, 2, 32, 230, 190, 60, 255);
    rc(ox + 2, oy, 1, 32, 255, 222, 120, 255);
    rc(ox + 29, oy, 1, 32, 168, 130, 40, 255);
    rc(ox + 4, oy, 1, 32, 120, 14, 24, 255);                     // inner dark lines
    rc(ox + 27, oy, 1, 32, 120, 14, 24, 255);
    for (int i = 0; i < 2; i++) {
        int cy = oy + 8 + i * 16;
        rc(ox + 6, cy + 8, 20, 1, 120, 14, 24, 255);            // seam between diamonds
        // gold diamond: the 2D one, doubled
        rc(ox + 14, cy - 6, 4, 2, 200, 150, 50, 255);
        rc(ox + 12, cy - 4, 8, 2, 200, 150, 50, 255);
        rc(ox + 10, cy - 2, 12, 4, 200, 150, 50, 255);
        rc(ox + 12, cy + 2, 8, 2, 200, 150, 50, 255);
        rc(ox + 14, cy + 4, 4, 2, 200, 150, 50, 255);
        rc(ox + 14, cy - 2, 4, 4, 120, 14, 24, 255);             // dark middle
        rc(ox + 15, cy - 1, 2, 2, 230, 190, 60, 255);
        rc(ox + 12, cy - 4, 2, 1, 255, 220, 120, 255);           // shine
    }
}

// ---- fluted pillar shaft (roomPillar: the 24-column shade profile) ----
static void bakeFlute(void) {
    const int ox = R3T_FLUTE_X, oy = R3T_FLUTE_Y;               // 32 x 64, repeats vertically
    static const unsigned char shade[24] = { 70, 92, 104, 110, 112, 106, 98, 104, 108, 108, 104, 96,
                                             100, 102, 100, 94, 86, 90, 88, 82, 74, 76, 66, 54 };
    for (int x = 0; x < 32; x++) {
        int c = x * 24 / 32;
        int s = shade[c];
        bool groove = (x % 8 == 7);
        if (groove) s -= 26;
        bool lip = (x % 8 == 0) && x > 0;
        for (int y = 0; y < 64; y++) {
            int n = (int)(h32((uint32_t)(x * 13 + y * 71)) % 7) - 3;
            int ss = s + n + (lip ? 14 : 0);
            px(ox + x, oy + y, ss * 3 / 4, ss * 3 / 5, ss, 255);
        }
    }
    for (int k = 0; k < 6; k++) {                                // chips + a crack
        uint32_t q = h32((uint32_t)(k * 101 + 7));
        int cy = (int)(q % 60);
        rc(ox + (k % 2 ? 30 : 0), oy + cy, 2, 2 + (int)((q >> 8) % 3), 14, 8, 24, 255);
    }
    for (int k = 0; k < 9; k++) px(ox + 12 + (k % 4 == 1 ? 1 : k % 4 == 3 ? -1 : 0), oy + 20 + k * 2, 34, 22, 52, 255),
                                px(ox + 12 + (k % 4 == 1 ? 1 : k % 4 == 3 ? -1 : 0), oy + 21 + k * 2, 34, 22, 52, 255);
}

// ---- carved stone (plinths, capitals, dais) ----
static void bakeStone(int ox, int oy, int r0, int g0, int b0, int seed) {
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int n = (int)(h32((uint32_t)(x * 31 + y * 57 + seed)) % 9) - 4;
            px(ox + x, oy + y, r0 + n, g0 + n * 3 / 4, b0 + n, 255);
        }
    rc(ox, oy, 32, 1, r0 + 40, g0 + 38, b0 + 44, 255);           // lit top edge
    rc(ox, oy + 31, 32, 1, r0 - 30, g0 - 26, b0 - 40, 255);      // dark bottom edge
    for (int k = 0; k < 5; k++) {
        uint32_t q = h32((uint32_t)(k * 211 + seed));
        rc(ox + (int)(q % 28), oy + 3 + (int)((q >> 8) % 26), 2 + (int)((q >> 16) % 3), 1, r0 - 18, g0 - 14, b0 - 22, 255);
    }
}

// ---- rune glyphs (pillar bands, dais step, the rune circle): white, tinted when drawn ----
static void bakeRunes(void) {
    const int ox = R3T_RUNES_X, oy = R3T_RUNES_Y;               // 32 x 16: four 8x16 glyphs, see-through around them
    rc(ox, oy, 32, 16, 0, 0, 0, 0);
    static const char* const G[4][8] = {
        { ".#####.", ".#....#", ".#....#", ".#####.", ".#.#...", ".#..#..", ".#...#.", "......." },
        { "...#...", "..###..", ".#.#.#.", "...#...", "...#...", ".#.#.#.", "..###..", "...#..." },
        { ".#...#.", ".##.##.", ".#.#.#.", ".#...#.", ".#...#.", ".#...#.", ".#...#.", "......." },
        { "..###..", ".#...#.", ".#.....", "..###..", ".....#.", ".#...#.", "..###..", "......." },
    };
    for (int g = 0; g < 4; g++)
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 7; x++)
                if (G[g][y][x] == '#') { rc(ox + g * 8 + x, oy + y * 2, 1, 2, 255, 255, 255, 255); }
}

// ---- night sky seen through the ceiling opening ----
static void bakeSky(void) {
    const int ox = R3T_SKY_X, oy = R3T_SKY_Y;                   // 32 x 32, repeats
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int n = (int)(h32((uint32_t)(x * 7 + y * 131 + 5)) % 6);
            px(ox + x, oy + y, 22 + n, 12 + n, 52 + n * 2, 255);
        }
    for (int k = 0; k < 14; k++) {
        uint32_t q = h32((uint32_t)(k * 977 + 13));
        int x = (int)(q % 32), y = (int)((q >> 8) % 32);
        int b = 150 + (int)((q >> 16) % 105);
        px(ox + x, oy + y, b, b * 9 / 10, 255, 255);
        if (k % 5 == 0) { px(ox + x + 1, oy + y, b / 2, b / 2, 200, 255); px(ox + x, oy + y + 1, b / 2, b / 2, 200, 255); }
    }
}

// ---- small sprites: white, a 4-point star, a soft dot ----
static void bakeSmall(void) {
    rc(R3T_WHITE_X, R3T_WHITE_Y, 16, 16, 255, 255, 255, 255);
    const int sx = R3T_STAR_X, sy = R3T_STAR_Y;                 // 16 x 16 star, alpha = brightness
    rc(sx, sy, 16, 16, 0, 0, 0, 0);
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 16; j++) {
            float dx = fabsf(i - 7.5f), dy = fabsf(j - 7.5f);
            float arm = (dx < 1.0f ? 1.0f - dy / 8.0f : 0) + (dy < 1.0f ? 1.0f - dx / 8.0f : 0);
            float core = 1.0f - sqrtf(dx * dx + dy * dy) / 3.5f;
            float a = arm > core ? arm : core;
            if (a > 0.05f) px(sx + i, sy + j, 255, 255, 255, (int)(a > 1 ? 255 : a * 255));
        }
}

// ---- soft glow disc (additive halos) and the light shaft gradient ----
static void bakeGlow(void) {
    const int ox = R3T_GLOW_X, oy = R3T_GLOW_Y;                 // 32 x 32
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            float dx = x - 15.5f, dy = y - 15.5f;
            float d = sqrtf(dx * dx + dy * dy) / 16.0f;
            float a = 1.0f - d;
            a = a < 0 ? 0 : a * a;
            px(ox + x, oy + y, 255, 255, 255, (int)(a * 255));
        }
    const int sx = R3T_SHAFT_X, sy = R3T_SHAFT_Y;               // 16 x 64: bright middle, fades to the sides and the floor
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 16; x++) {
            float u = fabsf(x - 7.5f) / 8.0f, v = y / 63.0f;
            float a = (1.0f - u * u) * (0.35f + 0.65f * (1.0f - v)) * (v > 0.9f ? (1.0f - v) * 10.0f : 1.0f);
            px(sx + x, sy + y, 255, 255, 255, (int)(a * 255));
        }
    const int mx = R3T_MIST_X, my = R3T_MIST_Y;                 // 48 x 16 mist puff
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 48; x++) {
            float dx = (x - 23.5f) / 24.0f, dy = (y - 7.5f) / 8.0f;
            float d = dx * dx + dy * dy;
            float a = d < 1 ? (1 - d) * (0.7f + 0.3f * ((h32((uint32_t)(x / 3 * 7 + y / 3 * 13)) % 10) / 10.0f)) : 0;
            px(mx + x, my + y, 255, 255, 255, (int)(a * 255));
        }
}

// ---- purple banner with gold edges and a pointed bottom (drawRebirthRoomBackdrop) ----
static void bakeBanner(void) {
    const int ox = R3T_BANNER_X, oy = R3T_BANNER_Y;             // 32 x 96
    rc(ox, oy, 32, 96, 0, 0, 0, 0);
    rc(ox, oy, 32, 4, 200, 170, 80, 255);                        // gold rod
    rc(ox, oy, 32, 1, 240, 214, 130, 255);
    rc(ox, oy + 3, 32, 1, 150, 120, 50, 255);
    for (int y = 4; y < 96; y++) {
        int inset = y < 84 ? 0 : (y - 84) * 13 / 12;             // pointed bottom
        if (inset > 15) break;
        for (int x = 2 + inset; x < 30 - inset; x++) {
            int fold = (x % 10 == 3) ? -14 : (x % 10 == 7) ? 10 : 0;
            int n = (int)(h32((uint32_t)(x * 17 + y * 29)) % 5) - 2;
            px(ox + x, oy + y, 110 + fold + n, 30 + fold / 3, 140 + fold + n, 255);
        }
        if (y < 84) { rc(ox + 2, oy + y, 2, 1, 200, 170, 80, 255); rc(ox + 28, oy + y, 2, 1, 200, 170, 80, 255); }
        else { px(ox + 2 + inset, oy + y, 200, 170, 80, 255); px(ox + 29 - inset, oy + y, 200, 170, 80, 255); }
    }
    rc(ox + 5, oy + 6, 22, 1, 200, 170, 80, 255);                // gold stitching under the rod
    // the diamond rune is drawn on top, glowing (R3T_DIAMOND)
    const int dx = R3T_DIAMOND_X, dy = R3T_DIAMOND_Y;            // 16 x 32
    rc(dx, dy, 16, 32, 0, 0, 0, 0);
    for (int k = 0; k < 12; k++) {
        int hw = k < 6 ? k + 1 : 12 - k;
        for (int i = -hw; i < hw; i++) {
            bool edge = i == -hw || i == hw - 1;
            px(dx + 8 + i, dy + 4 + k * 2, edge ? 170 : 230, edge ? 90 : 140, 255, 255);
            px(dx + 8 + i, dy + 5 + k * 2, edge ? 170 : 230, edge ? 90 : 140, 255, 255);
        }
    }
    rc(dx + 7, dy + 14, 2, 4, 255, 255, 255, 255);
    rc(dx + 6, dy + 15, 4, 2, 255, 255, 255, 255);
}

// ---- the swirling vortex of the exit portal (rune-ring portal, like the town door) ----
static void bakePortal(void) {
    const int ox = R3T_PORTAL_X, oy = R3T_PORTAL_Y;             // 64 x 64
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            float dx = x - 31.5f, dy = y - 31.5f;
            float r = sqrtf(dx * dx + dy * dy) / 32.0f;
            if (r > 1.0f) { px(ox + x, oy + y, 0, 0, 0, 0); continue; }
            float a = atan2f(dy, dx);
            float s = sinf(a * 3.0f + r * 9.0f);                 // three spiral arms
            float t = (s * 0.5f + 0.5f) * (1.0f - r * 0.55f);
            int lvl = (int)(t * 4.0f);                           // banded, pixel-art steps
            static const unsigned char C[5][3] = { { 30, 10, 54 }, { 70, 24, 120 }, { 120, 50, 190 }, { 180, 110, 250 }, { 235, 200, 255 } };
            if (lvl > 4) lvl = 4;
            if (r < 0.16f) lvl = 4;
            else if (r < 0.26f && lvl < 3) lvl = 3;
            px(ox + x, oy + y, C[lvl][0], C[lvl][1], C[lvl][2], 255);
        }
}

// ---- rune circle on the floor (roomRuneCircle), one quadrant mirrored 4 times ----
// base: the stone lip and dark bands (lit like the floor); glow: the rings + the center star
static void bakeCircle(void) {
    const int bx = R3T_CIRCLE_X, by = R3T_CIRCLE_Y, gx = R3T_CGLOW_X, gy = R3T_CGLOW_Y;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            // quadrant: (0,0) = the center of the circle, (63,63) = the far corner
            float r = sqrtf((x + 0.5f) * (x + 0.5f) + (y + 0.5f) * (y + 0.5f)) / 64.0f;   // 1 = radius
            int br = 0, bg = 0, bb = 0, ba = 0;
            if (r < 0.96f) { br = 30; bg = 14; bb = 48; ba = 255; }                        // dark inlay
            if (r >= 0.86f && r < 0.96f) { br = 54; bg = 22; bb = 86; }                    // stone lip
            if (r >= 0.60f && r < 0.66f) { br = 38; bg = 18; bb = 60; }
            if (r < 0.60f) {
                int n = (int)(h32((uint32_t)(x * 7 + y * 19)) % 5);
                br = 38 + n; bg = 18 + n / 2; bb = 60 + n;
            }
            if (r >= 0.94f && r < 0.96f) { br = 90; bg = 60; bb = 130; }                   // lit rim
            px(bx + x, by + y, br, bg, bb, ba);
            int ga = 0;
            if (r >= 0.80f && r < 0.86f) ga = 255;                                          // outer ring
            if (r >= 0.66f && r < 0.69f) ga = 200;                                          // inner ring
            if (r >= 0.40f && r < 0.42f && ((x + y) / 3) % 2 == 0) ga = 150;                // dotted ring
            // the 4-point star sigil in the middle
            float fx = (x + 0.5f) / 64.0f, fy = (y + 0.5f) / 64.0f;
            if ((fy < 0.035f && fx < 0.30f) || (fx < 0.035f && fy < 0.30f)) ga = 255;
            if (fx + fy < 0.13f) ga = 255;
            if (fx * fx + fy * fy < 0.004f) ga = 255;
            px(gx + x, gy + y, 255, 255, 255, ga);
        }
}

// ---- flames: torch (orange) and brazier (starfire purple), 3 frames each, 16x24 ----
static void bakeFlames(void) {
    for (int set = 0; set < 2; set++)
        for (int f = 0; f < 3; f++) {
            int ox = (set ? R3T_FLAMEP_X : R3T_FLAMEO_X) + f * 16, oy = R3T_FLAMEO_Y;
            rc(ox, oy, 16, 24, 0, 0, 0, 0);
            static const unsigned char O[4][3] = { { 230, 90, 30 }, { 255, 150, 40 }, { 255, 200, 80 }, { 255, 245, 200 } };
            static const unsigned char Q[4][3] = { { 120, 50, 200 }, { 170, 90, 250 }, { 215, 160, 255 }, { 250, 235, 255 } };
            const unsigned char (*C)[3] = set ? Q : O;
            // layered blobs like roomTorch: outer, middle, inner, core (rows from the bottom)
            int lift = f;                                        // the flame flickers taller
            struct { int x, y, w, h, c; } L[5] = {
                { 3, 10 - lift, 10, 13 + lift, 0 }, { 4, 6 - lift * 2, 8, 12, 1 }, { 5, 3 - lift * 2, 6, 10, 2 },
                { 6, 1 - lift * 2 - (f == 1), 4, 6, 2 }, { 6, 15, 4, 6, 3 } };
            for (int i = 0; i < 5; i++) {
                int y0 = L[i].y < 0 ? 0 : L[i].y;
                for (int y = y0; y < L[i].y + L[i].h && y < 24; y++)
                    for (int x = L[i].x; x < L[i].x + L[i].w; x++) {
                        bool corner = (y == y0 || y == L[i].y + L[i].h - 1) && (x == L[i].x || x == L[i].x + L[i].w - 1);
                        if (!corner) px(ox + x, oy + y, C[L[i].c][0], C[L[i].c][1], C[L[i].c][2], 255);
                    }
            }
        }
}

// ---- the guide's robe: deep purple cloth woven with starlight, gold trim (GUIDE_SPR) ----
static void bakeRobe(void) {
    const int ox = R3T_ROBE_X, oy = R3T_ROBE_Y;                 // 32 x 32, repeats; x 14-17 = the gold trim
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            int fold = (x % 8 == 2) ? -18 : (x % 8 == 5) ? 12 : 0;            // 'P' with 'p' fold lines
            int n = (int)(h32((uint32_t)(x * 41 + y * 13 + 9)) % 5) - 2;
            px(ox + x, oy + y, 104 + fold + n, 48 + fold / 2, 156 + fold + n, 255);
        }
    for (int k = 0; k < 18; k++) {                               // woven-in stars
        uint32_t q = h32((uint32_t)(k * 613 + 29));
        int x = (int)(q % 32), y = (int)((q >> 8) % 32);
        if (x >= 12 && x <= 19) continue;
        int b = (q >> 16) % 3;
        px(ox + x, oy + y, b == 0 ? 255 : 206, b == 0 ? 236 : 184, b == 0 ? 255 : 226, 255);
        if (k % 4 == 0) { px(ox + x - 1, oy + y, 160, 120, 210, 255); px(ox + x + 1, oy + y, 160, 120, 210, 255);
                          px(ox + x, oy + (y + 31) % 32, 160, 120, 210, 255); px(ox + x, oy + (y + 1) % 32, 160, 120, 210, 255); }
    }
    for (int y = 0; y < 32; y++) {                               // gold trim down the front ('G')
        rc(ox + 14, oy + y, 4, 1, 226, 186, 90, 255);
        px(ox + 14, oy + y, 255, 222, 140, 255);
        px(ox + 17, oy + y, 170, 130, 50, 255);
        px(ox + 13, oy + y, 60, 26, 92, 255);
        px(ox + 18, oy + y, 60, 26, 92, 255);
    }
    // gold band + ragged dark hem ('G' row, then "kdkdkd", ".k.k.k")
    const int hx = R3T_HEM_X, hy = R3T_HEM_Y;                    // 32 x 16
    rc(hx, hy, 32, 16, 0, 0, 0, 0);
    rc(hx, hy, 32, 5, 226, 186, 90, 255);
    rc(hx, hy, 32, 1, 255, 230, 150, 255);
    rc(hx, hy + 4, 32, 1, 160, 120, 46, 255);
    for (int x = 0; x < 32; x++) {
        int len = (x / 4) % 2 ? 6 : 10;
        for (int y = 5; y < 5 + len; y++) px(hx + x, hy + y, (x / 4) % 2 ? 54 : 16, (x / 4) % 2 ? 22 : 8, (x / 4) % 2 ? 86 : 26, 255);
    }
}

void r3TexBake(uint32_t* pix) {
    P = pix;
    memset(pix, 0, sizeof(uint32_t) * R3_ATLAS * R3_ATLAS);
    bakeWall();
    bakeFloor();
    bakeCarpet();
    bakeFlute();
    bakeStone(R3T_STONE_X, R3T_STONE_Y, 88, 70, 122, 3);         // pillar plinths + capitals
    bakeStone(R3T_DAIS_X, R3T_DAIS_Y, 72, 56, 102, 9);           // the dais
    bakeRunes();
    bakeSky();
    bakeSmall();
    bakeGlow();
    bakeBanner();
    bakePortal();
    bakeCircle();
    bakeFlames();
    bakeRobe();
}

void r3TileUV(int x, int y, int w, int h, float* u0, float* v0, float* u1, float* v1) {
    const float s = 1.0f / R3_ATLAS, in = 0.03f;
    *u0 = (x + in) * s; *u1 = (x + w - in) * s;
    *v0 = 1.0f - (y + in) * s; *v1 = 1.0f - (y + h - in) * s;
}
