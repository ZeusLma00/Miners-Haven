// The 3D town + cave of the beta. See cave3d.h for the layout.
#include "cave3d.h"
#include "facades.h"
#include "bldg3d.h"
#include "tex3d.h"
#include "places3d.h"
#include "bigjob3d.h"
#include "deco3d.h"
#include "plaza3d.h"
#include "entrance3d.h"
#include "petcorner3d.h"
#include "actors3d.h"
#include "portals3d.h"
#include "cart3d.h"
#include "boss3d.h"
#include "boards3d.h"
#include "wall3d.h"
#include "amb3d.h"
#include "scenery.h"         // worldSkyOn
#include "wx3d.h"
#include "trophy3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

#include "blockart_layout.h"                   // the block atlas: HD ores, the world's cave walls (blockart.c)
#include "laglog.h"
#define SLOT_CRACK  BLOCKART_CRACK
#define ATLAS_W     ((float)BLOCKART_W)
#define ATLAS_H     ((float)BLOCKART_H)

C3Player c3p;

// Rooms you walk into (cave3d.h C3Room): registered by their own files
static const C3Room* rooms[NUM_ROOMS];
void c3RegisterRoom(int room, const C3Room* def) { if (room > ROOM_NONE && room < NUM_ROOMS) rooms[room] = def; }
static const C3Room* roomOf(const C3State* s) { return (s && s->room > ROOM_NONE && s->room < NUM_ROOMS) ? rooms[s->room] : NULL; }

// ===================================================================
//  Small helpers
// ===================================================================
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth01(float v) { v = clampf(v, 0, 1); return v * v * (3 - 2 * v); }
static unsigned hash32(unsigned n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float hashf(unsigned n) { return (float)(hash32(n) % 10000) / 10000.0f; }

static int  floorIdx(const C3State* s) { return s->floor - s->minFloor; }
// Floor lengths (chase #63): chunk k is lenAt(k) = 6-8 blocks long (boss floors 4), so the
// chunk fronts come from a running sum, kept as a table for the current world
#define ZT_MAX 330
static int   ztCave = -1, ztMin = -1;
static float ztTab[ZT_MAX + 1];                    // ztTab[k] = front plane of chunk k
static void ztSync(int cave, int minFloor) {
    if (cave == ztCave && minFloor == ztMin) return;
    ztCave = cave; ztMin = minFloor;
    float z = -ENTRY_LEN;
    for (int k = 0; k <= ZT_MAX; k++) { ztTab[k] = z; z -= (float)c3FloorD(cave, minFloor + k); }
}
float c3FloorZ(int cave, int minFloor, int floor) {
    int k = floor - minFloor;
    if (k < 0) k = 0;
    if (k > ZT_MAX) k = ZT_MAX;
    ztSync(cave, minFloor);
    return ztTab[k];
}
static float zTopS(const C3State* s, int k) { return c3FloorZ(s->cave, s->minFloor, s->minFloor + k); }   // front plane of floor chunk k
static int   lenAt(const C3State* s, int k) { return c3FloorD(s->cave, s->minFloor + k); }
static int   curD(const C3State* s)         { return c3FloorD(s->cave, s->floor); }
// The chunk that holds z (behind the entrance), and how far into it z is
static int chunkAt(const C3State* s, float z, float* dIn) {
    ztSync(s->cave, s->minFloor);
    int lo = 0, hi = ZT_MAX;                       // the last k whose front is at or in front of z
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (ztTab[m] >= z) lo = m; else hi = m - 1; }
    if (dIn) *dIn = ztTab[lo] - z;
    return lo;
}

static bool inBossCell(const C3State* s, int cx, int cy) {
    return s->bossActive && cx >= s->bossX0 && cx < s->bossX0 + s->bossCells && cy >= s->bossY0 && cy < s->bossY0 + s->bossCells;
}
// The boss in 3D is one clean box: its columns x the depth slices its rows reach, floor to
// ceiling (its 2D cells leave a notch at the top front; boss3d.c draws the giant ore in it)
static bool inBossVox(const C3State* s, int x, int z) {
    return s->bossActive && x >= s->bossX0 && x < s->bossX0 + s->bossCells &&
           z >= c3CellZ(s->bossY0) && z <= c3CellZ(s->bossY0 + s->bossCells - 1);
}
// Is voxel (x, y, z) of the current floor's chunk solid?
static bool vox(const C3State* s, int x, int y, int z) {
    if (x < 0 || x >= CHUNK_W || y < 0 || y >= CHUNK_H || z < 0 || z >= curD(s)) return false;
    if (inBossVox(s, x, z)) return true;
    if (!s->grid) return false;                    // (nothing filled in yet)
    int row = c3Row(y, z);
    return s->grid[row * C3_COLS + x] != 0;
}

// ===================================================================
//  Town layout
// ===================================================================
typedef struct {
    int   fac;           // FAC_*: its name for c3pPlaced
    float x, z;          // center of the front plane
    int   dir;           // which way it faces: 0 = +z (south), 1 = +x (east), 2 = -z (north), 3 = -x (west)
    float depth;         // the solid part behind the front (bldg3dSize has the width)
    int   spot;
    int   bldg;          // BLDG_* (bldg3d.h), -1 = drawn by another file
} Placed;

enum { PL_MARKET, PL_SHOP, PL_ALCH, PL_PORTAL, PL_TEMPLE, PL_QUEST, PL_STATS, PL_TROPHY, PL_WAGON, PL_GEMS, NUM_PLACED };
static const Placed PLACED[NUM_PLACED] = {
    { FAC_MARKET, -12.0f,  8.0f, 1, 4.0f, SPOT_MARKET,   BLDG_MARKET },
    { FAC_SHOP,   -12.0f, 17.0f, 1, 4.5f, SPOT_SHOP,     BLDG_SHOP },
    { FAC_ALCH,   -12.0f, 27.3f, 1, 4.0f, SPOT_ALCH,     BLDG_ALCH },     // (its porch, not its middle, is on the path: z 26)
    { FAC_PORTAL,  12.0f,  8.0f, 3, 1.4f, SPOT_PORTAL,   -1 },
    { FAC_TEMPLE,  12.0f, 17.0f, 3, 1.2f, SPOT_TEMPLE,   -1 },
    // the Quest Board's x keeps its right edge next to the Big Job's post (bigjob3d.h)
    { FAC_QUEST,  -9.78f, 37.0f, 2, 0.6f, SPOT_QUEST,    BLDG_QUEST },
    { FAC_STATS,    0.0f, 37.5f, 2, 0.6f, SPOT_STATS,    BLDG_STATS },
    { FAC_TROPHY,  10.5f, 37.0f, 2, 3.0f, SPOT_TROPHY,   BLDG_HALL },
    { FAC_WAGON,   17.0f, 30.0f, 3, 2.5f, SPOT_MERCHANT, -1 },
    { FAC_GEMS,   -15.0f, 34.6f, 1, 4.0f, SPOT_GEMS,     BLDG_GEMS },     // the corner between the Alchemist and the Quest Board
};
// How wide the solid part is, how high it blocks the camera, how high its name floats (world units)
static void placedSize(int i, float* w, float* bodyH, float* labelY) {
    if (PLACED[i].bldg >= 0) { bldg3dSize(PLACED[i].bldg, w, bodyH, labelY); return; }
    *w = i == PL_PORTAL ? 4.76f : i == PL_TEMPLE ? 3.6f : 6.97f;
    *bodyH = i == PL_PORTAL ? 3.7f : i == PL_TEMPLE ? 5.0f : 1.24f;
    *labelY = i == PL_PORTAL ? 5.33f : i == PL_TEMPLE ? 5.69f : 3.15f;
}

#define COOP_X  12.0f
#define COOP_Z  25.5f
#define RIVER_X0 21.0f
#define RIVER_X1 34.0f
#define WATER_Y  (-0.25f)
#define BED_Y    (-1.5f)
#define DOCK_X0  19.0f
#define DOCK_X1  26.0f
#define DOCK_Z0  13.0f
#define DOCK_Z1  15.0f
#define DOCK_Y   0.15f
// co-op: a wide end on the dock, so up to 4 players can fish side by side
#define BIGDOCK_X0 23.5f
#define BIGDOCK_X1 26.6f
#define BIGDOCK_Z0 11.0f
#define BIGDOCK_Z1 17.0f
#define DOCK_SPOTS 4
#define TOWN_X0 (-24.0f)
#define TOWN_Z1  41.0f
#define CLIFF_H  10.0f

static void dirVec(int dir, float* nx, float* nz) {
    static const float X[4] = { 0, 1, 0, -1 }, Z[4] = { 1, 0, -1, 0 };
    *nx = X[dir & 3]; *nz = Z[dir & 3];
}
static bool placedShown(const C3State* s, int i) {
    if (i == PL_PORTAL) return s->portalOpen;
    if (i == PL_TEMPLE) return s->templeOpen;
    return true;
}
// Axis-aligned footprint of a placed thing, for collision
static void placedBox(int i, float* x0, float* z0, float* x1, float* z1) {
    const Placed* p = &PLACED[i];
    float nx, nz;
    dirVec(p->dir, &nx, &nz);
    float w, bodyH, labelY, d = p->depth;
    placedSize(i, &w, &bodyH, &labelY);
    float hw = w * 0.5f;
    float ax = p->x + 0.25f * nx, az = p->z + 0.25f * nz;          // a little in front
    float bx = p->x - d * nx,     bz = p->z - d * nz;               // back of the body
    float rx = fabsf(nz) * hw, rz = fabsf(nx) * hw;                 // half width along the front
    *x0 = fminf(ax, bx) - rx; *x1 = fmaxf(ax, bx) + rx;
    *z0 = fminf(az, bz) - rz; *z1 = fmaxf(az, bz) + rz;
}

// ===================================================================
//  Collision
// ===================================================================
static bool townSolid(const C3State* s, float x, float z) {
    if (x < TOWN_X0 || z > TOWN_Z1) return true;
    bool onDock = x >= DOCK_X0 - 0.5f && x <= DOCK_X1 && z >= DOCK_Z0 && z <= DOCK_Z1;
    if (s->bigDock && x >= BIGDOCK_X0 && x <= BIGDOCK_X1 - 0.3f && z >= BIGDOCK_Z0 + 0.3f && z <= BIGDOCK_Z1 - 0.3f) onDock = true;
    if (x > RIVER_X0 - 0.4f && !onDock) return true;              // the river (no swimming)
    for (int i = 0; i < NUM_PLACED; i++) {
        if (!placedShown(s, i)) continue;
        if (i == PL_WAGON) { if (places3dWagonSolid(s->merchantHere, x, z)) return true; continue; }   // 3D wagon (places3d.c)
        float x0, z0, x1, z1;
        placedBox(i, &x0, &z0, &x1, &z1);
        if (x >= x0 && x <= x1 && z >= z0 && z <= z1) return true;
    }
    if (places3dTownSolid(s, x, z)) return true;                   // Wardrobe, Pet Corner (places3d.c)
    if (deco3dSolid(s->cave, x, z)) return true;                   // each world's bigger decorations (deco3d.c)
    if (entrance3dSolid(s->cave, x, z)) return true;               // what stands beside the cave mouth (entrance3d.c)
    if (wx3dSolid(x, z)) return true;                              // what a weather event grew (wx3d.c)
    if (trophy3dSolid(x, z)) return true;                          // the Trophy Walk's pedestals (trophy3d.c)
    return false;
}
// Block collision: the body spans heights [y + STEP_EPS, y + PLAYER_H). STEP_EPS lets
// you stand on a block's top (and pop up onto it if you land a hair short).
#define STEP_EPS 0.06f
// Any of the current floor's blocks in the voxel column at (x3, z3) between heights y0..y1?
static bool colSolid(const C3State* s, int x3, int z3, float y0, float y1) {
    int a = (int)floorf(y0), b = (int)ceilf(y1) - 1;
    if (a < 0) a = 0;
    if (b > CHUNK_H - 1) b = CHUNK_H - 1;
    for (int y3 = a; y3 <= b; y3++) if (vox(s, x3, y3, z3)) return true;
    return false;
}
// Can the player's body be here? (y = the feet height; only the cave's blocks care)
static bool pointSolid(const C3State* s, float x, float z, float y) {
    if (s->room) { const C3Room* rm = roomOf(s); return rm && rm->solid ? rm->solid(s, x, z) : false; }
    if (z >= 0.0f) return townSolid(s, x, z);
    if (z >= -ENTRY_LEN) return fabsf(x) > ENTRY_HALF_W - 0.02f;    // the entrance tunnel
    float d;
    int k = chunkAt(s, z, &d);
    if (fabsf(x) > CHUNK_W * 0.5f - 0.02f) return true;
    int fi = floorIdx(s);
    if (k > fi) return true;                                        // rock beyond the current floor
    if (s->bossGong && boss3dGongSolid(s, x, z)) return true;       // the Boss Gong's frame (boss3d.c)
    if (k < fi) return false;
    int z3 = (int)d, x3 = (int)floorf(x + CHUNK_W * 0.5f);
    return colSolid(s, x3, z3, y + STEP_EPS, y + PLAYER_H);         // blocks your body overlaps (feet to head)
}
// The top of the highest block under (x, z) at or below the feet height y (0 = the cave floor)
static float groundAt(const C3State* s, float x, float z, float y) {
    if (s->room || z >= -ENTRY_LEN) return 0.0f;
    float d;
    int k = chunkAt(s, z, &d);
    if (k != floorIdx(s) || fabsf(x) > CHUNK_W * 0.5f) return 0.0f;
    int z3 = (int)d, x3 = (int)floorf(x + CHUNK_W * 0.5f);
    for (int y3 = (int)floorf(y + STEP_EPS) - 1; y3 >= 0; y3--)
        if (y3 < CHUNK_H && vox(s, x3, y3, z3)) return (float)(y3 + 1);
    return 0.0f;
}
static float groundUnder(const C3State* s, float x, float z, float y) {   // the player's 4 footprint corners
    const float r = 0.28f;
    float g = groundAt(s, x - r, z - r, y), t;
    if ((t = groundAt(s, x + r, z - r, y)) > g) g = t;
    if ((t = groundAt(s, x - r, z + r, y)) > g) g = t;
    if ((t = groundAt(s, x + r, z + r, y)) > g) g = t;
    return g;
}
static bool blockedAt(const C3State* s, float x, float z, float y) {
    const float r = 0.28f;
    return pointSolid(s, x - r, z - r, y) || pointSolid(s, x + r, z - r, y) ||
           pointSolid(s, x - r, z + r, y) || pointSolid(s, x + r, z + r, y);
}
// Co-op teammates are solid (chase: no phasing through each other). Each 3DS
// only moves its own miner: a step that would end closer than MATE_GAP to a
// teammate is refused, but a step away is always allowed, so two miners who
// overlap (both sent to the plaza) can still walk apart.
#define MATE_GAP 0.62f
static bool mateBlocks(const C3State* s, float x, float z) {
    for (int m = 0; m < C3_MATES; m++) {
        const C3Mate* t = &s->mate[m];
        if (!t->on || t->riding) continue;
        float dx = x - t->x, dz = z - t->z, d2 = dx * dx + dz * dz;
        if (d2 >= MATE_GAP * MATE_GAP) continue;
        float ox = c3p.x - t->x, oz = c3p.z - t->z;
        if (d2 < ox * ox + oz * oz - 1e-6f) return true;           // closer than before: bump
    }
    return false;
}
// Standing inside a teammate (joining, lag): ease apart a little every frame
static void matePushOut(const C3State* s) {
    if (c3p.riding || !c3p.ground) return;
    for (int m = 0; m < C3_MATES; m++) {
        const C3Mate* t = &s->mate[m];
        if (!t->on || t->riding) continue;
        float dx = c3p.x - t->x, dz = c3p.z - t->z, d = sqrtf(dx * dx + dz * dz);
        if (d >= MATE_GAP) continue;
        float push = fminf(0.04f, MATE_GAP - d);
        if (d < 0.01f) { float a = 1.3f + 2.1f * m; dx = cosf(a); dz = sinf(a); d = 1.0f; }   // right on top: pick a side
        float nx = c3p.x + dx / d * push, nz = c3p.z + dz / d * push;
        const float r = 0.28f;
        (void)r;
        if (!blockedAt(s, nx, nz, c3p.y)) { c3p.x = nx; c3p.z = nz; }
    }
}
// The tunnel's roof over (x, z): the 3-tall entrance, the 4-tall floors, the sky in town
static float roofAt(float z) { return z >= 0.0f ? 99.0f : z >= -ENTRY_LEN ? ENTRY_H : (float)CHUNK_H; }
static bool blocked(const C3State* s, float x, float z) {
    const float r = 0.28f;
    if (blockedAt(s, x, z, c3p.y)) return true;
    if (c3p.y + PLAYER_H > roofAt(z - r) + 0.01f || c3p.y + PLAYER_H > roofAt(z + r) + 0.01f) return true;   // standing on blocks: the low entrance
    if (mateBlocks(s, x, z)) return true;
    // the Mine Cart is solid too (unless you're already overlapping it: walk out freely)
    return cart3dHit(s, x, z, r) && !cart3dHit(s, c3p.x, c3p.z, r);
}
// The cart rolled into you: step out of its way (the shortest way that's free)
static void cartPushOut(const C3State* s) {
    const float r = 0.28f;
    if (!cart3dHit(s, c3p.x, c3p.z, r)) return;
    const float hx = 6.5f / 14.0f + r + 0.02f, hz = 9.0f / 14.0f + r + 0.02f;
    float cz = cart3dZ();
    float cand[4][2] = { { CART3D_X - hx, c3p.z }, { CART3D_X + hx, c3p.z }, { c3p.x, cz - hz }, { c3p.x, cz + hz } };
    float best = 1e9f; int bi = -1;
    for (int i = 0; i < 4; i++) {
        float d = fabsf(cand[i][0] - c3p.x) + fabsf(cand[i][1] - c3p.z);
        if (d < best && !blockedAt(s, cand[i][0], cand[i][1], c3p.y)) { best = d; bi = i; }
    }
    if (bi < 0) return;
    c3p.x += (cand[bi][0] - c3p.x) * 0.5f;           // a quick shove over two or three frames
    c3p.z += (cand[bi][1] - c3p.z) * 0.5f;
}

