// The Trophy Walk: see trophy3d.h.
#include "trophy3d.h"
#include "mesh3d.h"
#include "vox3d.h"
#include "tex3d.h"
#include "c3parts.h"
#include "wardrobe3d.h"
#include "pets3d.h"
#include "fishart.h"
#include "keyart.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265f
#endif
#define TV (1.0f / 28.0f)               // one voxel
#define FACE45 0.7854f

// ===================================================================
//  Where they stand: two rows of four on the way to the hall's steps, turned to face you as you walk up
// ===================================================================
static const float SPOT[TROPHY_SLOTS][3] = {      // x, z, yaw (0 = facing north, away from the hall)
    { 6.7f, 35.9f, -FACE45 }, { 6.7f, 34.3f, -FACE45 }, { 6.7f, 32.7f, -FACE45 }, { 6.7f, 31.1f, -FACE45 },
    { 14.3f, 35.9f, FACE45 }, { 14.3f, 34.3f, FACE45 }, { 14.3f, 32.7f, FACE45 }, { 14.3f, 31.1f, FACE45 },
};
#define PED_H   (20 * TV)               // the top of the cushion
#define SPIN    720                     // frames for one slow turn (12 s)
#define BOB     240                     // ...and for one float up and down
#define PED_R   0.40f                   // what you bump into

bool trophy3dSolid(float x, float z) {
    if (x < 6.0f || x > 15.0f || z < 30.5f || z > 36.5f) return false;
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        float dx = x - SPOT[i][0], dz = z - SPOT[i][1];
        if (dx * dx + dz * dz < PED_R * PED_R) return true;
    }
    return false;
}
int trophy3dNear(float x, float z, float dist) {
    int best = -1;
    float bd = dist * dist;
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        float dx = x - SPOT[i][0], dz = z - SPOT[i][1], d = dx * dx + dz * dz;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}
void trophy3dCamera(int slot, float eye[3], float target[3]) {
    if (slot < 0 || slot >= TROPHY_SLOTS) slot = 0;
    const float* p = SPOT[slot];
    float fx = -sinf(p[2]), fz = -cosf(p[2]);
    target[0] = p[0]; target[1] = 1.06f; target[2] = p[1];
    eye[0] = p[0] + fx * 1.9f; eye[1] = 1.45f; eye[2] = p[1] + fz * 1.9f;
}

// ===================================================================
//  Building kit
// ===================================================================
typedef struct { VoxQuad* quads; VoxMesh mesh; int q[3], n[3]; VoxCol pal[W3_PAL]; bool turned; float up, side; } TModel;   // turned: a tool, lies along z; up / side: puts its foot on the cushion, its middle over it
#define SCRATCH 3500                    // quads while building, then kept in an exact-size copy
static VoxQuad* scratch;
static TModel* CUR;
static int nPal, gw, gh, gd;

