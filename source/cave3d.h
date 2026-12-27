// The 3D world of the beta: the town, the cave entrance in the cliff, and
// the tunnel of floors behind it. Plain C (no 3DS headers): the 3DS draws
// the batches it builds with gfx3d.c, the PC preview with a software
// rasterizer (tools/world3d_preview.c).
//
// World units: 1 unit = one block (about 14 pixels of the 2D art).
//   +x = east, +y = up, the town is at z > 0 and the cave runs toward -z.
//   Town ground is y = 0. The cliff face (with the cave mouth) is at z = 0.
//
// The cave: a 4-wide entrance tunnel (ENTRY_LEN long), then one chunk per
// floor, 14 wide x 4 tall x 6-8 deep. Each floor's 2D grid (up to 32 rows x 14 cols)
// fills its chunk: col = x, row r -> height 3 - r % 4, depth r / 4. So the
// whole 2D game (pets, crits, bosses, chests, saves) works unchanged, and
// every floor you clear makes the tunnel 4 blocks longer: the deeper you go,
// the further you walk to get back to town.
#pragma once
#include <stdbool.h>
#include "mesh3d.h"

#define C3_COLS      14
#define C3_ROWS      32                 // = CHUNK_H * CHUNK_D (= ROWS in main.c)
#define CHUNK_W      14
#define CHUNK_H      4                  // the dig face is 4 blocks tall
#define CHUNK_D      8                  // the longest floor: each floor is c3FloorD() long (chase #63)
#define ENTRY_H      3.0f               // the entrance tunnel (cave mouth) stays 3 tall
#define PLAYER_H     1.6f               // feet to the top of the head (block collision)
#define ENTRY_LEN    6.0f
#define ENTRY_HALF_W 2.0f
#define PX_TO_UNIT   (1.0f / 14.0f)       // 2D art pixels -> world units
#define C3_FOVY_DEG  62.0f                // vertical field of view (gfx3d.c and the PC preview)

// Floor lengths (chase #63): every floor is 14 wide x 4 tall x 6, 7 or 8 blocks long, picked
// from the world + floor number (so every console in co-op agrees, and floors you've cleared
// keep their length). Boss floors (every 25th) stay 4 long round the boss. A floor's blocks use
// grid rows 0 .. 4 * len - 1; the rows past it are rock.
#define C3_BOSS_EVERY 25                // = BOSS_EVERY in main.c
#define C3_BOSS_LEN   4
static inline int c3FloorD(int cave, int floor) {
    if (floor % C3_BOSS_EVERY == 0) return C3_BOSS_LEN;
    unsigned n = (unsigned)cave * 0x9E3779B1u ^ (unsigned)floor * 0x85EBCA77u;
    n ^= n >> 15; n *= 0x2C1B3C6Du; n ^= n >> 12; n *= 0x297A2D39u; n ^= n >> 15;
    return 6 + (int)(n % 3u);
}
static inline int c3FloorRows(int cave, int floor) { return c3FloorD(cave, floor) * 4; }
// Front plane (z) of floor f's chunk in a world whose first floor is minFloor (the floors before it add up)
float c3FloorZ(int cave, int minFloor, int floor);

// Grid cell <-> chunk voxel
static inline int c3CellX(int cx)  { return cx; }
static inline int c3CellY(int cy)  { return CHUNK_H - 1 - cy % CHUNK_H; }
static inline int c3CellZ(int cy)  { return cy / CHUNK_H; }
static inline int c3Row(int y, int z) { return z * CHUNK_H + (CHUNK_H - 1 - y); }

// Places you can use with A / X / Y
enum { SPOT_NONE, SPOT_MARKET, SPOT_SHOP, SPOT_ALCH, SPOT_PORTAL, SPOT_TEMPLE, SPOT_COOP,
       SPOT_QUEST, SPOT_STATS, SPOT_TROPHY, SPOT_FISH, SPOT_MERCHANT, SPOT_CART, SPOT_GEMS, NUM_SPOTS };
