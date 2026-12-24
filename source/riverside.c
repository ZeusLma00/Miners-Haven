// Riverside for Miner's Haven: river + fishing dock, the traveling
// merchant's wagon, and the town weather events. See riverside.h.
#include "riverside.h"
#include <math.h>

static int ambR = 256, ambG = 256, ambB = 256;

static u32 hash32(u32 n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float night(void) { return 1.0f - sceneryDaylight(); }

// lit by the sun/moon
static void R(float x, float y, float w, float h, int r, int g, int b) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r * ambR >> 8, g * ambG >> 8, b * ambB >> 8, 255));
}
// lit, see-through
static void RA(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0) return;
    if (a > 255) a = 255;
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r * ambR >> 8, g * ambG >> 8, b * ambB >> 8, a));
}
// glows on its own
static void E(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0) return;
    if (a > 255) a = 255;
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r, g, b, a));
}
static void glowBox(float cx, float cy, int rad, int r, int g, int b, int a) {
    for (int i = 3; i >= 1; i--) {
        int s = rad * i / 3;
        E(cx - s, cy - s * 3 / 4, s * 2, s * 3 / 2, r, g, b, a / 3);
    }
}

// ===================================================================
//  River colors per world (0 Haven .. 4 Celestial)
// ===================================================================
typedef struct { u8 deep[3], mid[3], top[3], shine[3], mud[3], reed[3], reedTip[3]; } WaterLook;
static const WaterLook WATER[5] = {
    { { 30, 70, 140 },  { 46, 104, 182 }, { 84, 150, 220 }, { 200, 235, 255 }, { 74, 56, 40 },  { 70, 130, 60 },  { 120, 84, 50 } },    // Haven
    { { 60, 10, 18 },   { 104, 22, 32 },  { 150, 46, 50 },  { 255, 150, 120 }, { 64, 30, 30 },  { 110, 40, 40 },  { 60, 24, 24 } },     // Crimson
    { { 50, 100, 150 }, { 90, 150, 200 }, { 160, 210, 240 }, { 255, 255, 255 }, { 100, 110, 132 }, { 200, 220, 240 }, { 150, 170, 200 } }, // Frost
    { { 20, 50, 34 },   { 36, 90, 56 },   { 70, 140, 90 },  { 180, 255, 160 }, { 60, 44, 60 },  { 90, 150, 70 },  { 210, 90, 170 } },   // Fungal
    { { 30, 16, 80 },   { 56, 36, 130 },  { 100, 80, 190 }, { 255, 240, 180 }, { 130, 110, 166 }, { 160, 200, 255 }, { 255, 230, 140 } }, // Celestial
};
static const WaterLook* W = &WATER[0];
static void setWorld(int world) {
    if (world < 0) world = 0;
    if (world > 4) world = 4;
    W = &WATER[world];
    sceneryAmbient(&ambR, &ambG, &ambB);
}
#define C3(c) (c)[0], (c)[1], (c)[2]

// Left bank of the river at height y (it slopes in as it gets deeper)
static float bankX(float y) {
    float t = (y - 190.0f) / 38.0f;
    if (t < 0) t = 0;
    return RIVER_X0 - 4 + t * t * 34.0f;
}

