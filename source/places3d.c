// Physical places in the 3D town: board writing, the Shop room with Barnaby,
// the Wardrobe dressing corner, the Pet Corner with Willow. See places3d.h.
#include "places3d.h"
#include "c3parts.h"
#include "boards3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include "actors3d.h"       // voxel pets in the pen
#include "pets3d.h"         // pet speeds / hover heights (a newly adopted pet walks out of the pen)
#include "shopkeep3d.h"      // the rebirth worlds' shopkeepers
#include "shops3d.h"         // the rebirth worlds' Shop rooms and shop fronts
#include "wardrobe3d.h"       // the tools on the Shop's wall rack: their real models
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define VS (1.0f / 14.0f)                  // one voxel of a figure = one pixel of the 2D art

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static unsigned hsh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static float hf(unsigned n) { return (float)(hsh(n) % 10000) / 10000.0f; }
static float angWrap(float a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }

// ===================================================================
//  Layout
// ===================================================================
// Wardrobe corner: where the Co-op Camp tent stood, facing the plaza (west)
#define WARD_X      12.9f
#define WARD_Z      25.5f
// Pet Corner: behind the Shop, at the end of the alley between the Marketplace and the Shop
#define ALLEY_Z     12.45f
#define WILLOW_X   (-19.3f)
#define PEN_X0     (-23.6f)
#define PEN_X1     (-20.4f)
#define PEN_Z0       9.2f
#define PEN_Z1      15.8f
#define PEN_PETS_DIST 16.0f   // pen pets are drawn within this of the pen's middle
// the pen's gate: the last stretch of the east fence (toward the lantern), hinged on the corner post
#define GATE_W      ((PEN_Z1 - PEN_Z0) / 6)
#define GATE_Z      (PEN_Z1 - GATE_W * 0.5f)
// the traveling merchant's wagon (by the Riverside path, facing the plaza)
#define WAG_X0  17.5f            // body (west side = the counter)
#define WAG_X1  19.3f
#define WAG_Z0  27.6f
#define WAG_Z1  32.4f
#define WAG_Y0  0.78f            // body bottom
#define WAG_Y1  1.95f            // body top (the roof starts here)
#define WAG_WIN_Z0 28.5f         // counter window
#define WAG_WIN_Z1 31.5f
#define MERCH_X 16.95f           // where the merchant stands (by the front corner)
#define MERCH_Z 32.95f
static float merchHeadYaw;
static int   merchWave;
// The Shop room: SHOP_Z0 .. SHOP_Z1, COUNTER_*, BARNABY_* are in shops3d.h (every world shares the layout)

typedef struct { float x0, z0, x1, z1; } Rect2;
static bool inR(const Rect2* r, float x, float z) { return x >= r->x0 && x <= r->x1 && z >= r->z0 && z <= r->z1; }

static const Rect2 TOWN_SOLID[] = {
    { WARD_X + 0.6f, WARD_Z - 0.9f, WARD_X + 1.7f, WARD_Z + 0.9f },     // wardrobe cabinet
    { WARD_X - 0.65f, WARD_Z + 1.2f, WARD_X - 0.05f, WARD_Z + 1.8f },   // coat stand
    { WARD_X - 0.3f, WARD_Z - 2.0f, WARD_X + 0.15f, WARD_Z - 1.0f },    // mirror
    { -20.0f, ALLEY_Z - 0.85f, -17.9f, ALLEY_Z + 0.85f },               // Willow, her crate and the table
    { PEN_X0 - 0.2f, PEN_Z0 - 0.2f, PEN_X1 + 0.2f, PEN_Z1 + 0.2f },     // the pen
    { -19.95f, ALLEY_Z - 1.5f, -19.65f, ALLEY_Z - 1.2f },               // sign posts
    { -19.95f, ALLEY_Z + 1.2f, -19.65f, ALLEY_Z + 1.5f },
    { -18.35f, ALLEY_Z + 1.65f, -18.05f, ALLEY_Z + 1.95f },             // lantern post
    { -9.75f, 10.45f, -9.45f, 10.75f },                                 // "PETS" signpost on the plaza
};
static int townWorld;                      // the world the town is in: picks the Shop's keeper (shopkeep3d.c)
static const Rect2 KEEP_CLEAR[] = {
    { -24.0f, 8.4f, -16.3f, 16.6f }, { -16.6f, 10.8f, -9.0f, 14.1f }, { 10.8f, 23.0f, 15.2f, 28.2f },
};

bool places3dKeepClear(float x, float z) {
    for (unsigned i = 0; i < sizeof KEEP_CLEAR / sizeof KEEP_CLEAR[0]; i++) if (inR(&KEEP_CLEAR[i], x, z)) return true;
    return false;
}
bool places3dTownSolid(const C3State* s, float x, float z) {
    if (z > 40.0f || x > 16.0f || x < -24.0f) return false;
    if (s && shops3dOutsideSolid(s->cave, x, z)) return true;     // the props around a rebirth world's Shop
    for (unsigned i = 0; i < sizeof TOWN_SOLID / sizeof TOWN_SOLID[0]; i++) if (inR(&TOWN_SOLID[i], x, z)) return true;
    return false;
}

// ---- spots ----
#define RACK_Z0   296.4f                   // the tool rack on the Shop's east wall: first tool's z...
#define RACK_ZLEN 3.2f                     // ...spread over this much
#define RACK_ZMID (RACK_Z0 + RACK_ZLEN * 0.5f)
static void spotXZ(int spot, float* x, float* z) {
    switch (spot) {
    case SPOT_WARDROBE: *x = WARD_X - 2.3f; *z = WARD_Z; return;
    case SPOT_PETS:     *x = -17.25f;       *z = ALLEY_Z; return;
    case SPOT_SHOPKEEP: *x = 0.0f;          *z = 297.4f; return;
    case SPOT_SHOPDOOR: *x = 0.0f;          *z = 301.3f; return;
    case SPOT_TOOLWALL: *x = SHOP_HX - 1.0f; *z = RACK_ZMID; return;
    default:            *x = 9999; *z = 9999; return;
    }
}
int places3dTownSpot(const C3State* s, int best, float bestD2) {
    (void)s;
    for (int sp = SPOT_WARDROBE; sp <= SPOT_PETS; sp++) {
        float x, z;
        spotXZ(sp, &x, &z);
        float d = (x - c3p.x) * (x - c3p.x) + (z - c3p.z) * (z - c3p.z);
        if (d < bestD2 && d < 6.25f) { bestD2 = d; best = sp; }
    }
    float vx, vz; places3dVisitorXZ(&vx, &vz);   // V1.7 Hermes idea 5: she wanders, so track her live spot
    float dv = (vx - c3p.x) * (vx - c3p.x) + (vz - c3p.z) * (vz - c3p.z);
    if (dv < bestD2 && dv < 6.25f) { bestD2 = dv; best = SPOT_VISITOR; }
    return best;
}
int places3dRoomSpot(const C3State* s) {
    if (s->room != ROOM_SHOP) return SPOT_NONE;
    float x, z;
    spotXZ(SPOT_SHOPDOOR, &x, &z);
    float dd = (x - c3p.x) * (x - c3p.x) + (z - c3p.z) * (z - c3p.z);
    if (dd < 1.4f) return SPOT_SHOPDOOR;
    spotXZ(SPOT_SHOPKEEP, &x, &z);
    float dk = (x - c3p.x) * (x - c3p.x) + (z - c3p.z) * (z - c3p.z);
    // the tool rack on the east wall: walk up to it (closer to the wall than to the keeper)
    float dw = SHOP_HX - c3p.x;
    if (dw < 1.7f && c3p.z > RACK_Z0 - 0.5f && c3p.z < RACK_Z0 + RACK_ZLEN + 0.5f && dw * dw < dk) return SPOT_TOOLWALL;
    if (dk < 4.5f && fabsf(c3p.x) < COUNTER_HX + 0.6f) return SPOT_SHOPKEEP;
    return SPOT_NONE;
}
void places3dSpotLabel(int spot, float out[3]) {
    switch (spot) {
    case SPOT_WARDROBE: out[0] = WARD_X + 1.1f; out[1] = 3.75f; out[2] = WARD_Z; return;
    case SPOT_PETS:     out[0] = WILLOW_X;      out[1] = 3.0f;  out[2] = ALLEY_Z; return;
    case SPOT_SHOPKEEP: out[0] = 0.0f;          out[1] = 2.45f; out[2] = BARNABY_Z; return;
    case SPOT_SHOPDOOR: out[0] = 0.0f;          out[1] = 2.7f;  out[2] = SHOP_Z1 - 0.1f; return;
    case SPOT_TOOLWALL: out[0] = SHOP_HX - 0.5f; out[1] = 2.75f; out[2] = RACK_ZMID; return;
    case SPOT_VISITOR: { float vx, vz; places3dVisitorXZ(&vx, &vz); out[0] = vx; out[1] = 2.6f; out[2] = vz; return; }   // V1.7 Hermes idea 5
    default: out[0] = out[1] = out[2] = 0; return;
    }
}
const char* places3dSpotName(int spot) {
    switch (spot) {
    case SPOT_WARDROBE: return "WARDROBE";
    case SPOT_PETS:     return "PET CORNER";
    case SPOT_SHOPKEEP: {
        static char up[24];
        const char* n = shopkeep3dName(townWorld);
        int k = 0;
        for (; n[k] && k < (int)sizeof up - 1; k++) up[k] = (char)(n[k] >= 'a' && n[k] <= 'z' ? n[k] - 32 : n[k]);
        up[k] = 0;
        return up;
    }
    case SPOT_SHOPDOOR: return "EXIT";
    case SPOT_TOOLWALL: return "TOOL WALL";
    case SPOT_VISITOR:  return places3dNpcName(NPC_VISITOR);   // V1.7 Hermes idea 5: her persona name per world
    default:            return "";
    }
}

