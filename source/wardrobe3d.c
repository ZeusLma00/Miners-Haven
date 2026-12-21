// The 3D beta's Wardrobe art: characters, hats, outfits and pickaxes as
// voxel models at twice the old resolution (1 voxel = 1/28 block). See
// wardrobe3d.h. Every look has its own silhouette: rounded heads with real
// faces, hair with volume, layered clothes (collars, belts, pockets, coat
// skirts, capes, a dragon tail), hats with brims and trims, and a distinct
// head for every pickaxe. Colors that glow (gems, stars, robot eyes) ignore
// night and cave darkness.
#include "wardrobe3d.h"
#include "toolmat3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

// ===================================================================
//  Voxel helpers (one part = one scratch grid, written in model voxels)
// ===================================================================
static int PX0, PY0, PZ0;
static VoxMesh* MM;
static bool full;
static void partBegin(int x0, int y0, int z0, int x1, int y1, int z1) { PX0 = x0; PY0 = y0; PZ0 = z0; voxBegin(x1 - x0, y1 - y0, z1 - z0); }
// Icon capture (wardrobe3dToolIcon): V() records a side view (seen from +x) instead of building a mesh
static signed char (*CAPX)[W3_ICON_W];       // the nearest voxel's x per (y, z); -128 = empty
static unsigned char (*CAPK)[W3_ICON_W];     // its palette key
static void V(int x, int y, int z, int c) {
    if (CAPX) {
        int cx = z - W3_ICON_Z0, cy = W3_ICON_Y1 - y;
        if (cx < 0 || cx >= W3_ICON_W || cy < 0 || cy >= W3_ICON_H) return;
        if (!c) { if (CAPX[cy][cx] == x) CAPX[cy][cx] = -128; return; }
        if (x >= CAPX[cy][cx]) { CAPX[cy][cx] = (signed char)x; CAPK[cy][cx] = (unsigned char)c; }
        return;
    }
    voxSet(x - PX0, y - PY0, z - PZ0, c);
}
static int  Gt(int x, int y, int z) { return voxGet(x - PX0, y - PY0, z - PZ0); }
static void B(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) V(x, y, z, c);
}
// recolor the solid voxels inside a box
static void Rc(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) if (Gt(x, y, z)) V(x, y, z, c);
}
static void Ell(float cx, float cy, float cz, float rx, float ry, float rz, int ymin, int c) {
    for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++) {
        if (y < ymin) continue;
        for (int z = (int)floorf(cz - rz); z <= (int)ceilf(cz + rz); z++)
            for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); x++) {
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                if (dx * dx + dy * dy + dz * dz <= 1.0f) V(x, y, z, c);
            }
    }
}
// a disc / ring in the x-z plane at height y (center 0,0 between voxels)
static void Disc(int y, float r0, float r1, float cz, int c) {
    for (int z = -18; z < 18; z++)
        for (int x = -18; x < 18; x++) {
            float dx = x + 0.5f, dz = z + 0.5f - cz, d = dx * dx + dz * dz;
            if (d >= r0 * r0 && d <= r1 * r1) V(x, y, z, c);
        }
}
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static void partEnd(W3Part* p, float px, float py, float pz) {
    p->q0 = MM->n;
    if (voxMesh(MM, (float)PX0 - px, (float)PY0 - py, (float)PZ0 - pz, 1.0f) < 0) full = true;
    if (MM->n >= MM->cap) full = true;
    p->q1 = MM->n;
    p->pv[0] = px; p->pv[1] = py; p->pv[2] = pz;
}

// ===================================================================
//  Palette keys
// ===================================================================
enum {
    K_NONE,
    K_SKIN, K_SKIN2, K_BLUSH, K_MOUTH, K_EYE, K_EYEHI, K_BROW,
    K_HAIR, K_HAIR2, K_HAIR3,
    K_X1, K_X2, K_X3, K_X4, K_X5,
    K_HAND, K_HAND2,
    K_O0,                                   // outfit: K_O0 + O_*
    K_H0 = K_O0 + 16,                       // hat: K_H0 + 0..7
    K_P0 = K_H0 + 8,                        // pick: K_P0 + 0..11
    K_END = K_P0 + 12
};
enum { O_TOP, O_TOP2, O_TOP3, O_BOT, O_BOT2, O_BOOT, O_BOOT2, O_A1, O_A2, O_A3, O_A4, O_A5, O_GLOW, O_GLOW2, O_SLV, O_SLV2 };
#define KO(i) (K_O0 + (i))
#define KH(i) (K_H0 + (i))
#define KP(i) (K_P0 + (i))

static VoxCol* PAL;
static void pc(int k, int r, int g, int b, int glow) { PAL[k].r = (unsigned char)r; PAL[k].g = (unsigned char)g; PAL[k].b = (unsigned char)b; PAL[k].glow = (unsigned char)glow; }
static void pmix(int k, int a, int r, int g, int b, int pct) {     // PAL[a] mixed toward (r,g,b) by pct
    pc(k, PAL[a].r + (r - PAL[a].r) * pct / 100, PAL[a].g + (g - PAL[a].g) * pct / 100, PAL[a].b + (b - PAL[a].b) * pct / 100, 0);
}

// ===================================================================
//  Body sizes
// ===================================================================
enum { CH_MAX, CH_RUBY, CH_BROKK, CH_YUKI, CH_SPORE, CH_BOLT, CH_NOVA };
static int HIP, NECK, TW, TD, LW;      // hip height, neck height, torso half width / depth, leg width
static int CH, HAT, OUT;
static int HY0;                         // bottom of the head (= NECK)
static int HTOP;                        // where a hat sits (top of the head / of Spore's cap)

// ===================================================================
//  Characters
// ===================================================================
typedef struct { unsigned char hair[3], hair2[3], hair3[3], skin[3], eye[3], x[5][3]; unsigned char glow; } CharDef;   // glow bits: 1 eye, 2+ x1..x5
static const CharDef CHARDEF[W3_NUM_CHARS] = {
    { {120, 72, 36}, {88, 50, 25}, {160, 100, 52}, {240, 190, 150}, {40, 30, 30},
      { {96, 88, 90}, {0}, {0}, {0}, {0} }, 0 },                                                               // Max: soot
    { {215, 80, 40}, {165, 52, 28}, {245, 130, 70}, {245, 200, 165}, {40, 100, 60},
      { {205, 130, 95}, {70, 175, 120}, {0}, {0}, {0} }, 0 },                                                  // Ruby: freckles, hair tie
    { {175, 92, 38}, {135, 68, 28}, {205, 125, 60}, {235, 180, 140}, {40, 30, 30},
      { {215, 120, 45}, {165, 85, 32}, {245, 200, 70}, {222, 150, 118}, {245, 230, 190} }, 0 },                // Brokk: beard, beard shade, gold, nose, ring shine
    { {240, 245, 250}, {196, 206, 222}, {255, 255, 255}, {150, 190, 230}, {30, 40, 80},
      { {60, 70, 110}, {225, 215, 190}, {175, 165, 145}, {255, 255, 255}, {120, 160, 205} }, 0 },              // Yuki: mouth, horns, horn tip, fangs, face shade
    { {210, 55, 55}, {160, 40, 45}, {238, 95, 85}, {240, 225, 190}, {50, 35, 30},
      { {252, 248, 238}, {215, 192, 155}, {180, 158, 125}, {0}, {0} }, 0 },                                     // Spore: spots, gills, gill shade
    { {120, 125, 140}, {88, 92, 106}, {210, 215, 228}, {175, 180, 195}, {90, 235, 255},
      { {255, 70, 60}, {28, 36, 52}, {60, 64, 76}, {215, 170, 80}, {150, 250, 255} }, 1 | 2 | 32 },            // Bolt: red light, visor, grille, brass, eye shine
    { {46, 36, 100}, {30, 24, 70}, {96, 74, 176}, {110, 90, 190}, {255, 230, 120},
      { {255, 240, 170}, {255, 214, 100}, {200, 120, 230}, {0}, {0} }, 1 | 2 | 4 | 8 },                         // Nova: star specks, forehead star, nebula
};

// The head: a 16-voxel rounded cube, x -8..8, y HY0..HY0+16, z -8..8 (z = -8 is the face)
static void headShell(int col, int round) {
    for (int y = HY0; y < HY0 + 16; y++) for (int z = -8; z < 8; z++) for (int x = -8; x < 8; x++) {
        int ex = x + 8 < 7 - x ? x + 8 : 7 - x, ey = y - HY0 < HY0 + 15 - y ? y - HY0 : HY0 + 15 - y, ez = z + 8 < 7 - z ? z + 8 : 7 - z;
        int zeros = (ex == 0) + (ey == 0) + (ez == 0);
        if (round && zeros >= 2) continue;
        if (round && ex <= 1 && ey <= 1 && ez <= 1) continue;
        if (!round && zeros >= 3) continue;
        V(x, y, z, col);
    }
}
#define HR(r) (HY0 + (r))                                // a head row (0 = chin .. 15 = top)
static void face(int x, int r, int c) { V(x, HR(r), -8, c); }
static void faceRow(int x0, int x1, int r, int c) { for (int x = x0; x < x1; x++) face(x, r, c); }

// eyes: 2 wide x 3 tall with a shine voxel; small = 2 x 2
static void eyes(int r0, bool small) {
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 2 : -4;
        for (int r = 0; r < (small ? 2 : 3); r++) faceRow(x0, x0 + 2, r0 + r, K_EYE);
        face(s ? x0 + 1 : x0, r0 + (small ? 1 : 2), K_EYEHI);
    }
}
static void ears(int col) {
    B(-9, HR(5), -2, -8, HR(9), 1, col); B(8, HR(5), -2, 9, HR(9), 1, col);
    V(-9, HR(6), -1, K_SKIN2); V(8, HR(6), -1, K_SKIN2);
}
// hair cap for the people: top, back, sides, with an outer layer for volume
static void hairCap(int frontRow, int backRow, int sideRow) {
    Rc(-8, HR(frontRow), -8, 8, HR(16), -6, K_HAIR);           // the fringe line at the front
    Rc(-8, HR(sideRow), -6, 8, HR(16), 8, K_HAIR);
    Rc(-8, HR(backRow), 2, 8, HR(16), 8, K_HAIR);
    // volume: one more layer over the top, the back and the sides
    for (int z = -7; z < 8; z++) for (int x = -7; x < 7; x++) if (!((x == -7 || x == 6) && (z == -7 || z == 7))) V(x, HR(16), z, K_HAIR);
    B(-7, HR(backRow + 1), 8, 7, HR(16), 9, K_HAIR);
    B(-9, HR(sideRow + 1), -5, -8, HR(15), 8, K_HAIR); B(8, HR(sideRow + 1), -5, 9, HR(15), 8, K_HAIR);
    // strands: darker every 3rd column at the back, light over the crown
    for (int y = HR(backRow + 1); y < HR(16); y++) for (int x = -7; x < 7; x += 3) if (Gt(x, y, 8)) V(x, y, 8, K_HAIR2);
    Rc(-5, HR(16), -6, 3, HR(17), -2, K_HAIR3);
}
static void blush(int r) { faceRow(-7, -5, r, K_BLUSH); faceRow(5, 7, r, K_BLUSH); }
static void mouthSmile(int r) { faceRow(-1, 1, r, K_MOUTH); face(-2, r + 1, K_MOUTH); face(1, r + 1, K_MOUTH); }

static bool hatCoversTop(void) { return HAT != 1 && HAT != 6 && HAT != 9 && HAT != 17; }   // (no hat, ears, halo, diadem)

static void buildHead(void) {
    const CharDef* d = &CHARDEF[CH];
    switch (CH) {
    case CH_MAX:
        headShell(K_SKIN, 1);
        hairCap(12, 3, 8);
        // swept fringe: falls to the left, a lock over the forehead
        for (int x = -7; x < 3; x++) for (int r = 10; r < 12; r++) if (r >= 11 || x < -1) face(x, r, K_HAIR);
        B(-7, HR(9), -9, -3, HR(13), -8, K_HAIR); B(-3, HR(11), -9, 1, HR(14), -8, K_HAIR); Rc(-7, HR(9), -9, -3, HR(10), -8, K_HAIR2);
        eyes(5, false);
        faceRow(-5, -2, 8, K_BROW); faceRow(2, 5, 9, K_BROW);
        B(-1, HR(4), -9, 1, HR(6), -8, K_SKIN2);                                   // nose
        mouthSmile(2);
        blush(3);
        face(4, 3, K_X1); face(5, 3, K_X1); face(5, 4, K_X1);                      // soot smudge
        ears(K_SKIN);
        if (!hatCoversTop()) {                                                     // messy tufts
            B(-4, HR(17), -4, -1, HR(19), -1, K_HAIR); B(-3, HR(19), -3, -2, HR(20), -2, K_HAIR3);
            B(1, HR(17), -2, 4, HR(18), 2, K_HAIR); B(2, HR(18), 0, 3, HR(19), 2, K_HAIR);
            B(-2, HR(17), 3, 2, HR(18), 6, K_HAIR2);
        }
        break;
    case CH_RUBY:
        headShell(K_SKIN, 1);
        hairCap(11, 3, 6);
        faceRow(-7, -1, 10, K_HAIR); faceRow(1, 7, 10, K_HAIR); faceRow(-7, -4, 9, K_HAIR); faceRow(4, 7, 9, K_HAIR);   // parted bangs
        B(-9, HR(1), -8, -7, HR(11), -5, K_HAIR); B(7, HR(1), -8, 9, HR(11), -5, K_HAIR);                             // locks framing the face
        Rc(-9, HR(1), -8, -7, HR(3), -5, K_HAIR2); Rc(7, HR(1), -8, 9, HR(3), -5, K_HAIR2);
        // high ponytail with a green tie
        B(-3, HR(10), 8, 3, HR(15), 11, K_HAIR); B(-2, HR(11), 11, 2, HR(14), 12, K_X2);
        B(-3, HR(-2), 11, 3, HR(12), 15, K_HAIR); B(-2, HR(-7), 11, 2, HR(-2), 14, K_HAIR); B(-1, HR(-9), 12, 1, HR(-7), 13, K_HAIR2);
        for (int y = HR(-7); y < HR(12); y++) if (Gt(-3, y, 13)) V(-3, y, 13, K_HAIR2);
        Rc(-1, HR(-7), 14, 1, HR(11), 15, K_HAIR3);
        eyes(5, false);
        faceRow(-5, -2, 8, K_BROW); faceRow(2, 5, 8, K_BROW);
        B(-1, HR(4), -9, 1, HR(5), -8, K_SKIN2);
        mouthSmile(2);
        blush(3);
        face(-6, 4, K_X1); face(-4, 4, K_X1); face(-5, 3, K_X1); face(3, 4, K_X1); face(5, 4, K_X1); face(4, 3, K_X1);   // freckles
        ears(K_SKIN);
        break;
    case CH_BROKK:
        headShell(K_SKIN, 1);
        // bald crown with a ring of hair round the back and sides
        Rc(-8, HR(5), 0, 8, HR(13), 8, K_HAIR); Rc(-8, HR(5), -4, -7, HR(13), 0, K_HAIR); Rc(7, HR(5), -4, 8, HR(13), 0, K_HAIR);
        B(-9, HR(6), -4, -8, HR(12), 7, K_HAIR); B(8, HR(6), -4, 9, HR(12), 7, K_HAIR); B(-7, HR(5), 8, 7, HR(12), 9, K_HAIR);
        Rc(-5, HR(15), -5, 2, HR(16), 0, K_SKIN2);            // shine on the bald head... (shade first)
        Rc(-4, HR(15), -6, -1, HR(16), -3, K_X5);             // ...then the shine
        eyes(6, true);
        B(-6, HR(9), -9, -1, HR(11), -8, K_X1); B(1, HR(9), -9, 6, HR(11), -8, K_X1);            // bushy brows
        B(-1, HR(4), -10, 1, HR(7), -8, K_X4); B(-2, HR(4), -9, 2, HR(5), -8, K_X4);            // big nose
        // moustache and the great beard
        B(-6, HR(3), -10, 6, HR(5), -8, K_X1); B(-7, HR(1), -10, -5, HR(4), -8, K_X1); B(5, HR(1), -10, 7, HR(4), -8, K_X1);
        B(-7, HR(-7), -10, 7, HR(4), -6, K_X1);
        B(-8, HR(-2), -9, 8, HR(6), -3, K_X1);
        B(-6, HR(-9), -10, 6, HR(-7), -7, K_X1); B(-4, HR(-10), -10, 4, HR(-9), -8, K_X1);
        for (int y = HR(-10); y < HR(3); y++) for (int x = -7; x < 7; x += 3) if (Gt(x, y, -10)) V(x, y, -10, K_X2);
        Rc(-8, HR(-10), -10, 8, HR(-8), -5, K_X2);
        // two braids with gold rings
        for (int s = 0; s < 2; s++) {
            int x0 = s ? 2 : -5;
            B(x0, HR(-16), -10, x0 + 3, HR(-10), -7, K_X1);
            Rc(x0, HR(-16), -10, x0 + 3, HR(-10), -7, ((s ? 1 : 0) & 1) ? K_X2 : K_X1);
            for (int y = HR(-15); y < HR(-10); y += 2) Rc(x0, y, -10, x0 + 3, y + 1, -7, K_X2);
            B(x0, HR(-13), -11, x0 + 3, HR(-11), -6, K_X3); V(x0 + 1, HR(-12), -12, K_X5);
            B(x0, HR(-17), -9, x0 + 3, HR(-16), -8, K_X2);
        }
        Rc(-2, HR(2), -10, 2, HR(3), -9, K_MOUTH);
        ears(K_SKIN);
        break;
    case CH_YUKI:
        headShell(K_HAIR, 1);
        // blue face patch
        for (int r = 1; r < 11; r++) for (int x = -6; x < 6; x++) {
            bool corner = (r == 1 || r == 10) && (x == -6 || x == 5);
            if (!corner) face(x, r, K_SKIN);
        }
        faceRow(-6, 6, 1, K_X5);
        // shaggy fringe hanging over the face
        for (int x = -7; x < 7; x++) { int dip = (hsh((unsigned)(x * 31 + 7)) % 3); for (int r = 10 - dip; r < 12; r++) face(x, r, K_HAIR); }
        B(-7, HR(10), -9, 7, HR(13), -8, K_HAIR);
        for (int x = -7; x < 7; x += 2) V(x, HR(9 + (x & 2 ? 0 : 1)), -9, K_HAIR);
        // fur tufts round the outline (clumps of 2, so the mesh stays light)
        for (int y = HR(2); y < HR(16); y += 2) for (int z = -6; z < 8; z += 2) {
            if (hsh((unsigned)(y * 13 + z * 7)) % 3 == 0) B(-9, y, z, -8, y + 2, z + 2, K_HAIR);
            if (hsh((unsigned)(y * 17 + z * 5 + 99)) % 3 == 0) B(8, y, z, 9, y + 2, z + 2, K_HAIR);
        }
        for (int z = -6; z < 8; z += 2) for (int x = -7; x < 7; x += 2) if (hsh((unsigned)(x * 19 + z * 23 + 5)) % 3 == 0) B(x, HR(16), z, x + 2, HR(17), z + 2, K_HAIR);
        for (int y = HR(1); y < HR(16); y++) for (int x = -7; x < 7; x += 3) if (Gt(x, y, 7)) V(x, y, 7, K_HAIR2);
        for (int y = HR(2); y < HR(15); y += 3) for (int x = -6; x < 6; x += 4) B(x + (y & 2), y, 8, x + 2 + (y & 2), y + 2, 9, K_HAIR);
        // little curled horns
        if (!hatCoversTop()) for (int s = 0; s < 2; s++) {
            int sx = s ? 1 : -1, bx = s ? 6 : -8;
            B(bx, HR(15), -3, bx + 2, HR(18), 0, K_X2);
            B(bx + sx * 2, HR(17), -3, bx + 2 + sx * 2, HR(19), -1, K_X2);
            V(bx + sx * 3 + (s ? 0 : 1), HR(19), -2, K_X3); V(bx + sx * 4 + (s ? 0 : 1), HR(19), -2, K_X3);
        }
        eyes(5, false);
        faceRow(-2, 2, 2, K_X1); face(-2, 3, K_X1); face(1, 3, K_X1);          // wide grin
        V(-2, HR(1), -9, K_X4); V(1, HR(1), -9, K_X4);                          // fangs
        faceRow(-6, -4, 3, K_BLUSH); faceRow(4, 6, 3, K_BLUSH);
        break;
    case CH_SPORE:
        headShell(K_SKIN, 1);
        // the big cap: a dome wider than the head, gills underneath, white spots
        Ell(0, (float)HR(10), 0.5f, 13.5f, 9.5f, 13.0f, HR(10), K_HAIR);
        for (int z = -14; z < 15; z++) for (int x = -14; x < 14; x++) {
            if (!Gt(x, HR(10), z)) continue;
            float a = atan2f(z + 0.5f, x + 0.5f), rr = sqrtf((x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f));
            if (rr > 8.5f && rr < 12.6f) V(x, HR(10), z, ((int)floorf(a * 5.0f) & 1) ? K_X2 : K_X3);
        }
        static const float SP[9][3] = { { -6, 18, -8 }, { 5, 19, -7 }, { 0, 21, -2 }, { -10, 15, 1 }, { 10, 16, 2 }, { -5, 19, 7 }, { 6, 18, 8 }, { 0, 16, -12 }, { 1, 20, 4 } };
        for (int i = 0; i < 9; i++)
            for (int y = HR(10); y < HR(22); y++) for (int z = -14; z < 15; z++) for (int x = -14; x < 14; x++) {
                float dx = x + 0.5f - SP[i][0], dy = y + 0.5f - HR((int)SP[i][1]), dz = z + 0.5f - SP[i][2];
                if (dx * dx + dy * dy + dz * dz < (i < 3 ? 6.5f : 4.5f) && Gt(x, y, z) == K_HAIR) V(x, y, z, K_X1);
            }
        Rc(-14, HR(11), -14, 14, HR(13), 15, K_HAIR2);
        for (int x = -14; x < 14; x++) for (int z = -14; z < 15; z++) if (Gt(x, HR(11), z) == K_X1) V(x, HR(11), z, K_HAIR2);
        // a face under the cap: big round eyes, rosy cheeks
        for (int s = 0; s < 2; s++) {                     // big round eyes with a shine
            int x0 = s ? 2 : -5;
            faceRow(x0 + 1, x0 + 2, 8, K_EYE); faceRow(x0, x0 + 3, 7, K_EYE); faceRow(x0, x0 + 3, 6, K_EYE); faceRow(x0 + 1, x0 + 2, 5, K_EYE);
            face(x0, 7, K_EYEHI);
        }
        faceRow(-7, -5, 3, K_BLUSH); faceRow(-7, -5, 4, K_BLUSH); faceRow(5, 7, 3, K_BLUSH); faceRow(5, 7, 4, K_BLUSH);
        mouthSmile(2);
        break;
    case CH_BOLT:
        headShell(K_SKIN, 0);
        // panel seams and darker edges
        Rc(-8, HR(15), -8, 8, HR(16), 8, K_HAIR3); Rc(-8, HR(8), -8, 8, HR(9), 8, K_HAIR);
        for (int z = -8; z < 8; z++) { V(-8, HR(8), z, K_HAIR2); V(7, HR(8), z, K_HAIR2); }
        // visor: dark glass in a raised bezel, glowing eyes
        B(-7, HR(4), -9, 7, HR(13), -8, K_HAIR);
        B(-6, HR(5), -9, 6, HR(12), -8, K_X2);
        for (int s = 0; s < 2; s++) {
            int x0 = s ? 1 : -5;
            B(x0, HR(7), -9, x0 + 4, HR(10), -8, K_EYE); V(x0, HR(7), -9, K_X2); V(x0 + 3, HR(7), -9, K_X2);
            V(x0 + 1, HR(9), -9, K_X5);
        }
        // mouth grille
        for (int x = -4; x < 4; x++) B(x, HR(1), -9, x + 1, HR(3), -8, (x & 1) ? K_X3 : K_HAIR2);
        // brass bolts and ear lights
        V(-7, HR(14), -9, K_X4); V(6, HR(14), -9, K_X4); V(-7, HR(2), -9, K_X4); V(6, HR(2), -9, K_X4);
        for (int s = 0; s < 2; s++) {
            int x0 = s ? 8 : -10;
            B(x0, HR(5), -3, x0 + 2, HR(10), 2, K_HAIR); B(s ? x0 + 1 : x0, HR(6), -2, s ? x0 + 2 : x0 + 1, HR(9), 1, K_X1);
        }
        if (!hatCoversTop()) { B(-1, HR(16), 2, 1, HR(21), 4, K_HAIR2); B(-2, HR(21), 1, 2, HR(24), 5, K_X1); }   // antenna
        break;
    default:   // CH_NOVA
        headShell(K_SKIN, 1);
        hairCap(11, -8, 5);
        // long nebula hair down the back
        B(-8, HR(-10), 4, 8, HR(12), 10, K_HAIR);
        B(-6, HR(-13), 5, 6, HR(-10), 9, K_HAIR2);
        for (int y = HR(-13); y < HR(17); y++) for (int z = -8; z < 11; z++) for (int x = -9; x < 9; x++) {
            int c = Gt(x, y, z);
            if (c != K_HAIR && c != K_HAIR2) continue;
            unsigned h = hsh((unsigned)(x * 73 + y * 151 + z * 37));
            if (h % 23 == 0) V(x, y, z, K_X1);
            else if (((x + 20) % 4 == 0) && z >= 9) V(x, y, z, ((y + 40) % 8 < 3) ? K_X3 : K_HAIR3);
        }
        faceRow(-7, -1, 10, K_HAIR); faceRow(1, 7, 10, K_HAIR); faceRow(-7, -5, 9, K_HAIR); faceRow(5, 7, 9, K_HAIR);
        // forehead star
        face(-1, 10, K_X2); face(0, 10, K_X2); face(-1, 11, K_X2); face(0, 11, K_X2); V(-1, HR(12), -8, K_X2); V(0, HR(9), -8, K_X2);
        eyes(5, false);
        faceRow(-5, -2, 8, K_BROW); faceRow(2, 5, 8, K_BROW);
        mouthSmile(2);
        face(-6, 4, K_X1); face(5, 4, K_X1); face(-5, 3, K_X1);                    // star freckles
        // pointed elf ears
        for (int s = 0; s < 2; s++) {
            int sx = s ? 1 : -1, bx = s ? 8 : -9;
            B(bx, HR(5), -2, bx + 1, HR(9), 1, K_SKIN);
            B(bx + sx, HR(7), -2, bx + sx + 1, HR(11), 0, K_SKIN);
            B(bx + sx * 2, HR(9), -2, bx + sx * 2 + 1, HR(12), -1, K_SKIN2);
        }
        break;
    }
    (void)d;
}