static void drawRiver(int world, int frame) {
    // muddy bank
    for (int y = 188; y < 230; y += 2) {
        float x = bankX((float)y);
        R(x - 6, y, 8, 2, C3(W->mud));
    }
    // water: three depth bands, top to bottom
    for (int y = 190; y < 230; y += 2) {
        float x = bankX((float)y);
        const u8* c = y < 196 ? W->top : y < 212 ? W->mid : W->deep;
        R(x, y, 400 - x, 2, C3(c));
    }
    // moving ripples / shine (the river flows to the right)
    float n = night();
    for (int i = 0; i < 18; i++) {
        u32 h = hash32(i * 7 + 300);
        float y = 192 + (h >> 4) % 34;
        float x = fmodf((h % 400) + frame * (0.25f + (h % 3) * 0.1f), 220.0f) + 190.0f;
        if (x < bankX(y) + 4) continue;
        int w = 4 + h % 8;
        RA(x, y, w, 1, C3(W->shine), 150);
    }
    // moon/sun reflection
    if (n > 0.5f) {
        for (int i = 0; i < 5; i++) {
            float w = 14 - i * 2 + 2 * sinf(frame * 0.05f + i);
            E(330 - w / 2, 194 + i * 6, w, 2, 230, 236, 255, (int)(110 * n));
        }
    }
    // world extras on the water
    if (world == 0 || world == 3) {                      // lily pads
        static const float lx[3] = { 296, 340, 372 };
        for (int i = 0; i < 3; i++) {
            float y = 199 + (i % 2) * 9;
            R(lx[i], y, 10, 3, 52, 120, 56);
            R(lx[i] + 1, y - 1, 8, 1, 70, 150, 70);
            R(lx[i] + 6, y, 2, 1, C3(W->mid));
            if (i == 1) { R(lx[i] + 3, y - 3, 3, 2, world == 3 ? 255 : 250, world == 3 ? 120 : 200, world == 3 ? 200 : 220); }
        }
    } else if (world == 2) {                             // ice floes
        static const float fx[3] = { 284, 330, 368 };
        for (int i = 0; i < 3; i++) {
            float x = fmodf(fx[i] + frame * 0.05f, 180.0f) + 220.0f;
            R(x, 194 + i * 7, 16 - i * 3, 3, 236, 246, 255);
            R(x + 2, 197 + i * 7, 12 - i * 3, 1, 180, 210, 236);
        }
    } else if (world == 4) {                             // stars in the water
        for (int i = 0; i < 12; i++) {
            u32 h = hash32(i * 31 + 9);
            float x = 226 + h % 170, y = 196 + (h >> 8) % 30;
            int p = (frame + i * 23) % 120;
            int a = p < 60 ? p * 4 : (120 - p) * 4;
            E(x, y, 1, 1, 255, 245, 200, a);
        }
    } else if (world == 1) {                             // bubbling
        for (int i = 0; i < 6; i++) {
            u32 h = hash32(i * 17 + 4);
            int p = (frame + i * 37) % 90;
            if (p > 30) continue;
            float x = 236 + h % 150;
            R(x, 192 + (h >> 6) % 20, 3, 2, 200, 70, 70);
        }
    }
}

static void drawDock(void) {
    // posts down into the water
    static const float px[4] = { 180, 214, 238, 258 };
    for (int i = 0; i < 4; i++) {
        R(px[i], 190, 4, 30, 82, 58, 36);
        R(px[i], 190, 1, 30, 104, 76, 48);
    }
    // the water in front of the posts (so they look submerged)
    for (int y = 198; y < 222; y += 2) {
        float x = bankX((float)y);
        RA(x, y, 262 - x, 2, C3(W->mid), 120);
    }
    // deck
    R(174, 186, 90, 5, 150, 108, 66);
    R(174, 186, 90, 1, 186, 140, 90);
    for (int i = 0; i < 9; i++) R(176 + i * 10, 186, 1, 5, 110, 78, 48);
    R(174, 191, 90, 1, 70, 50, 30);
    // a bucket and a crate of bait
    R(178, 179, 8, 7, 90, 96, 110);
    R(178, 179, 8, 1, 130, 140, 160);
    R(188, 180, 10, 6, 140, 100, 60);
    R(188, 180, 10, 1, 170, 126, 80);
}

void drawRiversideBack(int world, int frame) {
    drawOutsideBack(frame);
    setWorld(world);
    drawRiver(world, frame);
    drawDock();
    // "FISHING" sign on a post by the bank
    R(166, 160, 3, 30, 92, 64, 40);
    R(152, 154, 32, 12, 150, 110, 66);
    R(152, 154, 32, 1, 180, 136, 86);
    R(156, 158, 8, 4, 60, 130, 200);       // a fish painted on the sign
    R(164, 159, 3, 2, 60, 130, 200);
    R(173, 158, 6, 4, 230, 200, 80);
}