static unsigned th(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static int col(int r, int g, int b, int glow) {
    if (nPal >= W3_PAL) return 1;
    VoxCol* c = &CUR->pal[nPal];
    c->r = (unsigned char)(r > 255 ? 255 : r); c->g = (unsigned char)(g > 255 ? 255 : g); c->b = (unsigned char)(b > 255 ? 255 : b); c->glow = (unsigned char)glow;
    return nPal++;
}
static void begin(int w, int h, int d) { gw = w; gh = h; gd = d; voxBegin(w, h, d); }
static void start(TModel* m) {
    CUR = m; nPal = 1;
    memset(m, 0, sizeof *m);
    scratch = (VoxQuad*)malloc(sizeof(VoxQuad) * SCRATCH);
    m->mesh.q = scratch; m->mesh.cap = scratch ? SCRATCH : 0;
}
// three detail levels, then an exact-size copy
static void finish(void) {
    int w = gw, h = gh, d = gd;
    for (int lod = 0; lod < 3; lod++) {
        if (lod) voxHalve(&w, &h, &d);
        CUR->q[lod] = CUR->mesh.n;
        CUR->n[lod] = voxMesh(&CUR->mesh, -gw * 0.5f, 0, -gd * 0.5f, (float)(1 << lod));
    }
}
static bool keep(void) {
    int n = CUR->mesh.n;
    CUR->quads = n ? (VoxQuad*)malloc(sizeof(VoxQuad) * n) : NULL;
    if (CUR->quads) memcpy(CUR->quads, scratch, sizeof(VoxQuad) * n);
    else CUR->mesh.n = n = 0;                                                  // out of memory: it isn't drawn
    CUR->mesh.q = CUR->quads; CUR->mesh.cap = n;
    free(scratch); scratch = NULL;
    return n > 0;
}
// recolors the voxel you'd see from the front (-z) at (x, y); out = 1: sets one in front of it instead
static void front(int x, int y, int c, int out) {
    for (int z = 0; z < gd; z++) if (voxGet(x, y, z)) { voxSet(x, y, z - out, c); return; }
}
static int topOf(int x, int z) { for (int y = gh - 1; y >= 0; y--) if (voxGet(x, y, z)) return y; return -1; }

// ---- the pedestal: stepped marble foot, fluted column between gold bands, velvet cushion with tassels ----
static TModel ped;
static bool pedBuilt;
static void buildPedestal(void) {
    start(&ped);
    int m = col(232, 228, 220, 0), mHi = col(250, 247, 240, 0), mDk = col(188, 182, 178, 0), mSh = col(150, 144, 146, 0);
    int gold = col(236, 188, 70, 0), goldHi = col(255, 228, 130, 0), vel = col(164, 34, 52, 0), velHi = col(204, 62, 74, 0), dark = col(70, 52, 44, 0);
    begin(24, 21, 24);
    voxBox(0, 0, 0, 24, 1, 24, mSh); voxBox(0, 1, 0, 24, 2, 24, m);           // foot: two steps
    voxBox(2, 2, 2, 22, 4, 22, m); voxBox(2, 3, 2, 22, 4, 22, mHi);
    voxBox(4, 4, 4, 20, 5, 20, gold);                                          // gold band
    for (int y = 5; y < 14; y++) for (int z = 4; z < 20; z++) for (int x = 4; x < 20; x++) {   // column: cut corners, a flute on each edge of the faces
        int ex = x < 12 ? x - 4 : 19 - x, ez = z < 12 ? z - 4 : 19 - z;
        if (ex + ez < 3) continue;
        bool face = ex == 0 || ez == 0;
        int run = ex == 0 ? z : x;
        if (face && (run == 8 || run == 15)) continue;                         // the grooves
        voxSet(x, y, z, face ? m : mDk);
    }
    voxBox(4, 14, 4, 20, 15, 20, gold); voxBox(4, 14, 4, 20, 15, 5, goldHi);
    voxBox(2, 15, 2, 22, 17, 22, m); voxBox(2, 16, 2, 22, 17, 22, mHi);        // the top slab
    for (int z = 3; z < 21; z++) for (int x = 3; x < 21; x++) {                // cushion: soft edges, a lighter top
        int ex = x < 12 ? x - 3 : 20 - x, ez = z < 12 ? z - 3 : 20 - z;
        voxSet(x, 17, z, ex + ez < 1 ? 0 : vel); voxSet(x, 18, z, ex + ez < 1 ? 0 : vel);
        if (ex > 0 && ez > 0) voxSet(x, 19, z, ex > 1 && ez > 1 ? velHi : vel);
    }
    for (int k = 0; k < 4; k++) {                                              // tassels
        int x = k & 1 ? 20 : 3, z = k & 2 ? 20 : 3;
        voxSet(x, 17, z, gold); voxSet(x, 18, z, goldHi); voxSet(k & 1 ? 21 : 2, 17, k & 2 ? 21 : 2, gold);
    }
    voxBox(8, 7, 3, 16, 12, 4, gold); voxBox(8, 11, 3, 16, 12, 4, goldHi);     // the plaque
    voxBox(9, 10, 3, 15, 11, 4, dark); voxBox(10, 8, 3, 14, 9, 4, dark);
    finish();
    pedBuilt = keep();
}

// ---- boss statues: a stone golem of the world's ore, arms on its hips, glowing eyes ----
static void golem(int rock, int hi, int dk, int eye, int mouth) {
    for (int s = 0; s < 2; s++) {                                              // feet + arms
        int x0 = s ? 15 : 6;
        voxBox(x0, 0, 7, x0 + 5, 4, 15, dk); voxBox(x0, 1, 5, x0 + 5, 3, 7, rock); voxBox(x0, 3, 7, x0 + 5, 4, 15, rock);
        int ax = s ? 22 : 0;
        voxBox(ax, 8, 8, ax + 4, 17, 14, rock); voxBox(ax, 16, 8, ax + 4, 17, 14, hi);
        voxBox(ax, 5, 6, ax + 4, 9, 14, dk); voxBox(ax, 5, 5, ax + 4, 8, 6, rock);   // fists
    }
    for (int y = 3; y < 24; y++) for (int z = 3; z < 20; z++) for (int x = 3; x < 23; x++) {   // a boulder of a body
        float a = fabsf(x + 0.5f - 13) / 10.2f, b = fabsf(y + 0.5f - 13.5f) / 10.6f, c = fabsf(z + 0.5f - 11.5f) / 8.6f;
        if (a * a * a + b * b * b + c * c * c > 1.0f) continue;
        voxSet(x, y, z, y < 7 ? dk : y >= 20 ? hi : rock);
    }
    for (int x = 6; x < 20; x++) if (x < 12 || x > 13) { front(x, 18, dk, 1); front(x, 19, hi, 1); }   // heavy brow
    for (int s = 0; s < 2; s++) {                                              // eyes, angry
        int x0 = s ? 15 : 7;
        for (int x = x0; x < x0 + 4; x++) for (int y = 15; y < 18; y++)
            if (!(y == 17 && x == (s ? x0 : x0 + 3))) front(x, y, eye, 0);
    }
    for (int x = 7; x < 19; x++) for (int y = 9; y < 13; y++)                  // a wide mouth full of crooked teeth
        if (x > 7 && x < 18 ? true : y > 9 && y < 12) front(x, y, (y == 12 && x % 3 != 0) || (y == 9 && x % 3 == 1) ? hi : mouth, 0);
}
static void shroomAt(int x, int z, int y, int h, int r, int stem, int cap, int spot) {
    voxBox(x, y, z, x + 2, y + h, z + 2, stem);
    voxBox(x - r, y + h, z - r, x + 2 + r, y + h + 2, z + 2 + r, cap);
    voxBox(x - r + 1, y + h + 2, z - r + 1, x + 1 + r, y + h + 3, z + 1 + r, cap);
    voxSet(x, y + h + 2, z - r + 1, spot); voxSet(x - r + 1, y + h + 2, z, spot); voxSet(x + r, y + h + 2, z + 1, spot); voxSet(x + 1, y + h + 1, z - r, spot);
}
static void buildBoss(int world) {
    begin(26, 32, 23);
    switch (world) {
    default: {                                                                 // Haven: the Motherlode, stuffed with gold
        int rock = col(134, 126, 122, 0), hi = col(170, 162, 154, 0), dk = col(92, 86, 88, 0), g = col(244, 192, 56, 0), gh2 = col(255, 236, 140, 0), eye = col(255, 214, 80, 1);
        golem(rock, hi, dk, eye, col(44, 38, 44, 0));
        static const signed char N[][3] = { { 4, 6, 7 }, { 19, 7, 6 }, { 6, 21, 5 }, { 16, 22, 7 }, { 11, 23, 12 }, { 20, 18, 13 }, { 3, 13, 15 }, { 9, 5, 18 }, { 16, 12, 19 }, { 12, 6, 2 } };
        for (unsigned i = 0; i < sizeof N / sizeof N[0]; i++) {
            int x = N[i][0], y = N[i][1], z = N[i][2];
            voxBox(x, y, z, x + 3, y + 2, z + 3, g); voxBox(x, y + 2, z, x + 2, y + 3, z + 2, gh2);
        }
        for (int y = 0; y < 5; y++) { int w = y < 3 ? y : 4 - y; for (int x = 13 - w - 1; x < 13 + w + 1; x++) front(x, 20 + y, y == 2 ? gh2 : g, 1); }   // the weak spot on its forehead
        break;
    }
    case 1: {                                                                  // Crimson: molten rock, crowned with fire
        int rock = col(74, 46, 50, 0), hi = col(108, 66, 66, 0), dk = col(46, 28, 34, 0), lava = col(255, 104, 28, 1), hot = col(255, 208, 84, 1), ruby = col(214, 40, 62, 0), rubyHi = col(255, 116, 124, 0);
        golem(rock, hi, dk, hot, lava);
        for (int i = 0; i < 4; i++) {                                          // lava cracks wandering down the front and back
            int x = 5 + i * 5; float dx = 0;
            for (int y = 23; y > 3; y--) {
                dx += (th((unsigned)(i * 91 + y / 2)) % 3) - 1.0f;
                int xx = x + (int)(dx * 0.7f);
                if (y < 8 || (y > 12 && y < 15) || y > 19) front(xx, y, lava, 0);
                for (int z = gd - 1; z >= 0; z--) if (voxGet(xx, y, z)) { voxSet(xx, y, z, lava); break; }
            }
        }
        for (int i = 0; i < 6; i++) {                                          // the crown of flames
            float a = i * 1.047f; int x = (int)(12.5f + cosf(a) * 5.5f), z = (int)(11 + sinf(a) * 4.5f), h = 5 + (i & 1) * 2;
            voxBox(x, 22, z, x + 2, 22 + h - 2, z + 2, lava); voxBox(x, 22 + h - 2, z, x + 1, 22 + h, z + 1, hot); voxBox(x, 22, z, x + 2, 24, z + 2, hot);
        }
        for (int s = 0; s < 2; s++) { int x = s ? 20 : 4; voxBox(x, 17, 11, x + 2, 23, 13, ruby); voxSet(x, 23, 11, rubyHi); voxBox(x, 19, 10, x + 1, 22, 11, rubyHi); }
        break;
    }
    case 2: {                                                                  // Frost: a block of ice under snow, hung with icicles
        int ice = col(122, 184, 232, 0), hi = col(176, 222, 250, 0), dk = col(82, 134, 196, 0), snow = col(246, 250, 255, 0), snowDk = col(208, 224, 244, 0), eye = col(190, 246, 255, 1), deep = col(48, 86, 146, 0);
        golem(ice, hi, dk, eye, deep);
        for (int z = 0; z < 23; z++) for (int x = 0; x < 26; x++) {            // snow lies on everything that faces up
            int t = topOf(x, z);
            if (t >= 16) { voxSet(x, t, z, t >= 20 ? snow : snowDk); voxSet(x, t + 1, z, snow); if (t >= 22) voxSet(x, t + 2, z, snow); }
        }
        for (int x = 5; x < 22; x += 2) {                                      // icicles off the brow and the arms
            int l = 1 + (int)(th((unsigned)x * 7) % 3);
            if (x < 11 || x > 14) continue;
            for (int y = 0; y < l; y++) front(x, 17 - y, eye, 1);
        }
        for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) { int x = (s ? 22 : 0) + k + (k > 1); voxBox(x, 7 - (k & 1) * 2, 14, x + 1, 9, 15, eye); }
        for (int i = 0; i < 4; i++) {                                          // crystals up its back
            int x = 7 + i * 4, h = 6 + (i & 1) * 3 + (i == 1) * 2;
            voxBox(x, 18, 15, x + 3, 18 + h, 18, i & 1 ? hi : ice); voxBox(x + 1, 18 + h, 16, x + 2, 20 + h, 17, eye);
        }
        break;
    }
    case 3: {                                                                  // Fungal: mossy stone, a mushroom garden on its head
        int rock = col(92, 104, 82, 0), hi = col(108, 168, 84, 0), dk = col(62, 70, 62, 0), moss = col(84, 146, 70, 0), stem = col(238, 226, 204, 0), cap = col(176, 72, 164, 0), cap2 = col(58, 170, 160, 0), spot = col(190, 255, 220, 1), eye = col(150, 255, 190, 1);
        golem(rock, hi, dk, eye, col(34, 42, 36, 0));
        for (int i = 0; i < 9; i++) {                                          // moss running down
            int x = 4 + i * 2 + (i & 1), l = 2 + (int)(th((unsigned)i * 13 + 3) % 5);
            for (int y = 0; y < l; y++) { if (x < 7 || x > 18) front(x, 21 - y, moss, 0); for (int z = gd - 1; z >= 0; z--) if (voxGet(x, 21 - y, z)) { voxSet(x, 21 - y, z, moss); break; } }
        }
        shroomAt(11, 11, 22, 4, 4, stem, cap, spot); shroomAt(18, 7, 20, 3, 2, stem, cap2, spot); shroomAt(6, 14, 20, 2, 2, stem, cap2, spot);
        shroomAt(1, 10, 16, 2, 1, stem, cap, spot);
        for (int i = 0; i < 5; i++) { int x = 6 + (int)(th((unsigned)i * 31) % 14), y = 6 + (int)(th((unsigned)i * 17 + 5) % 4); front(x, y, spot, 1); }
        break;
    }
    case 4: {                                                                  // Celestial: a piece of night sky wearing a crescent
        int rock = col(62, 48, 116, 0), hi = col(98, 78, 170, 0), dk = col(38, 28, 78, 0), star = col(255, 240, 170, 1), pale = col(196, 206, 255, 1), gold = col(240, 200, 96, 0), goldHi = col(255, 234, 160, 0), pink = col(214, 126, 224, 0);
        golem(rock, hi, dk, pale, star);
        for (int i = 0; i < 26; i++) {                                         // stars set in the stone
            int x = 4 + (int)(th((unsigned)i * 37 + 1) % 18), y = 5 + (int)(th((unsigned)i * 53 + 2) % 17);
            if (i & 1) front(x, y, i % 3 ? star : pale, 0);
            else for (int z = gd - 1; z >= 0; z--) if (voxGet(x, y, z)) { voxSet(x, y, z, i % 3 ? pale : star); break; }
        }
        for (int x = 7; x < 19; x++) front(x, 7 + (x & 2) / 2, pink, 0);       // a ribbon of nebula
        for (int y = 0; y < 9; y++) for (int x = 0; x < 11; x++) {             // the crescent on its head
            float a = x + 0.5f - 5.5f, b = y + 0.5f - 4.0f, c = y + 0.5f - 6.6f;
            if (a * a + b * b < 28 && a * a + c * c > 20) voxBox(8 + x, 22 + y, 10, 9 + x, 23 + y, 13, y < 2 ? gold : goldHi);
        }
        break;
    }
    }
    finish();
}