// A point the camera may sit in (third person)
static bool camSolid(const C3State* s, float x, float y, float z) {
    if (s->room) { const C3Room* rm = roomOf(s); return rm && rm->camSolid ? rm->camSolid(s, x, y, z) : y < 0.1f; }
    if (z >= 0.0f) {
        if (y < 0.1f) return true;
        if (x < TOWN_X0 && z > 6.0f && z < 19.0f) return true;       // not in (or behind) the pets' house
        if (z < 0.25f && y < CLIFF_H && fabsf(x) > ENTRY_HALF_W - 0.25f) return true;
        if (z < 0.25f && y > 2.85f && y < CLIFF_H) return true;
        if (entrance3dCamSolid(s->cave, x, y, z)) return true;
        for (int i = 0; i < NUM_PLACED; i++) {
            if (!placedShown(s, i)) continue;
            float x0, z0, x1, z1, w, bodyH, labelY;
            placedBox(i, &x0, &z0, &x1, &z1);
            placedSize(i, &w, &bodyH, &labelY);
            if (x >= x0 && x <= x1 && z >= z0 && z <= z1 && y < bodyH + 0.5f) return true;
        }
        return places3dCamSolid(x, y, z);
    }
    if (y < 0.15f || y > roofAt(z) - 0.15f) return true;
    if (z >= -ENTRY_LEN) return fabsf(x) > ENTRY_HALF_W - 0.25f;
    float d;
    int k = chunkAt(s, z, &d);
    if (fabsf(x) > CHUNK_W * 0.5f - 0.25f) return true;
    int fi = floorIdx(s);
    if (k > fi) return true;
    if (k < fi) return false;
    return vox(s, (int)floorf(x + CHUNK_W * 0.5f), (int)y, (int)d);
}