// ===================================================================
//  Hats (T = HTOP: the first row above the head; head is x/z -8..8)
// ===================================================================
static void buildHat(void) {
    int T = HTOP;
    switch (HAT) {
    case 0:   // Miner Helmet: hard hat with a ridge, brim, rivets and a lamp
        Ell(0, (float)(T - 5), 0, 9.8f, 9.4f, 9.8f, T - 5, KH(0));
        Disc(T - 5, 0, 10.8f, 0, KH(1));
        B(-6, T - 5, -13, 6, T - 4, -9, KH(1));
        for (int z = -9; z < 10; z++) for (int y = T + 6; y >= T - 4; y--) if (Gt(0, y, z) || Gt(-1, y, z)) { V(-1, y + 1, z, KH(1)); V(0, y + 1, z, KH(1)); break; }
        for (int i = 0; i < 8; i++) { float a = i * 0.785f + 0.39f; V((int)floorf(cosf(a) * 9.6f), T - 3, (int)floorf(sinf(a) * 9.6f), KH(3)); }
        B(-3, T - 4, -11, 3, T + 1, -9, KH(3)); B(-2, T - 3, -12, 2, T, -11, KH(2)); V(-2, T, -12, KH(3)); V(1, T, -12, KH(3));
        break;
    case 1: break;   // No Hat
    case 2:   // Cowboy: wide brim curled at the sides, pinched crown, band with a silver concho
        Disc(T - 4, 0, 13.6f, 0, KH(0));
        for (int z = -14; z < 14; z++) for (int x = -14; x < 14; x++) {
            if (!Gt(x, T - 4, z)) continue;
            float ax = fabsf(x + 0.5f);
            if (ax > 10.5f) V(x, T - 3, z, KH(1));
            if (ax > 12.0f) V(x, T - 2, z, KH(1));
        }
        Disc(T - 4, 12.4f, 13.6f, 0, KH(1));
        for (int y = T - 3; y < T + 7; y++) {
            float r = y < T + 5 ? 8.6f : 8.6f - (y - T - 4) * 1.3f;
            for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) {
                float dx = x + 0.5f, dz = (z + 0.5f) * 1.12f;
                if (dx * dx + dz * dz <= r * r) V(x, y, z, KH(0));
            }
        }
        B(-1, T + 5, -7, 1, T + 7, 7, 0);                       // the crease on top
        B(-9, T + 3, -2, -8, T + 6, 2, 0); B(8, T + 3, -2, 9, T + 6, 2, 0);   // pinches
        for (int y = T - 3; y < T - 1; y++) for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) if (Gt(x, y, z) == KH(0)) V(x, y, z, KH(2));
        B(-6, T - 3, -10, -3, T, -9, KH(3)); V(-5, T - 2, -11, KH(4));
        break;
    case 3:   // Wool Beanie: ribbed cuff, stripe, pom-pom
        Ell(0, (float)(T - 4), 0, 9.6f, 10.5f, 9.6f, T - 5, KH(0));
        for (int y = T - 5; y < T - 1; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) {
            float d = (x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f);
            if (d <= 10.4f * 10.4f && d >= 8.0f * 8.0f) V(x, y, z, ((int)floorf(atan2f(z + 0.5f, x + 0.5f) * 6.0f) & 1) ? KH(2) : KH(3));
        }
        for (int y = T + 1; y < T + 3; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) if (Gt(x, y, z) == KH(0)) V(x, y, z, KH(1));
        Ell(0, (float)(T + 7.5f), 0, 3.6f, 3.4f, 3.6f, T + 3, KH(2));
        for (int y = T + 4; y < T + 11; y++) for (int z = -4; z < 4; z++) for (int x = -4; x < 4; x++)
            if (Gt(x, y, z) == KH(2) && hsh((unsigned)(x * 7 + y * 31 + z * 3)) % 4 == 0) V(x, y, z, KH(3));
        break;
    case 4:   // Viking Helm: steel dome, gold band and crest, nose guard, curved horns
        Ell(0, (float)(T - 4), 0, 9.5f, 9.8f, 9.5f, T - 5, KH(0));
        for (int y = T - 5; y < T - 2; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) if (Gt(x, y, z)) V(x, y, z, KH(2));
        for (int i = 0; i < 10; i++) { float a = i * 0.628f; V((int)floorf(cosf(a) * 9.4f), T - 4, (int)floorf(sinf(a) * 9.4f), KH(4)); }
        for (int z = -9; z < 10; z++) for (int y = T + 6; y >= T - 3; y--) if (Gt(0, y, z) || Gt(-1, y, z)) { B(-1, y + 1, z, 1, y + 2, z + 1, KH(2)); break; }
        B(-1, T - 11, -11, 1, T - 4, -9, KH(2));
        for (int s = 0; s < 2; s++) {      // horns: out, then up and forward, tapering, darker tips
            int sx = s ? 1 : -1;
            static const int HX[9] = { 9, 10, 11, 12, 13, 13, 13, 12, 12 }, HY[9] = { -1, 0, 1, 2, 3, 5, 7, 9, 10 }, HZ[9] = { 0, 0, 0, -1, -1, -2, -3, -4, -5 }, HS[9] = { 3, 3, 3, 3, 2, 2, 2, 1, 1 };
            for (int i = 0; i < 9; i++) {
                int x = s ? HX[i] - HS[i] / 2 : -HX[i] - (HS[i] + 1) / 2, y = T + HY[i] - 2, z = HZ[i] - HS[i] / 2;
                B(x, y, z, x + HS[i], y + HS[i], z + HS[i], i >= 7 ? KH(3) : KH(1));
            }
            (void)sx;
        }
        break;
    case 5:   // Wizard Hat: floppy brim, a cone that bends back, stars and a moon
        Disc(T - 4, 0, 13.0f, 0, KH(1));
        for (int z = -13; z < 13; z++) for (int x = -13; x < 13; x++) if (Gt(x, T - 4, z) && fabsf(x + 0.5f) > 10.5f) { V(x, T - 4, z, 0); V(x, T - 5, z, KH(1)); }
        for (int y = T - 3; y < T + 16; y++) {
            float f = (y - (T - 3)) / 19.0f;
            float r = 8.8f * (1 - f) + 0.9f, cz = f * f * 6.5f;
            for (int z = -10; z < 16; z++) for (int x = -10; x < 10; x++) {
                float dx = x + 0.5f, dz = z + 0.5f - cz;
                if (dx * dx + dz * dz <= r * r) V(x, y, z, KH(0));
            }
        }
        B(-1, T + 15, 6, 1, T + 16, 9, KH(0)); B(-1, T + 14, 8, 1, T + 15, 10, KH(0));   // drooping tip
        for (int y = T - 3; y < T - 1; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) if (Gt(x, y, z) == KH(0)) V(x, y, z, KH(1));
        // gold stars and a crescent moon
        { static const int ST[6][3] = { { -3, 2, -9 }, { 4, 6, -7 }, { -5, 8, -4 }, { 2, 11, -2 }, { 6, 1, 4 }, { -6, 4, 6 } };
          for (int i = 0; i < 6; i++) for (int dz = -2; dz < 3; dz++) {
              int x = ST[i][0], y = T + ST[i][1], z = ST[i][2] + dz;
              if (Gt(x, y, z) == KH(0)) { V(x, y, z, KH(2)); break; }
          } }
        for (int dz = -10; dz < -6; dz++) {
            if (Gt(-1, T + 3, dz) == KH(0)) { V(-1, T + 3, dz, KH(2)); V(0, T + 4, dz, KH(2)); V(0, T + 2, dz, KH(2)); }
        }
        Rc(-2, T - 3, -10, 2, T - 1, -8, KH(2));
        break;
    case 6:   // Fox Ears on a headband: orange outside, pink inside, white tufts, dark tips
        for (int z = -2; z < 1; z++) for (int x = -8; x < 8; x++) {
            int y = T - 1 + (fabsf(x + 0.5f) < 6.0f ? 1 : 0);
            if (fabsf(x + 0.5f) >= 7.0f) y = T - 4;
            V(x, y, z, KH(3));
        }
        for (int s = 0; s < 2; s++) {
            int xc = s ? 4 : -5;
            for (int h = 0; h < 9; h++) {
                int w = 6 - (h * 6) / 9; if (w < 1) w = 1;
                int x0 = xc - w / 2 + (s ? h / 3 : -h / 3);
                B(x0, T + h, -2, x0 + w, T + h + 1, 1, h >= 7 ? KH(4) : KH(0));
                if (h < 6 && w >= 3) B(x0 + 1, T + h, -3, x0 + w - 1, T + h + 1, -2, h < 2 ? KH(2) : KH(1));
            }
        }
        break;
    case 7:   // Top Hat: curled brim, tall crown with a slight flare, red band, gold buckle
        Disc(T - 4, 0, 11.6f, 0, KH(1));
        for (int z = -12; z < 12; z++) for (int x = -12; x < 12; x++) if (Gt(x, T - 4, z) && fabsf(x + 0.5f) > 9.5f) V(x, T - 3, z, KH(1));
        for (int y = T - 3; y < T + 12; y++) {
            float r = y > T + 9 ? 8.4f : 7.8f;
            for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) { float dx = x + 0.5f, dz = z + 0.5f; if (dx * dx + dz * dz <= r * r) V(x, y, z, KH(0)); }
        }
        for (int y = T - 3; y < T + 1; y++) for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) if (Gt(x, y, z) == KH(0)) V(x, y, z, KH(2));
        B(-2, T - 3, -9, 2, T + 1, -8, KH(3)); B(-1, T - 2, -9, 1, T, -8, KH(2));
        Rc(-5, T + 11, -5, 4, T + 12, 4, KH(1));
        break;
    case 8:   // Royal Crown: velvet cap, gold band with gems, eight points with pearls, orb on top
        Ell(0, (float)(T - 3), 0, 7.5f, 7.0f, 7.5f, T - 3, KH(4));
        for (int y = T - 4; y < T + 1; y++) Disc(y, 7.6f, 9.4f, 0, KH(0));
        Disc(T - 4, 8.6f, 9.6f, 0, KH(1));
        for (int i = 0; i < 8; i++) {
            float a = i * 0.785f;
            int cx = (int)floorf(cosf(a) * 8.6f), cz = (int)floorf(sinf(a) * 8.6f);
            for (int h = 0; h < 5; h++) { int w = h < 2 ? 2 : 1; B(cx - w / 2, T + 1 + h, cz - w / 2, cx - w / 2 + w, T + 2 + h, cz - w / 2 + w, KH(0)); }
            V(cx, T + 6, cz, KH(5));
            float a2 = a + 0.39f;
            int gx = (int)floorf(cosf(a2) * 9.4f), gz = (int)floorf(sinf(a2) * 9.4f);
            B(gx, T - 3, gz, gx + 1, T - 1, gz + 1, (i % 3 == 0 ? KH(2) : i % 3 == 1 ? KH(3) : KH(6)));
        }
        Ell(-0.0f, (float)(T + 5.5f), 0, 2.2f, 2.2f, 2.2f, T + 3, KH(0)); B(-1, T + 7, 0, 1, T + 9, 1, KH(0)); B(-2, T + 8, 0, 2, T + 9, 1, KH(0));
        break;
    case 9:   // Halo: a glowing ring (it floats and spins in actors3d)
        Disc(T + 4, 5.2f, 7.6f, 0, KH(0));
        Disc(T + 4, 6.0f, 6.9f, 0, KH(1));
        break;
    case 10:  // Drip Cap: dark cap with a flat brim, gold drips, icy gem
        Ell(0, (float)(T - 4), 0, 9.6f, 9.2f, 9.6f, T - 4, KH(0));
        B(-7, T - 4, -16, 7, T - 3, -8, KH(0));
        for (int x = -7; x < 7; x++) { V(x, T - 4, -16, KH(1)); }
        B(-6, T - 5, -15, 6, T - 4, -8, KH(1));
        for (int i = 0; i < 24; i++) {                       // drips round the crown
            float a = i * 0.2618f;
            int x = (int)floorf(cosf(a) * 9.6f), z = (int)floorf(sinf(a) * 9.6f);
            int len = 1 + (int)(hsh((unsigned)i * 7u) % 4);
            for (int k = 0; k < len; k++) if (z > -8) V(x, T - 3 + k, z, KH(1));
        }
        for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++)
            for (int y = T - 4; y < T - 2; y++) if (Gt(x, y, z) == KH(0) && z > -8) V(x, y, z, KH(1));
        B(-1, T + 5, -1, 1, T + 6, 1, KH(1));
        B(-2, T, -10, 2, T + 3, -9, KH(2)); V(-1, T + 3, -10, KH(1)); V(0, T - 1, -10, KH(1));
        break;
    case 11: {  // Bucket Hat: soft olive crown tapering a little to a flat top, a brim that slopes
                // down all round with stitched rings, a leather band, a red-and-white lure hooked on
        for (int y = T - 4; y < T + 4; y++) {
            float r = 9.2f - (y - (T - 4)) * 0.16f;
            for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) {
                float dx = x + 0.5f, dz = z + 0.5f;
                if (dx * dx + dz * dz <= r * r) V(x, y, z, y >= T + 3 ? KH(1) : KH(0));
            }
        }
        Disc(T + 3, 0, 7.2f, 0, KH(0));                                  // the top, with a seam ring round it
        Disc(T - 4, 9.0f, 10.8f, 0, KH(0));                              // the brim, stepping down and out
        Disc(T - 5, 10.2f, 12.4f, 0, KH(0));
        Disc(T - 6, 11.8f, 13.6f, 0, KH(1));
        Disc(T - 4, 10.0f, 10.5f, 0, KH(1)); Disc(T - 5, 11.6f, 12.0f, 0, KH(1));   // stitching
        for (int y = T - 3; y < T; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) {
            float d = (x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f);
            if (Gt(x, y, z) == KH(0) && d >= 8.2f * 8.2f) V(x, y, z, KH(2));
        }
        // the lure, hooked into the band at the front right: red head, white body, silver hook
        B(6, T - 3, -9, 8, T - 1, -7, KH(3)); B(6, T - 1, -9, 8, T + 1, -7, KH(4)); V(6, T + 1, -8, KH(3));
        V(8, T - 3, -9, KH(5)); V(8, T - 4, -9, KH(5)); V(8, T - 5, -10, KH(5)); V(7, T - 5, -10, KH(5));
        V(7, T + 1, -7, KH(5)); V(7, T + 2, -6, KH(5));
        break; }
    case 12: {  // Pith Helmet: khaki dome with seams, green band, a long front-and-back brim,
                // brass vent on top and a chin strap
        Ell(0, (float)(T - 4), 0, 9.6f, 10.2f, 10.2f, T - 5, KH(0));
        for (int z = -16; z < 16; z++) for (int x = -13; x < 13; x++) {          // oval brim, longer at the front and back
            float dx = x + 0.5f, dz = (z + 0.5f) / 1.35f, d = dx * dx + dz * dz;
            if (d <= 12.4f * 12.4f && !Gt(x, T - 5, z)) V(x, T - 5, z, KH(1));
            if (d > 11.2f * 11.2f && d <= 12.4f * 12.4f) V(x, T - 6, z, KH(1));  // turned-down edge
        }
        for (int y = T - 1; y < T + 7; y++) for (int z = -11; z < 11; z++) for (int x = -10; x < 10; x++)
            if (Gt(x, y, z) == KH(0) && (x == -1 || x == 0 || z == -1 || z == 0)) V(x, y, z, KH(1));   // seams
        for (int y = T - 4; y < T - 1; y++) for (int z = -11; z < 11; z++) for (int x = -10; x < 10; x++) {
            float d = (x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f) / 1.08f;
            if (Gt(x, y, z) == KH(0) || Gt(x, y, z) == KH(1)) if (d >= 7.8f * 7.8f) V(x, y, z, KH(2));
        }
        B(-1, T + 6, -1, 1, T + 8, 1, KH(3)); B(-2, T + 6, -2, 2, T + 7, 2, KH(3));     // the vent
        B(-2, T - 3, -11, 2, T - 1, -10, KH(3));                                         // badge on the band
        for (int s = 0; s < 2; s++) { int x = s ? 9 : -10; B(x, T - 9, -1, x + 1, T - 4, 1, KH(4)); }   // chin strap
        break; }
    case 13: {  // Team Bandana: tied snug over the head, white polka dots, a knot at the back
                // with two tails that hang down
        Ell(0, (float)(T - 4), 0, 9.0f, 8.6f, 9.2f, T - 5, KH(0));
        for (int y = T - 5; y < T - 3; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++) if (Gt(x, y, z)) V(x, y, z, KH(1));
        for (int y = T - 3; y < T + 5; y++) for (int z = -10; z < 10; z++) for (int x = -10; x < 10; x++)
            if (Gt(x, y, z) == KH(0) && hsh((unsigned)((x + 20) * 131 + (y + 40) * 17 + (z + 20) * 7)) % 9 == 0) V(x, y, z, KH(2));
        B(-2, T - 4, 8, 2, T - 1, 11, KH(1)); B(-1, T - 3, 11, 1, T - 2, 12, KH(0));     // the knot
        for (int i = 0; i < 7; i++) {                                                     // two tails, fluttering apart
            B(-3 - i / 3, T - 5 - i, 10 + i / 4, -1 - i / 3, T - 4 - i, 12 + i / 4, i == 6 ? KH(1) : KH(0));
            if (i < 6) B(1 + i / 3, T - 5 - i, 10 + i / 3, 3 + i / 3, T - 4 - i, 12 + i / 3, i == 5 ? KH(1) : KH(0));
        }
        V(-3, T - 7, 11, KH(2)); V(2, T - 6, 11, KH(2));
        break; }
    // ---- the rebirth worlds' hats (V1.7) ----
    case 14: {  // Ember Visor (Crimson): a forged iron helm with an ember crest and a visor pulled
                // down over the eyes, its slit glowing like a furnace door
        Ell(0, (float)(T - 4), 0, 9.8f, 9.4f, 10.0f, T - 5, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T - 5; y < T + 6; y++) {
            if (Gt(x, y, z) != KH(0)) continue;
            if (y < T - 3) V(x, y, z, KH(1));                                             // the brow band...
            else if ((x == -5 || x == 4) && y < T + 3) V(x, y, z, KH(1));                 // ...plate seams...
            else if (y >= T + 3 || (x < -5 && (z & 1) == 0 && y > T)) V(x, y, z, KH(4));  // ...light on the top
        }
        for (int i = 0; i < 12; i++) { float a = i * 0.5236f + 0.26f; V((int)floorf(cosf(a) * 9.8f), T - 4, (int)floorf(sinf(a) * 9.9f), KH(5)); }   // brass rivets
        for (int z = -10; z < 12; z++) {                                                  // the crest: a row of burning vents, taller at the back
            int h = 2 + (z + 10) / 5, y0 = T - 5;
            for (int y = T + 7; y >= T - 5; y--) if (Gt(0, y, z)) { y0 = y; break; }
            if (z > 9) y0 = T - 4 + (11 - z) * 2;
            for (int k = 0; k < h; k++) B(-1, y0 + 1 + k, z, 1, y0 + 2 + k, z + 1, z % 3 == 0 ? KH(6) : k == h - 1 ? KH(3) : k > 0 ? KH(2) : KH(7));
        }
        B(-9, T - 13, -11, 9, T - 4, -9, KH(0));                                      // the visor
        B(-9, T - 7, -12, 9, T - 6, -11, KH(4)); B(-7, T - 5, -12, 7, T - 4, -11, KH(1)); B(-9, T - 13, -12, 9, T - 12, -11, KH(1));
        B(-7, T - 11, -12, 7, T - 8, -11, KH(6));                                 // the slit's dark frame, the fire in it
        B(-6, T - 11, -13, -1, T - 9, -12, KH(2)); B(1, T - 11, -13, 6, T - 9, -12, KH(2));
        B(-5, T - 10, -13, -2, T - 9, -12, KH(3)); B(2, T - 10, -13, 5, T - 9, -12, KH(3));
        B(-1, T - 13, -13, 1, T - 7, -11, KH(5));                                 // brass nose ridge
        for (int k = 0; k < 3; k++) { V(-5 + k * 2, T - 13, -12, KH(7)); V(4 - k * 2, T - 13, -12, KH(7)); }   // breathing holes
        for (int q = 0; q < 2; q++) {                                                      // side guards and their hinges
            int x = q ? 9 : -10;
            B(x, T - 12, -10, x + 1, T - 4, -2, KH(1)); Rc(x, T - 12, -10, x + 1, T - 11, -2, KH(4));
            B(x, T - 9, -4, x + 1, T - 4, 3, KH(0));
            B(q ? 10 : -11, T - 8, -3, q ? 11 : -10, T - 5, 0, KH(5)); V(q ? 10 : -11, T - 7, -2, KH(2));
        }
        break; }
    case 15: {  // Frost Crown: shards of glacier ice standing in a silver band, a fur brim that
                // follows the head, icicles hanging at the back
        Ell(0, (float)(T - 4), 0, 8.2f, 5.0f, 8.2f, T - 4, KH(3));                           // a cap of snow
        for (int z = -12; z < 12; z++) for (int x = -12; x < 12; x++) {
            float dx = x + 0.5f, dz = z + 0.5f, d = sqrtf(sqrtf(dx * dx * dx * dx + dz * dz * dz * dz));
            if (d > 7.5f && d < 11.0f) V(x, T - 5, z, KH(6));
            if (d > 7.5f && d < 10.2f) B(x, T - 4, z, x + 1, T - 2, z + 1, KH(5));
        }
        for (int i = 0; i < 9; i++) {                                                         // fur tufts, hanging and standing
            int k = -10 + i * 5 / 2;
            B(k, T - 6, -11, k + 1, T - 5, -10, KH(6)); B(k, T - 6, 10, k + 1, T - 5, 11, KH(6)); B(-11, T - 6, k, -10, T - 5, k + 1, KH(6)); B(10, T - 6, k, 11, T - 5, k + 1, KH(6));
        }
        for (int i = 0; i < 10; i++) {                                                        // the shards: three steps each, leaning out, a lit and a deep facet
            float a = -1.5708f + i * 0.6283f, cs = cosf(a), sn = sinf(a);
            int h = i == 0 ? 16 : (i & 1 ? 12 : 8) - (int)(2.5f + 2.5f * sn), w = i == 0 || (i & 1) ? 4 : 3, y = T - 2;
            int x = (int)floorf(cs * 9.0f - w * 0.5f + 0.5f), z = (int)floorf(sn * 9.0f - w * 0.5f + 0.5f);
            for (int k = 0; k < w; k++) {                                                      // each step one voxel narrower, drawn in from the middle of the crown
                int sh = k == 0 ? h / 2 : k == w - 1 ? 2 : (h - h / 2 - 1) / (w - 2), sw = w - k, x1 = x + sw, z1 = z + sw, m = sw / 2;
                B(x, y, z, x1, y + sh, z1, k == w - 1 ? KH(3) : KH(0));
                if (m && k < w - 1) { if (i & 1) B(x, y, z, x + m, y + sh, z1, KH(1)); else B(x1 - m, y, z, x1, y + sh, z1, KH(2)); }
                y += sh;
                if (cs > 0.3f) x++;
                if (sn > 0.3f) z++;
            }
        }
        B(-1, T, -11, 1, T + 6, -10, KH(4));                                                  // light caught inside the tallest one
        B(-2, T - 5, -12, 2, T - 1, -11, KH(5)); B(-1, T - 4, -13, 1, T - 2, -12, KH(4));     // the heart of the crown
        for (int i = 0; i < 7; i++) {                                                         // icicles
            int x = -7 + i * 2 + (i > 3), len = 2 + (int)(hsh((unsigned)(i * 5 + 1)) % 4);
            B(x, T - 5 - len, 10, x + 1, T - 5, 11, KH(1)); V(x, T - 6 - len, 10, KH(3));
        }
        break; }
    case 16: {  // Spore Cap (Fungal): a wide spotted mushroom with gills underneath, spots that
                // glow at the heart, and two little ones growing on it
        static const unsigned char R[13] = { 15, 15, 15, 15, 14, 14, 12, 12, 10, 10, 7, 7, 4 };    // the cap's outline, from the rim up
        for (int i = 0; i < 13; i++) Disc(T - 4 + i, 0, R[i], 0, i < 2 ? KH(1) : i > 9 ? KH(5) : KH(0));
        Disc(T - 5, 0, 15, 0, KH(1));
        for (int z = -13; z < 13; z++) for (int x = -13; x < 13; x++) if (Gt(x, T - 5, z) && x * x + z * z < 160) V(x, T - 5, z, (abs(x) > abs(z) ? z : x) & 1 ? KH(3) : KH(4));   // gills
        static const signed char SPOT[10][4] = {                                              // spots on its skin: angle * 10, y (from T), size * 10
            { -16, 1, 34 }, { -7, 4, 27 }, { 2, 0, 32 }, { 11, 3, 30 }, { 19, 0, 30 }, { 27, 4, 27 }, { 33, 0, 32 }, { -23, 5, 26 }, { 5, 7, 24 }, { -12, 8, 24 } };
        for (int i = 0; i < 10; i++) {
            float a = SPOT[i][0] * 0.1f, r = R[SPOT[i][1] + 4], rs = SPOT[i][2] * 0.1f, cx = cosf(a) * r, cy = T + SPOT[i][1] + 0.5f, cz = sinf(a) * r;
            for (int y = T - 2; y <= (int)cy + 4; y++) for (int z = (int)cz - 5; z <= (int)cz + 5; z++) for (int x = (int)cx - 5; x <= (int)cx + 5; x++) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz, d2 = dx * dx + dy * dy + dz * dz;
                if (d2 <= rs * rs && Gt(x, y, z)) V(x, y, z, d2 < (rs - 1.1f) * (rs - 1.1f) ? KH(2) : KH(3));
            }
        }
        for (int q = 0; q < 4; q++) { int x0 = q == 0 ? -11 : q == 1 ? 10 : -10, z0 = q == 2 ? -11 : q == 3 ? 10 : -10; B(x0, T - 7, z0, q < 2 ? x0 + 1 : 10, T - 5, q < 2 ? 10 : z0 + 1, KH(3)); }   // the veil ring...
        for (int i = 0; i < 4; i++) { int k = -8 + i * 5; V(k, T - 8, -11, KH(3)); V(k, T - 8, 10, KH(3)); V(-11, T - 8, k, KH(3)); V(10, T - 8, k, KH(3)); }                              // ...and its tatters
        B(6, T + 4, 3, 8, T + 10, 5, KH(3)); B(4, T + 10, 1, 10, T + 11, 7, KH(6)); B(5, T + 11, 2, 9, T + 13, 6, KH(6)); V(6, T + 13, 3, KH(2)); V(4, T + 11, 4, KH(2));
        B(-7, T + 3, 7, -5, T + 8, 9, KH(3)); B(-8, T + 8, 6, -4, T + 10, 10, KH(6)); V(-7, T + 10, 7, KH(2));
        break; }
    case 17: {  // Star Diadem (Celestial): an open gold circlet that sweeps up to a glowing star,
                // sapphires round it, crescent moons at the temples, tiny stars adrift above
        for (int z = -13; z < 13; z++) for (int x = -13; x < 13; x++) {
            float dx = x + 0.5f, dz = z + 0.5f, d = sqrtf(sqrtf(dx * dx * dx * dx + dz * dz * dz * dz));      // follows the head, corners and all
            if (d < 9.6f || d > 11.2f) continue;
            int up = dz < 0 && fabsf(dx) < 7.0f ? (int)((7.0f - fabsf(dx)) * 0.75f) : 0;     // the peak at the front
            V(x, T - 5, z, KH(1)); V(x, T - 4, z, KH(0)); V(x, T - 3, z, KH(4));
            for (int k = 1; k <= up; k++) {
                bool rim = k == up || k == up - 1, web = (x + 20 + k) % 3 == 0;              // open filigree between the band and its rim
                if (rim || web) V(x, T - 3 + k, z, k == up ? KH(4) : KH(0));
            }
        }
        for (int i = 0; i < 9; i++) {                                                        // set stones: sapphire, amethyst
            float a = 0.1f + i * 0.7f - 0.35f;
            if (a > 4.2f && a < 5.2f) continue;
            float cs = cosf(a), sn = sinf(a), k = 11.4f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn));
            int x = (int)floorf(cs * k), z = (int)floorf(sn * k);
            B(x, T - 4, z, x + 1, T - 3, z + 1, i & 1 ? KH(6) : KH(3));
        }
        for (int dy = -6; dy <= 6; dy++) for (int dx = -5; dx <= 5; dx++) {                  // the star: four long points, a hot core
            int ax = abs(dx), ay = abs(dy);
            float f = (ax < ay ? ax : ay) * 2.2f + (ax < ay ? ay : ax * 1.2f);
            if (f <= 6.2f) V(dx, T + 5 + dy, -12, f < 3.0f ? KH(5) : KH(2));
            if (f <= 3.2f) V(dx, T + 5 + dy, -13, KH(5));
            if (f <= 4.6f) V(dx, T + 5 + dy, -11, KH(0));
        }
        for (int q = 0; q < 2; q++) {                                                         // crescent moons, a pearl hanging from each
            int x = q ? 11 : -12;
            for (int dy = -4; dy <= 4; dy++) for (int dz = -4; dz <= 4; dz++) {
                float a = dy * dy + dz * dz, b = (dy - 1.6f) * (dy - 1.6f) + (dz - 1.2f) * (dz - 1.2f);
                if (a <= 17.0f && b > 9.5f) V(x, T - 2 + dy, dz, KH(4));
            }
            V(x, T - 7, -1, KH(1)); V(x, T - 8, -1, KH(5)); V(x, T - 9, -1, KH(3));
        }
        static const signed char DRIFT[9][3] = { { -7, 5, -5 }, { 7, 7, -3 }, { -9, 4, 3 }, { 9, 3, 4 }, { -3, 8, 6 }, { 4, 6, 8 }, { 0, 10, 0 }, { -6, 9, 1 }, { 5, 10, 3 } };
        for (int i = 0; i < 9; i++) V(DRIFT[i][0], T + DRIFT[i][1], DRIFT[i][2], i % 3 == 0 ? KH(5) : i % 3 == 1 ? KH(2) : KH(3));
        break; }
    }
}