// ===================================================================
//  Geometry helpers
// ===================================================================
static void miscUVc(float uv[4][2]) {                // the plain white tile of the misc atlas
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    for (int i = 0; i < 4; i++) { uv[i][0] = cu; uv[i][1] = cv; }
}
static void cquad(const float p[4][3], int r, int g, int b, float shade, float glow) {
    float uv[4][2], t[3] = { r / 255.0f, g / 255.0f, b / 255.0f };
    miscUVc(uv);
    c3pQuadTint(TEX_MISC, p, uv, shade, t, glow > 0 ? glow : 0);
}
// A flat colored rectangle: o corner, U and V edges
static void crect(const float o[3], const float U[3], const float V[3], int r, int g, int b, float shade) {
    float p[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    cquad(p, r, g, b, shade, 0);
}
static void crectGlow(const float o[3], const float U[3], const float V[3], float r, float g, float b) {
    float p[4][3], uv[4][2], t[3] = { r, g, b };
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    miscUVc(uv);
    c3pQuadTint(TEX_MISC, p, uv, 1.0f, t, 1.0f);
}
// Plain colored box (no bottom face: never seen)
static void cbox(float x0, float y0, float z0, float x1, float y1, float z1, int r, int g, int b) {
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float o[5][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 } };
    float U[5][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 } };
    float V[5][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz } };
    static const float SH[5] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f };
    for (int i = 0; i < 5; i++) crect(o[i], U[i], V[i], r, g, b, SH[i]);
}
// Textured box without the bottom face
static void tbox(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvs) {
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float o[5][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 } };
    float U[5][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 } };
    float V[5][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz } };
    float W[5] = { sx, sx, sz, sz, sx }, Hh[5] = { sy, sy, sy, sy, sz };
    static const float SH[5] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f };
    for (int i = 0; i < 5; i++) c3pFace(tex, o[i], U[i], V[i], 0, Hh[i] * uvs, W[i] * uvs, 0, SH[i], 0);
}
static void tboxTint(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvs, const float tint[3]) {
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float o[5][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 } };
    float U[5][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 } };
    float V[5][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz } };
    float W[5] = { sx, sx, sz, sz, sx }, Hh[5] = { sy, sy, sy, sy, sz };
    static const float SH[5] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f };
    for (int i = 0; i < 5; i++) c3pFaceTint(tex, o[i], U[i], V[i], 0, Hh[i] * uvs, W[i] * uvs, 0, SH[i], tint);
}
// A board-texture area on a quad (o top-left, U right, V down). minLight keeps it readable at night.
static void boardFace(int area, const float o[3], const float U[3], const float V[3], float minLight, bool flipU) {
    float u0, v0, u1, v1;
    boardsUV(area, &u0, &v0, &u1, &v1);
    if (flipU) { float t = u0; u0 = u1; u1 = t; }
    float p[4][3], c[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    for (int k = 0; k < 4; k++) {
        c3pLight(p[k][0], p[k][1], p[k][2], 1.0f, c[k]);
        for (int j = 0; j < 3; j++) if (c[k][j] < minLight) c[k][j] = minLight;
    }
    meshQuadC(TEX_BOARD, p, uv, c);
}
static void lanternGlow(float x, float y, float z, float size, bool lit) {
    float lc[3] = { lit ? 1.35f : 1.0f, lit ? 1.2f : 0.95f, lit ? 0.9f : 0.85f };
    c3pSprite(MT_LANTERN, x, y, z, size, lc);
    if (lit) { float gc[3] = { 0.55f, 0.42f, 0.2f }; c3pSprite(MT_GLOW, x, y, z, size * 2.6f, gc); }
}

// ===================================================================
//  NPCs: voxel figures in the same style as the 3D miner (vox3d.c)
// ===================================================================
enum { PC_NONE, PC_SKIN, PC_GREYHAIR, PC_SHIRT, PC_APRON, PC_POCKET, PC_PANTS, PC_BOOTS, PC_CAP, PC_EYE, PC_STACHE,
       PC_BOWTIE, PC_NOSE, PC_WHITE, PC_AUBURN, PC_OVERALL, PC_BLUESHIRT, PC_STRAW, PC_BAND, PC_BLUSH, PC_MOUTH,
       PC_FLOWER, PC_STRAP, PC_SOLE, PC_CAPDARK,
       PC_COAT, PC_HAT, PC_BEARD, PC_POT1, PC_GOLD, PC_COATDARK, PC_TAN, PC_POT2, PC_POT3, PC_HATBAND, PC_FEATHER,
       PC_SATCHEL, PC_VIS1, PC_VIS2, PC_VIS3, PC_VIS4, PC_VIS5, PC_VISHAT, PC_PROPMET, NUM_PC };   // + the traveler (V1.7 idea 5: one persona per world)
static const VoxCol PAL[NUM_PC] = {
    { 0, 0, 0, 0 }, { 238, 190, 150, 0 }, { 196, 196, 204, 0 }, { 228, 216, 188, 0 }, { 128, 84, 48, 0 },
    { 96, 62, 36, 0 }, { 74, 56, 46, 0 }, { 54, 40, 30, 0 }, { 62, 96, 74, 0 }, { 38, 30, 34, 0 },
    { 214, 214, 220, 0 }, { 196, 48, 48, 0 }, { 214, 160, 124, 0 }, { 250, 250, 245, 0 }, { 176, 92, 48, 0 },
    { 82, 140, 84, 0 }, { 150, 192, 232, 0 }, { 232, 202, 120, 0 }, { 200, 62, 62, 0 }, { 238, 150, 132, 0 },
    { 168, 64, 64, 0 }, { 250, 140, 190, 0 }, { 62, 112, 66, 0 }, { 36, 28, 22, 0 }, { 44, 74, 56, 0 },
    { 38, 124, 118, 0 }, { 128, 34, 44, 0 }, { 92, 54, 34, 0 }, { 120, 230, 255, 1 }, { 230, 190, 90, 0 }, { 24, 86, 84, 0 },
    { 214, 160, 118, 0 }, { 255, 110, 200, 1 }, { 130, 255, 140, 1 }, { 236, 196, 90, 0 }, { 70, 170, 210, 0 },
    { 140, 92, 52, 0 },
    { 150, 110, 60, 0 }, { 190, 80, 50, 0 }, { 90, 140, 190, 0 }, { 70, 150, 100, 0 }, { 120, 90, 180, 0 },
    { 60, 52, 60, 0 }, { 140, 140, 150, 0 },   // the traveler: per-world coat colors, hat band, tool metal
};
static const char* const FACE_B[8] = {           // Barnaby: grey hair, kind eyes, big grey moustache
    "HHHHHHHH", "HH....HH", "H......H", ".WE..EW.", "...NN...", ".MMMMMM.", "MM.MM.MM", "........" };
static const char* const FACE_W[8] = {           // Willow: auburn fringe, freckles, smile
    "AAAAAAAA", "AAAAAAAA", "A......A", ".WE..EW.", ".F....F.", "...mm...", "........", "........"};
static const char* const VIS_HELLO[3] = {        // the traveler's wave-aways (she has no first meeting here)
    "Hey there again!", "Back so soon?", "All business today?"};
static const char* const FACE_V[8] = {           // the traveler: cap, dot eyes — her hat is baked into the model
    "........", "........", "..E..E..", "........", "...mm...", "........", "........", "........"};
static int palOf(char c) {
    switch (c) {
    case 'H': return PC_GREYHAIR; case 'W': return PC_WHITE; case 'E': return PC_EYE; case 'N': return PC_NOSE;
    case 'M': return PC_STACHE;   case 'A': return PC_AUBURN; case 'F': return PC_BLUSH; case 'm': return PC_MOUTH;
    case 'R': return PC_BOWTIE;   case 'P': return PC_POCKET; case 'O': return PC_OVERALL; case 'S': return PC_STRAP;
    case 'a': return PC_APRON;    case 'r': return PC_BAND;
    default:  return PC_NONE;
    }
}
// Paint pattern rows (top row first) onto the +z face layer z of the scratch grid
static void paintFront(const char* const* rows, int nRows, int x0, int yTop, int z) {
    for (int r = 0; r < nRows; r++)
        for (int c = 0; rows[r][c]; c++) {
            int p = palOf(rows[r][c]);
            if (p) voxSet(x0 + c, yTop - r, z, p);
        }
}

static VoxQuad quadBuf[1800];
static VoxMesh M = { quadBuf, 0, 1800 };

// ===================================================================
//  The traveler (V1.7 idea 5): one wandering NPC, a distinct persona per
//  world. Same PenPet-style waypoint wanderer as Willow's pen pets: idle
//  pauses between short walks so she reads as a person, not a patrol.
// ===================================================================
static const int VIS_SHIRT[5] = { PC_VIS1, PC_VIS2, PC_VIS3, PC_VIS4, PC_VIS5 };   // Gramps/Vera/Ingrid/Doc/Orion
// Waypoint rings (one per world): she strolls between these and pauses at them
static const float VIS_RING[5][6][2] = {
    { { 0.9f, -14.5f }, { 8.3f, -8.7f }, { 5.1f, -17.2f }, { -6.8f, -11.2f } },              // Haven: by the wagon, under the tree
    { { 13.9f, -4.6f }, { 20.2f, 0.4f }, { 17.5f, -9.1f }, { 11.4f, 2.8f } },                 // Crimson: around the shelf
    { { -13.9f, 3.6f }, { -20.1f, -1.4f }, { -17.6f, 8.2f }, { -11.5f, -5.8f } },             // Frost: by the ice wall
    { { -3.6f, 19.8f }, { 2.1f, 24.7f }, { 6.4f, 17.2f }, { -8.3f, 21.5f } },                 // Fungal: near the spores
    { { 18.7f, 12.9f }, { 22.4f, 6.1f }, { 14.2f, 15.3f }, { 10.8f, 7.4f } },                 // Celestial: above the stars
};

typedef struct { float x, z, tx, tz, yaw, walk; int wait, wp; bool moving; } Visitor;
static Visitor vis;
static bool visInit;

static int visShirt(void) { return VIS_SHIRT[townWorld]; }

void places3dVisitorXZ(float* x, float* z) { *x = vis.x; *z = vis.z; }
typedef struct { int q0, q1; } Part;
enum { BP_BODY, BP_ARM_L, BP_ARM_R, BP_HEAD, WP_BODY, WP_SHIN_L, WP_SHIN_R, WP_ARM_L, WP_ARM_R, WP_HEAD,
       MC_BODY, MC_ARM_L, MC_ARM_R, MC_HEAD, VST_BODY, VST_ARM_L, VST_ARM_R, VST_HEAD, VST_PROP, NUM_PARTS };
static Part parts[NUM_PARTS];
static bool modelsBuilt;

static void partBegin(int id) { parts[id].q0 = M.n; }
static void partEnd(int id)   { parts[id].q1 = M.n; }

static void buildModels(void) {
    M.n = 0;
    // ---- Barnaby: legs + torso (stands behind the counter) ----
    partBegin(BP_BODY);
    voxBegin(8, 13, 5);
    voxBox(0, 0, 0, 8, 2, 5, PC_BOOTS);
    voxBox(0, 2, 0, 8, 6, 5, PC_PANTS);
    voxBox(0, 6, 0, 8, 13, 5, PC_SHIRT);
    {
        static const char* const apron[7] = { "...RR...", "..aaaa..", "..aaaa..", ".aaaaaa.", ".aaPPaa.", ".aaPPaa.", ".aaaaaa." };
        paintFront(apron, 7, 0, 12, 4);
        voxBox(1, 5, 4, 7, 7, 5, PC_APRON);                 // the apron hangs down over the legs
        voxBox(0, 7, 0, 8, 8, 1, PC_APRON);                 // apron strings round the back
    }
    voxMesh(&M, -4, 0, -2.5f, 1);
    partEnd(BP_BODY);
    for (int k = 0; k < 2; k++) {                            // arms: pivot at the shoulder top
        partBegin(k ? BP_ARM_R : BP_ARM_L);
        voxBegin(3, 7, 3);
        voxBox(0, 0, 0, 3, 2, 3, PC_SKIN);
        voxBox(0, 2, 0, 3, 3, 3, PC_SHIRT);                 // rolled-up sleeve
        voxBox(0, 3, 0, 3, 7, 3, PC_SHIRT);
        voxMesh(&M, -1.5f, -7, -1.5f, 1);
        partEnd(k ? BP_ARM_R : BP_ARM_L);
    }
    partBegin(BP_HEAD);                                      // head: pivot at the neck
    voxBegin(10, 11, 10);
    voxBox(1, 0, 1, 9, 8, 8, PC_SKIN);
    voxBox(1, 3, 1, 9, 8, 3, PC_GREYHAIR);                 // hair round the back
    voxBox(0, 4, 3, 1, 6, 5, PC_SKIN); voxBox(9, 4, 3, 10, 6, 5, PC_SKIN);   // ears
    paintFront(FACE_B, 8, 1, 7, 7);
    voxBox(0, 8, 0, 10, 9, 9, PC_CAP);                       // flat cap
    voxBox(1, 9, 1, 9, 10, 8, PC_CAP);
    voxBox(2, 8, 8, 8, 9, 10, PC_CAPDARK);                  // its brim
    voxMesh(&M, -5, 0, -4.5f, 1);
    partEnd(BP_HEAD);

    // ---- Willow: sits on a crate ----
    partBegin(WP_BODY);                                       // origin = seat (crate top), torso at the back
    voxBegin(8, 8, 9);
    voxBox(0, 0, 0, 8, 7, 4, PC_BLUESHIRT);
    {
        static const char* const bib[7] = { ".S.rr.S.", ".S....S.", ".OOOOOO.", ".OOPPOO.", "OOOOOOOO", "OOOOOOOO", "OOOOOOOO" };
        paintFront(bib, 7, 0, 6, 3);
    }
    voxBox(0, 0, 0, 8, 3, 4, PC_OVERALL);
    voxBox(0, 0, 4, 8, 3, 9, PC_OVERALL);                    // thighs, forward
    voxMesh(&M, -4, 0, -3, 1);
    partEnd(WP_BODY);
    for (int k = 0; k < 2; k++) {                             // shins: pivot at the knee top
        partBegin(k ? WP_SHIN_R : WP_SHIN_L);
        voxBegin(4, 8, 3);
        voxBox(0, 0, 0, 4, 2, 3, PC_BOOTS);
        voxBox(0, 0, 3, 4, 1, 3, PC_SOLE);
        voxBox(0, 2, 0, 4, 8, 3, PC_OVERALL);
        voxMesh(&M, -2, -8, -1.5f, 1);
        partEnd(k ? WP_SHIN_R : WP_SHIN_L);
    }
    for (int k = 0; k < 2; k++) {
        partBegin(k ? WP_ARM_R : WP_ARM_L);
        voxBegin(3, 6, 3);
        voxBox(0, 0, 0, 3, 2, 3, PC_SKIN);
        voxBox(0, 2, 0, 3, 6, 3, PC_BLUESHIRT);
        voxMesh(&M, -1.5f, -6, -1.5f, 1);
        partEnd(k ? WP_ARM_R : WP_ARM_L);
    }
    partBegin(WP_HEAD);
    voxBegin(14, 12, 14);
    voxBox(3, 0, 3, 11, 8, 10, PC_SKIN);
    voxBox(3, 3, 3, 11, 8, 5, PC_AUBURN);
    voxBox(2, 0, 4, 3, 6, 6, PC_AUBURN); voxBox(11, 0, 4, 12, 6, 6, PC_AUBURN);   // braids
    voxSet(2, 0, 5, PC_BAND); voxSet(11, 0, 5, PC_BAND);
    paintFront(FACE_W, 8, 3, 7, 9);
    voxBox(0, 8, 0, 14, 9, 14, PC_STRAW);                     // straw hat: wide brim
    voxBox(3, 9, 3, 11, 12, 11, PC_STRAW);
    voxBox(3, 9, 3, 11, 10, 11, PC_BAND);
    voxSet(10, 10, 11, PC_FLOWER); voxSet(11, 10, 10, PC_FLOWER); voxSet(11, 10, 11, PC_FLOWER);
    voxMesh(&M, -7, 0, -6.5f, 1);
    partEnd(WP_HEAD);

    // ---- the traveling merchant: a round, cheerful peddler (chase: NOT a hooded figure like the
    //      rebirth guide). Teal long coat with gold buttons and a red sash over a big belly, a
    //      leather satchel of glowing potions, bushy brown beard, gold monocle, and a wide
    //      maroon hat with a gold band and a long blue feather. ----
    partBegin(MC_BODY);
    voxBegin(14, 17, 11);
    voxBox(3, 0, 3, 6, 2, 8, PC_BOOTS); voxBox(8, 0, 3, 11, 2, 8, PC_BOOTS);          // boots, toes forward
    voxBox(3, 2, 3, 6, 5, 7, PC_PANTS); voxBox(8, 2, 3, 11, 5, 7, PC_PANTS);          // trousers
    voxBox(2, 4, 2, 12, 16, 8, PC_COAT);                                              // coat
    voxBox(1, 6, 2, 13, 13, 10, PC_COAT);                                             // the belly
    voxBox(2, 7, 10, 12, 12, 11, PC_COAT);
    voxBox(2, 2, 1, 12, 5, 3, PC_COATDARK);                                           // coat tails at the back
    voxBox(6, 4, 9, 8, 16, 11, PC_COATDARK);                                          // the coat's front edge
    for (int y = 6; y <= 14; y += 3) voxSet(8, y, 10, PC_GOLD), voxSet(8, y, 11, PC_GOLD);   // gold buttons
    voxBox(1, 10, 2, 13, 12, 11, PC_BOWTIE);                                          // red sash
    voxBox(11, 8, 9, 13, 12, 11, PC_BOWTIE);                                          // its knot hanging down
    voxBox(2, 14, 7, 12, 16, 9, PC_COATDARK);                                         // collar
    voxBox(0, 6, 3, 2, 10, 8, PC_SATCHEL);                                            // satchel on the hip
    voxSet(0, 10, 4, PC_POT1); voxSet(0, 10, 6, PC_POT2); voxSet(1, 10, 5, PC_POT3);  // potions peeking out
    voxBox(12, 4, 3, 13, 15, 4, PC_SATCHEL);                                          // its strap across the back
    voxMesh(&M, -7, 0, -5.5f, 1);
    partEnd(MC_BODY);
    for (int k = 0; k < 2; k++) {                             // coat sleeves: pivot at the shoulder top
        partBegin(k ? MC_ARM_R : MC_ARM_L);
        voxBegin(4, 9, 4);
        voxBox(0, 0, 0, 4, 2, 4, PC_TAN);
        voxBox(0, 2, 0, 4, 4, 4, PC_GOLD);                    // big gold cuff
        voxBox(0, 4, 0, 4, 9, 4, PC_COAT);
        voxMesh(&M, -2, -9, -2, 1);
        partEnd(k ? MC_ARM_R : MC_ARM_L);
    }
    partBegin(MC_HEAD);                                       // pivot at the neck
    voxBegin(16, 17, 16);
    voxBox(4, 0, 4, 12, 9, 12, PC_TAN);                       // face
    voxBox(4, 4, 4, 12, 9, 6, PC_BEARD);                      // hair round the back
    voxBox(3, 4, 6, 4, 8, 9, PC_BEARD); voxBox(12, 4, 6, 13, 8, 9, PC_BEARD);   // sideburns
    voxBox(3, 0, 7, 13, 4, 13, PC_BEARD);                     // a big bushy beard
    voxBox(5, 0, 13, 11, 3, 14, PC_BEARD);                    // its round front
    voxBox(5, 3, 12, 11, 5, 13, PC_BEARD);                    // a curly moustache
    voxSet(4, 4, 12, PC_BEARD); voxSet(11, 4, 12, PC_BEARD); voxSet(3, 5, 12, PC_BEARD); voxSet(12, 5, 12, PC_BEARD);
    voxBox(7, 5, 12, 9, 7, 14, PC_NOSE);                      // a big friendly nose
    voxSet(6, 7, 12, PC_WHITE); voxSet(5, 7, 12, PC_EYE);     // eyes
    voxSet(10, 7, 12, PC_WHITE); voxSet(11, 7, 12, PC_EYE);
    voxBox(4, 8, 12, 7, 9, 13, PC_BEARD); voxBox(9, 8, 12, 12, 9, 13, PC_BEARD);    // bushy eyebrows
    voxBox(9, 6, 13, 13, 7, 14, PC_GOLD); voxBox(9, 8, 13, 13, 9, 14, PC_GOLD);    // gold monocle ring
    voxSet(9, 7, 13, PC_GOLD); voxSet(12, 7, 13, PC_GOLD);
    voxSet(12, 2, 13, PC_GOLD); voxSet(12, 4, 13, PC_GOLD); voxSet(12, 5, 13, PC_GOLD);   // its chain
    voxBox(0, 9, 0, 16, 10, 16, PC_HAT);                      // wide hat brim
    voxBox(4, 10, 4, 12, 14, 12, PC_HAT);                     // crown
    voxBox(4, 10, 4, 12, 11, 12, PC_HATBAND);                 // gold band
    voxBox(5, 14, 5, 11, 15, 11, PC_HAT);
    voxBox(12, 11, 6, 13, 16, 8, PC_FEATHER);                 // the long feather tucked in the band
    voxBox(13, 14, 5, 14, 17, 7, PC_FEATHER);
    voxSet(12, 12, 7, PC_WHITE);
    voxMesh(&M, -8, 0, -8, 1);
    partEnd(MC_HEAD);

    // ---- The traveler (V1.7 idea 5): persona colors baked for this world;
    //      places3dSetWorld() forces a rebuild when townWorld changes ----
    {
        int shirt = visShirt();                             // per-world coat color
        partBegin(VST_BODY);                                // legs + tunic, origin at the feet
        voxBegin(8, 13, 5);
        voxBox(0, 0, 0, 8, 3, 5, PC_PANTS);
        voxBox(0, 3, 0, 8, 13, 5, shirt);                   // the tunic IS her coat
        voxMesh(&M, -4, 0, -2.5f, 1);
        partEnd(VST_BODY);
        for (int k = 0; k < 2; k++) {                       // arms: pivot at the shoulder top
            partBegin(k ? VST_ARM_R : VST_ARM_L);
            voxBegin(3, 8, 3);
            voxBox(0, 0, 0, 3, 4, 3, shirt);                // sleeve
            voxBox(0, 4, 0, 3, 8, 3, PC_SKIN);              // forearm + hand
            voxMesh(&M, -1.5f, -8, -1.5f, 1);
            partEnd(k ? VST_ARM_R : VST_ARM_L);
        }
        partBegin(VST_HEAD);                                // head: pivot at the neck; a cap in her colors
        voxBegin(10, 12, 10);
        voxBox(1, 0, 1, 9, 8, 8, PC_SKIN);
        voxSet(2, 4, 8, PC_EYE); voxSet(7, 4, 8, PC_EYE);   // two dot eyes on the front plane
        voxBox(3, 2, 8, 6, 3, 9, PC_MOUTH);                 // a small smile
        voxBox(0, 8, 0, 10, 10, 10, PC_VISHAT);             // cap body
        voxBox(1, 10, 1, 9, 11, 8, shirt);                  // crown in her colors
        voxBox(2, 8, 8, 8, 9, 10, shirt);                   // brim
        voxMesh(&M, -5, 0, -4.5f, 1);
        partEnd(VST_HEAD);
        partBegin(VST_PROP);                                // one prop per persona, held at her side
        switch (townWorld) {
        case 0:                                             // Gramps Cutter: a well-worn pick
            voxBegin(9, 12, 3);
            voxBox(4, 0, 1, 5, 9, 2, PC_TAN);                // handle
            voxBox(1, 8, 1, 8, 10, 2, PC_PROPMET);           // head
            voxMesh(&M, -4.5f, -12, -1.5f, 1);
            break;
        case 1:                                             // Vera Ash: a forging hammer
            voxBegin(7, 11, 3);
            voxBox(3, 0, 1, 4, 7, 2, PC_TAN);
            voxBox(1, 7, 1, 6, 10, 2, PC_PROPMET);           // head up top
            voxMesh(&M, -3.5f, -11, -1.5f, 1);
            break;
        case 2:                                             // Ingrid Frost: an ice pick
            voxBegin(6, 10, 3);
            voxBox(2, 0, 1, 3, 6, 2, PC_TAN);
            voxBox(1, 6, 1, 5, 8, 2, PC_PROPMET);            // angular head
            voxMesh(&M, -3.0f, -10, -1.5f, 1);
            break;
        case 3:                                             // Doc Spore: a net laid across his shoulder
            voxBegin(9, 4, 3);
            voxBox(0, 2, 1, 8, 3, 2, PC_TAN);                // handle
            voxBox(5, 0, 0, 9, 3, 3, PC_BLUESHIRT);          // the net bag
            voxMesh(&M, -4.5f, -4, -1.5f, 1);
            break;
        default:                                             // Orion Vex: a star chart under his arm
            voxBegin(6, 8, 2);
            voxBox(0, 0, 0, 5, 7, 1, PC_BLUESHIRT);          // the chart roll
            voxBox(1, 2, 0, 4, 5, 1, PC_GOLD);               // its gilt edge
            voxMesh(&M, -3.0f, -8, -1.0f, 1);
            break;
        }
        partEnd(VST_PROP);
    }
    modelsBuilt = true;
}

// NPC animation state
typedef struct {
    float headYaw;           // relative to the body, eased toward you
    int   wave;              // frames left of a wave
    bool  talking, near;
    char  bubble[64]; int bubbleAge;
} Npc;
static Npc npc[NUM_NPCS];
static int frameNow;

static void drawPart(int id, const VoxXf* xf, const float light[3]) {
    voxDraw(&M, parts[id].q0, parts[id].q1, xf, PAL, light);
}
// base transform: feet at (x, y, z), facing c3-style yaw (0 = -z)
static void baseXf(VoxXf* xf, float x, float y, float z, float yaw) {
    voxXfIdent(xf);
    voxXfTrans(xf, x, y, z);
    voxXfRotY(xf, yaw + (float)M_PI);
    voxXfScale(xf, VS);
}
static void drawBarnaby(float x, float z, float yaw) {
    const Npc* n = &npc[NPC_BARNABY];
    float light[3];
    c3pLight(x, 1.2f, z + 0.6f, 1.0f, light);
    float breath = sinf(frameNow * 0.05f) * 0.15f;
    VoxXf b, p;
    baseXf(&b, x, BARNABY_STEP, z, yaw);           // on a step, so he looks over the counter
    drawPart(BP_BODY, &b, light);
    for (int k = 0; k < 2; k++) {                             // arms
        p = b;
        voxXfTrans(&p, k ? -5.5f : 5.5f, 13 + breath, 0);
        float pitch = 0, roll = k ? -0.08f : 0.08f;
        if (k == 0 && n->wave > 0) { pitch = -2.6f; roll = 0.35f * sinf(frameNow * 0.35f); }
        else if (n->talking) pitch = (k ? -0.5f : -0.25f) + 0.25f * sinf(frameNow * (k ? 0.11f : 0.08f) + k);
        else pitch = 0.04f * sinf(frameNow * 0.04f + k);
        voxXfRotZ(&p, roll);
        voxXfRotX(&p, pitch);
        drawPart(k ? BP_ARM_R : BP_ARM_L, &p, light);
    }
    p = b;
    voxXfTrans(&p, 0, 13 + breath, 0);
    voxXfRotY(&p, n->headYaw);
    if (n->talking) voxXfRotX(&p, 0.06f * sinf(frameNow * 0.25f));
    drawPart(BP_HEAD, &p, light);
}
static void drawWillow(float x, float z, float yaw) {
    const Npc* n = &npc[NPC_WILLOW];
    float light[3];
    c3pLight(x, 1.0f, z, 1.0f, light);
    const float seat = 8.0f;                                  // crate height in voxels
    float breath = sinf(frameNow * 0.05f + 1) * 0.15f;
    VoxXf b, p;
    baseXf(&b, x, 0, z, yaw);
    VoxXf body = b;
    voxXfTrans(&body, 0, seat, 0);
    drawPart(WP_BODY, &body, light);
    for (int k = 0; k < 2; k++) {                             // swinging legs
        p = body;
        voxXfTrans(&p, k ? -2.0f : 2.0f, 3, 5.0f);
        voxXfRotX(&p, 0.3f * sinf(frameNow * 0.07f + k * 2.2f));
        drawPart(k ? WP_SHIN_R : WP_SHIN_L, &p, light);
    }
    for (int k = 0; k < 2; k++) {
        p = body;
        voxXfTrans(&p, k ? -5.5f : 5.5f, 7 + breath, -1);
        float pitch = -0.5f, roll = 0;                        // hands resting on the knees
        if (k == 1 && n->wave > 0) { pitch = -2.7f; roll = -0.35f * sinf(frameNow * 0.35f); }
        else if (n->talking && k == 1) pitch = -1.0f + 0.3f * sinf(frameNow * 0.12f);
        voxXfRotZ(&p, roll);
        voxXfRotX(&p, pitch);
        drawPart(k ? WP_ARM_R : WP_ARM_L, &p, light);
    }
    p = body;
    voxXfTrans(&p, 0, 7 + breath, -1);
    voxXfRotY(&p, n->headYaw);
    voxXfRotZ(&p, 0.06f * sinf(frameNow * 0.03f));          // a little head tilt
    drawPart(WP_HEAD, &p, light);
}

static void drawVisitor(void) {                            // the traveler: her own little walk cycle (V1.7 idea 5)
    const Npc* n = &npc[NPC_VISITOR];
    float light[3];
    c3pLight(vis.x, 1.2f, vis.z, 1.0f, light);
    float breath = sinf(frameNow * 0.05f + 2) * 0.15f;
    VoxXf b, p;
    baseXf(&b, vis.x, 0, vis.z, vis.yaw);
    voxXfTrans(&b, 0, breath, 0);
    drawPart(VST_BODY, &b, light);
    for (int k = 0; k < 2; k++) {                            // arms swing when she walks, rest idle
        p = b;
        voxXfTrans(&p, k ? -5.0f : 5.0f, 13 + breath, 0);
        float roll = k ? -0.08f : 0.08f;
        float pitch = 0.04f * sinf(frameNow * 0.04f + k);
        if (vis.moving) {                                    // a stroll, arms pumping slightly
            roll += (k ? 1 : -1) * 0.30f * sinf(frameNow * 0.22f);
        } else if (n->wave > 0 && k == 1) { pitch = -2.6f; roll = 0.4f * sinf(frameNow * 0.35f); }
        voxXfRotZ(&p, roll);
        voxXfRotX(&p, pitch);
        drawPart(k ? VST_ARM_R : VST_ARM_L, &p, light);
    }
    p = b;
    voxXfTrans(&p, 0, 13 + breath, 0);
    voxXfRotY(&p, n->headYaw);
    if (n->talking) voxXfRotX(&p, 0.06f * sinf(frameNow * 0.25f));
    drawPart(VST_HEAD, &p, light);
    p = b;                                                    // the prop rides her right side
    voxXfTrans(&p, 5.5f, 10 + breath, -3.5f);
    voxXfRotY(&p, 0.4f);
    drawPart(VST_PROP, &p, light);
}

// ---- tick: heads turn to you, waves, bubbles ----
static const char* const WILLOW_LINES[] = {
    "Hi there! Looking for a digging buddy?",
    "My pets love to dig. Want one?",
    "Pets mine right next to you!",
    "Every world has its own three pets!",
};
void places3dSay(int who, const char* text) {
    if (who < 0 || who >= NUM_NPCS || !text) return;
    snprintf(npc[who].bubble, sizeof npc[who].bubble, "%s", text);
    npc[who].bubbleAge = 0;
}
void places3dSetTalking(int who, bool talking) { if (who >= 0 && who < NUM_NPCS) npc[who].talking = talking; }

static void npcLook(Npc* n, float x, float z, float yaw, float maxTurn) {
    // angle to the player in c3 yaw terms (0 = -z), relative to where the NPC faces
    float want = atan2f(-(c3p.x - x), -(c3p.z - z));
    float rel = angWrap(want - yaw);
    float d2 = (c3p.x - x) * (c3p.x - x) + (c3p.z - z) * (c3p.z - z);
    if (d2 > 100.0f || fabsf(rel) > 2.2f) rel = 0;          // too far, or behind: look ahead
    rel = clampf(rel, -maxTurn, maxTurn);
    n->headYaw += (rel - n->headYaw) * 0.08f;
}

// Pets in the pen: wander between random points
typedef struct { float x, z, tx, tz, yaw, walk; int wait; } PenPet;
#define PEN_MAX 5
static PenPet pen[PEN_MAX];
static bool penInit;
static int penFirst, penN = 3;            // the pen holds pets penFirst .. penFirst + penN - 1 (this world's)
void places3dSetPenPets(int first, int n) {
    if (n > PEN_MAX) n = PEN_MAX;
    if (n < 0) n = 0;
    if (first != penFirst || n != penN) penInit = false;   // a new world's pets: spread them out again
    penFirst = first; penN = n;
}
static int penSlot(int pet) { return pet >= penFirst && pet < penFirst + penN ? pet - penFirst : -1; }

// A pet you just adopted (chase #26): it trots to the gate, the gate swings open, it walks out and
// over to you, and only then becomes your following pet (actors3d.c asks places3dAdoptState).
enum { AD_NONE, AD_TO_GATE, AD_THROUGH, AD_TO_YOU, AD_ARRIVED };
typedef struct { int pet, phase, t, hop; float x, y, z, yaw, walk; } Adopt;
static Adopt adopt = { -1, AD_NONE, 0, 0, 0, 0, 0, 0, 0 };
static float gateOpen;                     // 0 shut .. 1 wide open

void places3dAdoptPet(int pet) {
    int k = penSlot(pet);
    if (k < 0 || !penInit) return;
    float mx = (PEN_X0 + PEN_X1) * 0.5f - c3p.x, mz = (PEN_Z0 + PEN_Z1) * 0.5f - c3p.z;
    if (mx * mx + mz * mz > 20.0f * 20.0f) return;            // not at the Pet Corner: it just pops out by you
    adopt.pet = pet; adopt.phase = AD_TO_GATE; adopt.t = 0; adopt.hop = 0;
    adopt.x = pen[k].x; adopt.z = pen[k].z; adopt.yaw = pen[k].yaw; adopt.walk = pen[k].walk;
    adopt.y = actors3dPetFlies(pet) ? 0.75f : 0.0f;
}
int places3dAdoptState(int pet, float* x, float* y, float* z, float* yaw) {
    if (adopt.phase == AD_NONE || pet != adopt.pet) return 0;
    if (x) *x = adopt.x;
    if (y) *y = adopt.y;
    if (z) *z = adopt.z;
    if (yaw) *yaw = adopt.yaw;
    return adopt.phase == AD_ARRIVED ? 2 : 1;
}
void places3dAdoptDone(void) {
    if (adopt.phase == AD_NONE) return;
    int k = penSlot(adopt.pet);
    if (k >= 0) {                                               // back in the pen for the next time it rests
        pen[k].x = pen[k].tx = PEN_X0 + 0.8f;
        pen[k].z = pen[k].tz = PEN_Z0 + 1.7f;                   // by the doghouse
        pen[k].wait = 120;
    }
    adopt.phase = AD_NONE; adopt.pet = -1;
}
static void adoptTick(const C3State* s) {
    bool following = adopt.pet >= 0 && (s->pets[0] == adopt.pet || s->pets[1] == adopt.pet);
    if (adopt.phase == AD_NONE) { gateOpen += (0 - gateOpen) * 0.06f; return; }
    if (!following) { places3dAdoptDone(); return; }            // sent to rest / traded mid-walk
    adopt.t++;
    if (adopt.hop > 0) adopt.hop--;
    bool flies = actors3dPetFlies(adopt.pet);
    float gx, gz, stop = 0.03f;
    if (adopt.phase == AD_TO_GATE)       { gx = PEN_X1 - 0.65f; gz = GATE_Z; }
    else if (adopt.phase == AD_THROUGH)  { gx = PEN_X1 + 0.9f;  gz = GATE_Z; }
    else {                                                      // to you: stop a little short, at your side
        float dx = c3p.x - adopt.x, dz = c3p.z - adopt.z, d = sqrtf(dx * dx + dz * dz);
        gx = c3p.x; gz = c3p.z; stop = flies ? 1.4f : 1.0f;   // (a flying pet not right in your face)
        if (d > 18.0f || s->room || adopt.t > 60 * 14) adopt.phase = AD_ARRIVED;   // you walked off: it pops over
    }
    // the gate opens as the pet gets to it, and swings shut once it's out
    float wantGate = adopt.phase <= AD_THROUGH ? 1.0f : 0.0f;
    if (adopt.phase == AD_TO_GATE) {
        float d2 = (adopt.x - gx) * (adopt.x - gx) + (adopt.z - gz) * (adopt.z - gz);
        if (d2 > 2.5f * 2.5f) wantGate = 0;
    }
    gateOpen += (wantGate - gateOpen) * 0.08f;
    if (adopt.phase == AD_ARRIVED) return;
    float dx = gx - adopt.x, dz = gz - adopt.z, d = sqrtf(dx * dx + dz * dz);
    if (adopt.phase == AD_TO_GATE && d < stop + 0.02f && gateOpen < 0.8f) d = 0;   // wait for the gate
    else if (d <= stop + 0.01f) {
        if (adopt.phase == AD_TO_GATE) adopt.phase = AD_THROUGH;
        else if (adopt.phase == AD_THROUGH) { adopt.phase = AD_TO_YOU; adopt.hop = 22; }   // out! a happy hop
        else { adopt.phase = AD_ARRIVED; adopt.hop = 22; }
        return;
    }
    if (d > 0) {
        float sp = pets3dSpeed(adopt.pet) * 0.75f;
        if (sp < 0.03f) sp = 0.03f;
        if (sp > d - stop) sp = d - stop;
        if (sp > 0) {
            adopt.x += dx / d * sp; adopt.z += dz / d * sp;
            adopt.walk += sp;
            float want = atan2f(-dx, -dz), diff = angWrap(want - adopt.yaw);
            adopt.yaw = angWrap(adopt.yaw + diff * 0.25f);
        }
    }
    // flying pets: low over the pen, up to their follow height once they're out
    float wantY = flies ? (adopt.phase == AD_TO_YOU ? c3p.y + pets3dHover(adopt.pet) : 0.75f) : 0.0f;
    adopt.y += (wantY - adopt.y) * 0.06f;
}

void places3dTick(const C3State* s) {
    frameNow = s->frame;
    if (!modelsBuilt) buildModels();
    for (int i = 0; i < NUM_NPCS; i++) {
        if (npc[i].wave > 0) npc[i].wave--;
        if (npc[i].bubbleAge < 10000) npc[i].bubbleAge++;
    }
    if (s->room == ROOM_SHOP) {
        npcLook(&npc[NPC_BARNABY], 0, BARNABY_Z, (float)M_PI, 1.0f);
    } else if (!s->room) {
        Npc* w = &npc[NPC_WILLOW];
        float yaw = -(float)M_PI * 0.5f;                       // faces +x, down the alley
        npcLook(w, WILLOW_X, ALLEY_Z, yaw, 1.1f);
        float d2 = (c3p.x - WILLOW_X) * (c3p.x - WILLOW_X) + (c3p.z - ALLEY_Z) * (c3p.z - ALLEY_Z);
        bool near = d2 < 36.0f;
        if (near && !w->near && w->bubbleAge > 600) {          // you came over: wave and say hi
            w->wave = 80;
            places3dSay(NPC_WILLOW, WILLOW_LINES[(hsh((unsigned)s->frame) >> 3) % 4]);
        }
        w->near = near;
        {   // the merchant: looks at you and waves when you come over
            float want = atan2f(-(c3p.x - MERCH_X), -(c3p.z - MERCH_Z)) - (float)M_PI * 0.5f;
            want = angWrap(want);
            float md2 = (c3p.x - MERCH_X) * (c3p.x - MERCH_X) + (c3p.z - MERCH_Z) * (c3p.z - MERCH_Z);
            if (md2 > 100.0f || fabsf(want) > 2.0f) want = 0;
            want = clampf(want, -1.0f, 1.0f);
            merchHeadYaw += (want - merchHeadYaw) * 0.08f;
            static bool merchNear;
            bool nearM = md2 < 30.0f && s->merchantHere;
            if (nearM && !merchNear) merchWave = 80;
            merchNear = nearM;
            if (merchWave > 0) merchWave--;
        }
        // pets in the pen
        if (!penInit) {
            for (int i = 0; i < PEN_MAX; i++) {
                pen[i].x = pen[i].tx = PEN_X0 + 0.6f + hf(i * 3 + 1) * (PEN_X1 - PEN_X0 - 1.2f);
                pen[i].z = pen[i].tz = PEN_Z0 + 0.6f + hf(i * 3 + 2) * (PEN_Z1 - PEN_Z0 - 1.2f);
                pen[i].wait = 30 * i;
            }
            penInit = true;
        }
        adoptTick(s);
        for (int i = 0; i < penN; i++) {
            PenPet* p = &pen[i];
            float dx = p->tx - p->x, dz = p->tz - p->z, d = sqrtf(dx * dx + dz * dz);
            if (d < 0.05f) {
                if (--p->wait <= 0) {
                    unsigned h = hsh((unsigned)(s->frame * 13 + i * 977));
                    p->tx = PEN_X0 + 0.5f + hf(h) * (PEN_X1 - PEN_X0 - 1.0f);
                    p->tz = PEN_Z0 + 0.5f + hf(h + 7) * (PEN_Z1 - PEN_Z0 - 1.0f);
                    p->wait = 60 + (int)(h % 200);
                }
            } else {
                float sp = 0.018f + 0.004f * i;
                if (sp > d) sp = d;
                p->x += dx / d * sp; p->z += dz / d * sp;
                p->walk += sp;
                p->yaw = atan2f(-dx, -dz);
            }
        }
        // ---- The traveler: waypoint wander + a wave when you come near (V1.7 idea 5) ----
        Npc* v = &npc[NPC_VISITOR];
        if (!visInit) {
            vis.x = VIS_RING[townWorld][0][0]; vis.z = VIS_RING[townWorld][0][1];
            vis.wp = 1; vis.tx = VIS_RING[townWorld][1][0]; vis.tz = VIS_RING[townWorld][1][1];
            vis.wait = 90; vis.yaw = 0.6f; visInit = true;
        }
        {
            float dx = vis.tx - vis.x, dz = vis.tz - vis.z, d = sqrtf(dx * dx + dz * dz);
            if (d < 0.25f) {                                 // reached a waypoint: pause sometimes, then move on
                unsigned h = hsh((unsigned)(s->frame * 13 + 77));
                vis.wp++; if (vis.wp >= 4) vis.wp = 0;
                vis.tx = VIS_RING[townWorld][vis.wp][0]; vis.tz = VIS_RING[townWorld][vis.wp][1];
                vis.wait = (h % 10 < 3) ? 60 + (int)(h % 90) : 8;   // ~30% longer idle pauses
                vis.moving = false;
            } else if (--vis.wait <= 0) {
                float sp = 0.020f;                           // a stroll, not a patrol
                if (sp > d) sp = d;
                vis.x += dx / d * sp; vis.z += dz / d * sp;
                vis.walk += sp;
                vis.yaw = atan2f(-dx, -dz);
                vis.moving = true;
            }
            float pvx = c3p.x - vis.x, pvz = c3p.z - vis.z;
            bool nearV = pvx * pvx + pvz * pvz < 36.0f;
            if (nearV && !v->near && v->bubbleAge > 600) {   // she notices you: wave and say hi
                v->wave = 80;
                places3dSay(NPC_VISITOR, VIS_HELLO[(hsh((unsigned)s->frame) >> 3) % 3]);
            }
            v->near = nearV;
            npcLook(v, vis.x, vis.z, vis.yaw, 1.0f);  // V1.7 idea 5: she looks at you when you're close
        }
    }
}

bool places3dBubble(int who, float pos[3], const char** text, int* age) {
    if (who < 0 || who >= NUM_NPCS || !npc[who].bubble[0] || npc[who].bubbleAge > 240) return false;
    if (who == NPC_BARNABY) { pos[0] = 0; pos[1] = 2.75f; pos[2] = BARNABY_Z; }
    else if (who == NPC_VISITOR) { pos[0] = vis.x; pos[1] = 2.45f; pos[2] = vis.z; }   // rides her live position
    else                    { pos[0] = WILLOW_X; pos[1] = 2.55f; pos[2] = ALLEY_Z; }
    *text = npc[who].bubble;
    *age = npc[who].bubbleAge;
    return true;
}

void places3dSetWorld(int world) {
    int w = world < 0 || world > 4 ? 0 : world;
    // V1.7 idea 5: a world switch re-bakes the traveler's persona colors and respawns her at that world's spot
    if (w != townWorld) { townWorld = w; modelsBuilt = false; visInit = false; }
}
const char* const* places3dFace(int who) {
    if (who == NPC_BARNABY && townWorld > 0) return shopkeep3dFace(townWorld);
    if (who == NPC_VISITOR) return FACE_V;        // the traveler: cap + dot eyes, no painted face per persona (yet)
    return who == NPC_WILLOW ? FACE_W : FACE_B;
}
bool places3dFaceColor(int who, char c, unsigned char rgb[3]) {
    if (who == NPC_BARNABY && townWorld > 0) return shopkeep3dFaceColor(townWorld, c, rgb);
    int p = palOf(c);
    if (c == '.') p = PC_SKIN;
    (void)who;
    if (!p) return false;
    rgb[0] = PAL[p].r; rgb[1] = PAL[p].g; rgb[2] = PAL[p].b;
    return true;
}
const char* places3dNpcName(int who) {
    if (who == NPC_BARNABY) return shopkeep3dName(townWorld);
    if (who == NPC_VISITOR) {                                            // V1.7 Hermes idea 5: one persona per world
        static const char* const names[] = { "Gramps Cutter", "Vera Ash", "Ingrid Frost", "Doc Spore", "Orion Vex" };
        return names[townWorld];
    }
    return "Willow";
}

// ===================================================================
//  Town: board writing
// ===================================================================
static const float DX[4] = { 0, 1, 0, -1 }, DZ[4] = { 1, 0, -1, 0 };

// The part of a facade's 2D art between (ax0, ay0) and (ax1, ay1) (pixels from the art's x0, 190 = ground)
static void boardOnFacade(int fac, int placedFac, int area, float ax0, float ay0, float ax1, float ay1) {
    float px, pz; int dir;
    if (!c3pPlaced(placedFac, &px, &pz, &dir)) return;
    const FacRect* r = c3pFacRect(fac);
    if (!r || r->w <= 0) return;
    float nx = DX[dir & 3], nz = DZ[dir & 3], rx = nz, rz = -nx;
    float l = (ax0 + r->cx - r->w * 0.5f) * VS, rr = (ax1 + r->cx - r->w * 0.5f) * VS;
    float top = (190 - ay0) * VS, bot = (190 - ay1) * VS;
    float o[3] = { px + rx * l + nx * 0.025f, top, pz + rz * l + nz * 0.025f };
    float U[3] = { rx * (rr - l), 0, rz * (rr - l) }, V[3] = { 0, bot - top, 0 };
    boardFace(area, o, U, V, 0.5f, false);
}

// ===================================================================
//  Town: the Wardrobe corner
// ===================================================================
static void buildWardrobe(const C3State* s) {
    const float x = WARD_X, z = WARD_Z;
    // wooden deck
    tbox(TEX_PLANK, x - 1.9f, 0, z - 2.1f, x + 1.9f, 0.05f, z + 2.1f, 0.6f);
    // round-ish rug
    {
        float o[3] = { x - 1.4f, 0.06f, z - 0.9f }, U[3] = { 0, 0, 1.8f }, V[3] = { 1.6f, 0, 0 };
        crect(o, U, V, 120, 54, 140, 1.0f);
        float o2[3] = { x - 1.25f, 0.065f, z - 0.75f }, U2[3] = { 0, 0, 1.5f }, V2[3] = { 1.3f, 0, 0 };
        crect(o2, U2, V2, 220, 180, 80, 1.0f);
        float o3[3] = { x - 1.15f, 0.07f, z - 0.65f }, U3[3] = { 0, 0, 1.3f }, V3[3] = { 1.1f, 0, 0 };
        crect(o3, U3, V3, 150, 70, 170, 1.0f);
    }
    // the cabinet: dark wood, two doors, the left one open with clothes inside
    float cx0 = x + 0.65f, cx1 = x + 1.6f, cz0 = z - 0.85f, cz1 = z + 0.85f, ch = 2.45f;
    // The body: the closed half is solid, the open half is hollow (back panel deep inside) so its
    // clothes show. It used to be one solid box that hid the open side: it looked like the back.
    const float back = cx0 + 0.62f;                                                             // open half's back panel
    tbox(TEX_DARKWOOD, cx0 + 0.08f, 0.05f, z, cx1, ch, cz1, 0.6f);                              // closed half
    tbox(TEX_DARKWOOD, back, 0.05f, cz0, cx1, ch, z, 0.6f);                                     // behind the open half
    tbox(TEX_DARKWOOD, cx0 + 0.08f, 0.05f, cz0, back, ch, cz0 + 0.06f, 0.6f);                   // its outer side wall
    tbox(TEX_DARKWOOD, cx0 + 0.08f, ch - 0.12f, cz0, back, ch, z, 0.6f);                        // its top
    cbox(cx0 + 0.08f, 0.05f, cz0, back, 0.3f, z, 70, 46, 30);                                   // its floor
    tbox(TEX_DARKWOOD, cx0 - 0.04f, ch, cz0 - 0.1f, cx1 + 0.08f, ch + 0.18f, cz1 + 0.1f, 0.6f);   // crown
    tbox(TEX_DARKWOOD, cx0 + 0.02f, ch + 0.18f, z - 0.35f, cx0 + 0.12f, ch + 0.3f, z + 0.35f, 0.6f);
    cbox(cx0, 0.05f, cz0 + 0.05f, cx0 + 0.1f, 0.25f, cz1 - 0.05f, 70, 46, 30);                  // plinth
    {   // inside of the open half: back panel, rail, hanging clothes
        float o[3] = { back - 0.01f, ch - 0.12f, z }, U[3] = { 0, 0, -0.79f }, V[3] = { 0, -(ch - 0.42f), 0 };
        crect(o, U, V, 52, 36, 26, 0.6f);
        cbox(cx0 + 0.3f, 2.05f, z - 0.78f, cx0 + 0.36f, 2.1f, z - 0.02f, 200, 170, 80);
        static const unsigned char CL[4][3] = { { 200, 60, 60 }, { 70, 110, 200 }, { 90, 160, 90 }, { 230, 200, 90 } };
        for (int i = 0; i < 4; i++) {
            float zz = z - 0.15f - i * 0.18f;
            float len = 0.9f + (i & 1) * 0.35f;
            cbox(cx0 + 0.18f, 2.0f - len, zz - 0.07f, cx0 + 0.5f, 2.0f, zz + 0.07f, CL[i][0], CL[i][1], CL[i][2]);
        }
        // the open door, swung out toward you
        float hx = cx0 + 0.08f, hz = z - 0.85f, a = 1.1f, w = 0.84f;
        float ex = hx - sinf(a) * w, ez = hz + cosf(a) * 0.0f - (1 - cosf(a)) * 0.0f;
        float p[4][3] = { { hx, ch - 0.05f, hz }, { ex, ch - 0.05f, hz - cosf(a) * w * 0.0f + w * cosf(a) },
                          { ex, 0.1f, hz + w * cosf(a) }, { hx, 0.1f, hz } };
        (void)ez;
        float uv[4][2] = { { 0, 2.3f }, { 0.8f, 2.3f }, { 0.8f, 0 }, { 0, 0 } };
        c3pQuadTint(TEX_DARKWOOD, p, uv, 0.8f, NULL, 0);
        cbox(ex + 0.05f, 1.15f, hz + w * cosf(a) - 0.04f, ex + 0.1f, 1.25f, hz + w * cosf(a) + 0.02f, 230, 190, 80);
    }
    {   // the closed door with a brass knob and a trim panel
        float o[3] = { cx0 + 0.07f, ch - 0.15f, z + 0.78f }, U[3] = { 0, 0, -0.72f }, V[3] = { 0, -2.0f, 0 };
        crect(o, U, V, 96, 66, 42, 0.78f);
        float o2[3] = { cx0 + 0.065f, ch - 0.3f, z + 0.66f }, U2[3] = { 0, 0, -0.48f }, V2[3] = { 0, -0.8f, 0 };
        crect(o2, U2, V2, 118, 82, 52, 0.8f);
        float o3[3] = { cx0 + 0.065f, 1.2f, z + 0.66f }, V3[3] = { 0, -0.9f, 0 };
        crect(o3, U2, V3, 118, 82, 52, 0.8f);
        cbox(cx0 - 0.02f, 1.15f, z + 0.1f, cx0 + 0.07f, 1.27f, z + 0.18f, 236, 196, 84);
    }
    {   // WARDROBE sign standing on the crown
        float o[3] = { cx0 - 0.01f, ch + 0.78f, z + 0.85f }, U[3] = { 0, 0, -1.7f }, V[3] = { 0, -0.55f, 0 };
        boardFace(SIGN_WARD, o, U, V, 0.45f, true);    // seen from the plaza (west): the text runs +z, so flip it (it read mirrored)
    }
    // coat stand with hats and a scarf
    {
        float sx = x - 0.35f, sz = z + 1.5f;
        tbox(TEX_DARKWOOD, sx - 0.06f, 0.05f, sz - 0.06f, sx + 0.06f, 2.15f, sz + 0.06f, 0.6f);
        for (int i = 0; i < 4; i++) {
            float a = i * (float)M_PI * 0.5f + 0.4f;
            float fx = sx + cosf(a) * 0.28f, fz = sz + sinf(a) * 0.28f;
            cbox(fminf(sx, fx) - 0.03f, 0.05f, fminf(sz, fz) - 0.03f, fmaxf(sx, fx) + 0.03f, 0.12f, fmaxf(sz, fz) + 0.03f, 70, 46, 30);
            float hx = sx + cosf(a) * 0.16f, hz = sz + sinf(a) * 0.16f;
            cbox(hx - 0.025f, 1.9f, hz - 0.025f, hx + 0.025f, 1.96f, hz + 0.025f, 200, 170, 80);
        }
        cbox(sx - 0.09f, 2.15f, sz - 0.09f, sx + 0.09f, 2.25f, sz + 0.09f, 200, 170, 80);
        // miner helmet on the west hook
        cbox(sx - 0.42f, 1.86f, sz - 0.16f, sx - 0.12f, 2.02f, sz + 0.16f, 240, 200, 60);
        cbox(sx - 0.38f, 2.02f, sz - 0.12f, sx - 0.16f, 2.09f, sz + 0.12f, 240, 200, 60);
        cbox(sx - 0.45f, 1.92f, sz - 0.04f, sx - 0.41f, 1.99f, sz + 0.04f, 255, 250, 210);
        // top hat on the north hook
        cbox(sx - 0.15f, 1.98f, sz - 0.4f, sx + 0.15f, 2.01f, sz - 0.1f, 30, 28, 34);
        cbox(sx - 0.1f, 2.01f, sz - 0.35f, sx + 0.1f, 2.26f, sz - 0.15f, 36, 34, 42);
        cbox(sx - 0.105f, 2.03f, sz - 0.355f, sx + 0.105f, 2.07f, sz - 0.145f, 170, 50, 60);
        // red scarf and a long coat
        cbox(sx + 0.12f, 1.2f, sz - 0.05f, sx + 0.18f, 1.95f, sz + 0.06f, 210, 60, 60);
        cbox(sx - 0.1f, 0.85f, sz + 0.12f, sx + 0.12f, 1.95f, sz + 0.34f, 70, 90, 150);
    }
    // standing mirror (glass catches the sky)
    {
        float mx = x - 0.1f, mz = z - 1.5f;
        cbox(mx - 0.08f, 0.05f, mz - 0.5f, mx + 0.12f, 0.15f, mz - 0.38f, 200, 160, 70);
        cbox(mx - 0.08f, 0.05f, mz + 0.38f, mx + 0.12f, 0.15f, mz + 0.5f, 200, 160, 70);
        cbox(mx, 0.15f, mz - 0.45f, mx + 0.08f, 2.05f, mz - 0.37f, 210, 170, 80);
        cbox(mx, 0.15f, mz + 0.37f, mx + 0.08f, 2.05f, mz + 0.45f, 210, 170, 80);
        cbox(mx, 1.95f, mz - 0.45f, mx + 0.08f, 2.05f, mz + 0.45f, 210, 170, 80);
        cbox(mx, 0.3f, mz - 0.45f, mx + 0.08f, 0.38f, mz + 0.45f, 210, 170, 80);
        float g = 0.55f + 0.45f * s->outside[1];
        float o[3] = { mx - 0.01f, 1.95f, mz + 0.37f }, U[3] = { 0, 0, -0.74f }, V[3] = { 0, -1.57f, 0 };
        crectGlow(o, U, V, 0.55f * g, 0.68f * g, 0.82f * g);
        for (int i = 0; i < 3; i++) {                          // shine streaks
            float p[4][3] = { { mx - 0.015f, 1.85f - i * 0.12f, mz + 0.25f - i * 0.05f }, { mx - 0.015f, 1.85f - i * 0.12f, mz + 0.15f - i * 0.05f },
                              { mx - 0.015f, 1.35f - i * 0.12f, mz - 0.15f - i * 0.05f }, { mx - 0.015f, 1.35f - i * 0.12f, mz - 0.05f - i * 0.05f } };
            float uv[4][2], t[3] = { 0.85f * g, 0.92f * g, 1.0f * g };
            miscUVc(uv);
            c3pQuadTint(TEX_MISC, p, uv, 1.0f, t, 1.0f);
        }
    }
}

// ===================================================================
//  Town: the Pet Corner behind the Shop
// ===================================================================
static void fencePost(float x, float z) { tbox(TEX_PLANK, x - 0.08f, 0, z - 0.08f, x + 0.08f, 0.95f, z + 0.08f, 0.6f); }
static void buildPetCorner(const C3State* s) {
    // dirt path through the alley, and a signpost on the plaza
    {
        float o[3] = { -18.2f, 0.013f, ALLEY_Z - 0.7f }, U[3] = { 9.3f, 0, 0 }, V[3] = { 0, 0, 1.4f };
        c3pFace(TEX_PATH, o, U, V, o[0] / 3, o[2] / 3, (o[0] + U[0]) / 3, (o[2] + V[2]) / 3, 0.92f, 0);
        tbox(TEX_DARKWOOD, -9.68f, 0, 10.52f, -9.52f, 1.75f, 10.68f, 0.6f);
        float so[3] = { -10.55f, 1.85f, 10.71f }, sU[3] = { 1.6f, 0, 0 }, sV[3] = { 0, -0.5f, 0 };
        boardFace(SIGN_PETARROW, so, sU, sV, 0.45f, false);
        float bo[3] = { -8.95f, 1.85f, 10.49f }, bU[3] = { -1.6f, 0, 0 };
        c3pFace(TEX_PLANK, bo, bU, sV, 0, 0.5f, 1.6f, 0, 0.6f, 0);
    }
    // the pen: straw floor, fence, doghouse, hay bale, water trough
    {
        float o[3] = { PEN_X0, 0.014f, PEN_Z0 }, U[3] = { PEN_X1 - PEN_X0, 0, 0 }, V[3] = { 0, 0, PEN_Z1 - PEN_Z0 };
        crect(o, U, V, 196, 168, 100, 0.95f);
        for (float zz = PEN_Z0; zz <= PEN_Z1 + 0.01f; zz += (PEN_Z1 - PEN_Z0) / 6) { fencePost(PEN_X0, zz); fencePost(PEN_X1, zz); }
        for (float xx = PEN_X0 + (PEN_X1 - PEN_X0) / 3; xx < PEN_X1 - 0.01f; xx += (PEN_X1 - PEN_X0) / 3) { fencePost(xx, PEN_Z0); fencePost(xx, PEN_Z1); }
        for (int r = 0; r < 2; r++) {
            float y = 0.4f + r * 0.38f;
            tbox(TEX_PLANK, PEN_X1 - 0.04f, y, PEN_Z0, PEN_X1 + 0.04f, y + 0.1f, PEN_Z1 - GATE_W, 0.6f);   // (the gate is the last stretch)
            tbox(TEX_PLANK, PEN_X0 - 0.04f, y, PEN_Z0, PEN_X0 + 0.04f, y + 0.1f, PEN_Z1, 0.6f);
            tbox(TEX_PLANK, PEN_X0, y, PEN_Z0 - 0.04f, PEN_X1, y + 0.1f, PEN_Z0 + 0.04f, 0.6f);
            tbox(TEX_PLANK, PEN_X0, y, PEN_Z1 - 0.04f, PEN_X1, y + 0.1f, PEN_Z1 + 0.04f, 0.6f);
        }
        // the gate: hinged on the corner post, swings out toward the lantern when a pet comes out
        {
            float a = gateOpen * 1.45f, w = GATE_W - 0.1f;
            float hx = PEN_X1, hz = PEN_Z1 - 0.06f;
            float ux = sinf(a) * w, uz = -cosf(a) * w;            // hinge -> latch end
            for (int r = 0; r < 2; r++) {                        // two rails
                float y = 0.4f + r * 0.38f;
                float o[3] = { hx, y + 0.1f, hz }, U[3] = { ux, 0, uz }, V[3] = { 0, -0.1f, 0 };
                c3pFace(TEX_PLANK, o, U, V, 0, 0.06f, w * 0.6f, 0, 0.8f, 0);
            }
            for (int k = 0; k < 2; k++) {                        // stiles at both ends
                float t = k ? 0.94f : 0.06f;
                float o[3] = { hx + ux * (t - 0.04f), 0.92f, hz + uz * (t - 0.04f) }, U[3] = { ux * 0.08f, 0, uz * 0.08f }, V[3] = { 0, -0.82f, 0 };
                c3pFace(TEX_PLANK, o, U, V, 0, 0.5f, 0.05f, 0, 0.72f, 0);
            }
            float p[4][3] = { { hx + ux * 0.08f, 0.82f, hz + uz * 0.08f }, { hx + ux * 0.08f, 0.72f, hz + uz * 0.08f },
                              { hx + ux * 0.92f, 0.4f, hz + uz * 0.92f }, { hx + ux * 0.92f, 0.5f, hz + uz * 0.92f } };   // diagonal brace
            float uv[4][2] = { { 0, 0.06f }, { 0, 0 }, { w * 0.6f, 0 }, { w * 0.6f, 0.06f } };
            c3pQuadTint(TEX_PLANK, p, uv, 0.75f, NULL, 0);
        }
        // doghouse
        float hx0 = PEN_X0 + 0.2f, hx1 = PEN_X0 + 1.3f, hz0 = PEN_Z0 + 0.3f, hz1 = PEN_Z0 + 1.4f;
        tbox(TEX_PLANK, hx0, 0, hz0, hx1, 0.8f, hz1, 0.8f);
        float rp1[4][3] = { { hx0 - 0.1f, 0.78f, hz0 - 0.1f }, { hx0 - 0.1f, 0.78f, hz1 + 0.1f }, { (hx0 + hx1) / 2, 1.3f, hz1 + 0.1f }, { (hx0 + hx1) / 2, 1.3f, hz0 - 0.1f } };
        float rp2[4][3] = { { hx1 + 0.1f, 0.78f, hz0 - 0.1f }, { hx1 + 0.1f, 0.78f, hz1 + 0.1f }, { (hx0 + hx1) / 2, 1.3f, hz1 + 0.1f }, { (hx0 + hx1) / 2, 1.3f, hz0 - 0.1f } };
        cquad(rp1, 180, 60, 50, 0.8f, 0);
        cquad(rp2, 180, 60, 50, 0.95f, 0);
        float tri[4][3] = { { hx0, 0.8f, hz1 + 0.005f }, { hx1, 0.8f, hz1 + 0.005f }, { (hx0 + hx1) / 2, 1.28f, hz1 + 0.005f }, { (hx0 + hx1) / 2, 1.28f, hz1 + 0.005f } };
        cquad(tri, 150, 105, 62, 0.75f, 0);
        float door[3] = { hx1 + 0.005f, 0.55f, (hz0 + hz1) / 2 + 0.25f }, dU[3] = { 0, 0, -0.5f }, dV[3] = { 0, -0.55f, 0 };
        crect(door, dU, dV, 30, 22, 18, 1.0f);
        // hay bale and water trough
        cbox(PEN_X0 + 0.25f, 0, PEN_Z1 - 1.2f, PEN_X0 + 1.15f, 0.55f, PEN_Z1 - 0.3f, 222, 192, 100);
        cbox(PEN_X0 + 0.24f, 0.24f, PEN_Z1 - 1.21f, PEN_X0 + 1.16f, 0.3f, PEN_Z1 - 0.29f, 150, 110, 60);
        tbox(TEX_DARKWOOD, PEN_X1 - 1.2f, 0, PEN_Z1 - 0.7f, PEN_X1 - 0.2f, 0.35f, PEN_Z1 - 0.25f, 0.8f);
        float wo[3] = { PEN_X1 - 1.15f, 0.36f, PEN_Z1 - 0.65f }, wU[3] = { 0.9f, 0, 0 }, wV[3] = { 0, 0, 0.35f };
        crect(wo, wU, wV, 90, 150, 220, 1.0f);
        cbox(PEN_X1 - 0.9f, 0, PEN_Z0 + 0.5f, PEN_X1 - 0.5f, 0.12f, PEN_Z0 + 0.9f, 170, 60, 60);    // food bowl
    }
    // pets wandering in the pen: the same voxel pets that follow you (actors3d.c)
    {
        float eye[3];
        c3pCamera(eye, NULL, NULL);
        // from the plaza the pen is ~25 units off, mostly behind the Shop and the alley walls, and
        // five full voxel pets cost as much CPU as the rest of the Pet Corner together: only
        // animate and draw them once you're close enough to see them properly
        float pdx = eye[0] - (PEN_X0 + PEN_X1) * 0.5f, pdz = eye[2] - (PEN_Z0 + PEN_Z1) * 0.5f;
        float penD = c3Detail == C3_DETAIL_LOW ? 9.0f : c3Detail == C3_DETAIL_MED ? 12.0f : PEN_PETS_DIST;   // Graphics detail
        bool penNear = pdx * pdx + pdz * pdz < penD * penD;
        for (int i = 0; i < penN && penNear; i++) {
            int pet = penFirst + i;
            if (pet == s->pets[0] || pet == s->pets[1]) continue;    // out with you (or walking out to you, below)
            bool flies = actors3dPetFlies(pet);
            float y = flies ? 0.75f : 0.0f, L[3];
            c3pLight(pen[i].x, y + 0.3f, pen[i].z, 1.0f, L);
            bool moving = pen[i].wait <= 0 || fabsf(pen[i].tx - pen[i].x) + fabsf(pen[i].tz - pen[i].z) > 0.05f;
            actors3dDrawPet(pet, pen[i].x, y, pen[i].z, pen[i].yaw, moving ? pen[i].walk + 0.001f : 0.0f, 0, s->frame, ACC_NONE, -1, 0, L, eye);
        }
        if (adopt.phase != AD_NONE && adopt.phase != AD_ARRIVED) {   // the pet you just adopted, on its way out to you
            float L[3];
            c3pLight(adopt.x, adopt.y + 0.3f, adopt.z, 1.0f, L);
            for (int k = 0; k < 3; k++) if (L[k] < 0.32f) L[k] = 0.32f;
            float hop = adopt.hop > 0 ? 0.3f * sinf((1.0f - adopt.hop / 22.0f) * (float)M_PI) : 0.0f;
            actors3dDrawPet(adopt.pet, adopt.x, adopt.y + hop, adopt.z, adopt.yaw, adopt.walk + 0.001f, 0, s->frame, ACC_NONE, -1, 0, L, eye);
        }
    }
    // Willow's stall: crate seat, table, sign arch, lantern
    tbox(TEX_PLANK, WILLOW_X - 0.36f, 0, ALLEY_Z - 0.4f, WILLOW_X + 0.36f, 0.57f, ALLEY_Z + 0.4f, 1.2f);
    cbox(WILLOW_X - 0.37f, 0.25f, ALLEY_Z - 0.41f, WILLOW_X + 0.37f, 0.31f, ALLEY_Z + 0.41f, 110, 76, 44);
    drawWillow(WILLOW_X - 0.05f, ALLEY_Z, -(float)M_PI * 0.5f);
    tbox(TEX_PLANK, -18.65f, 0, ALLEY_Z - 0.75f, -17.95f, 0.72f, ALLEY_Z + 0.75f, 1.0f);
    tbox(TEX_DARKWOOD, -18.72f, 0.72f, ALLEY_Z - 0.82f, -17.88f, 0.8f, ALLEY_Z + 0.82f, 0.8f);
    // treat jar and a little bell on the table
    cbox(-18.45f, 0.8f, ALLEY_Z + 0.3f, -18.2f, 1.08f, ALLEY_Z + 0.55f, 200, 225, 240);
    cbox(-18.42f, 0.84f, ALLEY_Z + 0.33f, -18.23f, 1.0f, ALLEY_Z + 0.52f, 196, 130, 70);
    cbox(-18.47f, 1.08f, ALLEY_Z + 0.28f, -18.18f, 1.13f, ALLEY_Z + 0.57f, 170, 60, 60);
    cbox(-18.4f, 0.8f, ALLEY_Z - 0.45f, -18.25f, 0.92f, ALLEY_Z - 0.3f, 236, 196, 84);
    // sign arch
    tbox(TEX_DARKWOOD, -19.9f, 0, ALLEY_Z - 1.45f, -19.7f, 2.75f, ALLEY_Z - 1.25f, 0.6f);
    tbox(TEX_DARKWOOD, -19.9f, 0, ALLEY_Z + 1.25f, -19.7f, 2.75f, ALLEY_Z + 1.45f, 0.6f);
    tbox(TEX_DARKWOOD, -19.92f, 2.75f, ALLEY_Z - 1.6f, -19.68f, 2.92f, ALLEY_Z + 1.6f, 0.6f);
    {
        float o[3] = { -19.66f, 2.68f, ALLEY_Z + 1.2f }, U[3] = { 0, 0, -2.4f }, V[3] = { 0, -0.6f, 0 };
        boardFace(SIGN_PETS, o, U, V, 0.45f, false);
    }
    // lantern post (lit at night)
    tbox(TEX_DARKWOOD, -18.28f, 0, ALLEY_Z + 1.72f, -18.12f, 2.0f, ALLEY_Z + 1.88f, 0.6f);
    cbox(-18.28f, 1.95f, ALLEY_Z + 1.5f, -18.12f, 2.02f, ALLEY_Z + 1.88f, 70, 46, 30);
    lanternGlow(-18.2f, 1.8f, ALLEY_Z + 1.5f, 0.38f, s->night);
}

// ===================================================================
//  Town: the traveling merchant's wagon (chase #27: a real 3D build, not flat art)
//  A purple caravan wagon on four spoked wheels with a striped canvas roof, an open
//  counter window full of glowing potions, a hanging lantern, crates, a rug, and the
//  hooded merchant beside it. When the merchant is away: a cold campfire and a signpost.
//  Faces west (the plaza); the counter is on the west side.
// ===================================================================

bool places3dWagonSolid(bool here, float x, float z) {
    if (here) return x >= 16.8f && x <= 19.75f && z >= 26.9f && z <= 33.45f;
    return x >= 16.7f && x <= 18.75f && z >= 28.3f && z <= 30.95f;          // signpost + fire ring
}

// A spoked wheel in the plane x = wx (both sides drawn; no culling), axle at (wy, wz)
static void wagonWheel(float wx, float wy, float wz, float r) {
    const int N = 12;
    float rimIn = r - 0.08f;
    for (int i = 0; i < N; i++) {
        float a0 = i * 2 * (float)M_PI / N, a1 = (i + 1) * 2 * (float)M_PI / N;
        float c0 = cosf(a0), s0 = sinf(a0), c1 = cosf(a1), s1 = sinf(a1);
        for (int side = -1; side <= 1; side += 2) {           // the rim's two faces
            float x = wx + side * 0.05f;
            float p[4][3] = { { x, wy + s0 * r, wz + c0 * r }, { x, wy + s1 * r, wz + c1 * r },
                              { x, wy + s1 * rimIn, wz + c1 * rimIn }, { x, wy + s0 * rimIn, wz + c0 * rimIn } };
            cquad(p, 92, 60, 36, 0.8f, 0);
        }
        float t[4][3] = { { wx - 0.05f, wy + s0 * r, wz + c0 * r }, { wx + 0.05f, wy + s0 * r, wz + c0 * r },
                          { wx + 0.05f, wy + s1 * r, wz + c1 * r }, { wx - 0.05f, wy + s1 * r, wz + c1 * r } };   // tread
        cquad(t, 58, 52, 50, 0.9f, 0);                         // an iron tyre
    }
    for (int i = 0; i < 6; i++) {                              // spokes
        float a = i * (float)M_PI / 3 + 0.26f, c = cosf(a), sn = sinf(a), w = 0.035f;
        float p[4][3] = { { wx, wy + sn * 0.08f - c * w, wz + c * 0.08f + sn * w }, { wx, wy + sn * rimIn - c * w, wz + c * rimIn + sn * w },
                          { wx, wy + sn * rimIn + c * w, wz + c * rimIn - sn * w }, { wx, wy + sn * 0.08f + c * w, wz + c * 0.08f - sn * w } };
        cquad(p, 150, 108, 62, 0.85f, 0);
    }
    cbox(wx - 0.09f, wy - 0.09f, wz - 0.09f, wx + 0.09f, wy + 0.09f, wz + 0.09f, 230, 190, 90);   // brass hub
}

// The striped canvas roof: an arch over the body, gold and purple stripes running across
static void wagonRoof(void) {
    const int N = 8;
    float cx = (WAG_X0 + WAG_X1) * 0.5f, hw = (WAG_X1 - WAG_X0) * 0.5f + 0.12f, h = 0.78f;
    const int STR = 6;                                         // stripes along the wagon
    float zs = WAG_Z0 - 0.15f, ze = WAG_Z1 + 0.15f, dz = (ze - zs) / STR;
    for (int k = 0; k < STR; k++) {
        bool gold = k & 1;
        int r = gold ? 236 : 96, g = gold ? 196 : 52, b = gold ? 90 : 150;
        float z0 = zs + k * dz, z1 = z0 + dz;
        for (int i = 0; i < N; i++) {
            float a0 = i * (float)M_PI / N, a1 = (i + 1) * (float)M_PI / N;
            float x0 = cx + cosf(a0) * hw, y0 = WAG_Y1 + sinf(a0) * h, x1 = cx + cosf(a1) * hw, y1 = WAG_Y1 + sinf(a1) * h;
            float p[4][3] = { { x0, y0, z0 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y0, z1 } };
            float sh = 0.62f + 0.38f * sinf((a0 + a1) * 0.5f) + (cosf((a0 + a1) * 0.5f) < 0 ? 0.05f : -0.08f);
            cquad(p, r, g, b, sh, 0);
        }
    }
    for (int e = 0; e < 2; e++) {                              // the two ends: canvas fans
        float z = e ? ze : zs;
        for (int i = 0; i < N; i++) {
            float a0 = i * (float)M_PI / N, a1 = (i + 1) * (float)M_PI / N;
            float p[4][3] = { { cx, WAG_Y1, z }, { cx + cosf(a0) * hw, WAG_Y1 + sinf(a0) * h, z },
                              { cx + cosf(a1) * hw, WAG_Y1 + sinf(a1) * h, z }, { cx, WAG_Y1, z } };
            cquad(p, 104, 58, 158, 0.75f, 0);
        }
        for (int i = 0; i <= N; i++) {                          // a wooden hoop around the end
            float a = i * (float)M_PI / N;
            float x = cx + cosf(a) * (hw + 0.02f), y = WAG_Y1 + sinf(a) * (h + 0.02f);
            cbox(x - 0.05f, y - 0.05f, z - 0.04f, x + 0.05f, y + 0.05f, z + 0.04f, 110, 72, 40);
        }
    }
    // gold fringe along the west eave, swaying a little
    for (int i = 0; i < 16; i++) {
        float z = zs + 0.15f + i * (ze - zs - 0.3f) / 15.0f;
        float sw = 0.02f * sinf(frameNow * 0.05f + i * 0.9f);
        float o[3] = { cx - hw - 0.01f + sw, WAG_Y1 + 0.02f, z - 0.05f }, U[3] = { 0, 0, 0.1f }, V[3] = { 0, -0.16f, 0 };
        crect(o, U, V, 236, 196, 90, 0.9f);
    }
}

static void drawMerchant(const C3State* s) {
    float light[3];
    c3pLight(MERCH_X, 1.2f, MERCH_Z, 1.0f, light);
    for (int i = 0; i < 3; i++) if (light[i] < 0.45f) light[i] = 0.45f;   // the lantern lights him up
    float yaw = (float)M_PI * 0.5f;                            // faces west (-x)
    float bob = ((frameNow / 40) & 1) ? 0.25f : 0.0f;
    VoxXf b, p;
    baseXf(&b, MERCH_X, 0, MERCH_Z, yaw);
    voxXfTrans(&b, 0, bob, 0);
    drawPart(MC_BODY, &b, light);
    for (int k = 0; k < 2; k++) {
        p = b;
        voxXfTrans(&p, k ? -7.0f : 7.0f, 15.5f, 0.0f);
        float pitch = -0.1f + 0.05f * sinf(frameNow * 0.04f + k), roll = k ? -0.18f : 0.18f;
        if (k == 1 && merchWave > 0) { pitch = -2.6f; roll = -0.35f * sinf(frameNow * 0.35f); }
        else if (k == 0) { pitch = -0.45f + 0.08f * sinf(frameNow * 0.06f); roll = 0.3f; }   // hand on his belly
        voxXfRotZ(&p, roll);
        voxXfRotX(&p, pitch);
        drawPart(k ? MC_ARM_R : MC_ARM_L, &p, light);
    }
    p = b;
    voxXfTrans(&p, 0, 16, 0.0f);
    voxXfRotY(&p, merchHeadYaw);
    voxXfRotZ(&p, 0.05f * sinf(frameNow * 0.03f));          // a jolly little head tilt
    drawPart(MC_HEAD, &p, light);
    if (s->night) {                                         // the potions in his satchel glow at night
        float gc[3] = { 0.22f, 0.3f, 0.35f };
        c3pSprite(MT_GLOW, MERCH_X, (bob + 10) * VS, MERCH_Z - 7 * VS, 0.35f, gc);
    }
    (void)s;
}

static void buildWagon(const C3State* s) {
    if (!s->merchantHere) {                                    // away: a cold campfire and a signpost
        float fx = 18.0f, fz = 29.6f;
        for (int i = 0; i < 9; i++) {                          // ring of stones
            float a = i * 2 * (float)M_PI / 9;
            float x = fx + cosf(a) * 0.55f, z = fz + sinf(a) * 0.55f, r = 0.11f + 0.03f * (i % 3);
            cbox(x - r, 0, z - r, x + r, r * 1.3f, z + r, 118, 118, 126);
        }
        float o[3] = { fx - 0.4f, 0.02f, fz - 0.4f }, U[3] = { 0.8f, 0, 0 }, V[3] = { 0, 0, 0.8f };
        crect(o, U, V, 60, 56, 58, 1.0f);                      // ashes
        cbox(fx - 0.35f, 0.02f, fz - 0.06f, fx + 0.3f, 0.12f, fz + 0.06f, 70, 44, 28);   // charred logs
        cbox(fx - 0.06f, 0.02f, fz - 0.3f, fx + 0.06f, 0.14f, fz + 0.35f, 58, 38, 24);
        // signpost: "back tonight" board with a little potion painted on it
        tbox(TEX_DARKWOOD, 16.92f, 0, 28.55f, 17.06f, 1.75f, 28.69f, 0.6f);
        tbox(TEX_PLANK, 16.85f, 1.25f, 28.0f, 16.92f, 1.7f, 29.25f, 1.0f);
        float po[3] = { 16.845f, 1.62f, 28.2f }, pU[3] = { 0, 0, 0.18f }, pV[3] = { 0, -0.26f, 0 };
        crect(po, pU, pV, 170, 90, 200, 1.0f);
        for (int r = 0; r < 3; r++) {                          // "writing"
            float wo[3] = { 16.845f, 1.6f - r * 0.1f, 28.5f }, wU[3] = { 0, 0, 0.6f - r * 0.15f }, wV[3] = { 0, -0.03f, 0 };
            crect(wo, wU, wV, 80, 60, 40, 1.0f);
        }
        return;
    }
    const float wheelR = 0.56f, axleY = wheelR + 0.01f;
    // under-frame, axles, wheels
    tbox(TEX_DARKWOOD, WAG_X0 + 0.15f, axleY + 0.08f, WAG_Z0 + 0.2f, WAG_X1 - 0.15f, WAG_Y0, WAG_Z1 - 0.2f, 0.8f);
    static const float WZ[2] = { 28.45f, 31.55f };
    for (int k = 0; k < 2; k++) {
        cbox(WAG_X0 - 0.2f, axleY - 0.05f, WZ[k] - 0.05f, WAG_X1 + 0.2f, axleY + 0.05f, WZ[k] + 0.05f, 60, 44, 30);
        wagonWheel(WAG_X0 - 0.18f, axleY, WZ[k], wheelR);
        wagonWheel(WAG_X1 + 0.18f, axleY, WZ[k], wheelR);
    }
    // the body: purple panels, a darker skirt, gold trim, the counter window on the west side
    float bx0 = WAG_X0, bx1 = WAG_X1;
    cbox(bx0, WAG_Y0, WAG_Z0, bx1, WAG_Y0 + 0.16f, WAG_Z1, 90, 50, 80);                    // skirt
    cbox(bx0 + 0.04f, WAG_Y0 + 0.16f, WAG_Z0, bx1, WAG_Y1, WAG_Z1, 128, 70, 110);          // east half + ends
    // west wall around the window (left, right, below, above)
    cbox(bx0, WAG_Y0 + 0.16f, WAG_Z0, bx0 + 0.06f, WAG_Y1, WAG_WIN_Z0, 128, 70, 110);
    cbox(bx0, WAG_Y0 + 0.16f, WAG_WIN_Z1, bx0 + 0.06f, WAG_Y1, WAG_Z1, 128, 70, 110);
    cbox(bx0, WAG_Y0 + 0.16f, WAG_WIN_Z0, bx0 + 0.06f, 1.15f, WAG_WIN_Z1, 128, 70, 110);
    cbox(bx0, 1.78f, WAG_WIN_Z0, bx0 + 0.06f, WAG_Y1, WAG_WIN_Z1, 128, 70, 110);
    {   // inside the window: a dark back wall and a shelf of potions
        float o[3] = { bx0 + 0.5f, 1.78f, WAG_WIN_Z0 }, U[3] = { 0, 0, WAG_WIN_Z1 - WAG_WIN_Z0 }, V[3] = { 0, -0.63f, 0 };
        crect(o, U, V, 40, 22, 40, 0.7f);
        float so[3] = { bx0 + 0.06f, 1.16f, WAG_WIN_Z0 }, sU[3] = { 0, 0, WAG_WIN_Z1 - WAG_WIN_Z0 }, sV[3] = { 0.44f, 0, 0 };
        crect(so, sU, sV, 70, 40, 60, 0.6f);                   // window floor
        for (int side = 0; side < 2; side++) {                 // window jambs (inside faces)
            float z = side ? WAG_WIN_Z1 : WAG_WIN_Z0;
            float jo[3] = { bx0 + 0.06f, 1.78f, z }, jU[3] = { 0.44f, 0, 0 }, jV[3] = { 0, -0.62f, 0 };
            crect(jo, jU, jV, 60, 34, 56, 0.55f);
        }
        float to[3] = { bx0 + 0.06f, 1.78f, WAG_WIN_Z0 }, tU[3] = { 0, 0, WAG_WIN_Z1 - WAG_WIN_Z0 }, tV[3] = { 0.44f, 0, 0 };
        crect(to, tU, tV, 50, 28, 48, 0.5f);                   // window top
        cbox(bx0 + 0.25f, 1.42f, WAG_WIN_Z0, bx0 + 0.5f, 1.46f, WAG_WIN_Z1, 150, 104, 60);   // back shelf
    }
    // gold trim: corner posts and pinstripes
    for (int k = 0; k < 5; k++) {
        float z = WAG_Z0 + k * (WAG_Z1 - WAG_Z0) / 4;
        if (z > WAG_WIN_Z0 - 0.05f && z < WAG_WIN_Z1 + 0.05f) continue;
        cbox(bx0 - 0.02f, WAG_Y0 + 0.16f, z - 0.04f, bx0 + 0.02f, WAG_Y1, z + 0.04f, 230, 190, 90);
        cbox(bx1 - 0.02f, WAG_Y0 + 0.16f, z - 0.04f, bx1 + 0.02f, WAG_Y1, z + 0.04f, 230, 190, 90);
    }
    cbox(bx0 - 0.02f, WAG_Y1 - 0.06f, WAG_Z0, bx0 + 0.02f, WAG_Y1, WAG_Z1, 230, 190, 90);
    cbox(bx1 - 0.02f, WAG_Y1 - 0.06f, WAG_Z0, bx1 + 0.02f, WAG_Y1, WAG_Z1, 230, 190, 90);
    cbox(bx0 - 0.03f, WAG_Y0 + 0.14f, WAG_Z0, bx0 + 0.01f, WAG_Y0 + 0.2f, WAG_Z1, 230, 190, 90);
    // window frame + the counter board folded down on chains
    cbox(bx0 - 0.04f, 1.78f, WAG_WIN_Z0 - 0.06f, bx0 + 0.02f, 1.84f, WAG_WIN_Z1 + 0.06f, 230, 190, 90);
    tbox(TEX_PLANK, bx0 - 0.5f, 1.1f, WAG_WIN_Z0 - 0.05f, bx0 + 0.02f, 1.17f, WAG_WIN_Z1 + 0.05f, 1.2f);
    for (int k = 0; k < 2; k++) {
        float z = k ? WAG_WIN_Z1 : WAG_WIN_Z0;
        float p[4][3] = { { bx0, 1.8f, z }, { bx0, 1.77f, z }, { bx0 - 0.48f, 1.16f, z }, { bx0 - 0.48f, 1.19f, z } };
        cquad(p, 70, 66, 70, 0.9f, 0);
    }
    // potions on the counter and the shelf: bobbing glints, glowing at night
    static const unsigned char POT[6][3] = { { 255, 210, 60 }, { 120, 230, 255 }, { 120, 255, 140 }, { 255, 110, 200 }, { 255, 150, 60 }, { 180, 120, 255 } };
    for (int i = 0; i < 10; i++) {
        bool shelf = i >= 6;
        int c = shelf ? (i * 2) % 6 : i;
        float z = shelf ? WAG_WIN_Z0 + 0.5f + (i - 6) * 0.65f : WAG_WIN_Z0 + 0.3f + i * 0.48f;
        float x = shelf ? bx0 + 0.38f : bx0 - 0.25f, y = shelf ? 1.46f : 1.17f;
        float w = 0.07f + 0.015f * (i % 2), hgt = 0.16f + 0.05f * (i % 3);
        float pulse = 0.75f + 0.25f * sinf(frameNow * 0.06f + i * 1.7f);
        float rgb[3] = { POT[c][0] / 255.0f * pulse, POT[c][1] / 255.0f * pulse, POT[c][2] / 255.0f * pulse };
        float o[3] = { x - w, y + hgt, z - w }, U[3] = { 0, 0, w * 2 }, V[3] = { 0, -hgt, 0 };
        crectGlow(o, U, V, rgb[0], rgb[1], rgb[2]);            // the bottle's front, lit from within
        float o2[3] = { x - w, y + hgt, z + w }, U2[3] = { w * 2, 0, 0 };
        crectGlow(o2, U2, V, rgb[0] * 0.75f, rgb[1] * 0.75f, rgb[2] * 0.75f);
        float o3[3] = { x + w, y + hgt, z - w };
        crectGlow(o3, U, V, rgb[0] * 0.75f, rgb[1] * 0.75f, rgb[2] * 0.75f);
        float o4[3] = { x - w, y + hgt, z - w }, U4[3] = { w * 2, 0, 0 };
        crectGlow(o4, U4, V, rgb[0] * 0.75f, rgb[1] * 0.75f, rgb[2] * 0.75f);
        cbox(x - w * 0.5f, y + hgt, z - w * 0.5f, x + w * 0.5f, y + hgt + 0.06f, z + w * 0.5f, 200, 190, 170);   // cork
        if (s->night) { float gc[3] = { rgb[0] * 0.22f, rgb[1] * 0.22f, rgb[2] * 0.22f }; c3pSprite(MT_GLOW, x, y + hgt * 0.5f, z, 0.45f, gc); }
    }
    wagonRoof();
    // steps at the back door, the shafts out front
    tbox(TEX_PLANK, 18.0f, 0.38f, WAG_Z0 - 0.35f, 18.8f, 0.45f, WAG_Z0, 1.0f);
    float dO[3] = { 18.05f, 1.75f, WAG_Z0 - 0.005f }, dU[3] = { 0.7f, 0, 0 }, dV[3] = { 0, -0.95f, 0 };
    crect(dO, dU, dV, 92, 50, 80, 0.75f);                      // back door
    cbox(18.6f, 1.2f, WAG_Z0 - 0.03f, 18.68f, 1.28f, WAG_Z0, 230, 190, 90);
    for (int k = 0; k < 2; k++) {
        float x = k ? 18.75f : 17.98f;
        float p[4][3] = { { x, 0.86f, WAG_Z1 }, { x + 0.07f, 0.86f, WAG_Z1 }, { x + 0.07f, 0.3f, 33.35f }, { x, 0.3f, 33.35f } };
        cquad(p, 110, 72, 40, 0.85f, 0);
        float q[4][3] = { { x, 0.79f, WAG_Z1 }, { x, 0.86f, WAG_Z1 }, { x, 0.3f, 33.35f }, { x, 0.23f, 33.35f } };
        cquad(q, 92, 60, 34, 0.7f, 0);
    }
    // lantern on a crooked pole at the front corner, lit at night
    tbox(TEX_DARKWOOD, 17.08f, 0, 32.55f, 17.2f, 2.45f, 32.67f, 0.6f);
    cbox(17.14f, 2.38f, 32.4f, 17.2f, 2.45f, 32.67f, 60, 46, 40);
    lanternGlow(17.14f, 2.18f, 32.42f, 0.4f, true);
    float sway = 0.04f * sinf(frameNow * 0.05f);
    (void)sway;
    // crates and a barrel by the wagon, a rug in front of the counter
    tbox(TEX_PLANK, 18.55f, 0, 32.65f, 19.2f, 0.62f, 33.3f, 1.4f);
    tbox(TEX_PLANK, 18.7f, 0.62f, 32.75f, 19.15f, 1.02f, 33.2f, 1.6f);
    {
        const int N = 8;
        float bx = 17.25f, bz = 27.2f, r = 0.28f;
        for (int i = 0; i < N; i++) {
            float a0 = i * 2 * (float)M_PI / N, a1 = (i + 1) * 2 * (float)M_PI / N;
            float p[4][3] = { { bx + cosf(a0) * r, 0.75f, bz + sinf(a0) * r }, { bx + cosf(a1) * r, 0.75f, bz + sinf(a1) * r },
                              { bx + cosf(a1) * r, 0.0f, bz + sinf(a1) * r }, { bx + cosf(a0) * r, 0.0f, bz + sinf(a0) * r } };
            cquad(p, 120, 80, 46, 0.65f + 0.3f * cosf((a0 + a1) * 0.5f + 2.6f), 0);
            float t[4][3] = { { bx, 0.75f, bz }, { bx + cosf(a0) * r, 0.75f, bz + sinf(a0) * r }, { bx + cosf(a1) * r, 0.75f, bz + sinf(a1) * r }, { bx, 0.75f, bz } };
            cquad(t, 140, 96, 56, 1.0f, 0);
        }
        cbox(bx - r - 0.01f, 0.15f, bz - r - 0.01f, bx + r + 0.01f, 0.2f, bz + r + 0.01f, 70, 66, 70);
        cbox(bx - r - 0.01f, 0.55f, bz - r - 0.01f, bx + r + 0.01f, 0.6f, bz + r + 0.01f, 70, 66, 70);
    }
    {
        float o[3] = { 15.75f, 0.02f, WAG_WIN_Z0 + 0.1f }, U[3] = { 0, 0, WAG_WIN_Z1 - WAG_WIN_Z0 - 0.2f }, V[3] = { 1.15f, 0, 0 };
        crect(o, U, V, 236, 196, 90, 1.0f);
        float o2[3] = { 15.83f, 0.025f, WAG_WIN_Z0 + 0.18f }, U2[3] = { 0, 0, WAG_WIN_Z1 - WAG_WIN_Z0 - 0.36f }, V2[3] = { 0.99f, 0, 0 };
        crect(o2, U2, V2, 110, 50, 120, 1.0f);
    }
    drawMerchant(s);
    // a twinkle over the roof so the wagon is easy to spot from the plaza
    int tw = frameNow % 80;
    if (tw < 40) {
        float a = (tw < 20 ? tw : 40 - tw) / 20.0f;
        float c[3] = { 1.0f * a, 0.94f * a, 0.62f * a };
        c3pSprite(MT_SPARK, 18.4f, 3.05f, 30.0f, 0.35f, c);
    }
}

void places3dBuildTown(const C3State* s) { places3dBuildTownPart(s, 0); }
// part 1: what never moves (the Wardrobe: baked into the static town layer), 2: the rest, 0: all
void places3dBuildTownPart(const C3State* s, int part) {
    float eye[3];
    c3pCamera(eye, NULL, NULL);
    voxFrame(eye);
    if (!modelsBuilt) buildModels();
    if (part == 1) { buildWardrobe(s); shops3dBuildOutside(s, 1); return; }
    // Stats Board: the chalkboard (art x 4..96, y 118..162); Quest Board: the cork (x 10..100, y 120..164)
    boardOnFacade(FAC_STATS, FAC_STATS, BOARD_STATS, 4, 118, 96, 162);
    boardOnFacade(s->questReady ? FAC_QUEST_READY : FAC_QUEST, FAC_QUEST, BOARD_QUEST, 10, 120, 100, 164);
    float dw = (eye[0] - WARD_X) * (eye[0] - WARD_X) + (eye[2] - WARD_Z) * (eye[2] - WARD_Z);
    if (part == 0 && dw < 60.0f * 60.0f) buildWardrobe(s);
    if (part == 0) shops3dBuildOutside(s, 1);
    shops3dBuildOutside(s, 2);                                      // fire, snowfall, spores, orbiting crystals
    float dp = (eye[0] - WILLOW_X) * (eye[0] - WILLOW_X) + (eye[2] - ALLEY_Z) * (eye[2] - ALLEY_Z);
    if (dp < 60.0f * 60.0f) buildPetCorner(s);
    float dm = (eye[0] - 18.4f) * (eye[0] - 18.4f) + (eye[2] - 30.0f) * (eye[2] - 30.0f);
    if (dm < 60.0f * 60.0f) buildWagon(s);
    // the traveler strolls everywhere in the plaza, so her cull radius is generous (V1.7 idea 5)
    float dv = (eye[0] - vis.x) * (eye[0] - vis.x) + (eye[2] - vis.z) * (eye[2] - vis.z);
    if (!s->room && visInit && dv < 80.0f * 80.0f) drawVisitor();
}

// ===================================================================
//  The Shop room
// ===================================================================
static const C3State* RS;                  // state of the frame being built
static int  shopPicks = 5, shopTier = 1;  // rack slots + 1, owned bit mask (bit i = shopPickRgb[i])
static bool shopDrills;
static int  shopWorld;                     // the world whose Shop this is (0 Haven = Barnaby's)
static unsigned char shopPickRgb[8][3] = { { 150, 110, 60 }, { 215, 120, 50 }, { 210, 20, 20 }, { 90, 225, 235 }, { 200, 40, 160 }, { 110, 170, 255 }, { 240, 240, 255 } };

static int  shopFirstTool = -1, shopHeldTool = -1;   // main.c PICKS ids: the rack's first tool, the one you hold
void places3dSetShopTools(int firstTool, int heldTool) { shopFirstTool = firstTool; shopHeldTool = heldTool; }
int places3dRackSlot(void) {
    int n = shopPicks - 1;
    if (n <= 1) return 0;
    int i = (int)floorf((c3p.z - RACK_Z0) / (RACK_ZLEN / (n - 1)) + 0.5f);
    return i < 0 ? 0 : i >= n ? n - 1 : i;
}
void places3dSetShopInfo(int numPicks, const unsigned char (*rgb)[3], int ownedMask, bool drills) {
    if (numPicks > 8) numPicks = 8;
    shopPicks = numPicks;
    shopTier = ownedMask;
    shopDrills = drills;
    for (int i = 0; i < numPicks; i++) memcpy(shopPickRgb[i], rgb[i], 3);
}

static const float LANT[3][3] = { { -2.6f, 2.75f, 298.6f }, { 2.6f, 2.75f, 298.6f }, { 0.0f, 2.75f, 299.7f } };   // the middle one hangs by the door, clear of the big sign
static void shopLight(float x, float y, float z, float shade, float out[3]) {
    if (shopWorld > 0) { shops3dLight(shopWorld, RS, x, y, z, shade, out); return; }
    float day = RS ? (RS->outside[0] + RS->outside[1] + RS->outside[2]) / 3.0f : 1.0f;
    float l[3] = { 0.26f + 0.14f * day, 0.22f + 0.12f * day, 0.19f + 0.1f * day };
    for (int i = 0; i < 3; i++) {
        float dx = x - LANT[i][0], dy = y - LANT[i][1], dz = z - LANT[i][2];
        float a = 1.0f - (dx * dx + dy * dy + dz * dz) / 16.0f;
        if (a > 0) { a *= 0.75f; l[0] += a; l[1] += a * 0.78f; l[2] += a * 0.5f; }
    }
    for (int k = 0; k < 2; k++) {                              // daylight through the side windows
        float wx = k ? SHOP_HX : -SHOP_HX, dx = x - wx, dy = y - 2.0f, dz = z - 298.4f;
        float a = (1.0f - (dx * dx + dy * dy + dz * dz) / 12.0f) * day;
        if (a > 0) { a *= 0.5f; l[0] += a * 0.9f; l[1] += a * 0.95f; l[2] += a; }
    }
    for (int i = 0; i < 3; i++) { float v = l[i] * shade; out[i] = v > 1.25f ? 1.25f : v; }
}
static bool shopSolid(const C3State* s, float x, float z) {
    (void)s;
    if (x < -SHOP_HX + 0.02f || x > SHOP_HX - 0.02f || z < SHOP_Z0 + 0.02f || z > SHOP_Z1 - 0.02f) return true;
    if (fabsf(x) < COUNTER_HX + 0.12f && z < COUNTER_Z1 + 0.1f) return true;      // the counter (and behind it)
    if (x < -SHOP_HX + 0.95f && z < 296.5f) return true;                          // barrels
    if (x < -SHOP_HX + 1.15f && z > 297.6f && z < 299.4f) return true;            // mine cart
    if (x < -SHOP_HX + 1.0f && z > 300.4f) return true;                           // crates
    if (x > SHOP_HX - 0.35f && z > 295.8f && z < 300.2f) return true;             // pickaxe rack
    if (x > SHOP_HX - 1.0f && z < 295.4f) return true;                            // tall shelf
    return false;
}
static bool shopCamSolid(const C3State* s, float x, float y, float z) {
    (void)s;
    if (y < 0.1f || y > SHOP_H - 0.15f) return true;
    if (fabsf(x) > SHOP_HX - 0.15f || z < SHOP_Z0 + 0.15f || z > SHOP_Z1 - 0.15f) return true;
    if (fabsf(x) < COUNTER_HX + 0.1f && z < COUNTER_Z1 + 0.05f && y < 1.15f) return true;
    return false;
}

// plaster wall split into small tiles so the lantern light falls smoothly
static void plaster(const float o[3], const float U[3], const float V[3], float shade) {
    float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]);
    int nu = (int)ceilf(lu / 1.0f);
    if (nu < 1) nu = 1;
    for (int i = 0; i < nu; i++) {
        float so[3], su[3];
        for (int k = 0; k < 3; k++) { su[k] = U[k] / nu; so[k] = o[k] + su[k] * i; }
        float sv[3] = { V[0] * 0.5f, V[1] * 0.5f, V[2] * 0.5f };
        crect(so, su, sv, 228, 214, 186, shade);
        float so2[3] = { so[0] + sv[0], so[1] + sv[1], so[2] + sv[2] };
        crect(so2, su, sv, 228, 214, 186, shade);
    }
}
static void shopWindow(float wx, float side, float zc) {
    float day = RS ? (RS->outside[0] + RS->outside[1] + RS->outside[2]) / 3.0f : 1.0f;
    float g[3] = { RS ? RS->sky[0] : 0.5f, RS ? RS->sky[1] : 0.7f, RS ? RS->sky[2] : 1.0f };
    float o[3] = { wx + side * 0.01f, 2.65f, zc - 0.9f * side }, U[3] = { 0, 0, 1.8f * side }, V[3] = { 0, -1.2f, 0 };
    crectGlow(o, U, V, 0.25f + g[0] * day, 0.28f + g[1] * day, 0.35f + g[2] * day);
    float bx0 = fminf(wx, wx + side * 0.08f), bx1 = fmaxf(wx, wx + side * 0.08f);
    cbox(bx0, 2.6f, zc - 0.98f, bx1, 2.72f, zc + 0.98f, 70, 46, 30);
    cbox(bx0, 1.38f, zc - 0.98f, bx1, 1.48f, zc + 0.98f, 70, 46, 30);
    cbox(bx0, 1.45f, zc - 0.98f, bx1, 2.65f, zc - 0.88f, 70, 46, 30);
    cbox(bx0, 1.45f, zc + 0.88f, bx1, 2.65f, zc + 0.98f, 70, 46, 30);
    cbox(bx0, 1.45f, zc - 0.04f, bx1, 2.65f, zc + 0.04f, 70, 46, 30);
    cbox(bx0, 2.0f, zc - 0.9f, bx1, 2.06f, zc + 0.9f, 70, 46, 30);
    float sx0 = fminf(wx, wx + side * 0.25f), sx1 = fmaxf(wx, wx + side * 0.25f);
    cbox(sx0, 1.32f, zc - 1.05f, sx1, 1.4f, zc + 1.05f, 96, 66, 40);                      // sill
    for (int i = 0; i < 3; i++)                                                            // flower pots
        if (side > 0 ? 1 : 1) {
            float pz = zc - 0.6f + i * 0.6f, px = wx + side * 0.13f;
            cbox(px - 0.08f, 1.4f, pz - 0.08f, px + 0.08f, 1.55f, pz + 0.08f, 170, 90, 60);
            cbox(px - 0.06f, 1.55f, pz - 0.06f, px + 0.06f, 1.68f, pz + 0.06f, 80, 160, 70);
            cbox(px - 0.03f, 1.68f, pz - 0.03f, px + 0.03f, 1.74f, pz + 0.03f, i == 1 ? 250 : 240, i == 1 ? 220 : 90, i == 1 ? 90 : 110);
        }
}