void drawRiversideFront(int world, int frame) {
    setWorld(world);
    // reeds along the bank (sway a little)
    for (int i = 0; i < 6; i++) {
        float x = RIVER_X0 - 10 + i * 3 + (i > 2 ? 1 : 0);
        int h = 12 + (int)(hash32(i + 77) % 10);
        float sway = sinf(frame * 0.03f + i) * 1.5f;
        R(x, 190 - h, 1, h, C3(W->reed));
        R(x + sway, 190 - h - 4, 2, 5, C3(W->reedTip));
    }
    for (int i = 0; i < 4; i++) {           // cattails at the far side
        float x = 380 + i * 4;
        int h = 16 + i * 3;
        R(x, 196 - h, 1, h, C3(W->reed));
        R(x - 1, 196 - h - 2, 3, 6, C3(W->reedTip));
    }
    drawOutsideParticles(frame);
}

// ===================================================================
//  Traveling merchant: a covered wagon with a lantern and potions
// ===================================================================
void drawMerchantWagon(float x0, int frame, bool here) {
    sceneryAmbient(&ambR, &ambG, &ambB);
    float n = night();
    if (!here) {
        // cold campfire + signpost
        R(x0 + 40, 186, 26, 4, 96, 96, 100);
        for (int i = 0; i < 5; i++) R(x0 + 40 + i * 6, 184, 4, 3, 120, 120, 126);
        R(x0 + 44, 182, 18, 3, 84, 56, 34);
        R(x0 + 48, 180, 10, 2, 60, 40, 26);
        R(x0 + 12, 150, 3, 40, 92, 64, 40);
        R(x0 - 2, 144, 34, 14, 150, 110, 66);
        R(x0 - 2, 144, 34, 1, 180, 136, 86);
        R(x0 + 2, 148, 4, 6, 170, 90, 200);   // a little potion painted on it
        R(x0 + 3, 146, 2, 2, 120, 90, 60);
        R(x0 + 10, 149, 18, 1, 80, 60, 40);
        R(x0 + 10, 152, 14, 1, 80, 60, 40);
        return;
    }
    // ---- wheels ----
    for (int k = 0; k < 2; k++) {
        float cx = x0 + 22 + k * 58;
        R(cx - 8, 174, 16, 16, 70, 48, 30);
        R(cx - 6, 176, 12, 12, 120, 84, 50);
        R(cx - 1, 174, 2, 16, 70, 48, 30);
        R(cx - 8, 181, 16, 2, 70, 48, 30);
        R(cx - 2, 180, 4, 4, 200, 170, 90);
    }
    // ---- wagon body ----
    R(x0 + 6, 150, 96, 26, 128, 70, 110);
    R(x0 + 6, 150, 96, 2, 170, 104, 150);
    R(x0 + 6, 172, 96, 4, 90, 50, 80);
    for (int i = 0; i < 4; i++) R(x0 + 14 + i * 24, 156, 2, 16, 230, 190, 90);   // gold trim
    // open counter window with potions
    R(x0 + 20, 154, 62, 14, 40, 22, 40);
    static const u8 pot[5][3] = { { 255, 210, 60 }, { 120, 230, 255 }, { 120, 255, 140 }, { 255, 110, 200 }, { 255, 150, 60 } };
    for (int i = 0; i < 5; i++) {
        float bx = x0 + 24 + i * 12;
        int pulse = 180 + (int)(75 * sinf(frame * 0.06f + i * 1.7f));
        if (n > 0.2f) E(bx - 2, 158, 9, 9, pot[i][0], pot[i][1], pot[i][2], (int)(60 * n));
        E(bx, 160, 5, 7, pot[i][0], pot[i][1], pot[i][2], pulse);
        E(bx + 1, 158, 3, 2, 200, 190, 170, 255);
        E(bx + 1, 161, 1, 2, 255, 255, 255, 200);
    }
    R(x0 + 18, 168, 66, 3, 170, 120, 70);   // counter board
    // ---- canvas roof (striped arch) ----
    for (int i = 0; i < 6; i++) {
        bool gold = i % 2;
        int r = gold ? 236 : 96, g = gold ? 196 : 52, b = gold ? 90 : 150;
        float x = x0 + 4 + i * 17;
        float lift = (i == 0 || i == 5) ? 6 : (i == 1 || i == 4) ? 2 : 0;
        R(x, 128 + lift, 17, 22 - lift, r, g, b);
    }
    R(x0 + 4, 148, 102, 2, 70, 40, 100);
    for (int i = 0; i < 10; i++) R(x0 + 6 + i * 10, 150, 6, 3, 236, 196, 90);   // fringe
    // ---- hanging lantern ----
    R(x0 + 104, 132, 2, 14, 60, 46, 40);
    R(x0 + 100, 146, 10, 2, 60, 46, 40);
    int flick = (int)(30 * sinf(frame * 0.2f) + 20 * sinf(frame * 0.47f));
    glowBox(x0 + 105, 152, 22, 255, 190, 90, (int)(60 + 90 * n) + flick / 2);
    E(x0 + 102, 148, 6, 8, 255, 220, 120, 255);
    E(x0 + 103, 150, 4, 4, 255, 250, 200, 255);
    // ---- the merchant: hooded cloak, glowing eyes ----
    float mx = x0 + 112;
    int bob = (frame / 40) % 2;
    R(mx, 162 + bob, 14, 28 - bob, 70, 40, 110);
    R(mx + 2, 156 + bob, 10, 8, 80, 48, 124);
    R(mx + 3, 158 + bob, 8, 6, 24, 14, 30);           // face in shadow
    E(mx + 4, 160 + bob, 2, 1, 255, 230, 120, 255);
    E(mx + 8, 160 + bob, 2, 1, 255, 230, 120, 255);
    R(mx - 2, 170 + bob, 4, 3, 80, 48, 124);          // waving arm
    R(mx + 1, 176, 12, 2, 230, 190, 90);              // belt
    R(mx + 2, 188, 4, 2, 40, 26, 30);
    R(mx + 8, 188, 4, 2, 40, 26, 30);
    // a small sparkle above the wagon so it's easy to spot
    int p = frame % 80;
    if (p < 40) {
        int a = p < 20 ? p * 12 : (40 - p) * 12;
        E(x0 + 54, 120, 1, 5, 255, 240, 160, a);
        E(x0 + 52, 122, 5, 1, 255, 240, 160, a);
    }
}