// ---- the world keys: keyart.c's models, floating bow up ----
#define KEY_Y0 4                        // where its tip is in the grid
#define KEY_V (TV * 0.79f)              // one voxel of a key: they're finer than the other trophies
static void buildKey(int world) {
    int w = world < 0 || world > 4 ? 0 : world;
    begin(KA_W, KA_H, KA_D);
    const VoxCol* p = keyArtBuild(w, true);
    for (int i = 1; i < KA_PAL; i++) col(p[i].r, p[i].g, p[i].b, p[i].glow);   // (all of them, in order: a color keeps its number)
    finish();
}

// ---- Drip fish: the very fish you caught (fishart.c's model), mounted on a floating shield with its shades and chain ----
static void buildFish(int idx) {
    enum { OX = 0, OY = 6, FRONT = 11 };                                       // where the fish sits; the shield's face
    unsigned char* g = (unsigned char*)malloc(FA_W * FA_H * FA_D);
    if (!g) return;
    const FishArt* a = fishArtBuild(idx);
    int pal[FA_PAL] = { 0 }, seen[FA_PAL] = { 0 }, tint[3][6], main3[3] = { 0, 0, 0 };
    for (int i = 1; i < FA_PAL; i++) pal[i] = col(a->pal[i].r, a->pal[i].g, a->pal[i].b, a->pal[i].glow);
    for (int y = 0; y < FA_H; y++) for (int z = 0; z < FA_D; z++) for (int x = 0; x < FA_W; x++) {
        int c = voxGet(x, y, z);
        g[(y * FA_D + z) * FA_W + x] = (unsigned char)c;
        if (c && !a->pal[c].glow && y > 9 && (!z || !voxGet(x, y, z - 1))) seen[c]++;
    }
    static const unsigned char RB[6][3] = { { 255, 96, 110 }, { 255, 176, 76 }, { 250, 240, 110 }, { 110, 236, 140 }, { 100, 190, 255 }, { 196, 130, 255 } };
    for (int k = 0; k < 3; k++) {                                              // Drip: a rainbow washes over its three main colors
        int best = 0;
        for (int i = 1; i < FA_PAL; i++) if (seen[i] > (best ? seen[best] : 0)) best = i;
        main3[k] = best; seen[best] = 0;
        for (int i = 0; i < 6 && best; i++) tint[k][i] = col((a->pal[best].r * 15 + RB[i][0] * 5) / 20, (a->pal[best].g * 15 + RB[i][1] * 5) / 20, (a->pal[best].b * 15 + RB[i][2] * 5) / 20, 0);
    }
    int wood = col(126, 80, 48, 0), woodHi = col(164, 110, 68, 0), woodDk = col(84, 52, 34, 0), gold = col(244, 196, 66, 0), goldHi = col(255, 234, 142, 0);
    int black = col(22, 20, 30, 0), glint = col(255, 255, 255, 1), gem = col(150, 240, 255, 1);
    begin(36, 32, 18);
    for (int y = 3; y < 30; y++) for (int x = 1; x < 35; x++) {                // the shield: rounded top corners, tapering foot, a gold bead round it
        float ax = fabsf(x + 0.5f - 18), hw = y < 12 ? 9.0f + (y - 3) * 0.9f : 17.0f;
        if (y > 25) hw = 17.0f - (y - 25) * (y - 25) * 0.55f;
        if (ax > hw) continue;
        bool rim = ax > hw - 1.6f || y == 3 || y == 29, in = ax > hw - 3.0f || y == 4 || y == 28;
        for (int z = FRONT; z < FRONT + 3; z++) voxSet(x, y, z, rim ? woodDk : wood);
        if (rim) voxSet(x, y, FRONT - 1, woodHi);
        else if (in) voxSet(x, y, FRONT - 1, gold);
        else if ((y + (x > 18)) % 6 == 0) voxSet(x, y, FRONT, woodDk);         // plank seams
        // the back, for when it has turned away: its own bead and planks, and a gold star
        float sx = x + 0.5f - 18, sy = y + 0.5f - 17, e = sqrtf(sx * sx + sy * sy), a = atan2f(sx, sy) * 0.7957747f;
        a = fabsf(a - floorf(a + 0.5f)) * 2;                                   // 0 on one of its five points, 1 between two
        if (rim) voxSet(x, y, FRONT + 3, woodHi);
        else if (in) voxSet(x, y, FRONT + 3, gold);
        else if (e < 8.5f / (1 + a * 1.5f)) voxSet(x, y, FRONT + 3, e < 5.0f / (1 + a * 1.5f) ? goldHi : gold);
        else if ((y + (x > 18)) % 6 == 0) voxSet(x, y, FRONT + 2, woodDk);
    }
    voxBox(13, 4, FRONT - 2, 23, 7, FRONT, gold); voxBox(13, 6, FRONT - 2, 23, 7, FRONT - 1, goldHi); voxBox(15, 5, FRONT - 3, 21, 6, FRONT - 2, woodDk);   // name plate
    // the fish: the half on your side stands out from the shield (a ray is seen from above)
    for (int y = 0; y < FA_H; y++) for (int z = 0; z < FA_D; z++) for (int x = 0; x < FA_W; x++) {
        int c = g[(y * FA_D + z) * FA_W + x];
        if (!c || (a->flat ? y < 9 : z > 11)) continue;
        int k = c == main3[0] ? 0 : c == main3[1] ? 1 : c == main3[2] ? 2 : -1, v = pal[c];
        if (k >= 0 && (a->flat || y > 9)) v = tint[k][(x + (a->flat ? 0 : y / 2)) / 3 % 6];
        if (a->flat) voxSet(OX + FA_W - 1 - x, OY + 2 + z, FRONT - 1 - (y - 9), v);
        else         voxSet(OX + FA_W - 1 - x, OY + y, z, v);
    }
    free(g);
    // shades: a lens over each eye you can see, a glint, and the arm running back
    int ex = OX + FA_W - 1 - (int)a->eyeX, ez = a->flat ? FRONT - 2 - ((int)a->eyeY - 9) : FA_D / 2 - 1 - (int)(a->eyeZ + 0.5f);
    if (ez < 1) ez = 1;
    for (int e = 0; e < (a->flat ? 2 : 1); e++) {
        int ey = a->flat ? OY + 2 + FA_D / 2 + (e ? (int)a->eyeZ - 1 : -(int)a->eyeZ - 2) : OY + (int)a->eyeY - 1;
        voxBox(ex - 2, ey, ez - 1, ex + 3, ey + 3, ez + 1, black);
        voxBox(ex + 3, ey + 2, ez - 1, ex + 7, ey + 3, ez + 1, black);
        voxSet(ex - 1, ey + 2, ez - 1, glint); voxSet(ex - 1, ey + 1, ez - 1, glint); voxSet(ex, ey + 2, ez - 1, glint);
    }
    if (a->flat) voxBox(ex - 1, OY + 2 + FA_D / 2 - (int)a->eyeZ, ez - 1, ex, OY + 2 + FA_D / 2 + (int)a->eyeZ, ez, black);   // the bridge
    // the chain round its neck, link by link, and the diamond on it
    int nx = OX + FA_W - 1 - (int)a->neckX, ny = a->flat ? OY + 2 + FA_D / 2 : OY + (int)(a->neckY + 0.5f);
    int up = (int)((a->flat ? a->neckZ : a->neckUp) + 0.5f), dn = (int)((a->flat ? a->neckZ : a->neckDown) + 0.5f);
    for (int y = ny - dn; y < ny + up; y++) { front(nx, y, y & 1 ? goldHi : gold, 1); if (y & 1) front(nx + 1, y, gold, 0); }
    int gy = ny - dn - 1, gz = 5;
    voxBox(nx - 1, gy - 2, gz, nx + 2, gy + 1, gz + 3, gold); voxBox(nx, gy - 2, gz - 1, nx + 1, gy + 1, gz, gem); voxBox(nx - 1, gy - 1, gz - 1, nx + 2, gy, gz, gem); voxSet(nx, gy, gz - 1, glint);
    finish();
}