// Haven: Barnaby's timber shop (the original)
static void havenRoom(const C3State* s) {
    const float X0 = -SHOP_HX, X1 = SHOP_HX, Z0 = SHOP_Z0, Z1 = SHOP_Z1, H = SHOP_H;
    // floor + rug
    {
        float o[3] = { X0, 0, Z0 }, U[3] = { X1 - X0, 0, 0 }, V[3] = { 0, 0, Z1 - Z0 };
        c3pFace(TEX_PLANK, o, U, V, 0, 0, (X1 - X0) / 1.6f, (Z1 - Z0) / 1.6f, 0.85f, 0);
        float r1[3] = { -2.0f, 0.01f, 297.6f }, rU[3] = { 4.0f, 0, 0 }, rV[3] = { 0, 0, 3.0f };
        crect(r1, rU, rV, 150, 40, 40, 1.0f);
        float r2[3] = { -1.8f, 0.012f, 297.8f }, rU2[3] = { 3.6f, 0, 0 }, rV2[3] = { 0, 0, 2.6f };
        crect(r2, rU2, rV2, 214, 170, 80, 1.0f);
        float r3[3] = { -1.65f, 0.014f, 297.95f }, rU3[3] = { 3.3f, 0, 0 }, rV3[3] = { 0, 0, 2.3f };
        crect(r3, rU3, rV3, 170, 50, 46, 1.0f);
        float dm[4][3] = { { 0, 0.016f, 298.25f }, { 1.2f, 0.016f, 299.1f }, { 0, 0.016f, 299.95f }, { -1.2f, 0.016f, 299.1f } };
        cquad(dm, 214, 170, 80, 1.0f, 0);
    }
    // walls: plank wainscot below, plaster with timber posts above
    {
        float o[3], U[3], V[3];
        struct { float ox, oz, ux, uz; float sh; } W[4] = {
            { X0, Z0, X1 - X0, 0, 0.8f }, { X1, Z1, X0 - X1, 0, 0.7f }, { X0, Z1, 0, Z0 - Z1, 0.85f }, { X1, Z0, 0, Z1 - Z0, 0.78f } };
        for (int i = 0; i < 4; i++) {
            o[0] = W[i].ox; o[1] = 1.1f; o[2] = W[i].oz; U[0] = W[i].ux; U[1] = 0; U[2] = W[i].uz; V[0] = 0; V[1] = -1.1f; V[2] = 0;
            float len = fabsf(W[i].ux) + fabsf(W[i].uz);
            c3pFace(TEX_PLANK, o, U, V, 0, 0.7f, len / 1.4f, 0, W[i].sh * 0.9f, 0);
            o[1] = H; V[1] = -(H - 1.1f);
            plaster(o, U, V, W[i].sh);
            // chair rail + top beam
            float bx0 = fminf(W[i].ox, W[i].ox + W[i].ux), bx1 = fmaxf(W[i].ox, W[i].ox + W[i].ux);
            float bz0 = fminf(W[i].oz, W[i].oz + W[i].uz), bz1 = fmaxf(W[i].oz, W[i].oz + W[i].uz);
            float nx = i == 2 ? 0.1f : i == 3 ? -0.1f : 0, nz = i == 0 ? 0.1f : i == 1 ? -0.1f : 0;
            tbox(TEX_DARKWOOD, fminf(bx0, bx0 + nx), 1.05f, fminf(bz0, bz0 + nz), fmaxf(bx1, bx1 + nx), 1.18f, fmaxf(bz1, bz1 + nz), 0.6f);
            tbox(TEX_DARKWOOD, fminf(bx0, bx0 + nx), H - 0.22f, fminf(bz0, bz0 + nz), fmaxf(bx1, bx1 + nx), H, fmaxf(bz1, bz1 + nz), 0.6f);
        }
        for (int k = 0; k <= 4; k++) {                          // timber posts on the long walls
            float x = X0 + k * (X1 - X0) / 4;
            tbox(TEX_DARKWOOD, x - 0.1f, 1.1f, Z0, x + 0.1f, H, Z0 + 0.1f, 0.6f);
            if (k != 2) tbox(TEX_DARKWOOD, x - 0.1f, 1.1f, Z1 - 0.1f, x + 0.1f, H, Z1, 0.6f);
        }
        for (int k = 0; k <= 4; k++) {
            float z = Z0 + k * (Z1 - Z0) / 4;
            tbox(TEX_DARKWOOD, X0, 1.1f, z - 0.1f, X0 + 0.1f, H, z + 0.1f, 0.6f);
            tbox(TEX_DARKWOOD, X1 - 0.1f, 1.1f, z - 0.1f, X1, H, z + 0.1f, 0.6f);
        }
    }
    // ceiling with beams
    {
        float o[3] = { X0, H, Z1 }, U[3] = { X1 - X0, 0, 0 }, V[3] = { 0, 0, Z0 - Z1 };
        c3pFace(TEX_PLANK, o, U, V, 0, 0, (X1 - X0) / 1.6f, (Z1 - Z0) / 1.6f, 0.5f, 0);
        for (int k = 1; k < 4; k++) {
            float z = Z0 + k * (Z1 - Z0) / 4;
            tbox(TEX_DARKWOOD, X0, H - 0.25f, z - 0.12f, X1, H, z + 0.12f, 0.6f);
        }
    }
    // hanging lanterns
    for (int i = 0; i < 3; i++) {
        cbox(LANT[i][0] - 0.015f, LANT[i][1] + 0.2f, LANT[i][2] - 0.015f, LANT[i][0] + 0.015f, H - 0.24f, LANT[i][2] + 0.015f, 40, 34, 30);
        lanternGlow(LANT[i][0], LANT[i][1], LANT[i][2], 0.42f, true);
    }
    // door (inside), with the EXIT sign
    {
        tbox(TEX_DARKWOOD, -0.85f, 0, Z1 - 0.12f, -0.7f, 2.4f, Z1, 0.6f);
        tbox(TEX_DARKWOOD, 0.7f, 0, Z1 - 0.12f, 0.85f, 2.4f, Z1, 0.6f);
        tbox(TEX_DARKWOOD, -0.85f, 2.4f, Z1 - 0.12f, 0.85f, 2.55f, Z1, 0.6f);
        float o[3] = { -0.7f, 2.4f, Z1 - 0.02f }, U[3] = { 1.4f, 0, 0 }, V[3] = { 0, -2.4f, 0 };
        c3pFace(TEX_PLANK, o, U, V, 0, 1.6f, 1.0f, 0, 0.7f, 0);
        float day = (s->outside[0] + s->outside[1] + s->outside[2]) / 3.0f;
        float wo[3] = { -0.35f, 2.15f, Z1 - 0.03f }, wU[3] = { 0.7f, 0, 0 }, wV[3] = { 0, -0.45f, 0 };
        crectGlow(wo, wU, wV, 0.25f + s->sky[0] * day, 0.28f + s->sky[1] * day, 0.35f + s->sky[2] * day);
        cbox(-0.03f, 1.7f, Z1 - 0.04f, 0.03f, 2.15f, Z1 - 0.025f, 70, 46, 30);
        cbox(0.45f, 1.05f, Z1 - 0.1f, 0.55f, 1.15f, Z1 - 0.02f, 236, 196, 84);                  // knob
        float so[3] = { 0.65f, 2.95f, Z1 - 0.05f }, sU[3] = { -1.3f, 0, 0 }, sV[3] = { 0, -0.33f, 0 };   // seen from inside: +x is on your left
        boardFace(SIGN_EXIT, so, sU, sV, 0.5f, false);
        float mo[3] = { -0.9f, 0.012f, Z1 - 1.1f }, mU[3] = { 1.8f, 0, 0 }, mV[3] = { 0, 0, 0.95f };
        crect(mo, mU, mV, 120, 90, 60, 1.0f);                                                    // door mat
    }
    // windows on both side walls
    shopWindow(X0, 1, 298.4f);
    shopWindow(X1, -1, 298.4f);
    // back wall: big sign, shelves of goods
    {
        float so[3] = { -1.95f, 3.5f, Z0 + 0.12f }, sU[3] = { 3.9f, 0, 0 }, sV[3] = { 0, -0.65f, 0 };   // above the top shelf's crates
        boardFace(SIGN_SHOP, so, sU, sV, 0.5f, false);
        for (int k = 0; k < 3; k++) {
            float y = 1.3f + k * 0.55f;
            tbox(TEX_DARKWOOD, -3.6f, y - 0.06f, Z0, 3.6f, y, Z0 + 0.45f, 0.6f);
        }
        tbox(TEX_DARKWOOD, -3.7f, 1.0f, Z0, -3.55f, 2.6f, Z0 + 0.47f, 0.6f);
        tbox(TEX_DARKWOOD, 3.55f, 1.0f, Z0, 3.7f, 2.6f, Z0 + 0.47f, 0.6f);
        // shelf 1: backpacks, small to big
        for (int i = 0; i < 4; i++) {
            float x = -3.2f + i * 0.62f, w = 0.18f + i * 0.04f, h = 0.26f + i * 0.05f;
            cbox(x - w, 1.3f, Z0 + 0.1f, x + w, 1.3f + h, Z0 + 0.38f, 150, 100, 56);
            cbox(x - w * 0.8f, 1.3f + h * 0.55f, Z0 + 0.37f, x + w * 0.8f, 1.3f + h, Z0 + 0.42f, 120, 80, 44);
            cbox(x - 0.03f, 1.3f + h * 0.62f, Z0 + 0.42f, x + 0.03f, 1.3f + h * 0.75f, Z0 + 0.43f, 230, 200, 90);
        }
        // coin sacks and a treasure chest
        for (int i = 0; i < 3; i++) {
            float x = 0.6f + i * 0.45f;
            cbox(x - 0.15f, 1.3f, Z0 + 0.12f, x + 0.15f, 1.55f, Z0 + 0.38f, 190, 160, 110);
            cbox(x - 0.07f, 1.55f, Z0 + 0.18f, x + 0.07f, 1.62f, Z0 + 0.32f, 160, 130, 90);
            cbox(x - 0.1f, 1.48f, Z0 + 0.385f, x + 0.1f, 1.5f, Z0 + 0.39f, 240, 196, 60);
        }
        cbox(2.4f, 1.3f, Z0 + 0.08f, 3.2f, 1.62f, Z0 + 0.42f, 150, 95, 45);
        cbox(2.38f, 1.44f, Z0 + 0.06f, 3.22f, 1.48f, Z0 + 0.44f, 240, 196, 60);
        cbox(2.74f, 1.38f, Z0 + 0.43f, 2.86f, 1.52f, Z0 + 0.45f, 240, 196, 60);
        // shelf 2: lucky clover jar, lightning bottles, crit stars, gloves
        cbox(-3.3f, 1.85f, Z0 + 0.12f, -2.9f, 2.25f, Z0 + 0.4f, 200, 230, 210);
        cbox(-3.22f, 1.9f, Z0 + 0.15f, -2.98f, 2.1f, Z0 + 0.37f, 90, 200, 90);
        for (int i = 0; i < 4; i++) {
            float x = -2.4f + i * 0.35f;
            cbox(x - 0.08f, 1.85f, Z0 + 0.15f, x + 0.08f, 2.12f, Z0 + 0.33f, 255, 220, 80);
            cbox(x - 0.04f, 2.12f, Z0 + 0.2f, x + 0.04f, 2.2f, Z0 + 0.28f, 150, 100, 56);
        }
        for (int i = 0; i < 3; i++) {
            float x = 0.2f + i * 0.5f;
            cbox(x - 0.14f, 1.94f, Z0 + 0.2f, x + 0.14f, 2.04f, Z0 + 0.3f, 255, 120, 90);
            cbox(x - 0.05f, 1.85f, Z0 + 0.2f, x + 0.05f, 2.15f, Z0 + 0.3f, 255, 120, 90);
        }
        cbox(1.9f, 1.85f, Z0 + 0.12f, 2.35f, 1.98f, Z0 + 0.4f, 240, 200, 70);
        cbox(2.6f, 1.85f, Z0 + 0.12f, 3.05f, 1.98f, Z0 + 0.4f, 240, 200, 70);
        // shelf 3: crates and rolled maps
        for (int i = 0; i < 5; i++) {
            float x = -3.1f + i * 1.45f;
            tbox(TEX_PLANK, x - 0.3f, 2.4f, Z0 + 0.06f, x + 0.3f, 2.78f, Z0 + 0.44f, 1.4f);
            cbox(x + 0.42f, 2.4f, Z0 + 0.1f, x + 0.52f, 2.5f, Z0 + 0.42f, 236, 224, 190);
        }
        // UPGRADES label on the top shelf
        float lo[3] = { -3.4f, 1.24f, Z0 + 0.46f }, lU[3] = { 1.3f, 0, 0 }, lV[3] = { 0, -0.18f, 0 };
        boardFace(SIGN_UPGRADES, lo, lU, lV, 0.5f, false);
    }
    // the counter
    {
        tbox(TEX_PLANK, -COUNTER_HX, 0, COUNTER_Z0, COUNTER_HX, 1.0f, COUNTER_Z1, 1.2f);
        tbox(TEX_DARKWOOD, -COUNTER_HX - 0.1f, 1.0f, COUNTER_Z0 - 0.1f, COUNTER_HX + 0.1f, 1.1f, COUNTER_Z1 + 0.12f, 0.8f);
        cbox(-COUNTER_HX - 0.1f, 1.04f, COUNTER_Z1 + 0.12f, COUNTER_HX + 0.1f, 1.08f, COUNTER_Z1 + 0.13f, 230, 190, 90);   // brass trim
        for (int k = 0; k < 4; k++) {
            float x = -COUNTER_HX + 0.6f + k * 1.6f;
            float o[3] = { x, 0.85f, COUNTER_Z1 + 0.005f }, U[3] = { 1.0f, 0, 0 }, V[3] = { 0, -0.65f, 0 };
            crect(o, U, V, 128, 88, 52, 0.75f);
        }
        // cash register, bell, ledger, a pickaxe in your current tier
        cbox(1.6f, 1.1f, COUNTER_Z0 + 0.1f, 2.3f, 1.42f, COUNTER_Z0 + 0.65f, 110, 80, 60);
        cbox(1.65f, 1.42f, COUNTER_Z0 + 0.1f, 2.25f, 1.6f, COUNTER_Z0 + 0.35f, 200, 160, 70);
        for (int i = 0; i < 3; i++) for (int j = 0; j < 2; j++)
            cbox(1.7f + i * 0.18f, 1.42f, COUNTER_Z0 + 0.42f + j * 0.1f, 1.8f + i * 0.18f, 1.45f, COUNTER_Z0 + 0.48f + j * 0.1f, 236, 226, 200);
        cbox(-0.95f, 1.1f, COUNTER_Z0 + 0.45f, -0.75f, 1.13f, COUNTER_Z0 + 0.65f, 120, 90, 50);
        cbox(-0.92f, 1.13f, COUNTER_Z0 + 0.48f, -0.78f, 1.22f, COUNTER_Z0 + 0.62f, 240, 200, 70);
        cbox(-0.87f, 1.22f, COUNTER_Z0 + 0.53f, -0.83f, 1.26f, COUNTER_Z0 + 0.57f, 240, 200, 70);
        float bo[3] = { -2.5f, 1.111f, COUNTER_Z0 + 0.2f }, bU[3] = { 0.5f, 0, 0 }, bV[3] = { 0, 0, 0.4f };
        crect(bo, bU, bV, 236, 228, 200, 1.0f);
        float bo2[3] = { -2.0f, 1.111f, COUNTER_Z0 + 0.2f };
        crect(bo2, bU, bV, 226, 218, 190, 1.0f);
        for (int l = 0; l < 4; l++) {
            float lo[3] = { -2.45f, 1.113f, COUNTER_Z0 + 0.27f + l * 0.08f }, lU[3] = { 0.85f, 0, 0 }, lV[3] = { 0, 0, 0.015f };
            crect(lo, lU, lV, 120, 104, 90, 1.0f);
        }
    }
    tbox(TEX_DARKWOOD, -1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, 0.7f);   // the step Barnaby stands on
    tbox(TEX_DARKWOOD, X1 - 0.9f, 0, Z0, X1, 2.6f, Z0 + 1.2f, 0.6f);                      // tall shelf in the back corner
    // west wall: barrels of picks, a display mine cart, crates
    {
        for (int i = 0; i < 2; i++) {
            float z = Z0 + 0.6f + i * 0.9f, x = X0 + 0.5f;
            cbox(x - 0.38f, 0, z - 0.38f, x + 0.38f, 0.9f, z + 0.38f, 130, 88, 50);
            cbox(x - 0.4f, 0.2f, z - 0.4f, x + 0.4f, 0.26f, z + 0.4f, 80, 80, 86);
            cbox(x - 0.4f, 0.64f, z - 0.4f, x + 0.4f, 0.7f, z + 0.4f, 80, 80, 86);
            for (int k = 0; k < 3; k++) {
                float px = x - 0.18f + k * 0.18f, pz = z - 0.1f + (k & 1) * 0.15f;
                cbox(px - 0.03f, 0.9f, pz - 0.03f, px + 0.03f, 1.45f, pz + 0.03f, 140, 94, 54);
                cbox(px - 0.03f, 1.4f, pz - 0.2f, px + 0.03f, 1.48f, pz + 0.2f, 190, 196, 210);
            }
        }
        float cx = X0 + 0.6f, cz = 298.5f;
        cbox(cx - 0.45f, 0.18f, cz - 0.75f, cx + 0.45f, 0.8f, cz + 0.75f, 118, 84, 52);
        cbox(cx - 0.47f, 0.76f, cz - 0.77f, cx + 0.47f, 0.82f, cz + 0.77f, 180, 180, 190);
        for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++)
            cbox(cx - 0.5f + j * 0.9f, 0, cz - 0.55f + i * 1.0f, cx - 0.4f + j * 0.9f, 0.25f, cz - 0.4f + i * 1.0f, 50, 50, 56);
        cbox(cx - 0.3f, 0.8f, cz - 0.5f, cx + 0.1f, 0.95f, cz - 0.1f, 235, 195, 40);
        cbox(cx - 0.1f, 0.8f, cz + 0.05f, cx + 0.3f, 0.92f, cz + 0.45f, 90, 225, 235);
        tbox(TEX_PLANK, X0, 0, 300.5f, X0 + 0.85f, 0.7f, 301.6f, 1.4f);
        tbox(TEX_PLANK, X0 + 0.05f, 0.7f, 300.7f, X0 + 0.7f, 1.25f, 301.4f, 1.4f);
    }
}
static void drawKeeper(void) {
    if (shopWorld == 0) { drawBarnaby(0.0f, BARNABY_Z, (float)M_PI); return; }
    const Npc* n = &npc[NPC_BARNABY];
    float light[3];
    c3pLight(0.0f, 1.2f, BARNABY_Z + 0.6f, 1.0f, light);
    shopkeep3dDraw(shopWorld, 0.0f, BARNABY_STEP, BARNABY_Z, (float)M_PI, n->headYaw, n->wave > 0, n->talking, frameNow, light);
}
// ---- the tools on the rack: each one's real voxel model (wardrobe3dToolMesh), built once ----
static VoxMesh toolMesh[W3_PICK_TIERS];
static VoxCol  toolPal[W3_PICK_TIERS][W3_PAL];
static signed char toolBuilt[W3_PICK_TIERS];      // 0 not yet, 1 ok, -1 failed (out of memory)
static bool toolModel(int t) {
    if (t < 0 || t >= W3_PICK_TIERS) return false;
    if (!toolBuilt[t]) {
        toolMesh[t].q = (VoxQuad*)malloc(sizeof(VoxQuad) * W3_TOOL_MAX_QUADS);
        toolMesh[t].n = 0; toolMesh[t].cap = toolMesh[t].q ? W3_TOOL_MAX_QUADS : 0;
        toolBuilt[t] = toolMesh[t].q && wardrobe3dToolMesh(t, &toolMesh[t], toolPal[t]) ? 1 : -1;
    }
    return toolBuilt[t] > 0;
}
// Tool t standing on its handle against a wall: (x, y, z) = where the hand would be, facing -x
// (side = -1, the east wall) or +x; owned = forged (in color), else a dark shape.
static void wallTool(int t, float x, float y, float z, float side, float scale, bool owned) {
    if (!toolModel(t)) return;
    VoxCol pal[W3_PAL];
    memcpy(pal, toolPal[t], sizeof pal);
    if (!owned) for (int i = 0; i < W3_PAL; i++) {       // not forged yet: a dim silhouette
        pal[i].r = (unsigned char)(pal[i].r / 4 + 26); pal[i].g = (unsigned char)(pal[i].g / 4 + 24); pal[i].b = (unsigned char)(pal[i].b / 4 + 28);
        pal[i].glow = 0;
    }
    VoxXf xf;
    voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z);
    if (side < 0) voxXfRotY(&xf, (float)M_PI);                             // its +x side (the icon view) to the room
    voxXfRotX(&xf, (float)M_PI * 0.5f);                                    // head / bit (-z) up
    voxXfScale(&xf, scale);
    float light[3], into[3] = { -side, 0, 0 };
    c3pLight(x, y, z, 1.0f, light);
    voxHideFacing(into);                                 // (the faces against the wall are never seen)
    voxSetBatch(TEX_VOXW);                               // (same texture; keeps TEX_MISC free for the room)
    voxDraw(&toolMesh[t], 0, toolMesh[t].n, &xf, pal, light);
    voxSetBatch(TEX_MISC);
    voxHideFacing(NULL);
}
// The rack changes only when a tool is forged, the world changes or the daylight does: recorded
// once (mesh3d MeshRec) and copied every frame.
#define RACK_SCALE (1.0f / 20.0f)                 // at most: bigger than in your hand (1/28), they're for show
static MeshRec rackRec;
static int rackKey = -1;
static void shopRackBuild(void);
static void shopRack(void) {
    float day = RS ? (RS->outside[0] + RS->outside[1] + RS->outside[2]) / 3.0f : 1.0f;
    int key = ((((shopWorld * 32 + (shopFirstTool + 1)) * 32 + (shopHeldTool + 1)) * 256 + (shopTier & 255)) * 8 + shopPicks) * 32 + (int)(day * 24.0f + 0.5f);
    if (key != rackKey) {
        meshRecBegin();
        shopRackBuild();
        meshRecEnd(&rackRec);
        rackKey = rackRec.v ? key : -1;
        if (rackKey < 0) { shopRackBuild(); return; }
    }
    meshRecPlay(&rackRec);
}
// the east wall: the rack holds this world's set (forged tools in color, the rest dark), in the world's own frame
static void shopRackBuild(void) {
    const float X1 = SHOP_HX;
    float frame[3], board[3];
    shops3dRackTint(shopWorld, frame, board);
    {
        tboxTint(TEX_DARKWOOD, X1 - 0.12f, 1.2f, 295.9f, X1, 2.95f, 300.1f, 0.6f, frame);
        float o[3] = { X1 - 0.125f, 2.85f, 296.0f }, U[3] = { 0, 0, 4.0f }, V[3] = { 0, -1.55f, 0 };
        c3pFaceTint(TEX_PLANK, o, U, V, 0, 1.2f, 2.8f, 0, 0.8f, board);
        int n = shopPicks - 1;
        for (int i = 0; i < n; i++) {
            float z = RACK_Z0 + i * (RACK_ZLEN / (n > 1 ? n - 1 : 1));
            // as big as the rack allows (heads are ~19 voxels across, tools ~29 long, middle ~8.5 up the handle)
            float sc = n > 1 ? 3.2f / (n - 1) / 21.0f : RACK_SCALE;
            if (sc > RACK_SCALE) sc = RACK_SCALE;
            if (shopDrills) sc *= 0.82f;                        // (a drill's grip sticks out sideways)
            if (shopFirstTool >= 0) wallTool(shopFirstTool + i, X1 - 0.2f, 2.07f - 8.5f * sc, z, -1, sc, (shopTier >> (i + 1)) & 1);
        }
        float lo[3] = { X1 - 0.14f, 3.25f, 297.35f }, lU[3] = { 0, 0, 1.3f }, lV[3] = { 0, -0.32f, 0 };
        boardFace(SIGN_PICKAXES, lo, lU, lV, 0.5f, false);
    }
    // the tool you hold, lying on the counter
    if (shopHeldTool >= 0 && toolModel(shopHeldTool)) {
        VoxXf xf;
        voxXfIdent(&xf);
        voxXfTrans(&xf, 0.45f, 1.105f, COUNTER_Z0 + 0.55f);
        voxXfRotY(&xf, (float)M_PI * 0.5f);              // head / bit toward -x
        voxXfRotZ(&xf, (float)M_PI * 0.5f);              // its side (the icon view) up
        voxXfScale(&xf, 1.0f / 32.0f);
        float light[3], down[3] = { 0, -1, 0 };
        c3pLight(0.45f, 1.3f, COUNTER_Z0 + 0.55f, 1.0f, light);
        voxHideFacing(down);
        voxSetBatch(TEX_VOXW);
        voxDraw(&toolMesh[shopHeldTool], 0, toolMesh[shopHeldTool].n, &xf, toolPal[shopHeldTool], light);
        voxSetBatch(TEX_MISC);
        voxHideFacing(NULL);
    }
}