// ===================================================================
//  Player
// ===================================================================
void c3Init(void) { meshInit(); c3ResetPlayer(); c3p.thirdPerson = true; c3p.camDist = 3.0f; }
void c3ResetPlayer(void) {
    c3p.x = 0.0f; c3p.z = 22.0f; c3p.y = 0.0f; c3p.vy = 0.0f;
    c3p.yaw = 0.0f; c3p.pitch = -0.08f; c3p.ground = true; c3p.riding = false;
}
void c3PlaceAtCave(void) {
    c3p.x = 0.0f; c3p.z = 3.5f; c3p.y = 0.0f; c3p.vy = 0.0f;
    c3p.yaw = 0.0f; c3p.pitch = -0.05f; c3p.riding = false;
}
bool c3InCave(void) { return c3p.z < 0.0f; }
void c3DockSpot(int spot, float* x, float* y, float* z, float* yaw) {
    // co-op: 4 spots along the wide end, the first two in the middle (the host fishes where solo players do)
    static const float SPOT_Z[DOCK_SPOTS] = { -0.7f, 0.7f, -2.1f, 2.1f };
    float mid = (DOCK_Z0 + DOCK_Z1) * 0.5f;
    if (spot < 0 || spot >= DOCK_SPOTS) { *x = DOCK_X1 - 0.5f; *z = mid; }
    else { *x = BIGDOCK_X1 - 0.55f; *z = mid + SPOT_Z[spot]; }
    *y = DOCK_Y;
    *yaw = -(float)M_PI * 0.5f;
}
float c3DeckLift(const C3State* s, float x, float z) {
    if (x >= DOCK_X0 && x <= DOCK_X1 && z >= DOCK_Z0 - 0.2f && z <= DOCK_Z1 + 0.2f) return DOCK_Y;
    if (s && s->bigDock && x >= BIGDOCK_X0 && x <= BIGDOCK_X1 && z >= BIGDOCK_Z0 && z <= BIGDOCK_Z1) return DOCK_Y;
    return 0.0f;
}
void c3PlaceAtDock(int spot) {                          // fishing: the end of the dock, facing the river
    float y;
    c3DockSpot(spot, &c3p.x, &y, &c3p.z, &c3p.yaw);
    c3p.y = 0.0f; c3p.vy = 0.0f;
    c3p.pitch = -0.12f; c3p.riding = false; c3p.ground = true;
}
// Rooms: remember where you stood outside (saves store that, not the room's coordinates)
static bool  inRoom;
static int   curRoom;
static float outX, outZ, outYaw;
int  c3Room(void) { return inRoom ? curRoom : ROOM_NONE; }
void c3EnterRoom(int room, float x, float z, float yaw) {
    if (!inRoom) { outX = c3p.x; outZ = c3p.z; outYaw = c3p.yaw; inRoom = true; }
    curRoom = room;
    c3p.x = x; c3p.z = z; c3p.y = 0.0f; c3p.vy = 0.0f; c3p.yaw = yaw; c3p.pitch = -0.08f;
    c3p.riding = false; c3p.ground = true; c3p.camDist = 0.0f;
}
void c3ExitRoom(void) {
    if (!inRoom) return;
    inRoom = false; curRoom = ROOM_NONE;
    c3p.x = outX; c3p.z = outZ; c3p.y = 0.0f; c3p.vy = 0.0f; c3p.yaw = outYaw;
    c3p.riding = false; c3p.ground = true; c3p.camDist = 0.0f;
}
bool c3OutsidePos(float* x, float* z, float* yaw) {
    if (!inRoom) return false;
    if (x) *x = outX;
    if (z) *z = outZ;
    if (yaw) *yaw = outYaw;
    return true;
}
void c3ForgetRoom(void) { inRoom = false; curRoom = ROOM_NONE; }
// After the floor changed under you (co-op host, new world): never stand inside rock
void c3KeepOut(const C3State* s) {
    if ((c3p.z >= 0.0f || inRoom) && blocked(s, c3p.x, c3p.z)) {     // town, rooms: the nearest free spot around you
        for (float r = 0.25f; r < 8.0f; r += 0.25f)
            for (int i = 0; i < 16; i++) {
                float x = c3p.x + sinf(i * 0.3927f) * r, z = c3p.z + cosf(i * 0.3927f) * r;
                if ((!inRoom && z < 0.0f) || blocked(s, x, z)) continue;
                c3p.x = x; c3p.z = z;
                return;
            }
        if (!inRoom) { c3p.x = 0.0f; c3p.z = 22.0f; return; }        // none (a spot from another version's town): the plaza
    }
    for (int i = 0; i < 400 && blocked(s, c3p.x, c3p.z); i++) {
        c3p.z += 0.25f;
        if (c3p.z < 0.0f && fabsf(c3p.x) > ENTRY_HALF_W - 0.4f && c3p.z > -ENTRY_LEN) c3p.x *= 0.8f;
    }
}
float c3FloorFrontZ(const C3State* s) { return zTopS(s, floorIdx(s)); }
// Knocked back by a boss: out of the (now solid) boss chunk, in front of the floor before it
void c3PlaceBeforeFloor(const C3State* s) {
    float front = zTopS(s, floorIdx(s));
    if (s->room || inRoom || c3p.z > front + 0.6f) return;          // in town, a room, or already in front of it
    c3p.x = -1.2f; c3p.z = front + 1.6f; c3p.y = 0.0f; c3p.vy = 0.0f;
    c3p.yaw = 0.0f; c3p.pitch = -0.08f;                              // facing the floor (-z)
    c3p.riding = false; c3p.ground = true;
}
// A block you can reach from open space (one of its faces touches air)
bool c3CellExposed(const C3State* s, int cx, int cy) {
    if (!s->grid) return false;                            // the very first frame: nothing drawn yet
    int x = cx, y = c3CellY(cy), z = c3CellZ(cy);
    if (!vox(s, x, y, z)) return false;
    if (z == 0) return true;                               // the front face of the floor
    static const int D[6][3] = { {1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1} };
    for (int i = 0; i < 6; i++) {
        int nx = x + D[i][0], ny = y + D[i][1], nz = z + D[i][2];
        if (nx < 0 || nx >= CHUNK_W || ny < 0 || ny >= CHUNK_H || nz < 0 || nz >= curD(s)) continue;
        if (!vox(s, nx, ny, nz)) return true;
    }
    return false;
}
float c3CellDist(const C3State* s, int cx, int cy) {   // from the miner's eyes to the middle of a block
    float c[3];
    c3CellCenter(s, cx, cy, c);
    float dx = c[0] - c3p.x, dy = c[1] - (c3p.y + 1.35f), dz = c[2] - c3p.z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

int c3PlayerFloor(const C3State* s) {
    if (c3p.z >= -ENTRY_LEN) return 0;
    int k = chunkAt(s, c3p.z, NULL);
    if (k > floorIdx(s)) k = floorIdx(s);
    return s->minFloor + k;
}
float c3FloorAt(const C3State* s, float z) {
    if (z >= -ENTRY_LEN) return 0.0f;
    float d = 0;
    int k = chunkAt(s, z, &d);
    if (k > floorIdx(s)) return (float)s->floor;
    return (float)(s->minFloor + k) + clampf(d / (float)lenAt(s, k), 0.0f, 0.99f);
}
float c3DistToTown(void) { return c3p.z < 0 ? -c3p.z : 0.0f; }
// The Mine Cart (cart3d.c): stand on its rails, or next to where it is
// parked (the dig or town). One cart, so not while your co-op partner
// rides it. Everyone can ride (the Shop upgrade is only the auto-sell).
bool c3CanRide(const C3State* s) {
    if (c3p.riding || s->room != ROOM_NONE || s->partnerRiding) return false;
    float hz = cart3dHomeZ(s);
    bool onRails = fabsf(c3p.x - CART3D_X) < 1.0f && c3p.z > hz - 1.0f && c3p.z < CART3D_RAIL_END;
    float dx = c3p.x - CART3D_X, dz = c3p.z - cart3dParkZ(s);
    return onRails || dx * dx + dz * dz < 2.5f * 2.5f;
}

void c3Look(float dYaw, float dPitch) {
    c3p.yaw += dYaw;
    if (c3p.yaw > M_PI) c3p.yaw -= 2 * M_PI;
    if (c3p.yaw < -M_PI) c3p.yaw += 2 * M_PI;
    c3p.pitch = clampf(c3p.pitch + dPitch, -1.25f, 1.1f);
}

float c3Move(const C3State* s, float fwd, float strafe, bool jump, bool sprint) {
    float moved = 0;
    static float rideV, hopX;                           // ride speed (soft start + stop), hop out sideways
    if (c3p.riding) {                                   // Mine Cart: glides along its rails (cart3d.c)
        c3p.x += (CART3D_X - c3p.x) * 0.3f;
        if (!cart3dAboard()) { rideV = 0; return 0; }   // your cart is still rolling over to you
        float stopZ = c3p.rideDir > 0 ? CART3D_TOWN_Z : cart3dHomeZ(s);
        float left = (stopZ - c3p.z) * c3p.rideDir;     // distance still to go
        float top = cart3dTopSpeed(s), acc = top / 40.0f;   // up to speed in 2/3 of a second, however deep
        rideV = fminf(rideV + acc, top);
        float sp = fminf(rideV, sqrtf(fmaxf(left, 0.0f) * acc * 1.6f) + 0.03f);
        float nz = c3p.z + c3p.rideDir * sp;
        if (left <= sp) {                               // there: hop out toward the middle of the tunnel
            nz = stopZ; c3p.riding = false; rideV = 0;
            hopX = -0.95f;
            c3p.vy = 0.1f; c3p.ground = false;
        }
        moved = fabsf(nz - c3p.z);
        c3p.z = nz;
        return moved;
    }
    cartPushOut(s);
    matePushOut(s);
    if (hopX != 0.0f) {
        float d = hopX * 0.35f;
        if (fabsf(hopX) < 0.02f) d = hopX;
        if (!blocked(s, c3p.x + d, c3p.z)) c3p.x += d;
        hopX -= d;
        if (fabsf(hopX) < 0.001f) hopX = 0.0f;
    }
    float len = sqrtf(fwd * fwd + strafe * strafe);
    if (len > 1.0f) { fwd /= len; strafe /= len; }
    float mul = (s->walkMul >= 1.0f && s->walkMul <= 4.0f) ? s->walkMul : 1.0f;   // Walk Speed upgrade (main.c)
    float sp = (sprint ? 0.13f : 0.078f) * mul;          // Walk Speed 3.0 = 0.078 blocks/frame, 8.0 = 0.208
    float sy = sinf(c3p.yaw), cy = cosf(c3p.yaw);
    float dx = (-sy * fwd + cy * strafe) * sp;           // forward = (-sin yaw, -cos yaw), right = (cos yaw, -sin yaw)
    float dz = (-cy * fwd - sy * strafe) * sp;
    float ox = c3p.x, oz = c3p.z;
    // Fast walkers move in small steps so they can't skip past a thin wall or a block corner
    float big = fabsf(dx) > fabsf(dz) ? fabsf(dx) : fabsf(dz);
    int steps = big > 0.14f ? (int)ceilf(big / 0.14f) : 1;
    dx /= steps; dz /= steps;
    for (int i = 0; i < steps; i++) {
        if (!blocked(s, c3p.x + dx, c3p.z)) c3p.x += dx; // slide along walls
        if (!blocked(s, c3p.x, c3p.z + dz)) c3p.z += dz;
    }
    moved = sqrtf((c3p.x - ox) * (c3p.x - ox) + (c3p.z - oz) * (c3p.z - oz));
    c3p.walk += moved;
    // facing for the side-view sprite: which way you move across the screen
    float across = (c3p.x - ox) * cy - (c3p.z - oz) * sy;
    if (across < -0.01f) c3p.faceLeft = true;
    else if (across > 0.01f) c3p.faceLeft = false;

    // jump: high enough (about 1.15 blocks) to hop up onto a block you left standing
    if (jump && c3p.ground) { c3p.vy = 0.16f; c3p.ground = false; }
    float under = groundUnder(s, c3p.x, c3p.z, c3p.y);
    if (c3p.ground && under < c3p.y - 0.01f) { c3p.ground = false; c3p.vy = 0.0f; }   // walked off a block (or it was mined)
    if (!c3p.ground) {
        float ny = c3p.y + c3p.vy;
        c3p.vy -= 0.011f;
        if (ny > c3p.y) {                                         // going up: bump your head on blocks + the roof
            float roof = roofAt(c3p.z);
            if (ny + PLAYER_H > roof) { ny = roof - PLAYER_H; if (c3p.vy > 0) c3p.vy = 0; }
            if (blockedAt(s, c3p.x, c3p.z, ny)) {
                float top = floorf(ny + PLAYER_H);                // the bottom of the block row you hit
                ny = top - PLAYER_H - 0.001f;
                if (ny < c3p.y) ny = c3p.y;
                if (c3p.vy > 0) c3p.vy = 0;
            }
        }
        c3p.y = ny;
        if (c3p.y <= under) { c3p.y = under; c3p.vy = 0; c3p.ground = true; }   // landed (on the floor or a block)
    } else if (under > c3p.y) c3p.y = under;                      // popped up onto a block's top
    return moved;
}

static void fwdVec(float yaw, float pitch, float f[3]) {
    f[0] = -sinf(yaw) * cosf(pitch);
    f[1] = sinf(pitch);
    f[2] = -cosf(yaw) * cosf(pitch);
}
#define EYE_H 1.35f
#define CAM_UP 0.75f           // third person: the camera sits this much above your head

static float lastEye[3];
bool c3Raycast(const C3State* s, int* cx, int* cy, float* dist) {
    if (s->cleared) return false;
    float f[3];
    fwdVec(c3p.yaw, c3p.pitch, f);
    // From the camera, so the block under the crosshair is the one you hit;
    // it still has to be within reach of the miner.
    float o[3] = { lastEye[0], lastEye[1], lastEye[2] };
    float ex = c3p.x, ey = c3p.y + EYE_H, ez = c3p.z;
    int fi = floorIdx(s);
    float zt = zTopS(s, fi);
    float tMax = c3p.camDist + 4.4f;
    for (float t = 0.0f; t < tMax; t += 0.04f) {
        float x = o[0] + f[0] * t, y = o[1] + f[1] * t, z = o[2] + f[2] * t;
        if ((x - ex) * (x - ex) + (y - ey) * (y - ey) + (z - ez) * (z - ez) > 4.6f * 4.6f && t > c3p.camDist) return false;
        if (z < 0.0f && (y < 0.0f || y >= roofAt(z))) return false; // floor / ceiling
        if (z > 0.0f) continue;                                     // still outside
        if (z >= -ENTRY_LEN) { if (fabsf(x) > ENTRY_HALF_W) return false; continue; }
        if (fabsf(x) >= CHUNK_W * 0.5f) return false;               // side wall
        if (z > zt) continue;                                       // dug-out floors in front
        float d = zt - z;
        if (d >= curD(s)) return false;                             // the rock behind
        int x3 = (int)floorf(x + CHUNK_W * 0.5f), y3 = (int)y, z3 = (int)d;
        if (vox(s, x3, y3, z3)) {
            *cx = x3; *cy = c3Row(y3, z3);
            if (inBossVox(s, x3, z3)) {                             // the boss box: one of its cells in this slice
                if (*cy < s->bossY0) *cy = s->bossY0;
                if (*cy >= s->bossY0 + s->bossCells) *cy = s->bossY0 + s->bossCells - 1;
            }
            if (dist) *dist = t;
            return true;
        }
    }
    return false;
}

void c3CellCenter(const C3State* s, int cx, int cy, float out[3]) {
    out[0] = -CHUNK_W * 0.5f + cx + 0.5f;
    out[1] = (float)c3CellY(cy) + 0.5f;
    out[2] = zTopS(s, floorIdx(s)) - c3CellZ(cy) - 0.5f;
}

// ---- spots ----
static void spotPos(int spot, float* x, float* z) {
    for (int i = 0; i < NUM_PLACED; i++)
        if (PLACED[i].spot == spot) {
            float nx, nz;
            dirVec(PLACED[i].dir, &nx, &nz);
            *x = PLACED[i].x + nx * 1.6f; *z = PLACED[i].z + nz * 1.6f;
            return;
        }
    if (spot == SPOT_COOP) { *x = COOP_X - 2.0f; *z = COOP_Z; return; }
    if (spot == SPOT_FISH) { *x = DOCK_X1 - 0.6f; *z = (DOCK_Z0 + DOCK_Z1) * 0.5f; return; }
    *x = 9999; *z = 9999;
}
int c3Spot(const C3State* s) {
    if (s->room) return places3dRoomSpot(s);              // inside the Shop: the counter, the door
    if (c3p.z < 0.0f) return SPOT_NONE;
    int best = SPOT_NONE;
    float bestD = 9.0f;                                   // within 3 units
    for (int sp = SPOT_MARKET; sp < NUM_SPOTS; sp++) {
        if (sp == SPOT_PORTAL && !s->portalOpen) continue;
        if (sp == SPOT_TEMPLE && !s->templeOpen) continue;
        if (sp == SPOT_CART) continue;
        if (sp == SPOT_COOP) continue;                     // co-op is started from the title menu now
        float x, z;
        spotPos(sp, &x, &z);
        float d = (x - c3p.x) * (x - c3p.x) + (z - c3p.z) * (z - c3p.z);
        if (sp == SPOT_FISH && s->bigDock)                 // co-op: anywhere along the wide end
            for (int k = 0; k < DOCK_SPOTS; k++) {
                float dx, dy, dz, dyaw;
                c3DockSpot(k, &dx, &dy, &dz, &dyaw);
                float dk = (dx - c3p.x) * (dx - c3p.x) + (dz - c3p.z) * (dz - c3p.z);
                if (dk < d) d = dk;
            }
        if (sp == SPOT_FISH && d > 2.2f) continue;        // the very end of the dock
        if (sp == SPOT_QUEST) {                           // the Big Job's post next to it opens the Quest Board too
            float dx = BIGJOB_X - c3p.x, dz = BIGJOB_Z - 1.6f - c3p.z, dk = dx * dx + dz * dz;
            if (dk < d) d = dk;
        }
        if (d < bestD) { bestD = d; best = sp; }
    }
    return places3dTownSpot(s, best, bestD);             // Wardrobe, Pet Corner when they're nearer
}
void c3SpotLabel(int spot, float out[3]) {
    if (spot >= NUM_SPOTS) { places3dSpotLabel(spot, out); return; }
    for (int i = 0; i < NUM_PLACED; i++)
        if (PLACED[i].spot == spot) {
            float nx, nz, w, bodyH;
            dirVec(PLACED[i].dir, &nx, &nz);
            out[0] = PLACED[i].x + nx * 0.5f; out[2] = PLACED[i].z + nz * 0.5f;
            placedSize(i, &w, &bodyH, &out[1]);
            return;
        }
    if (spot == SPOT_COOP) { out[0] = COOP_X; out[1] = 3.4f; out[2] = COOP_Z; return; }
    if (spot == SPOT_FISH) { out[0] = DOCK_X1; out[1] = 1.8f; out[2] = DOCK_Z0 + 1; return; }
    out[0] = out[1] = out[2] = 0;
}
const char* c3SpotName(int spot) {
    static const char* const N[NUM_SPOTS] = { "", "MARKETPLACE", "SHOP", "ALCHEMIST", "WORLDS", "REBIRTH", "CO-OP CAMP",
                                              "QUEST BOARD", "STATS BOARD", "TROPHY HALL", "FISHING DOCK", "MERCHANT", "", "GEM CUTTER" };
    if (spot >= NUM_SPOTS) return places3dSpotName(spot);
    return (spot >= 0 && spot < NUM_SPOTS) ? N[spot] : "";
}

// ===================================================================
//  Camera
// ===================================================================
static float shakeAmt;
float c3ShakeScale = 1.0f;
bool  c3HeadBob = true;
void c3Shake(float amount) { amount *= c3ShakeScale; if (amount > shakeAmt) shakeAmt = amount; }

static float caveAmountAt(float z) { return smooth01((0.5f - z) / (ENTRY_LEN + 1.5f)); }

void c3Camera(const C3State* s, C3Camera* cam) {
    float f[3];
    fwdVec(c3p.yaw, c3p.pitch, f);
    float eye[3] = { c3p.x, c3p.y + EYE_H + cart3dLift(0), c3p.z };   // riding: up on the cart's floor
    float want = c3p.thirdPerson ? 3.3f : 0.0f;
    float d = 0.0f;
    if (want > 0.0f) {                                    // back off until something is in the way
        for (d = 0.2f; d < want; d += 0.1f) {
            float x = eye[0] - f[0] * d, y = eye[1] - f[1] * d + CAM_UP * (d / want), z = eye[2] - f[2] * d;
            if (camSolid(s, x, y, z)) { d -= 0.25f; break; }
        }
        if (d < 0.0f) d = 0.0f;
    }
    if (d < c3p.camDist) c3p.camDist = d;                 // snap in, ease out
    else c3p.camDist += (d - c3p.camDist) * 0.15f;
    float k = want > 0 ? c3p.camDist / want : 0;
    cam->eye[0] = eye[0] - f[0] * c3p.camDist;
    cam->eye[1] = eye[1] - f[1] * c3p.camDist + CAM_UP * k;
    cam->eye[2] = eye[2] - f[2] * c3p.camDist;
    cam->yaw = c3p.yaw;
    cam->pitch = c3p.pitch;
    const C3Room* rm = roomOf(s);
    cam->filming = rm && rm->film && rm->film(s, cam->eye, &cam->yaw, &cam->pitch);
    if (shakeAmt > 0.001f) {
        unsigned h = hash32((unsigned)s->frame * 7u + 1);
        cam->eye[0] += (hashf(h) - 0.5f) * shakeAmt;
        cam->eye[1] += (hashf(h + 3) - 0.5f) * shakeAmt;
        shakeAmt *= 0.82f;
    }
    lastEye[0] = cam->eye[0]; lastEye[1] = cam->eye[1]; lastEye[2] = cam->eye[2];
    {   // 1st person: your head goes up and down a little with each step (after lastEye: your aim stays steady)
        static float phase, amt, lastWalk;
        float step = c3p.walk - lastWalk;
        lastWalk = c3p.walk;
        if (step < 0 || step > 1.0f) step = 0;
        bool walking = step > 0.004f && c3p.ground && !c3p.riding && !s->fishing;
        amt += ((walking ? 1.0f : 0.0f) - amt) * 0.12f;
        phase += step * 2.7f < 0.32f ? step * 2.7f : 0.32f;       // about two steps a second; fast walkers top out at three
        if (phase > 6.2831853f) phase -= 6.2831853f;
        if (c3HeadBob && !c3p.thirdPerson && !cam->filming && amt > 0.01f) {
            float side = 0.018f * sinf(phase) * amt;              // left foot, right foot
            cam->eye[0] += cosf(c3p.yaw) * side;
            cam->eye[2] -= sinf(c3p.yaw) * side;
            cam->eye[1] += 0.030f * cosf(phase * 2.0f) * amt;
        }
    }
    float cave = caveAmountAt(cam->eye[2]);
    cam->caveAmount = cave;
    cam->inCave = cave > 0.98f;
    float dark[3] = { 0.02f, 0.02f, 0.035f };
    for (int i = 0; i < 3; i++) cam->fogColor[i] = s->sky[i] + (dark[i] - s->sky[i]) * cave;
    cam->fogNear = 40.0f + (3.5f - 40.0f) * cave;
    cam->fogFar  = 105.0f + (17.0f - 105.0f) * cave;
    if (rm) {                                             // indoors: no sky, the room's own fog
        cam->caveAmount = 1.0f; cam->inCave = true;
        for (int i = 0; i < 3; i++) cam->fogColor[i] = rm->fogColor[i];
        cam->fogNear = rm->fogNear; cam->fogFar = rm->fogFar;
    }
}

// ===================================================================
//  Lighting (per vertex, recomputed every frame)
// ===================================================================
static const C3State* S;           // state of the frame being built
static float camX, camY, camZ, camRX, camRZ;
// Colored lights of this frame: the boss ore's glow and the Boss Gong (set in c3Build).
// glowAt = x, y, z, x stretch (the boss is 8 wide), radius squared
static int   nGlow;
static float glowAt[2][5], glowRgb[2][3];

// Light at a point before the face's shade: l = lamp light (cave darkness + lanterns + helmet
// + glows), c = how far into the cave (0 = outside light only).
static unsigned  lstamp = 1;                               // this frame's lighting (see LCACHE)
static void lightRaw(float x, float y, float z, float c, float l[3]) {
    l[0] = 0.13f; l[1] = 0.12f; l[2] = 0.16f;            // cave darkness
    // lanterns: the cave mouth, and one pair where every floor starts
    static float lz[12], lx[12], zNear, zFar;               // (the same ones for a whole floor: kept from the last corner)
    static int n; static unsigned have;
    if (have != lstamp || z > zNear || z <= zFar) {
        int k0 = z < -ENTRY_LEN ? chunkAt(S, z, NULL) : 0;
        int fi1 = floorIdx(S) + 1;
        n = 0;
        lx[n] = -2.9f; lz[n++] = 0.4f; lx[n] = 2.9f; lz[n++] = 0.4f;
        for (int k = k0 - 1; k <= k0 + 2; k++) {              // (+ 2: boss floors are only 4 long)
            if (k < 1 || k > fi1) continue;
            lx[n] = -6.4f; lz[n++] = zTopS(S, k); lx[n] = 6.4f; lz[n++] = zTopS(S, k);
        }
        zNear = k0 > 0 ? zTopS(S, k0) : 1e9f; zFar = zTopS(S, k0 + 1);
        have = lstamp;
    }
    float dy = y - 2.2f, dy2 = dy * dy;
    for (int i = 0; i < n; i++) {
        float dz = z - lz[i];
        float r2 = dz * dz + dy2;
        if (r2 >= 30.0f) continue;                        // out of this lantern's reach
        float dx = x - lx[i];
        float a = 1.0f - (dx * dx + r2) / 30.0f;
        if (a <= 0) continue;
        a *= 0.95f;
        if (i < 2) { const float* m = entrance3dLight(S->cave); l[0] += a * m[0]; l[1] += a * 0.72f * m[1]; l[2] += a * 0.42f * m[2]; }   // the mouth: lava, cold fire, mushrooms...
        else { l[0] += a; l[1] += a * 0.72f; l[2] += a * 0.42f; }
    }
    {   // your helmet lamp
        float dx = x - c3p.x, hy = y - (c3p.y + EYE_H + 0.2f), dz = z - c3p.z;
        float a = 1.0f - (dx * dx + hy * hy + dz * dz) / 52.0f;
        if (a > 0) { a *= 0.95f; l[0] += a; l[1] += a * 0.93f; l[2] += a * 0.80f; }
    }
    for (int i = 0; i < nGlow; i++) {                     // the boss ore's glow, the Boss Gong
        float dx = (x - glowAt[i][0]) * glowAt[i][3], gy = y - glowAt[i][1], dz = z - glowAt[i][2];
        float a = 1.0f - (dx * dx + gy * gy + dz * dz) / glowAt[i][4];
        if (a > 0) { l[0] += a * glowRgb[i][0]; l[1] += a * glowRgb[i][1]; l[2] += a * glowRgb[i][2]; }
    }
    (void)c;
}

// Neighbouring faces share corners, so each frame's cave lighting is remembered by
// position (most cave corners are lit 3-4 times otherwise). Cleared every c3Build.
#define LCACHE 2048                                        // power of two
// From town, the light inside the cave (out of your helmet lamp's reach) is worked out again only every
// 4th frame, each corner in its own turn: it breathes slowly, and up to 300 corners are in view.
typedef struct { int x, y, z; unsigned stamp; float l[3]; bool glowing; unsigned char keep; float mul, add[3]; } LightSlot;   // (mul, add: a wall corner's glow)
static LightSlot lcache[LCACHE];
static float lkeepZ = -1e9f;                               // deeper than this, light lasts 4 frames (townLight)

// Each c3Build: what the cache holds is out of date, but for the cave seen from town (see LightSlot)
static void newLight(void) {
    static int cave = -1, floor, top;
    bool town = !S->room && camZ > 0.0f;
    if (!town || cave != S->cave || floor != S->floor || top != S->minFloor) lstamp += 4;   // (another place: all of it)
    cave = S->cave; floor = S->floor; top = S->minFloor;
    if (++lstamp < 8) { memset(lcache, 0, sizeof lcache); lstamp = 8; }                      // (it wrapped round)
    lkeepZ = town ? c3p.z - 7.8f : -1e9f;                  // the lamp reaches 7.3 (lightRaw), and you can walk on for 3 frames
}
static LightSlot* lightSlot(float x, float y, float z, float c) {
    int ix = (int)(x * 64.0f + 262144.5f), iy = (int)(y * 64.0f + 262144.5f), iz = (int)(z * 64.0f + 262144.5f);   // (offset: positive, so the cast rounds)
    unsigned h = ((unsigned)ix * 73856093u) ^ ((unsigned)iy * 19349663u) ^ ((unsigned)iz * 83492791u);
    LightSlot* e = &lcache[(h ^ (h >> 13)) & (LCACHE - 1)];
    if (lstamp - e->stamp > e->keep || e->x != ix || e->y != iy || e->z != iz) {
        lightRaw(x, y, z, c, e->l);
        e->keep = z > lkeepZ ? 0 : e->x == ix && e->y == iy && e->z == iz && lstamp - e->stamp <= 4 ? 3 : (h >> 5) & 3;
        e->x = ix; e->y = iy; e->z = iz; e->stamp = lstamp; e->glowing = false;
    }
    return e;
}
static void lightAt(float x, float y, float z, float shade, float out[3]) {
    const C3Room* rm = roomOf(S);
    if (rm && rm->light) { rm->light(x, y, z, shade, out); return; }
    float c = caveAmountAt(z);
    float o[3] = { S->outside[0], S->outside[1], S->outside[2] };
    if (c < 1.0f) meshLampAdd((const float[3]){ x, y, z }, o);     // the lamp posts, at night
    for (int i = 0; i < 3; i++) o[i] *= shade;
    if (c <= 0.001f) { out[0] = o[0]; out[1] = o[1]; out[2] = o[2]; return; }
    const LightSlot* e = lightSlot(x, y, z, c);
    for (int i = 0; i < 3; i++) {
        float v = e->l[i] * shade;
        if (v > 1.25f) v = 1.25f;
        out[i] = o[i] + (v - o[i]) * c;
    }
}

// ---- Where the cave changes type (every 25 floors): chase V1.8.1, no edge to see ----
// The last LEAD_FLOORS floors before the change already show some of the next type, more and more,
// and it takes over in the first SEAM_LAST blocks after (blockart.c's seam walls, blockArtView).
// The living-wall glow and what floats in the air mix the same way.
#define RIDE_SEAM_AHEAD 20
static bool  seamOn;                                       // there's a change in or near view
static int   seamA, seamB, seamZ0, seamLen;                // from / to, where it starts (going down), blocks long
static int seamLook(int k0, int k1) {                      // the first change in floors k0..k1: the floor it starts on (-1: none)
    const C3State* s = S;
    seamOn = false;
    int kv = -1;
    for (int k = k0 < 0 ? 0 : k0; k <= k1 + 1 && s->minFloor + k <= s->maxFloor && !seamOn; k++) {
        // (the first floor after a change still shows the end of it: look back at the floor before too)
        for (int j = k; j >= k - 1 && j >= 0 && !seamOn; j--) {
            int f = s->minFloor + j, last, to = mineLeadsTo(s->cave, f, &last);
            if (to < 0) continue;
            int k2 = last - s->minFloor;                   // the last floor of this type
            kv = k2 - LEAD_FLOORS + 1;
            if (kv < 0) continue;
            seamOn = true;
            seamA = mineSection(s->cave, f); seamB = to;
            seamZ0 = (int)lroundf(zTopS(s, kv));
            seamLen = seamZ0 - (int)lroundf(zTopS(s, k2 + 1)) + (to >= SEC_FINALE ? 0 : SEAM_LAST);   // (all of a finale floor is its own)
            if (seamLen > SEAM_TILES * SEAM_TILE) seamLen = SEAM_TILES * SEAM_TILE;
        }
    }
    return kv;
}
static void seamSync(int here, int k0, int k1) {
    const C3State* s = S;
    int kv = seamLook(k0, k1);
    // On the Mine Cart the next change comes up fast: start on its walls floors ahead, a bit every
    // frame, or they'd all have to be done in the frame you get there
    for (int i = 1; c3p.riding && !seamOn && i <= RIDE_SEAM_AHEAD; i++) {
        int k = c3p.rideDir > 0 ? k0 - i : k1 + 1 + i;
        if (k < 0 || s->minFloor + k > s->floor) break;
        kv = seamLook(k, k);
        if (seamOn && c3p.rideDir > 0) kv = k1 + 1;        // (not in view yet: no rush)
    }
    blockArtView(mineSection(s->cave, s->minFloor + here), seamOn ? seamA : -1, seamB, seamZ0, seamLen, camZ, kv <= k1 ? 2 : c3p.riding);
}
static float seamAt(float z) { return seamOn ? seamMix((seamZ0 - z) / seamLen) : 0.0f; }   // how much of the next type at z
// A wall corner: its light plus the living-wall glow of its cave type (wall3d.c). Each corner's
// glow is worked out once a frame, however many faces meet there.
static void wallLight(int sec, float x, float y, float z, float shade, float out[3]) {
    float c = z < -ENTRY_LEN - 1.0f ? 1.0f : caveAmountAt(z);   // (1: no daylight left in here)
    LightSlot* e = lightSlot(x, y, z, c);
    if (!e->glowing) {
        float t = seamAt(z);
        if (t > 0.0f && t < 1.0f) {
            float m1, a1[3];
            wall3dGlow(seamA, x, y, z, S->frame, &e->mul, e->add);
            wall3dGlow(seamB, x, y, z, S->frame, &m1, a1);
            e->mul += (m1 - e->mul) * t;
            for (int i = 0; i < 3; i++) e->add[i] += (a1[i] - e->add[i]) * t;
        } else wall3dGlow(sec, x, y, z, S->frame, &e->mul, e->add);
        e->glowing = true;
    }
    for (int i = 0; i < 3; i++) {
        float v = e->l[i] * shade;
        if (v > 1.25f) v = 1.25f;
        if (c < 1.0f) { float day = S->outside[i] * shade; v = day + (v - day) * c; }
        v = v * e->mul + e->add[i];
        out[i] = v < 0 ? 0 : v > 1.5f ? 1.5f : v;
    }
}

// ===================================================================
//  Geometry helpers
// ===================================================================
// A face: o = top-left corner, U = right edge, V = down edge (texture space).
static void faceOne(int tex, const float o[3], const float U[3], const float V[3],
                    float u0, float v0, float u1, float v1, float shade, float glow);
// Big faces with a repeating texture are cut into tiles of at most FACE_TILE
// units. The 3DS GPU draws huge triangles (that reach behind the camera) and
// big texture coordinates badly: the ground broke into lines at some angles.
// Each tile's texture coordinates are shifted back near 0 (the texture repeats).
#define FACE_TILE 4.0f
static bool repeats(int tex) { return (tex >= TEX_GRASS && tex <= TEX_DARKWOOD) || (tex >= TEX_WALL && tex <= TEX_ROOF); }
static void face(int tex, const float o[3], const float U[3], const float V[3],
                 float u0, float v0, float u1, float v1, float shade, float glow) {
    if (!repeats(tex)) { faceOne(tex, o, U, V, u0, v0, u1, v1, shade, glow); return; }   // one quad: faceOne checks it
    {   // the whole face off screen: nothing to cut up or light
        float q[4][3];
        for (int k = 0; k < 3; k++) { q[0][k] = o[k]; q[1][k] = o[k] + U[k]; q[2][k] = o[k] + U[k] + V[k]; q[3][k] = o[k] + V[k]; }
        if (meshHidden(q)) return;
    }
    float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
    float tile = FACE_TILE;                        // very big faces (far hills, cliffs) get bigger tiles
    if ((lu > lv ? lu : lv) / 12.0f > tile) tile = (lu > lv ? lu : lv) / 12.0f;
    int nu = repeats(tex) ? (int)ceilf(lu / tile - 0.001f) : 1, nv = repeats(tex) ? (int)ceilf(lv / tile - 0.001f) : 1;
    if (nu < 1) nu = 1;
    if (nv < 1) nv = 1;
    if (nu == 1 && nv == 1 && !repeats(tex)) { faceOne(tex, o, U, V, u0, v0, u1, v1, shade, glow); return; }
    float su[3], sv[3];
    for (int k = 0; k < 3; k++) { su[k] = U[k] / nu; sv[k] = V[k] / nv; }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            float to[3];
            for (int k = 0; k < 3; k++) to[k] = o[k] + su[k] * i + sv[k] * j;
            float a0 = u0 + (u1 - u0) * i / nu, a1 = u0 + (u1 - u0) * (i + 1) / nu;
            float b0 = v0 + (v1 - v0) * j / nv, b1 = v0 + (v1 - v0) * (j + 1) / nv;
            float du = floorf(a0 < a1 ? a0 : a1), dv = floorf(b0 < b1 ? b0 : b1);
            faceOne(tex, to, su, sv, a0 - du, b0 - dv, a1 - du, b1 - dv, shade, glow);
        }
}
static void faceOne(int tex, const float o[3], const float U[3], const float V[3],
                    float u0, float v0, float u1, float v1, float shade, float glow) {
    float p[4][3], uv[4][2], c[4][3];
    for (int i = 0; i < 3; i++) {
        p[0][i] = o[i];
        p[1][i] = o[i] + U[i];
        p[2][i] = o[i] + U[i] + V[i];
        p[3][i] = o[i] + V[i];
    }
    if (meshHidden(p)) return;                     // off screen: don't light it
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0;
    uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    for (int k = 0; k < 4; k++) {
        if (glow > 0) { c[k][0] = c[k][1] = c[k][2] = glow; }
        else lightAt(p[k][0], p[k][1], p[k][2], shade, c[k]);
    }
    meshQuadSeen(tex, p, uv, c);
}
// faceOne with its own texture place for each corner
static void faceCorners(int tex, const float o[3], const float U[3], const float V[3], const float uv[4][2], float shade) {
    float p[4][3], c[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    if (meshHidden(p)) return;
    for (int k = 0; k < 4; k++) lightAt(p[k][0], p[k][1], p[k][2], shade, c[k]);
    meshQuadSeen(tex, p, uv, c);
}
static void faceTint(int tex, const float o[3], const float U[3], const float V[3],
                     float u0, float v0, float u1, float v1, float shade, const float tint[3]) {
    float p[4][3], uv[4][2], c[4][3];
    for (int i = 0; i < 3; i++) {
        p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i];
    }
    if (meshHidden(p)) return;
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0;
    uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    for (int k = 0; k < 4; k++) {
        lightAt(p[k][0], p[k][1], p[k][2], shade, c[k]);
        c[k][0] *= tint[0]; c[k][1] *= tint[1]; c[k][2] *= tint[2];
    }
    meshQuadSeen(tex, p, uv, c);
}