// ===================================================================
//  Outfits
// ===================================================================
typedef struct { unsigned char c[16][3]; unsigned short glow; } OutDef;   // O_* colors (O_SLV/O_SLV2 0 = same as top)
static const OutDef OUTDEF[W3_NUM_OUTFITS] = {
    { { {70, 120, 200}, {50, 90, 160}, {110, 160, 230}, {150, 95, 55}, {112, 70, 40}, {64, 46, 38}, {38, 28, 24},
        {235, 190, 70}, {196, 140, 90}, {178, 122, 76}, {226, 210, 180}, {0}, {0}, {0}, {0}, {0} }, 0 },              // Classic Overalls
    { { {70, 140, 70}, {50, 105, 50}, {100, 170, 95}, {160, 140, 95}, {125, 108, 70}, {84, 60, 40}, {50, 38, 26},
        {245, 205, 80}, {205, 60, 50}, {100, 70, 40}, {205, 210, 215}, {196, 178, 138}, {0}, {0}, {0}, {0} }, 0 },   // Forest Ranger
    { { {235, 205, 60}, {196, 160, 38}, {252, 228, 120}, {70, 115, 85}, {50, 88, 64}, {45, 70, 55}, {28, 46, 36},
        {140, 95, 55}, {232, 222, 192}, {60, 92, 140}, {0}, {0}, {0}, {0}, {0}, {0} }, 0 },                           // Fisher's Raincoat
    { { {228, 246, 252}, {180, 212, 228}, {255, 255, 255}, {214, 236, 246}, {170, 204, 222}, {90, 160, 190}, {60, 120, 150},
        {140, 230, 245}, {90, 190, 215}, {210, 252, 255}, {0}, {0}, {120, 240, 255}, {0}, {0}, {0} }, 1 << O_GLOW },    // Diamond Suit
    { { {55, 55, 66}, {38, 38, 46}, {84, 84, 100}, {34, 34, 42}, {22, 22, 28}, {170, 35, 45}, {118, 24, 32},
        {190, 36, 46}, {128, 24, 32}, {120, 120, 134}, {196, 200, 214}, {24, 24, 30}, {0}, {0}, {0}, {0} }, 0 },        // Shadow Ninja
    { { {205, 45, 40}, {148, 28, 30}, {238, 96, 62}, {80, 32, 30}, {56, 22, 20}, {235, 185, 60}, {178, 128, 38},
        {238, 188, 62}, {180, 130, 40}, {242, 232, 204}, {244, 160, 84}, {0}, {255, 200, 70}, {0}, {0}, {0} }, 1 << O_GLOW },  // Dragon Scale
    { { {255, 140, 40}, {212, 98, 24}, {248, 248, 252}, {240, 240, 245}, {188, 188, 200}, {42, 42, 52}, {236, 236, 240},
        {255, 140, 40}, {200, 206, 216}, {255, 222, 60}, {255, 120, 30}, {0}, {0}, {0}, {0}, {0} }, 0 },              // Speedrunner
    { { {250, 212, 70}, {206, 162, 38}, {255, 242, 160}, {240, 196, 60}, {190, 150, 40}, {64, 44, 22}, {36, 24, 12},
        {250, 250, 245}, {30, 30, 36}, {200, 40, 52}, {255, 250, 220}, {0}, {255, 255, 220}, {0}, {0}, {0} }, 1 << O_GLOW },  // Golden Suit
    { { {125, 55, 175}, {90, 36, 132}, {162, 94, 212}, {90, 36, 132}, {66, 26, 100}, {110, 46, 150}, {232, 192, 64},
        {232, 192, 64}, {182, 142, 42}, {246, 246, 240}, {30, 30, 36}, {0}, {225, 40, 70}, {0}, {0}, {0} }, 1 << O_GLOW },   // Royal Robes
    { { {42, 42, 115}, {30, 30, 84}, {70, 70, 160}, {48, 36, 112}, {34, 26, 84}, {46, 32, 104}, {30, 22, 70},
        {245, 225, 125}, {198, 168, 80}, {64, 44, 136}, {44, 30, 100}, {0}, {255, 242, 170}, {150, 205, 255}, {0}, {0} }, (1 << O_GLOW) | (1 << O_GLOW2) },   // Starweave
    { { {34, 32, 40}, {22, 20, 28}, {62, 58, 74}, {30, 28, 36}, {20, 18, 26}, {245, 245, 245}, {196, 196, 204},
        {245, 200, 60}, {190, 146, 36}, {170, 240, 255}, {255, 236, 150}, {0}, {170, 240, 255}, {0}, {0}, {0} }, 1 << O_GLOW },   // Drip Tracksuit
    { { {176, 182, 196}, {130, 136, 152}, {220, 226, 236}, {90, 94, 108}, {66, 70, 82}, {150, 156, 170}, {100, 104, 118},
        {232, 190, 70}, {40, 56, 120}, {230, 60, 60}, {110, 220, 255}, {90, 220, 110}, {220, 90, 230}, {255, 220, 90}, {0}, {0} },
      (1 << O_A3) | (1 << O_A4) | (1 << O_A5) | (1 << O_GLOW) | (1 << O_GLOW2) },                                                  // Keybearer Armor
    { { {236, 230, 214}, {200, 192, 172}, {250, 246, 236}, {96, 72, 52}, {72, 52, 38}, {70, 46, 30}, {48, 32, 22},
        {140, 84, 44}, {104, 60, 30}, {240, 200, 70}, {150, 120, 80}, {40, 140, 130}, {0}, {0}, {0}, {0} }, 0 },                   // Trader's Vest
    // the rebirth worlds' outfits (V1.7)
    { { {82, 76, 90}, {52, 47, 58}, {128, 122, 138}, {50, 40, 44}, {34, 27, 31}, {66, 58, 68}, {30, 25, 30},
        {214, 146, 64}, {150, 94, 40}, {104, 30, 28}, {150, 46, 32}, {228, 66, 26}, {255, 138, 34}, {255, 226, 128}, {70, 64, 78}, {0} },
      (1 << O_A5) | (1 << O_GLOW) | (1 << O_GLOW2) },                                                                              // Emberforge Plate
    { { {74, 144, 206}, {48, 104, 166}, {140, 200, 240}, {62, 74, 108}, {44, 53, 80}, {146, 108, 78}, {88, 62, 50},
        {250, 252, 255}, {206, 218, 236}, {246, 146, 52}, {198, 158, 104}, {40, 56, 92}, {150, 242, 255}, {0}, {0}, {0} }, 1 << O_GLOW },     // Glacier Parka
    { { {92, 126, 74}, {62, 92, 54}, {134, 172, 96}, {98, 74, 60}, {70, 52, 44}, {118, 86, 58}, {76, 54, 40},
        {228, 80, 118}, {166, 50, 86}, {242, 226, 198}, {200, 168, 146}, {54, 118, 74}, {190, 255, 130}, {110, 240, 214}, {112, 88, 66}, {84, 64, 50} },
      (1 << O_GLOW) | (1 << O_GLOW2) },                                                                                            // Mycelium Mantle
    { { {234, 238, 248}, {184, 192, 212}, {255, 255, 255}, {222, 228, 240}, {168, 176, 198}, {96, 84, 160}, {50, 46, 88},
        {116, 86, 208}, {76, 54, 152}, {248, 202, 82}, {126, 134, 156}, {244, 84, 92}, {104, 232, 255}, {255, 238, 160}, {0}, {0} },
      (1 << O_A5) | (1 << O_GLOW) | (1 << O_GLOW2) },                                                                              // Star Voyager Suit
};

// torso box with rounded vertical edges: x -TW..TW, z -TD..TD
static void roundBox(int x0, int y0, int z0, int x1, int y1, int z1, int r, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int ex = x - x0 < x1 - 1 - x ? x - x0 : x1 - 1 - x, ez = z - z0 < z1 - 1 - z ? z - z0 : z1 - 1 - z;
        if (ex + ez < r) continue;
        V(x, y, z, c);
    }
}
static void shell(int x0, int y0, int z0, int x1, int y1, int z1, int r, int c) {   // hollow rounded box (skirts)
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int ex = x - x0 < x1 - 1 - x ? x - x0 : x1 - 1 - x, ez = z - z0 < z1 - 1 - z ? z - z0 : z1 - 1 - z;
        if (ex + ez < r) continue;
        if (ex > 0 && ez > 0 && ex + ez > r) continue;
        V(x, y, z, c);
    }
}
// paint the front / back of the torso (covers the chamfers too)
static void FR(int x0, int y0, int x1, int y1, int c) { Rc(x0, y0, -TD, x1, y1, -TD + 2, c); }
static void BK(int x0, int y0, int x1, int y1, int c) { Rc(x0, y0, TD - 2, x1, y1, TD, c); }
static void AROUND(int y0, int y1, int c) { Rc(-TW - 1, y0, -TD - 1, TW + 1, y1, TD + 1, c); }
static void FP(int x0, int y0, int x1, int y1, int c) { B(x0, y0, -TD - 1, x1, y1, -TD, c); }   // protruding from the front

