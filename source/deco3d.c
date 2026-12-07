// Each world's extra town decorations (see deco3d.h).
//   Haven:     barrel stack, flower planter, haystack
//   Crimson:   lava rock (glowing cracks), ember brazier, thorn bramble
//   Frost:     snowman, ice crystals (glow at night), snowy rock with icicles
//   Fungal:    glowcap cluster, spotted puffball (both glow at night), mossy stump
//   Celestial: floating crystal shard, star lantern, meteorite with glowing veins
// Atlas: slots 0-2 = the three props (32x32, feet on the bottom row), slots 4-6 =
// their glowing pixels (drawn again on top at full brightness), and the plaza
// medallion (64x64) at (0, 64).
#include "deco3d.h"
#include "mesh3d.h"
#include "places3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static uint32_t* A;
static int slotX, slotY;          // top-left of the slot being painted

static uint32_t C(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 255u;
}
static uint32_t dim(uint32_t c, int pct) { return C((int)(c >> 24) * pct / 100, (int)((c >> 16) & 255) * pct / 100, (int)((c >> 8) & 255) * pct / 100); }
static void P(int x, int y, uint32_t c) {
    if (x < 0 || y < 0 || x >= 32 || y >= 32) return;
    A[(slotY + y) * DECO_ATLAS + slotX + x] = c;
}
static void Rr(int x, int y, int w, int h, uint32_t c) { for (int j = 0; j < h; j++) for (int i = 0; i < w; i++) P(x + i, y + j, c); }
static void Dk(int cx, int cy, int r, uint32_t c) {           // filled disc
    for (int j = -r; j <= r; j++) for (int i = -r; i <= r; i++) if (i * i + j * j <= r * r + r / 2) P(cx + i, cy + j, c);
}
static void slot(int k) { slotX = (k % 4) * 32; slotY = (k / 4) * 32; }
static unsigned hh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
// 1px dark outline around everything painted in the slot (like the 2D sprites' outlines)
static void outline(uint32_t col) {
    static uint32_t tmp[32 * 32];
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) tmp[y * 32 + x] = A[(slotY + y) * DECO_ATLAS + slotX + x];
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++) {
            if (tmp[y * 32 + x] & 255) continue;
            bool n = (x > 0 && (tmp[y * 32 + x - 1] & 255)) || (x < 31 && (tmp[y * 32 + x + 1] & 255)) ||
                     (y > 0 && (tmp[(y - 1) * 32 + x] & 255)) || (y < 31 && (tmp[(y + 1) * 32 + x] & 255));
            if (n) P(x, y, col);
        }
}

