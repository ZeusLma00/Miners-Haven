// The Mine Cart in the 3D world. See cart3d.h.
//
// The model copies the 2D depth-view cart (scenery.c dvCart): a dark-edged
// wooden box with an iron band and a light iron rim, four dark wheels with
// light hubs, ore lumps on top when it's loaded, and a little red stop sign
// when the cart is switched off (Select). 1 voxel = 1/14 of a block, like
// the miner, so the cart is 13 x 14 x 18 voxels (about 1 x 1 x 1.3 blocks).
#include "cart3d.h"
#include "c3parts.h"
#include "vox3d.h"
#include "mesh3d.h"
#include "tex3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

#define PXU        (1.0f / 14.0f)
#define WHEEL_R    (2.5f * PXU)           // wheel radius in world units (for the spin)
#define UNLOAD_T   56                     // frames the cart spends tipping out at the town end
#define RIDE_LIFT  (6.0f * PXU)           // a rider stands on the cart's floor, 6 voxels up

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float hf(unsigned n) { return (float)(hsh(n) % 10000) / 10000.0f; }

// ===================================================================
//  Model
// ===================================================================
enum { K_NONE, K_DARK, K_WOOD, K_BAND, K_RIM, K_IRON, K_HUB, K_INNER, K_RED, K_WHITE, K_ORE0, K_ORE1, K_ORE2, NK };
static VoxCol pal[NK] = {
    { 0, 0, 0, 0 },
    { 70, 52, 36, 0 },      // dark wood edges        (2D: 70,52,36)
    { 118, 84, 52, 0 },     // wood                   (2D: 118,84,52)
    { 160, 160, 170, 0 },   // iron band              (2D: 160,160,170)
    { 180, 180, 190, 0 },   // light iron rim         (2D: 180,180,190)
    { 40, 40, 46, 0 },      // wheels, axles          (2D: 40,40,46)
    { 120, 120, 130, 0 },   // hubs                   (2D: 120,120,130)
    { 52, 38, 26, 0 },      // the floor inside (in shadow)
    { 200, 40, 40, 0 },     // stop sign              (2D: 200,40,40)
    { 255, 255, 255, 0 },
    { 200, 200, 200, 0 }, { 200, 200, 200, 0 }, { 200, 200, 200, 0 },   // ore lumps: this floor's ores (set per frame)
};

#define CART_QUADS 900
#define N_LUMPS    16
static VoxQuad cartQ[CART_QUADS];
static VoxMesh cartM = { cartQ, 0, CART_QUADS };
typedef struct { int q0, q1; } Rng;
static Rng rBody, rWheel, rSign, rLump[N_LUMPS];
static bool built;

static Rng meshNow(float ox, float oy, float oz) {
    Rng r;
    r.q0 = cartM.n;
    voxMesh(&cartM, ox, oy, oz, 1.0f);
    r.q1 = cartM.n;
    return r;
}