static void buildTorso(void) {
    roundBox(-TW, HIP, -TD, TW, NECK, TD, 2, KO(O_TOP));
    // round the shoulders
    for (int z = -TD; z < TD; z++) { V(-TW, NECK - 1, z, 0); V(TW - 1, NECK - 1, z, 0); }
    switch (OUT) {
    case 0:   // Classic Overalls
        AROUND(HIP, HIP + 5, KO(O_BOT));
        FR(-3, HIP, 3, NECK - 4, KO(O_BOT));
        FR(-4, NECK - 4, -2, NECK, KO(O_BOT)); FR(2, NECK - 4, 4, NECK, KO(O_BOT));
        Rc(-4, NECK - 2, -TD, -2, NECK, TD, KO(O_BOT)); Rc(2, NECK - 2, -TD, 4, NECK, TD, KO(O_BOT));
        BK(-4, HIP + 5, -2, NECK, KO(O_BOT)); BK(2, HIP + 5, 4, NECK, KO(O_BOT)); BK(-3, HIP + 5, 3, HIP + 7, KO(O_BOT));
        FR(-3, NECK - 5, 3, NECK - 4, KO(O_A2));
        FP(-2, HIP + 2, 2, HIP + 6, KO(O_BOT2)); FP(-2, HIP + 5, 2, HIP + 6, KO(O_A2));
        V(-4, NECK - 4, -TD - 1, KO(O_A1)); V(3, NECK - 4, -TD - 1, KO(O_A1));
        FR(-2, NECK - 1, 2, NECK, KO(O_TOP2));
        for (int x = -TW; x < TW; x += 2) Rc(x, HIP + 4, -TD, x + 1, HIP + 5, TD, KO(O_BOT2));
        break;
    case 1:   // Forest Ranger
        AROUND(HIP, HIP + 2, KO(O_BOT)); AROUND(HIP + 2, HIP + 3, KO(O_A3));
        FP(-1, HIP + 2, 1, HIP + 3, KO(O_A4));
        FP(-4, NECK - 7, -1, NECK - 4, KO(O_TOP2)); FP(1, NECK - 7, 4, NECK - 4, KO(O_TOP2));
        B(-4, NECK - 5, -TD - 2, -1, NECK - 4, -TD - 1, KO(O_TOP2)); B(1, NECK - 5, -TD - 2, 4, NECK - 4, -TD - 1, KO(O_TOP2));
        V(-3, NECK - 6, -TD - 2, KO(O_A1)); V(-2, NECK - 6, -TD - 2, KO(O_A1)); V(-3, NECK - 7, -TD - 2, KO(O_A1));
        V(2, NECK - 6, -TD - 2, KO(O_A4));
        FR(-1, HIP + 3, 0, NECK - 3, KO(O_TOP2));
        // red neckerchief
        FP(-3, NECK - 2, 3, NECK, KO(O_A2)); FP(-2, NECK - 3, 2, NECK - 2, KO(O_A2)); FP(-1, NECK - 4, 1, NECK - 3, KO(O_A2));
        Rc(-TW, NECK - 1, -TD, TW, NECK, TD, KO(O_A2));
        break;
    case 2:   // Fisher's Raincoat: coat skirt to the knees, toggles, collar, hood at the back
        shell(-TW - 1, HIP - 6, -TD - 1, TW + 1, HIP, TD + 1, 2, KO(O_TOP));
        Rc(-TW - 1, HIP - 6, -TD - 1, TW + 1, HIP - 5, TD + 1, KO(O_TOP2));
        B(-1, HIP - 6, -TD - 1, 0, NECK - 2, -TD + 1, KO(O_TOP2));
        for (int i = 0; i < 4; i++) { int y = HIP - 4 + i * 4; FP(-3, y, 0, y + 1, KO(O_A1)); V(0, y, -TD - 1, KO(O_A2)); }
        FP(-4, NECK - 3, 4, NECK, KO(O_TOP2)); V(-1, NECK - 1, -TD - 1, 0);
        B(-4, HIP - 3, -TD - 2, -2, HIP - 2, -TD - 1, KO(O_TOP2)); B(2, HIP - 3, -TD - 2, 4, HIP - 2, -TD - 1, KO(O_TOP2));
        B(-4, NECK - 4, TD, 4, NECK, TD + 2, KO(O_TOP)); B(-3, NECK - 3, TD + 1, 3, NECK, TD + 2, KO(O_A3));
        Rc(-TW - 1, HIP - 2, -TD - 1, TW + 1, HIP - 1, TD + 1, KO(O_TOP3));
        break;
    case 3:   // Diamond Suit: faceted chest plate with a glowing core
        AROUND(HIP, HIP + 2, KO(O_A2)); FP(-1, HIP, 1, HIP + 2, KO(O_A3));
        B(-4, HIP + 3, -TD - 1, 4, NECK - 1, -TD, KO(O_A1));
        for (int y = HIP + 3; y < NECK - 1; y++) for (int x = -4; x < 4; x++) {
            int cy = (HIP + 3 + NECK - 1) / 2;
            float d = fabsf(x + 0.5f) + fabsf(y + 0.5f - cy);
            if (d <= 2.0f) V(x, y, -TD - 2, KO(O_GLOW));
            else if (d <= 3.0f) V(x, y, -TD - 1, KO(O_A3));
            else if ((x < 0) != (y < cy)) V(x, y, -TD - 1, KO(O_A2));
        }
        Rc(-4, HIP + 3, -TD - 1, 4, HIP + 4, -TD, KO(O_A2));
        BK(-4, HIP + 3, 4, NECK - 1, KO(O_A1)); BK(-4, HIP + 3, 0, NECK - 1, KO(O_A2));
        Rc(-TW, NECK - 2, -TD, TW, NECK, TD, KO(O_TOP2));
        break;
    case 4: {  // Shadow Ninja: crossed wrap, red sash with a knot, katana on the back
        int top = NECK - 1;
        for (int y = HIP + 3; y <= top; y++) {
            int lx = -4 + (top - y) * 7 / (top - HIP - 3);
            if (lx > 3) lx = 3;
            Rc(lx, y, -TD, lx + 1, y + 1, -TD + 2, KO(O_A5));
        }
        FR(-2, NECK - 2, 1, NECK, KO(O_TOP3)); FR(-1, NECK - 3, 0, NECK - 2, KO(O_TOP3));
        AROUND(HIP, HIP + 3, KO(O_A1)); Rc(-TW, HIP + 1, -TD, TW, HIP + 2, TD, KO(O_A2));
        FP(-4, HIP, -1, HIP + 3, KO(O_A2));
        B(-4, HIP - 5, -TD - 1, -3, HIP, -TD, KO(O_A1)); B(-2, HIP - 4, -TD - 1, -1, HIP, -TD, KO(O_A1));
        // scarf round the neck (its tails are the back part)
        Rc(-TW, NECK - 2, -TD, TW, NECK, TD, KO(O_A1)); B(-3, NECK - 2, -TD - 1, 3, NECK, -TD, KO(O_A1));
        // katana: sheath from the left hip up past the right shoulder
        for (int i = 0; i < 22; i++) {
            float f = i / 21.0f;
            int x = (int)floorf(-6 + f * 12), y = (int)floorf(HIP - 2 + f * (NECK + 5 - HIP)), c = i < 15 ? KO(O_A5) : i == 15 ? KO(O_A4) : KO(O_A3);
            if (i < 15 && i % 5 == 2) c = KO(O_A2);
            B(x, y, TD, x + 2, y + 2, TD + 2, c);
        }
        break; }
    case 5:   // Dragon Scale: scales, a lighter segmented belly, gold collar and belt
        for (int y = HIP; y < NECK; y++) for (int z = -TD; z < TD; z++) for (int x = -TW; x < TW; x++) {
            if (Gt(x, y, z) != KO(O_TOP)) continue;
            int row = (y - HIP) / 3, ry = (y - HIP) % 3, sx = (x + 20 + row * 2) % 4;
            if ((ry == 0 && sx != 0) || (ry != 0 && sx == 0)) V(x, y, z, KO(O_TOP2));
        }
        FR(-2, HIP + 2, 2, NECK - 2, KO(O_A4));
        for (int y = HIP + 3; y < NECK - 2; y += 2) FR(-2, y, 2, y + 1, KO(O_TOP3));
        AROUND(HIP, HIP + 2, KO(O_A2)); FP(-1, HIP, 1, HIP + 2, KO(O_GLOW));
        Rc(-TW, NECK - 1, -TD, TW, NECK, TD, KO(O_A1)); FR(-3, NECK - 2, 3, NECK - 1, KO(O_A1)); FR(-2, NECK - 3, 2, NECK - 2, KO(O_A1));
        break;
    case 6:   // Speedrunner: track jacket, white side stripes, zipper, race bib on the back
        Rc(-TW, HIP, -2, -TW + 1, NECK, 2, KO(O_TOP3)); Rc(TW - 1, HIP, -2, TW, NECK, 2, KO(O_TOP3));
        FR(-1, HIP, 0, NECK, KO(O_A2)); V(-1, NECK - 3, -TD - 1, KO(O_A2));
        AROUND(HIP, HIP + 1, KO(O_TOP2));
        B(-3, NECK - 1, -TD + 1, 3, NECK + 1, -TD + 2, KO(O_TOP2)); B(-TW + 1, NECK - 1, -TD + 1, -3, NECK, TD - 1, KO(O_TOP2)); B(3, NECK - 1, -TD + 1, TW - 1, NECK, TD - 1, KO(O_TOP2));
        // lightning bolt on the chest
        FR(2, NECK - 4, 3, NECK - 3, KO(O_A3)); FR(1, NECK - 5, 3, NECK - 4, KO(O_A3)); FR(1, NECK - 6, 2, NECK - 5, KO(O_A3)); FR(0, NECK - 7, 2, NECK - 6, KO(O_A3));
        // race bib "1"
        BK(-3, HIP + 3, 3, NECK - 3, KO(O_TOP3));
        BK(-1, HIP + 4, 1, NECK - 4, KO(O_TOP)); BK(-2, NECK - 5, -1, NECK - 4, KO(O_TOP)); BK(-2, HIP + 4, 2, HIP + 5, KO(O_TOP));
        break;
    case 7: {  // Golden Suit: lapels, white shirt + bow tie, pocket square, coat tails
        int vb = NECK - 7;
        for (int y = vb; y < NECK; y++) {
            int hw = (y - vb + 1) * 4 / 7;
            FR(-hw, y, hw, y + 1, KO(O_A1));
            if (hw > 0) { FR(-hw - 1, y, -hw, y + 1, KO(O_TOP2)); FR(hw, y, hw + 1, y + 1, KO(O_TOP2)); }
        }
        FP(-2, NECK - 2, 2, NECK - 1, KO(O_A2)); B(-3, NECK - 3, -TD - 1, -2, NECK, -TD, KO(O_A2)); B(2, NECK - 3, -TD - 1, 3, NECK, -TD, KO(O_A2));
        V(-1, NECK - 4, -TD - 1, KO(O_A2)); V(-1, NECK - 6, -TD, KO(O_A2));
        V(-1, HIP + 2, -TD - 1, KO(O_A4)); V(-1, HIP + 5, -TD - 1, KO(O_A4));
        FP(-4, NECK - 6, -3, NECK - 4, KO(O_A3)); V(-3, NECK - 5, -TD - 1, KO(O_A3));
        B(-4, HIP - 7, TD - 1, -1, HIP, TD, KO(O_TOP)); B(1, HIP - 7, TD - 1, 4, HIP, TD, KO(O_TOP));
        B(-4, HIP - 7, TD - 1, -1, HIP - 6, TD, KO(O_TOP2)); B(1, HIP - 7, TD - 1, 4, HIP - 6, TD, KO(O_TOP2));
        Rc(-TW, HIP, -TD, TW, HIP + 1, TD, KO(O_TOP2));
        V(-TW + 1, NECK - 2, -TD + 1, KO(O_GLOW)); V(TW - 2, HIP + 4, TD - 1, KO(O_GLOW));
        break; }
    case 8:   // Royal Robes: robe to the shins, ermine mantle, gold trim and a chain medallion
        shell(-TW - 1, HIP - 8, -TD - 1, TW + 1, HIP, TD + 1, 2, KO(O_TOP));
        for (int y = HIP - 8; y < HIP - 4; y++) for (int z = -TD - 2; z < TD + 1; z++) for (int x = -TW - 2; x < TW + 2; x++) {
            if (Gt(x, y, z)) continue;
            int ex = x + TW + 2 < TW + 1 - x ? x + TW + 2 : TW + 1 - x, ez = z + TD + 2 < TD - z ? z + TD + 2 : TD - z;
            if (y < HIP - 6 && ex + ez >= 2 && (ex == 0 || ez == 0)) V(x, y, z, KO(O_TOP));
        }
        Rc(-TW - 2, HIP - 8, -TD - 2, TW + 2, HIP - 7, TD + 2, KO(O_A1));
        Rc(-2, HIP - 8, -TD - 2, 1, NECK, -TD + 1, KO(O_A1));
        Rc(-1, HIP - 8, -TD - 2, 0, NECK, -TD + 1, KO(O_A2));
        // ermine mantle over the shoulders
        roundBox(-TW - 1, NECK - 4, -TD - 1, TW + 1, NECK, TD + 1, 2, KO(O_A3));
        for (int y = NECK - 4; y < NECK; y++) for (int z = -TD - 1; z < TD + 1; z++) for (int x = -TW - 1; x < TW + 1; x++)
            if (Gt(x, y, z) == KO(O_A3) && hsh((unsigned)(x * 31 + y * 17 + z * 7)) % 7 == 0) V(x, y, z, KO(O_A4));
        // chain + medallion
        for (int i = 0; i < 4; i++) { V(-3 + i / 2, NECK - 5 - i, -TD - 1, KO(O_A1)); V(2 - i / 2, NECK - 5 - i, -TD - 1, KO(O_A1)); }
        B(-1, NECK - 10, -TD - 2, 1, NECK - 8, -TD - 1, KO(O_GLOW)); B(-2, NECK - 10, -TD - 1, 2, NECK - 7, -TD, KO(O_A1));
        AROUND(HIP, HIP + 2, KO(O_A1));
        break;
    case 9:   // Starweave: tunic sewn with stars, gold belt, star brooch, cloak over the shoulders
        for (int y = HIP; y < NECK; y++) for (int z = -TD; z < TD; z++) for (int x = -TW; x < TW; x++) {
            if (Gt(x, y, z) != KO(O_TOP)) continue;
            unsigned h = hsh((unsigned)(x * 97 + y * 13 + z * 41));
            if (h % 17 == 0) V(x, y, z, KO(O_GLOW)); else if (h % 23 == 0) V(x, y, z, KO(O_GLOW2)); else if (h % 7 == 0) V(x, y, z, KO(O_TOP3));
        }
        AROUND(HIP, HIP + 2, KO(O_A1)); FP(-2, HIP - 1, 2, HIP + 3, KO(O_A2)); B(-1, HIP, -TD - 2, 1, HIP + 2, -TD - 1, KO(O_GLOW));
        Rc(-TW, NECK - 3, -TD, -TW + 2, NECK, TD, KO(O_A3)); Rc(TW - 2, NECK - 3, -TD, TW, NECK, TD, KO(O_A3));
        FR(-3, NECK - 1, 3, NECK, KO(O_A1));
        B(-5, NECK - 3, -TD - 1, -3, NECK - 1, -TD, KO(O_GLOW));
        break;
    case 10:  // Drip Tracksuit: black track jacket, gold side stripes and zipper, a heavy gold
              // chain with an icy diamond pendant, a gold "D" on the back
        Rc(-TW, HIP, -2, -TW + 1, NECK, 2, KO(O_A1)); Rc(TW - 1, HIP, -2, TW, NECK, 2, KO(O_A1));
        FR(-1, HIP, 0, NECK - 1, KO(O_A2)); V(-1, NECK - 4, -TD - 1, KO(O_A1));     // zipper + its pull
        AROUND(HIP, HIP + 2, KO(O_TOP2));                                           // ribbed waistband
        B(-4, NECK - 1, -TD + 1, 4, NECK + 1, -TD + 2, KO(O_TOP2));                 // stand-up collar
        B(-TW + 1, NECK - 1, -TD + 1, -4, NECK, TD - 1, KO(O_TOP2)); B(4, NECK - 1, -TD + 1, TW - 1, NECK, TD - 1, KO(O_TOP2));
        for (int i = 0; i < 6; i++) {                                               // the chain, links alternating shades
            int c = (i & 1) ? KO(O_A2) : KO(O_A1);
            B(-4 + i / 2, NECK - 2 - i, -TD - 2, -3 + i / 2, NECK - 1 - i, -TD - 1, c);
            B(3 - i / 2, NECK - 2 - i, -TD - 2, 4 - i / 2, NECK - 1 - i, -TD - 1, c);
        }
        B(-2, NECK - 11, -TD - 2, 2, NECK - 7, -TD - 1, KO(O_A1));                  // pendant: gold setting...
        B(-1, NECK - 10, -TD - 3, 1, NECK - 8, -TD - 2, KO(O_GLOW));                // ...and the diamond
        V(-1, NECK - 8, -TD - 3, KO(O_A4));
        BK(-2, HIP + 4, -1, NECK - 4, KO(O_A1)); BK(-1, HIP + 4, 1, HIP + 5, KO(O_A1));
        BK(-1, NECK - 5, 1, NECK - 4, KO(O_A1)); BK(1, HIP + 5, 2, NECK - 5, KO(O_A1));
        break;
    case 11: {  // Keybearer Armor: steel plates, a breastplate with a gold key, gold-trimmed
                // belt set with the five world-key gems, blue cape (the back part)
        for (int y = HIP + 2; y < NECK - 7; y += 3) Rc(-TW, y, -TD, TW, y + 1, TD, KO(O_TOP2));   // plate seams
        B(-5, NECK - 8, -TD - 1, 5, NECK - 1, -TD, KO(O_TOP3));                    // breastplate
        Rc(-5, NECK - 8, -TD - 1, 5, NECK - 7, -TD, KO(O_TOP2)); Rc(-5, NECK - 2, -TD - 1, 5, NECK - 1, -TD, KO(O_A1));
        // the gold key on the breastplate: round bow, shaft, two teeth
        B(-1, NECK - 4, -TD - 2, 1, NECK - 2, -TD - 1, KO(O_A1)); B(-2, NECK - 3, -TD - 2, 2, NECK - 2, -TD - 1, KO(O_A1));
        V(-1, NECK - 3, -TD - 2, KO(O_GLOW2));
        B(-1, NECK - 8, -TD - 2, 0, NECK - 4, -TD - 1, KO(O_A1));
        V(0, NECK - 8, -TD - 2, KO(O_A1)); V(0, NECK - 6, -TD - 2, KO(O_A1));
        AROUND(HIP, HIP + 2, KO(O_BOT2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1));
        static const int GEM[5] = { O_A5, O_A3, O_A4, O_GLOW, O_GLOW2 };            // Haven, Crimson, Frost, Fungal, Celestial
        for (int i = 0; i < 5; i++) B(-5 + i * 2, HIP, -TD - 2, -4 + i * 2, HIP + 1, -TD - 1, KO(GEM[i]));
        Rc(-TW, NECK - 1, -TD, TW, NECK, TD, KO(O_TOP2));                           // gorget
        break; }
    case 12: {  // Trader's Vest: leather vest open over a white shirt, brass buttons, pockets,
                // a teal neck scarf, belt with a coin pouch
        int vb = HIP + 6;
        Rc(-TW, HIP, -TD, TW, NECK, TD, KO(O_A1));                                  // the vest all round...
        for (int y = vb; y < NECK; y++) {                                           // ...open down the front in a V
            int hw = 1 + (y - vb) * 3 / (NECK - vb);
            FR(-hw, y, hw, y + 1, KO(O_TOP));
        }
        FR(-1, HIP, 1, vb, KO(O_A2));                                               // the vest's front edges meet
        V(-2, HIP + 2, -TD - 1, KO(O_A3)); V(-2, HIP + 4, -TD - 1, KO(O_A3)); V(1, HIP + 2, -TD - 1, KO(O_A3)); V(1, HIP + 4, -TD - 1, KO(O_A3));
        FP(-5, HIP + 4, -3, HIP + 5, KO(O_A2)); FP(3, HIP + 4, 5, HIP + 5, KO(O_A2));   // pocket flaps
        FP(3, NECK - 5, 5, NECK - 4, KO(O_A2)); V(4, NECK - 4, -TD - 1, KO(O_A3));     // pencil in the breast pocket
        BK(-TW + 1, HIP + 2, TW - 1, NECK - 2, KO(O_A2)); BK(-TW + 2, HIP + 3, TW - 2, NECK - 3, KO(O_A1));   // stitched back panel
        AROUND(HIP, HIP + 1, KO(O_BOT2)); FP(-1, HIP, 1, HIP + 1, KO(O_A3));         // belt + buckle
        B(3, HIP - 4, -TD - 2, 6, HIP + 1, -TD, KO(O_A4)); Rc(3, HIP, -TD - 2, 6, HIP + 1, -TD, KO(O_A2));   // coin pouch
        V(4, HIP - 2, -TD - 3, KO(O_A3)); V(5, HIP - 3, -TD - 3, KO(O_A3));
        Rc(-TW, NECK - 1, -TD, TW, NECK, TD, KO(O_A5));                             // neck scarf, knot at the front
        FP(-2, NECK - 2, 2, NECK, KO(O_A5)); FP(-1, NECK - 4, 0, NECK - 2, KO(O_A5)); V(0, NECK - 5, -TD - 1, KO(O_A5));
        break; }
    case 13: {  // Emberforge Plate (Crimson): black iron split by glowing cracks, a furnace door for a
                // heart, a brass gorget, hanging tassets
        for (int c = 0; c < 6; c++) {                                               // the cracks wander down the plates
            int x = -TW + 1 + c * 2, y = NECK - 2 - (int)(hsh((unsigned)c) % 4), back = c & 1;
            for (int k = 0; k < 7; k++) {
                int z = back ? TD - 1 : -TD;
                if (Gt(x, y, z)) V(x, y, z, k % 3 == 1 ? KO(O_GLOW) : KO(O_A5));
                y--; if (hsh((unsigned)(c * 31 + k)) % 2) x += (hsh((unsigned)(c * 7 + k)) & 1) ? 1 : -1;
            }
        }
        for (int i = 0; i < 5; i++) { V(-TW, HIP + 3 + i * 2, -2 + i % 3, KO(O_A5)); V(TW - 1, HIP + 4 + i * 2, 1 - i % 3, KO(O_A5)); }
        B(-5, NECK - 9, -TD - 1, 5, NECK - 1, -TD, KO(O_TOP3));                      // breastplate, bevelled
        Rc(-5, NECK - 9, -TD - 1, 5, NECK - 8, -TD, KO(O_TOP2)); V(-5, NECK - 2, -TD - 1, 0); V(4, NECK - 2, -TD - 1, 0); V(-5, NECK - 9, -TD - 1, 0); V(4, NECK - 9, -TD - 1, 0);
        B(-3, NECK - 8, -TD - 2, 3, NECK - 2, -TD - 1, KO(O_A1));                    // the furnace: brass frame, fire, bars
        B(-2, NECK - 7, -TD - 2, 2, NECK - 3, -TD - 1, KO(O_GLOW)); B(-1, NECK - 7, -TD - 2, 1, NECK - 5, -TD - 1, KO(O_GLOW2));
        for (int y = NECK - 7; y < NECK - 3; y++) { V(-2, y, -TD - 3, KO(O_TOP2)); V(1, y, -TD - 3, KO(O_TOP2)); }
        Rc(-3, NECK - 8, -TD - 2, 3, NECK - 7, -TD - 1, KO(O_A2)); V(2, NECK - 5, -TD - 3, KO(O_A1));
        AROUND(HIP, HIP + 2, KO(O_A2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1));
        B(-2, HIP, -TD - 2, 2, HIP + 3, -TD, KO(O_A1)); B(-1, HIP + 1, -TD - 3, 1, HIP + 2, -TD - 2, KO(O_GLOW));
        for (int q = 0; q < 4; q++) {                                                // tassets: two at the front, one on each hip
            int x0 = q == 0 ? -TW - 1 : q == 1 ? 1 : q == 2 ? -TW - 2 : TW + 1, x1 = q == 0 ? -1 : q == 1 ? TW + 1 : x0 + 1;
            int z0 = q < 2 ? -TD - 2 : -3, z1 = q < 2 ? -TD - 1 : 3;
            B(x0, HIP - 5, z0, x1, HIP, z1, KO(O_TOP)); Rc(x0, HIP - 5, z0, x1, HIP - 4, z1, KO(O_A1)); Rc(x0, HIP - 2, z0, x1, HIP - 1, z1, KO(O_TOP2));
        }
        roundBox(-TW, NECK - 1, -TD - 1, TW, NECK + 1, TD + 1, 3, KO(O_A2)); Rc(-TW, NECK, -TD - 1, TW, NECK + 1, TD + 1, KO(O_A1));   // gorget
        B(-4, NECK, -TD + 1, 4, NECK + 1, TD - 1, 0);
        break; }
    case 14: {  // Glacier Parka (Frost): quilted down with a fur hem, toggles, big pockets, the hood
                // resting on your shoulders and an ice axe strapped across the back
        shell(-TW - 1, HIP - 5, -TD - 1, TW + 1, NECK - 2, TD + 1, 1, KO(O_TOP));    // puffier than the body
        for (int y = HIP - 5; y < NECK - 2; y++) if ((y - HIP + 60) % 4 == 0) Rc(-TW - 1, y, -TD - 1, TW + 1, y + 1, TD + 1, KO(O_TOP2));      // quilting
        Rc(-TW - 1, NECK - 5, -TD - 1, TW + 1, NECK - 4, TD + 1, KO(O_TOP3));
        shell(-TW - 2, HIP - 7, -TD - 2, TW + 2, HIP - 4, TD + 2, 1, KO(O_A1));       // fur hem
        for (int z = -TD - 2; z < TD + 2; z++) for (int x = -TW - 2; x < TW + 2; x++) if (Gt(x, HIP - 7, z) && (x + z + 40) % 4 == 0) V(x, HIP - 7, z, 0);        // tufts
        B(-1, HIP - 4, -TD - 2, 1, NECK - 2, -TD - 1, KO(O_A5));                      // the placket with its toggles
        for (int i = 0; i < 4; i++) { int y = HIP - 2 + i * 4; B(-2, y, -TD - 3, 2, y + 1, -TD - 2, KO(O_A3)); V(-3, y, -TD - 2, KO(O_A4)); V(2, y, -TD - 2, KO(O_A4)); }
        for (int q = 0; q < 2; q++) {                                                 // pockets with fur flaps
            int x = q ? 2 : -TW;
            B(x, HIP - 1, -TD - 2, x + TW - 2, HIP + 3, -TD - 1, KO(O_TOP2)); B(x, HIP + 3, -TD - 2, x + TW - 2, HIP + 4, -TD - 1, KO(O_A1));
        }
        roundBox(-TW - 1, NECK - 3, -TD - 2, TW + 1, NECK, TD + 2, 1, KO(O_A1));      // the fur ruff, in two rolls
        B(-TW, NECK, -TD - 1, TW, NECK + 1, TD + 1, KO(O_A1)); Rc(-TW - 1, NECK - 2, -TD - 2, TW + 1, NECK - 1, TD + 2, KO(O_A2));
        for (int x = -TW; x < TW; x += 3) { V(x, NECK - 4, -TD - 2, KO(O_A1)); V(x, NECK - 4, TD + 1, KO(O_A1)); }
        B(-1, NECK - 3, -TD - 2, 1, NECK - 1, -TD - 1, KO(O_A2)); B(-1, NECK - 5, -TD - 3, 1, NECK - 3, -TD - 2, KO(O_GLOW));   // an ice crystal pull
        roundBox(-5, NECK - 7, TD + 1, 5, NECK, TD + 4, 1, KO(O_TOP));   // the hood, folded down
        B(-4, NECK - 6, TD + 3, 4, NECK, TD + 5, KO(O_A1)); B(-3, NECK - 5, TD + 3, 3, NECK - 1, TD + 5, 0); B(-3, NECK - 5, TD + 3, 3, NECK - 1, TD + 4, KO(O_TOP2)); B(-2, NECK - 4, TD + 3, 2, NECK - 2, TD + 4, KO(O_A5));
        for (int i = 0; i < 6; i++) B(-6 + i * 3 / 2, HIP - 3 + i * 3, TD + 4, -5 + i * 3 / 2, HIP + i * 3 + (i < 5), TD + 5, i & 1 ? KO(O_A5) : KO(O_A4));   // the ice axe
        B(2, HIP + 13, TD + 4, 9, HIP + 15, TD + 5, KO(O_A2)); B(8, HIP + 11, TD + 4, 9, HIP + 13, TD + 5, KO(O_A2)); B(1, HIP + 14, TD + 4, 3, HIP + 16, TD + 5, KO(O_GLOW));
        break; }
    case 15: {  // Mycelium Mantle (Fungal): a bark tunic wound with glowing threads, a skirt of leaves,
                // a leafy collar and mushrooms budding off the belt
        for (int y = HIP; y < NECK; y++) for (int z = -TD; z < TD; z++) for (int x = -TW; x < TW; x++) {
            if (Gt(x, y, z) != KO(O_TOP)) continue;
            unsigned h = hsh((unsigned)((x + 9) / 3 * 71 + (z + 9) / 3 * 37));                        // long strips of bark
            V(x, y, z, h % 3 == 0 ? KO(O_TOP2) : KO(O_TOP));
        }
        for (int q = 0; q < 2; q++) for (int k = 0; k < 4; k++) {                     // mycelium threads winding up it, brightest at the ends
            int y = HIP + 3 + k * 3 + q, c = k == 3 ? KO(q ? O_GLOW2 : O_GLOW) : KO(O_A5), x0 = q ? -TW + 1 + k : TW - 4 - k;
            B(x0, y, -TD, x0 + 3, y + 1, -TD + 1, c); V(q ? x0 + 2 : x0, y + 1, -TD, c); V(q ? x0 + 3 : x0 - 1, y + 2, -TD, KO(q ? O_GLOW2 : O_GLOW));
            B(q ? -TW : TW - 1, y, -TD + 1 + k, q ? -TW + 1 : TW, y + 1, -TD + 4 + k, c);
        }
        for (int l = 0; l < 10; l++) {                                                // the skirt: pointed leaves, long and short
            float a = l * 0.6283f + 0.31f, cs = cosf(a), sn = sinf(a), k = 1.0f / fmaxf(fabsf(cs) / (TW + 0.6f), fabsf(sn) / (TD + 0.6f));
            int cx = (int)floorf(cs * k), cz = (int)floorf(sn * k), len = l & 1 ? 8 : 6;
            bool side = fabsf(cs) / (TW + 0.6f) > fabsf(sn) / (TD + 0.6f);
            for (int j = 0; j < len; j++) {
                int w = j < len - 2 ? 1 : 0, c = l & 1 ? KO(O_TOP2) : KO(O_TOP3);
                for (int e = -w; e <= w; e++) V(side ? cx : cx + e, HIP - j, side ? cz + e : cz, c);
            }
        }
        AROUND(HIP, HIP + 2, KO(O_BOT2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_SLV));
        B(-1, HIP, -TD - 3, 1, HIP + 2, -TD - 1, KO(O_A3)); Ell(0, HIP + 2, -TD - 2, 3.0f, 2.4f, 2.4f, HIP + 2, KO(O_A1)); V(-1, HIP + 4, -TD - 3, KO(O_A3)); V(1, HIP + 3, -TD - 4, KO(O_A3));   // the buckle
        B(-5, HIP + 1, -TD - 2, -4, HIP + 3, -TD - 1, KO(O_A3)); B(-6, HIP + 3, -TD - 3, -3, HIP + 4, -TD - 1, KO(O_GLOW2));      // a small glowing one beside it
        for (int l = 0; l < 6; l++) {                                                 // collar of leaves standing out over the shoulders
            float a = l * 1.0472f + 0.52f;
            for (int j = 0; j < 3; j++) {
                float r = 4.4f + j * 1.4f;
                int x = (int)floorf(cosf(a) * r * 1.25f), z = (int)floorf(sinf(a) * r), y = NECK - 1 - (j > 1 ? 1 : 0);
                B(x, y, z, x + 2, y + 1, z + 2, j == 2 ? KO(O_TOP3) : KO(O_A5));
            }
        }
        FP(-2, NECK - 4, 2, NECK - 3, KO(O_A5)); FP(-1, NECK - 5, 1, NECK - 3, KO(O_GLOW));                               // brooch: a spore
        break; }
    case 16: {  // Star Voyager Suit (Celestial): a white pressure suit, a gold-and-steel collar ring,
                // a chest console with hoses, a harness and a jetpack
        for (int y = HIP + 3; y < NECK - 1; y += 4) Rc(-TW, y, -TD, TW, y + 1, TD, KO(O_TOP2));                          // folds
        Rc(-TW, HIP, -1, -TW + 1, NECK, 1, KO(O_BOT2)); Rc(TW - 1, HIP, -1, TW, NECK, 1, KO(O_BOT2));                      // side zips
        FR(-5, HIP + 2, -4, NECK, KO(O_A1)); FR(4, HIP + 2, 5, NECK, KO(O_A1)); BK(-5, HIP + 2, -3, NECK, KO(O_A1)); BK(3, HIP + 2, 5, NECK, KO(O_A1));   // harness
        Rc(-5, NECK - 1, -TD, -3, NECK, TD, KO(O_A1)); Rc(3, NECK - 1, -TD, 5, NECK, TD, KO(O_A1));
        FP(-5, NECK - 4, -3, NECK - 3, KO(O_A3)); FP(3, NECK - 4, 5, NECK - 3, KO(O_A3));
        B(-3, HIP + 4, -TD - 2, 3, NECK - 3, -TD, KO(O_A4));                         // the console: a star chart on its screen, lights, a dial
        Rc(-3, HIP + 4, -TD - 2, 3, HIP + 5, -TD, KO(O_BOT2)); Rc(-3, NECK - 4, -TD - 2, 3, NECK - 3, -TD, KO(O_TOP2));
        B(-2, NECK - 7, -TD - 3, 2, NECK - 4, -TD - 2, KO(O_BOOT2)); V(-2, NECK - 5, -TD - 3, KO(O_GLOW)); V(-1, NECK - 6, -TD - 3, KO(O_GLOW)); V(0, NECK - 5, -TD - 3, KO(O_GLOW2)); V(1, NECK - 7, -TD - 3, KO(O_GLOW));
        V(-2, HIP + 5, -TD - 3, KO(O_A5)); V(0, HIP + 5, -TD - 3, KO(O_A3)); V(1, HIP + 5, -TD - 3, KO(O_GLOW));
        for (int q = 0; q < 2; q++) {                                                 // hoses from the console round to the pack
            int sx = q ? 1 : -1;
            B(sx > 0 ? 3 : -TW - 1, HIP + 4, -TD - 1, sx > 0 ? TW + 1 : -3, HIP + 5, -TD, KO(O_BOT2)); B(sx > 0 ? TW : -TW - 1, HIP + 4, -TD - 1, sx > 0 ? TW + 1 : -TW, HIP + 5, TD + 1, KO(O_BOT2));
            V(sx > 0 ? 4 : -5, HIP + 4, -TD - 1, KO(O_A4)); V(sx > 0 ? TW : -TW - 1, HIP + 4, 0, KO(O_A4));
        }
        AROUND(HIP, HIP + 2, KO(O_A2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1)); FP(-2, HIP, 2, HIP + 2, KO(O_A3)); V(-1, HIP, -TD - 1, KO(O_GLOW2)); V(0, HIP, -TD - 1, KO(O_GLOW2));
        for (int z = -TD - 2; z < TD + 2; z++) for (int x = -TW; x < TW; x++) {        // the helmet's collar ring
            float dx = (x + 0.5f) / (TW + 0.2f), dz = (z + 0.5f) / (TD + 1.6f), d = dx * dx + dz * dz;
            if (d > 1.0f || d < 0.42f) continue;
            V(x, NECK - 1, z, KO(O_A4)); V(x, NECK, z, KO(O_A3));
        }
        for (int i = 0; i < 8; i++) { float a = i * 0.7854f; V((int)floorf(cosf(a) * (TW - 0.4f)), NECK, (int)floorf(sinf(a) * (TD + 1.0f)), i & 1 ? KO(O_GLOW) : KO(O_A2)); }
        // the jetpack: two tanks with nose cones and glowing nozzles, a spine, fins, a blinking aerial
        B(-2, HIP + 2, TD, 2, NECK - 1, TD + 3, KO(O_BOT2)); B(-1, HIP + 4, TD + 3, 1, NECK - 3, TD + 4, KO(O_A2)); B(-1, NECK - 6, TD + 4, 1, NECK - 4, TD + 5, KO(O_GLOW));
        for (int q = 0; q < 2; q++) {
            int x0 = q ? 1 : -6, x1 = x0 + 5, z0 = TD + 1, z1 = TD + 6;
            for (int k = 0; k < 2; k++) B(x0 + k, HIP + 1, z0 + 1 - k, x1 - k, NECK, z1 - 1 + k, KO(O_TOP));                       // round tanks, two gold bands, the outer side in shade
            B(q ? x1 - 1 : x0, HIP + 1, z0 + 1, q ? x1 : x0 + 1, NECK, z1 - 1, KO(O_TOP2));
            for (int y = HIP + 3; y < NECK - 1; y += NECK - 5 - HIP) for (int k = 0; k < 2; k++) Rc(x0 + k, y, z0 + 1 - k, x1 - k, y + 1, z1 - 1 + k, KO(O_A3));
            B(x0 + 1, NECK, z0 + 1, x1 - 1, NECK + 1, z1 - 1, KO(O_A1)); B(x0 + 2, NECK + 1, z0 + 2, x1 - 2, NECK + 3, z1 - 2, KO(O_A1));      // nose cone
            B(x0 + 1, HIP, z0 + 1, x1 - 1, HIP + 1, z1 - 1, KO(O_BOT2)); for (int k = 0; k < 2; k++) B(x0 + k, HIP - 2, z0 + 1 - k, x1 - k, HIP, z1 - 1 + k, KO(O_A4));
            B(x0 + 1, HIP - 4, z0 + 1, x1 - 1, HIP - 2, z1 - 1, KO(O_GLOW)); B(x0 + 2, HIP - 6, z0 + 2, x1 - 2, HIP - 4, z1 - 2, KO(O_GLOW2));
            int fx = q ? TW : -TW - 1;
            for (int k = 0; k < 5; k++) B(fx, HIP + k - 1, TD + 2, fx + 1, HIP + k, TD + 7 - k, k == 0 ? KO(O_A2) : KO(O_A1));      // fins
        }
        B(1, NECK - 1, TD + 1, 2, NECK + 5, TD + 2, KO(O_A4)); V(1, NECK + 5, TD + 1, KO(O_A5));
        break; }
    }
}