// ===================================================================
//  Fishing rod, line and bobber
// ===================================================================
void drawFishingRod(float playerX, float feetY, float bobX, int state, int frame, bool golden) {
    float hx = playerX + 5, hy = feetY - 11;            // hand
    float tx = playerX + 22, ty = feetY - 32;           // rod tip
    if (state == 3) { tx += 3; ty += 6 + 2 * sinf(frame * 0.5f); }   // bent while reeling
    for (int i = 0; i <= 8; i++) {                      // rod
        float t = i / 8.0f;
        if (golden && i >= 3) E(hx + (tx - hx) * t, hy + (ty - hy) * t, 2, 2, 255, 205, 70, 255);   // Master Angler rod
        else R(hx + (tx - hx) * t, hy + (ty - hy) * t, 2, 2, i < 3 ? 60 : 130, i < 3 ? 40 : 90, i < 3 ? 30 : 50);
    }
    if (state == 0) {                                   // line hanging from the tip
        E(tx + 1, ty, 1, 10, 230, 230, 230, 200);
        R(tx, ty + 10, 3, 3, 230, 60, 50);
        return;
    }
    float by = 192;
    if (state == 1) by += (frame / 20) % 2;
    if (state == 2) by += 3 + (frame / 4) % 2 * 2;      // dips under: a bite!
    if (state == 3) { bobX += 4 * sinf(frame * 0.21f); by += 2; }
    // line: a sagging curve from the tip to the bobber
    int segs = 12;
    for (int i = 0; i < segs; i++) {
        float t = (float)i / segs;
        float x = tx + (bobX - tx) * t;
        float y = ty + (by - ty) * t + (state == 3 ? 0 : 10 * t * (1 - t) * 4 * 0.6f);
        E(x, y, 2, 1, 235, 235, 235, 170);
    }
    if (state != 3 || (frame / 3) % 2) {
        R(bobX - 2, by - 3, 5, 3, 235, 60, 50);
        R(bobX - 2, by, 5, 2, 245, 245, 245);
    }
    if (state == 2 || state == 3) {                     // splash rings
        int r = 4 + (frame % 20) / 3;
        E(bobX - r, by + 2, r * 2, 1, 255, 255, 255, 160);
    }
}

