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
static bool halfRes;                              // building the far-away copy
static void partEnd(W3Part* p, float px, float py, float pz) {
    p->q0 = MM->n;
    if (halfRes) { int w, h, d; voxHalve(&w, &h, &d); }
    voxMesh(MM, (float)PX0 - px, (float)PY0 - py, (float)PZ0 - pz, halfRes ? 2.0f : 1.0f);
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
    K_H0 = K_O0 + 20,                       // hat: K_H0 + 0..15
    K_P0 = K_H0 + 16,                       // pick: K_P0 + 0..11
    K_END = K_P0 + 12
};
_Static_assert(K_END <= W3_PAL, "the figure's palette is full");
enum { O_TOP, O_TOP2, O_TOP3, O_BOT, O_BOT2, O_BOOT, O_BOOT2, O_A1, O_A2, O_A3, O_A4, O_A5, O_GLOW, O_GLOW2, O_SLV, O_SLV2, O_B1, O_B2, O_B3, O_B4 };
#define KO(i) (K_O0 + (i))
#define KH(i) (K_H0 + (i))
#define KP(i) (K_P0 + (i))

static VoxCol* PAL;
static void pc(int k, int r, int g, int b, int glow) { PAL[k].r = (unsigned char)r; PAL[k].g = (unsigned char)g; PAL[k].b = (unsigned char)b; PAL[k].glow = (unsigned char)glow; }
typedef struct { unsigned char r, g, b, m; } Dye;                  // a color and what it's made of (toolmat3d.h CM_*)
static void pd(int k, const Dye* d) { pc(k, d->r, d->g, d->b, toolmat3dCloth(d->m)); }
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
//  Hats
// ===================================================================
#include "hats3d.h"