// one arm (side 0 = left, 1 = right): sleeve, cuff, hand, and the outfit's shoulder pieces
static void buildArm(int s) {
    int x0 = s ? TW : -TW - 4, x1 = x0 + 4, xo = s ? x1 : x0 - 1;    // xo: the outside column for pads
    int top = NECK - 1, hand0 = HIP - 1, hand1 = HIP + 3;
    B(x0, hand1, -2, x1, top, 2, KO(O_SLV));
    B(x0, hand0, -2, x1, hand1, 2, K_HAND);
    Rc(x0, hand0, -2, x1, hand0 + 1, 2, K_HAND2);
    V(s ? x0 : x1 - 1, hand1 - 1, -3, K_HAND);                                      // thumb
    if (CH == CH_YUKI) { B(x0 - 1 + s, hand0 - 1, -3, x1 + s, hand1, 3, K_HAND); Rc(x0 - 1 + s, hand0 - 1, -3, x1 + s, hand0, 3, K_HAND2); }
    switch (OUT) {
    case 0:   // rolled short sleeves, bare forearms
        Rc(x0, hand1, -2, x1, HIP + 6, 2, K_SKIN); B(x0, HIP + 6, -2, x1, HIP + 7, 2, KO(O_TOP2));
        if (CH == CH_YUKI) Rc(x0, hand1, -2, x1, HIP + 6, 2, K_HAIR); else if (CH == CH_BOLT || CH == CH_NOVA) Rc(x0, hand1, -2, x1, HIP + 6, 2, K_SKIN);
        break;
    case 1:   // rolled to the elbow with a fat cuff
        Rc(x0, hand1, -2, x1, HIP + 5, 2, CH == CH_YUKI ? K_HAIR : K_SKIN);
        B(x0 - (s ? 0 : 1), HIP + 5, -3, x1 + s, HIP + 7, 3, KO(O_TOP2));
        break;
    case 2:   // full sleeves with a wide cuff
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 2, 3, KO(O_TOP2));
        for (int y = hand1 + 3; y < top; y += 4) Rc(x0, y, -2, x1, y + 1, 2, KO(O_TOP3));
        break;
    case 3:   // crystal pauldron with spikes, bracer
        B(x0 - 1, top - 4, -3, x1 + 1, top + 1, 3, KO(O_A1));
        Rc(x0 - 1, top, -3, x1 + 1, top + 1, 3, KO(O_A3));
        B(xo - (s ? 1 : 0), top + 1, -1, xo + (s ? 0 : 1) + 1, top + 4, 1, KO(O_A3)); V(xo - (s ? 1 : 0) + (s ? 0 : 1), top + 4, 0, KO(O_A3));
        B(s ? x0 + 1 : x0 + 1, top + 1, -2, s ? x0 + 3 : x0 + 3, top + 2, 0, KO(O_A1));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 3, 3, KO(O_A1)); Rc(x0 - 1, hand1 + 2, -3, x1 + 1, hand1 + 3, 3, KO(O_A2));
        B(x0, hand0, -2, x1, hand1, 2, KO(O_A2));
        break;
    case 4:   // wrapped forearms, dark gloves
        for (int y = hand1; y < HIP + 8; y++) Rc(x0, y, -2, x1, y + 1, 2, (y & 1) ? KO(O_A3) : KO(O_TOP3));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOT2));
        break;
    case 5:   // scale sleeves, gold bracers, claws, horned shoulder
        for (int y = hand1; y < top; y++) if (((y - HIP) % 3) == 0) Rc(x0, y, -2, x1, y + 1, 2, KO(O_TOP2));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 3, 3, KO(O_A1)); Rc(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 2, 3, KO(O_A2));
        B(x0 - (s ? 0 : 1), top - 3, -3, x1 + s, top + 1, 3, KO(O_TOP2));
        B(xo, top, -1, xo + 1, top + 2, 1, KO(O_A3)); B(s ? xo + 1 : xo - 1, top + 1, -1, s ? xo + 2 : xo, top + 3, 0, KO(O_A3));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2));
        for (int z = -2; z < 2; z++) V(s ? x1 - 1 : x0, hand0, z - 1 + (z == -2 ? 1 : 0), KO(O_A3));
        break;
    case 6:   // stripe down the outside, sweatband
        Rc(s ? x1 - 1 : x0, hand1, -1, s ? x1 : x0 + 1, top, 1, KO(O_TOP3));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 2, 3, KO(O_TOP3));
        break;
    case 7:   // white shirt cuff with a cufflink
        Rc(x0, hand1, -2, x1, hand1 + 1, 2, KO(O_A1)); V(xo, hand1, 0, KO(O_A4));
        break;
    case 8:   // wide bell sleeves with gold trim
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 4, 3, KO(O_TOP)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_A1));
        Rc(x0, top - 3, -2, x1, top, 2, KO(O_A3));
        break;
    case 9:   // gold cuffs, cloak over the shoulder
        Rc(x0, hand1, -2, x1, hand1 + 1, 2, KO(O_A1));
        B(x0 - (s ? 0 : 1), top - 4, -2, x1 + s, top + 1, 3, KO(O_A3)); Rc(x0 - 1, top - 4, -2, x1 + 1, top - 3, 3, KO(O_A1));
        V(xo, hand1 + 4, 0, KO(O_GLOW));
        break;
    case 10:  // gold stripe down the outside, ribbed cuff, a gold watch on the left wrist
        Rc(s ? x1 - 1 : x0, hand1, -1, s ? x1 : x0 + 1, top, 1, KO(O_A1));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 2, 3, KO(O_TOP2));
        if (!s) { B(x0 - 1, hand1 - 1, -3, x1, hand1, 3, KO(O_A1)); V(x0 - 1, hand1 - 1, 0, KO(O_GLOW)); }
        break;
    case 11:  // steel pauldron with a gold rim and a spike, gauntlets
        B(x0 - 1, top - 4, -3, x1 + 1, top + 1, 3, KO(O_TOP3));
        Rc(x0 - 1, top - 4, -3, x1 + 1, top - 3, 3, KO(O_A1));
        for (int y = top - 3; y < top; y += 2) Rc(x0 - 1, y, -3, x1 + 1, y + 1, 3, KO(O_TOP2));
        B(xo, top + 1, -1, xo + 1, top + 3, 1, KO(O_TOP3)); V(xo, top + 3, 0, KO(O_TOP2));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 3, 3, KO(O_TOP2)); Rc(x0 - 1, hand1 + 2, -3, x1 + 1, hand1 + 3, 3, KO(O_A1));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2));
        break;
    case 12:  // shirt sleeves rolled to the elbow, bare forearms
        Rc(x0, hand1, -2, x1, HIP + 5, 2, CH == CH_YUKI ? K_HAIR : K_SKIN);
        B(x0 - (s ? 0 : 1), HIP + 5, -3, x1 + s, HIP + 7, 3, KO(O_TOP2));
        Rc(x0, top - 3, -2, x1, top, 2, KO(O_A1));                                  // the vest's shoulder
        break;
    case 13:  // layered pauldron with a lava seam and two spikes, iron gauntlet with hot knuckles
        B(x0 - 1, top - 5, -4, x1 + 1, top - 2, 4, KO(O_TOP2)); Rc(x0 - 1, top - 5, -4, x1 + 1, top - 4, 4, KO(O_A2));
        B(x0 - 1, top - 2, -3, x1 + 1, top - 1, 3, KO(O_GLOW));
        B(x0 - 1, top - 1, -4, x1 + 1, top + 2, 4, KO(O_TOP)); Rc(x0 - 1, top - 1, -4, x1 + 1, top, 4, KO(O_A1)); Rc(x0 - 1, top + 1, -4, x1 + 1, top + 2, 4, KO(O_TOP3));
        for (int z = -4; z < 4; z += 7) { V(x0 - 1, top + 1, z, 0); V(x1, top + 1, z, 0); }
        for (int k = 0; k < 2; k++) { int z = k ? 1 : -3; B(s ? x1 - 1 : x0 - 1, top + 2, z, s ? x1 + 1 : x0 + 1, top + 3, z + 2, KO(O_TOP2)); V(s ? x1 : x0 - 1, top + 3, z, KO(O_A1)); V(s ? x1 : x0 - 1, top + 4, z, KO(O_A1)); }
        Rc(x0, hand1 + 5, -2, x1, hand1 + 6, 2, KO(O_A5));
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 4, 3, KO(O_TOP)); Rc(x0 - 1, hand1 + 3, -3, x1 + 1, hand1 + 4, 3, KO(O_A1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_TOP2));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2)); V(s ? x1 - 1 : x0, hand0 + 2, -2, KO(O_A5)); V(s ? x1 - 1 : x0, hand0 + 2, 1, KO(O_A5));
        break;
    case 14:  // puffed sleeve in three rolls, a fur cuff, thick mittens
        B(x0 - 1, hand1 + 2, -3, x1 + 1, top + 1, 3, KO(O_TOP));
        for (int y = hand1 + 2; y < top + 1; y++) { int k = (y - hand1) % 4; if (k == 1) Rc(x0 - 1, y, -3, x1 + 1, y + 1, 3, KO(O_TOP2)); }
        for (int z = -3; z < 3; z += 5) { V(x0 - 1, top, z, 0); V(x1, top, z, 0); }
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 2, 3, KO(O_A1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_A2));
        B(x0, hand0, -3, x1, hand1, 2, KO(O_A3)); Rc(x0, hand0 + 2, -3, x1, hand0 + 3, 2, KO(O_A5)); V(s ? x0 : x1 - 1, hand1 - 1, -4, KO(O_A3));
        break;
    case 15:  // a mushroom cap for a shoulder (big on the right, a cluster on the left), wrapped wrists
        if (s) {
            B(x0 + 1, top - 2, -1, x1, top + 2, 1, KO(O_A3));
            B(x0 - 1, top, -4, x1 + 1, top + 1, 4, KO(O_A4)); B(x0 - 2, top + 1, -4, x1 + 2, top + 2, 4, KO(O_A2)); B(x0 - 1, top + 1, -5, x1 + 1, top + 2, 5, KO(O_A2));
            B(x0 - 2, top + 2, -3, x1 + 2, top + 3, 3, KO(O_A1)); B(x0 - 1, top + 2, -4, x1 + 1, top + 4, 4, KO(O_A1)); B(x0, top + 4, -2, x1, top + 5, 2, KO(O_A1));
            B(x1 - 2, top + 2, -5, x1, top + 4, -4, KO(O_A3)); B(x1 + 1, top + 2, 0, x1 + 2, top + 4, 2, KO(O_A3)); V(x1 + 1, top + 3, -2, KO(O_GLOW)); B(x0, top + 4, -1, x0 + 2, top + 5, 1, KO(O_A3)); V(x0, top + 2, -4, KO(O_GLOW));
        } else {
            B(x0 - 1, top - 3, -3, x1, top + 1, 3, KO(O_TOP2)); Rc(x0 - 1, top, -3, x1, top + 1, 3, KO(O_TOP3));                // moss
            static const signed char M[3][4] = { { 0, 3, -2, O_GLOW2 }, { 2, 2, 1, O_A1 }, { -1, 1, 1, O_GLOW } };
            for (int k = 0; k < 3; k++) { int x = x0 + M[k][0], z = M[k][2], h = M[k][1]; B(x, top + 1, z, x + 1, top + 1 + h, z + 1, KO(O_A3)); B(x - 1, top + 1 + h, z - 1, x + 2, top + 2 + h, z + 2, KO(M[k][3])); V(x, top + 2 + h, z, KO(M[k][3])); }
        }
        for (int y = hand1; y < HIP + 7; y++) if (y & 1) Rc(x0, y, -2, x1, y + 1, 2, KO(O_SLV2)); else Rc(x0, y, -2, x1, y + 1, 2, KO(O_A4));
        for (int k = 0; k < 3; k++) { int z = -2 + k * 2 - (k == 2); B(s ? x1 : x0 - 1, HIP + 5 - k % 2, z, s ? x1 + 1 : x0, HIP + 8, z + 1, KO(O_TOP3)); }       // leaves at the elbow
        V(s ? x1 - 1 : x0, HIP + 5, 0, KO(O_GLOW));
        break;
    case 16:  // violet joint rings, a gold band, a wrist console, heavy gloves
        for (int y = top - 4; y < top + 1; y++) Rc(x0, y, -2, x1, y + 1, 2, KO(O_BOT2));
        B(x0 - (s ? 0 : 1), top - 3, -3, x1 + s, top + 1, 3, KO(O_TOP)); Rc(x0 - 1, top - 3, -3, x1 + 1, top - 2, 3, KO(O_A3)); V(xo, top - 1, 0, KO(O_GLOW2)); V(xo, top - 1, -1, KO(O_GLOW2));
        Rc(x0, HIP + 5, -2, x1, HIP + 6, 2, KO(O_A1)); Rc(x0, HIP + 7, -2, x1, HIP + 8, 2, KO(O_A1));
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 2, 3, KO(O_A4)); Rc(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 2, 3, KO(O_A3));
        if (!s) { B(x0 - 2, hand1 + 1, -2, x0 - 1, hand1 + 5, 2, KO(O_A4)); B(x0 - 3, hand1 + 2, -1, x0 - 2, hand1 + 4, 1, KO(O_GLOW)); V(x0 - 2, hand1 + 4, 1, KO(O_A5)); }
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOOT)); Rc(x0, hand0, -2, x1, hand0 + 1, 2, KO(O_BOOT2));
        break;
    }
}