// ---- a pickaxe / drill: the very model you hold; further off a flat cut-out of its side view ----
static void buildTool(int tool) {
    static unsigned char icon[W3_ICON_H][W3_ICON_W][4];
    if (!scratch) return;
    wardrobe3dToolMesh(tool, &CUR->mesh, CUR->pal);
    CUR->n[0] = CUR->mesh.n;
    float y0 = 99, y1 = -99, z1 = -99;
    for (int i = 0; i < CUR->mesh.n; i++) {
        float p[4][3];
        voxCorners(&CUR->mesh.q[i], p);
        for (int k = 0; k < 4; k++) { y0 = fminf(y0, p[k][1]); y1 = fmaxf(y1, p[k][1]); z1 = fmaxf(z1, p[k][2]); }
    }
    CUR->up = z1 - 1; CUR->side = -(y0 + y1) * 0.5f;
    if (!wardrobe3dToolIcon(tool, icon)) return;
    int w = 4, h = W3_ICON_H, d = W3_ICON_W;
    begin(w, h, d);
    for (int r = 0; r < h; r++) for (int c = 0; c < d; c++) {
        const unsigned char* p = icon[r][c];
        if (!p[3]) continue;
        int best = 1, bd = 1 << 30;                                            // the nearest of the tool's own colors
        for (int i = 1; i < W3_PAL; i++) {
            const VoxCol* k = &CUR->pal[i];
            if (!(k->r | k->g | k->b)) continue;
            int a = k->r - p[0], b = k->g - p[1], e = k->b - p[2], dd = a * a + b * b + e * e;
            if (dd < bd) { bd = dd; best = i; }
        }
        voxBox(0, h - 1 - r, c, w, h - r, c + 1, best);
    }
    for (int lod = 1; lod < 3; lod++) {
        voxHalve(&w, &h, &d);
        CUR->q[lod] = CUR->mesh.n;
        CUR->n[lod] = voxMesh(&CUR->mesh, -2, W3_ICON_Y1 - W3_ICON_H + 1, W3_ICON_Z0, (float)(1 << lod));
    }
}

