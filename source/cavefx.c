// Boss ores for Miner's Haven. See cavefx.h. (The decorative cave hazards were removed Dec 10.)
// Like scenery.c, everything is plain rectangles (chunky pixel art).
#include "cavefx.h"
#include <math.h>

static u32 hsh(u32 n) {
    n = (n << 13) ^ n;
    n = n * (n * n * 15731u + 789221u) + 1376312589u;
    n ^= n >> 13; n *= 0x5bd1e995u; n ^= n >> 15;     // extra mixing so low bits are random too
    return n & 0x7fffffffu;
}
static int clampc(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void E(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0 || w <= 0 || h <= 0) return;
    if (a > 255) a = 255;
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(clampc(r), clampc(g), clampc(b), a));
}

// ===================================================================
//  Boss ore: one giant chunk of rock packed with crystals
// ===================================================================
void drawBossOre(float cx, float cy, float size, int r, int g, int b,
                 float hpFrac, int frame, int hitFlash) {
    if (hpFrac < 0) hpFrac = 0;
    if (hpFrac > 1) hpFrac = 1;
    float p = size / 32.0f;                              // one "art pixel"
    if (hitFlash > 0) { cx += ((frame & 1) ? 1 : -1) * p * 0.5f * (hitFlash > 3 ? 2 : 1); }
    float x0 = cx - size / 2, y0 = cy - size / 2;

    // Pulsing aura in the ore's color
    float pulse = 0.5f + 0.5f * sinf(frame * 0.07f);
    for (int i = 3; i >= 1; i--) {
        float grow = p * (2 + i * 2) * (0.8f + 0.2f * pulse);
        E(x0 - grow, y0 - grow, size + grow * 2, size + grow * 2, r, g, b, (int)(16 + 10 * pulse));
    }
    E(x0 + p * 2, y0 + size - p, size - p * 4, p * 3, 0, 0, 0, 120);     // shadow

    // Rock body with beveled corners, drawn in rows of one art pixel
    int rr = (r + 70 * 3) / 4 * 70 / 100, rg = (g + 64 * 3) / 4 * 70 / 100, rb = (b + 60 * 3) / 4 * 70 / 100;
    for (int row = 0; row < 32; row++) {
        int edge = row < 32 - row ? row : 31 - row;
        int inset = 6 - edge; if (inset < 0) inset = 0;
        float y = y0 + row * p;
        float wpx = (32 - inset * 2) * p;
        float sh = row < 10 ? 1.25f : row > 24 ? 0.75f : 1.0f;              // lit from the top
        E(x0 + inset * p, y, wpx, p + 0.5f, (int)(rr * sh), (int)(rg * sh), (int)(rb * sh), 255);
        E(x0 + inset * p, y, p, p + 0.5f, rr * 3 / 2, rg * 3 / 2, rb * 3 / 2, 255);             // left rim light
        E(x0 + (32 - inset - 1) * p, y, p, p + 0.5f, rr / 2, rg / 2, rb / 2, 255);              // right rim shade
    }
    E(x0 + 6 * p, y0, 20 * p, p, rr * 7 / 4, rg * 7 / 4, rb * 7 / 4, 255);                     // top edge highlight
    E(x0 + 6 * p, y0 + 31 * p, 20 * p, p, rr / 2, rg / 2, rb / 2, 255);

    // Crystals poking out (fixed layout, art-pixel coords)
    static const signed char CRY[][3] = {   // x, y, size
        { 13, 11, 5 }, { 6, 8, 3 }, { 22, 7, 3 }, { 8, 20, 4 }, { 21, 19, 4 },
        { 15, 24, 2 }, { 25, 13, 2 }, { 5, 14, 2 }, { 17, 4, 2 }, { 11, 27, 2 },
    };
    for (unsigned i = 0; i < sizeof(CRY) / sizeof(CRY[0]); i++) {
        float gx = x0 + CRY[i][0] * p, gy = y0 + CRY[i][1] * p;
        int s = CRY[i][2];
        for (int k = 0; k < s; k++) {                                         // diamond made of rows
            float w = (k + 1) * 2 * p;
            E(gx - w / 2 + p, gy + k * p, w, p, r, g, b, 255);
            E(gx - w / 2 + p, gy + (2 * s - 1 - k) * p, w, p, r * 3 / 4, g * 3 / 4, b * 3 / 4, 255);
        }
        E(gx, gy + p, p, p * (s > 2 ? 2 : 1), clampc(r + 90), clampc(g + 90), clampc(b + 90), 255);   // glint
        int tw = (frame / 6 + i * 7) % 40;                                    // twinkle
        if (tw < 4) {
            float s2 = (tw < 2 ? tw + 1 : 4 - tw) * p;
            E(gx + p / 2 - s2, gy + p / 2, s2 * 2 + p, p * 0.5f, 255, 255, 255, 230);
            E(gx + p / 2, gy + p / 2 - s2, p * 0.5f, s2 * 2 + p, 255, 255, 255, 230);
        }
    }

    // Cracks spread as it loses health
    static const signed char CRK[8][2] = { {16, 0}, {31, 12}, {3, 26}, {27, 30}, {0, 9}, {20, 31}, {31, 22}, {9, 1} };
    int cracks = (int)((1.0f - hpFrac) * 9.0f);
    for (int c = 0; c < cracks && c < 8; c++) {
        int x = CRK[c][0], y = CRK[c][1];
        int len = 6 + (int)((1.0f - hpFrac) * 6);
        for (int s = 0; s < len; s++) {
            u32 h = hsh(c * 1000u + s);
            x += (x < 16 ? 1 : -1) * (int)(h % 2);
            y += (y < 16 ? 1 : -1) * (int)((h >> 3) % 2 + (h % 2 == 0));
            if (x < 1 || x > 30 || y < 1 || y > 30) break;
            E(x0 + x * p, y0 + y * p, p, p, 18, 14, 12, 255);
            if (hpFrac < 0.3f) E(x0 + x * p, y0 + y * p, p * 0.5f, p * 0.5f, r, g, b, 200);   // glowing from inside
        }
    }

    if (hitFlash > 0) {                                  // white flash, skipping the cut corners
        E(x0 + 6 * p, y0, size - 12 * p, size, 255, 255, 255, hitFlash * 14);
        E(x0, y0 + 6 * p, 6 * p, size - 12 * p, 255, 255, 255, hitFlash * 14);
        E(x0 + size - 6 * p, y0 + 6 * p, 6 * p, size - 12 * p, 255, 255, 255, hitFlash * 14);
    }
}
