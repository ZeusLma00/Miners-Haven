// Boss ores and decorative cave hazards for Miner's Haven. See cavefx.h.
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
//  Cave hazards (decoration only)
// ===================================================================
static void gasCell(float x, float y, int cell, u32 h, int frame) {
    E(x, y, cell - 1, cell - 1, 90, 200, 70, 46);                  // faint green haze
    for (int i = 0; i < 3; i++) {
        int period = 100 + (int)(h % 40);
        float ph = (float)((frame + (int)(h >> 3) + i * period / 3) % period) / period;
        float px = x + cell / 2 + sinf(ph * 6.0f + i * 2.1f) * 3.0f;
        float py = y + cell - 3 - ph * (cell + 6);
        float s = 2.0f + ph * 4.0f;
        int a = (int)(150 * (1.0f - ph));
        E(px - s / 2, py - s / 4, s, s / 2, 150, 235, 110, a);       // little cross-shaped puff
        E(px - s / 4, py - s / 2, s / 2, s, 150, 235, 110, a);
    }
}

static void lavaCell(float x, float y, int cell, u32 h, int frame) {
    int c = cell - 1;
    E(x, y, c, c, 255, 70, 20, 40);                                 // red glow in the pocket
    float lvl = y + c * 0.55f;
    E(x, lvl, c, y + c - lvl, 210, 60, 15, 255);                    // molten pool
    E(x, lvl + 3, c, 2, 240, 110, 25, 255);
    int wave = (frame / 8 + (int)h) % 4;                            // rippling bright surface
    for (int i = 0; i < c; i += 4)
        E(x + i, lvl - (((i / 4) + wave) % 2), 3, 2, 255, 180, 50, 255);
    int bp = 70 + (int)(h % 50);                                    // bubble that rises and pops
    int t = (frame + (int)(h >> 5)) % bp;
    float bx = x + 3 + (h >> 9) % (c - 6);
    if (t < 30) E(bx, y + c - 3 - t * (c - lvl + y - 4) / 30.0f, 2, 2, 255, 230, 120, 255);
    else if (t < 36) { E(bx - 2, lvl - 2, 1, 1, 255, 220, 100, 255); E(bx + 3, lvl - 3, 1, 1, 255, 220, 100, 255); }
}

void drawCaveHazards(int mask, const unsigned char* empty, int cols, int rows,
                     int fieldX, int cell, unsigned seed, int frame) {
    if (!mask) return;
    int fieldW = cols * cell, fieldH = rows * cell;

    // Pockets uncovered while digging
    if (mask & (HAZ_GAS | HAZ_LAVA)) {
        for (int y = 0; y < rows; y++)
            for (int x = 0; x < cols; x++) {
                if (!empty[y * cols + x]) continue;
                u32 h = hsh(seed * 2654435761u ^ (u32)(x * 73856093) ^ (u32)(y * 19349663));
                if (h % 6 != 0) continue;                            // about 1 in 6 dug cells
                bool lava = (mask & HAZ_LAVA) && (!(mask & HAZ_GAS) || ((h >> 4) & 1));
                float px = fieldX + x * cell, py = y * cell;
                if (lava) lavaCell(px, py, cell, h, frame);
                else      gasCell(px, py, cell, h, frame);
            }
    }

    // Side walls
    for (int side = 0; side < 2; side++) {
        float wx0 = side ? fieldX + fieldW : 0;
        float ww = side ? 320 - wx0 : fieldX;
        u32 h = hsh(seed + side * 977u);
        if (mask & HAZ_LAVA) {                                       // lava trickling down the wall
            float lx = wx0 + 8 + h % (int)(ww - 20);
            float top = 20 + (h >> 7) % 90;
            E(lx - 3, top - 3, 10, 6, 255, 90, 30, 60);
            E(lx, top, 4, fieldH - top, 200, 55, 12, 255);
            E(lx + 1, top, 1, fieldH - top, 255, 150, 40, 255);
            for (int k = 0; k < 4; k++) {                            // bright blobs sliding down
                float yy = top + fmodf(frame * 1.3f + k * 37 + (h % 50), fieldH - top);
                E(lx, yy, 4, 4, 255, 200, 70, 255);
            }
            E(lx - 7, fieldH - 6, 18, 6, 220, 70, 15, 255);          // little pool at the bottom
            E(lx - 5, fieldH - 6, 14, 1, 255, 170, 50, 255);
            E(lx - 10, fieldH - 14, 24, 8, 255, 80, 20, 40);
        }
        if (mask & HAZ_GAS) {                                        // vents bubbling green gas
            float vx = wx0 + 10 + (h >> 3) % (int)(ww - 22);
            float vy = 60 + (h >> 11) % 150;
            E(vx - 1, vy, 8, 3, 30, 30, 26, 255);
            E(vx, vy + 1, 6, 1, 70, 120, 50, 255);
            for (int k = 0; k < 4; k++) {
                float ph = (float)((frame + k * 23 + (int)(h % 90)) % 90) / 90.0f;
                float s = 2 + ph * 5;
                E(vx + 3 + sinf(ph * 7 + k) * 4 - s / 2, vy - ph * 46 - s / 2, s, s, 140, 230, 100, (int)(120 * (1 - ph)));
            }
        }
    }

    if (mask & HAZ_CAVEIN) {
        // A small trickle of grit from a crack in the ceiling, all the time
        u32 h = hsh(seed + 4242u);
        float gx = fieldX + 6 + h % (fieldW - 12);
        E(gx - 4, 0, 10, 2, 40, 30, 22, 200);
        for (int k = 0; k < 5; k++) {
            float yy = fmodf(frame * 2.2f + k * 41, (float)fieldH);
            E(gx + ((k * 3) % 4) - 1, yy, 1, 2, 170, 150, 120, 200);
        }
        // Every ~20 seconds the ceiling rumbles: dust and pebbles rain down
        int period = 1200, len = 110;
        int t = (frame + (int)(seed * 97u % period)) % period;
        if (t < len) {
            u32 ev = hsh(seed + (u32)((frame + (int)(seed * 97u % period)) / period) * 31u);
            int a = t < 20 ? t * 6 : (len - t) * 120 / (len - 20);
            E(fieldX, 0, fieldW, 10 + t / 4, 120, 100, 80, a / 2);   // dust cloud at the top
            E(fieldX, 0, fieldW, 4, 150, 130, 100, a);
            for (int k = 0; k < 10; k++) {
                u32 r = hsh(ev + k * 131u);
                int delay = r % 40;
                if (t < delay) continue;
                float tt = (float)(t - delay);
                float rx = fieldX + 4 + r % (fieldW - 10);
                float ry = 0.05f * tt * tt + 1.0f * tt;
                if (ry > fieldH) continue;
                int s = 2 + (r >> 8) % 3;
                int sh = 90 + (r >> 12) % 50;
                E(rx, ry, s, s, sh, sh - 15, sh - 30, 255);
                E(rx, ry, s, 1, sh + 40, sh + 25, sh + 10, 255);
            }
        }
    }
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