// A piece of a mine section's back wall: lit like faceOne, then the section's
// living-wall glow on top (wall3d.c: flowing magma, shimmering ice, ...)
int c3Detail = C3_DETAIL_HIGH;          // Settings > Graphics detail (cave3d.h)
static void wallUV(int slot, int a, int b, float* u0, float* v0, float* u1, float* v1);
// Walls further than this take their light and glow once, at the middle (the plaza's view into the
// cave). Inside the mine the fog has swallowed them by then: closer, the glow went in square steps
// that didn't match between the floor you dig and the ones before it.
#define WALL_FLAT_DIST 14.0f
// Which wall of the atlas (wallUV) a face shows: its cave type's own, or a seam wall while
// one cave type grows into the next. seam = SEAM_*: the way the face is turned, z = its middle.
static int wallSlot(int sec, int seam, float z) {
    if (seamOn && z < seamZ0 && z > seamZ0 - seamLen)
        return WALL_SLOT_SEAM + (int)((seamZ0 - z) / SEAM_TILE) * NUM_SEAM_DIRS + seam;
    return blockArtWallSlot(sec);
}
// The texture piece comes from where the face sits in the world, along its own U and V (V1.3.1):
// the next face along U always shows the next 16x16 piece, whichever way the face is turned. The
// pieces used to be picked by cell number, which ran backwards on the left wall, the floor and the
// end walls, so their pattern broke at every block edge (chase: walls look split up).
static void wallFace(int sec, int slot, const float o[3], const float U[3], const float V[3], float shade) {
    float p[4][3], uv[4][2], c[4][3], u0, v0, u1, v1;
    for (int i = 0; i < 3; i++) {
        p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i];
    }
    if (meshHidden(p)) return;                                     // (before the UV math: most aren't seen)
    {
        float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
        float a = (o[0] * U[0] + o[1] * U[1] + o[2] * U[2]) / (lu * lu), b = (o[0] * V[0] + o[1] * V[1] + o[2] * V[2]) / (lv * lv);
        wallUV(slot, (int)floorf(a + 0.5f), (int)floorf(b + 0.5f), &u0, &v0, &u1, &v1);
    }
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0;
    uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    float mx = (p[0][0] + p[2][0]) * 0.5f, my = (p[0][1] + p[2][1]) * 0.5f, mz = (p[0][2] + p[2][2]) * 0.5f;
    float ex = mx - camX, ey = my - camY, ez = mz - camZ;
    if (ex * ex + ey * ey + ez * ez > WALL_FLAT_DIST * WALL_FLAT_DIST) {
        wallLight(sec, mx, my, mz, shade, c[0]);
        for (int k = 1; k < 4; k++) { c[k][0] = c[0][0]; c[k][1] = c[0][1]; c[k][2] = c[0][2]; }
    } else
        for (int k = 0; k < 4; k++) wallLight(sec, p[k][0], p[k][1], p[k][2], shade, c[k]);
    meshQuadSeen(TEX_ORES, p, uv, c);
}

// Ore slot (or crack slot) in the blockart atlas: the 32x32 HD art
void c3OreUV(int slot, float uv[4][2]) {
    float px = (float)(BLOCKART_HD_X0 + (slot % 8) * BLOCKART_HD), py = (float)((slot / 8) * BLOCKART_HD);
    float u0 = (px + 0.05f) / ATLAS_W, u1 = (px + BLOCKART_HD - 0.05f) / ATLAS_W;
    float v0 = 1.0f - (py + 0.05f) / ATLAS_H, v1 = 1.0f - (py + BLOCKART_HD - 0.05f) / ATLAS_H;
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0; uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
}
// One 16x16 piece of a section's 64x64 back wall (a, b pick the piece so walls flow).
// The atlas holds the current world's walls (blockArtWallSlot) and the seam walls (wallSlot).
static void wallUV(int slot, int a, int b, float* u0, float* v0, float* u1, float* v1) {
    int px, py;
    blockArtSlotXY(slot, &px, &py);
    px += (a & 3) * 16; py += (b & 3) * 16;
    *u0 = (px + 0.05f) / ATLAS_W; *u1 = (px + 15.95f) / ATLAS_W;
    *v0 = 1.0f - (py + 0.05f) / ATLAS_H; *v1 = 1.0f - (py + 15.95f) / ATLAS_H;
}

// The 6 faces of a unit voxel with its min corner at (x, y, z)
enum { F_PZ, F_NZ, F_PX, F_NX, F_PY, F_NY };
static const float FSHADE[6] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f, 0.5f };
static void voxFace(int f, float x, float y, float z, float s, float o[3], float U[3], float V[3]) {
    memset(U, 0, sizeof(float) * 3); memset(V, 0, sizeof(float) * 3);
    switch (f) {
    case F_PZ: o[0] = x;     o[1] = y + s; o[2] = z + s; U[0] = s;  V[1] = -s; break;
    case F_NZ: o[0] = x + s; o[1] = y + s; o[2] = z;     U[0] = -s; V[1] = -s; break;
    case F_PX: o[0] = x + s; o[1] = y + s; o[2] = z + s; U[2] = -s; V[1] = -s; break;
    case F_NX: o[0] = x;     o[1] = y + s; o[2] = z;     U[2] = s;  V[1] = -s; break;
    case F_PY: o[0] = x;     o[1] = y + s; o[2] = z;     U[0] = s;  V[2] = s;  break;
    default:   o[0] = x;     o[1] = y;     o[2] = z + s; U[0] = s;  V[2] = -s; break;
    }
}

// A box with a repeating texture (uvScale = texture repeats per unit)
static void box(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvScale, float glow) {
    int seen = meshBoxSides(x0, y0, z0, x1, y1, z1, true);
    if (!seen) return;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    struct { float o[3], U[3], V[3]; float w, h; float shade; } F[6] = {
        { { x0, y1, z1 }, { sx, 0, 0 }, { 0, -sy, 0 }, sx, sy, FSHADE[F_PZ] },
        { { x1, y1, z0 }, { -sx, 0, 0 }, { 0, -sy, 0 }, sx, sy, FSHADE[F_NZ] },
        { { x1, y1, z1 }, { 0, 0, -sz }, { 0, -sy, 0 }, sz, sy, FSHADE[F_PX] },
        { { x0, y1, z0 }, { 0, 0, sz }, { 0, -sy, 0 }, sz, sy, FSHADE[F_NX] },
        { { x0, y1, z0 }, { sx, 0, 0 }, { 0, 0, sz }, sx, sz, FSHADE[F_PY] },
        { { x0, y0, z1 }, { sx, 0, 0 }, { 0, 0, -sz }, sx, sz, FSHADE[F_NY] },
    };
    for (int i = 0; i < 6; i++)
        if (seen >> i & 1) face(tex, F[i].o, F[i].U, F[i].V, 0, F[i].h * uvScale, F[i].w * uvScale, 0, F[i].shade, glow);
}

// Camera-facing (around y) sprite from the facade atlas. foot = ground point.
static void billboard(int tex, const FacRect* r, float x, float y, float z, float scale, bool flip, float glow, const float* tint) {
    if (!r || r->w <= 0) return;
    float w = r->w * PX_TO_UNIT * scale, h = r->h * PX_TO_UNIT * scale;
    float below = (r->h - r->foot) * PX_TO_UNIT * scale;
    float cxOff = (r->cx - r->w * 0.5f) * PX_TO_UNIT * scale;     // keep the anchor (feet) on the point
    if (flip) cxOff = -cxOff;
    float bx = x - camRX * cxOff, bz = z - camRZ * cxOff;
    float o[3] = { bx - camRX * w * 0.5f, y + h - below, bz - camRZ * w * 0.5f };
    float U[3] = { camRX * w, 0, camRZ * w }, V[3] = { 0, -h, 0 };
    float u0 = (r->x + 0.02f) / FACADE_ATLAS_W, u1 = (r->x + r->w - 0.02f) / FACADE_ATLAS_W;
    float v0 = 1.0f - (r->y + 0.02f) / FACADE_ATLAS_H, v1 = 1.0f - (r->y + r->h - 0.02f) / FACADE_ATLAS_H;
    if (flip) { float t = u0; u0 = u1; u1 = t; }
    if (tint) faceTint(tex, o, U, V, u0, v0, u1, v1, 1.0f, tint);
    else face(tex, o, U, V, u0, v0, u1, v1, 1.0f, glow);
}
// Misc-atlas sprite facing the camera fully (particles)
static void spriteMisc(int tile, float x, float y, float z, float size, const float col[3]) {
    float u0, v0, u1, v1;
    tex3dMiscUV(tile, &u0, &v0, &u1, &v1);
    // camera right = (camRX, 0, camRZ); camera up ~ world up (good enough for small particles)
    float h = size * 0.5f;
    float p[4][3] = {
        { x - camRX * h, y + h, z - camRZ * h }, { x + camRX * h, y + h, z + camRZ * h },
        { x + camRX * h, y - h, z + camRZ * h }, { x - camRX * h, y - h, z - camRZ * h } };
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    meshQuad(TEX_MISC, p, uv, col);
}