// ===================================================================
//  What's on the pedestals
// ===================================================================
// Each trophy's quads are placed once, at the detail its distance calls for (wq), round its own middle;
// drawing them floats and turns the lot (voxDrawSpin). from = the frame it began to turn, facing you.
static struct { Trophy t; TModel m; bool ready, turning; int wait, from; VoxWQ* wq; int wqN, wqLv, wqCap; } slot[TROPHY_SLOTS];
static int focus = -1;
static bool init;

void trophy3dSet(int i, const Trophy* t) {
    if (i < 0 || i >= TROPHY_SLOTS) return;
    if (!init) { init = true; for (int k = 0; k < TROPHY_SLOTS; k++) slot[k].t.kind = TROPHY_NONE; }
    if (!memcmp(&slot[i].t, t, sizeof *t)) return;
    free(slot[i].m.quads); free(slot[i].wq);
    slot[i].wq = NULL; slot[i].wqN = slot[i].wqCap = 0; slot[i].wqLv = -1;
    memset(&slot[i].m, 0, sizeof slot[i].m);
    slot[i].t = *t;
    slot[i].wait = 0;
    slot[i].turning = false;
    slot[i].ready = false;                                                     // meshed the next time it's looked at
}
void trophy3dFocus(int i) { focus = i; }

