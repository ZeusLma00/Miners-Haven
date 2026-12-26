// The rebirth worlds' shopkeepers as voxel models at the Wardrobe's detail
// (1 voxel = 1/28 block). See shopkeep3d.h. Model space: feet at y = 0,
// x = the keeper's right, -z = the way they face (like wardrobe3d.c).
#include "shopkeep3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

// ===================================================================
//  Voxel helpers (one part = one scratch grid, written in model voxels)
// ===================================================================
#define SK_MAXQ 4200
#define SK_ALCHQ 2200                 // the Alchemist's
static int PX0, PY0, PZ0;

enum { KP_BODY, KP_ARM_L, KP_ARM_R, KP_HEAD, NUM_KP };
typedef struct { int q0, q1; float pv[3]; } KPart;
#define NPAL 64
// Two models are kept ready: the plaza shows Opal and the Alchemist in the same frame, and building
// one takes far longer than a frame has. 0 = the Shop's keeper or Opal, 1 = the Alchemist.
typedef struct { VoxMesh mesh; KPart part[NUM_KP]; VoxCol pal[NPAL]; int built; } Keeper;
static VoxQuad qbuf0[SK_MAXQ], qbuf1[SK_ALCHQ];
static Keeper keeper[2] = { { { qbuf0, 0, SK_MAXQ }, { { 0 } }, { { 0 } }, -1 }, { { qbuf1, 0, SK_ALCHQ }, { { 0 } }, { { 0 } }, -1 } };
static Keeper* K = &keeper[0];        // the one being built or drawn
#define MM    (K->mesh)
#define kpart (K->part)
#define PAL   (K->pal)

static void partBegin(int x0, int y0, int z0, int x1, int y1, int z1) { PX0 = x0; PY0 = y0; PZ0 = z0; voxBegin(x1 - x0, y1 - y0, z1 - z0); }
static void partEnd(int id, float px, float py, float pz) {
    kpart[id].q0 = MM.n;
    voxMesh(&MM, (float)PX0 - px, (float)PY0 - py, (float)PZ0 - pz, 1.0f);
    kpart[id].q1 = MM.n;
    kpart[id].pv[0] = px; kpart[id].pv[1] = py; kpart[id].pv[2] = pz;
}
static void V(int x, int y, int z, int c) { voxSet(x - PX0, y - PY0, z - PZ0, c); }
static int  Gt(int x, int y, int z) { return voxGet(x - PX0, y - PY0, z - PZ0); }
static void B(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) V(x, y, z, c);
}
static void Rc(int x0, int y0, int z0, int x1, int y1, int z1, int c) {     // recolor what's solid
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) if (Gt(x, y, z)) V(x, y, z, c);
}
static void Ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++)
        for (int z = (int)floorf(cz - rz); z <= (int)ceilf(cz + rz); z++)
            for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); x++) {
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                if (dx * dx + dy * dy + dz * dz <= 1.0f) V(x, y, z, c);
            }
}
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static void pc(int k, int r, int g, int b, int glow) { PAL[k].r = (unsigned char)r; PAL[k].g = (unsigned char)g; PAL[k].b = (unsigned char)b; PAL[k].glow = (unsigned char)glow; }

// ---- the common skeleton ----
#define NECK  30                     // = bottom of the head
#define HY0   NECK
#define HR(r) (HY0 + (r))            // head row 0 = chin .. 15 = top
#define SHY   29                     // shoulder pivot height
#define SHX   10                     // shoulder pivot x (arms are 4 wide: x 8..12)

// Palette keys shared by every keeper (each keeper fills in its own colors)
enum {
    K_NONE, K_SKIN, K_SKIN2, K_BLUSH, K_MOUTH, K_EYE, K_EYEHI, K_BROW, K_HAIR, K_HAIR2, K_HAIR3,
    K_A1, K_A2, K_A3, K_A4, K_A5, K_A6, K_A7, K_A8, K_A9, K_A10, K_A11, K_A12, K_A13, K_A14, K_A15, K_A16,
    K_G1, K_G2, K_G3, K_G4,           // glowing keys
    K_PANTS, K_BOOT, K_BOOT2,
};

// rounded 16-cube head: x -8..8, y HY0..HY0+16, z -8..8 (z = -8 is the face)
static void headShell(int col) {
    for (int y = HY0; y < HY0 + 16; y++) for (int z = -8; z < 8; z++) for (int x = -8; x < 8; x++) {
        int ex = x + 8 < 7 - x ? x + 8 : 7 - x, ey = y - HY0 < HY0 + 15 - y ? y - HY0 : HY0 + 15 - y, ez = z + 8 < 7 - z ? z + 8 : 7 - z;
        int zeros = (ex == 0) + (ey == 0) + (ez == 0);
        if (zeros >= 2) continue;
        if (ex <= 1 && ey <= 1 && ez <= 1) continue;
        V(x, y, z, col);
    }
}
static void face(int x, int r, int c) { V(x, HR(r), -8, c); }
static void faceRow(int x0, int x1, int r, int c) { for (int x = x0; x < x1; x++) face(x, r, c); }
static void eyes(int r0, bool small) {
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 2 : -4;
        for (int r = 0; r < (small ? 2 : 3); r++) faceRow(x0, x0 + 2, r0 + r, K_EYE);
        face(s ? x0 + 1 : x0, r0 + (small ? 1 : 2), K_EYEHI);
    }
}
static void ears(void) {
    B(-9, HR(5), -2, -8, HR(9), 1, K_SKIN); B(8, HR(5), -2, 9, HR(9), 1, K_SKIN);
    V(-9, HR(6), -1, K_SKIN2); V(8, HR(6), -1, K_SKIN2);
}
static void blush(int r) { faceRow(-7, -5, r, K_BLUSH); faceRow(5, 7, r, K_BLUSH); }
static void smile(int r) { faceRow(-1, 1, r, K_MOUTH); face(-2, r + 1, K_MOUTH); face(1, r + 1, K_MOUTH); }
static void nose(int r) { B(-1, HR(r), -9, 1, HR(r + 2), -8, K_SKIN2); }
// a hair cap: front fringe from row frontRow, the back from backRow, the sides from sideRow
static void hairCap(int frontRow, int backRow, int sideRow) {
    Rc(-8, HR(frontRow), -8, 8, HR(16), -6, K_HAIR);
    Rc(-8, HR(sideRow), -6, 8, HR(16), 8, K_HAIR);
    Rc(-8, HR(backRow), 2, 8, HR(16), 8, K_HAIR);
    for (int z = -7; z < 8; z++) for (int x = -7; x < 7; x++) if (!((x == -7 || x == 6) && (z == -7 || z == 7))) V(x, HR(16), z, K_HAIR);
    B(-7, HR(backRow + 1), 8, 7, HR(16), 9, K_HAIR);
    B(-9, HR(sideRow + 1), -5, -8, HR(15), 8, K_HAIR); B(8, HR(sideRow + 1), -5, 9, HR(15), 8, K_HAIR);
    for (int y = HR(backRow + 1); y < HR(16); y++) for (int x = -7; x < 7; x += 3) if (Gt(x, y, 8)) V(x, y, 8, K_HAIR2);
}
// two legs + boots (mostly behind the counter)
static void legs(int boot, int boot2) {
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -6;
        B(x0, 3, -3, x0 + 5, 12, 3, K_PANTS);
        B(x0, 0, -4, x0 + 5, 4, 3, boot);
        B(x0, 3, -4, x0 + 5, 4, 3, boot2);
    }
}
// an arm hanging from its shoulder pivot (x -2..2, y -15..0, z -2..2): sleeve to sleeveEnd, then the hand
static void armBase(int sleeve, int sleeveEnd, int hand) {
    B(-2, sleeveEnd, -2, 2, 0, 2, sleeve);
    B(-2, -15, -2, 2, sleeveEnd, 2, hand);
    B(-2, -1, -2, 2, 0, 2, sleeve);
}

// ===================================================================
//  1  Cinda, the smith of The Ember Forge (Crimson)
// ===================================================================
enum { C_BAND = K_A1, C_BAND2, C_GOG, C_GOGD, C_SHIRT, C_SHIRT2, C_APRON, C_APRON2, C_STITCH, C_BELT, C_BUCKLE, C_GLOVE, C_GLOVE2,
       C_IRON, C_WOOD, C_SOOT, C_STREAK = K_G1, C_LENS, C_BURN };