// Box voxels: x 0..12 (13 wide), y 0..13, z 0..17 (18 long). Model space has
// its origin at the middle of the bottom, so everything is meshed at (-6.5, 0, -9).
static void buildCart(void) {
    cartM.n = 0;

    // ---- the box (wheels are their own parts so they can spin) ----
    voxBegin(13, 14, 18);
    voxBox(4, 2, 4, 9, 3, 5, K_IRON);                     // axles between the wheels
    voxBox(4, 2, 13, 9, 3, 14, K_IRON);
    voxBox(1, 3, 1, 12, 5, 17, K_IRON);                   // the iron chassis under the floor
    voxBox(1, 5, 1, 12, 6, 17, K_INNER);                  // the floor you see inside
    for (int y = 5; y < 14; y++) {
        int c = y == 5 ? K_DARK : y == 9 ? K_BAND : y == 13 ? K_RIM : K_WOOD;
        for (int z = 0; z < 18; z++) { voxSet(0, y, z, c); voxSet(12, y, z, c); }
        for (int x = 0; x < 13; x++) { voxSet(x, y, 0, c); voxSet(x, y, 17, c); }
        if (c == K_WOOD) {                                // dark corner posts + plank seams
            for (int k = 0; k < 2; k++) {
                int x = k ? 12 : 0, z = k ? 17 : 0;
                voxSet(x, y, 0, K_DARK); voxSet(x, y, 17, K_DARK);
                voxSet(0, y, z, K_DARK); voxSet(12, y, z, K_DARK);
            }
            voxSet(0, y, 6, K_DARK); voxSet(0, y, 11, K_DARK);
            voxSet(12, y, 6, K_DARK); voxSet(12, y, 11, K_DARK);
            voxSet(4, y, 0, K_DARK); voxSet(8, y, 0, K_DARK);
            voxSet(4, y, 17, K_DARK); voxSet(8, y, 17, K_DARK);
        }
    }
    static const int RIV[4] = { 3, 8, 9, 14 };            // rivets on the band
    for (int i = 0; i < 4; i++) { voxSet(0, 9, RIV[i], K_RIM); voxSet(12, 9, RIV[i], K_RIM); }
    voxSet(3, 9, 0, K_RIM); voxSet(9, 9, 0, K_RIM); voxSet(3, 9, 17, K_RIM); voxSet(9, 9, 17, K_RIM);
    rBody = meshNow(-6.5f, 0, -9.0f);

    // ---- one wheel: a 5x5 disc, 2 voxels thick, spokes in the hub color ----
    voxBegin(2, 5, 5);
    for (int y = 0; y < 5; y++)
        for (int z = 0; z < 5; z++) {
            float dy = y - 2.0f, dz = z - 2.0f;
            if (dy * dy + dz * dz > 6.6f) continue;
            int c = (y == 2 || z == 2) ? K_HUB : K_IRON;
            if (y == 2 && z == 2) c = K_RIM;
            voxSet(0, y, z, c); voxSet(1, y, z, c);
        }
    rWheel = meshNow(-1.0f, -2.5f, -2.5f);                // pivot = the middle of the wheel

    // ---- the stop sign (cart switched off): a post on the town end + a red plate ----
    voxBegin(13, 23, 18);
    voxBox(6, 14, 16, 7, 18, 17, K_IRON);
    voxBox(3, 18, 16, 10, 23, 17, K_RED);
    voxBox(4, 20, 16, 9, 21, 17, K_WHITE);
    rSign = meshNow(-6.5f, 0, -9.0f);

    // ---- ore lumps, in the order they pile up: 8 on the floor, 5 on those, 3 on top ----
    int n = 0;
    for (int zi = 0; zi < 4; zi++)
        for (int xi = 0; xi < 2; xi++) {
            unsigned h = hsh((unsigned)(n * 977 + 13));
            int x0 = xi ? 6 : 1, x1 = xi ? 12 : 6, z0 = 1 + zi * 4, z1 = z0 + 4;
            int y1 = 9 + (int)(h % 2);
            voxBegin(13, 18, 18);
            voxBox(x0, 6, z0, x1, y1, z1, K_ORE0 + n % 3);
            rLump[n++] = meshNow(-6.5f, 0, -9.0f);
        }
    static const int B[5][4] = { { 2, 2, 7, 7 }, { 6, 3, 11, 8 }, { 3, 7, 8, 12 }, { 7, 9, 11, 13 }, { 2, 11, 7, 16 } };
    for (int i = 0; i < 5; i++) {
        voxBegin(13, 18, 18);
        voxBox(B[i][0], 9, B[i][1], B[i][2], 12 + (int)(hsh(i + 50) % 2), B[i][3], K_ORE0 + (n + 1) % 3);
        rLump[n++] = meshNow(-6.5f, 0, -9.0f);
    }
    static const int C[3][4] = { { 4, 4, 8, 8 }, { 5, 9, 9, 13 }, { 3, 12, 7, 15 } };
    for (int i = 0; i < 3; i++) {
        voxBegin(13, 18, 18);
        voxBox(C[i][0], 12, C[i][1], C[i][2], 15 + (int)(hsh(i + 90) % 2), C[i][3], K_ORE0 + (n + 2) % 3);
        rLump[n++] = meshNow(-6.5f, 0, -9.0f);
    }
    built = true;
}

// ===================================================================
//  Where the cart is
// ===================================================================
// CS_HOME: parked, CS_FETCH: parked in town, off to the dig for a load, CS_DOWN: back to where it's parked
enum { CS_HOME, CS_FETCH, CS_UP, CS_UNLOAD, CS_DOWN, CS_CALL, CS_RIDE };
typedef struct {
    bool  init;
    int   state, t, legT;
    float z, z0, z1, lastZ;
    float wheel, tilt;
    int   rider;                 // CS_CALL / CS_RIDE: 0 = you, 1 = your co-op partner
    float lift[2];
    bool  mineKnown, mateKnown;
    int   seenMine, seenMate;    // trip counters already shown
    float fill;                  // heap shown while it waits (smoothed)
    bool  inTown;                // where the last ride left it: outside the cave mouth, or at the dig
    int   rides;                 // co-op: counts everyone's rides, 1..127 (0 = no word from the team yet)
} Cart;
static Cart C;