// Misc-atlas sprite facing the camera, w x h, turned by rot in the view plane (ambient particles)
static void spriteMiscEx(int tile, float x, float y, float z, float w, float h, float rot, const float col[3]) {
    float u0, v0, u1, v1;
    tex3dMiscUV(tile, &u0, &v0, &u1, &v1);
    float cr = cosf(rot), sr = sinf(rot), hw = w * 0.5f, hh = h * 0.5f;
    static const float K[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    float p[4][3];
    for (int i = 0; i < 4; i++) {
        float a = K[i][0] * hw, b = K[i][1] * hh;
        float rx = a * cr - b * sr, uy = a * sr + b * cr;      // along camera right / world up
        p[i][0] = x + camRX * rx; p[i][1] = y + uy; p[i][2] = z + camRZ * rx;
    }
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    meshQuad(TEX_MISC, p, uv, col);
}

// ===================================================================
//  Effects
// ===================================================================
#define MAX_DEBRIS 72
typedef struct { float x, y, z, vx, vy, vz; int life, slot; float size; bool spark; float r, g, b; } Debris;
static Debris deb[MAX_DEBRIS];
static int debNext;

static void addDebris(float x, float y, float z, float vx, float vy, float vz, int life, int slot, float size, bool spark,
                      float r, float g, float b) {
    Debris* d = &deb[debNext];
    debNext = (debNext + 1) % MAX_DEBRIS;
    d->x = x; d->y = y; d->z = z; d->vx = vx; d->vy = vy; d->vz = vz;
    d->life = life; d->slot = slot; d->size = size; d->spark = spark; d->r = r; d->g = g; d->b = b;
}
void c3BreakFx(const C3State* s, int cx, int cy, int ore, int count) {
    float c[3];
    c3CellCenter(s, cx, cy, c);
    unsigned seed = (unsigned)(s->frame * 131 + cx * 17 + cy * 3);
    for (int i = 0; i < count; i++) {
        float a = hashf(seed + i * 3) * 6.283f, up = 0.05f + hashf(seed + i * 3 + 1) * 0.09f;
        float sp = 0.03f + hashf(seed + i * 3 + 2) * 0.05f;
        addDebris(c[0] + (hashf(seed + i) - 0.5f) * 0.6f, c[1] + (hashf(seed + i + 9) - 0.5f) * 0.6f, c[2] + 0.3f,
                  cosf(a) * sp, up, sinf(a) * sp + 0.02f, 50 + (int)(hashf(seed + i + 5) * 30), ore, 0.16f + hashf(seed + i + 7) * 0.12f,
                  false, 1, 1, 1);
    }
}
void c3HitFx(const C3State* s, int cx, int cy, bool crit) {
    float c[3];
    c3CellCenter(s, cx, cy, c);
    // pull the chips to the face you're looking at
    float f[3];
    fwdVec(c3p.yaw, c3p.pitch, f);
    float px = c[0] - f[0] * 0.55f, py = c[1] - f[1] * 0.55f, pz = c[2] - f[2] * 0.55f;
    unsigned seed = (unsigned)(s->frame * 977 + cx * 31 + cy * 7);
    int n = crit ? 10 : 3;
    for (int i = 0; i < n; i++) {
        float a = hashf(seed + i) * 6.283f;
        addDebris(px, py, pz, cosf(a) * 0.04f - f[0] * 0.03f, 0.03f + hashf(seed + i + 1) * 0.05f, sinf(a) * 0.04f - f[2] * 0.03f,
                  crit ? 26 : 16, 0, crit ? 0.35f : 0.18f, true, 1.0f, crit ? 0.85f : 0.95f, crit ? 0.3f : 0.7f);
    }
    if (crit) c3Shake(0.18f);
    else c3Shake(0.035f);
}
void c3Tick(const C3State* s) {
    (void)s;
    for (int i = 0; i < MAX_DEBRIS; i++) {
        Debris* d = &deb[i];
        if (d->life <= 0) continue;
        d->life--;
        d->x += d->vx; d->y += d->vy; d->z += d->vz;
        d->vy -= d->spark ? 0.004f : 0.009f;
        if (d->y < d->size * 0.5f) { d->y = d->size * 0.5f; d->vy = -d->vy * 0.35f; d->vx *= 0.7f; d->vz *= 0.7f; }
    }
    if (c3p.swing > 0) c3p.swing--;
    cart3dTick(s);                                 // the Mine Cart's trips and rides (cart3d.c)
}

// The Mine Cart's track (cart3d.c), z0 < z1: down the right-hand side of the tunnel
static void railRun(float z0, float z1) {
    float tu0, tv0, tu1, tv1;
    tex3dMiscUV(MT_RAIL, &tu0, &tv0, &tu1, &tv1);
    const float x0 = CART3D_X - 0.5f, x1 = CART3D_X + 0.5f;
    for (float z = z0; z < z1 - 0.01f; z += 1.0f) {
        float ze = z + 1.0f > z1 ? z1 : z + 1.0f;
        float p[4][3] = { { x0, 0.04f, z }, { x1, 0.04f, z }, { x1, 0.04f, ze }, { x0, 0.04f, ze } };
        float uv[4][2] = { { tu0, tv0 }, { tu1, tv0 }, { tu1, tv0 + (tv1 - tv0) * (ze - z) }, { tu0, tv0 + (tv1 - tv0) * (ze - z) } };
        float c[3];
        lightAt(CART3D_X, 0, (z + ze) * 0.5f, 0.9f, c);
        meshQuad(TEX_MISC, p, uv, c);
    }
}

// ===================================================================
//  Building the frame
// ===================================================================
static const FacRect* FR;          // facade rects of this frame

// The rock face past the current floor: the next floor's first layer of blocks, as real ores,
// so the mine looks endless (main.c rolls the next floor ahead of time; what you see is what
// you get). A boss floor next shows its chamber instead: the boss ore's face glowing in a
// timber frame with red lanterns. After a world's last floor it's plain rock.
// (Bare rock is this floor's own, so the corner it makes with the walls doesn't show.)
static void buildNextFace(float z0, int sec) {
    const C3State* s = S;
    float o[3], U[3], V[3], uv[4][2];
    const float zf = z0 - curD(s);                                 // the face's plane
    bool boss = s->nextBoss && s->nextGrid && s->nextBossType > 0;
    float pulse = 0.5f + 0.5f * sinf(s->frame * 0.07f);
    int bx0 = s->bossCells > 0 ? s->bossX0 : 3, bx1 = s->bossCells > 0 ? s->bossX0 + s->bossCells : 11;
    for (int y3 = 0; y3 < CHUNK_H; y3++)
        for (int x3 = 0; x3 < CHUNK_W; x3++) {
            if (vox(s, x3, y3, curD(s) - 1)) continue;
            voxFace(F_PZ, -CHUNK_W * 0.5f + x3, (float)y3, zf - 1, 1, o, U, V);
            if (boss && x3 >= bx0 && x3 < bx1) {                   // the boss ore, breathing a red glow
                float tint[3] = { 1.0f + 0.5f * pulse, 0.78f + 0.14f * pulse, 0.74f + 0.1f * pulse };
                c3OreUV(s->nextBossType, uv);
                faceTint(TEX_ORES, o, U, V, uv[0][0], uv[0][1], uv[2][0], uv[2][1], 0.72f, tint);
                continue;
            }
            int ore = (!boss && s->nextGrid) ? s->nextGrid[c3Row(y3, 0) * C3_COLS + x3] : 0;
            if (ore > 0) {                                         // a real block of the next floor
                static const float T[3] = { 0.86f, 0.86f, 0.86f };
                c3OreUV(ore, uv);
                faceTint(TEX_ORES, o, U, V, uv[0][0], uv[0][1], uv[2][0], uv[2][1], 0.68f, T);
                continue;
            }
            wallFace(sec, blockArtWallSlot(sec), o, U, V, boss ? 0.42f : 0.68f);
        }
    if (boss) {                                                    // the chamber's frame + lanterns
        const float H = (float)CHUNK_H, xl = -CHUNK_W * 0.5f + bx0, xr = -CHUNK_W * 0.5f + bx1;
        box(TEX_DARKWOOD, xl - 0.32f, 0.0f, zf, xl, H, zf + 0.32f, 0.5f, 0);
        box(TEX_DARKWOOD, xr, 0.0f, zf, xr + 0.32f, H, zf + 0.32f, 0.5f, 0);
        box(TEX_DARKWOOD, xl - 0.4f, H - 0.34f, zf, xr + 0.4f, H, zf + 0.36f, 0.5f, 0);
        float lc[3] = { 1.5f + 0.4f * pulse, 0.45f + 0.15f * pulse, 0.3f };
        spriteMisc(MT_LANTERN, xl - 0.55f, H - 1.0f, zf + 0.3f, 0.42f, lc);
        spriteMisc(MT_LANTERN, xr + 0.55f, H - 1.0f, zf + 0.3f, 0.42f, lc);
        for (int i = 0; i < 6; i++) {                              // embers drifting up in front of it
            unsigned h = hash32((unsigned)(i * 7919 + 17));
            float age = (float)((s->frame + (int)(h % 240u)) % 240) / 240.0f;
            float col[3] = { 1.7f, 0.5f + 0.3f * age, 0.2f };
            float sz = 0.09f * (1.0f - age) + 0.02f;
            spriteMisc(MT_SPARK, xl + 0.5f + hashf(h) * (xr - xl - 1.0f), 0.2f + age * (H - 0.6f), zf + 0.15f + hashf(h + 1) * 0.5f, sz, col);
        }
    }
}

// Far walls of the other floors are built from 2 x 2 wall pieces past this distance (V1.5.3)
static const float WALL_MERGE_BY_DETAIL[3] = { 6.0f, 9.0f, 14.0f };   // Low / Medium / High

// One whole wall of a floor you're not digging: cells (a, b) in [a0, a1] x [b0, b1], each at
// base + a U + b V (the same a, b wallFace works out for its texture piece). Looks just like
// calling wallFace for every cell, but neighbouring cells share their corners' light and view
// tests (each corner is worked out once, the first time a cell needs it), and past
// WALL_MERGE_BY_DETAIL each 2 x 2 block of cells is one quad: the wall art is a 4 x 4 grid of
// 16 px pieces, so a block is one 32 px piece of it.
#define WG_MAX 16
static void wallGrid(int sec, int slot, const float base[3], const float U[3], const float V[3], int a0, int a1, int b0, int b1, float shade) {
    static float vp[WG_MAX + 1][WG_MAX + 1][3], vc[WG_MAX + 1][WG_MAX + 1][3];     // corners: where, their light
    static short vk[WG_MAX + 1][WG_MAX + 1];                                       // their view code
    static unsigned char have[WG_MAX + 1][WG_MAX + 1];                             // 1 = place + code, 2 = light
    if (a1 - a0 >= WG_MAX || b1 - b0 >= WG_MAX) return;
    int det = c3Detail < 0 ? 0 : c3Detail > 2 ? 2 : c3Detail;
    const float md = WALL_MERGE_BY_DETAIL[det] * WALL_MERGE_BY_DETAIL[det];
    memset(have, 0, sizeof have);
    int sx, sy;
    blockArtSlotXY(slot, &sx, &sy);
    const float px0 = (float)sx, py0 = (float)sy;
    Vtx3* run;
    int room = meshRun(TEX_ORES, &run), used = 0;
    if (!run) return;
    const float oz = meshOriginZ();
    const int a0all = a0, a1all = a1;
    for (int b = b0; b <= b1; b++) {
        if (b == b0 || (b & 1) == 0) {                             // a strip of 2 rows all off screen (or hidden
            int s0 = b, s1 = b == b0 && (b & 1) ? b : b + 1;       // by the tunnel's hole from town): skip it whole
            if (s1 > b1) s1 = b1;
            float lo[3], hi[3];
            for (int i = 0; i < 3; i++) {
                float p0 = base[i] + a0all * U[i] + s0 * V[i], p1 = base[i] + (a1all + 1) * U[i] + (s1 + 1) * V[i];
                lo[i] = fminf(p0, p1) - 0.01f; hi[i] = fmaxf(p0, p1) + 0.01f;
            }
            if (!meshBoxView(lo[0], lo[1], lo[2], hi[0], hi[1], hi[2])) { b = s1; continue; }
            float n0, n1, f0, f1, ny0, ny1;                        // floors and ceilings seen from town: only the columns that
            a0 = a0all; a1 = a1all;                                // show through the tunnel's hole (whole 2 x 2 blocks)
            if (U[0] == 1.0f && meshPortalRange(hi[2], &n0, &n1, &ny0, &ny1) && meshPortalRange(lo[2], &f0, &f1, &ny0, &ny1)) {
                int l = (int)floorf(fminf(n0, f0) - 0.1f) & ~1, r = (int)floorf(fmaxf(n1, f1) + 0.1f) | 1;
                if (l > a0) a0 = l;
                if (r < a1) a1 = r;
            }
        }
        int bb = b & ~1;
        for (int a = a0; a <= a1; a++) {
            int ba = a & ~1, n = 1;                                // the 2 x 2 block this cell is in
            if (ba >= a0 && ba + 1 <= a1 && bb >= b0 && bb + 1 <= b1) {
                float cx = base[0] + (ba + 1) * U[0] + (bb + 1) * V[0] - camX;
                float cy = base[1] + (ba + 1) * U[1] + (bb + 1) * V[1] - camY;
                float cz = base[2] + (ba + 1) * U[2] + (bb + 1) * V[2] - camZ;
                if (cx * cx + cy * cy + cz * cz > md) {
                    if (a != ba || b != bb) continue;
                    n = 2;
                }
            }
            int ia = a - a0all, ib = b - b0;
            const int ca[4] = { ia, ia + n, ia + n, ia }, cb[4] = { ib, ib, ib + n, ib + n };   // corners, in wallFace's order
            int code = ~0;
            for (int k = 0; k < 4; k++) {
                int x = ca[k], y = cb[k];
                if (!have[y][x]) {
                    for (int i = 0; i < 3; i++) vp[y][x][i] = base[i] + (a0all + x) * U[i] + (b0 + y) * V[i];
                    vk[y][x] = (short)meshPointCode(vp[y][x]);
                    have[y][x] = 1;
                }
                code &= vk[y][x];
            }
            if (code) continue;
            if (used >= room) break;
            Vtx3* o = run + used++ * 4;
            float px = px0 + (a & 3) * 16, py = py0 + (b & 3) * 16, sz = n * 16 - 0.05f;
            float u0 = (px + 0.05f) / ATLAS_W, u1 = (px + sz) / ATLAS_W, v0 = 1.0f - (py + 0.05f) / ATLAS_H, v1 = 1.0f - (py + sz) / ATLAS_H;
            o[0].u = o[3].u = u0; o[1].u = o[2].u = u1; o[0].v = o[1].v = v0; o[2].v = o[3].v = v1;
            const float *p0 = vp[ib][ia], *p2 = vp[ib + n][ia + n];
            float mx = (p0[0] + p2[0]) * 0.5f, my = (p0[1] + p2[1]) * 0.5f, mz = (p0[2] + p2[2]) * 0.5f;
            float ex = mx - camX, ey = my - camY, ez = mz - camZ, mc[3];
            bool flat = ex * ex + ey * ey + ez * ez > WALL_FLAT_DIST * WALL_FLAT_DIST;   // (see wallFace)
            if (flat) wallLight(sec, mx, my, mz, shade, mc);
            for (int k = 0; k < 4; k++, o++) {
                int x = ca[k], y = cb[k];
                const float *p = vp[y][x], *c = flat ? mc : vc[y][x];
                if (!flat && have[y][x] == 1) {
                    wallLight(sec, p[0], p[1], p[2], shade, vc[y][x]);
                    have[y][x] = 2;
                }
                o->x = p[0]; o->y = p[1]; o->z = p[2] - oz;
                o->r = c[0]; o->g = c[1]; o->b = c[2];
            }
        }
    }
    meshRunEnd(TEX_ORES, used);
}

static void buildChunkShell(int k, bool current) {
    const C3State* s = S;
    int f = s->minFloor + k;
    int sec = mineSection(s->cave, f);
    float z0 = zTopS(s, k);
    float o[3], U[3], V[3];
    const int D = lenAt(s, k);                                     // 6-8 long (boss floors 4)
    if (!current) {                                                // nothing dug here: whole walls
        int zt = (int)lroundf(z0), hw = CHUNK_W / 2;
        static const float UX[3] = { 1, 0, 0 }, UZ[3] = { 0, 0, 1 }, UNZ[3] = { 0, 0, -1 }, VNY[3] = { 0, -1, 0 };
        const float bFloor[3] = { 0, 0, 0 }, bCeil[3] = { 0, (float)CHUNK_H, 0 };
        const float bLeft[3] = { (float)-hw, 0, 0 }, bRight[3] = { (float)hw, 0, 0 };
        for (int z1 = zt, zb; z1 > zt - D; z1 = zb) {               // cut where the wall's art changes (see wallSlot)
            zb = zt - D;
            if (seamOn && z1 > seamZ0) zb = zb > seamZ0 ? zb : seamZ0;
            else if (seamOn && z1 > seamZ0 - seamLen) {
                int next = seamZ0 - ((seamZ0 - z1) / SEAM_TILE + 1) * SEAM_TILE;
                if (next < seamZ0 - seamLen) next = seamZ0 - seamLen;
                if (zb < next) zb = next;
            }
            float zm = zb + 0.5f;
            wallGrid(sec, wallSlot(sec, SEAM_FLOOR, zm), bFloor, UX, UZ, -hw, hw - 1, zb, z1 - 1, 0.62f);       // floor (o = (a, 0, b))
            wallGrid(sec, wallSlot(sec, SEAM_CEIL, zm), bCeil, UX, UNZ, -hw, hw - 1, -z1, -zb - 1, 0.45f);      // ceiling (o = (a, H, -b))
            wallGrid(sec, wallSlot(sec, SEAM_LEFT, zm), bLeft, UNZ, VNY, -z1, -zb - 1, -CHUNK_H, -1, 0.8f);     // left wall (o = (-7, -b, -a))
            wallGrid(sec, wallSlot(sec, SEAM_RIGHT, zm), bRight, UZ, VNY, zb, z1 - 1, -CHUNK_H, -1, 0.75f);     // right wall (o = (7, -b, a))
        }
    } else
    for (int z3 = 0; z3 < D; z3++) {
        float wz = z0 - z3 - 1;                                    // min z of this slice
        // Seen from town only the part of this slice behind the tunnel's hole can show (V1.5.3:
        // most of every floor used to be lit and tested quad by quad, then thrown away)
        float rx0 = -99.0f, rx1 = 99.0f, ry0 = -99.0f, ry1 = 99.0f, ax0, ax1, ay0, ay1, bx0, bx1, by0, by1;
        if (meshPortalRange(wz, &ax0, &ax1, &ay0, &ay1) && meshPortalRange(wz + 1.0f, &bx0, &bx1, &by0, &by1)) {
            const float M = 0.3f;
            rx0 = fminf(ax0, bx0) - M; rx1 = fmaxf(ax1, bx1) + M;
            ry0 = fminf(ay0, by0) - M; ry1 = fmaxf(ay1, by1) + M;
        }
        bool floorSeen = ry0 <= 0.0f, ceilSeen = ry1 >= (float)CHUNK_H;
        for (int x3 = 0; x3 < CHUNK_W; x3++) {
            float wx = -CHUNK_W * 0.5f + x3;
            if (wx + 1.0f < rx0 || wx > rx1) continue;
            bool bossHere = current && inBossVox(s, x3, z3);       // the boss ore is beveled: show the floor + ceiling round it
            if (floorSeen && (!current || !vox(s, x3, 0, z3) || bossHere)) {      // floor
                voxFace(F_PY, wx, -1, wz, 1, o, U, V);
                wallFace(sec, wallSlot(sec, SEAM_FLOOR, wz + 0.5f), o, U, V, 0.62f);
            }
            if (ceilSeen && (!current || !vox(s, x3, CHUNK_H - 1, z3) || bossHere)) {   // ceiling
                voxFace(F_NY, wx, CHUNK_H, wz, 1, o, U, V);
                wallFace(sec, wallSlot(sec, SEAM_CEIL, wz + 0.5f), o, U, V, 0.45f);
            }
        }
        bool leftSeen = rx0 <= -CHUNK_W * 0.5f, rightSeen = rx1 >= CHUNK_W * 0.5f;
        for (int y3 = 0; y3 < CHUNK_H; y3++) {                     // side walls
            if (y3 + 1.0f < ry0 || y3 > ry1) continue;
            if (leftSeen && (!current || !vox(s, 0, y3, z3))) {
                voxFace(F_PX, -CHUNK_W * 0.5f - 1, (float)y3, wz, 1, o, U, V);
                wallFace(sec, wallSlot(sec, SEAM_LEFT, wz + 0.5f), o, U, V, 0.8f);
            }
            if (rightSeen && (!current || !vox(s, CHUNK_W - 1, y3, z3))) {
                voxFace(F_NX, CHUNK_W * 0.5f, (float)y3, wz, 1, o, U, V);
                wallFace(sec, wallSlot(sec, SEAM_RIGHT, wz + 0.5f), o, U, V, 0.75f);
            }
        }
    }
    if (current) buildNextFace(z0, sec);                       // the rock at the far end: the next floor's first layer
    if (k >= 1) {                                                  // a pair of lanterns on wooden arms where every floor starts
        const float H = (float)CHUNK_H;                            // (V1.8.1: the timber arch is gone, it marked every floor)
        box(TEX_DARKWOOD, -7.0f, H - 0.62f, z0 - 0.05f, -6.38f, H - 0.52f, z0 + 0.05f, 0.5f, 0);
        box(TEX_DARKWOOD, 6.38f, H - 0.62f, z0 - 0.05f, 7.0f, H - 0.52f, z0 + 0.05f, 0.5f, 0);
        float lc[3] = { 1.3f, 1.2f, 1.0f };
        spriteMisc(MT_LANTERN, -6.45f, H - 0.85f, z0, 0.42f, lc);
        spriteMisc(MT_LANTERN, 6.45f, H - 0.85f, z0, 0.42f, lc);
    }
    if (!current) railRun(z0 - D, z0);     // the Mine Cart's rails (cart3d.c)
}

static void buildCurrentOres(void) {
    const C3State* s = S;
    int k = floorIdx(s);
    float z0 = zTopS(s, k);
    float pulse = 1.18f + 0.18f * sinf(s->frame * 0.25f);
    float o[3], U[3], V[3], uv[4][2];
    const int D = curD(s);
    // which cells are solid, with a border round them (shut everywhere but at the front):
    // each block looks at its 6 neighbours, and most of a floor is buried rock
    static unsigned char occ[C3_ROWS / CHUNK_H + 2][CHUNK_H + 2][CHUNK_W + 2];
    memset(occ, 1, sizeof occ);
    memset(occ[0], 0, sizeof occ[0]);
    for (int z3 = 0; z3 < D; z3++)
        for (int y3 = 0; y3 < CHUNK_H; y3++)
            for (int x3 = 0; x3 < CHUNK_W; x3++) occ[z3 + 1][y3 + 1][x3 + 1] = vox(s, x3, y3, z3);
    for (int z3 = 0; z3 < D; z3++)
        for (int y3 = 0; y3 < CHUNK_H; y3++)
            for (int x3 = 0; x3 < CHUNK_W; x3++) {
                const unsigned char* oc = &occ[z3 + 1][y3 + 1][x3 + 1];
                if (!*oc) continue;
                enum { OY = CHUNK_W + 2, OZ = (CHUNK_W + 2) * (CHUNK_H + 2) };
                bool open[6] = { !oc[-OZ], !oc[OZ], !oc[1], !oc[-1], !oc[OY], !oc[-OY] };
                if (!open[0] && !open[1] && !open[2] && !open[3] && !open[4] && !open[5]) continue;
                if (inBossVox(s, x3, z3)) continue;                 // the boss is one giant ore (boss3d.c)
                int row = c3Row(y3, z3), idx = row * C3_COLS + x3;
                bool boss = inBossCell(s, x3, row);
                int ore = boss ? s->bossType : s->grid[idx];
                bool chest = !boss && x3 == s->chestX && row == s->chestY;
                float tint[3] = { 1, 1, 1 };
                int crack = 0;
                int mh = s->maxHp[idx], h = s->hp[idx];
                if (!boss && mh > 0 && h < mh) {                           // damaged: darker + cracks (like 2D)
                    int left = (int)(100LL * h / mh);
                    float f = (55 + 45 * left / 100) / 100.0f;
                    tint[0] = tint[1] = tint[2] = f;
                    crack = blockCrackStage(h, mh);
                }
                if (boss && s->bossFlash > 0) { tint[0] = 1.6f; tint[1] = tint[2] = 0.8f; }
                bool target = x3 == s->targetCx && row == s->targetCy;
                bool mate = false;                                         // a co-op teammate aims at it
                for (int m = 0; m < C3_MATES && !mate; m++) mate = s->mate[m].on && x3 == s->mate[m].cx && row == s->mate[m].cy;
                if (target) { tint[0] *= pulse; tint[1] *= pulse; tint[2] *= pulse; }
                else if (mate) { tint[0] *= 0.9f; tint[1] *= 1.1f; tint[2] *= 1.35f; }
                float wx = -CHUNK_W * 0.5f + x3, wy = (float)y3, wz = z0 - z3 - 1;
                for (int fc = 0; fc < 6; fc++) {
                    if (!open[fc]) continue;
                    voxFace(fc, wx, wy, wz, 1, o, U, V);
                    if (chest) {
                        float u0, v0, u1, v1;
                        int r = s->chestRarity < 0 ? 0 : s->chestRarity > 4 ? 4 : s->chestRarity;
                        tex3dMiscUV(((fc == F_PZ) ? MT_CHEST_FRONT : MT_CHEST_SIDE) + r, &u0, &v0, &u1, &v1);
                        faceTint(TEX_MISC, o, U, V, u0, v0, u1, v1, FSHADE[fc], tint);
                    } else {
                        c3OreUV(ore, uv);
                        faceTint(TEX_ORES, o, U, V, uv[0][0], uv[0][1], uv[2][0], uv[2][1], FSHADE[fc], tint);
                    }
                    if (crack > 0) {                                        // crack overlay just in front
                        float n[3] = { 0, 0, 0 };
                        static const int AX[6] = { 2, 2, 0, 0, 1, 1 };
                        static const float SG[6] = { 1, -1, 1, -1, 1, -1 };
                        n[AX[fc]] = SG[fc] * 0.012f;
                        float oo[3] = { o[0] + n[0], o[1] + n[1], o[2] + n[2] };
                        float cu[4][2];
                        c3OreUV(SLOT_CRACK + crack - 1, uv);
                        // turned and flipped by where the block is, so no two neighbours crack alike
                        // (the same on every screen in co-op, and it stays put while the cracks grow)
                        unsigned turn = hash32((unsigned)(s->floor * 911 + idx * 37 + fc * 5)) >> 9;
                        for (int i = 0; i < 4; i++) {
                            int from = (int)((turn & 4 ? 4u - (unsigned)i : (unsigned)i) + (turn & 3)) & 3;
                            cu[i][0] = uv[from][0]; cu[i][1] = uv[from][1];
                        }
                        faceCorners(TEX_ORES, oo, U, V, cu, FSHADE[fc]);
                    }
                }
            }
    // golden floor: sparkles on the gold
    if (s->golden && !s->cleared) {
        for (int i = 0; i < 10; i++) {
            unsigned h = hash32((unsigned)(i * 7919 + (s->frame / 9) * 104729));
            int x3 = h % CHUNK_W, y3 = (h >> 8) % CHUNK_H, z3 = (h >> 12) % D;
            if (!vox(s, x3, y3, z3) || (z3 > 0 && vox(s, x3, y3, z3 - 1))) continue;
            float col[3] = { 1.4f, 1.25f, 0.8f };
            float sz = 0.12f + 0.2f * fabsf(sinf(s->frame * 0.2f + i));
            spriteMisc(MT_SPARK, -CHUNK_W * 0.5f + x3 + 0.2f + hashf(h) * 0.6f, y3 + 0.2f + hashf(h + 1) * 0.6f, z0 - z3 + 0.03f, sz, col);
        }
    }
}

// ---- Living walls: glints and floating motes near the camera (wall3d.c) ----
static int wallSecAt(float z, float* halfW) {             // the section of the open cave at z
    const C3State* s = S;
    if (z > -0.2f) return -1;
    if (z > -ENTRY_LEN) { *halfW = ENTRY_HALF_W; return mineSection(s->cave, s->minFloor); }
    int k = chunkAt(s, z, NULL);
    if (k > floorIdx(s)) return -1;
    *halfW = CHUNK_W * 0.5f;
    int sl = (int)floorf(z * 0.5f);                       // where one cave type turns into the next: each 2-block slice is one of them
    float t = seamAt(sl * 2 + 1.0f);
    if (t > 0.0f && t < 1.0f) return hashf((unsigned)(sl * 733 + 90001)) < t ? seamB : seamA;
    return mineSection(s->cave, s->minFloor + k);
}
static bool wallAir(float x, float y, float z) {          // nothing solid at this point (ore blocks, the boss)
    const C3State* s = S;
    if (z > -ENTRY_LEN) return true;
    int k = chunkAt(s, z, NULL), fi = floorIdx(s);
    if (k < fi) return true;
    if (k > fi) return false;
    int z3 = (int)(zTopS(s, k) - z), x3 = (int)floorf(x + CHUNK_W * 0.5f), y3 = (int)floorf(y);
    if (z3 < 0 || z3 >= curD(s) || x3 < 0 || x3 >= CHUNK_W || y3 < 0 || y3 >= CHUNK_H) return true;
    return !vox(s, x3, y3, z3);
}
static void buildWallMotes(const C3Camera* cam) {
    WallMote m[WALL3D_MAX_MOTES];
    if (c3Detail == C3_DETAIL_LOW) return;                         // Low detail: no wall glints / embers
    int n = wall3dMotes(S->frame, cam->eye, -sinf(cam->yaw), -cosf(cam->yaw), wallSecAt, wallAir, m);
    if (c3Detail == C3_DETAIL_MED) n = (n + 1) / 2;
    for (int i = 0; i < n; i++) spriteMisc(m[i].tile, m[i].x, m[i].y, m[i].z, m[i].size, m[i].col);
}

static void buildEntrance(void) {
    const C3State* s = S;
    int sec = mineSection(s->cave, s->minFloor);
    float o[3], U[3], V[3];
    for (int z = 0; z < (int)ENTRY_LEN; z++) {
        float wz = -1.0f - z;
        for (int x = -2; x < 2; x++) {
            voxFace(F_PY, (float)x, -1, wz, 1, o, U, V); wallFace(sec, blockArtWallSlot(sec), o, U, V, 0.62f);
            voxFace(F_NY, (float)x, 3, wz, 1, o, U, V);  wallFace(sec, blockArtWallSlot(sec), o, U, V, 0.45f);
        }
        for (int y = 0; y < 3; y++) {
            voxFace(F_PX, -3.0f, (float)y, wz, 1, o, U, V); wallFace(sec, blockArtWallSlot(sec), o, U, V, 0.8f);
            voxFace(F_NX, 2.0f, (float)y, wz, 1, o, U, V);  wallFace(sec, blockArtWallSlot(sec), o, U, V, 0.75f);
        }
    }
    // the first floor chunk's front wall around the opening (only seen from in there: the tunnel is as wide as the opening)
    if (camZ < -ENTRY_LEN + 0.5f)
    for (int y = 0; y < CHUNK_H; y++)
        for (int x = -7; x < 7; x++) {
            if (x >= -2 && x < 2 && y < (int)ENTRY_H) continue;      // the opening (the floors are taller: wall over it)
            voxFace(F_PZ, (float)x, (float)y, -ENTRY_LEN - 1, 1, o, U, V);
            wallFace(sec, blockArtWallSlot(sec), o, U, V, 0.68f);
        }
    {                                                              // the Mine Cart's rails out of the mine + a buffer stop
        railRun(-ENTRY_LEN, CART3D_RAIL_END);
        box(TEX_DARKWOOD, CART3D_X - 0.6f, 0.0f, CART3D_RAIL_END, CART3D_X + 0.6f, 0.45f, CART3D_RAIL_END + 0.35f, 0.5f, 0);
        box(TEX_DARKWOOD, CART3D_X - 0.5f, 0.45f, CART3D_RAIL_END + 0.05f, CART3D_X - 0.3f, 0.75f, CART3D_RAIL_END + 0.3f, 0.5f, 0);
        box(TEX_DARKWOOD, CART3D_X + 0.3f, 0.45f, CART3D_RAIL_END + 0.05f, CART3D_X + 0.5f, 0.75f, CART3D_RAIL_END + 0.3f, 0.5f, 0);
    }
}

// part 1: the buildings, the boards' frames (bldg3d.c) and the portals' stone (static town layer); part 2: the portals' light
static void buildPlaced(int part) {
    for (int i = 0; i < NUM_PLACED; i++) {
        const Placed* p = &PLACED[i];
        if (!placedShown(S, i) || i == PL_WAGON) continue;         // the wagon: places3d.c buildWagon
        if (i == PL_PORTAL || i == PL_TEMPLE) {                    // portals3d.c
            if (part == 1) portals3dBuildStatic(i == PL_PORTAL ? 0 : 1, p->x, p->z, p->dir);
            else portals3dBuild(i == PL_PORTAL ? 0 : 1, p->x, p->z, p->dir, S);
        } else if (part == 1) bldg3dBuild(p->bldg, S, p->x, p->z, p->dir);
    }
}

// The town is split in two (perf, V1.3.1): everything that never moves is baked once into
// mesh3d's static layer (buildTownStatic) and only drawn per frame; buildTownDynamic is what
// still gets built every frame (water, portals, Pet Corner pets, board writing, the skyline).
static void buildTrees(void);
static void buildTownStatic(void) {
    const C3State* s = S;
    // ground
    for (int gx = 0; gx < 4; gx++)                                 // split so the lighting has enough vertices
        for (int gz = 0; gz < 4; gz++) {
            float oo[3] = { -60 + gx * (RIVER_X0 + 60) / 4, 0, gz * 15.0f };
            float UU[3] = { (RIVER_X0 + 60) / 4, 0, 0 }, VV[3] = { 0, 0, 15 };
            face(TEX_GRASS, oo, UU, VV, oo[0] / 4, oo[2] / 4, (oo[0] + UU[0]) / 4, (oo[2] + 15) / 4, 1.0f, 0);
        }
    {   // grass beyond the river
        float oo[3] = { RIVER_X1, 0, 0 }, UU[3] = { 30, 0, 0 }, VV[3] = { 0, 0, 60 };
        face(TEX_GRASS, oo, UU, VV, oo[0] / 4, 0, (oo[0] + 30) / 4, 15, 1.0f, 0);
    }
    plaza3dBuildStatic(s);                                       // the plaza and the paths (plaza3d.c)
    // the cliff with the cave mouth
    {
        float oo[3], UU[3] = { 0 }, VV[3] = { 0, -CLIFF_H, 0 };
        oo[0] = -60; oo[1] = CLIFF_H; oo[2] = 0; UU[0] = 60 - ENTRY_HALF_W;
        face(TEX_ROCK, oo, UU, VV, oo[0] / 4, CLIFF_H / 4, -ENTRY_HALF_W / 4, 0, 0.78f, 0);
        oo[0] = ENTRY_HALF_W; UU[0] = 60 - ENTRY_HALF_W;
        face(TEX_ROCK, oo, UU, VV, ENTRY_HALF_W / 4, CLIFF_H / 4, 60 / 4.0f, 0, 0.78f, 0);
        oo[0] = -ENTRY_HALF_W; UU[0] = ENTRY_HALF_W * 2; VV[1] = -(CLIFF_H - 3);
        face(TEX_ROCK, oo, UU, VV, -ENTRY_HALF_W / 4, CLIFF_H / 4, ENTRY_HALF_W / 4, 3 / 4.0f, 0.78f, 0);
        // hilltop and a second, higher ridge
        float to[3] = { -60, CLIFF_H, -30 }, tU[3] = { 120, 0, 0 }, tV[3] = { 0, 0, 30 };
        face(TEX_GRASS, to, tU, tV, -15, -7.5f, 15, 0, 1.0f, 0);
        float ro[3] = { -60, CLIFF_H + 6, -30 }, rU[3] = { 120, 0, 0 }, rV[3] = { 0, -6, 0 };
        face(TEX_ROCK, ro, rU, rV, -15, 4, 15, 2.5f, 0.7f, 0);
        float r2[3] = { -60, CLIFF_H + 6, -60 }, r2U[3] = { 120, 0, 0 }, r2V[3] = { 0, 0, 30 };
        face(TEX_GRASS, r2, r2U, r2V, -15, -15, 15, -7.5f, 1.0f, 0);
    }
    // river: bed, banks, dock (the water itself is drawn last, see-through)
    {
        float bo[3] = { RIVER_X0, BED_Y, 0 }, bU[3] = { RIVER_X1 - RIVER_X0, 0, 0 }, bV[3] = { 0, 0, 60 };
        face(TEX_PATH, bo, bU, bV, RIVER_X0 / 3, 0, RIVER_X1 / 3, 20, 0.55f, 0);
        float k0[3] = { RIVER_X0, 0, 0 }, kU[3] = { 0, 0, 60 }, kV[3] = { 0, BED_Y, 0 };
        face(TEX_ROCK, k0, kU, kV, 0, 0.6f, 15, 0, 0.7f, 0);
        float k1[3] = { RIVER_X1, 0, 60 }, k1U[3] = { 0, 0, -60 };
        face(TEX_ROCK, k1, k1U, kV, 0, 0.6f, 15, 0, 0.7f, 0);
        box(TEX_PLANK, DOCK_X0, DOCK_Y - 0.2f, DOCK_Z0, DOCK_X1, DOCK_Y, DOCK_Z1, 0.5f, 0);
        for (int i = 0; i < 4; i++) {
            float px = DOCK_X0 + 2.0f + i * 1.6f;
            if (s->bigDock && px + 0.25f > BIGDOCK_X0) break;      // the wide end has its own posts
            box(TEX_DARKWOOD, px, BED_Y, DOCK_Z0 - 0.15f, px + 0.25f, DOCK_Y + 0.35f, DOCK_Z0 + 0.1f, 0.5f, 0);
            box(TEX_DARKWOOD, px, BED_Y, DOCK_Z1 - 0.1f, px + 0.25f, DOCK_Y + 0.35f, DOCK_Z1 + 0.15f, 0.5f, 0);
        }
        if (s->bigDock) {                                          // co-op: a wide end, 4 fishing spots side by side
            box(TEX_PLANK, BIGDOCK_X0, DOCK_Y - 0.2f, BIGDOCK_Z0, BIGDOCK_X1, DOCK_Y - 0.005f, BIGDOCK_Z1, 0.5f, 0);
            box(TEX_DARKWOOD, BIGDOCK_X0, DOCK_Y - 0.32f, BIGDOCK_Z0 - 0.08f, BIGDOCK_X1, DOCK_Y - 0.12f, BIGDOCK_Z0 + 0.1f, 0.5f, 0);   // edge beams
            box(TEX_DARKWOOD, BIGDOCK_X0, DOCK_Y - 0.32f, BIGDOCK_Z1 - 0.1f, BIGDOCK_X1, DOCK_Y - 0.12f, BIGDOCK_Z1 + 0.08f, 0.5f, 0);
            box(TEX_DARKWOOD, BIGDOCK_X1 - 0.1f, DOCK_Y - 0.32f, BIGDOCK_Z0, BIGDOCK_X1 + 0.08f, DOCK_Y - 0.12f, BIGDOCK_Z1, 0.5f, 0);
            static const float POST_Z[5] = { BIGDOCK_Z0 + 0.15f, 12.6f, 14.0f, 15.4f, BIGDOCK_Z1 - 0.15f };   // corners + between the spots
            for (int i = 0; i < 5; i++) {
                float pz = POST_Z[i];
                box(TEX_DARKWOOD, BIGDOCK_X1 - 0.3f, BED_Y, pz - 0.125f, BIGDOCK_X1 - 0.05f, DOCK_Y + 0.35f, pz + 0.125f, 0.5f, 0);
                if (i == 0 || i == 4) box(TEX_DARKWOOD, BIGDOCK_X0 + 0.05f, BED_Y, pz - 0.125f, BIGDOCK_X0 + 0.3f, DOCK_Y + 0.35f, pz + 0.125f, 0.5f, 0);
            }
        }
    }
    // fence around the west and south edge
    for (int i = 0; i < 15; i++) {
        float z = i * 3.0f, z0 = i == 5 ? 15.9f : z, z1 = i == 2 ? 8.4f : z + 3;
        if (i == 3 || i == 4) continue;                          // (the Pet Corner's house and pen are there)
        if (i != 5) box(TEX_PLANK, TOWN_X0 - 0.15f, 0, z - 0.15f, TOWN_X0 + 0.15f, 1.1f, z + 0.15f, 0.5f, 0);
        if (i < 14) box(TEX_PLANK, TOWN_X0 - 0.07f, 0.65f, z0, TOWN_X0 + 0.07f, 0.85f, z1, 0.5f, 0);
    }
    for (int i = 0; i < 16; i++) {
        float x = TOWN_X0 + i * 3.0f;
        if (x > RIVER_X0 - 1) break;
        box(TEX_PLANK, x - 0.15f, 0, TOWN_Z1 - 0.15f, x + 0.15f, 1.1f, TOWN_Z1 + 0.15f, 0.5f, 0);
        if (x + 3 < RIVER_X0) box(TEX_PLANK, x, 0.65f, TOWN_Z1 - 0.07f, x + 3, 0.85f, TOWN_Z1 + 0.07f, 0.5f, 0);
    }
    entrance3dBuildStatic(s);                                     // round the cave mouth (entrance3d.c), under its sign: "<WORLD>" / "CAVE" (boards3d.c)
    {
        float su0, sv0, su1, sv1, y, z, w, lean;
        boardsUV(SIGN_CAVE, &su0, &sv0, &su1, &sv1);
        entrance3dSign(s->cave, &y, &z, &w, &lean);
        float h = w * 0.5f, dy = h * cosf(lean), dz = h * sinf(lean);
        float so[3] = { -w * 0.5f, y + dy * 0.5f, z - dz * 0.5f }, sU[3] = { w, 0, 0 }, sV[3] = { 0, -dy, dz };
        face(TEX_BOARD, so, sU, sV, su0, sv0, su1, sv1, 0.95f, s->night ? 0.8f : 0);   // (lit at night)
        box(TEX_DARKWOOD, -w * 0.5f + 0.03f, y - h * 0.5f + 0.03f, z - 0.16f - dz * 0.5f, w * 0.5f - 0.03f, y + h * 0.5f - 0.03f, z - 0.02f - dz * 0.5f, 0.5f, 0);
    }
    buildPlaced(1);
    places3dBuildTownPart(s, 1);                                  // the Wardrobe
}
static void buildTrees(void) {
    // trees and bushes around the edges and on the hill: each world's own voxel kind (deco3d.c, chase #38)
    for (int i = 0; i < 44; i++) {
        if (c3Detail == C3_DETAIL_MED && i % 3 == 2) continue;         // Medium detail: two trees in three
        if (c3Detail == C3_DETAIL_LOW && i % 2 == 1) continue;         // Low detail: every other tree
        if (S->cave == 4 ? i % 6 == 5 : i % 4 == 3 || i == 5 || i == 9) continue;     // something bigger instead (below)
        unsigned h = hash32((unsigned)i * 2654435761u + 17);
        float x, z, y = 0;
        int kind = DECO_TREE;
        float scale = 1.6f + hashf(h + 3) * 0.6f;
        if (i < 12)      { x = TOWN_X0 - 3 - hashf(h) * 14; z = hashf(h + 1) * 44; kind = i % 3 == 0 ? DECO_TREE_BIG : DECO_TREE; }
        else if (i < 22) { x = -20 + hashf(h) * 38; z = TOWN_Z1 + 3 + hashf(h + 1) * 10; kind = i % 4 == 0 ? DECO_TREE_BIG : DECO_TREE_SMALL; }
        else if (i < 34) { x = -40 + hashf(h) * 80; z = -2.5f - hashf(h + 1) * 24; y = CLIFF_H; kind = i % 3 == 0 ? DECO_TREE_BIG : DECO_TREE; if (z < -30) y = CLIFF_H + 6; }
        else if (i < 40) { x = RIVER_X1 + 2 + hashf(h) * 14; z = hashf(h + 1) * 44; kind = i % 2 ? DECO_TREE : DECO_TREE_BIG; }
        else             { x = -20 + hashf(h) * 8; z = 2 + hashf(h + 1) * 30; kind = DECO_BUSH; scale = 1.9f; }
        if (y == CLIFF_H && fabsf(x) < 8 && z > -5) continue;       // room for the cave entrance's top
        if (y == 0 && places3dKeepClear(x, z)) continue;            // and the Pet Corner / Wardrobe
        deco3dPlace(kind, x, y, z, scale / (kind == DECO_TREE_BIG ? 1.75f : 1.9f), hashf(h + 5) * 6.2832f);
    }
    if (S->cave != 4) {                                                // each world's own two (deco3d.c), looking at the plaza
        static const struct { float x, y, z, scale; } FAR_AT[] = {
            { -20, CLIFF_H, -9, 1.0f }, { 17, CLIFF_H, -10, 1.0f }, { -9, 0, 56, 1.25f }, { 15, 0, 53, 1.15f }, { -36, 0, 29, 1.2f }, { 43, 0, 5, 1.2f }, { 45, 0, 33, 1.2f },
        };
        for (int i = 0; i < (int)(sizeof FAR_AT / sizeof FAR_AT[0]); i++)
            if (c3Detail == C3_DETAIL_HIGH || i % (c3Detail == C3_DETAIL_MED ? 4 : 2) != 1)
                deco3dPlace(DECO_FAR0 + (i & 1), FAR_AT[i].x, FAR_AT[i].y, FAR_AT[i].z, FAR_AT[i].scale, atan2f(-FAR_AT[i].x, 18 - FAR_AT[i].z));
        return;
    }
    // the Celestial World: islands floating all round the town
    static const struct { int kind; float x, y, z, scale, yaw; } ISLE[] = {
        { DECO_ISLAND, 24, 24, -24, 1.15f, 0.4f }, { DECO_RUIN, -22, 22.5f, -20, 1.05f, 2.2f }, { DECO_RUIN, 50, 17, 6, 1.25f, 1.1f }, { DECO_ISLAND, 46, 20, 42, 1.2f, 3.0f },
        { DECO_ISLAND, -46, 19, 10, 1.25f, 5.1f }, { DECO_RUIN, -14, 20, 74, 1.2f, 4.0f }, { DECO_ISLAND, 21, 21, 78, 1.3f, 1.9f },
    };
    for (int i = 0; i < (int)(sizeof ISLE / sizeof ISLE[0]); i++)
        if (c3Detail == C3_DETAIL_HIGH || i % (c3Detail == C3_DETAIL_MED ? 4 : 2) != 1)
            deco3dPlace(ISLE[i].kind, ISLE[i].x, ISLE[i].y, ISLE[i].z, ISLE[i].scale, ISLE[i].yaw);
}
static void buildTownDynamic(void) {
    const C3State* s = S;
    {   // the river's water (flows, see-through: drawn last)
        float wo[3] = { RIVER_X0, WATER_Y, 0 }, wU[3] = { RIVER_X1 - RIVER_X0, 0, 0 }, wV[3] = { 0, 0, 60 };
        float flow = (S->frame % 600) / 600.0f * 3.0f;
        face(TEX_WATER, wo, wU, wV, 0, flow, (RIVER_X1 - RIVER_X0) / 4, 15 + flow, 1.0f, 0);
    }
    int was = lagPart(LAG_PORTALS);
    buildPlaced(2);                                               // the portals
    lagPart(LAG_BLDG);
    { float e[3] = { camX, camY, camZ }; bldg3dBuildDynamic(s, e); }   // chimney smoke and the like
    lagPart(LAG_PLACES);
    places3dBuildTownPart(s, 2);                                  // board writing, Pet Corner, Merchant wagon (places3d.c)
    {
        float eye[3] = { camX, camY, camZ };
        lagPart(LAG_DECO);
        deco3dBuild(s, eye);                                      // the decorations' moving parts (the rest is baked: townModelsBake)
        lagPart(LAG_GATE);
        entrance3dBuild(s, eye);                                  // the cave entrance's moving pieces
        lagPart(LAG_EVENT);
        wx3dBuild(s, eye, c3p.x, c3p.z);                          // the weather event's props (wx3d.c)
        lagPart(LAG_TROPHY);
        trophy3dBuild(s, eye);                                    // what stands on the Trophy Walk (trophy3d.c)
        lagPart(was);
    }
    // the mountain skyline (the 2D background art), all the way around. It's drawn without fog, so
    // from inside the mine it showed the outside world in the dark tunnel: only out in the open now
    if (camZ > -1.0f && !worldSkyOn) {                             // (worldsky.c has each world's own)
        const FacRect* r = &FR[FAC_PANORAMA];
        if (r->w > 0) {
            const int SEG = 48, REP = 4;
            const float R = 95.0f, cx = 0.0f, cz = 15.0f;
            float scale = (2.0f * M_PI * R / REP) / r->w;
            float h = r->h * scale, below = (r->h - r->foot) * scale;
            float u0 = (r->x + 0.5f) / FACADE_ATLAS_W, u1 = (r->x + r->w - 0.5f) / FACADE_ATLAS_W;
            float vt = 1.0f - (r->y + 0.5f) / FACADE_ATLAS_H, vb = 1.0f - (r->y + r->h - 0.5f) / FACADE_ATLAS_H;
            for (int i = 0; i < SEG; i++) {
                float a0 = (float)i / SEG * 2 * M_PI, a1 = (float)(i + 1) / SEG * 2 * M_PI;
                int rep = i / (SEG / REP);
                float t0 = (float)(i % (SEG / REP)) / (SEG / REP), t1 = (float)(i % (SEG / REP) + 1) / (SEG / REP);
                if (rep & 1) { t0 = 1 - t0; t1 = 1 - t1; }                // mirror every other copy: no seams
                float x0 = cx + sinf(a0) * R, z0 = cz - cosf(a0) * R, x1 = cx + sinf(a1) * R, z1 = cz - cosf(a1) * R;
                float p[4][3] = { { x0, h - below - 3, z0 }, { x1, h - below - 3, z1 }, { x1, -below - 3, z1 }, { x0, -below - 3, z0 } };
                float uv[4][2] = { { u0 + (u1 - u0) * t0, vt }, { u0 + (u1 - u0) * t1, vt }, { u0 + (u1 - u0) * t1, vb }, { u0 + (u1 - u0) * t0, vb } };
                float c[3] = { s->outside[0], s->outside[1], s->outside[2] };
                meshQuad(TEX_SKYLINE, p, uv, c);
            }
        }
    }
}

// a misc-atlas sprite lying flat on the ground (w along x, h along z), turned by rot round the up axis
static void spriteFlat(int tile, float x, float y, float z, float w, float h, float rot, const float col[3]) {
    float u0, v0, u1, v1;
    tex3dMiscUV(tile, &u0, &v0, &u1, &v1);
    float cr = cosf(rot), sr = sinf(rot), hw = w * 0.5f, hh = h * 0.5f;
    static const float K[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    float p[4][3];
    for (int i = 0; i < 4; i++) {
        float a = K[i][0] * hw, b = K[i][1] * hh;
        p[i][0] = x + a * cr - b * sr; p[i][1] = y; p[i][2] = z + a * sr + b * cr;
    }
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    meshQuad(TEX_MISC, p, uv, col);
}
// No meteorite / coin inside a building. A coin asks about its landing spot every frame of its life: the answer is kept.
static bool evBlocked(float x, float z) {
    static struct { float x, z; unsigned key; bool hit; } kept[256];
    unsigned key = 1u + (unsigned)S->cave * 2u + (S->merchantHere ? 1u : 0u) + (unsigned)(S->frame >> 7) * 16u;   // (asked again every 2 s)
    unsigned i = ((unsigned)(int)(x * 1024.0f) * 73856093u ^ (unsigned)(int)(z * 1024.0f) * 19349663u);
    i = (i ^ i >> 13) & 255u;
    if (kept[i].key != key || kept[i].x != x || kept[i].z != z) {
        kept[i].x = x; kept[i].z = z; kept[i].key = key; kept[i].hit = townSolid(S, x, z);
    }
    return kept[i].hit;
}

static void buildWeather(const C3Camera* cam) {
    const C3State* s = S;
    if (cam->caveAmount < 0.6f) {                                  // the world's ambient particles (amb3d.c)
        float day = (s->outside[1] * 256.0f - 105.0f) / 151.0f;   // daylight back out of the outdoor light
        day = day < 0 ? 0 : day > 1 ? 1 : day;
        AmbMote m[AMB3D_MAX];
        int n = amb3dMotes(s->cave, s->frame, day, s->outside, cam->eye, -sinf(cam->yaw), -cosf(cam->yaw), 0.8f, m);
        if (c3Detail == C3_DETAIL_MED) n = n * 2 / 3;              // fewer particles on lower detail
        else if (c3Detail == C3_DETAIL_LOW) n = n / 3;
        for (int i = 0; i < n; i++) spriteMiscEx(m[i].tile, m[i].x, m[i].y, m[i].z, m[i].w, m[i].h, m[i].rot, m[i].col);
        // the town weather event's particles (amb3d.c), in town only
        if (s->townEvent && s->townEventStr > 0.01f) {
            static AmbMote ev[AMB3D_EV_MAX];
            int ne = amb3dEventMotes(s->townEvent, s->townEventStr, s->frame, s->outside, cam->eye,
                                     -sinf(cam->yaw), -cosf(cam->yaw), 0.8f, evBlocked, ev);
            if (c3Detail == C3_DETAIL_MED) ne = ne * 3 / 4;
            else if (c3Detail == C3_DETAIL_LOW) ne = ne / 2;
            for (int i = 0; i < ne; i++) {
                if (ev[i].flat) spriteFlat(ev[i].tile, ev[i].x, ev[i].y, ev[i].z, ev[i].w, ev[i].h, ev[i].rot, ev[i].col);
                else spriteMiscEx(ev[i].tile, ev[i].x, ev[i].y, ev[i].z, ev[i].w, ev[i].h, ev[i].rot, ev[i].col);
            }
        }
    }
    if (cam->caveAmount > 0.4f) {                                  // dust motes in the lamp light
        // anchored in the tunnel (2-unit slices along z, 2 motes each), only the slices in front of you
        float col[3] = { 1.0f, 0.9f, 0.7f };
        float fx = -sinf(cam->yaw), fz = -cosf(cam->yaw), t = s->frame * 0.004f;
        int sl0 = (int)floorf((cam->eye[2] - 9.0f) / 2.0f), sl1 = (int)floorf((cam->eye[2] + 9.0f) / 2.0f);
        int per = c3Detail == C3_DETAIL_HIGH ? 2 : 1;               // Graphics detail: Medium 1 per slice, Low every other slice
        for (int sl = sl0; sl <= sl1; sl++)
            for (int j = 0; j < per; j++) {
                if (c3Detail == C3_DETAIL_LOW && (sl & 1)) continue;
                unsigned h = hash32((unsigned)(sl * 2 + j) * 2654435761u + 99u);
                float x = -2.0f + hashf(h) * 4.0f + sinf(t * 3 + hashf(h + 1) * 6.3f) * 0.6f;
                float y = 0.4f + fmodf(hashf(h + 2) * 2.5f + t * (0.2f + hashf(h + 3) * 0.3f), 2.4f);
                float z = sl * 2.0f + hashf(h + 4) * 2.0f + cosf(t * 2 + hashf(h + 5) * 6.3f) * 0.5f;
                float dx = x - cam->eye[0], dz = z - cam->eye[2], d = sqrtf(dx * dx + dz * dz);
                if (d > 9.0f || dx * fx + dz * fz < 0.5f * d - 0.5f) continue;
                spriteMisc(MT_DOT, x, y, z, 0.04f * (d > 7.0f ? (9.0f - d) / 2.0f : 1.0f), col);
            }
    }
}

static const C3Camera* CAMB;       // camera of the frame being built (actors3d.c)
static void buildEntities(void) {
    const C3State* s = S;
    // you, the co-op partner and the pets: 3D voxel models (actors3d.c)
    int was = lagPart(LAG_YOU);
    if (CAMB) actors3dBuild(s, CAMB);
    lagPart(LAG_CART);
    if (CAMB) cart3dBuild(s, CAMB);                                  // the Mine Cart (cart3d.c)
    lagPart(LAG_YOU);
    // debris and sparks
    float uv[4][2], o[3], U[3], V[3];
    for (int i = 0; i < MAX_DEBRIS; i++) {
        Debris* d = &deb[i];
        if (d->life <= 0) continue;
        if (d->spark) {
            float col[3] = { d->r * 1.3f, d->g * 1.3f, d->b * 1.3f };
            spriteMisc(MT_SPARK, d->x, d->y, d->z, d->size * (d->life / 26.0f + 0.3f), col);
            continue;
        }
        float h = d->size * 0.5f;
        c3OreUV(d->slot, uv);
        for (int fc = 0; fc < 6; fc++) {                            // a tiny cube of the ore
            voxFace(fc, d->x - h, d->y - h, d->z - h, d->size, o, U, V);
            face(TEX_ORES, o, U, V, uv[0][0] + 0.01f, uv[0][1] - 0.01f, uv[0][0] + 0.03f, uv[0][1] - 0.03f, FSHADE[fc], 0);
        }
    }
    lagPart(was);
}

// Bake the static town layer again when what it shows changed (world, night palette, the
// co-op dock, the Hall of Fame's cups): two passes, see mesh3d.h
#define TOWN_NEAR_DIST 20.0f            // town cells closer than this show the voxel models at full detail
static unsigned townKey(const C3State* s, bool all) {   // all = also what can change while you look at it
    unsigned h = 2166136261u;
#define MIX(v) (h = (h ^ (unsigned)(v)) * 16777619u)
    MIX(s->cave); MIX(c3Detail);
    if (all) { MIX(s->night); MIX(s->bigDock); MIX(s->portalOpen); MIX(s->templeOpen); MIX(bldg3dVersion()); MIX(entrance3dVersion()); MIX(petCorner3dVersion()); }   // (the last three: the Hall of Fame's cups, what memory was short for before)
#undef MIX
    return h;
}
// The trees, props, lamp posts and pedestals: placed once per world and detail setting
static bool townModelsMake(int lod) {                             // lod: -1 = as the detail setting says, 1 = the simpler copies
    deco3dForceLod(lod);
    meshModelsBegin();
    deco3dBakeBegin();
    deco3dPlaceAll();
    buildTrees();
    trophy3dPlaceAll();
    deco3dBakeEnd();
    deco3dForceLod(-1);
    lagMark(LAG_M_MODELS);
    return meshModelsEnd();
}
#define MODELS_ASK 30                           // frames between looks at whether there's room for the full models again
static void townModelsBake(void) {
    static unsigned version;
    static int detail = -1, ask;
    static bool have, simple;                   // simple: there was no GPU memory for the full ones
    if (have && version == deco3dVersion() && detail == c3Detail) {
        if (!simple || --ask > 0) return;
        ask = MODELS_ASK;
        if (!meshModelsRoom()) return;                            // (room for them beside the simple ones)
        if (townModelsMake(-1)) simple = false; else ask = MODELS_ASK * 20;
        return;
    }
    have = false;
    if (!meshModelsDrop()) return;                                // the last frames still show the old ones
    if (!meshStaticSettled()) return;                             // the last world's town still has its 3 MB: next frame
    simple = !townModelsMake(-1);
    if (simple) { townModelsMake(1); ask = MODELS_ASK; }
    have = true; version = deco3dVersion(); detail = c3Detail;
}
// The lamp posts come on as it gets dark (the glass lights up at nightfall)
static void lampsFrame(const C3State* s, bool town) {
    static const float WARM[3] = { 1.80f, 1.24f, 0.60f };
    float k = 0;
    if (town && s->night) k = clampf(1.65f - 3.0f * (s->outside[1] * 256.0f - 105.0f) / 151.0f, 0.15f, 1.0f);
    float rgb[3] = { WARM[0] * k, WARM[1] * k, WARM[2] * k };
    meshLampsLight(rgb);
    if (k <= 0) return;
    float at[MESH_LAMPS][3], c[3] = { 0.62f * k, 0.44f * k, 0.20f * k };
    int n = deco3dLamps(at, MESH_LAMPS);
    for (int i = 0; i < n; i++) {                                  // a soft halo round each light, turned to the camera
        float dx = camX - at[i][0], dz = camZ - at[i][2], l = sqrtf(dx * dx + dz * dz) + 0.01f, x = at[i][0] + dx / l * 0.45f, z = at[i][2] + dz / l * 0.45f, h = 1.7f;
        float p[4][3] = { { x - camRX * h, at[i][1] + h, z - camRZ * h }, { x + camRX * h, at[i][1] + h, z + camRZ * h },
                          { x + camRX * h, at[i][1] - h, z + camRZ * h }, { x - camRX * h, at[i][1] - h, z - camRZ * h } };
        static const float uv[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
        meshQuad(TEX_GLOW, p, uv, c);
    }
}
static void townStaticPass(const C3State* s, int pass) {
    C3State* ws = (C3State*)s;                  // the caller's state: outside light swapped for the bake only
    float keep[3] = { s->outside[0], s->outside[1], s->outside[2] };
    ws->outside[0] = ws->outside[1] = ws->outside[2] = pass == 1 ? 1.0f : 0.5f;
    lagMark(LAG_M_TOWN);
    meshNoView();
    newLight();
    meshStaticBegin(pass);
    buildTownStatic();
    meshStaticEnd();
    ws->outside[0] = keep[0]; ws->outside[1] = keep[1]; ws->outside[2] = keep[2];
}
#define BAKE_RETRY     30                       // frames before a bake that failed is tried again (a new world's: the old one's memory is free by then)...
#define BAKE_RETRY_MAX 600                      // ...twice as long each time, up to this: never every frame, a bake is about 0.4 s
static void townStaticBake(const C3State* s) {
    static unsigned key, place, next;           // what the layer shows, and what the one being made will show
    static bool have;
    static int step;                            // how much of the next one is done (0 = none)
    static unsigned failed;                     // the place there was no memory for...
    static int wait, pause;                     // ...how long until it's tried again, and how long the last wait was
    unsigned k = townKey(s, true), pl = townKey(s, false);
    bool old = have && pl == place && meshStaticQuads() > 0;
    if (old && k == key) { step = wait = pause = 0; return; }
    if (pl != failed) wait = pause = 0;                    // (another world: right away)
    if (wait > 0) { wait--; return; }       // (go on showing the old one)
    bool ok;
    if (!old) {                                 // another world: right now
        townStaticPass(s, 1); townStaticPass(s, 2);
        ok = have = meshStaticFinish();
    } else {                                    // nightfall, a new cup...: a step per frame while the old one still shows, so nothing hitches
        if (step == 0 || next != k) { next = k; step = 1; townStaticPass(s, 1); return; }
        if (step == 1) { step = 2; townStaticPass(s, 2); return; }
        ok = meshStaticFinish();
    }
    step = 0;
    if (ok) { key = k; place = pl; pause = 0; }
    else {
        pause = pause ? pause * 2 : BAKE_RETRY;
        if (pause > BAKE_RETRY_MAX) pause = BAKE_RETRY_MAX;
        failed = pl; wait = pause;
    }
}

float c3IntroGlow[2][5];                                       // x, y, z, strength (0 = off), reach squared
int   c3IntroBack;                                          // draw this many more floors behind the camera's (the ride out)
void c3Build(const C3State* s, const C3Camera* cam, const void* facRects) {
    S = s;
    CAMB = cam;
    FR = (const FacRect*)facRects;
    camX = cam->eye[0]; camY = cam->eye[1]; camZ = cam->eye[2];
    camRX = cosf(cam->yaw); camRZ = -sinf(cam->yaw);
    meshReset();
    const C3Room* rm = roomOf(s);
    // the town only while you're not inside the mine yet (chase: past the entrance the outside world
    // must be gone, black like the deep floors; it used to show until floor 7)
    bool town = !rm && !cam->inCave;
    if (town) {                                            // (only when something they show changed)
        float at[MESH_LAMPS][3];
        meshLampsSet(at, deco3dLamps(at, MESH_LAMPS));
        int was = lagPart(LAG_TOWNBAKE);
        entrance3dRetry(s->cave);
        petCorner3dRetry(s->cave);
        townStaticBake(s);
        townModelsBake();
        lagPart(was);
    }
    meshSetView(cam->eye, cam->yaw, cam->pitch, C3_FOVY_DEG, 400.0f / 240.0f);   // skip what's off screen
    // Inside the mine the fog ends at fogFar and the backdrop is its color, so nothing past it can be told apart
    if (!rm && cam->caveAmount >= 1.0f) meshSetFar(cam->fogFar + 0.1f);
    newLight();          // forget last frame's lighting
    meshStaticFrame(town, cam->eye, TOWN_NEAR_DIST, s->outside);
    meshModelsFrame(town, cam->eye, s->night);
    lampsFrame(s, town);

    if (rm) {                                              // inside a room: just the room, then the people
        int was = lagPart(LAG_CAVE);
        if (rm->build) rm->build(s, cam);
        lagPart(was);
        buildEntities();
        return;
    }

    // Cave: from a couple of floors behind you to the floor you're digging
    int fi = floorIdx(s);
    int here = cam->eye[2] < -ENTRY_LEN ? chunkAt(s, cam->eye[2], NULL) : 0;
    if (here > fi) here = fi;
    int k0 = here - 2 - c3IntroBack, k1 = here + 4;
    if (k0 < 0) k0 = 0;
    if (k1 > fi) k1 = fi;
    int was = lagPart(LAG_CAVE);                                   // (from here down: the cave)
    seamSync(here, k0 - 1, k1);
    // boss floors: the boss ore lights the tunnel in its own color (pulsing like the 2D aura),
    // the Boss Gong glows warm while it waits to be rung
    nGlow = 0;
    if (s->bossActive && k1 == fi) {
        float p = 0.5f + 0.5f * sinf(s->frame * 0.07f), a = 0.5f + 0.18f * p;
        float* g = glowAt[nGlow];
        g[0] = -CHUNK_W * 0.5f + s->bossX0 + s->bossCells * 0.5f; g[1] = 1.3f;
        g[2] = zTopS(s, fi) - 1.0f - (c3CellZ(s->bossY0 + s->bossCells - 1) - c3CellZ(s->bossY0) + 1) * 0.5f;
        g[3] = 0.45f; g[4] = 30.0f;
        for (int i = 0; i < 3; i++) glowRgb[nGlow][i] = s->bossRgb[i] / 255.0f * a;
        nGlow++;
    }
    if (s->bossGong && k1 >= fi - 1) {
        float gx, gz;
        if (boss3dGongPos(s, &gx, &gz)) {
            float p = 0.5f + 0.5f * sinf(s->frame * 0.09f), a = s->bossGongVoted ? 0.5f : 0.22f + 0.2f * p;
            float* g = glowAt[nGlow];
            g[0] = gx + 0.4f; g[1] = 1.3f; g[2] = gz; g[3] = 1.0f; g[4] = 9.0f;
            glowRgb[nGlow][0] = a; glowRgb[nGlow][1] = a * 0.5f; glowRgb[nGlow][2] = a * 0.22f;
            nGlow++;
        }
    }
    // the opening intro's own light (intro3d.c): the burst of gold
    for (int j = 0; j < 2; j++) if (c3IntroGlow[j][3] > 0 && nGlow < 2) {
        const float* w = c3IntroGlow[j]; float* g = glowAt[nGlow];
        g[0] = w[0]; g[1] = w[1]; g[2] = w[2]; g[3] = 1.0f; g[4] = w[4];
        for (int i = 0; i < 3; i++) glowRgb[nGlow][i] = w[3] * (i == 0 ? 1.0f : i == 1 ? 0.78f : 0.34f);
        nGlow++;
    }
    // Town (skip it when you're deep in the tunnel: it's lost in the dark anyway)
    if (town) { lagPart(LAG_WORLD); buildTownDynamic(); lagPart(LAG_CAVE); }                           // (the static part is drawn from mesh3d's layer)
    if (cam->eye[2] > -ENTRY_LEN - 10) buildEntrance();
    // From town (or the entrance tunnel) the floors are only seen through the 4 x 3 hole at the
    // tunnel's inner end: everything that hole hides is dropped before it's lit.
    meshSetPortal(-ENTRY_LEN, -ENTRY_HALF_W - 0.25f, ENTRY_HALF_W + 0.25f, -0.25f, 3.25f);
    for (int k = k0; k <= k1; k++) {                               // whole floors off screen are skipped,
        float zt = zTopS(s, k);                                        // whole floors on screen skip the per-quad test
        int vis = meshBoxView(-CHUNK_W * 0.5f - 1, -1, zt - lenAt(s, k) - 1, CHUNK_W * 0.5f + 1, CHUNK_H + 0.2f, zt + 0.35f);
        if (vis == 0) continue;
        if (vis == 1) meshViewSkip(true);
        buildChunkShell(k, k == fi);
        if (vis == 1) meshViewSkip(false);
    }
    if (k1 == fi) buildCurrentOres();
    if (k1 == fi && s->bossActive) boss3dBuild(s);                    // the giant boss ore (boss3d.c)
    if (k1 >= fi - 1 && s->bossGong) boss3dBuildGong(s);              // the gong you ring to retry a boss

    if (cam->eye[2] < 0.5f) buildWallMotes(cam);                   // living walls: glints, embers, spores... (wall3d.c)
    lagPart(LAG_MOTES);
    buildWeather(cam);
    lagPart(was);
    buildEntities();                // (still through the hole: pets and the cart down the tunnel)
    meshNoPortal();
}

// ===================================================================
//  Builders for other files (c3parts.h): rooms, places3d.c
// ===================================================================
void c3pFace(int tex, const float o[3], const float U[3], const float V[3],
             float u0, float v0, float u1, float v1, float shade, float glow) {
    face(tex, o, U, V, u0, v0, u1, v1, shade, glow);
}
void c3pFaceTint(int tex, const float o[3], const float U[3], const float V[3],
                 float u0, float v0, float u1, float v1, float shade, const float tint[3]) {
    faceTint(tex, o, U, V, u0, v0, u1, v1, shade, tint);
}
void c3pBox(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvScale, float glow) {
    box(tex, x0, y0, z0, x1, y1, z1, uvScale, glow);
}
void c3pQuadTint(int tex, const float p[4][3], const float uv[4][2], float shade, const float tint[3], float glow) {
    if (meshHidden(p)) return;
    float c[4][3];
    for (int k = 0; k < 4; k++) {
        if (glow > 0) { c[k][0] = c[k][1] = c[k][2] = glow; }
        else lightAt(p[k][0], p[k][1], p[k][2], shade, c[k]);
        if (tint) { c[k][0] *= tint[0]; c[k][1] *= tint[1]; c[k][2] *= tint[2]; }
    }
    meshQuadSeen(tex, p, uv, c);
}
void c3pBillboard(int fac, float x, float y, float z, float scale, bool flip, float glow) {
    if (!FR || fac < 0 || fac >= NUM_FACADES) return;
    billboard(TEX_FACADE, &FR[fac], x, y, z, scale, flip, glow, NULL);
}
void c3pSprite(int tile, float x, float y, float z, float size, const float col[3]) { spriteMisc(tile, x, y, z, size, col); }
void c3pHalo(float x, float y, float z, float size, const float col[3]) {
    float h = size * 0.5f, cp = sqrtf(camRX * camRX + camRZ * camRZ), dx = camX - x, dy = camY - y, dz = camZ - z, l = sqrtf(dx * dx + dy * dy + dz * dz) + 0.01f;
    if (cp < 0.01f) return;
    float N[3] = { dx / l, dy / l, dz / l }, R[3] = { camRX / cp, 0, camRZ / cp };               // turned to the eye, a little toward it
    float U[3] = { N[1] * R[2], N[2] * R[0] - N[0] * R[2], -N[1] * R[0] };
    float p[4][3];
    for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++)
        p[k][i] = (i == 0 ? x : i == 1 ? y : z) + N[i] * 0.2f + R[i] * (k == 1 || k == 2 ? h : -h) + U[i] * (k < 2 ? h : -h);
    static const float uv[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    meshQuad(TEX_GLOW, p, uv, col);
}
void c3pLight(float x, float y, float z, float shade, float out[3]) { lightAt(x, y, z, shade, out); }
bool c3pFeetSolid(const C3State* s, float x, float z) { return pointSolid(s, x, z, 0.0f); }
const FacRect* c3pFacRect(int fac) { return (FR && fac >= 0 && fac < NUM_FACADES) ? &FR[fac] : NULL; }
void c3pCamera(float eye[3], float* rightX, float* rightZ) {
    if (eye) { eye[0] = camX; eye[1] = camY; eye[2] = camZ; }
    if (rightX) *rightX = camRX;
    if (rightZ) *rightZ = camRZ;
}
// Where a PLACED facade stands: center of its front at ground level, facing dir (0 +z, 1 +x, 2 -z, 3 -x)
bool c3pPlaced(int fac, float* x, float* z, int* dir) {
    for (int i = 0; i < NUM_PLACED; i++)
        if (PLACED[i].fac == fac) {
            if (x) *x = PLACED[i].x;
            if (z) *z = PLACED[i].z;
            if (dir) *dir = PLACED[i].dir;
            return true;
        }
    return false;
}