static void buildSlot(int i) {
    const Trophy* t = &slot[i].t;
    TModel* m = &slot[i].m;
    slot[i].ready = true;
    if (t->kind == TROPHY_PET) { memset(m, 0, sizeof *m); pets3dStatuePal(t->idx, m->pal, W3_PAL); return; }   // (the pet's own model)
    start(m);
    if (t->kind == TROPHY_TOOL) {
        m->turned = true;
        buildTool(t->idx);
    } else if (t->kind == TROPHY_BOSS) buildBoss(t->idx);
    else if (t->kind == TROPHY_KEY)    buildKey(t->idx);
    else                               buildFish(t->idx);
    if (!keep()) { slot[i].ready = false; slot[i].wait = 60; }                 // no memory for it: tried again in a second
}

// ===================================================================
//  Drawing
// ===================================================================
void trophy3dPlaceAll(void) {
    if (!pedBuilt) buildPedestal();
    if (!pedBuilt) return;
    int lo = c3Detail == C3_DETAIL_LOW ? 1 : 0;                                // only Low swaps in the simpler copy
    VoxWQ* q = (VoxWQ*)malloc(sizeof(VoxWQ) * (ped.n[lo] ? ped.n[lo] : 1));
    if (!q) return;
    float u0, v0, u1, v1, uv[4][2], c[4][3];
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    for (int k = 0; k < 4; k++) { uv[k][0] = (u0 + u1) * 0.5f; uv[k][1] = (v0 + v1) * 0.5f; }
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        const float x = SPOT[i][0], z = SPOT[i][1], r = 0.62f;                 // (24 voxels wide, turned 45 degrees)
        const float box[6] = { x - r, 0, z - r, x + r, 0.8f, z + r };
        if (!meshModel(box, 17.0f)) break;
        VoxXf xf; voxXfIdent(&xf);
        voxXfTrans(&xf, x, 0, z); voxXfRotY(&xf, SPOT[i][2]); voxXfScale(&xf, TV);
        int n = voxBakeWorld(&ped.mesh, ped.q[lo], ped.q[lo] + ped.n[lo], &xf, q);
        for (int k = 0; k < n; k++) {
            const VoxCol* pc = &ped.pal[q[k].col];
            float s = q[k].shade / 255.0f;
            for (int j = 0; j < 4; j++) { c[j][0] = pc->r * s; c[j][1] = pc->g * s; c[j][2] = pc->b * s; }
            meshModelQuad(MESH_MK_LIT, MESH_MW_ALWAYS, q[k].p, uv, c, q[k].n);
        }
    }
    free(q);
}