void drawFishIcon(float x, float y, int s, int r, int g, int b, bool faceLeft) {
    // 8 x 5 pixel fish
    static const char* const F[5] = {
        "..###...",
        "#######.",
        ".######o",
        "#######.",
        "..###...",
    };
    for (int ry = 0; ry < 5; ry++)
        for (int cx = 0; cx < 8; cx++) {
            char c = F[ry][faceLeft ? 7 - cx : cx];
            if (c == '.') continue;
            float px = x + cx * s, py = y + ry * s;
            if (c == 'o') E(px, py, s, s, 20, 20, 30, 255);
            else E(px, py, s, s, ry == 1 ? (r + 255) / 2 : r, ry == 1 ? (g + 255) / 2 : g, ry == 1 ? (b + 255) / 2 : b, 255);
        }
    // eye
    E(x + (faceLeft ? 1 : 5) * s, y + 1 * s, s, s, 20, 20, 30, 255);
}

// ===================================================================
//  Town weather events
// ===================================================================
static void drawMeteors(int frame, float s) {
    E(0, 0, 400, 150, 120, 70, 200, (int)(34 * s));                  // violet sky tint
    for (int k = 0; k < 11; k++) {
        int period = 90 + k * 19;
        int cyc = (frame + k * 61) / period, t = (frame + k * 61) % period;
        if (t > 46) continue;
        u32 h = hash32(cyc * 13 + k * 101);
        float sx = 120 + h % 300, sy = 4 + (h >> 9) % 60;
        float vx = -3.4f - (h % 3) * 0.4f, vy = 1.8f + (h >> 4) % 2 * 0.4f;
        float x = sx + vx * t, y = sy + vy * t;
        int a = (int)(255 * s * (t < 36 ? 1.0f : (46 - t) / 10.0f));
        for (int i = 12; i >= 1; i--) {                                // tail
            float tx = x - vx * i * 0.9f, ty = y - vy * i * 0.9f;
            int sz = i < 4 ? 3 : 2;
            E(tx, ty, sz, sz, 255, 140 + i * 8, 60 + i * 12, a * (13 - i) / 15);
        }
        E(x - 2, y - 2, 7, 7, 255, 200, 120, a / 3);                   // glowing head
        E(x - 1, y - 1, 5, 5, 255, 230, 170, a / 2 + 40);
        E(x, y, 3, 3, 255, 255, 240, a);
    }
}