// ---------------- Haven ----------------
static void barrel(int x, int y, int w, int h) {                // y = bottom
    uint32_t wood = C(150, 98, 56), dk = C(108, 68, 38), band = C(84, 86, 96);
    for (int j = 0; j < h; j++) {
        int bulge = (j > 1 && j < h - 2) ? 1 : 0;
        Rr(x - bulge, y - j, w + 2 * bulge, 1, wood);
        P(x - bulge, y - j, dk); P(x + w - 1 + bulge, y - j, dk);
        for (int i = 2; i < w; i += 3) P(x + i, y - j, dim(wood, 88));
    }
    Rr(x - 1, y - 2, w + 2, 1, band); Rr(x - 1, y - h + 3, w + 2, 1, band);
    Rr(x, y - h + 1, w, 1, C(186, 132, 80));
}
static void havenProps(void) {
    slot(0);                                                    // barrel stack + crate
    Rr(18, 22, 10, 10, C(170, 118, 64)); Rr(18, 22, 10, 1, C(200, 150, 90));
    for (int k = 0; k < 10; k++) { P(18 + k, 22 + k, C(120, 80, 44)); P(27 - k, 22 + k, C(120, 80, 44)); }
    barrel(6, 31, 9, 13); barrel(9, 18, 9, 12);
    outline(C(46, 30, 20));
    slot(1);                                                    // flower planter
    Rr(4, 24, 24, 8, C(140, 92, 52)); Rr(4, 24, 24, 1, C(186, 132, 80)); Rr(4, 28, 24, 1, C(110, 70, 40));
    static const uint32_t fl[4] = { 0xF05A6EFFu, 0xFADC5AFFu, 0xB478F0FFu, 0xFFFFFFFFu };
    for (int k = 0; k < 9; k++) {
        int fx = 6 + k * 2 + (k & 1), fy = 15 + (int)(hh(k + 3) % 6);
        for (int j = fy; j < 24; j++) P(fx, j, C(60, 130, 52));
        P(fx - 1, fy + 3, C(84, 158, 66)); P(fx + 1, fy + 5, C(84, 158, 66));
        uint32_t c = fl[k % 4];
        P(fx, fy - 1, c); P(fx - 1, fy, c); P(fx + 1, fy, c); P(fx, fy + 1, c); P(fx, fy, C(255, 230, 120));
    }
    outline(C(46, 30, 20));
    slot(2);                                                    // haystack
    for (int j = 0; j < 16; j++) {
        int hw = j < 12 ? 12 : 12 - (j - 11) * 2;
        for (int i = -hw; i < hw; i++) {
            uint32_t c = ((i + j * 3) % 5 == 0) ? C(196, 156, 60) : (hh(i * 7 + j * 31) % 4 == 0 ? C(250, 220, 120) : C(226, 190, 86));
            P(16 + i, 31 - j, c);
        }
    }
    for (int k = 0; k < 6; k++) P(6 + k * 4, 13 + (k & 1), C(240, 210, 110));
    Rr(23, 6, 1, 20, C(130, 90, 50)); Rr(21, 5, 5, 1, C(150, 150, 160)); P(21, 4, C(150, 150, 160)); P(23, 4, C(150, 150, 160)); P(25, 4, C(150, 150, 160));
    outline(C(70, 50, 20));
}

// ---------------- Crimson ----------------
static void crimsonProps(void) {
    slot(0);                                                    // lava rock
    for (int j = 0; j < 14; j++) { int hw = 13 - j * j / 18; Rr(16 - hw, 31 - j, hw * 2, 1, j < 4 ? C(40, 24, 28) : C(56, 32, 36)); }
    Rr(8, 19, 6, 2, C(80, 50, 54)); Rr(17, 18, 5, 1, C(80, 50, 54));
    outline(C(20, 10, 12));
    slot(4);
    for (int k = 0; k < 3; k++) { int x = 9 + k * 6, y = 29; for (int s = 0; s < 8; s++) { P(x, y, C(255, 120 + s * 12, 40)); x += (hh(k * 9 + s) % 3) - 1; y--; } }
    slot(1);                                                    // ember brazier
    Rr(10, 22, 1, 10, C(60, 56, 64)); Rr(21, 22, 1, 10, C(60, 56, 64)); Rr(15, 22, 2, 10, C(50, 46, 54));
    Rr(7, 19, 18, 3, C(84, 80, 92)); Rr(8, 22, 16, 1, C(60, 56, 64)); Rr(7, 19, 18, 1, C(130, 124, 140));
    outline(C(22, 16, 20));
    slot(5);
    for (int j = 0; j < 12; j++) {
        int hw = 7 - j / 2 + (int)(hh(j) % 2);
        for (int i = -hw; i <= hw; i++) P(16 + i + (j > 6 ? (int)(hh(j * 3) % 3) - 1 : 0), 18 - j,
                                       abs(i) < hw / 2 ? C(255, 240, 150) : abs(i) < hw ? C(255, 170, 50) : C(240, 90, 30));
    }
    slot(2);                                                    // thorn bramble
    for (int k = 0; k < 7; k++) {
        float a = -2.6f + k * 0.37f;
        float x = 16, y = 31;
        for (int s = 0; s < 14; s++) {
            P((int)x, (int)y, C(110, 26, 36)); P((int)x + 1, (int)y, C(140, 34, 44));
            if (s % 4 == 2) { P((int)x + 2, (int)y - 1, C(220, 200, 190)); }
            x += cosf(a) * 1.0f; y += sinf(a) * 1.0f; a += 0.06f * (k < 3 ? -1 : 1);
        }
    }
    for (int k = 0; k < 4; k++) Dk(9 + k * 5, 18 + (k & 1) * 3, 1, C(255, 70, 80));   // red berries
    outline(C(30, 8, 12));
}