// Every 25 floors deeper it rolls faster (chase, Dec 23), so a ride stays a few
// seconds however long the tunnel gets: blocks per frame on the open stretch
float cart3dTopSpeed(const C3State* s) { return 0.36f + 0.30f * (float)(s->floor / 25); }
float cart3dHomeZ(const C3State* s) {
    return c3FloorFrontZ(s) + 1.0f;                     // the last stretch of rails before the floor you dig
}
// Where it stands when nobody uses it: where the last rider got off (chase, Dec 26)
float cart3dParkZ(const C3State* s) { return C.inTown ? CART3D_TOWN_Z : cart3dHomeZ(s); }
bool  cart3dInTown(void) { return C.inTown; }
void  cart3dPark(bool inTown) {                         // a save was loaded: it's simply there
    memset(&C, 0, sizeof C);
    C.inTown = inTown;
}
// Co-op: every console runs its own cart, so they tell each other where the newest ride left it
// (you miss a teammate's ride while you're in the Shop, or before you join).
unsigned char cart3dSpot(bool host) {
    if (host && !C.rides) C.rides = 1;                          // before anyone rode: the host's save decides
    return (unsigned char)(C.rides << 1 | (C.inTown ? 1 : 0));
}
void cart3dHeard(unsigned char spot) {
    int r = spot >> 1;
    if (!r || r == C.rides) return;
    if (C.rides && ((r - C.rides + 127) % 127) > 63) return;    // older than what you know
    C.rides = r;
    C.inTown = spot & 1;
}
int cart3dRideSecs(const C3State* s) {                  // the stretch at top speed + getting going and braking (measured)
    return (int)((CART3D_TOWN_Z - cart3dHomeZ(s)) / (cart3dTopSpeed(s) * 60.0f) + 1.6f);
}
bool  cart3dAboard(void) { return C.state == CS_RIDE && C.rider == 0; }
// The cart is solid: its box is 13 x 18 voxels (about 0.93 x 1.29 blocks) on the rails.
// r = the walker's half size. Not while you ride it (you're inside it then).
bool cart3dHit(const C3State* s, float x, float z, float r) {
    if (!C.init || s->room != ROOM_NONE) return false;
    if ((C.state == CS_CALL || C.state == CS_RIDE) && C.rider == 0) return false;
    return fabsf(x - CART3D_X) < 6.5f * PXU + r && fabsf(z - C.z) < 9.0f * PXU + r;
}
float cart3dIntroLoad;
void cart3dReset(void) { memset(&C, 0, sizeof C); }
void cart3dSwap(void) { static Cart other; Cart c = C; C = other; other = c; }
float cart3dZ(void) { return C.z; }
float cart3dLift(int who) { return (who == 0 || who == 1) ? C.lift[who] : 0.0f; }

static int legFrames(float dist) { return (int)clampf(36.0f + fabsf(dist) * 0.9f, 45.0f, 150.0f); }
static void startLeg(int state, float to) {
    C.state = state; C.t = 0;
    C.z0 = C.z; C.z1 = to;
    C.legT = legFrames(to - C.z);
}
static void goPark(const C3State* s) {                         // nobody needs it: back to where it's parked
    float to = cart3dParkZ(s);
    if (fabsf(C.z - to) < 0.5f) C.state = CS_HOME;
    else startLeg(CS_DOWN, to);
}
// A backpack was just auto-sold: haul it up to town (the sale already happened, as in 2D).
// Parked in town it rolls down for the load first; sold in town (world switch), it tips out right there.
static void startTrip(const C3State* s, bool inCave) {
    if (C.state != CS_HOME && C.state != CS_DOWN) return;      // busy carrying someone, or already on its way
    if (!C.inTown) startLeg(CS_UP, CART3D_TOWN_Z);
    else if (inCave) startLeg(CS_FETCH, cart3dHomeZ(s));
    else if (fabsf(C.z - CART3D_TOWN_Z) < 0.5f) { C.state = CS_UNLOAD; C.t = 0; }
}
static bool mateInCave(const C3State* s) {
    for (int i = 0; i < C3_MATES; i++) if (s->mate[i].on && s->mate[i].z < 0.0f) return true;
    return false;
}