// ===================================================================
//  Outfits
// ===================================================================
#include "outfits3d.h"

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
// Profiles: the 11 crafted pickaxes (models 0..10). The drills
// (models 11..17) are built in 3D below (DRILLDEF); pickDefOf() maps a model to its profile.
static const PickDef PICKDEF[W3_FIRST_DRILL] = {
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
    return pk < W3_FIRST_DRILL ? &PICKDEF[pk] : NULL;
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
            if (idx >= 2 && idx <= 4) {                   // head: bevel the outline
                const int N[4][2] = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } };
                for (int k = 0; k < 4; k++) {
                    char n = pickAt(d, r + N[k][0], c + N[k][1]);
                    if (n == '.' || n == 0 || n == 'H' || n == 'h') { w = 2; break; }
                }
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
// The trail / spark color of each tool
static const unsigned char TRAIL[W3_PICK_TIERS][3] = {
    { 230, 200, 150 }, { 255, 170, 90 }, { 255, 110, 70 }, { 150, 240, 255 }, { 255, 110, 220 }, { 170, 210, 255 },
    { 190, 110, 255 }, { 170, 245, 255 }, { 170, 230, 255 }, { 140, 255, 200 }, { 130, 180, 255 },
    { 255, 210, 140 }, { 150, 255, 90 }, { 255, 150, 215 }, { 200, 180, 255 }, { 255, 130, 230 }, { 255, 240, 170 }, { 255, 160, 60 } };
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
_Static_assert(W3_PICK_TIERS == TM_TOOLS, "toolmat3d.c needs a row of materials per tool model");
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
    const Dye* od = OUTDYE[OUT];
    for (int i = 0; i < 20; i++) pd(KO(i), &od[i]);
    if (!(od[O_SLV].r | od[O_SLV].g | od[O_SLV].b)) PAL[KO(O_SLV)] = PAL[KO(O_TOP)];       // sleeves like the top, unless the outfit says otherwise
    if (!(od[O_SLV2].r | od[O_SLV2].g | od[O_SLV2].b)) PAL[KO(O_SLV2)] = PAL[KO(O_TOP2)];
    for (int i = 0; i < 16; i++) pd(KH(i), &HATDYE[HAT][i]);
    if (pk >= 0) toolPalette(pk);
    voxMeshCell(halfRes ? 0 : 16, PAL);                         // a material's tile repeats every 16 voxels: keep quads inside one

    // ---- head (pivot at the neck) ----
    partBegin(-15, HY0 - 18, -13, 15, HY0 + 25, 17);
    buildHead();
    if (hatCoversTop()) {               // the hat hides the top of the head: clear it so hair can't poke through
        static const signed char CUT[W3_NUM_HATS] = { -4, 0, -3, -4, -4, -4, 0, -3, -3, 0, -3, -4, -4, -4, -4, -4, -4, 0 };
        for (int y = HTOP + CUT[HAT]; y < HY0 + 25; y++) for (int z = -13; z < 17; z++) for (int x = -15; x < 15; x++)
            if ((x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f) <= 11.6f * 11.6f) V(x, y, z, 0);
    }
    partEnd(&o->part[MP_HEAD], 0, (float)NECK, 0);
    // ---- hat, and its moving pieces ----
    partBegin(-24, HTOP - 26, -22, 24, HTOP + 22, 22);         // 48 is the most a side can have: from the beanie's tassels to the tallest hat, and the horns' tips
    buildHat();
    partEnd(&o->part[MP_HAT], 0, (float)NECK, 0);
    for (int i = 0; i < 2; i++) {
        float pv[3] = { 0, 0, 0 };
        partBegin(-22, HTOP - 24, -22, 22, HTOP + 24, 22);     // (the bucket hat's fish hangs low, the Frost Crown's snowflake floats high)
        if (!buildHatFx(i, &o->hatFx[i], pv)) o->hatFx[i].kind = W3_HFX_NONE;
        partEnd(&o->part[MP_HFX0 + i], pv[0], pv[1], pv[2]);
    }
    // ---- torso (pivot at the hips) ----
    partBegin(-TW - 6, HIP - 11, -TD - 8, TW + 6, NECK + 8, TD + 11);
    buildTorso(); clearHead();
    partEnd(&o->part[MP_TORSO], 0, (float)HIP, 0);
    // ---- back piece ----
    partBegin(-TW - 3, 0, TD - 1, TW + 3, NECK + 3, TD + 22);
    o->back = buildBack(); clearHead();
    partEnd(&o->part[MP_BACK], 0, o->back == W3_BACK_TAIL ? (float)(HIP + 1) : (float)(NECK - 1), (float)TD);
    // ---- arms (pivot at the shoulders) + the pickaxe in the right hand ----
    for (int s = 0; s < 2; s++) {
        int x0 = s ? TW : -TW - 4;
        partBegin(x0 - 4, HIP - 3, -6, x0 + 8, NECK + 6, 6);
        buildArm(s);
        partEnd(&o->part[s ? MP_ARM_R : MP_ARM_L], s ? TW + 2.0f : -TW - 2.0f, NECK - 2.0f, 0);
    }
    HX = TW + 2; HYc = HIP + 1;
    o->part[MP_BIT].q0 = o->part[MP_BIT].q1 = m->n;
    o->part[MP_ROTOR].q0 = o->part[MP_ROTOR].q1 = m->n;
    o->drillStyle = -1; o->glowKey = 0;
    o->tool = pk;
    o->drill = pk >= W3_FIRST_DRILL;
    o->handY = (float)HYc - (NECK - 2.0f);
    if (pk >= 0) memcpy(o->trailRgb, TRAIL[pk], 3);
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
    // ---- legs (pivot at the hips) ----
    for (int s = 0; s < 2; s++) {
        partBegin(-LW - 3, 0, -7, LW + 3, HIP + 2, 6);
        buildLeg(s);
        partEnd(&o->part[s ? MP_LEG_R : MP_LEG_L], s ? LW / 2.0f : -LW / 2.0f, (float)HIP, 0);
    }
    voxMeshCell(0, NULL);
    return !full;
}
bool wardrobe3dBuildFar(VoxMesh* m, W3Part far[NUM_MP], const int look[4]) {
    static W3Model w;
    const int bare[4] = { look[0], look[1], look[2], -1 };
    int n = m->n;
    halfRes = true;
    bool ok = wardrobe3dBuild(m, &w, bare);
    halfRes = false;
    memcpy(far, w.part, sizeof w.part);
    if (!ok) m->n = n;
    return ok;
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
    if (tool < 0 || tool >= W3_PICK_TIERS) return false;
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