// More places, handled by places3d.c (Wardrobe, Pet Corner, inside the Shop)
enum { SPOT_WARDROBE = NUM_SPOTS, SPOT_PETS, SPOT_SHOPKEEP, SPOT_SHOPDOOR, SPOT_TOOLWALL, NUM_SPOTS_ALL };   // TOOLWALL = the Shop's rack

// Rooms you walk into (the Shop, the Rebirth Room...). Each is its own little
// 3D scene at its own coordinates far from the town (z >= 200), so nothing
// overlaps and the co-op partner only shows up when they're in the same room.
enum { ROOM_NONE, ROOM_SHOP, ROOM_REBIRTH, NUM_ROOMS };

// A co-op teammate, by slot (up to 3: co-op is 2 to 4 players). Draw only.
#define C3_MATES 3
#define C3_ANIM_FPV 0x40         // anim bit: that player is in first-person view (body turns with their camera)
typedef struct {
    bool  on;                  // in the same place as you (town + cave, or the same room)
    float x, z, yaw;
    float y;                   // feet height (standing on a block in the cave)
    int   anim;                // bit 2 (4) = riding the Mine Cart, C3_ANIM_FPV = in first-person view
    int   cx, cy;              // block they aim at (-1 = none)
    int   look[4];             // Wardrobe look
    bool  riding;              // riding the ONE Mine Cart now
    bool  fishing;             // fishing from their dock spot (holds the rod; fish3d.c draws the rod, line and bobber)
} C3Mate;

// Graphics detail (Settings > Graphics detail, chase #48): how much optional
// eye candy the 3D world builds each frame. Low is for the Old 3DS (fewer voxel
// decorations and trees at full detail, fewer particles, cheaper living walls,
// and the Pet Corner pets only up close). main.c copies gSettings.detail here.
enum { C3_DETAIL_LOW, C3_DETAIL_MED, C3_DETAIL_HIGH };
extern int c3Detail;