void cart3dTick(const C3State* s) {
    float home = cart3dHomeZ(s);
    if (!C.init) {
        C.init = true;
        C.state = CS_HOME; C.z = C.lastZ = cart3dParkZ(s); C.tilt = 0; C.fill = 0;
    }

    // trips: yours, and (co-op) your partner's, on the same cart
    if (s->hasCart) {
        if (!C.mineKnown) { C.mineKnown = true; C.seenMine = s->cartTrips; }
        else if (s->cartTrips != C.seenMine) { C.seenMine = s->cartTrips; startTrip(s, c3InCave()); }
    } else C.mineKnown = false;
    if (s->partnerCart) {
        if (!C.mateKnown) { C.mateKnown = true; C.seenMate = s->partnerCartTrips; }
        else if (s->partnerCartTrips != C.seenMate) { C.seenMate = s->partnerCartTrips; startTrip(s, mateInCave(s)); }
    } else C.mateKnown = false;

    // riders: you, or your partner (one at a time)
    bool youRide = c3p.riding && s->room == ROOM_NONE;
    int want = youRide ? 0 : (s->partnerRiding && s->room == ROOM_NONE) ? 1 : -1;
    float riderZ = want == 0 ? c3p.z : s->partnerZ;
    if (want >= 0) {
        if ((C.state != CS_CALL && C.state != CS_RIDE) || C.rider != want) { C.state = CS_CALL; C.rider = want; C.t = 0; C.tilt = 0; }
    } else if (C.state == CS_CALL || C.state == CS_RIDE) {
        if (C.state == CS_RIDE && C.rider == 0) C.rides = C.rides % 127 + 1;   // your ride: the others hear where it ended
        goPark(s);                                                      // it stays at the end you got off
    }

    switch (C.state) {
    case CS_CALL: {                                       // rolling over to the rider, braking as it arrives
        float d = riderZ - C.z;
        float step = d * 0.14f + (d > 0 ? 0.06f : -0.06f);
        if (fabsf(step) >= fabsf(d) || fabsf(d) < 0.15f) { C.z = riderZ; C.state = CS_RIDE; }
        else C.z += step;
        break; }
    case CS_RIDE:
        C.z = riderZ;
        break;
    case CS_FETCH:
    case CS_UP:
    case CS_DOWN: {
        C.t++;
        float to = C.state == CS_DOWN ? cart3dParkZ(s) : C.state == CS_FETCH ? home : C.z1;   // home can move (next floor) meanwhile
        C.z = C.z0 + (to - C.z0) * smooth01((float)C.t / C.legT);
        if (C.t >= C.legT) {
            C.z = to;
            if (C.state == CS_FETCH) startLeg(CS_UP, CART3D_TOWN_Z);
            else if (C.state == CS_UP) { C.state = CS_UNLOAD; C.t = 0; }
            else C.state = CS_HOME;
        }
        break; }
    case CS_UNLOAD:
        C.t++;
        C.tilt = C.t < UNLOAD_T - 8 ? sinf(clampf((float)C.t / (UNLOAD_T - 8), 0, 1) * (float)M_PI) * 0.6f : 0.0f;
        if (C.t >= UNLOAD_T) { C.tilt = 0; goPark(s); }
        break;
    default: {                                            // parked (at the dig it follows you down a floor)
        float to = cart3dParkZ(s), d = to - C.z;
        if (fabsf(d) > 40.0f) C.z = to;                   // new world / co-op floor: just be there
        else if (fabsf(d) > 0.01f) {
            float step = d * 0.06f + (d > 0 ? 0.02f : -0.02f);
            if (fabsf(step) >= fabsf(d)) C.z = to; else C.z += step;
        }
        break; }
    }

    if (C.state == CS_RIDE) C.inTown = C.z > (home + CART3D_TOWN_Z) * 0.5f;   // the end it's nearer to (a ride can be cut short)

    // wheels spin with the distance rolled (not on a big jump)
    float dz = C.z - C.lastZ;
    if (fabsf(dz) < 8.0f) C.wheel += dz / WHEEL_R;
    if (C.wheel > 1000.0f || C.wheel < -1000.0f) C.wheel = fmodf(C.wheel, 2.0f * (float)M_PI);
    C.lastZ = C.z;

    // riders hop up onto the cart's floor
    for (int w = 0; w < 2; w++) {
        float target = (C.state == CS_RIDE && C.rider == w) ? RIDE_LIFT : 0.0f;
        C.lift[w] += (target - C.lift[w]) * 0.3f;
        if (fabsf(target - C.lift[w]) < 0.002f) C.lift[w] = target;
    }

    // the heap while it waits at the dig: the fuller backpack of the players whose cart is switched on
    float f = 0;
    if (s->hasCart && s->cartOn) f = s->cartFill;
    if (s->partnerCart && s->partnerCartOn && s->partnerCartFill > f) f = s->partnerCartFill;
    if (C.inTown) f = 0;                                  // it waits in town, empty
    C.fill += (clampf(f, 0, 1) - C.fill) * 0.15f;
}