// ---------------- Frost ----------------
static void frostProps(void) {
    slot(0);                                                    // snowman
    Dk(16, 25, 6, C(240, 246, 255)); Dk(16, 15, 4, C(246, 250, 255)); Dk(16, 8, 3, C(255, 255, 255));
    for (int j = 0; j < 32; j++) for (int i = 0; i < 32; i++) { uint32_t c = A[(slotY + j) * DECO_ATLAS + slotX + i]; if ((c & 255) && i > 17 && j > 4) P(i, j, C(200, 214, 236)); }
    Rr(13, 2, 7, 1, C(40, 40, 50)); Rr(14, 0, 5, 2, C(40, 40, 50));                  // hat
    P(15, 7, C(30, 30, 40)); P(17, 7, C(30, 30, 40)); Rr(17, 9, 3, 1, C(240, 140, 50));   // eyes, carrot
    Rr(12, 11, 9, 2, C(210, 60, 60)); Rr(18, 13, 2, 4, C(210, 60, 60));             // scarf
    P(16, 15, C(40, 40, 50)); P(16, 17, C(40, 40, 50)); P(16, 22, C(40, 40, 50));
    for (int k = 0; k < 5; k++) { P(10 - k, 14 - k / 2, C(110, 76, 46)); P(22 + k, 14 - k / 2, C(110, 76, 46)); }
    outline(C(70, 84, 110));
    slot(1);                                                    // ice crystals
    static const int cr[4][3] = { { 16, 18, 3 }, { 10, 11, 2 }, { 22, 12, 2 }, { 6, 7, 2 } };
    for (int k = 0; k < 4; k++) {
        int x = cr[k][0], h = cr[k][1], w = cr[k][2];
        for (int j = 0; j < h; j++) { int ww = j > h - w - 1 ? h - j : w; Rr(x - ww, 31 - j, ww * 2 + 1, 1, C(150, 220, 250)); P(x - ww, 31 - j, C(230, 250, 255)); P(x + ww, 31 - j, C(80, 150, 210)); }
    }
    outline(C(40, 80, 130));
    slot(5);
    for (int k = 0; k < 4; k++) { int x = cr[k][0], h = cr[k][1]; for (int j = 3; j < h - 2; j++) P(x, 31 - j, C(220, 250, 255)); }
    slot(2);                                                    // snowy rock with icicles
    for (int j = 0; j < 12; j++) { int hw = 12 - j * j / 14; Rr(16 - hw, 31 - j, hw * 2, 1, C(112, 122, 142)); Rr(16 - hw, 31 - j, 3, 1, C(140, 150, 170)); }
    for (int j = 9; j < 15; j++) { int hw = 13 - (j - 9) * 2; Rr(16 - hw + 1, 31 - j, hw * 2 - 2, 1, C(244, 250, 255)); }
    for (int k = 0; k < 5; k++) { int x = 8 + k * 4; for (int j = 0; j < 3 + (k & 1) * 2; j++) P(x, 23 + j, C(200, 236, 255)); }
    outline(C(60, 70, 96));
}