static void drawGoldRush(int frame, float s) {
    E(0, 0, 400, 190, 255, 215, 100, (int)(38 * s));                   // warm golden haze
    for (int i = 0; i < 34; i++) {                                     // falling coins
        u32 h = hash32(i * 53 + 7);
        float sp = 0.5f + (h % 4) * 0.15f;
        float y = fmodf((h >> 7) % 200 + frame * sp, 200.0f) - 8;
        float x = fmodf(h % 400 + 6.0f * sinf(frame * 0.03f + i), 400.0f);
        int spin = ((frame / 6) + i) % 4;                              // coin turning
        int w = spin == 0 ? 4 : spin == 2 ? 1 : 2;
        int a = (int)(250 * s);
        E(x + (4 - w) / 2.0f, y, w, 4, 200, 140, 20, a);               // coin edge
        if (w > 1) E(x + (4 - w) / 2.0f, y, w - 1, 3, 255, 214, 60, a);
        if (w == 4) E(x + 1, y + 1, 1, 1, 255, 250, 210, a);
    }
    for (int i = 0; i < 10; i++) {                                     // glints on the ground
        u32 h = hash32(i * 71 + 3);
        int p = (frame + i * 29) % 70;
        if (p > 24) continue;
        int a = (int)((p < 12 ? p * 20 : (24 - p) * 20) * s);
        float x = h % 400, y = 184 + (h >> 8) % 6;
        E(x, y - 2, 1, 5, 255, 240, 160, a);
        E(x - 2, y, 5, 1, 255, 240, 160, a);
    }
}