static void buildCinda(void) {
    pc(K_SKIN, 200, 146, 108, 0); pc(K_SKIN2, 172, 118, 86, 0); pc(K_BLUSH, 210, 122, 98, 0); pc(K_MOUTH, 130, 56, 46, 0);
    pc(K_EYE, 38, 26, 22, 0); pc(K_EYEHI, 250, 246, 240, 0); pc(K_BROW, 40, 28, 26, 0);
    pc(K_HAIR, 46, 34, 36, 0); pc(K_HAIR2, 30, 22, 24, 0); pc(K_HAIR3, 70, 54, 56, 0);
    pc(C_BAND, 184, 42, 32, 0); pc(C_BAND2, 132, 26, 20, 0); pc(C_GOG, 204, 156, 76, 0); pc(C_GOGD, 52, 40, 32, 0);
    pc(C_SHIRT, 78, 72, 76, 0); pc(C_SHIRT2, 58, 54, 58, 0); pc(C_APRON, 116, 66, 38, 0); pc(C_APRON2, 88, 48, 26, 0);
    pc(C_STITCH, 178, 128, 74, 0); pc(C_BELT, 54, 38, 28, 0); pc(C_BUCKLE, 210, 176, 92, 0); pc(C_GLOVE, 96, 60, 34, 0);
    pc(C_GLOVE2, 72, 44, 24, 0); pc(C_IRON, 112, 112, 124, 0); pc(C_WOOD, 140, 94, 54, 0); pc(C_SOOT, 88, 76, 76, 0);
    pc(C_STREAK, 255, 120, 40, 1); pc(C_LENS, 255, 160, 60, 1); pc(C_BURN, 255, 104, 30, 1);
    pc(K_PANTS, 62, 54, 52, 0); pc(K_BOOT, 42, 32, 28, 0); pc(K_BOOT2, 92, 60, 40, 0);

    // ---- body: legs, a broad torso, the leather apron, belt and a hammer on the hip ----
    partBegin(-12, 0, -8, 12, NECK + 2, 8);
    legs(K_BOOT, K_BOOT2);
    B(-8, 12, -4, 8, 30, 4, C_SHIRT);
    B(-9, 23, -4, 9, 30, 4, C_SHIRT);                                 // broad shoulders
    B(-3, 29, -3, 3, 31, 3, K_SKIN);                                  // neck
    B(-5, 28, -5, 5, 30, -3, C_SHIRT2);                               // open collar
    B(-1, 26, -5, 1, 30, -4, K_SKIN);
    // apron: the bib, the skirt down over the legs, straps over the shoulders
    B(-5, 18, -5, 5, 27, -4, C_APRON);
    B(-7, 6, -5, 7, 18, -4, C_APRON);
    B(-6, 6, -6, 6, 16, -5, C_APRON);
    for (int y = 6; y < 27; y++) { if (Gt(-7, y, -5)) V(-7, y, -5, C_APRON2); if (Gt(6, y, -5)) V(6, y, -5, C_APRON2); }
    for (int x = -5; x < 5; x += 2) V(x, 26, -5, C_STITCH);
    for (int x = -6; x < 6; x += 2) V(x, 7, -6, C_STITCH);
    B(-3, 20, -6, 3, 24, -5, C_APRON2);                               // the chest pocket
    V(-2, 23, -6, C_STITCH); V(0, 23, -6, C_STITCH); V(2, 23, -6, C_STITCH);
    V(-4, 12, -6, C_BURN); V(3, 9, -6, C_BURN); V(4, 14, -6, C_SOOT); V(-2, 10, -6, C_SOOT);   // burn marks + soot
    for (int s = 0; s < 2; s++) { int x0 = s ? 3 : -5; B(x0, 27, -5, x0 + 2, 31, 4, C_APRON2); }
    B(-7, 17, 3, 7, 19, 5, C_APRON2);                                 // ties round the back
    // belt with a big buckle, tongs and a hammer hanging at the hip
    B(-9, 16, -5, 9, 18, 5, C_BELT);
    B(-2, 15, -6, 2, 19, -5, C_BUCKLE); B(-1, 16, -6, 1, 18, -5, C_BELT);
    B(9, 9, -1, 11, 18, 1, C_WOOD);                                   // hammer handle...
    B(8, 7, -3, 12, 10, 3, C_IRON);                                   // ...and its head
    B(8, 7, -3, 12, 8, 3, C_GOGD);
    B(-10, 8, 0, -9, 17, 1, C_IRON); B(-11, 8, -1, -10, 12, 0, C_IRON);   // tongs on the other hip
    partEnd(KP_BODY, 0, 0, 0);

    // ---- arms: rolled sleeves, strong forearms, thick gauntlets ----
    for (int k = 0; k < 2; k++) {
        partBegin(-4, -16, -4, 4, 1, 4);
        armBase(C_SHIRT, -5, K_SKIN);
        B(-2, -5, -2, 2, -3, 2, C_SHIRT2);                            // the roll
        B(-3, -11, -3, 3, -9, 3, C_GLOVE2);                           // gauntlet cuff
        B(-2, -15, -2, 2, -9, 2, C_GLOVE);
        B(k ? -3 : 2, -14, -1, k ? -2 : 3, -11, 1, C_GLOVE);          // thumb
        if (k) { V(-1, -8, -3, C_SOOT); V(1, -7, -3, C_SOOT); }
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: dark hair under a red bandana, goggles pushed up, an ember streak ----
    partBegin(-12, HY0 - 2, -12, 12, HY0 + 22, 14);
    headShell(K_SKIN);
    hairCap(12, 2, 9);
    // low bun at the back of the neck
    Ell(0, (float)HR(5), 9.5f, 4.5f, 4.0f, 3.0f, K_HAIR);
    for (int y = HR(2); y < HR(9); y += 2) Rc(-5, y, 7, 5, y + 1, 13, K_HAIR2);
    // bandana over the top, knot + tails at the back
    Rc(-9, HR(12), -8, 9, HR(18), 10, C_BAND);
    for (int z = -7; z < 9; z += 3) for (int x = -7; x < 7; x += 3) if (Gt(x, HR(16), z)) V(x, HR(16), z, C_BAND2);
    Rc(-9, HR(12), -8, 9, HR(13), 10, C_BAND2);
    B(-2, HR(11), 9, 2, HR(14), 11, C_BAND);
    B(-3, HR(7), 10, -1, HR(11), 11, C_BAND); B(1, HR(8), 10, 3, HR(11), 11, C_BAND2);
    // fringe with the glowing ember streak
    faceRow(-7, 0, 11, K_HAIR); faceRow(-7, -3, 10, K_HAIR); faceRow(3, 7, 11, K_HAIR);
    B(-7, HR(8), -9, -4, HR(12), -8, K_HAIR);
    V(-6, HR(11), -9, C_STREAK); V(-6, HR(10), -9, C_STREAK); V(-5, HR(9), -9, C_STREAK); V(-6, HR(8), -9, C_STREAK);
    // goggles pushed up on the bandana: strap, brass rims, glowing lenses
    Rc(-9, HR(13), -8, 9, HR(15), 10, C_GOGD);
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -6;
        B(x0, HR(12), -10, x0 + 5, HR(16), -8, C_GOG);
        B(x0 + 1, HR(13), -10, x0 + 4, HR(15), -9, C_LENS);
    }
    B(-1, HR(13), -9, 1, HR(14), -8, C_GOG);
    // the face: strong brows, a determined smile, soot on the cheek
    eyes(5, false);
    faceRow(-5, -1, 8, K_BROW); faceRow(1, 5, 8, K_BROW); face(-5, 9, K_BROW); face(4, 9, K_BROW);
    nose(4);
    faceRow(-2, 2, 2, K_MOUTH); face(2, 3, K_MOUTH);
    blush(3);
    face(4, 4, C_SOOT); face(5, 4, C_SOOT); face(5, 3, C_SOOT); face(-6, 2, C_SOOT);
    ears();
    V(-9, HR(5), -1, C_GOG); V(8, HR(5), -1, C_GOG);                   // brass earrings
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  2  Sigrid, the fur trader of Frostbite Outfitters (Frost)
// ===================================================================
enum { S_PARKA = K_A1, S_PARKA2, S_PARKA3, S_FUR, S_FUR2, S_FUR3, S_SCARF, S_SCARF2, S_TOGGLE, S_MITT, S_MITT2, S_TIE,
       S_BADGE = K_G1 };
static void buildSigrid(void) {
    pc(K_SKIN, 248, 226, 212, 0); pc(K_SKIN2, 228, 198, 184, 0); pc(K_BLUSH, 244, 140, 146, 0); pc(K_MOUTH, 196, 88, 96, 0);
    pc(K_EYE, 40, 86, 150, 0); pc(K_EYEHI, 255, 255, 255, 0); pc(K_BROW, 214, 188, 140, 0);
    pc(K_HAIR, 248, 232, 176, 0); pc(K_HAIR2, 222, 198, 136, 0); pc(K_HAIR3, 255, 248, 214, 0);
    pc(S_PARKA, 56, 120, 164, 0); pc(S_PARKA2, 40, 92, 130, 0); pc(S_PARKA3, 86, 154, 196, 0);
    pc(S_FUR, 244, 244, 246, 0); pc(S_FUR2, 214, 218, 228, 0); pc(S_FUR3, 188, 194, 210, 0);
    pc(S_SCARF, 202, 50, 58, 0); pc(S_SCARF2, 246, 240, 232, 0); pc(S_TOGGLE, 150, 100, 60, 0);
    pc(S_MITT, 200, 54, 62, 0); pc(S_MITT2, 246, 240, 232, 0); pc(S_TIE, 90, 164, 226, 0); pc(S_BADGE, 190, 236, 255, 1);
    pc(K_PANTS, 72, 72, 92, 0); pc(K_BOOT, 124, 86, 56, 0); pc(K_BOOT2, 244, 244, 246, 0);

    // ---- body: a quilted parka with fur hem, toggles and a striped scarf ----
    partBegin(-12, 0, -9, 12, NECK + 3, 8);
    legs(K_BOOT, K_BOOT2);
    B(-9, 10, -5, 9, 30, 5, S_PARKA);
    B(-10, 10, -6, 10, 13, 6, S_FUR);                                  // fur hem
    for (int x = -10; x < 10; x += 2) V(x, 10, -6, S_FUR2);
    for (int y = 15; y < 30; y += 4) Rc(-10, y, -6, 10, y + 1, 6, S_PARKA2);   // quilting
    Rc(-9, 13, -5, 9, 30, -4, S_PARKA);
    for (int y = 16; y < 30; y += 4) Rc(-9, y, -5, 9, y + 1, -4, S_PARKA2);
    Rc(-9, 26, -5, -7, 30, 5, S_PARKA3); Rc(7, 26, -5, 9, 30, 5, S_PARKA3);   // shoulder shine
    B(-1, 13, -6, 1, 27, -5, S_PARKA2);                                // front seam with toggles
    for (int y = 14; y < 27; y += 4) B(-2, y, -7, 2, y + 1, -6, S_TOGGLE);
    // snowflake badge on the chest
    V(-6, 23, -6, S_BADGE); V(-5, 22, -6, S_BADGE); V(-4, 23, -6, S_BADGE); V(-5, 24, -6, S_BADGE); V(-5, 23, -6, S_BADGE);
    V(-6, 21, -6, S_BADGE); V(-4, 21, -6, S_BADGE); V(-6, 25, -6, S_BADGE); V(-4, 25, -6, S_BADGE);
    // scarf round the neck, one end hanging down the front
    B(-6, 27, -6, 6, 31, 5, S_SCARF);
    for (int x = -6; x < 6; x += 2) Rc(x, 27, -6, x + 1, 31, 5, S_SCARF2);
    B(3, 15, -8, 6, 28, -6, S_SCARF);
    for (int y = 15; y < 28; y += 3) Rc(3, y, -8, 6, y + 1, -6, S_SCARF2);
    V(3, 14, -7, S_SCARF2); V(5, 14, -7, S_SCARF2); V(4, 13, -7, S_SCARF);
    partEnd(KP_BODY, 0, 0, 0);

    // ---- arms: puffy sleeves, fur cuffs, red knit mittens ----
    for (int k = 0; k < 2; k++) {
        partBegin(-4, -16, -4, 4, 1, 4);
        B(-3, -9, -3, 3, 0, 3, S_PARKA);
        for (int y = -8; y < 0; y += 3) Rc(-3, y, -3, 3, y + 1, 3, S_PARKA2);
        B(-3, -11, -3, 3, -9, 3, S_FUR);
        B(-2, -15, -2, 2, -11, 2, S_MITT);
        Rc(-2, -12, -2, 2, -11, 2, S_MITT2);
        B(k ? -3 : 2, -14, -1, k ? -2 : 3, -12, 1, S_MITT);            // thumb
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: hood up with a big fur rim, blonde braids, rosy cheeks ----
    partBegin(-13, HY0 - 18, -13, 13, HY0 + 21, 13);
    headShell(K_SKIN);
    hairCap(11, 2, 7);
    // the hood: a shell round the head, open at the face
    for (int y = HR(-1); y < HR(19); y++) for (int z = -8; z < 11; z++) for (int x = -11; x < 11; x++) {
        float dx = (x + 0.5f) / 11.0f, dy = (y + 0.5f - HR(8)) / 11.0f, dz = (z + 0.5f - 1.0f) / 10.5f;
        float d = dx * dx + dy * dy + dz * dz;
        if (d > 1.0f || d < 0.62f) continue;
        if (z < -5 && y >= HR(1) && y < HR(13) && x >= -7 && x < 7) continue;   // the face opening
        if (!Gt(x, y, z)) V(x, y, z, S_PARKA);
    }
    for (int y = HR(0); y < HR(19); y += 3) for (int z = -8; z < 11; z++) for (int x = -11; x < 11; x++) if (Gt(x, y, z) == S_PARKA) V(x, y, z, S_PARKA2);
    // the fur rim round the face, tufty
    for (int y = HR(-1); y < HR(16); y++) for (int x = -10; x < 10; x++) {
        float dx = (x + 0.5f) / 9.5f, dy = (y + 0.5f - HR(7)) / 8.5f, d = dx * dx + dy * dy;
        if (d < 0.62f || d > 1.15f) continue;
        unsigned h = hsh((unsigned)(x * 31 + y * 17));
        V(x, y, -9, h % 5 == 0 ? S_FUR2 : S_FUR);
        V(x, y, -8, S_FUR);
        if (h % 3 == 0) V(x, y, -10, h % 2 ? S_FUR3 : S_FUR);
    }
    // the face
    faceRow(-6, 6, 11, K_HAIR); faceRow(-6, -2, 10, K_HAIR); faceRow(2, 6, 10, K_HAIR); faceRow(-1, 1, 10, K_HAIR3);
    eyes(5, false);
    faceRow(-5, -2, 8, K_BROW); faceRow(2, 5, 8, K_BROW);
    B(-1, HR(4), -9, 1, HR(5), -8, K_SKIN2);
    smile(2);
    faceRow(-6, -3, 3, K_BLUSH); faceRow(-6, -3, 4, K_BLUSH); faceRow(3, 6, 3, K_BLUSH); faceRow(3, 6, 4, K_BLUSH);
    face(-5, 4, K_SKIN2); face(4, 4, K_SKIN2);                          // freckles
    // two long braids out of the hood, down the front, with blue ties
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 4 : -7;
        for (int y = HY0 - 16; y < HR(3); y++) {
            int c = ((y / 2) & 1) ? K_HAIR : K_HAIR2;
            B(x0, y, -10, x0 + 3, y + 1, -7, c);
        }
        B(x0, HY0 - 15, -11, x0 + 3, HY0 - 13, -6, S_TIE);
        B(x0 + 1, HY0 - 18, -10, x0 + 2, HY0 - 15, -8, K_HAIR2);
    }
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  3  Granny Morel, the herbalist of Spore & Sprout (Fungal)
// ===================================================================
enum { M_HATC = K_A1, M_HATC2, M_HATC3, M_HATU, M_STEM, M_MOSS, M_MOSS2, M_SPEC, M_SHAWL, M_SHAWL2, M_DRESS, M_DRESS2,
       M_APRON, M_APRON2, M_HERB, M_BERRY,
       M_GLOW1 = K_G1, M_GLOW2, M_SPORE, M_BEAD };
static void buildMorel(void) {
    pc(K_SKIN, 226, 190, 160, 0); pc(K_SKIN2, 198, 158, 128, 0); pc(K_BLUSH, 224, 140, 128, 0); pc(K_MOUTH, 150, 80, 70, 0);
    pc(K_EYE, 40, 30, 30, 0); pc(K_EYEHI, 255, 255, 255, 0); pc(K_BROW, 244, 244, 244, 0);
    pc(K_HAIR, 238, 238, 242, 0); pc(K_HAIR2, 206, 206, 216, 0); pc(K_HAIR3, 255, 255, 255, 0);
    pc(M_HATC, 186, 104, 52, 0); pc(M_HATC2, 150, 80, 40, 0); pc(M_HATC3, 224, 152, 88, 0); pc(M_HATU, 236, 214, 170, 0);
    pc(M_STEM, 240, 232, 214, 0); pc(M_MOSS, 96, 150, 60, 0); pc(M_MOSS2, 70, 118, 44, 0); pc(M_SPEC, 214, 178, 80, 0);
    pc(M_SHAWL, 92, 130, 70, 0); pc(M_SHAWL2, 70, 102, 52, 0); pc(M_DRESS, 112, 62, 102, 0); pc(M_DRESS2, 86, 46, 78, 0);
    pc(M_APRON, 204, 188, 152, 0); pc(M_APRON2, 172, 152, 118, 0); pc(M_HERB, 110, 172, 80, 0); pc(M_BERRY, 206, 70, 90, 0);
    pc(M_GLOW1, 90, 240, 230, 1); pc(M_GLOW2, 220, 110, 255, 1); pc(M_SPORE, 140, 255, 170, 1); pc(M_BEAD, 255, 150, 80, 1);
    pc(K_PANTS, 86, 46, 78, 0); pc(K_BOOT, 70, 50, 40, 0); pc(K_BOOT2, 96, 70, 52, 0);

    // ---- body: plum dress to the floor, mossy shawl with tassels, a pocketed apron ----
    partBegin(-13, 0, -9, 13, NECK + 2, 8);
    B(-8, 0, -5, 8, 14, 5, M_DRESS);                                    // long skirt (no legs showing)
    B(-9, 0, -6, 9, 4, 6, M_DRESS2);
    B(-8, 14, -4, 8, 30, 4, M_DRESS);
    B(-3, 29, -3, 3, 31, 3, K_SKIN);
    // shawl over the shoulders: a wide wrap with a point at the front
    B(-10, 24, -5, 10, 30, 5, M_SHAWL);
    for (int y = 17; y < 24; y++) { int w = (y - 16); B(-w, y, -5, w, y + 1, -4, M_SHAWL); }
    for (int x = -10; x < 10; x += 2) { if (Gt(x, 24, -5)) V(x, 23, -5, M_SHAWL2); }
    for (int x = -9; x < 10; x += 3) { V(x, 23, 5, M_SHAWL2); V(x, 22, 5, M_SHAWL2); }   // tassels round the back
    for (int y = 24; y < 30; y += 2) Rc(-10, y, -5, 10, y + 1, 5, M_SHAWL2);
    // a bead necklace
    for (int x = -4; x < 4; x++) V(x, x < -2 || x > 1 ? 28 : 27, -6, (x & 1) ? M_BEAD : M_SPEC);
    // apron with two pockets full of herbs
    B(-6, 3, -6, 6, 16, -5, M_APRON);
    for (int x = -6; x < 6; x += 2) V(x, 3, -6, M_APRON2);
    B(-5, 6, -7, -1, 10, -6, M_APRON2); B(1, 6, -7, 5, 10, -6, M_APRON2);
    B(-4, 10, -7, -3, 13, -6, M_HERB); V(-2, 12, -7, M_HERB); V(-4, 13, -7, M_BERRY); V(-2, 13, -7, M_BERRY);
    B(2, 10, -7, 3, 12, -6, M_HERB); V(4, 11, -7, M_HERB); V(4, 12, -7, M_BERRY);
    B(-8, 15, -5, 8, 17, 5, M_APRON2);                                  // apron band
    // a pouch of glowing spores on the hip
    B(8, 9, -2, 11, 14, 2, M_DRESS2); V(9, 14, -1, M_SPORE); V(10, 13, 0, M_SPORE); V(9, 12, -3, M_SPORE);
    partEnd(KP_BODY, 0, 0, 0);

    for (int k = 0; k < 2; k++) {
        partBegin(-4, -16, -4, 4, 1, 4);
        armBase(M_DRESS, -11, K_SKIN);
        B(-3, -4, -3, 3, 0, 3, M_SHAWL);
        B(-3, -11, -3, 3, -10, 3, M_DRESS2);                              // a frilled cuff
        if (k) { B(-1, -17, -4, 0, -12, -2, M_HERB); V(-1, -17, -4, M_BERRY); V(0, -16, -4, M_GLOW1); }   // a sprig in her hand
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: white curls, round spectacles, a shelf-fungus hat with glowing mushrooms ----
    partBegin(-16, HY0 - 2, -16, 16, HY0 + 26, 16);
    headShell(K_SKIN);
    hairCap(12, 1, 5);
    for (int y = HR(2); y < HR(13); y += 2) for (int z = -5; z < 8; z += 2) {          // curls round the sides and back
        if (hsh((unsigned)(y * 7 + z * 13)) % 2) B(-10, y, z, -8, y + 2, z + 2, K_HAIR);
        if (hsh((unsigned)(y * 11 + z * 5 + 3)) % 2) B(8, y, z, 10, y + 2, z + 2, K_HAIR);
    }
    for (int y = HR(1); y < HR(13); y += 2) for (int x = -7; x < 7; x += 2) if (hsh((unsigned)(x * 3 + y * 19)) % 2) B(x, y, 8, x + 2, y + 2, 10, K_HAIR2);
    faceRow(-7, 7, 11, K_HAIR); faceRow(-7, -4, 10, K_HAIR); faceRow(4, 7, 10, K_HAIR);
    // the face: little eyes behind round spectacles, bushy white brows, a big nose, smile lines
    eyes(6, true);
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -6;
        for (int x = x0; x < x0 + 5; x++) { V(x, HR(5), -9, M_SPEC); V(x, HR(9), -9, M_SPEC); }
        for (int r = 5; r < 10; r++) { V(x0, HR(r), -9, M_SPEC); V(x0 + 4, HR(r), -9, M_SPEC); }
    }
    V(-1, HR(7), -9, M_SPEC); V(0, HR(7), -9, M_SPEC);
    faceRow(-6, -1, 10, K_BROW); faceRow(1, 6, 10, K_BROW);
    B(-2, HR(3), -10, 2, HR(6), -8, K_SKIN2); B(-1, HR(3), -11, 1, HR(5), -10, K_SKIN2);
    smile(1);
    face(-4, 2, K_SKIN2); face(3, 2, K_SKIN2); face(-5, 3, K_SKIN2); face(4, 3, K_SKIN2);   // smile lines
    blush(4);
    ears();
    // the hat: a wide shelf-fungus brim with growth rings, a low crown, moss and glowing caps
    for (int z = -15; z < 15; z++) for (int x = -15; x < 15; x++) {
        float rx = (x + 0.5f) / 14.5f, rz = (z + 0.5f + 0.5f) / 13.5f, d = rx * rx + rz * rz;
        if (d > 1.0f) continue;
        float rr = sqrtf(d) * 14.0f;
        V(x, HR(14), z, M_HATU);
        V(x, HR(15), z, ((int)rr % 3 == 0) ? M_HATC2 : (rr > 12.6f ? M_HATC3 : M_HATC));
    }
    Ell(0, (float)HR(16), 0.5f, 8.5f, 4.5f, 8.5f, M_HATC);
    Rc(-15, HR(16), -15, 15, HR(17), 15, M_HATC2);
    for (int z = -8; z < 9; z += 2) for (int x = -8; x < 9; x += 2) if (hsh((unsigned)(x * 5 + z * 29)) % 4 == 0 && Gt(x, HR(19), z)) B(x, HR(20), z, x + 2, HR(21), z + 2, M_MOSS);
    B(-12, HR(16), 3, -8, HR(17), 8, M_MOSS); B(9, HR(16), -6, 13, HR(17), -2, M_MOSS2); B(-4, HR(16), -14, 1, HR(17), -11, M_MOSS);
    static const int MU[4][3] = { { -10, -8, 0 }, { 11, 4, 1 }, { 6, -12, 0 }, { 0, 6, 1 } };
    for (int i = 0; i < 4; i++) {
        int x = MU[i][0], z = MU[i][1], base = i == 3 ? HR(20) : HR(16), c = MU[i][2] ? M_GLOW2 : M_GLOW1;
        B(x, base, z, x + 1, base + 2 + (i & 1), z + 1, M_STEM);
        B(x - 1, base + 2 + (i & 1), z - 1, x + 2, base + 3 + (i & 1), z + 2, c);
        V(x, base + 3 + (i & 1), z, c);
    }
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  4  Astra, the stargazer of the Starfall Emporium (Celestial)
// ===================================================================
enum { A_ROBE = K_A1, A_ROBE2, A_ROBE3, A_TRIM, A_MANTLE, A_LINING, A_SASH, A_CIRC,
       A_STAR = K_G1, A_CONST, A_GEM, A_MOON };
static void buildAstra(void) {
    pc(K_SKIN, 242, 220, 208, 0); pc(K_SKIN2, 222, 196, 184, 0); pc(K_BLUSH, 238, 162, 176, 0); pc(K_MOUTH, 178, 90, 112, 0);
    pc(K_EYE, 112, 70, 184, 0); pc(K_EYEHI, 255, 255, 255, 0); pc(K_BROW, 190, 192, 214, 0);
    pc(K_HAIR, 226, 228, 242, 0); pc(K_HAIR2, 186, 190, 214, 0); pc(K_HAIR3, 250, 250, 255, 0);
    pc(A_ROBE, 44, 40, 108, 0); pc(A_ROBE2, 30, 26, 80, 0); pc(A_ROBE3, 66, 60, 144, 0); pc(A_TRIM, 234, 194, 94, 0);
    pc(A_MANTLE, 26, 24, 64, 0); pc(A_LINING, 142, 92, 204, 0); pc(A_SASH, 152, 62, 162, 0); pc(A_CIRC, 230, 190, 90, 0);
    pc(A_STAR, 255, 244, 180, 1); pc(A_CONST, 150, 204, 255, 1); pc(A_GEM, 120, 224, 255, 1); pc(A_MOON, 255, 236, 150, 1);
    pc(K_PANTS, 30, 26, 80, 0); pc(K_BOOT, 40, 36, 72, 0); pc(K_BOOT2, 234, 194, 94, 0);

    // ---- body: a starry robe to the floor, gold trim, sash, astrolabe pendant, high mantle ----
    partBegin(-13, 0, -9, 13, NECK + 7, 9);
    for (int y = 0; y < 30; y++) {                                       // the robe flares toward the hem
        int w = y < 14 ? 9 + (14 - y) / 5 : 8, d = y < 14 ? 5 + (14 - y) / 6 : 4;
        B(-w, y, -d, w, y + 1, d, A_ROBE);
    }
    B(-3, 29, -3, 3, 31, 3, K_SKIN);
    for (int y = 0; y < 3; y++) Rc(-12, y, -8, 12, y + 1, 8, y == 2 ? A_TRIM : A_ROBE2);   // hem
    for (int y = 3; y < 28; y++) { V(-1, y, y < 14 ? -6 - (14 - y) / 6 : -5, A_TRIM); V(0, y, y < 14 ? -6 - (14 - y) / 6 : -5, A_TRIM); }
    for (int y = 3; y < 28; y++) for (int z = -8; z < 8; z++) for (int x = -12; x < 12; x++) {   // embroidered stars
        int c = Gt(x, y, z);
        if (c != A_ROBE) continue;
        unsigned h = hsh((unsigned)(x * 97 + y * 31 + z * 57));
        if (h % 29 == 0) V(x, y, z, A_STAR);
        else if (h % 11 == 0) V(x, y, z, A_ROBE3);
    }
    B(-9, 16, -6, 9, 18, 6, A_SASH);                                    // sash with a knot
    B(4, 11, -7, 6, 17, -6, A_SASH); V(4, 10, -7, A_TRIM); V(5, 10, -7, A_TRIM);
    // astrolabe pendant: a gold ring with a glowing gem, on a chain
    for (int y = 19; y < 25; y++) for (int x = -3; x < 3; x++) {
        bool ring = (y == 19 || y == 24 || x == -3 || x == 2) && !((y == 19 || y == 24) && (x == -3 || x == 2));
        if (ring) V(x, y, -6, A_TRIM);
    }
    B(-1, 21, -7, 1, 23, -6, A_GEM); V(-2, 22, -6, A_CONST); V(1, 21, -6, A_CONST);
    for (int y = 25; y < 29; y++) { V(-3 - (y - 25), y, -5, A_TRIM); V(2 + (y - 25), y, -5, A_TRIM); }
    // the mantle: a dark cape over the shoulders with a tall collar, constellations stitched in light
    B(-10, 25, -5, 10, 31, 6, A_MANTLE);
    B(-8, 31, 3, 8, 36, 6, A_MANTLE);                                    // the collar behind the head
    B(-7, 31, 3, 7, 35, 4, A_LINING);
    B(-10, 6, 5, 10, 25, 7, A_MANTLE);                                   // the cape down the back
    B(-9, 25, -6, -6, 30, -5, A_LINING); B(6, 25, -6, 9, 30, -5, A_LINING);
    static const int CS[9][2] = { { -7, 22 }, { -4, 18 }, { 1, 20 }, { 5, 15 }, { 7, 10 }, { -6, 11 }, { -2, 8 }, { 3, 27 }, { -6, 28 } };
    for (int i = 0; i < 9; i++) V(CS[i][0], CS[i][1], 7, A_CONST);
    for (int i = 0; i < 4; i++) {                                        // faint lines joining the first stars
        int x0 = CS[i][0], y0 = CS[i][1], x1 = CS[i + 1][0], y1 = CS[i + 1][1];
        for (int t = 1; t < 6; t++) { int x = x0 + (x1 - x0) * t / 6, y = y0 + (y1 - y0) * t / 6; if (Gt(x, y, 6) == A_MANTLE) V(x, y, 7, A_ROBE3); }
    }
    V(-9, 30, -6, A_TRIM); V(8, 30, -6, A_TRIM);
    partEnd(KP_BODY, 0, 0, 0);

    // ---- arms: bell sleeves with a lilac lining ----
    for (int k = 0; k < 2; k++) {
        partBegin(-5, -16, -5, 5, 1, 5);
        armBase(A_ROBE, -12, K_SKIN);
        B(-3, -4, -3, 3, 0, 3, A_MANTLE);
        B(-3, -12, -3, 3, -8, 3, A_ROBE);
        B(-4, -12, -4, 4, -10, 4, A_ROBE);
        B(-3, -12, -3, 3, -10, 3, A_LINING);
        B(-2, -12, -2, 2, -10, 2, K_SKIN);
        Rc(-4, -12, -4, 4, -11, 4, A_TRIM);
        Rc(-2, -12, -2, 2, -11, 2, K_SKIN);
        V(k ? 3 : -4, -9, -2, A_STAR);
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: silver hair in a high bun with a crescent-moon pin, a gold circlet with a star gem ----
    partBegin(-12, HY0 - 8, -12, 12, HY0 + 28, 14);
    headShell(K_SKIN);
    hairCap(12, -6, 5);
    B(-8, HR(-6), 5, 8, HR(6), 10, K_HAIR);                            // hair down the back
    for (int y = HR(-6); y < HR(16); y++) for (int x = -8; x < 8; x += 3) if (Gt(x, y, 9)) V(x, y, 9, K_HAIR2);
    B(-9, HR(0), -6, -7, HR(10), -3, K_HAIR); B(7, HR(0), -6, 9, HR(10), -3, K_HAIR);   // locks framing the face
    Rc(-9, HR(0), -6, -7, HR(2), -3, K_HAIR2); Rc(7, HR(0), -6, 9, HR(2), -3, K_HAIR2);
    faceRow(-7, -1, 11, K_HAIR); faceRow(1, 7, 11, K_HAIR); faceRow(-7, -4, 10, K_HAIR); faceRow(4, 7, 10, K_HAIR);
    // the bun, with strands
    Ell(0, (float)HR(19), 2.0f, 5.0f, 4.0f, 5.0f, K_HAIR);
    for (int y = HR(16); y < HR(24); y++) for (int x = -5; x < 5; x += 2) if (Gt(x, y, 7)) V(x, y, 7, K_HAIR2);
    Rc(-2, HR(22), -3, 2, HR(23), 2, K_HAIR3);
    // crescent moon pin on the bun's front
    static const char* const MOON[6] = { ".MM.", "M...", "M...", "M...", "M...", ".MM." };
    for (int r = 0; r < 6; r++) for (int c = 0; c < 4; c++) if (MOON[r][c] == 'M') V(-2 + c, HR(22) - r, -4, A_MOON);
    V(0, HR(19), -4, A_STAR);
    // circlet with a star gem on the brow
    for (int z = -8; z < 8; z++) { if (Gt(-8, HR(12), z)) V(-9, HR(12), z, A_CIRC); if (Gt(7, HR(12), z)) V(8, HR(12), z, A_CIRC); }
    for (int x = -8; x < 8; x++) V(x, HR(12), -9, A_CIRC);
    V(-1, HR(11), -10, A_GEM); V(0, HR(11), -10, A_GEM); V(-1, HR(12), -10, A_GEM); V(0, HR(12), -10, A_GEM);
    V(-1, HR(13), -10, A_GEM); V(0, HR(10), -10, A_GEM);
    // the face: violet eyes with a star sparkle, long lashes, a calm smile
    eyes(5, false);
    face(-4, 7, A_STAR); face(3, 7, A_STAR);
    face(-5, 8, K_EYE); face(4, 8, K_EYE); face(-5, 7, K_EYE); face(4, 7, K_EYE);       // lashes
    faceRow(-5, -2, 9, K_BROW); faceRow(2, 5, 9, K_BROW);
    B(-1, HR(4), -9, 1, HR(5), -8, K_SKIN2);
    smile(2);
    blush(3);
    face(-6, 5, A_CONST); face(5, 5, A_CONST);                           // star freckles
    ears();
    V(-9, HR(4), -1, A_MOON); V(8, HR(4), -1, A_MOON);
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  Opal, the gem cutter in the plaza: the same face in every world, a coat for each
// ===================================================================
enum { O_COAT = K_A1, O_COAT2, O_COAT3, O_TRIM, O_APRON, O_APRON2, O_STITCH, O_GLOVE, O_GLOVE2, O_SCARF, O_SCARF2, O_BRASS, O_STEEL, O_BAND, O_CAP,
       O_LENS = K_G1, O_GEM, O_GEM2, O_STREAK };
static void buildOpal(int w) {
    static const unsigned char COAT[5][3] = { { 54, 104, 132 }, { 98, 38, 42 }, { 92, 124, 176 }, { 74, 104, 62 }, { 60, 52, 126 } };
    static const unsigned char TRIM[5][3] = { { 226, 178, 84 }, { 214, 126, 62 }, { 240, 244, 250 }, { 214, 200, 124 }, { 238, 200, 104 } };
    static const unsigned char SCARF[5][3] = { { 206, 84, 76 }, { 52, 44, 50 }, { 206, 66, 78 }, { 196, 96, 170 }, { 150, 92, 206 } };
    static const unsigned char GEM[5][3] = { { 96, 214, 255 }, { 255, 132, 54 }, { 176, 232, 255 }, { 112, 255, 196 }, { 206, 150, 255 } };
#define OPC(k, C, m, g) pc(k, C[w][0] * (m) / 100, C[w][1] * (m) / 100, C[w][2] * (m) / 100, g)
    pc(K_SKIN, 196, 138, 104, 0); pc(K_SKIN2, 166, 110, 82, 0); pc(K_BLUSH, 214, 122, 108, 0); pc(K_MOUTH, 128, 58, 56, 0);
    pc(K_EYE, 40, 84, 92, 0); pc(K_EYEHI, 250, 250, 246, 0); pc(K_BROW, 62, 40, 66, 0);
    pc(K_HAIR, 78, 50, 88, 0); pc(K_HAIR2, 56, 34, 66, 0); pc(K_HAIR3, 108, 74, 120, 0);
    OPC(O_COAT, COAT, 100, 0); OPC(O_COAT2, COAT, 74, 0); OPC(O_COAT3, COAT, 122, 0); OPC(O_TRIM, TRIM, 100, 0);
    pc(O_APRON, 188, 156, 116, 0); pc(O_APRON2, 146, 114, 80, 0); pc(O_STITCH, 232, 208, 164, 0);
    pc(O_GLOVE, 128, 88, 58, 0); pc(O_GLOVE2, 94, 62, 42, 0); OPC(O_SCARF, SCARF, 100, 0); OPC(O_SCARF2, SCARF, 78, 0);
    pc(O_BRASS, 218, 172, 84, 0); pc(O_STEEL, 156, 160, 174, 0); OPC(O_BAND, SCARF, 90, 0); pc(O_CAP, 236, 228, 206, 0);
    OPC(O_LENS, GEM, 100, 1); OPC(O_GEM, GEM, 100, 1); OPC(O_GEM2, GEM, 72, 1); OPC(O_STREAK, GEM, 88, 0);
#undef OPC
    pc(K_PANTS, 66, 56, 70, 0); pc(K_BOOT, 60, 42, 36, 0); pc(K_BOOT2, 112, 78, 52, 0);

    // ---- body: a knee-long work coat, a canvas apron full of little tools, a scarf, a gem on a chain ----
    partBegin(-13, 0, -9, 13, NECK + 3, 8);
    legs(K_BOOT, K_BOOT2);
    B(-8, 8, -4, 8, 30, 4, O_COAT);
    B(-9, 8, -5, 9, 12, 5, O_COAT);                                    // the coat's skirt
    Rc(-9, 8, -5, 9, 9, 5, O_TRIM);
    B(-9, 25, -4, 9, 30, 4, O_COAT);                                   // shoulders
    Rc(-9, 28, -4, -6, 30, 4, O_COAT3); Rc(6, 28, -4, 9, 30, 4, O_COAT3);
    for (int y = 9; y < 28; y++) { Rc(-8, y, 3, 8, y + 1, 4, (y & 3) ? O_COAT : O_COAT2); }
    B(-3, 29, -3, 3, 31, 3, K_SKIN);
    B(-6, 17, -5, 6, 26, -4, O_APRON);                                 // apron: bib + skirt
    B(-7, 7, -6, 7, 18, -5, O_APRON);
    for (int x = -7; x < 7; x += 2) V(x, 7, -6, O_STITCH);
    for (int y = 7; y < 18; y++) { V(-7, y, -6, O_APRON2); V(6, y, -6, O_APRON2); }
    for (int y = 18; y < 26; y++) { V(-6, y, -5, O_APRON2); V(5, y, -5, O_APRON2); }
    for (int s = 0; s < 2; s++) { int x0 = s ? 4 : -6; B(x0, 25, -5, x0 + 2, 31, 4, O_APRON2); }
    B(-9, 16, -5, 9, 18, 5, O_GLOVE2); B(-2, 15, -7, 2, 19, -6, O_BRASS); B(-1, 16, -7, 1, 18, -6, O_GLOVE2);   // belt
    B(-6, 9, -7, -1, 13, -6, O_APRON2); B(1, 9, -7, 6, 13, -6, O_APRON2);                                       // two pockets
    B(-5, 13, -7, -4, 16, -6, O_STEEL); V(-3, 13, -7, O_BRASS); V(-3, 14, -7, O_STEEL);                         // files + tweezers
    V(2, 13, -7, O_GEM); V(3, 13, -7, O_GEM2); V(3, 14, -7, O_GEM); V(5, 13, -7, O_BRASS);                       // stones peeking out
    B(9, 9, -2, 12, 15, 2, O_GLOVE); B(9, 14, -2, 12, 15, 2, O_TRIM); V(10, 15, -1, O_GEM); V(11, 15, 0, O_GEM2); V(10, 15, 1, O_GEM);   // the gem pouch
    B(-6, 27, -6, 6, 31, 5, O_SCARF);                                  // scarf, its knot at the side
    for (int x = -6; x < 6; x += 3) Rc(x, 27, -6, x + 1, 31, 5, O_SCARF2);
    B(-7, 20, -7, -4, 29, -5, O_SCARF); Rc(-7, 20, -7, -4, 21, -5, O_SCARF2); Rc(-7, 23, -7, -4, 24, -5, O_SCARF2);
    V(-1, 26, -6, O_BRASS); V(0, 26, -6, O_BRASS);                     // the pendant
    B(-1, 23, -7, 1, 26, -5, O_GEM); V(-2, 24, -6, O_GEM2); V(1, 24, -6, O_GEM2); V(-1, 22, -6, O_GEM2); V(0, 22, -6, O_GEM2);
    if (w == 2) for (int x = -9; x < 9; x++) { V(x, 8, -6, (x & 1) ? O_TRIM : O_CAP); V(x, 9, -6, O_TRIM); }     // Frost: fur along the hem
    if (w == 4) for (int i = 0; i < 9; i++) V((int)(hsh(i * 7 + 3) % 15) - 7, 10 + (int)(hsh(i * 13 + 5) % 16), 4, O_GEM);   // Celestial: stars on the back
    partEnd(KP_BODY, 0, 0, 0);

    // ---- arms: sleeves rolled to the elbow, fingerless gloves; the left one holds a small chisel ----
    for (int k = 0; k < 2; k++) {
        partBegin(-4, -19, -6, 4, 1, 4);
        armBase(O_COAT, -7, K_SKIN);
        B(-3, -8, -3, 3, -6, 3, O_COAT3);
        Rc(-3, -8, -3, 3, -7, 3, O_TRIM);
        if (w == 2) B(-3, -8, -3, 3, -6, 3, O_TRIM);
        B(-2, -14, -2, 2, -10, 2, O_GLOVE); Rc(-2, -11, -2, 2, -10, 2, O_GLOVE2);
        B(k ? -3 : 2, -14, -1, k ? -2 : 3, -12, 1, K_SKIN);
        if (!k) { B(-1, -14, -5, 0, -13, -2, O_GLOVE2); B(-1, -14, -6, 0, -13, -5, O_STEEL); V(-1, -13, -4, O_BRASS); }
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: a short plum bob with a bright streak, a headband, a jeweler's loupe over one eye ----
    partBegin(-13, HY0 - 2, -13, 13, HY0 + 24, 13);
    headShell(K_SKIN);
    hairCap(12, 0, 3);
    B(-10, HR(2), -5, -8, HR(12), 8, K_HAIR); B(8, HR(2), -5, 10, HR(12), 8, K_HAIR);        // the bob's sides
    B(-9, HR(1), 7, 9, HR(12), 10, K_HAIR);
    Rc(-10, HR(2), -5, 10, HR(3), 10, K_HAIR2);
    for (int y = HR(3); y < HR(15); y++) for (int z = -4; z < 9; z += 3) { if (Gt(-10, y, z)) V(-10, y, z, K_HAIR2); if (Gt(9, y, z)) V(9, y, z, K_HAIR2); }
    for (int z = -6; z < 6; z += 3) for (int x = -6; x < 6; x += 4) if (Gt(x, HR(16), z)) V(x, HR(16), z, K_HAIR3);
    faceRow(-7, 5, 11, K_HAIR); faceRow(-7, 1, 10, K_HAIR); faceRow(-7, -3, 9, K_HAIR);                          // a fringe swept to one side
    B(-7, HR(9), -9, -2, HR(12), -8, K_HAIR); B(-2, HR(10), -9, 2, HR(12), -8, K_HAIR);
    B(-6, HR(9), -10, -4, HR(13), -9, O_STREAK); Rc(-6, HR(12), -9, -4, HR(17), 0, O_STREAK);
    Rc(-10, HR(12), -9, 10, HR(14), 10, O_BAND);                                             // headband, a gem at its side
    B(-9, HR(12), -9, 9, HR(14), -8, O_BAND); B(3, HR(12), -10, 6, HR(15), -9, O_BRASS); V(4, HR(13), -11, O_GEM); V(4, HR(12), -10, O_GEM2); V(4, HR(13), -10, O_GEM);
    eyes(5, false);
    faceRow(-5, -2, 8, K_BROW); faceRow(2, 5, 9, K_BROW);
    for (int x = 1; x < 6; x++) { V(x, HR(4), -9, O_BRASS); V(x, HR(8), -9, O_BRASS); }     // the loupe, on an arm from the headband
    for (int r = 4; r < 9; r++) { V(1, HR(r), -9, O_BRASS); V(5, HR(r), -9, O_BRASS); }
    B(2, HR(5), -10, 5, HR(8), -9, O_LENS); V(2, HR(7), -11, K_EYEHI);
    B(6, HR(6), -9, 9, HR(7), -8, O_BRASS); B(8, HR(6), -9, 9, HR(12), -8, O_BRASS);
    nose(4); smile(2); blush(3);
    ears(); V(-9, HR(4), -1, O_GEM);
    if (w == 1) { B(-5, HR(14), -10, -1, HR(17), -8, O_BRASS); B(-4, HR(15), -11, -2, HR(16), -9, O_LENS); }      // Crimson: a second lens pushed up
    if (w == 2) Ell(0, (float)HR(18), 1.0f, 4.0f, 3.0f, 4.0f, O_TRIM);                                            // Frost: a bobble
    if (w == 3) { B(-5, HR(17), 1, -3, HR(19), 3, O_CAP); B(-7, HR(19), -1, -1, HR(21), 5, O_SCARF); B(-6, HR(21), 0, -2, HR(22), 4, O_SCARF); V(-5, HR(21), 1, O_GEM); V(-3, HR(20), -1, O_GEM); }   // Fungal: a cap grows on it
    if (w == 4) { V(-4, HR(15), -9, O_BRASS); V(-4, HR(17), -8, O_GEM); V(-4, HR(16), -9, O_GEM); V(-5, HR(16), -9, O_BRASS); V(-3, HR(16), -9, O_BRASS); }   // Celestial: a star pin
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  Fizzwick, the Alchemist in the plaza: the same face in every world, a robe and a brew for each
// ===================================================================
enum { F_ROBE = K_A1, F_ROBE2, F_ROBE3, F_TRIM, F_APRON, F_APRON2, F_STAIN, F_BELT, F_BRASS, F_CORK, F_GLOVE, F_GLOVE2, F_BAND, F_PAGE, F_SPEC,
       F_BREW = K_G1, F_BREW2, F_FIZZ, F_VIAL };
static void vial(int x, int y, int z, int c) {        // a corked vial, 2 wide, 4 high
    B(x, y, z, x + 2, y + 3, z + 1, c); V(x, y + 2, z, K_EYEHI); B(x, y + 3, z, x + 2, y + 4, z + 1, F_CORK);
}
static void buildAlch(int w) {
    static const unsigned char ROBE[5][3] = { { 98, 62, 140 }, { 122, 38, 36 }, { 58, 96, 160 }, { 66, 92, 54 }, { 52, 44, 108 } };
    static const unsigned char TRIM[5][3] = { { 232, 190, 92 }, { 232, 142, 62 }, { 238, 244, 252 }, { 216, 196, 120 }, { 236, 206, 116 } };
    static const unsigned char BREW[5][3] = { { 128, 240, 110 }, { 255, 128, 44 }, { 124, 224, 255 }, { 206, 126, 255 }, { 255, 172, 238 } };   // (the cauldron's, bldg3d.c)
#define FC(k, C, m, g) pc(k, C[w][0] * (m) / 100 > 255 ? 255 : C[w][0] * (m) / 100, C[w][1] * (m) / 100 > 255 ? 255 : C[w][1] * (m) / 100, C[w][2] * (m) / 100 > 255 ? 255 : C[w][2] * (m) / 100, g)
    pc(K_SKIN, 236, 186, 150, 0); pc(K_SKIN2, 216, 150, 120, 0); pc(K_BLUSH, 236, 144, 124, 0); pc(K_MOUTH, 140, 58, 52, 0);
    pc(K_EYE, 52, 82, 48, 0); pc(K_EYEHI, 252, 252, 248, 0); pc(K_BROW, 176, 82, 34, 0);
    pc(K_HAIR, 210, 106, 44, 0); pc(K_HAIR2, 172, 78, 30, 0); pc(K_HAIR3, 236, 142, 72, 0);
    FC(F_ROBE, ROBE, 100, 0); FC(F_ROBE2, ROBE, 74, 0); FC(F_ROBE3, ROBE, 126, 0); FC(F_TRIM, TRIM, 100, 0);
    pc(F_APRON, 206, 188, 150, 0); pc(F_APRON2, 164, 144, 108, 0); FC(F_STAIN, BREW, 72, 0);
    pc(F_BELT, 88, 56, 36, 0); pc(F_BRASS, 222, 176, 86, 0); pc(F_CORK, 178, 130, 82, 0); pc(F_GLOVE, 112, 78, 54, 0); pc(F_GLOVE2, 82, 56, 40, 0);
    FC(F_BAND, TRIM, 84, 0); pc(F_PAGE, 240, 230, 204, 0); pc(F_SPEC, 206, 232, 240, 0);
    FC(F_BREW, BREW, 100, 1); FC(F_BREW2, BREW, 76, 1); FC(F_FIZZ, BREW, 130, 1); pc(F_VIAL, 255, 214, 96, 1);
#undef FC
    pc(K_PANTS, 70, 60, 74, 0); pc(K_BOOT, 74, 50, 38, 0); pc(K_BOOT2, 128, 90, 58, 0);

    // ---- body: a long robe, a stained apron, a strap of vials across the chest, a recipe book on the hip ----
    partBegin(-13, 0, -9, 13, NECK + 3, 8);
    legs(K_BOOT, K_BOOT2);
    B(-6, 0, -6, -1, 2, -4, K_BOOT); B(1, 0, -6, 6, 2, -4, K_BOOT);    // long toes
    B(-9, 3, -5, 9, 10, 6, F_ROBE);                                    // the skirt flares out in three steps
    B(-8, 10, -5, 8, 17, 5, F_ROBE);
    B(-8, 17, -4, 8, 30, 4, F_ROBE);
    B(-9, 25, -4, 9, 30, 4, F_ROBE);
    Rc(-9, 3, -5, 9, 5, 6, F_TRIM);
    for (int x = -8; x < 9; x += 4) { Rc(x, 5, -5, x + 1, 17, -4, F_ROBE2); Rc(x, 5, 4, x + 1, 17, 6, F_ROBE2); }      // folds
    for (int z = -3; z < 6; z += 4) { Rc(-9, 5, z, -8, 17, z + 1, F_ROBE2); Rc(8, 5, z, 9, 17, z + 1, F_ROBE2); }
    Rc(-9, 28, -4, -6, 30, 4, F_ROBE3); Rc(6, 28, -4, 9, 30, 4, F_ROBE3);
    B(-9, 29, -5, 9, 31, 5, F_ROBE3); Rc(-9, 29, -5, 9, 30, 5, F_TRIM);                                               // the collar
    B(-3, 29, -4, 3, 31, 3, K_SKIN);
    B(-6, 5, -6, 6, 27, -5, F_APRON);                                  // apron
    for (int y = 5; y < 27; y++) { V(-6, y, -6, F_APRON2); V(5, y, -6, F_APRON2); }
    for (int x = -5; x < 5; x += 2) V(x, 5, -6, F_APRON2);
    B(-4, 8, -6, -2, 10, -5, F_STAIN); V(-5, 9, -6, F_STAIN); V(2, 7, -6, F_STAIN); V(3, 7, -6, F_STAIN); V(3, 8, -6, F_STAIN); V(0, 12, -6, F_STAIN); V(-1, 6, -6, F_BELT); V(4, 11, -6, F_BELT);   // spills and burns
    B(-9, 16, -6, 9, 18, 6, F_BELT); B(-2, 15, -7, 2, 19, -6, F_BRASS); B(-1, 16, -7, 1, 18, -6, F_BELT);
    for (int i = 0; i < 15; i++) {                                     // the strap, from the left shoulder down to the right hip
        int x = -7 + i, y = 29 - i * 11 / 14;
        B(x, y - 2, -7, x + 1, y + 1, -6, F_BELT);
    }
    vial(-6, 24, -8, F_BREW); vial(-2, 21, -8, F_VIAL); vial(2, 18, -8, F_BREW2);
    B(9, 8, -3, 12, 16, 3, F_BAND); B(9, 9, -4, 11, 15, -3, F_PAGE); Rc(9, 8, -3, 12, 9, 3, F_BELT); Rc(9, 15, -3, 12, 16, 3, F_BELT); V(11, 12, -3, F_BRASS); B(12, 11, -1, 13, 13, 1, F_BREW);   // the recipe book
    B(-12, 9, -2, -9, 14, 2, F_CORK); B(-11, 14, -1, -10, 16, 1, F_TRIM);                                             // a pouch of powder
    if (w == 2) for (int x = -9; x < 9; x++) { V(x, 3, -6, F_TRIM); V(x, 4, -6, (x & 1) ? F_PAGE : F_TRIM); }         // Frost: a fur hem
    if (w == 4) for (int i = 0; i < 10; i++) V((int)(hsh(i * 7 + 9) % 15) - 7, 8 + (int)(hsh(i * 13 + 2) % 18), (hsh(i * 13 + 2) % 18) < 2 ? 5 : (hsh(i * 13 + 2) % 18) < 9 ? 4 : 3, F_VIAL);   // Celestial: stars on the back
    partEnd(KP_BODY, 0, 0, 0);

    // ---- arms: wide sleeves, singed gloves; the left hand holds a round flask that fizzes ----
    for (int k = 0; k < 2; k++) {
        partBegin(-5, -23, -10, 5, 1, 5);
        armBase(F_ROBE, -9, F_GLOVE);
        B(-3, -9, -3, 3, -4, 3, F_ROBE); Rc(-3, -9, -3, 3, -8, 3, F_TRIM); Rc(-3, -6, -3, 3, -5, 3, F_ROBE2);
        Rc(-2, -11, -2, 2, -9, 2, F_GLOVE2);
        B(k ? -3 : 2, -14, -1, k ? -2 : 3, -12, 1, F_GLOVE);
        if (!k) {
            Ell(0, -14.5f, -6.0f, 3.4f, 3.4f, 3.4f, F_BREW);           // the flask's belly, brew to the shoulder
            Rc(-4, -13, -10, 4, -11, -2, F_SPEC); Rc(-4, -18, -10, 4, -16, -2, F_BREW2);
            B(-1, -12, -7, 1, -8, -5, F_SPEC); B(-1, -8, -7, 1, -7, -5, F_CORK);
            V(-2, -14, -9, K_EYEHI); V(-2, -13, -9, K_EYEHI); V(1, -15, -9, F_FIZZ); V(0, -13, -9, F_FIZZ); V(2, -14, -8, F_FIZZ);
        }
        partEnd(k ? KP_ARM_R : KP_ARM_L, 0, 0, 0);
    }

    // ---- head: a ginger beard, round spectacles, a floppy pointed hat with a vial in its band ----
    partBegin(-14, HY0 - 9, -13, 14, HY0 + 32, 15);
    headShell(K_SKIN);
    hairCap(12, 0, 4);
    for (int s = 0; s < 2; s++) {                                      // tufts sticking out under the hat
        int x0 = s ? 8 : -11, d = s ? 1 : -1;
        B(x0, HR(6), -4, x0 + 3, HR(12), 7, K_HAIR);
        for (int z = -4; z < 7; z += 3) { V(s ? 11 : -12, HR(7) + (z & 1), z, K_HAIR3); V(s ? 11 : -12, HR(8) + (z & 1), z, K_HAIR); Rc(x0, HR(6), z, x0 + 3, HR(8), z + 1, K_HAIR2); }
        V((s ? 11 : -12) + d, HR(9), 0, K_HAIR3);
    }
    B(-9, HR(-4), 7, 9, HR(10), 10, K_HAIR);
    for (int x = -8; x < 9; x += 3) B(x, HR(-5), 8, x + 2, HR(6), 11, (x & 1) ? K_HAIR2 : K_HAIR);
    // the beard: cheek to cheek, down to a curl
    for (int y = -7; y < 5; y++) {
        int hw = y > 1 ? 8 : y > -1 ? 7 : y > -3 ? 6 : y > -5 ? 4 : y > -6 ? 3 : 2;
        for (int x = -hw; x < hw; x++) {
            if (y >= 2 && x > -5 && x < 5) continue;                   // (the mouth shows)
            B(x, HR(y), -10 - (y < 1 && x > -hw && x < hw - 1), x + 1, HR(y + 1), -7, (x + 20) % 5 == 0 ? K_HAIR3 : (x + 20) % 5 == 2 ? K_HAIR2 : K_HAIR);
        }
    }
    B(-1, HR(-8), -11, 1, HR(-7), -9, F_BRASS);                        // a brass ring holds its tip
    B(-5, HR(3), -10, -1, HR(5), -8, K_HAIR); B(1, HR(3), -10, 5, HR(5), -8, K_HAIR); V(-6, HR(5), -9, K_HAIR3); V(5, HR(5), -9, K_HAIR3); V(-6, HR(4), -9, K_HAIR); V(5, HR(4), -9, K_HAIR);   // the moustache curls up
    faceRow(-2, 2, 2, K_MOUTH); faceRow(-1, 1, 1, K_MOUTH); faceRow(-1, 1, 2, K_EYEHI);
    eyes(6, false);
    for (int s = 0; s < 2; s++) {                                      // round spectacles
        int x0 = s ? 1 : -6;
        for (int i = 1; i < 4; i++) { V(x0 + i, HR(5), -9, F_BRASS); V(x0 + i, HR(9), -9, F_BRASS); V(x0, HR(5 + i), -9, F_BRASS); V(x0 + 4, HR(5 + i), -9, F_BRASS); }
        V(x0 + 3, HR(8), -9, F_SPEC);
        B(s ? 8 : -9, HR(7), -9, s ? 9 : -8, HR(8), 0, F_BRASS);
    }
    B(-1, HR(7), -9, 1, HR(8), -8, F_BRASS);
    B(-1, HR(4), -11, 1, HR(7), -8, K_SKIN2);                          // a big nose
    faceRow(-7, -5, 5, K_BLUSH); faceRow(5, 7, 5, K_BLUSH);
    B(-6, HR(10), -10, -1, HR(11), -8, K_BROW); B(1, HR(10), -10, 6, HR(11), -8, K_BROW); V(-6, HR(11), -9, K_BROW); V(5, HR(11), -9, K_BROW);
    // the hat: a wide brim, a cone that leans back and flops to one side
    for (int z = -12; z < 13; z++) for (int x = -12; x < 12; x++) {
        float dx = x + 0.5f, dz = z - 0.0f, r = dx * dx + dz * dz;
        if (r <= 150) V(x, HR(12), z, r > 124 ? F_TRIM : F_ROBE2);
        if (r <= 124) V(x, HR(13), z, F_ROBE);
    }
    for (int y = 14; y < 27; y++) {
        float t = ((y - 13) / 2 * 2 - 1) / 13.0f, r = y < 17 ? 10.7f : 11.2f - 9.2f * t, cx = 2.6f * t * t, cz = 0.5f + 3.8f * t * t;
        for (int z = -10; z < 14; z++) for (int x = -10; x < 13; x++) {
            float dx = x + 0.5f - cx, dz = z + 0.5f - cz;
            if (dx * dx + dz * dz <= r * r) V(x, HR(y), z, y < 17 ? F_BAND : y == 19 || y == 24 ? F_ROBE2 : F_ROBE);
        }
    }
    B(3, HR(25), 4, 8, HR(28), 8, F_ROBE); B(7, HR(23), 5, 10, HR(27), 8, F_ROBE); B(9, HR(20), 5, 11, HR(24), 8, F_ROBE3); B(9, HR(18), 5, 12, HR(20), 8, F_BRASS); V(10, HR(17), 6, F_VIAL);   // the tip hangs over, a bell on it
    B(-2, HR(14), -10, 2, HR(17), -9, F_BRASS); B(-1, HR(15), -11, 1, HR(16), -10, F_BREW);                            // the buckle
    B(5, HR(14), -10, 8, HR(19), -7, F_BREW); B(5, HR(19), -9, 7, HR(21), -8, F_CORK); V(5, HR(17), -11, K_EYEHI);      // a flask tucked into the band
    if (w == 1) for (int i = 0; i < 6; i++) V((int)(hsh(i * 5 + 1) % 16) - 8, HR(13), -9 - (int)(hsh(i * 9) % 2), F_VIAL);   // Crimson: embers on the brim
    if (w == 2) for (int x = -11; x < 11; x += 2) if (Gt(x, HR(12), -4)) V(x, HR(14), -4, F_PAGE);                      // Frost: snow
    if (w == 3) { B(-9, HR(14), -4, -7, HR(17), -2, F_PAGE); B(-11, HR(17), -6, -5, HR(19), 0, F_BREW2); B(-10, HR(19), -5, -6, HR(20), -1, F_BREW); }   // Fungal: a mushroom on the brim
    if (w == 4) { V(-6, HR(19), -6, F_VIAL); V(-3, HR(22), -4, F_VIAL); V(2, HR(20), -6, F_VIAL); V(-7, HR(17), -4, F_VIAL); V(0, HR(18), -8, F_VIAL); }      // Celestial: stars
    partEnd(KP_HEAD, 0, NECK, 0);
}

// ===================================================================
//  Build / draw
// ===================================================================
static void build(int world) {
    K = &keeper[world >= SK_ALCH];
    if (world == K->built) return;
    MM.n = 0;
    memset(PAL, 0, sizeof PAL);
    switch (world) {
    case 1: buildCinda(); break;
    case 2: buildSigrid(); break;
    case 3: buildMorel(); break;
    case 4: buildAstra(); break;
    default: if (world >= SK_ALCH) buildAlch(world - SK_ALCH); else buildOpal(world - SK_OPAL); break;
    }
    K->built = world;
}
int shopkeep3dQuads(int world) { if (world < 1 || world > SK_ALCH + 4) return 0; build(world); return MM.n; }

void shopkeep3dDraw(int world, float x, float y, float z, float yaw, float headYaw, bool wave, bool talking,
                    int frame, const float light[3]) {
    if (world < 1 || world > SK_ALCH + 4) return;
    build(world);
    float breath = sinf(frame * 0.05f) * 0.3f;
    VoxXf b, p;
    voxXfIdent(&b);
    voxXfTrans(&b, x, y, z);
    voxXfRotY(&b, yaw);
    voxXfScale(&b, SK_PX);
    voxDraw(&MM, kpart[KP_BODY].q0, kpart[KP_BODY].q1, &b, PAL, light);
    for (int k = 0; k < 2; k++) {                                        // arms (k 1 = right, the waving one)
        p = b;
        voxXfTrans(&p, k ? SHX : -SHX, SHY + breath, 0);
        float pitch, roll = k ? 0.1f : -0.1f;
        if (k == 1 && wave) { pitch = 2.6f; roll = -0.5f + 0.3f * sinf(frame * 0.35f); }   // up beside the head, waving
        else if (talking) pitch = (k ? 0.5f : 0.25f) - 0.25f * sinf(frame * (k ? 0.11f : 0.08f) + k);
        else pitch = 0.05f * sinf(frame * 0.04f + k);
        voxXfRotZ(&p, roll);
        voxXfRotX(&p, pitch);
        int id = k ? KP_ARM_R : KP_ARM_L;
        voxDraw(&MM, kpart[id].q0, kpart[id].q1, &p, PAL, light);
    }
    p = b;
    voxXfTrans(&p, 0, NECK + breath, 0);
    voxXfRotY(&p, headYaw);
    if (talking) voxXfRotX(&p, 0.06f * sinf(frame * 0.25f));
    else voxXfRotZ(&p, 0.04f * sinf(frame * 0.021f + world));
    voxDraw(&MM, kpart[KP_HEAD].q0, kpart[KP_HEAD].q1, &p, PAL, light);
}

// ===================================================================
//  Names + dialogue portraits (8 x 8, like Barnaby's)
// ===================================================================
static const char* const NAMES[5] = { "Barnaby", "Cinda", "Sigrid", "Granny Morel", "Astra" };
const char* shopkeep3dName(int world) { if (world >= SK_ALCH) return "Fizzwick"; if (world >= SK_OPAL) return "Opal"; return NAMES[world < 0 || world > 4 ? 0 : world]; }

static const char* const FACES[7][8] = {
    { "", "", "", "", "", "", "", "" },
    { "BBBBBBBB", "GLLGGLLG", "HS....HH", ".WE..EW.", "...NN.o.", "........", "..mmmm..", "........" },   // Cinda
    { "FFFFFFFF", "FHHHHHHF", "FH....HF", "F.WE.EWF", "FRR..RRF", "F..mm..F", "FFFFFFFF", "Y......Y" },   // Sigrid
    { "CCCCCCCC", "CCCCCCCC", "HwwHHwwH", "gEgggEgg", "...NN...", ".R.mm.R.", "...mm...", "HH....HH" },   // Granny Morel
    { "..SSSS..", "HHHHHHHH", "HHHGGHHH", "H.WE.EWH", "H......H", "H.R..R.H", "H..mm..H", "H......H" },   // Astra
    { "HHHHHSHH", "BBGBBBBB", "H...SSHH", "HOO....H", "OLLO.EWH", "HOO...RH", "HR.mm..H", "H......H" },   // Opal
    { "tttttttt", "RRRRGRRR", "rrrrrrrr", "HBB..BBH", "HOEOOEOH", "HR.NN.RH", "HHHmmHHH", "hHHHHHHh" },   // Fizzwick (R, r, G: the hat, in this world's colors)
};
const char* const* shopkeep3dFace(int world) { return FACES[world >= SK_ALCH ? 6 : world >= SK_OPAL ? 5 : world < 1 || world > 4 ? 1 : world]; }
bool shopkeep3dFaceColor(int world, char c, unsigned char rgb[3]) {
    if (world >= SK_ALCH) {
        static const unsigned char HAT[5][3] = { { 98, 62, 140 }, { 122, 38, 36 }, { 58, 96, 160 }, { 66, 92, 54 }, { 52, 44, 108 } };
        const unsigned char* h = HAT[world - SK_ALCH > 4 ? 0 : world - SK_ALCH];
        if (c == 'R' || c == 'r' || c == 't') { int m = c == 'R' ? 100 : c == 'r' ? 74 : 122; for (int i = 0; i < 3; i++) rgb[i] = (unsigned char)(h[i] * m / 100); return true; }
        world = 6;
    } else if (world >= SK_OPAL) world = 5;
    static const struct { int w; char c; unsigned char r, g, b; } T[] = {
        { 1, 'B', 184, 42, 32 }, { 1, 'G', 204, 156, 76 }, { 1, 'L', 255, 160, 60 }, { 1, 'H', 46, 34, 36 }, { 1, 'S', 255, 120, 40 },
        { 1, 'W', 250, 246, 240 }, { 1, 'E', 38, 26, 22 }, { 1, 'N', 172, 118, 86 }, { 1, 'o', 88, 76, 76 }, { 1, 'm', 130, 56, 46 },
        { 2, 'F', 244, 244, 246 }, { 2, 'H', 248, 232, 176 }, { 2, 'W', 255, 255, 255 }, { 2, 'E', 40, 86, 150 }, { 2, 'R', 244, 140, 146 },
        { 2, 'm', 196, 88, 96 }, { 2, 'Y', 222, 198, 136 },
        { 3, 'C', 186, 104, 52 }, { 3, 'H', 238, 238, 242 }, { 3, 'w', 244, 244, 244 }, { 3, 'g', 214, 178, 80 }, { 3, 'E', 40, 30, 30 },
        { 3, 'N', 198, 158, 128 }, { 3, 'R', 224, 140, 128 }, { 3, 'm', 150, 80, 70 },
        { 4, 'S', 226, 228, 242 }, { 4, 'H', 226, 228, 242 }, { 4, 'G', 120, 224, 255 }, { 4, 'W', 255, 255, 255 }, { 4, 'E', 112, 70, 184 },
        { 4, 'R', 238, 162, 176 }, { 4, 'm', 178, 90, 112 },
        { 5, 'H', 78, 50, 88 }, { 5, 'S', 96, 200, 226 }, { 5, 'B', 186, 78, 74 }, { 5, 'G', 120, 226, 255 }, { 5, 'O', 218, 172, 84 }, { 5, 'L', 150, 232, 255 },
        { 5, 'W', 250, 250, 246 }, { 5, 'E', 40, 84, 92 }, { 5, 'R', 214, 122, 108 }, { 5, 'm', 128, 58, 56 },
        { 6, 'G', 232, 190, 92 }, { 6, 'H', 210, 106, 44 }, { 6, 'h', 172, 78, 30 }, { 6, 'B', 176, 82, 34 }, { 6, 'O', 222, 176, 86 }, { 6, 'E', 52, 82, 48 },
        { 6, 'N', 216, 150, 120 }, { 6, 'm', 140, 58, 52 },
    };
    for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++)
        if (T[i].w == world && T[i].c == c) { rgb[0] = T[i].r; rgb[1] = T[i].g; rgb[2] = T[i].b; return true; }
    if (c == '.') {                                                      // skin
        static const unsigned char SK[7][3] = { { 0, 0, 0 }, { 200, 146, 108 }, { 248, 226, 212 }, { 226, 190, 160 }, { 242, 220, 208 }, { 196, 138, 104 }, { 236, 186, 150 } };
        int w = world < 1 || world > 6 ? 1 : world;
        rgb[0] = SK[w][0]; rgb[1] = SK[w][1]; rgb[2] = SK[w][2];
        return true;
    }
    return false;
}