// ---------------- Fungal ----------------
static void shroom(int x, int y, int r, int stem, uint32_t cap) {
    Rr(x - 1, y - stem, 3, stem, C(226, 214, 186));
    for (int j = 0; j <= r; j++) { int hw = (int)sqrtf((float)(r * r - j * j)) + 1; Rr(x - hw, y - stem - j, hw * 2, 1, j == r ? dim(cap, 120) : cap); }
    Rr(x - r - 1, y - stem, r * 2 + 2, 1, dim(cap, 70));
}
static void fungalProps(void) {
    slot(0);                                                    // glowcap cluster
    shroom(10, 31, 5, 6, C(120, 230, 200)); shroom(20, 31, 6, 10, C(250, 200, 110)); shroom(27, 31, 3, 4, C(220, 120, 230)); shroom(4, 31, 2, 3, C(120, 230, 200));
    outline(C(30, 24, 40));
    slot(4);
    static const int g[4][3] = { { 10, 19, 5 }, { 20, 14, 6 }, { 27, 24, 3 }, { 4, 26, 2 } };
    for (int k = 0; k < 4; k++) for (int s = 0; s < 3; s++) P(g[k][0] - g[k][2] / 2 + s * (g[k][2] / 2 + 1), g[k][1] - 2 - (s & 1), C(255, 255, 210));
    slot(1);                                                    // puffball
    Dk(16, 21, 9, C(196, 166, 220)); Rr(7, 30, 18, 2, C(150, 120, 170));
    for (int j = 0; j < 32; j++) for (int i = 0; i < 32; i++) { uint32_t c = A[(slotY + j) * DECO_ATLAS + slotX + i]; if ((c & 255) && (i - 12) * (i - 12) + (j - 16) * (j - 16) < 10) P(i, j, C(230, 210, 245)); }
    outline(C(50, 30, 60));
    slot(5);
    static const int sp[6][2] = { { 12, 22 }, { 18, 15 }, { 21, 24 }, { 14, 27 }, { 9, 18 }, { 23, 19 } };
    for (int k = 0; k < 6; k++) { P(sp[k][0], sp[k][1], C(170, 255, 140)); P(sp[k][0] + 1, sp[k][1], C(120, 230, 110)); }
    slot(2);                                                    // mossy stump
    Rr(8, 20, 16, 12, C(110, 80, 70)); Rr(6, 29, 20, 3, C(96, 70, 62));
    for (int i = 8; i < 24; i += 3) Rr(i, 21, 1, 9, C(88, 62, 56));
    Rr(8, 18, 16, 3, C(176, 140, 110)); Rr(11, 19, 10, 1, C(140, 108, 84));
    for (int k = 0; k < 14; k++) P(7 + (int)(hh(k) % 18), 17 + (int)(hh(k + 40) % 5), C(84, 170, 96));
    Rr(7, 17, 6, 2, C(70, 150, 90)); Rr(18, 16, 6, 2, C(70, 150, 90));
    outline(C(36, 26, 26));
}

// ---------------- Celestial ----------------
static void celestialProps(void) {
    slot(0);                                                    // floating crystal shard (drawn hovering, see deco3dBuild)
    for (int j = 0; j < 22; j++) { int hw = j < 8 ? j / 2 + 1 : (22 - j) / 3 + 1; Rr(16 - hw, 4 + j, hw * 2, 1, C(170, 130, 255)); P(16 - hw, 4 + j, C(236, 210, 255)); P(15 + hw, 4 + j, C(100, 60, 190)); }
    outline(C(50, 26, 100));
    slot(4);
    for (int j = 6; j < 20; j++) P(16, 4 + j, C(250, 240, 255));
    slot(1);                                                    // star lantern on a post
    Rr(15, 12, 2, 20, C(90, 80, 130)); Rr(12, 30, 8, 2, C(110, 100, 150)); Rr(11, 3, 10, 1, C(255, 230, 140));
    Rr(12, 4, 8, 8, C(60, 50, 100)); Rr(11, 12, 10, 1, C(255, 230, 140));
    outline(C(30, 20, 60));
    slot(5);
    Rr(13, 5, 6, 6, C(255, 240, 180)); P(16, 2, C(255, 250, 220)); P(16, 1, C(255, 250, 220)); P(15, 7, C(255, 255, 255)); P(16, 8, C(255, 255, 255));
    slot(2);                                                    // meteorite
    for (int j = 0; j < 13; j++) { int hw = 11 - j * j / 16; Rr(16 - hw, 31 - j, hw * 2, 1, C(54, 46, 78)); }
    Rr(9, 21, 4, 2, C(84, 72, 120)); Rr(18, 20, 3, 1, C(84, 72, 120));
    outline(C(20, 14, 34));
    slot(6);
    for (int k = 0; k < 3; k++) { int x = 10 + k * 6, y = 30; for (int s = 0; s < 7; s++) { P(x, y, C(255, 220 - s * 8, 255)); x += (hh(k * 5 + s + 70) % 3) - 1; y--; } }
    P(12, 22, C(255, 255, 220)); P(21, 25, C(255, 255, 220));
}