// V1.7 Hermes: one sky effect per world event. Same 400-wide overlay and helpers as the meteors/gold rush.
static void drawEmberStorm(int frame, float s) {           // Crimson: embers rise off the ground
    E(0, 0, 400, 150, 200, 60, 30, (int)(24 * s));          // warm sky tint
    for (int k = 0; k < 16; k++) {
        u32 h = hash32(k * 37 + 11);
        float life = 70.0f + (h % 4) * 12.0f;               // each ember lives a bit longer than the last
        int li = (int)life - 8;
        int t = (frame + k * 17) % (int)life;
        if (t > li) continue;                              // brief gap between spark showers
        float x = h % 400, y = 200.0f - t * (1.6f + (h >> 5) % 10 * 0.12f);   // rises, slowing near the top
        if (y < 30.0f) continue;
        float sway = sinf((frame + k * 9) * 0.08f) * 4.0f;
        int a = (int)(255 * s * (t < li ? 1.0f : (li - t) / 8.0f));
        E(x + sway, y, 2, 3, 255, 150, 40, a);             // ember body
        E(x + sway, y, 1, 1, 255, 230, 150, a);            // hot core
    }
}
static void drawAuroraNight(int frame, float s) {          // Frost: green/violet curtains + starry sky
    E(0, 0, 400, 120, 30, 60, 120, (int)(20 * s));          // darker sky
    for (int k = 0; k < 5; k++) {
        float x = 40 + k * 70.0f + sinf(frame * 0.021f + k) * 18.0f;   // curtains sway slowly
        int a = (int)((60 + (k * 37) % 40) * s);
        for (int n = 0; n < 10; n++) {                     // vertical strips tapering downward
            float y = 8.0f + n * (5.5f + (k % 2));
            int w = n < 3 ? 10 : n < 6 ? 7 : 4;
            E(x - w / 2.0f, y, w, 5, 80 + n * 6, 230 - n * 8, 160 + (k % 2) * 90, a);
        }
    }
}
static void drawSporeBloom(int frame, float s) {           // Fungal: slow drifting spores
    E(0, 0, 400, 150, 60, 120, 50, (int)(18 * s));          // sickly green haze
    for (int k = 0; k < 18; k++) {
        u32 h = hash32(k * 53 + 7);
        float x = fmodf(h % 400 + frame * ((h >> 8) % 3 - 1.6f) * 0.7f, 400.0f);   // drifts sideways slowly
        float y = fmodf(((h >> 5) % 200) * 1.0f - frame * (0.5f + (h % 3) * 0.2f), 200.0f);   // floats upward and wraps
        if (x < 0) x += 400;
        if (y < 0) y += 200;
        float sway = sinf(frame * 0.04f + k) * 6.0f;
        int a = (int)((90 + (k * 17) % 60) * s);
        E(x + sway, y, 2, 2, 150, 230, 120, a);             // spore body
        E(x + sway - 1, y - 1, 4, 4, 150, 230, 120, (int)(a / 3));   // soft glow ring
    }
}
static void drawStarfall(int frame, float s) {             // Celestial: pale-blue streaks, steep dives
    E(0, 0, 400, 150, 60, 90, 200, (int)(30 * s));          // cool blue tint
    for (int k = 0; k < 14; k++) {
        int period = 70 + k * 13;                           // staggered launches
        int cyc = (frame + k * 53) / period, t = (frame + k * 53) % period;
        if (t > 40) continue;
        u32 h = hash32(cyc * 17 + k * 97);
        float sx = 60 + h % 340, sy = 2.0f + (h >> 8) % 50;
        float vx = -2.6f - (h % 3) * 0.3f, vy = 2.2f + ((h >> 4) % 3) * 0.4f;
        float x = sx + vx * t, y = sy + vy * t;
        int a = (int)(255 * s * (t < 30 ? 1.0f : (40 - t) / 10.0f));
        for (int n = 8; n >= 1; n--) E(x - vx * n * 0.8f, y - vy * n * 0.8f, 2, 2, 160 + n * 10, 190 + n * 7, 255, a * (9 - n) / 9);
        E(x - 1, y - 1, 4, 4, 230, 240, 255, a / 2 + 60);   // white-blue head
        E(x, y, 2, 2, 255, 255, 255, a);
    }
}
static void drawMarketDay(int frame, float s) {            // Haven: strings of swaying lanterns + warm shimmer
    E(0, 0, 400, 150, 180, 120, 60, (int)(16 * s));         // warm golden tint
    for (int row = 0; row < 2; row++) {                    // two lantern rows near the top of town
        for (int k = 0; k < 9; k++) {
            float x = 18 + k * 46.0f + sinf(frame * 0.035f + k * 1.3f) * 3.0f;   // sway gently
            float y = 12.0f + row * 26.0f + sinf(frame * 0.05f + k) * 2.0f;
            int a = (int)((140 + (k * 31) % 80) * s);
            int r = 255, g = k % 2 ? 170 : 200, b = k % 2 ? 80 : 140;           // alternating warm hues
            E(x - 2.0f, y - 2.0f, 8.0f, 9.0f, 255, 220, 130, (int)(a / 3));     // glow halo
            E(x, y, 4.0f, 5.0f, r, g, b, a);                 // lantern body
            E(x + 1.0f, y - 6.0f, 2.0f, 4.0f, 120, 120, 120, (int)(a / 2));     // hanging string
        }
    }
}

void drawTownWeather(int kind, int frame, float strength) {
    if (strength <= 0.01f) return;
    if (strength > 1) strength = 1;
    if (kind == TOWNWX_METEORS)  drawMeteors(frame, strength);
    else if (kind == TOWNWX_GOLDRUSH) drawGoldRush(frame, strength);
    else switch (kind) {                                                        // V1.7 Hermes: per-world events
    case TOWNWX_EMBER:    drawEmberStorm(frame, strength);   break;
    case TOWNWX_AURORA:   drawAuroraNight(frame, strength);  break;
    case TOWNWX_SPORE:    drawSporeBloom(frame, strength);   break;
    case TOWNWX_STARFALL: drawStarfall(frame, strength);     break;
    default:              drawMarketDay(frame, strength);    break;             // Market Day
    }
}

// For the 3D view: this world's river colors
void riversideWaterColors(int world, u8 deep[3], u8 mid[3], u8 top[3], u8 shine[3]) {
    if (world < 0) world = 0;
    if (world > 4) world = 4;
    const WaterLook* w = &WATER[world];
    for (int i = 0; i < 3; i++) { deep[i] = w->deep[i]; mid[i] = w->mid[i]; top[i] = w->top[i]; shine[i] = w->shine[i]; }
}