static void buildLeg(int s) {
    int x0 = s ? 0 : -LW, x1 = s ? LW : 0, xo = s ? x1 - 1 : x0, xin = s ? x0 : x1 - 1;
    B(x0, 0, -3, x1, HIP + 1, 3, KO(O_BOT));
    Rc(xin, 4, -3, xin + 1, HIP, 3, KO(O_BOT2));
    // boots with a toe and a sole
    int bh = 5;
    if (OUT == 1 || OUT == 2 || OUT == 3 || OUT == 12) bh = 7;
    if (OUT == 6 || OUT == 4 || OUT == 10) bh = 4;
    if (OUT >= 13) bh = OUT == 15 ? 6 : 7;
    B(x0, 0, -4, x1, bh, 3, KO(O_BOOT)); Rc(x0, 0, -4, x1, 1, 3, KO(O_BOOT2));
    if (CH == CH_YUKI) { B(x0 - (s ? 0 : 1), bh, -4, x1 + s, bh + 2, 4, K_HAIR); for (int z = -4; z < 4; z += 3) V(s ? x1 : x0 - 1, bh - 1, z, K_HAIR2); }   // fur cuffs
    switch (OUT) {
    case 0:   // knee patch, rolled cuffs, laces
        if (!s) { Rc(x0 + 1, 6, -3, x1 - 1, 9, -2, KO(O_A3)); V(x0 + 1, 8, -3, KO(O_A2)); V(x1 - 2, 6, -3, KO(O_A2)); }
        B(x0, bh, -3, x1, bh + 1, 3, KO(O_A2));
        V(x0 + 1, 3, -4, KO(O_A4)); V(x0 + 3, 3, -4, KO(O_A4)); V(x0 + 2, 4, -4, KO(O_A4));
        break;
    case 1:   // cargo pocket on the outside, tall laced boots
        B(s ? x1 : x0 - 1, 7, -2, s ? x1 + 1 : x0, 10, 2, KO(O_BOT2));
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_BOOT2));
        for (int y = 2; y < bh - 1; y += 2) { V(x0 + 1, y, -4, KO(O_A5)); V(x1 - 2, y, -4, KO(O_A5)); }
        break;
    case 2:   // waders into rubber boots
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_BOOT2));
        Rc(x0, 2, -4, x1, 3, -3, KO(O_BOOT2));
        break;
    case 3:   // crystal knee plates and toe caps
        B(x0, 6, -4, x1, 9, -3, KO(O_A1)); V(x0 + 2, 7, -5, KO(O_A3));
        Rc(x0, 0, -4, x1, 3, -3, KO(O_A1));
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A2));
        break;
    case 4:   // shin wraps, split-toe tabi
        for (int y = bh; y < bh + 5; y++) Rc(x0, y, -3, x1, y + 1, 3, (y & 1) ? KO(O_A3) : KO(O_TOP3));
        Rc(xin + (s ? 1 : -1) * 2, 0, -4, xin + (s ? 1 : -1) * 2 + 1, 2, -3, KO(O_BOOT2));
        break;
    case 5:   // scale knee guard, gold boots with claws
        B(x0, 6, -4, x1, 9, -3, KO(O_TOP)); Rc(x0, 7, -4, x1, 8, -3, KO(O_TOP2));
        V(x0, 0, -5, KO(O_A3)); V(x1 - 1, 0, -5, KO(O_A3)); V(x0 + 2, 0, -5, KO(O_A3));
        break;
    case 6:   // side stripe, sneakers with a thick sole and a swoosh
        Rc(xo, bh, -1, xo + 1, HIP, 1, KO(O_A1));
        Rc(x0, 0, -4, x1, 2, 3, KO(O_BOOT2));
        Rc(xo, 2, -2, xo + 1, 3, 2, KO(O_A4)); V(xo, 3, 1, KO(O_A4));
        break;
    case 7:   // pressed crease, shiny shoes
        Rc(x0 + 2, bh, -3, x0 + 3, HIP, -2, KO(O_BOT2));
        V(x0 + 1, 3, -4, KO(O_TOP3));
        break;
    case 8:   // gold-trimmed slippers
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A1));
        break;
    case 9:   // glowing star toe caps
        Rc(x0, 0, -4, x1, 2, -3, KO(O_A1)); V(x0 + 2, 2, -4, KO(O_GLOW));
        break;
    case 10:  // gold side stripe, white sneakers with a thick sole and gold laces
        Rc(xo, bh, -1, xo + 1, HIP, 1, KO(O_A1));
        Rc(x0, 0, -4, x1, 2, 3, KO(O_BOOT2));
        V(x0 + 1, 3, -4, KO(O_A1)); V(x0 + 3, 3, -4, KO(O_A1)); V(x0 + 2, 2, -4, KO(O_A1));
        Rc(xo, 2, -2, xo + 1, 3, 2, KO(O_A1));
        break;
    case 11:  // knee cops, steel greaves with a gold band, armored toes
        B(x0, 6, -4, x1, 9, -3, KO(O_TOP3)); V(x0 + 2, 7, -5, KO(O_A1));
        Rc(x0, bh, -3, x1, bh + 1, 3, KO(O_A1));
        Rc(x0, 0, -4, x1, 2, -3, KO(O_TOP3));
        break;
    case 12:  // tall boots turned down at the top, brass buckle
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_BOOT2));
        B(x0, bh - 1, -4, x1, bh, -3, KO(O_BOOT2)); V(xo, bh - 3, -2, KO(O_A3)); V(xo, bh - 3, -1, KO(O_A3));
        break;
    case 13:  // greaves with a crack of fire, brass knee cops, iron toes
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A1));
        B(x0, bh + 1, -4, x1, bh + 4, -3, KO(O_TOP)); B(x0 + 1, bh + 1, -5, x1 - 1, bh + 3, -4, KO(O_A1)); V(x0 + 2, bh + 2, -5, KO(O_GLOW));
        V(x0 + 1, 5, -4, KO(O_A5)); V(x0 + 2, 4, -4, KO(O_GLOW)); V(x0 + 2, 3, -4, KO(O_A5)); V(x0 + 3, 2, -4, KO(O_A5));
        B(x0, 0, -5, x1, 2, -4, KO(O_TOP3)); Rc(x0, 0, -5, x1, 1, -4, KO(O_BOOT2)); V(xo, 3, 1, KO(O_A5)); V(xo, 4, 0, KO(O_GLOW));
        break;
    case 14:  // snow boots: fur tops, cross lacing, crampons
        B(x0 - (s ? 0 : 1), bh - 1, -5, x1 + s, bh + 1, 4, KO(O_A1)); for (int z = -5; z < 4; z += 2) V(s ? x1 : x0 - 1, bh - 1, z, KO(O_A2)); for (int x = x0; x < x1; x += 2) V(x, bh - 1, -5, KO(O_A2));
        for (int y = 2; y < bh - 1; y += 2) { V(x0 + 1, y, -4, KO(O_A3)); V(x1 - 2, y, -4, KO(O_A3)); V(x0 + 2, y + 1, -4, KO(O_A4)); }
        for (int z = -4; z < 3; z += 2) { V(x0, 0, z, KO(O_A5)); V(x1 - 1, 0, z, KO(O_A5)); } B(x0 + 1, 0, -5, x0 + 2, 1, -4, KO(O_A5)); B(x1 - 2, 0, -5, x1 - 1, 1, -4, KO(O_A5));
        break;
    case 15:  // root wraps up the shin, mossy boots, one tiny mushroom each
        for (int y = bh; y < HIP - 1; y++) for (int x = x0; x < x1; x++) if ((x + y + 20) % 4 == 0) { V(x, y, -3, KO(O_SLV)); V(x1 - 1 - (x - x0), y, 2, KO(O_SLV)); }
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_TOP3)); Rc(x0 + 1, bh - 2, -4, x1 - 2, bh - 1, 3, KO(O_TOP2)); V(x0 + 1, 2, -4, KO(O_TOP2)); V(x0 + 3, 3, -4, KO(O_TOP3));
        V(xo, bh, -1, KO(O_A3)); V(s ? xo + 1 : xo - 1, bh - 1, -1, KO(O_A3)); B(s ? xo : xo - 1, bh + 1, -2, s ? xo + 2 : xo + 1, bh + 2, 1, s ? KO(O_GLOW) : KO(O_A1));
        break;
    case 16:  // knee ring, moon boots with a thick sole and a line of light
        Rc(x0, HIP - 4, -3, x1, HIP - 3, 3, KO(O_A1)); Rc(x0, HIP - 2, -3, x1, HIP - 1, 3, KO(O_A1)); B(x0 + 1, HIP - 4, -4, x1 - 1, HIP - 1, -3, KO(O_TOP2));
        B(x0, bh - 2, -4, x1, bh, 3, KO(O_BOOT)); Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A3));
        B(x0, 0, -5, x1, 4, 4, KO(O_BOOT)); Rc(x0, 0, -5, x1, 2, 4, KO(O_BOOT2)); Rc(x0, 2, -5, x1, 3, 4, KO(O_GLOW)); Rc(x0 + 1, 3, -5, x1 - 1, 4, -4, KO(O_A1));
        break;
    }
}

// the back piece: cape, cloak, dragon tail or scarf tails (pivot at the top of the back)
static int buildBack(void) {
    switch (OUT) {
    case 4:   // scarf tails
        for (int i = 0; i < 11; i++) {
            int z = TD + 1 + (int)(i * 0.8f), y = NECK - 2 - (int)(i * 0.7f);
            B(-3, y, z, -1, y + 2, z + 1, KO(O_A1));
            if (i < 8) B(0, y - 1, z, 2, y + 1, z + 1, KO(O_A2));
        }
        return W3_BACK_SCARF;
    case 5: { // dragon tail: tapers from the lower back to the ground, ridge spikes, gold tip
        float px = 0, py = (float)(HIP + 1), pz = (float)TD;
        for (int i = 0; i < 16; i++) {
            float f = i / 15.0f;
            int r = (int)(3.4f - f * 2.6f + 0.5f); if (r < 1) r = 1;
            int y = (int)(py - f * f * (HIP - 2)), z = (int)(pz + f * 13);
            B((int)px - r, y - r, z, (int)px + r, y + r, z + 1, KO(O_TOP));
            Rc((int)px - r, y - r, z, (int)px + r, y - r + 1, z + 1, KO(O_A4));
            if (i % 3 == 1 && i < 13) V(-1, y + r, z, KO(O_A3));
        }
        B(-2, 1, TD + 13, 2, 3, TD + 16, KO(O_A1)); V(-1, 2, TD + 16, KO(O_A1));
        return W3_BACK_TAIL; }
    case 8:   // royal cape: purple, gold edges, ermine at the top
        B(-TW - 1, 1, TD + 1, TW + 1, NECK, TD + 2, KO(O_TOP2));
        Rc(-TW - 1, 1, TD + 1, TW + 1, 2, TD + 2, KO(O_A1)); Rc(-TW - 1, 1, TD + 1, -TW, NECK, TD + 2, KO(O_A1)); Rc(TW, 1, TD + 1, TW + 1, NECK, TD + 2, KO(O_A1));
        B(-TW - 1, NECK - 3, TD + 1, TW + 1, NECK, TD + 3, KO(O_A3));
        for (int x = -TW; x < TW; x += 3) V(x, NECK - 2, TD + 2, KO(O_A4));
        for (int y = 3; y < NECK - 3; y += 5) for (int x = -TW + 1; x < TW; x += 4) V(x + (y / 5) % 2, y, TD + 2, KO(O_A1));
        return W3_BACK_CAPE;
    case 9:   // star cloak with the hood down
        B(-TW - 1, 2, TD + 1, TW + 1, NECK, TD + 2, KO(O_A3));
        for (int y = 2; y < NECK; y++) for (int x = -TW - 1; x < TW + 1; x++) {
            unsigned h = hsh((unsigned)(x * 59 + y * 101));
            if (h % 11 == 0) V(x, y, TD + 1, KO(O_GLOW)); else if (h % 17 == 0) V(x, y, TD + 1, KO(O_GLOW2)); else if (h % 6 == 0) V(x, y, TD + 1, KO(O_A4));
        }
        Rc(-TW - 1, 2, TD + 1, TW + 1, 3, TD + 2, KO(O_A1));
        B(-4, NECK - 5, TD + 2, 4, NECK, TD + 4, KO(O_A3)); B(-3, NECK - 4, TD + 3, 3, NECK - 1, TD + 4, KO(O_A4));
        return W3_BACK_CAPE;
    case 11:  // Keybearer cape: deep blue, gold edges, a gold key embroidered on it
        B(-TW - 1, 2, TD + 1, TW + 1, NECK, TD + 2, KO(O_A2));
        Rc(-TW - 1, 2, TD + 1, TW + 1, 3, TD + 2, KO(O_A1)); Rc(-TW - 1, 2, TD + 1, -TW, NECK, TD + 2, KO(O_A1)); Rc(TW, 2, TD + 1, TW + 1, NECK, TD + 2, KO(O_A1));
        B(-TW - 1, NECK - 2, TD + 1, TW + 1, NECK, TD + 3, KO(O_TOP3));            // steel clasps across the shoulders
        V(-1, NECK - 6, TD + 2, KO(O_A1)); V(0, NECK - 6, TD + 2, KO(O_A1)); V(-2, NECK - 7, TD + 2, KO(O_A1)); V(1, NECK - 7, TD + 2, KO(O_A1));
        V(-1, NECK - 8, TD + 2, KO(O_A1)); V(0, NECK - 8, TD + 2, KO(O_A1));
        for (int y = NECK - 14; y < NECK - 8; y++) V(-1, y, TD + 2, KO(O_A1));
        V(0, NECK - 13, TD + 2, KO(O_A1)); V(0, NECK - 11, TD + 2, KO(O_A1));
        return W3_BACK_CAPE;
    case 13:  // Emberforge cape: scorched red, burnt through at the hem where it still glows
        for (int x = -TW - 1; x < TW + 1; x++) {
            int bot = 2 + (int)(hsh((unsigned)(x * 13 + 5)) % 5);
            for (int y = bot; y < NECK; y++) {
                int c = y == bot ? O_GLOW2 : y == bot + 1 ? O_GLOW : y == bot + 2 ? O_A5 : (x + 20) % 4 == 0 ? O_A4 : O_A3;
                if (y > bot + 3 && y < NECK - 6 && hsh((unsigned)(x * 57 + y * 91)) % 23 == 0) c = O_A5;           // sparks still eating it
                V(x, y, TD + 1, KO(c));
                if (c == O_A4) V(x, y, TD + 2, KO(O_A4));                                                          // folds
            }
        }
        B(-TW - 1, NECK - 2, TD + 1, TW + 1, NECK, TD + 3, KO(O_TOP2)); for (int x = -TW; x < TW; x += 3) V(x, NECK - 1, TD + 3, KO(O_A1));
        return W3_BACK_CAPE;
    case 15:  // Mycelium cloak: rows of leaf scales over a gilled lining, veined with light, scalloped hem
        for (int row = 0; row * 5 < NECK - 3; row++) {                                                         // each row of leaves: tips lit, a vein down the middle
            int y1 = NECK - row * 5, y0 = y1 - 5 < 2 ? 2 : y1 - 5;
            B(-TW - 2, y0 + 1, TD + 1, TW + 2, y1, TD + 2, KO(row & 1 ? O_TOP2 : O_TOP));
            for (int x = -TW - 2 + (row & 1) * 2; x < TW + 1; x += 4) {
                int x1 = x + 3 < TW + 2 ? x + 3 : TW + 2, v = hsh((unsigned)(row * 7 + x * 3)) % 3;   // a glowing vein stands out
                B(x, y0, TD + 1, x1, y0 + 1, TD + 3, KO(O_TOP3)); B(x + 1, y0 + 1, v < 2 ? TD + 2 : TD + 1, x + 2, y0 + 3, v < 2 ? TD + 3 : TD + 2, KO(v == 0 ? O_GLOW : v == 1 ? O_GLOW2 : O_A5));
            }
        }
        B(-TW - 2, NECK - 2, TD + 2, TW + 2, NECK, TD + 4, KO(O_A4)); for (int x = -TW - 1; x < TW + 2; x += 2) B(x, NECK - 2, TD + 3, x + 1, NECK, TD + 4, KO(O_A3));        // a gilled collar
        B(3, NECK - 7, TD + 2, 4, NECK - 5, TD + 4, KO(O_A3)); B(2, NECK - 5, TD + 2, 5, NECK - 4, TD + 5, KO(O_A1)); B(-4, NECK - 11, TD + 2, -3, NECK - 10, TD + 4, KO(O_A3)); B(-5, NECK - 10, TD + 2, -2, NECK - 9, TD + 5, KO(O_GLOW));
        return W3_BACK_CAPE;
    default: return W3_BACK_NONE;
    }
}