// ---------------- plaza medallion ----------------
static void medallion(int world) {
    static const uint8_t ore[5][3] = { { 240, 200, 60 }, { 214, 44, 60 }, { 110, 200, 245 }, { 120, 210, 90 }, { 170, 120, 255 } };
    const uint8_t* o = ore[world < 0 || world > 4 ? 0 : world];
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            float dx = x - 31.5f, dy = y - 31.5f, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
            uint32_t c = 0;
            if (d < 31.5f) {
                unsigned h = hh(x * 13 + y * 71);
                if (d > 28.5f) c = C(60, 54, 58);                                         // outer ring
                else if (d > 25.5f) c = ((int)((a + 3.1416f) * 10) & 1) ? C(196, 188, 176) : C(150, 144, 136);   // ring of pale stones
                else if (d > 24.5f) c = C(60, 54, 58);
                else c = (h % 5 == 0) ? C(112, 106, 104) : C(128, 122, 118);              // field
                // eight-point star in the world's ore colour
                float k = fabsf(cosf(a * 4)), k2 = fabsf(cosf(a * 4 + 0.785f));
                float r1 = 4 + 19 * powf(k, 6), r2 = 4 + 11 * powf(k2, 6);
                if (d < r1 || d < r2) {
                    bool hi = (d < r1 ? sinf(a * 8) : cosf(a * 8)) > 0;
                    c = d < r1 ? C(o[0] * (hi ? 105 : 80) / 100, o[1] * (hi ? 105 : 80) / 100, o[2] * (hi ? 105 : 80) / 100)
                               : C(220, 214, 200);
                }
                if (d < 4.5f) c = C(60, 54, 58);
                if (d < 3.0f) c = C(o[0], o[1], o[2]);
                if ((h & 7) == 0 && d < 28.5f) c = dim(c, 90);
            }
            A[(64 + y) * DECO_ATLAS + x] = c;
        }
}

void deco3dBake(int world, uint32_t* pix) {
    A = pix;
    memset(pix, 0, sizeof(uint32_t) * DECO_ATLAS * DECO_ATLAS);
    switch (world) {
    case 1:  crimsonProps(); break;
    case 2:  frostProps(); break;
    case 3:  fungalProps(); break;
    case 4:  celestialProps(); break;
    default: havenProps(); break;
    }
    medallion(world);
}

// ---------------- placement ----------------
typedef struct { float x, z; int slot; float scale; } Deco;
static const Deco SPOTS[] = {
    { -6.5f, 1.1f, 0, 1.1f }, { -4.3f, 0.9f, 2, 0.9f }, { 5.2f, 1.0f, 1, 1.0f }, { 7.6f, 1.2f, 0, 0.95f },
    { -13.5f, 1.4f, 2, 1.1f }, { 15.5f, 1.6f, 1, 1.0f }, { -11.4f, 4.4f, 0, 1.0f }, { 11.6f, 4.3f, 2, 0.95f },
    { -10.3f, 12.4f, 1, 0.9f }, { -10.3f, 21.9f, 2, 0.9f }, { 10.7f, 11.6f, 0, 0.9f }, { 10.7f, 21.0f, 2, 0.9f },
    { -5.5f, 37.6f, 2, 1.0f }, { 5.0f, 37.8f, 1, 0.95f }, { 18.0f, 11.3f, 0, 1.0f }, { 17.6f, 17.4f, 2, 1.0f },
};
#define NUM_SPOTS_D ((int)(sizeof SPOTS / sizeof SPOTS[0]))