static C3Room SHOP_ROOM;
static void shopBuild(const C3State* s, const C3Camera* cam) {
    RS = s;
    shopWorld = s->cave >= 0 && s->cave < 5 ? s->cave : 0;
    if (shopWorld > 0) shops3dFog(shopWorld, SHOP_ROOM.fogColor);      // (the camera reads it next frame)
    else { SHOP_ROOM.fogColor[0] = 0.08f; SHOP_ROOM.fogColor[1] = 0.06f; SHOP_ROOM.fogColor[2] = 0.05f; }
    voxFrame(cam->eye);
    if (!modelsBuilt) buildModels();
    if (shopWorld == 0) havenRoom(s);
    else                shops3dBuildRoom(shopWorld, s, cam);
    drawKeeper();
    shopRack();
}

static C3Room SHOP_ROOM = { shopSolid, shopCamSolid, shopLight, shopBuild, { 0.08f, 0.06f, 0.05f }, 14.0f, 40.0f };

void places3dInit(void) {
    c3RegisterRoom(ROOM_SHOP, &SHOP_ROOM);
    boardsInit();
    if (!modelsBuilt) buildModels();
}
void places3dEnterShop(void) {
    c3EnterRoom(ROOM_SHOP, 0.0f, 300.6f, 0.0f);     // just past the door, facing the counter
    npc[NPC_BARNABY].wave = 70;
}
void places3dLeaveShop(void) {
    c3ExitRoom();
    c3p.yaw = -(float)M_PI * 0.5f;                   // turn around: back out toward the plaza
    c3p.x += 0.4f;
}