// ===================================================================
//  Drawing
// ===================================================================
void cart3dBuild(const C3State* s, const C3Camera* cam) {
    if (!C.init || s->room != ROOM_NONE) return;
    float far = cam->fogFar + 4.0f;
    float ex = cam->eye[0] - CART3D_X, ez = cam->eye[2] - C.z;
    if (ex * ex + ez * ez > far * far) return;            // lost in the dark up the tunnel
    if (!meshBoxView(CART3D_X - 2.0f, -0.3f, C.z - 2.2f, CART3D_X + 2.0f, 3.0f, C.z + 2.2f)) return;   // off screen
    if (!built) buildCart();
    voxFrame(cam->eye);

    for (int i = 0; i < 3; i++) {                         // this floor's ore colors for the lumps
        pal[K_ORE0 + i].r = s->cartOre[i][0];
        pal[K_ORE0 + i].g = s->cartOre[i][1];
        pal[K_ORE0 + i].b = s->cartOre[i][2];
        if (!pal[K_ORE0 + i].r && !pal[K_ORE0 + i].g && !pal[K_ORE0 + i].b) pal[K_ORE0 + i].r = pal[K_ORE0 + i].g = pal[K_ORE0 + i].b = 150;
    }
    float L[3];
    c3pLight(CART3D_X, 0.6f, C.z, 1.0f, L);

    VoxXf base;
    voxXfIdent(&base);
    voxXfTrans(&base, CART3D_X, 0.0f, C.z);
    voxXfScale(&base, PXU);
    if (C.tilt > 0.001f) {                                // tipping the ore out over its town end
        voxXfTrans(&base, 0, 0, 9.0f);
        voxXfRotX(&base, C.tilt);
        voxXfTrans(&base, 0, 0, -9.0f);
    }
    voxDraw(&cartM, rBody.q0, rBody.q1, &base, pal, L);
    static const float WX[2] = { -3.5f, 3.5f }, WZ[2] = { -4.5f, 4.5f };
    for (int a = 0; a < 2; a++)
        for (int b = 0; b < 2; b++) {
            VoxXf w = base;
            voxXfTrans(&w, WX[a], 2.5f, WZ[b]);
            voxXfRotX(&w, C.wheel);
            voxDraw(&cartM, rWheel.q0, rWheel.q1, &w, pal, L);
        }

    // the load
    float load = 0;
    if (C.state == CS_HOME) load = C.fill;
    else if (C.state == CS_UP) load = 1.0f;
    else if (cart3dIntroLoad > 0) load = cart3dIntroLoad;
    else if (C.state == CS_UNLOAD) load = C.t < (UNLOAD_T - 8) / 2 ? 1.0f : 0.0f;
    int n = (int)(load * N_LUMPS + 0.5f);
    if (load > 0.02f && n < 1) n = 1;
    for (int i = 0; i < n && i < N_LUMPS; i++) voxDraw(&cartM, rLump[i].q0, rLump[i].q1, &base, pal, L);

    // switched off: the little stop sign (only when nobody's cart is on)
    bool owned = s->hasCart || s->partnerCart;            // (without the upgrade there's nothing to switch)
    bool anyOn = (s->hasCart && s->cartOn) || (s->partnerCart && s->partnerCartOn);
    if (owned && !anyOn && C.state == CS_HOME) voxDraw(&cartM, rSign.q0, rSign.q1, &base, pal, L);

    // unloading: coins sparkle up out of it
    if (C.state == CS_UNLOAD && C.t > 10) {
        for (int i = 0; i < 12; i++) {
            float age = (float)(C.t - 10 - i * 3);
            if (age < 0 || age > 30) continue;
            float col[3] = { 1.45f, 1.2f, 0.45f };
            float x = CART3D_X + (hf(i * 3 + 1) - 0.5f) * 1.1f;
            float z = CART3D_TOWN_Z + 0.6f + hf(i * 3 + 2) * 0.8f;
            float y = 0.9f + age * (0.03f + hf(i * 3 + 3) * 0.02f);
            c3pSprite(MT_SPARK, x, y, z, 0.26f * (1.0f - age / 34.0f) + 0.06f, col);
        }
    }
}