typedef struct {
    // game state (filled by main.c every frame)
    int  cave, floor, minFloor, maxFloor, frame;
    const int* grid;           // [C3_ROWS * C3_COLS], 0 = dug out
    const int* nextGrid;       // the next floor's blocks (same layout; NULL = none): its first layer shows on the cave face
    bool nextBoss; int nextBossType;   // the next floor is a boss floor (its face shows the boss chamber), of this ore
    const int* hp;
    const int* maxHp;
    int  chestX, chestY, chestRarity;
    bool bossActive; int bossType, bossX0, bossY0, bossCells, bossFlash;
    bool golden, cleared;
    bool portalOpen, templeOpen, merchantHere, questReady, hasCart;
    bool gemCutting;           // you're cutting a gem: the Gem Cutter's wheel runs fast and throws sparks
    bool  bigJobReady;                     // the weekly Big Job is waiting to be claimed (its post's star lights up)
    float walkMul;             // Walk Speed upgrade: walk + sprint x this (1.0 = base, 0 = unset, treated as 1.0)
    int  pets[2];              // -1 = none
    int  petAcc[2];            // what each following pet wears (ACC_*, pets3d.h)
    int  petTricks[2];         // the tricks each one knows (bit per TRICK_*, pets3d.h)
    int  targetCx, targetCy;   // block under the crosshair (-1 = none)
    int  partnerCx, partnerCy; // first nearby teammate's aimed block (-1 = none); every one is in mate[]
    bool night;                // lamps glow
    float outside[3];          // outdoor light 0..1 (day/night, sunset tint)
    float sky[3];              // horizon color (outdoor fog)
    float weatherKind;         // 0 none, 1 embers, 2 snow, 3 spores, 4 stardust
    unsigned char weatherRgb[3];
    int   townEvent;           // town weather event: 0 none, 1 Gold Rush, 2 Meteor Shower, 3-7 Ember/Aurora/Spore/Starfall/Market (riverside.h TOWNWX_*)
    float townEventStr;        // its fade, 0..1 (amb3d.c amb3dEventMotes, wx3d.c props, scenery.c sky)
    // co-op teammates (draw only): mate[] by slot. partner* = a summary for the
    // one-cart code: partner = any teammate here, partnerX/Z/Yaw/Anim = the one
    // riding the cart (else the first one here).
    C3Mate mate[C3_MATES];
    bool fishing;              // you're fishing: the miner holds the rod (actors3d.c), the pickaxe is put away
    bool hideYou;              // don't draw you: the Trophy Walk's camera would have you in the picture
    bool dressing;             // at the Wardrobe: the camera faces you, so you're drawn even in first person, well lit
    unsigned char brews;       // World Brews at work on you, a bit per world (1 Ember, 2 Frost, 4 Spore, 8 Stardust): motes around the miner
    bool bigDock;              // co-op: the dock has a wide end with 4 fishing spots (c3DockSpot)
    bool partner; float partnerX, partnerZ, partnerYaw; int partnerAnim;
    int  room;                 // ROOM_* you're inside (ROOM_NONE = the town + cave)
    // the Mine Cart (cart3d.c): ONE cart, shared in co-op. hasCart (above) = you own the upgrade.
    bool  cartOn;              // your cart is switched on (Select)
    float cartFill;            // your backpack, 0..1 (the ore heap in the cart)
    int   cartTrips;           // counts up every time your backpack is auto-sold (the cart makes a trip)
    unsigned char cartOre[3][3];   // three of this floor's ore colors (the heap)
    bool  partnerCart, partnerCartOn, partnerRiding;   // a teammate owns the cart / has it on / one rides it now
    float partnerCartFill;     // the fullest teammate backpack among carts switched on
    int   partnerCartTrips;    // every teammate auto-sell added up (any change = a trip)
    // boss floors (boss3d.c): the giant ore fills cells bossX0.. x the depth slices of rows bossY0..
    unsigned char bossRgb[3];  // the boss ore's color (world tint applied)
    float bossHpFrac;          // boss health left, 1 = full (its cracks spread as it drops)
    bool  bossGong;            // a boss knocked you back: the Boss Gong stands in front of this floor
    int   bossGongRing;        // frames since the gong was rung (big = still)
    bool  bossGongVoted;       // co-op: you rang it and wait for your partner (it glows steady)
    // the world's boss mechanic (bossmech.c, chase #49): 0 weak spot, 1 molten, 2 freeze, 3 spores, 4 eclipse
    int   bossMech, bossWeakCol, bossShrug;   // weak column 0..7 (-1 none); frames of the eclipse "no damage" shimmer
    float bossWeakFresh, bossHeat, bossIce, bossSpores, bossDark, bossStar;   // 0..1 each
} C3State;

typedef struct {
    float x, y, z;             // feet
    float vy;                  // jump
    float yaw, pitch;          // radians; yaw 0 looks toward -z
    bool  ground;
    float walk;                // distance walked (sprite animation)
    bool  faceLeft;
    int   swing;               // frames left of the pickaxe swing
    bool  thirdPerson;
    float camDist;             // smoothed third-person distance
    bool  riding;              // in the rail cart
    float rideDir;             // -1 deeper, +1 toward town
} C3Player;

extern C3Player c3p;
extern float c3IntroGlow[2][5];                // the opening intro (intro3d.c): its lights, and how far back the tunnel shows
extern int   c3IntroBack;

typedef struct {
    float eye[3];              // camera position
    float yaw, pitch;
    float fogColor[3];         // where the world fades to
    float fogNear, fogFar;
    bool  inCave;              // mostly underground (the sky isn't drawn)
    float caveAmount;          // 0 outside .. 1 deep in the cave
    bool  filming;             // the room's own camera (C3Room.film), not one that follows you
} C3Camera;

// A room plugs in with this (see ROOM_*). While C3State.room is set, cave3d.c
// builds only that room (then the player, pets and partner), collides with
// solid(), lights every vertex with light() and fogs with the room's fog.
// Builders for room files are in c3parts.h.
typedef struct {
    bool (*solid)(const C3State* s, float x, float z);              // can't stand here (feet, 0.28 radius checked by cave3d)
    bool (*camSolid)(const C3State* s, float x, float y, float z);  // third-person camera can't sit here
    void (*light)(float x, float y, float z, float shade, float out[3]);
    void (*build)(const C3State* s, const C3Camera* cam);
    float fogColor[3], fogNear, fogFar;
    bool (*film)(const C3State* s, float eye[3], float* yaw, float* pitch);   // a camera of its own for now (the rebirth blast), or NULL / false
} C3Room;
void  c3RegisterRoom(int room, const C3Room* def);