// ===================================================================
//  Pickaxes. Each one is a pixel-art PROFILE (side view, 19 rows x 26
//  columns) extruded into voxels: the handle 2 voxels thick, the head 4
//  (2 on its outline, so the edges look bevelled), accents as thick as the
//  pick's `thick` string says (collars and gems stand out). New pickaxes,
//  or drills for the later worlds, are just more profiles.
//    row r -> y = 9 - r (rows 9-10 are the handle), column c -> z = c - 22
//    (the hand grips column 22), the head's tips are on the left (the front).
//    '.' empty, H/h handle + shade, M/m/L head, shade, light, a..g accents.
// ===================================================================
#define PICK_ROWS 19
#define PICK_COLS 26
#define PICK_HAND 22
typedef struct {
    const char* row[PICK_ROWS];
    const char thick[8];            // voxels thick for accents a..g
    unsigned char c[12][3];         // H h M m L a b c d e f g
    unsigned short glow;            // bit per color that lights itself
} PickDef;
// Profiles: the 11 crafted pickaxes (models 0..10), then the 11 Wardrobe skins. The drills
// (models 11..17) are built in 3D below (DRILLDEF); pickDefOf() maps a model to its profile.
#define W3_PROFILE_PICKS 11
static const PickDef PICKDEF[W3_PROFILE_PICKS + 11] = {
    { // 0 Wooden
      { ".....mLm",
        "....mLMMm",
        "....LMMMm",
        "...LMMMm",
        "...LMMm",
        "...MMMm",
        "...MMMm",
        "..aaaaaa",
        "..MMMMMm",
        "..LMMMMmHHHhHHHHhHHHHHhHHH",
        "..MMMMmmHhHHHHhHHHHHhHHHHh",
        "..MMMMMm",
        "..aaaaaa",
        "...MMMm",
        "...MMMm",
        "...LMMm",
        "...LMMMm",
        "....mMMMm",
        ".....mmm" },
      "6644662", { {170,120,70}, {128,88,50}, {150,104,60}, {112,76,44}, {190,142,90}, {228,208,156}, {182,160,112}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // 1 Copper
      { "......Lm",
        ".....LMm",
        ".....LMm",
        "....LMMm",
        "...aLMMm",
        "...LMMm",
        "...LMMm",
        "..LMMMMm",
        "..cccccc",
        "..cLLMmcHHHhHHHHhHbHbHbHbH",
        "..cMMmmcHhHHHHhHHHbHbHbHbh",
        "..cccccc",
        "..MMMMmm",
        "...MMmm",
        "...MMma",
        "...MMm",
        "....Mmm",
        ".....Mm",
        "......m" },
      "4464662", { {150,100,56}, {110,72,40}, {215,120,50}, {168,84,36}, {246,172,104}, {92,182,152}, {86,54,34}, {140,70,32}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // 2 Ardite
      { ".......Mm",
        "......LMm",
        ".....LMMm",
        "...LLLMm",
        "....LMMm",
        "..LLLMMm",
        "...LMMMm",
        ".LLLMMMm",
        "..aaaaaaa",
        "..abbbbbaHHcHHHHcHHHHcHHHH",
        "..abbbbbaHhcHhHHcHhHHcHhHh",
        "..aaaaaaa",
        ".LLLMMMm",
        "...LMMMm",
        "..LLLMMm",
        "....LMMm",
        "...LLLMm",
        ".....LMMm",
        "......LMm" },
      "6644662", { {92,58,36}, {64,40,26}, {214,46,28}, {150,24,20}, {255,126,64}, {74,74,86}, {120,120,134}, {200,40,30}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // 3 Diamond
      { ".......cb",
        "......cbd",
        ".....cbd",
        ".....cd",
        "....MMm",
        "....LMm",
        "...LMMm",
        "..LMMMMm",
        "..MddddM",
        "..MdeedMHHHaHHHHHaHHHHHHaH",
        "..MdeedMHhHaHhHHHaHhHHHHah",
        "..MddddM",
        "..MMMMmm",
        "...MMMm",
        "....Mmm",
        "....cdd",
        ".....cd",
        ".....cbd",
        "......cd" },
      "4444662", { {96,62,40}, {70,44,28}, {196,202,216}, {140,146,162}, {236,240,248}, {200,205,215}, {196,250,255}, {96,226,238}, {54,168,200}, {120,240,255}, {0,0,0}, {0,0,0} }, 0x200 },
    { // 4 Draconium
      { ".........Ma",
        "........MMa",
        "......LMMm",
        ".....LMMma",
        "....LMMm",
        "...LMMma",
        "...LMMm",
        "..LMMMmm",
        "..MmeemM",
        "..MeffeMHhbhHhbhHhbhHhbhHh",
        "..MeffeMhHbHhHbHhHbHhHbHhh",
        "..MmeemM",
        "..LMMMmm",
        "...LMMm",
        "...LMMma",
        "....LMMm",
        ".....LMMma",
        "......LMMm",
        "........MMa" },
      "2444462", { {44,34,50}, {28,20,34}, {200,40,160}, {136,24,108}, {244,116,214}, {242,232,204}, {124,42,112}, {0,0,0}, {0,0,0}, {60,20,50}, {255,214,80}, {0,0,0} }, 0x400 },
    { // 5 Mithril
      { "........Lm",
        ".......LMm",
        "......LMm",
        ".....LMm",
        "....LMm",
        "....LMa",
        "...LMam",
        "...LaMm",
        "..aaaaa",
        "..aMeMaHHHaHHHHHHaHHHHHHaH",
        "..aMeMaHhHaHhHHHHaHhHHHHah",
        "..aaaaa",
        "...LaMm",
        "...LMam",
        "....LMa",
        "....LMm",
        ".....LMm",
        "......LMm",
        ".......LMm" },
      "4444662", { {228,228,238}, {184,184,200}, {110,170,255}, {68,118,212}, {196,228,255}, {234,192,80}, {0,0,0}, {0,0,0}, {0,0,0}, {160,228,255}, {0,0,0}, {0,0,0} }, 0x200 },
    { // 6 Voidsteel (Crimson): dark violet steel, a glowing void core, purple-lit edges
      { "......cM",
        ".....cMMm",
        "....cMMmm",
        "...cLMMm",
        "...LMMm",
        "..cLMm",
        "..LMMm",
        "..aaaaaa",
        ".aMbbbMa",
        ".aMbdbMaHHHhHHHHhHHaHHHhHH",
        ".aMbbbMaHhHHHHhHHHaHhHHHHh",
        ".aMMbMMa",
        "..aaaaaa",
        "..LMMm",
        "..cLMm",
        "...LMMm",
        "...cLMMm",
        "....cMMmm",
        ".....cMMm" },
      "6626662", { {40,30,52}, {26,18,36}, {76,54,128}, {46,30,86}, {140,108,210}, {58,52,70}, {170,80,255}, {200,120,255}, {255,230,255}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x1c0 },
    { // 7 Eternium
      { ".........b",
        "........bL",
        ".......bLM",
        "......bLMm",
        ".....bLMm",
        "....bLMm",
        "...bLMMm",
        "..bLMMMm",
        "..ffffff",
        "..feeeefHHaHHHHHaHHHHHaHHc",
        "..feeeefHhaHhHHHaHhHHHaHHc",
        "..ffffff",
        "..bLMMMm",
        "...bLMMm",
        "....bLMm",
        ".....bLMm",
        "......bLMm",
        ".......bLM",
        "........bL" },
      "4444662", { {236,236,246}, {188,190,210}, {242,242,255}, {186,192,220}, {255,255,255}, {234,196,90}, {150,240,255}, {90,210,255}, {0,0,0}, {90,210,255}, {176,184,214}, {0,0,0} }, 0x2c0 },
    { // 8 Frostite (Frost): ice blades with crystal spikes, a frosted silver collar, a cold cyan gem
      { "....d...d",
        "...dLd.dL",
        "...LMd.LM",
        "..dLMMLMm",
        "...LMMMm",
        "...LMMm",
        "..LMMMm",
        "..aaaaaa",
        "..abccba",
        "..abccbaHHeHHHHHeHHHHHeHHH",
        "..abccbaHheHHHHHeHHHHHeHHh",
        "..aaaaaa",
        "..LMMMm",
        "...LMMm",
        "...LMMMm",
        "..dLMMLMm",
        "...LMd.LM",
        "...dLd.dL",
        "....d...d" },
      "6462362", { {64,76,104}, {42,50,74}, {150,215,245}, {95,165,215}, {225,248,255}, {196,206,222}, {110,180,230}, {140,240,255}, {235,250,255}, {238,244,250}, {0,0,0}, {0,0,0} }, 0x180 },
    { // 9 Rimesteel (Frost): a steel-blue pick over a heavy rime-crusted hammer, aurora glass in the collar
      { ".......Lm",
        "......LMm",
        ".....LMMm",
        "....dLMm",
        "....LMMm",
        "...dLMm",
        "...LMMm",
        "..ffffff",
        "..fbeebf",
        "..fbeebfHHHaHHHHaHHHHaHHHH",
        "..fbeebfHhHaHhHHaHhHHaHhHh",
        "..ffffff",
        "..MMMMMMm",
        "..LMMMMMm",
        "..dMMMMMm",
        "..LMMMMmm",
        "..dmdmdmd",
        "...d.d.d" },
      "3444462", { {72,64,62}, {50,44,44}, {150,170,215}, {100,118,165}, {205,220,245}, {226,232,244}, {54,62,88}, {0,0,0}, {236,246,255}, {110,255,190}, {72,82,112}, {0,0,0} }, 0x200 },
    { // 10 Everfrost (Frost): a royal-blue crescent, glowing frost runes, an icicle spear on top
      { "........c",
        ".......cLc",
        "......cLMm",
        ".....cLMMm",
        "....bLMMm",
        "...bLMMm",
        "..bLMMMm",
        "..aaaaaaa",
        "..aeeeeea",
        "..aeffeeaHHgHHHHgHHHHgHHHc",
        "..aeeffeaHhgHhHHgHhHHgHHHc",
        "..aaaaaaa",
        "..bLMMMm",
        "...bLMMm",
        "....bLMMm",
        "....c.LMMm",
        "...c...LMm",
        "........LM",
        ".........c" },
      "6424663", { {44,54,96}, {30,38,72}, {80,130,255}, {50,86,190}, {170,205,255}, {200,210,230}, {30,50,120}, {190,240,255}, {0,0,0}, {120,190,255}, {230,250,255}, {200,210,230} }, 0x680 },
    { // Golden (skin)
      { "......Lm",
        ".....LMm",
        "....LLMm",
        "....LMMm",
        "...LLMm",
        "...LMMm",
        "...LMMm",
        "..LLMMMm",
        "..bbbbbb",
        "..bbeebbHHHaHHHHHaHHHHHaHH",
        "..bbeebbHhHaHhHHHaHhHHHaHh",
        "..bbbbbb",
        "..MMMMmm",
        "...MMMm",
        "...MMmm",
        "...MMm",
        "....Mmm",
        "....mMm",
        ".....mm" },
      "4644862", { {124,74,42}, {90,52,30}, {252,212,72}, {202,152,40}, {255,250,200}, {236,190,60}, {206,156,44}, {0,0,0}, {0,0,0}, {225,40,64}, {0,0,0}, {0,0,0} }, 0x200 },
    { // Candy Cane (skin)
      { "....mmMM",
        "...mm..MM",
        "..MM....mm",
        "..MM....mm",
        "..mm....MM",
        "..mm",
        "..MM",
        "..MM",
        "..aaaa",
        "..abbaHHhhHHhhHHhhHHhhHHhh",
        "..abbahHHhhHHhhHHhhHHhhHHh",
        "..aaaa",
        "..mm",
        "..MM",
        "..mm",
        "...MM",
        "...mm",
        "....M" },
      "6644662", { {245,245,245}, {222,50,56}, {245,245,245}, {222,50,56}, {255,255,255}, {80,200,120}, {50,150,90}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // Crystal (skin)
      { ".....c",
        "....cL.c",
        "....cLcL",
        "...cLMLm",
        "..c.LMm",
        "...LMMm",
        "..LMMm.c",
        "..LMMMcm",
        "..aaaaaa",
        "..abLLbaHHHhHHHHhHHHHhHHHH",
        "..abLLbaHhHHhHHHHhHHHhHHHh",
        "..aaaaaa",
        "..mMMMcm",
        "..mMMm.c",
        "...mMMm",
        "..c.mMm",
        "...cmMLm",
        "....cmL.c",
        ".....c" },
      "6624662", { {112,92,142}, {80,64,104}, {120,235,255}, {70,170,230}, {230,255,255}, {80,64,104}, {150,130,190}, {190,150,255}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x09c },
    { // Flame (skin)
      { "....f..e",
        "...fe.ef",
        "...eLef",
        "..feLLe",
        "..eLLMe",
        "...LMMe",
        "..eLMMm",
        "..eLMMMm",
        "..aaaaaa",
        "..aLLLLaHgHHHgHHHgHHHgHHHg",
        "..aLLLLaHHgHHHgHHHgHHHgHHH",
        "..aaaaaa",
        "..eLMMMm",
        "..eLMMm",
        "...LMMe",
        "..eLLMe",
        "..feLLe",
        "...fe.ef",
        "....f..e" },
      "6444222", { {62,42,36}, {40,28,24}, {255,170,40}, {255,90,30}, {255,246,160}, {80,50,40}, {0,0,0}, {0,0,0}, {0,0,0}, {230,60,20}, {255,200,60}, {255,120,40} }, 0xe1c },
    { // Bone (skin)
      { "......MM",
        ".....MMm",
        ".....Mm",
        "....MMm",
        "....Mm",
        "...MMm",
        "...Mm",
        "..LMMMMm",
        ".LMaaMaaM..............MM",
        ".LMaaMaaMHHhHHHHhHHHHhHHMm",
        ".LMMMaMMMHhHHHHhHHHHhHHHMm",
        "..mMbMbMm..............Mm",
        "...mbmbm",
        "...MMm",
        "....Mm",
        "....MMm",
        ".....Mm",
        ".....MMm",
        "......MM" },
      "4444662", { {228,220,200}, {188,178,158}, {242,236,220}, {196,188,168}, {255,255,248}, {56,46,46}, {250,250,240}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // Eternium Edge (skin)
      { "..L",
        "..LM",
        "..LMm",
        "..LMMm",
        "..LMMm",
        "..LMMMm",
        "..LMMMm",
        "..LMMMMm",
        "..aaaaaa",
        "..abbbbaHHHHaHHHHHHaHHHHHH",
        "..abbbbaHhHHaHhHHHHaHhHHHh",
        "..aaaaaa",
        "...LMMm",
        "....LMm",
        ".....LMm",
        "......Lm" },
      "6644662", { {70,60,90}, {50,42,66}, {120,96,160}, {84,66,120}, {215,160,255}, {40,34,52}, {160,100,230}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x050 },
    { // Starfall (skin)
      { ".......cb",
        "......cbb",
        ".....cbb",
        "....cbb",
        "....bM",
        "....MM",
        "...MLLM",
        "MMMMLLLMMM",
        ".MMLLLLLM",
        "..MLLLLMHHHaHHHHHaHHHHHaHH",
        "..MLLLLMHhHaHhHHHaHhHHHaHh",
        ".MMLMMLMM",
        ".MM...MM",
        "MM....cbb",
        ".....cbb",
        "......cb",
        "......cbb",
        ".......cb",
        "........c" },
      "4224662", { {56,56,120}, {38,38,90}, {255,225,120}, {230,180,70}, {255,255,230}, {236,196,90}, {200,220,255}, {130,160,255}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x0dc },
    { // Prism (skin)
      { ".......L",
        "......LM",
        ".....LMm",
        ".....LMm",
        "....LMmm",
        "....LMm",
        "...LMMm",
        "..LMMmm",
        "..aaaaaa",
        "..abbbbaHHHaHHHHHaHHHHHaHH",
        "..abbbbaHhHaHhHHHaHhHHHaHh",
        "..aaaaaa",
        "..mMMLL",
        "...mMML",
        "....mML",
        "....mmML",
        ".....mML",
        ".....mML",
        "......mL" },
      "6644662", { {240,240,250}, {190,190,205}, {255,80,80}, {80,255,80}, {80,120,255}, {200,200,215}, {255,255,255}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x05c },
    { // 15 Fishbone (skin, Reel Legend): a fish skeleton for a head (skull with an eye socket up top,
      // ribs off the spine, a forked tail fin below), bound to a driftwood handle with kelp
      { ".....mLm",
        "....mLMa",
        "....LMMm",
        "...MbMbM",
        "...MMMMm",
        "...M.M.M",
        "...MMMMm",
        "..M.M.M.M",
        "..cccccc",
        "..cMMMMcHHHhHHcHHHHhHHcHHH",
        "..cMMmmcHhHHHHcHHHhHHHcHHh",
        "..cccccc",
        "..M.M.M.M",
        "...MMMMm",
        "...M.M.M",
        "...MMMm",
        "..LMm.mML",
        ".LMm...mML",
        "Lm.......mL" },
      "4266662", { {150,130,100}, {110,94,70}, {236,230,210}, {196,188,166}, {255,252,240}, {50,44,44}, {170,160,140}, {60,130,80}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x000 },
    { // 16 Skeleton Key (skin, Keymaster): the head is a golden key: the bow (a ring with a glowing
      // gem in the hole) points up, the bit with its teeth points down
      { "...LLLL",
        "..LMbbML",
        "..MbaabM",
        "..MbaabM",
        "..LMbbMm",
        "...mMMm",
        "....Mm",
        "....Mm",
        "..cccccc",
        "..cMMMMcHHHhHHHHhHHHHhHHHH",
        "..cMMmmcHhHHHHhHHHHhHHHHHh",
        "..cccccc",
        "....Mm",
        "....Mm",
        "..MMMm",
        "....Mm",
        "..MMMm",
        "...MMm",
        "....mm" },
      "2464662", { {90,60,40}, {64,42,28}, {236,192,70}, {190,146,40}, {255,240,170}, {120,220,255}, {150,110,30}, {170,176,190}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x020 },
    { // 17 Couture (skin, Style Icon): a glossy pink head studded with diamonds, a gold collar
      // and a ribbon bow tied at the handle
      { ".....Lm",
        "....LMb",
        "....LMm",
        "...LMbm",
        "...LMMm",
        "..bLMMm",
        "...LMMm",
        "..LMbMMm",
        "..aaaaaa.c",
        "..aLbbLacHHHhHHHHhHHHHhHHH",
        "..aMbbMacHhHHHHhHHHHhHHHHh",
        "..aaaaaa.c",
        "..MMbMmm",
        "...MMMm",
        "...MbMm",
        "...MMm",
        "....Mbm",
        "....mMm",
        ".....mm" },
      "6664662", { {245,240,245}, {210,200,215}, {240,120,180}, {200,80,140}, {255,200,230}, {240,200,90}, {200,250,255}, {230,60,120}, {0,0,0}, {0,0,0}, {0,0,0}, {0,0,0} }, 0x040 },
};

// ===================================================================
//  Drills (Fungal + Celestial sets). Built in 3D, not from a profile: a
//  wrapped pistol grip in the hand, a rounded motor housing above it with a
//  colored band, a chuck collar, and a long conical bit with two helical
//  flutes (its own part, MP_BIT, so actors3d.c can spin it). Each drill has
//  its own trimmings (mushrooms, a venom tank, petals, star gems, a nebula
//  swirl and orbit ring, gold filigree and a halo, forge vents and stacks).
//  Relative to the hand: x across, y up, -z forward; the bit's axis runs
//  along z at (0, DAXIS) (between voxels, so it's round).
//  Palette: 0 grip, 1 grip band, 2 housing, 3 housing shade, 4 housing light,
//  5 dark metal, 6 band / accent, 7 glow, 8 trim, 9 bit, 10 bit groove, 11 bit edge.
// ===================================================================
enum { DS_MYCELITE, DS_VENOM, DS_BLOOM, DS_ASTRAL, DS_NEBULA, DS_CELESTIUM, DS_STARFORGE };
typedef struct { unsigned char c[12][3]; unsigned short glow; } DrillDef;
static const DrillDef DRILLDEF[7] = {
    { { {92,64,46}, {150,112,72}, {205,180,145}, {158,132,100}, {236,218,188}, {96,84,74}, {196,112,60}, {255,214,140}, {176,62,46}, {214,188,148}, {132,100,70}, {250,234,204} }, 0x080 },   // Mycelite
    { { {40,48,36}, {84,112,52}, {62,98,54}, {38,64,34}, {98,142,78}, {44,46,50}, {186,232,60}, {120,255,80}, {200,240,214}, {112,200,42}, {40,88,22}, {204,255,124} }, 0x880 },         // Venom
    { { {66,96,48}, {132,174,82}, {240,204,218}, {198,150,170}, {255,234,242}, {112,80,100}, {92,170,82}, {255,240,140}, {255,122,200}, {255,128,204}, {168,58,128}, {255,212,240} }, 0x880 },  // Bloomstone
    { { {52,46,84}, {152,142,204}, {202,198,236}, {140,132,192}, {242,240,255}, {72,64,112}, {150,112,255}, {255,240,170}, {184,164,255}, {182,162,255}, {88,70,172}, {240,232,255} }, 0x880 }, // Astral
    { { {40,24,56}, {124,62,152}, {92,42,124}, {56,24,82}, {152,84,194}, {40,30,62}, {255,112,222}, {255,150,240}, {112,204,255}, {255,112,222}, {88,50,182}, {164,222,255} }, 0x980 },     // Nebula
    { { {240,232,204}, {214,170,70}, {246,243,232}, {200,196,182}, {255,255,250}, {222,176,72}, {242,202,92}, {255,250,200}, {255,240,160}, {255,242,184}, {200,160,82}, {255,255,232} }, 0x980 }, // Celestium
    { { {40,36,36}, {124,72,40}, {66,62,66}, {40,38,42}, {112,106,110}, {30,28,30}, {255,140,40}, {255,170,60}, {255,232,120}, {255,152,52}, {150,52,22}, {255,242,152} }, 0xb80 },        // Starforge
};
static int HX, HYc;                         // the hand's middle (model voxels)
#define DAXIS 7                             // drills: the bit's axis, voxels above the hand
static void DV(int x, int y, int z, int k) { V(HX + x, HYc + y, z, KP(k)); }
// distance of voxel (x, y) from the bit's axis
static float dAx(int x, int y) { float dx = x + 0.5f, dy = y + 0.5f - DAXIS; return sqrtf(dx * dx + dy * dy); }
// a ring / disc round the axis (x-y plane) at z
static void dRing(int z, float r0, float r1, int k) {
    for (int y = DAXIS - 7; y < DAXIS + 7; y++) for (int x = -7; x < 7; x++) { float d = dAx(x, y); if (d >= r0 && d <= r1) DV(x, y, z, k); }
}
static void buildDrillBody(int style) {
    // the grip, wrapped, with a trigger and a pommel
    for (int y = -4; y < 4; y++) for (int z = -1; z < 3; z++) for (int x = -2; x < 2; x++) {
        bool corner = (x == -2 || x == 1) && (z == -1 || z == 2);
        if (corner) continue;
        DV(x, y, z, (y & 1) && y < 2 ? 1 : 0);
    }
    for (int x = -2; x < 2; x++) for (int z = -2; z < 4; z++) if (!((x == -2 || x == 1) && (z == -2 || z == 3))) DV(x, -5, z, 5);   // pommel
    for (int y = 0; y < 3; y++) { DV(-1, y, -3, 5); DV(0, y, -3, 5); }                  // trigger guard + trigger
    DV(-1, 3, -3, 5); DV(0, 3, -3, 5); DV(-1, 1, -2, 6); DV(0, 1, -2, 6);
    // the motor housing: a rounded box, light on top, shaded underneath
    for (int y = 3; y < 11; y++) for (int z = -9; z < 4; z++) for (int x = -4; x < 4; x++) {
        int ex = x + 4 < 3 - x ? x + 4 : 3 - x, ey = y - 3 < 10 - y ? y - 3 : 10 - y, ez = z + 9 < 3 - z ? z + 9 : 3 - z;
        if ((ex == 0) + (ey == 0) + (ez == 0) >= 2) continue;
        if (ex <= 1 && ey <= 1 && ez <= 1 && (ex + ey + ez) < 2) continue;
        DV(x, y, z, y >= 9 ? 4 : y <= 4 ? 3 : 2);
    }
    for (int z = -8; z < 3; z++) for (int y = 6; y < 8; y++) { DV(-5, y, z, 6); DV(4, y, z, 6); }   // the band down each side
    for (int x = -3; x < 3; x++) for (int y = 6; y < 8; y++) DV(x, y, -10, 6);
    for (int y = 4; y < 10; y++) for (int x = -3; x < 3; x++) DV(x, y, 4, 5);           // back cap
    for (int y = 5; y < 9; y++) for (int x = -2; x < 2; x++) DV(x, y, 5, 5);
    // the chuck: a stepped collar round the axis
    for (int z = -11; z < -9; z++) dRing(z, 0, z == -11 ? 2.9f : 3.2f, 5);      // (its lip is on the rotor; the bit starts at -12)
    // trimmings (housing: x -4..3, y 3..10, z -9..3; its top is y 10, its sides x -5 / 4)
    switch (style) {
    case DS_MYCELITE:
        for (int m = 0; m < 2; m++) {                                     // two mushrooms growing out of the top
            int mz = m ? 0 : -6, mx0 = m ? 1 : -3, h = m ? 2 : 3;
            for (int y = 11; y < 11 + h; y++) DV(mx0, y, mz, 4);
            for (int z = mz - 2; z <= mz + 2; z++) for (int x = mx0 - 2; x <= mx0 + 2; x++) {
                int ax = abs(x - mx0), az = abs(z - mz);
                if (ax + az <= 3) DV(x, 11 + h, z, 8);
                if (ax + az <= 1) DV(x, 12 + h, z, 8);
            }
            DV(mx0 - 1, 12 + h, mz, 4); DV(mx0 + 1, 11 + h, mz + 1, 4); DV(mx0, 12 + h, mz - 1, 4);   // cap spots
        }
        for (int z = -8; z < 3; z += 3) { DV(-5, 8, z, 4); DV(-5, 9, z + 1, 4); DV(4, 8, z + 1, 4); DV(4, 9, z + 2, 4); }   // mycelium threads
        DV(-5, 5, -7, 7); DV(4, 5, -3, 7); DV(-5, 9, 1, 7); DV(4, 9, -7, 7);      // glowing spores
        break;
    case DS_VENOM:
        for (int z = -7; z < 2; z++) for (int x = -3; x < 3; x++) for (int y = 11; y < 15; y++) {   // the venom tank
            bool edge = x == -3 || x == 2 || z == -7 || z == 1 || y == 14;
            bool post = (x == -3 || x == 2) && (z == -7 || z == 1);
            if (post || (y == 14 && edge)) DV(x, y, z, 5);
            else if (edge) DV(x, y, z, y < 13 ? 7 : 8);
            else if (y < 13) DV(x, y, z, 7);
        }
        for (int z = -8; z < 3; z += 2) { DV(-5, 6, z, 5); DV(4, 7, z, 5); }    // hazard stripes in the band
        DV(-1, 15, -3, 5); DV(0, 15, -3, 5); DV(-1, 16, -3, 6); DV(0, 16, -3, 6);   // the cap
        break;
    case DS_BLOOM:
        for (int z = -8; z < 2; z += 4) {                                 // leaves climbing the housing
            DV(-5, 8, z, 6); DV(-6, 8, z + 1, 6); DV(-6, 9, z + 1, 6); DV(-5, 9, z + 2, 1);
            DV(4, 9, z + 2, 6); DV(5, 9, z + 3, 6); DV(5, 10, z + 3, 6); DV(4, 10, z + 4, 1);
        }
        for (int z = -3; z < 0; z++) for (int x = -2; x < 2; x++) DV(x, 11, z, 8);   // a flower on top
        DV(-2, 12, -2, 8); DV(1, 12, -2, 8); DV(-1, 12, -4, 8); DV(-1, 12, 0, 8); DV(-1, 12, -2, 7); DV(0, 12, -2, 7);
        break;
    case DS_ASTRAL:
        for (int s = 0; s < 2; s++) {                                     // a four-point star gem on each side
            int x = s ? 4 : -5, cz = -3, cy = 7;
            DV(x, cy, cz, 7); DV(x, cy + 1, cz, 7); DV(x, cy - 1, cz, 7); DV(x, cy + 2, cz, 8); DV(x, cy - 2, cz, 8);
            DV(x, cy, cz - 1, 7); DV(x, cy, cz + 1, 7); DV(x, cy, cz - 2, 8); DV(x, cy, cz + 2, 8);
            DV(s ? 5 : -6, cy, cz, 7);
        }
        for (int s = 0; s < 2; s++) for (int t = 0; t < 4; t++) {         // swept tail fins
            int x = s ? 3 + t / 2 : -4 - t / 2;
            for (int y = 10; y < 12 + t / 2; y++) DV(x, y, 1 + t, 8);
        }
        DV(-2, 11, -7, 7); DV(1, 11, -4, 7); DV(-1, 11, -1, 7);           // star specks on top
        break;
    case DS_NEBULA:
        for (int s = 0; s < 2; s++) for (int i = 0; i < 16; i++) {        // a swirl painted on each side
            float a = i * 0.6f, r = 0.5f + i * 0.2f;
            int y = (int)floorf(6.5f + sinf(a) * r), z = (int)floorf(-3 + cosf(a) * r * 1.4f);
            if (y > 3 && y < 10 && z > -9 && z < 3) DV(s ? 4 : -5, y, z, i & 1 ? 8 : 6);
        }
        for (int z = -6; z < 0; z++) for (int x = -2; x < 2; x++) DV(x, 11, z, z == -6 || z == -1 || x == -2 || x == 1 ? 5 : 7);   // core window
        break;
    case DS_CELESTIUM:
        for (int z = -8; z < 3; z++) { DV(-5, 4, z, 5); DV(4, 4, z, 5); DV(-5, 9, z, 5); DV(4, 9, z, 5); }   // gold filigree
        for (int s = 0; s < 2; s++) {                                     // a sun emblem on each side
            int x = s ? 5 : -6;
            for (int y = 5; y < 9; y++) for (int z = -5; z < -1; z++) { float dy = y - 6.5f, dz = z + 2.5f; if (dy * dy + dz * dz < 3.3f) DV(x, y, z, 7); }
            DV(x, 10, -3, 8); DV(x, 3, -4, 8); DV(x, 7, -7, 8); DV(x, 6, 0, 8);
        }
        for (int z = -8; z < 2; z += 4) DV(-1, 11, z, 5), DV(0, 11, z, 5);
        break;
    case DS_STARFORGE:
        for (int s = 0; s < 2; s++) for (int z = -7; z < 3; z += 3)       // glowing vents
            for (int y = 7; y < 10; y++) DV(s ? 4 : -5, y, z, 7);
        for (int s = 0; s < 2; s++) {                                     // two exhaust stacks with hot tips
            int x = s ? 1 : -3;
            for (int y = 10; y < 15; y++) for (int dz = 0; dz < 2; dz++) DV(x, y, dz, 5), DV(x + 1, y, dz, 5);
            DV(x, 15, 0, 8); DV(x + 1, 15, 1, 8); DV(x, 15, 1, 7); DV(x + 1, 15, 0, 7);
        }
        for (int z = -8; z < 3; z += 4) { DV(-5, 4, z, 4); DV(4, 4, z, 4); DV(-5, 9, z, 4); DV(4, 9, z, 4); }   // rivets
        break;
    }
}
// The rotor: the chuck's lip and the style's ring round the axis, its own part (MP_ROTOR) so
// actors3d.c can turn it: segmented so the turning shows, plus a pinwheel of petals (Bloomstone),
// an orbit ring with two moons (Nebula), a halo with gems (Celestium), an orbiting star (Astral),
// a toothed gear (Starforge), glowing spore bulbs (Mycelite) or venom drops (Venom)
static void buildDrillRotor(int style) {
    for (int y = DAXIS - 7; y < DAXIS + 7; y++) for (int x = -7; x < 7; x++) {       // the lip, in 6 segments
        float d = dAx(x, y);
        if (d < 3.0f || d > 3.7f) continue;
        float a = atan2f(y + 0.5f - DAXIS, x + 0.5f);
        int seg = (int)floorf((a + 3.1416f) / 1.0472f);
        DV(x, y, -11, (seg & 1) ? 5 : (style == DS_STARFORGE || style == DS_NEBULA ? 7 : 6));
    }
    switch (style) {
    case DS_MYCELITE:
        for (int k = 0; k < 6; k++) {                                     // spore bulbs on short stalks
            float a = k * 1.0472f, cx = cosf(a), cy = sinf(a);
            DV((int)floorf(cx * 4.0f), (int)floorf(DAXIS + cy * 4.0f), -10, 4);
            DV((int)floorf(cx * 4.9f), (int)floorf(DAXIS + cy * 4.9f), -10, 7);
            DV((int)floorf(cx * 4.9f), (int)floorf(DAXIS + cy * 4.9f), -11, 8);
        }
        break;
    case DS_VENOM:
        for (int k = 0; k < 3; k++) {                                     // three curved fan blades with venom tips
            float a0 = k * 2.0944f;
            for (int t = 0; t < 5; t++) {
                float a = a0 + t * 0.16f, r = 3.8f + t * 0.35f;
                DV((int)floorf(cosf(a) * r), (int)floorf(DAXIS + sinf(a) * r), -10, t == 4 ? 7 : 6);
            }
        }
        break;
    case DS_BLOOM:
        for (int k = 0; k < 6; k++) {                                     // a pinwheel of petals
            float a = k * 1.0472f + 0.3f, cx = cosf(a), cy = sinf(a);
            for (int t = 4; t <= 6; t++) {
                int x = (int)floorf(cx * t), y = (int)floorf(DAXIS + cy * t);
                DV(x, y, -11, t == 6 ? 11 : 8); if (t < 6) DV(x, y, -10, 8);
                if (t == 5) DV((int)floorf(cx * t - cy), (int)floorf(DAXIS + cy * t + cx), -11, 8);
            }
        }
        break;
    case DS_ASTRAL:
        dRing(-10, 4.9f, 5.4f, 1);                                        // a faint track with a star riding it
        for (int k = 0; k < 2; k++) {
            float a = k * 3.1416f + 0.6f;
            int x = (int)floorf(cosf(a) * 5.3f), y = (int)floorf(DAXIS + sinf(a) * 5.3f);
            DV(x, y, -10, 7); DV(x + 1, y, -10, 8); DV(x - 1, y, -10, 8); DV(x, y + 1, -10, 8); DV(x, y - 1, -10, 8);
            DV(x, y, -9, 7); DV(x, y, -11, 7);
        }
        break;
    case DS_NEBULA:
        dRing(-10, 4.8f, 5.7f, 8);                                        // the orbit ring and its two moons
        for (int k = 0; k < 2; k++) {
            float a = k * 3.1416f + 1.2f;
            float cx = cosf(a) * 5.2f, cy = DAXIS + sinf(a) * 5.2f;
            for (int y = (int)cy - 1; y <= (int)cy + 1; y++) for (int x = (int)cx - 1; x <= (int)cx + 1; x++) for (int z = -11; z <= -9; z++) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 10.0f;
                if (dx * dx + dy * dy + dz * dz < 2.3f) DV(x, y, z, k ? 7 : 6);
            }
        }
        break;
    case DS_CELESTIUM:
        dRing(-13, 4.6f, 5.5f, 8);                                        // a halo round the bit, with four gems
        for (int k = 0; k < 4; k++) {
            float a = k * 1.5708f + 0.785f;
            int x = (int)floorf(cosf(a) * 5.1f), y = (int)floorf(DAXIS + sinf(a) * 5.1f);
            DV(x, y, -13, 7); DV(x, y, -12, 7); DV(x, y, -14, 11);
        }
        break;
    case DS_STARFORGE:
        dRing(-10, 3.6f, 4.5f, 5);                                        // a toothed gear
        for (int k = 0; k < 8; k++) {
            float a = k * 0.7854f, cx = cosf(a), cy = sinf(a);
            for (int t = 0; t < 2; t++) DV((int)floorf(cx * (4.8f + t)), (int)floorf(DAXIS + cy * (4.8f + t)), -10, t ? 8 : 4);
        }
        dRing(-10, 3.6f, 3.9f, 7);                                        // glowing where it meets the chuck
        break;
    }
}
static void buildDrillBit(int style) {
    const int Z0 = -12, LEN = 14;
    for (int i = 0; i < LEN; i++) {
        int z = Z0 - i;
        float t = (float)i / (LEN - 1), r = 3.1f * (1.0f - t) + 0.35f;
        for (int y = DAXIS - 5; y < DAXIS + 5; y++) for (int x = -5; x < 5; x++) {
            float d = dAx(x, y);
            if (d > r) continue;
            float th = atan2f(y + 0.5f - DAXIS, x + 0.5f);
            float f = th / 6.2832f * 2.0f + i * 0.16f;
            f -= floorf(f);
            int k = f < 0.28f ? 11 : f < 0.42f ? 10 : 9;                  // two flutes: a bright edge, a dark groove
            if (i >= LEN - 2) k = 11;                                     // the tip
            DV(x, y, z, k);
        }
    }
    if (style == DS_VENOM) { DV(-1, DAXIS - 2, Z0 - LEN + 2, 7); DV(-1, DAXIS - 3, Z0 - LEN + 2, 7); }   // a drip of venom
}

static char pickAt(const PickDef* d, int r, int c) {
    if (r < 0 || r >= PICK_ROWS || c < 0 || !d->row[r]) return '.';
    for (int i = 0; i <= c; i++) if (!d->row[r][i]) return '.';
    return d->row[r][c];
}
static const PickDef* pickDefOf(int pk) {   // NULL for the drills
    if (pk < W3_FIRST_DRILL) return &PICKDEF[pk];
    if (pk < W3_PICK_TIERS) return NULL;
    return &PICKDEF[pk - (W3_PICK_TIERS - W3_PROFILE_PICKS)];
}
static void buildPick(int pk) {
    const PickDef* d = pickDefOf(pk);
    if (!d) return;
    for (int r = 0; r < PICK_ROWS; r++)
        for (int c = 0; c < PICK_COLS; c++) {
            char ch = pickAt(d, r, c);
            if (ch == '.' || ch == 0 || ch == ' ') continue;
            int idx, w;
            switch (ch) {
            case 'H': idx = 0; w = 2; break;
            case 'h': idx = 1; w = 2; break;
            case 'M': idx = 2; w = 4; break;
            case 'm': idx = 3; w = 4; break;
            case 'L': idx = 4; w = 4; break;
            default:
                if (ch < 'a' || ch > 'g') continue;
                idx = 5 + (ch - 'a'); w = d->thick[ch - 'a'] - '0';
                break;
            }
            if (idx >= 2 && idx <= 4) {                   // head: bevel the outline, Prism bands its colors
                const int N[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                for (int k = 0; k < 4; k++) {
                    char n = pickAt(d, r + N[k][0], c + N[k][1]);
                    if (n == '.' || n == 0 || n == 'H' || n == 'h') { w = 2; break; }
                }
                if (pk == W3_PICK_PRISM) idx = 2 + ((r / 3 + c / 2) % 3);
            }
            int y = HYc + 9 - r, z = c - PICK_HAND;
            for (int x = -w / 2; x < w - w / 2; x++) V(HX + x, y, z, KP(idx));
        }
}
#define RING_Z (-18)                                      // the Eternium ring: round the head's middle
static void buildPickRing(int pk) {                       // Eternium: a glowing ring floats round the head
    if (pk != 7) return;
    for (int i = 0; i < 24; i++) {
        float a = i * 0.2618f;
        int y = (int)floorf(cosf(a) * 6.5f), x = (int)floorf(sinf(a) * 4.5f);
        if (abs(y) > 2 || abs(x) > 2) V(HX + x, HYc + y, RING_Z, KP(7));
    }
}
// The trail / spark color of each tool: the crafted ones, then the skins
static const unsigned char TRAIL[W3_NUM_PICKS][3] = {
    { 230, 200, 150 }, { 255, 170, 90 }, { 255, 110, 70 }, { 150, 240, 255 }, { 255, 110, 220 }, { 170, 210, 255 },
    { 190, 110, 255 }, { 170, 245, 255 }, { 170, 230, 255 }, { 140, 255, 200 }, { 130, 180, 255 },
    { 255, 210, 140 }, { 150, 255, 90 }, { 255, 150, 215 }, { 200, 180, 255 }, { 255, 130, 230 }, { 255, 240, 170 }, { 255, 160, 60 },
    // Golden, Candy Cane, Crystal, Flame, Bone, Eternium Edge, Starfall, Prism, Fishbone, Skeleton Key, Couture
    { 255, 214, 90 }, { 255, 120, 130 }, { 140, 235, 255 }, { 255, 150, 50 }, { 236, 230, 212 }, { 200, 140, 255 },
    { 255, 226, 120 }, { 235, 235, 255 }, { 150, 220, 225 }, { 255, 214, 100 }, { 255, 140, 200 } };
// The head's top and bottom tips (model voxels, the hand at HX, HYc)
static void pickTips(int pk, float a[3], float b[3]) {
    const PickDef* d = pickDefOf(pk);
    a[0] = b[0] = (float)HX; a[1] = b[1] = (float)HYc; a[2] = b[2] = -18.0f;
    if (!d) return;
    for (int pass = 0; pass < 2; pass++)
        for (int k = 0; k < PICK_ROWS; k++) {
            int r = pass ? PICK_ROWS - 1 - k : k;
            int c0 = -1, c1 = -1;
            for (int c = 0; c < 8; c++) { char ch = pickAt(d, r, c); if (ch != '.' && ch && ch != ' ') { if (c0 < 0) c0 = c; c1 = c; } }
            if (c0 < 0) continue;
            float* o = pass ? b : a;
            o[0] = (float)HX; o[1] = HYc + 9 - r + (pass ? 0.0f : 1.0f); o[2] = (c0 + c1 + 1) * 0.5f - PICK_HAND;
            break;
        }
}

// A tool's palette keys, with their materials (toolmat3d.c)
_Static_assert(W3_NUM_PICKS == TM_TOOLS, "toolmat3d.c needs a row of materials per tool model");
static void toolPalette(int pk) {
    const PickDef* pd = pickDefOf(pk);
    const unsigned char (*cc)[3] = pd ? pd->c : DRILLDEF[pk - W3_FIRST_DRILL].c;
    unsigned short gl = pd ? pd->glow : DRILLDEF[pk - W3_FIRST_DRILL].glow;
    for (int i = 0; i < 12; i++) {
        int g = (gl >> i) & 1;
        g = toolmat3dGlow(pk, i, g);
        pc(KP(i), cc[i][0], cc[i][1], cc[i][2], g);
    }
}

// ===================================================================
//  The whole look
// ===================================================================
int wardrobe3dPickModel(int code) {
    if (code == -1) return -1;
    if (code <= -2) { int t = -code - 2; return t >= W3_PICK_TIERS ? W3_PICK_TIERS - 1 : t; }
    if (code >= 1 && W3_SKIN0 + code < W3_NUM_PICKS) return W3_SKIN0 + code;
    return 0;
}

bool wardrobe3dBuild(VoxMesh* m, W3Model* o, const int look[4]) {
    CH  = look[0] < 0 || look[0] >= W3_NUM_CHARS ? 0 : look[0];
    HAT = look[1] < 0 || look[1] >= W3_NUM_HATS ? 0 : look[1];
    OUT = look[2] < 0 || look[2] >= W3_NUM_OUTFITS ? 0 : look[2];
    int pk = wardrobe3dPickModel(look[3]);
    MM = m; full = false;
    memset(o, 0, sizeof *o);
    PAL = o->pal;

    // ---- body sizes ----
    HIP = 12; TW = 6; TD = 4;
    if (CH == CH_BROKK) { HIP = 9; TW = 7; TD = 5; }
    if (CH == CH_YUKI) { TW = 7; TD = 5; }
    NECK = HIP + 12; LW = TW - 1; HY0 = NECK;
    HTOP = HY0 + 16 + (CH == CH_SPORE ? 5 : 0);
    o->hipY = (float)HIP; o->height = (float)(HTOP + 1);

    // ---- palette ----
    const CharDef* d = &CHARDEF[CH];
    pc(K_SKIN, d->skin[0], d->skin[1], d->skin[2], 0);
    pc(K_SKIN2, d->skin[0] * 85 / 100, d->skin[1] * 82 / 100, d->skin[2] * 82 / 100, 0);
    pmix(K_BLUSH, K_SKIN, 236, 112, 118, 38);
    pmix(K_MOUTH, K_SKIN, 120, 40, 44, 62);
    pc(K_EYE, d->eye[0], d->eye[1], d->eye[2], d->glow & 1);
    pc(K_EYEHI, 255, 255, 255, d->glow & 1);
    if (CH == CH_BOLT) pc(K_EYEHI, d->x[4][0], d->x[4][1], d->x[4][2], 1);
    pc(K_HAIR, d->hair[0], d->hair[1], d->hair[2], 0);
    pc(K_HAIR2, d->hair2[0], d->hair2[1], d->hair2[2], 0);
    pc(K_HAIR3, d->hair3[0], d->hair3[1], d->hair3[2], 0);
    pc(K_BROW, d->hair2[0], d->hair2[1], d->hair2[2], 0);
    for (int i = 0; i < 5; i++) pc(K_X1 + i, d->x[i][0], d->x[i][1], d->x[i][2], (d->glow >> (i + 1)) & 1);
    if (CH == CH_YUKI) { pc(K_HAND, d->hair[0], d->hair[1], d->hair[2], 0); pc(K_HAND2, d->hair2[0], d->hair2[1], d->hair2[2], 0); }
    else if (CH == CH_BOLT) { pc(K_HAND, d->hair[0], d->hair[1], d->hair[2], 0); pc(K_HAND2, d->hair2[0], d->hair2[1], d->hair2[2], 0); }
    else { pc(K_HAND, d->skin[0], d->skin[1], d->skin[2], 0); pc(K_HAND2, d->skin[0] * 85 / 100, d->skin[1] * 82 / 100, d->skin[2] * 82 / 100, 0); }
    const OutDef* od = &OUTDEF[OUT];
    for (int i = 0; i < 16; i++) pc(KO(i), od->c[i][0], od->c[i][1], od->c[i][2], (od->glow >> i) & 1);
    if (!(od->c[O_SLV][0] | od->c[O_SLV][1] | od->c[O_SLV][2])) PAL[KO(O_SLV)] = PAL[KO(O_TOP)];
    if (!(od->c[O_SLV2][0] | od->c[O_SLV2][1] | od->c[O_SLV2][2])) PAL[KO(O_SLV2)] = PAL[KO(O_TOP2)];
    static const struct { unsigned char c[8][3]; unsigned char glow; } HATDEF[W3_NUM_HATS] = {
        { { {240, 196, 56}, {196, 150, 36}, {255, 250, 200}, {84, 78, 70} }, 4 },                       // Miner Helmet
        { { {0} }, 0 },                                                                                 // No Hat
        { { {160, 105, 52}, {124, 78, 38}, {66, 42, 30}, {200, 206, 216}, {120, 200, 220} }, 0 },       // Cowboy
        { { {205, 55, 65}, {160, 38, 50}, {246, 246, 246}, {214, 214, 222} }, 0 },                     // Beanie
        { { {172, 178, 194}, {238, 228, 200}, {222, 178, 60}, {150, 130, 100}, {240, 220, 140} }, 0 },  // Viking
        { { {72, 62, 172}, {50, 40, 128}, {255, 230, 110} }, 4 },                                       // Wizard
        { { {235, 130, 45}, {255, 190, 190}, {250, 250, 245}, {120, 70, 40}, {60, 40, 34} }, 0 },        // Fox Ears
        { { {38, 38, 48}, {24, 24, 32}, {185, 32, 44}, {236, 196, 70} }, 0 },                           // Top Hat
        { { {245, 200, 60}, {196, 150, 36}, {80, 230, 120}, {255, 70, 80}, {150, 30, 40}, {250, 246, 236} }, 4 | 8 | 32 },   // Crown (+ blue below)
        { { {255, 240, 150}, {255, 255, 225} }, 3 },                                                    // Halo
        { { {34, 30, 44}, {245, 200, 60}, {170, 240, 255} }, 4 },                                       // Drip Cap
        { { {120, 130, 80}, {90, 98, 58}, {70, 60, 44}, {220, 50, 50}, {245, 245, 240}, {200, 205, 215} }, 0 },   // Bucket Hat
        { { {214, 196, 150}, {176, 158, 112}, {96, 110, 70}, {200, 160, 70}, {120, 100, 70} }, 0 },     // Pith Helmet
        { { {200, 40, 48}, {150, 28, 36}, {245, 240, 235} }, 0 },                                       // Team Bandana
        // the rebirth worlds' hats (V1.7)
        { { {96, 92, 106}, {60, 56, 70}, {255, 142, 36}, {255, 224, 120}, {146, 142, 158}, {216, 152, 72}, {44, 24, 28}, {232, 70, 28} }, 4 | 8 | 128 },     // Ember Visor
        { { {140, 204, 244}, {206, 240, 255}, {78, 144, 212}, {250, 253, 255}, {150, 246, 255}, {188, 202, 224}, {224, 232, 244}, {70, 96, 160} }, 16 },     // Frost Crown
        { { {228, 78, 116}, {160, 46, 84}, {206, 255, 150}, {244, 222, 200}, {198, 160, 148}, {248, 132, 156}, {96, 190, 176} }, 4 },                        // Spore Cap
        { { {246, 198, 66}, {186, 134, 40}, {255, 238, 150}, {90, 170, 255}, {255, 230, 136}, {255, 255, 244}, {176, 120, 255} }, 4 | 8 | 32 | 64 },         // Star Diadem
    };
    for (int i = 0; i < 8; i++) pc(KH(i), HATDEF[HAT].c[i][0], HATDEF[HAT].c[i][1], HATDEF[HAT].c[i][2], (HATDEF[HAT].glow >> i) & 1);
    if (HAT == 8) { pc(KH(5), 250, 246, 236, 0); pc(KH(6), 90, 170, 255, 1); }   // Crown: pearls, and a blue gem
    if (pk >= 0) toolPalette(pk);
    if (pk == W3_PICK_PRISM) { o->prismKeys[0] = KP(2); o->prismKeys[1] = KP(3); o->prismKeys[2] = KP(4); }

    // ---- head (pivot at the neck) ----
    partBegin(-15, HY0 - 18, -13, 15, HY0 + 25, 17);
    buildHead();
    if (hatCoversTop()) {               // the hat hides the top of the head: clear it so hair can't poke through
        static const signed char CUT[W3_NUM_HATS] = { -4, 0, -3, -4, -4, -3, 0, -3, -3, 0, -3, -4, -4, -4, -4, -4, -4, 0 };
        for (int y = HTOP + CUT[HAT]; y < HY0 + 25; y++) for (int z = -13; z < 17; z++) for (int x = -15; x < 15; x++)
            if ((x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f) <= 11.6f * 11.6f) V(x, y, z, 0);
    }
    partEnd(&o->part[MP_HEAD], 0, (float)NECK, 0);
    // ---- hat ----
    partBegin(-17, HTOP - 14, -18, 17, HTOP + 21, 18);
    buildHat();
    partEnd(&o->part[MP_HAT], 0, (float)NECK, 0);
    o->hatFloats = HAT == 9;
    // ---- torso (pivot at the hips) ----
    partBegin(-TW - 4, HIP - 9, -TD - 4, TW + 4, NECK + 7, OUT == 14 || OUT == 16 ? TD + 8 : TD + 4);
    buildTorso();
    partEnd(&o->part[MP_TORSO], 0, (float)HIP, 0);
    // ---- back piece ----
    partBegin(-TW - 3, 0, TD - 1, TW + 3, NECK + 2, TD + 20);
    o->back = buildBack();
    partEnd(&o->part[MP_BACK], 0, o->back == W3_BACK_TAIL ? (float)(HIP + 1) : (float)(NECK - 1), (float)TD);
    // ---- arms (pivot at the shoulders) + the pickaxe in the right hand ----
    for (int s = 0; s < 2; s++) {
        int x0 = s ? TW : -TW - 4;
        partBegin(x0 - 4, HIP - 3, -6, x0 + 8, NECK + 6, 6);
        buildArm(s);
        partEnd(&o->part[s ? MP_ARM_R : MP_ARM_L], s ? TW + 2.0f : -TW - 2.0f, NECK - 2.0f, 0);
    }
    HX = TW + 2; HYc = HIP + 1;
    voxMeshCell(16, PAL);                         // a material's tile repeats every 16 voxels: keep quads inside one
    o->part[MP_BIT].q0 = o->part[MP_BIT].q1 = m->n;
    o->part[MP_ROTOR].q0 = o->part[MP_ROTOR].q1 = m->n;
    o->drillStyle = -1; o->glowKey = 0;
    o->tool = pk;
    o->drill = pk >= W3_FIRST_DRILL && pk < W3_PICK_TIERS;
    o->handY = (float)HYc - (NECK - 2.0f);
    if (pk >= 0 && pk < W3_NUM_PICKS) memcpy(o->trailRgb, TRAIL[pk], 3);
    if (o->drill) {
        int st = pk - W3_FIRST_DRILL;
        partBegin(HX - 7, HYc - 6, -15, HX + 7, HYc + 17, 7);
        buildDrillBody(st);
        partEnd(&o->part[MP_PICK], TW + 2.0f, NECK - 2.0f, 0);
        partBegin(HX - 5, HYc + DAXIS - 5, -27, HX + 5, HYc + DAXIS + 5, -11);
        buildDrillBit(st);
        partEnd(&o->part[MP_BIT], TW + 2.0f, NECK - 2.0f, 0);
        partBegin(HX - 8, HYc + DAXIS - 8, -15, HX + 8, HYc + DAXIS + 8, -8);
        buildDrillRotor(st);
        partEnd(&o->part[MP_ROTOR], TW + 2.0f, NECK - 2.0f, 0);
        o->handY = (float)HYc - (NECK - 2.0f);
        o->bitAxisY = (float)(HYc + DAXIS) - (NECK - 2.0f);
        o->drillStyle = st;
        o->rotorZ = st == DS_CELESTIUM ? -13.0f : -10.5f;
        o->tip[0] = 0; o->tip[1] = o->bitAxisY; o->tip[2] = -26.0f;
        static const float EM[7][3] = {        // particle source, relative to the hand (x, y, z)
            { -2.5f, 15.0f, -6.0f },  { 0.0f, 15.0f, -3.0f }, { 0.0f, 13.0f, -1.5f }, { 0.0f, 7.0f, -3.0f },
            { 0.0f, 12.0f, -3.0f },   { 0.0f, 7.0f, -3.0f },  { -1.0f, 16.0f, 1.0f } };
        o->emit[0] = EM[st][0]; o->emit[1] = EM[st][1] + o->handY; o->emit[2] = EM[st][2];
        o->glowKey = KP(7);
        for (int i = 0; i < 3; i++) o->glowRgb[i] = DRILLDEF[st].c[7][i];
    } else if (pk >= 0) {
        partBegin(HX - 5, HYc - 11, -PICK_HAND - 1, HX + 5, HYc + 11, PICK_COLS - PICK_HAND + 1);
        buildPick(pk);
        partEnd(&o->part[MP_PICK], TW + 2.0f, NECK - 2.0f, 0);
        partBegin(HX - 6, HYc - 8, RING_Z - 1, HX + 6, HYc + 8, RING_Z + 2);
        buildPickRing(pk);                        // (its own part, so it can orbit the head)
        partEnd(&o->part[MP_ROTOR], TW + 2.0f, NECK - 2.0f, 0);
        float a[3], b[3];
        pickTips(pk, a, b);
        for (int i = 0; i < 3; i++) { o->headA[i] = a[i] - (i == 0 ? TW + 2.0f : i == 1 ? NECK - 2.0f : 0.0f); o->headB[i] = b[i] - (i == 0 ? TW + 2.0f : i == 1 ? NECK - 2.0f : 0.0f); }
        o->rotorZ = (float)RING_Z;
    } else { o->part[MP_PICK].q0 = o->part[MP_PICK].q1 = m->n; }
    voxMeshCell(0, NULL);
    // ---- legs (pivot at the hips) ----
    for (int s = 0; s < 2; s++) {
        partBegin(-LW - 3, 0, -6, LW + 3, HIP + 2, 5);
        buildLeg(s);
        partEnd(&o->part[s ? MP_LEG_R : MP_LEG_L], s ? LW / 2.0f : -LW / 2.0f, (float)HIP, 0);
    }
    return !full;
}

// ===================================================================
//  Shop icons: a crafted tool seen from its side, from the same voxels as
//  its 3D model (so every tool's icon matches the one in your hand)
// ===================================================================
bool wardrobe3dToolIcon(int tool, unsigned char out[W3_ICON_H][W3_ICON_W][4]) {
    static signed char cx[W3_ICON_H][W3_ICON_W];
    static unsigned char ck[W3_ICON_H][W3_ICON_W];
    static VoxCol pal[W3_PAL];
    memset(out, 0, sizeof(unsigned char) * W3_ICON_H * W3_ICON_W * 4);
    if (tool < 0 || tool >= W3_PICK_TIERS) return false;
    memset(cx, -128, sizeof cx); memset(ck, 0, sizeof ck);
    PAL = pal; memset(pal, 0, sizeof pal);
    const PickDef* pd = pickDefOf(tool);
    const unsigned char (*cc)[3] = pd ? pd->c : DRILLDEF[tool - W3_FIRST_DRILL].c;
    for (int i = 0; i < 12; i++) pc(KP(i), cc[i][0], cc[i][1], cc[i][2], 0);
    HX = 0; HYc = 0; PX0 = PY0 = PZ0 = 0;
    CAPX = cx; CAPK = ck;
    if (pd) { buildPick(tool); buildPickRing(tool); }
    else { int st = tool - W3_FIRST_DRILL; buildDrillBody(st); buildDrillRotor(st); buildDrillBit(st); }
    CAPX = NULL; CAPK = NULL;
    for (int y = 0; y < W3_ICON_H; y++) for (int x = 0; x < W3_ICON_W; x++) {
        if (cx[y][x] == -128) continue;
        const VoxCol* c = &pal[ck[y][x]];
        int sh = 100 - (cx[y][x] < 0 ? -cx[y][x] : 0) * 3;          // deeper voxels a touch darker
        if (sh < 70) sh = 70;
        out[y][x][0] = (unsigned char)(c->r * sh / 100); out[y][x][1] = (unsigned char)(c->g * sh / 100);
        out[y][x][2] = (unsigned char)(c->b * sh / 100); out[y][x][3] = 255;
    }
    return true;
}

// ===================================================================
//  A tool alone (the Shop's wall racks): same voxels as in your hand
// ===================================================================
bool wardrobe3dToolMesh(int tool, VoxMesh* m, VoxCol pal[W3_PAL]) {
    if (tool < 0 || tool >= W3_NUM_PICKS) return false;
    PAL = pal; memset(pal, 0, sizeof(VoxCol) * W3_PAL);
    const PickDef* pd = pickDefOf(tool);
    toolPalette(tool);
    MM = m; full = false;
    HX = 0; HYc = 0;
    voxMeshCell(16, PAL);
    W3Part part;
    if (pd) {
        partBegin(-6, -11, -PICK_HAND - 1, 6, 11, PICK_COLS - PICK_HAND + 1);
        buildPick(tool);
        buildPickRing(tool);
        partEnd(&part, 0, 0, 0);
    } else {
        int st = tool - W3_FIRST_DRILL;
        partBegin(-7, -6, -15, 7, 17, 7);
        buildDrillBody(st);
        partEnd(&part, 0, 0, 0);
        partBegin(-5, DAXIS - 5, -27, 5, DAXIS + 5, -11);
        buildDrillBit(st);
        partEnd(&part, 0, 0, 0);
        partBegin(-8, DAXIS - 8, -15, 8, DAXIS + 8, -8);
        buildDrillRotor(st);
        partEnd(&part, 0, 0, 0);
    }
    voxMeshCell(0, NULL);
    return !full;
}