// Lays out slot i's quads of detail lv (0 full .. 2) round (0, 0, 0): its lowest point just over y = 0, its front to -z
static void place(int i, int lv) {
    const Trophy* t = &slot[i].t;
    const TModel* m = &slot[i].m;
    bool pet = t->kind == TROPHY_PET;
    int need = pet ? pets3dQuads(t->idx, lv > 0) : m->n[lv];
    if (need > slot[i].wqCap || need < slot[i].wqCap / 3) {
        free(slot[i].wq);
        slot[i].wq = (VoxWQ*)malloc(sizeof(VoxWQ) * (need ? need : 1));
        slot[i].wqCap = slot[i].wq ? need : 0;
    }
    slot[i].wqN = 0; slot[i].wqLv = lv;
    if (!slot[i].wq) { slot[i].wqLv = -1; return; }                            // no memory for it: tried again next frame
    if (pet) { slot[i].wqN = pets3dStatueBake(t->idx, lv > 0, 0, 0, 0, 0, slot[i].wq); return; }
    VoxXf xf; voxXfIdent(&xf);
    if (m->turned) {                                                           // a tool: its side to you, head up
        voxXfTrans(&xf, 0, m->up * TV * 1.15f, 0); voxXfRotY(&xf, (float)M_PI * 0.5f); voxXfRotX(&xf, (float)M_PI * 0.5f); voxXfScale(&xf, TV * 1.15f); voxXfTrans(&xf, 0, m->side, 0);
    } else {
        float v = t->kind == TROPHY_KEY ? KEY_V : TV;
        voxXfTrans(&xf, 0, t->kind == TROPHY_KEY ? -KEY_Y0 * v : t->kind == TROPHY_DRIP ? -3 * v : 0, 0); voxXfScale(&xf, v);   // (a key's tip and the shield's foot start a little up their grid)
    }
    slot[i].wqN = voxBakeWorld(&m->mesh, m->q[lv], m->q[lv] + m->n[lv], &xf, slot[i].wq);
}

static void spark(float x, float y, float z, float h, float r, float g, float b) {
    float c[3] = { x, y, z }, rgb[3] = { r, g, b };
    if (h > 0.004f && meshBoxView(x - h, y - h, z - h, x + h, y + h, z + h)) voxGlowCube(c, h, rgb);
}