void  c3Init(void);
void  c3ResetPlayer(void);                      // stand in the plaza facing the cave
void  c3PlaceAtCave(void);                      // stand just outside the cave mouth
// Walk / look. fwd, strafe in -1..1; returns the distance moved.
float c3Move(const C3State* s, float fwd, float strafe, bool jump, bool sprint);
void  c3Look(float dYaw, float dPitch);
bool  c3Raycast(const C3State* s, int* cx, int* cy, float* dist);   // block under the crosshair (current floor)
int   c3Spot(const C3State* s);                 // SPOT_* the player can use right now
void  c3SpotLabel(int spot, float out[3]);      // where to float the spot's name
const char* c3SpotName(int spot);
int   c3PlayerFloor(const C3State* s);          // floor the player is standing in (0 = town / entrance)
float c3DistToTown(void);                       // blocks of tunnel between you and the cave mouth
bool  c3InCave(void);
void  c3PlaceAtDock(int spot);                   // fishing: end of the dock, facing the river (spot: c3DockSpot)
// Where a fishing spot is: feet x/y/z, facing yaw. spot < 0 = the one spot at the end of the
// plain dock (solo); 0..3 = the 4 spots along the wide end of the co-op dock (one per player color)
void  c3DockSpot(int spot, float* x, float* y, float* z, float* yaw);
float c3DeckLift(const C3State* s, float x, float z);   // how high the deck is under (x, z): 0 off the dock
// Rooms (ROOM_*): c3EnterRoom remembers where you stood outside and puts you in the room at x, z
// facing yaw; c3ExitRoom puts you back outside. c3Room() = the room you're in (main.c copies it
// into C3State.room). While inside, c3OutsidePos gives the outside spot (save that one).
// c3ForgetRoom: you're outside again, nothing remembered (new game / save loaded).
int   c3Room(void);
void  c3EnterRoom(int room, float x, float z, float yaw);
void  c3ExitRoom(void);
bool  c3OutsidePos(float* x, float* z, float* yaw);
void  c3ForgetRoom(void);
void  c3KeepOut(const C3State* s);              // step out of rock after the floor changed under you
bool  c3CellExposed(const C3State* s, int cx, int cy);   // a face of the block touches air
float c3CellDist(const C3State* s, int cx, int cy);      // miner's eyes -> block middle
bool  c3CanRide(const C3State* s);              // standing on the Mine Cart's rails
void  c3CellCenter(const C3State* s, int cx, int cy, float out[3]);
void  c3Camera(const C3State* s, C3Camera* cam);
float c3FloorAt(const C3State* s, float z);     // the floor at z, with how far through it (47.5 = halfway); 0 = town, the entrance
float c3FloorFrontZ(const C3State* s);          // z of the current floor's front (where its chunk starts)
// A boss knocked you back a floor: if you stand in (or past) the current floor's chunk,
// step back out in front of it, facing it. Nothing happens in town or in a room.
void  c3PlaceBeforeFloor(const C3State* s);

// Effects
void  c3Tick(const C3State* s);                 // particles, swing, ride
void  c3BreakFx(const C3State* s, int cx, int cy, int ore, int count);   // debris burst from a broken block
void  c3HitFx(const C3State* s, int cx, int cy, bool crit);              // chips + sparks on a hit
void  c3Shake(float amount);
extern bool  c3HeadBob;                        // Settings: head bobbing (1st person: the view and your tool sway as you walk)
extern float c3ShakeScale;                     // 0 = Settings: screen shake off

// Builds every batch for this frame (mesh3d.h). facRects = facades.h FacRect[NUM_FACADES].
void  c3Build(const C3State* s, const C3Camera* cam, const void* facRects);

// Ore texture coordinates in the blockart atlas (also used by the preview)
void  c3OreUV(int slot, float uv[4][2]);