// which glow slot a prop has, and whether it glows by day too
static int glowSlot(int world, int slot, bool* always) {
    *always = false;
    switch (world) {
    case 1: if (slot == 0 || slot == 1) { *always = true; return slot + 4; } return -1;
    case 2: return slot == 1 ? 5 : -1;
    case 3: return slot <= 1 ? slot + 4 : -1;
    case 4: *always = slot == 1 ? false : true; return slot + 4;
    default: return -1;
    }
}

static void quad(const float o[3], const float U[3], const float V[3], int px, int py, int w, int h, const float col[3]) {
    float p[4][3], uv[4][2], c[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    float u0 = (px + 0.02f) / DECO_ATLAS, u1 = (px + w - 0.02f) / DECO_ATLAS;
    float v0 = 1.0f - (py + 0.02f) / DECO_ATLAS, v1 = 1.0f - (py + h - 0.02f) / DECO_ATLAS;
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0; uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    for (int k = 0; k < 4; k++) { c[k][0] = col[0]; c[k][1] = col[1]; c[k][2] = col[2]; }
    meshQuadC(TEX_DECO, p, uv, c);
}

static bool spotUsable(int i) { return !places3dKeepClear(SPOTS[i].x, SPOTS[i].z); }

void deco3dBuild(const C3State* s, float camRX, float camRZ) {
    float lit[3] = { s->outside[0], s->outside[1], s->outside[2] };
    // the medallion in the middle of the plaza
    {
        float o[3] = { -3.0f, 0.035f, 15.0f }, U[3] = { 6.0f, 0, 0 }, V[3] = { 0, 0, 6.0f };
        quad(o, U, V, 0, 64, 64, 64, lit);
    }
    float night = s->night ? 1.0f : 0.0f;
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        const Deco* d = &SPOTS[i];
        if (!spotUsable(i)) continue;
        float w = 32.0f * PX_TO_UNIT * d->scale, y = 0.0f;
        if (s->cave == 4 && d->slot == 0) y = 0.5f + 0.15f * sinf(s->frame * 0.05f + i);   // the shard hovers
        float o[3] = { d->x - camRX * w * 0.5f, y + w, d->z - camRZ * w * 0.5f };
        float U[3] = { camRX * w, 0, camRZ * w }, V[3] = { 0, -w, 0 };
        quad(o, U, V, (d->slot % 4) * 32, (d->slot / 4) * 32, 32, 32, lit);
        bool always;
        int gs = glowSlot(s->cave, d->slot, &always);
        if (gs < 0 || (!always && night < 0.5f)) continue;
        float fl = 1.05f + 0.15f * sinf(s->frame * (s->cave == 1 && d->slot == 1 ? 0.3f : 0.06f) + i * 1.7f);
        float g[3] = { fl, fl, fl };
        // a hair toward the camera so it wins the depth test (the camera's forward is right x up)
        float fx = camRZ * 0.02f, fz = -camRX * 0.02f;
        float o2[3] = { o[0] - fx, o[1], o[2] - fz };
        quad(o2, U, V, (gs % 4) * 32, (gs / 4) * 32, 32, 32, g);
    }
}

bool deco3dSolid(int world, float x, float z) {
    (void)world;
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        float r = 0.45f * SPOTS[i].scale, dx = x - SPOTS[i].x, dz = z - SPOTS[i].z;
        if (dx * dx + dz * dz < r * r && spotUsable(i)) return true;
    }
    return false;
}