// The soft light under a trophy: its color, and a round pool of it on the cushion
static const float* glowOf(const Trophy* t) {
    static const float WORLD[5][3] = { { 1.00f, 0.74f, 0.26f }, { 1.00f, 0.36f, 0.16f }, { 0.36f, 0.80f, 1.00f }, { 0.36f, 1.00f, 0.56f }, { 0.66f, 0.48f, 1.00f } };
    static const float FISH[3] = { 0.30f, 0.86f, 1.00f }, TOOL[3] = { 0.62f, 0.84f, 1.00f }, PET[3] = { 1.00f, 0.80f, 0.34f };
    if (t->kind == TROPHY_BOSS || t->kind == TROPHY_KEY) return WORLD[t->idx < 0 || t->idx > 4 ? 0 : t->idx];
    return t->kind == TROPHY_DRIP ? FISH : t->kind == TROPHY_TOOL ? TOOL : PET;
}
static void underglow(float x, float z, const float rgb[3], float k) {
    const float h = 0.46f, y = PED_H + 0.012f;
    const float p[4][3] = { { x - h, y, z - h }, { x + h, y, z - h }, { x + h, y, z + h }, { x - h, y, z + h } }, c[3] = { rgb[0] * k, rgb[1] * k, rgb[2] * k };
    static const float uv[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    meshQuad(TEX_GLOW, p, uv, c);
}

void trophy3dBuild(const C3State* s, const float eye[3]) {
    float hx = 10.5f - eye[0], hz = 33.5f - eye[2];
    float far = c3Detail == C3_DETAIL_HIGH ? 30.0f : 22.0f;
    if (!init || hx * hx + hz * hz > far * far) return;
    float T = (float)s->frame;
    int budget = 1;                                                            // mesh one new trophy a frame at most
    voxFrame(eye);
    voxSetBatch(TEX_VOXW);
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        const Trophy* t = &slot[i].t;
        const float x = SPOT[i][0], z = SPOT[i][1];
        bool foc = i == focus;
        if (foc) {                                                             // the pedestal you're arranging: a ring of light
            for (int k = 0; k < 10; k++) {
                float a = k * 0.6283f + T * 0.03f, tw = 0.6f + 0.4f * sinf(T * 0.12f + k * 1.9f);
                spark(x + 0.52f * cosf(a), 0.08f + 0.05f * sinf(T * 0.08f + k), z + 0.52f * sinf(a), 0.022f * tw, 1.4f, 1.1f, 0.45f);
            }
        }
        if (t->kind == TROPHY_NONE) continue;
        if (!meshBoxView(x - 0.75f, PED_H - 0.05f, z - 0.75f, x + 0.75f, PED_H + 1.7f, z + 0.75f)) continue;
        if (!slot[i].ready) {
            if (slot[i].wait > 0) { slot[i].wait--; continue; }
            if (!budget) continue;
            budget--; buildSlot(i); voxSetBatch(TEX_VOXW);
            if (!slot[i].ready) continue;
        }
        float dx = x - eye[0], dz = z - eye[2], d = sqrtf(dx * dx + dz * dz);
        if (!slot[i].turning) { slot[i].turning = true; slot[i].from = s->frame; }
        float wave = sinf(((s->frame + i * 90) % BOB) * (6.2831853f / BOB)), light[3];   // (each at its own height, so the rows ripple)
        const float base = PED_H + 0.17f + 0.035f * wave;                       // where its lowest point floats
        const float* gl = glowOf(t);
        VoxSpin sp = { { x, base, z }, SPOT[i][2] + ((s->frame - slot[i].from) % SPIN) * (6.2831853f / SPIN), { gl[0] * 0.9f, gl[1] * 0.9f, gl[2] * 0.9f }, 0.6f };
        underglow(x, z, gl, 0.85f - 0.12f * wave);                             // (brighter as it comes down)
        c3pLight(x, PED_H + 0.5f, z, 1.0f, light);
        for (int q = 0; q < 3; q++) light[q] = light[q] * 0.92f + 0.10f;       // a touch of shine on what's on show
        float k = c3Detail == C3_DETAIL_HIGH ? 1.0f : c3Detail == C3_DETAIL_MED ? 0.65f : 0.4f;
        float full = foc ? 9.0f : t->kind == TROPHY_PET || t->kind == TROPHY_TOOL ? 2.7f : 4.2f;   // (those two are the big models)
        int lv = c3Detail != C3_DETAIL_LOW ? 0 : d > 13.0f * k ? 2 : d > full * k ? 1 : 0;   // only Low swaps in simpler copies
        if (t->kind == TROPHY_KEY && c3Detail != C3_DETAIL_LOW) lv = d > 15.0f ? 2 : d > 7.5f ? 1 : 0;   // (the keys are finer: from there one of their voxels is smaller than a pixel)
        if (lv != slot[i].wqLv) place(i, lv);
        voxTownBatch(slot[i].wqN + 60);                                        // (a weather event can fill the town's batch)
        voxDrawSpin(slot[i].wq, slot[i].wqN, slot[i].m.pal, light, &sp);
        voxTownBatch(60);                                                      // the sparks
        if (d > 9.0f * k) continue;
        // small touches that move
        if (t->kind == TROPHY_BOSS && t->idx == 1) for (int q = 0; q < 4; q++) {
            float a = fmodf(T + q * 17, 68) / 68;
            spark(x + 0.16f * sinf(a * 6 + q * 2), base + 0.95f + a * 0.6f, z + 0.16f * cosf(a * 5 + q), 0.018f * (1.1f - a), 1.4f, 0.5f + 0.6f * (1 - a), 0.15f);
        }
        else if (t->kind == TROPHY_BOSS && t->idx == 3) for (int q = 0; q < 4; q++) {
            float a = fmodf(T + q * 35, 140) / 140;
            spark(x + 0.35f * sinf(a * 4 + q * 1.6f), base + 0.7f + a * 0.7f, z + 0.35f * cosf(a * 4 + q * 1.6f), 0.016f * sinf(a * 3.14159f), 0.6f, 1.4f, 0.9f);
        }
        else if (t->kind == TROPHY_BOSS && t->idx == 4) for (int q = 0; q < 8; q++) {   // a tilted ring of stars going round it
            float a = T * 0.02f + q * 0.7854f;
            spark(x + 0.62f * cosf(a), base + 0.48f + 0.14f * sinf(a + 0.6f), z + 0.62f * sinf(a), q & 1 ? 0.014f : 0.024f, 1.3f, 1.2f, q & 1 ? 1.5f : 0.7f);
        }
        else if (t->kind == TROPHY_KEY && t->idx == 1) for (int q = 0; q < 4; q++) {   // embers off the ruby's flames
            float a = fmodf(T + q * 19, 76) / 76;
            spark(x + 0.20f * sinf(a * 5 + q * 1.7f), base + (38 - KEY_Y0) * KEY_V + a * 0.45f, z + 0.12f * cosf(a * 5 + q), 0.014f * (1.1f - a), 1.4f, 0.5f + 0.6f * (1 - a), 0.15f);
        }
        else if (t->kind == TROPHY_KEY && t->idx == 3) for (int q = 0; q < 4; q++) {   // spores sinking from the cap
            float a = fmodf(T + q * 40, 160) / 160;
            spark(x + 0.32f * sinf(a * 3 + q * 1.6f), base + (38 - KEY_Y0) * KEY_V - a * 0.7f, z + 0.30f * cosf(a * 3 + q * 1.6f), 0.013f * sinf(a * 3.14159f), 0.8f, 1.4f, 0.6f);
        }
        else if (t->kind == TROPHY_KEY && t->idx == 4) for (int q = 0; q < 5; q++) {   // little stars following the planet round
            float a = T * 0.025f + q * 1.2566f;
            spark(x + 0.44f * cosf(a), base + (35 - KEY_Y0 + 3 * sinf(a + 0.8f)) * KEY_V, z + 0.44f * sinf(a), q & 1 ? 0.010f : 0.017f, 1.3f, 1.2f, q & 1 ? 1.5f : 0.7f);
        }
        else if (t->kind != TROPHY_BOSS || t->idx == 0 || t->idx == 2) {       // metal and ice catch the light now and then
            int p = (s->frame + i * 53) % 150;
            if (p < 24) {
                float b = sinf(p / 24.0f * 3.14159f), a = SPOT[i][2];
                float o = ((i * 37 + (s->frame + i * 53) / 150 * 29) % 40 - 20) * 0.012f, up = 0.35f + ((i * 17 + (s->frame + i * 53) / 150 * 13) % 30) * 0.018f;
                float px = x - sinf(a) * 0.3f + cosf(a) * o, pz = z - cosf(a) * 0.3f - sinf(a) * o;
                spark(px, base + up, pz, 0.016f * b, 1.5f, 1.45f, 1.2f);
                spark(px, base + up + 0.035f * b, pz, 0.008f * b, 1.5f, 1.45f, 1.2f); spark(px, base + up - 0.035f * b, pz, 0.008f * b, 1.5f, 1.45f, 1.2f);
            }
        }
    }
    voxSetBatch(TEX_MISC);
}
