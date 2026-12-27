// Miner's Haven 3D - co-op mining for 2 to 4 players over local wireless.
//
// How it works
//   - One console hosts from the title menu's Co-op, up to three others join.
//     The host presses Start once everyone is in. The host's world and floor
//     are the shared floor; everyone mines the same blocks.
//   - Difficulty scales with the number of players: everything with health
//     (ores, treasure chests, golden floors, bosses) has x(players) health,
//     so x2 with 2 players up to x4 with 4. Each player still gets the same
//     ore, money and quest progress per minute as playing solo. Crit splashes,
//     which break blocks outright when solo, deal one player's share instead.
//     If someone leaves mid-game, the rest carry on and the health scales down.
//   - Block health is synced as a FRACTION of full health, and each console
//     turns its own damage into that fraction using its own block health. So
//     every player keeps their own backpack, upgrades, pickaxe, pets, money
//     and rebirths, and each one's progress really counts. All of it is saved
//     on the HOST's console, the guests' miners too (coopsave.h).
//   - Only the player who breaks a block gets its ore (with their own lucky
//     drops, chests and perks). A full backpack still lets you
//     hit blocks to help ("Assist"), you just don't get the ore.
//   - Co-op extras: Tandem Strikes (hit the same block within half a second
//     of a teammate = double damage), ore trading on the Co-op tab,
//     Buddy Boost (a weaker player always chips at least 35% of what the
//     strongest teammate does), pings + quick-chat on L + D-pad, synced bosses,
//     and rebirths / Boss Gong rematches that need EVERYONE.
//
// The 3D engine calls the "engine" functions below; main.c implements the
// "bridge" functions (they touch main.c's floor/player state).
#ifndef COOP_H
#define COOP_H

#include <3ds.h>
#include <stdbool.h>

#define COOP 1

#define COOP_COLS        14          // = COLS in main.c
#define COOP_ROWS        32          // = ROWS in main.c (floors are up to 8 long, chase #63)
#define COOP_FRAC_ONE    (1u << 24)  // full health as a fraction (Q24)
#define COOP_MAX_PLAYERS 4           // local wireless: host + up to 3 others (net.c NET_MAX_PLAYERS)
#define COOP_MATES       (COOP_MAX_PLAYERS - 1)   // teammate slots (everyone but you)
// Co-op difficulty: health multiplier for a game with this many players.
// One player's worth of health per player (solo = x1, 2 players = x2).
#define COOP_SCALE_FOR(players) ((players) < 1 ? 1 : (players))
#define COOP_HP_MULT_DEF COOP_SCALE_FOR(2)   // fallback if a message carries none

// ---------------------------------------------------------------------------
//  Engine API (called from main.c / the 3D code)
// ---------------------------------------------------------------------------
void coopTick(void);                       // once per frame (after hidScanInput)
void coopExit(void);                       // at shutdown
// Title-menu flow: the lobby (Host / Join) runs on the title screen. Host: coopTakeHostPick() turns
// true once, main.c shows the co-op saves, loads the picked one and calls coopHostGame(). Join: no save,
// the host sends your miner (coopsave.h: the whole co-op game is saved on the host's 3DS). When the host
// starts the game, coopTakeStart() turns true once: main.c calls coopBegin(). coopTakeEnded() turns true
// once when a co-op game ends (host left, everyone else left, or you left): main.c goes back to the title.
bool coopTakeHostPick(void);
void coopHostGame(void);
bool coopTakeStart(void);
void coopBegin(void);
bool coopTakeEnded(void);
void coopLeave(void);                      // pause menu "Leave co-op"

bool coopActive(void);                     // linked and playing together
bool coopIsHost(void);
bool coopIsGuest(void);
bool coopLocalReady(void);                 // you voted yes to rebirth (everyone must be in the Rebirth Room)
bool coopPartnerReady(void);               // at least one teammate voted yes
int  coopPlayerCount(void);                // players in this game, you included (1 when solo)
int  coopScale(void);                      // difficulty now: health x this for ores, chests, bosses (1 when solo)
int  coopHpMult(void);                     // old name for coopScale()

// Lobby (full bottom screen while open)
void coopOpenLobby(void);
bool coopLobbyOpen(void);                  // true: skip your own bottom-screen input
void coopDrawLobby(void);                  // draws the whole bottom screen (320x240)
void coopDrawLobbyTop(void);               // optional: top-screen title card (400x240)

// In-game "Co-op" page of the bottom screen's tab rail (x 0-271, the rail is main.c's),
// and teammate info for the 3D view
void coopDrawPage(void);                   // player cards (names, backpacks, signal, Trade), trade panel / trade window
bool coopTouchPage(touchPosition t);       // call while the touch screen is held (new taps and held +/-); true = used
bool coopPageAlert(void);                  // a teammate wants to trade / accepted, or voted for something you haven't
void coopSetLocalPose(float x, float z, float yaw, int anim);
void coopSetLocalY(float y);                     // your feet height (standing on a block in the cave)
float coopMateY(int i);                          // a teammate's feet height (0 = on the ground)
void coopSetLocalAim(int cx, int cy);      // block you're aiming at (-1 = none), for pings
void coopSetLocalScene(int scene);         // 0 town + cave, 2 Rebirth Room

// Teammates, by slot 0..COOP_MATES-1. A slot keeps the same player for the
// whole game (empty slots return false / -1), so the 3D code can keep
// per-slot animation state.
bool coopMateHere(int i);                  // this slot holds a teammate
bool coopMatePose(int i, float* x, float* z, float* yaw, int* anim, int look[4]);   // false until their first position
int  coopMateScene(int i);                 // -1 = empty slot
bool coopMateNearby(int i);                // in the same scene as you
bool coopMateTarget(int i, int* cx, int* cy);   // block they're aiming at
const char* coopMateName(int i);
bool coopMateEmote(int i, const char** text, int* age);   // speech bubble over them
u32  coopMyColor(void);                   // your own tag color (host blue; joiners red / green / purple, host-assigned)
u32  coopMateColor(int i);                 // their tag color (RGBA8, C2D_Color32 order), same on the strip and in 3D

// Everyone at once
bool coopPartnerNearby(void);              // at least one teammate is in the same scene as you
bool coopAllInScene(int scene);            // every teammate is in this scene (true when solo)
const char* coopPartnerName(void);         // every teammate: "Bob", "Bob and Ann", "Bob, Ann and Cy"
// Names of the teammates that match (same "A, B and C" form; "" if none)
enum { COOP_NAMES_ALL, COOP_NAMES_OUT_OF_ROOM, COOP_NAMES_NOT_READY, COOP_NAMES_READY,
       COOP_NAMES_NOT_GONG, COOP_NAMES_GONG, COOP_NAMES_NOT_ELIGIBLE, COOP_NAMES_RIDER, COOP_NAMES_HOST };
const char* coopNames(int which);

// The ONE Mine Cart in the 3D world (cart3d.c): it makes a trip whenever any
// player's backpack is auto-sold. Teammates' side of it:
//   owned: a teammate owns the Mine Cart, on: one of those has it on (Select),
//   fill: the fullest backpack among those (0..1), trips: total teammate auto-sells (any change = a trip),
//   rider: the slot riding it now (-1 = nobody; only teammates in your scene count)
void coopMatesCart(bool* owned, bool* on, float* fill, int* trips, int* rider);
// The Mine Cart byte in the status message
#define COOP_CART_OWNED     0x01           // owns the Mine Cart upgrade
#define COOP_CART_ON        0x02           // switched on (Select)
#define COOP_CART_FILL(b)   (((b) >> 2) & 7)   // backpack 0-7 (7 = full)
#define COOP_CART_TRIPS(b)  (((b) >> 5) & 7)   // counts auto-sells (wraps at 8)
#define COOP_ANIM_RIDING    4              // pose anim bit: riding the cart
#define COOP_ANIM_FPV       0x40           // pose anim bit: first-person view (= C3_ANIM_FPV in cave3d.h)

// Fishing at the Riverside dock: teammates see your rod, line, bobber, bites and
// catches (fish3d.c draws them). In co-op the dock has a wide end with 4 spots,
// one per player color, so everyone can fish at once.
typedef struct {
    bool  active;                          // fishing right now (or in the Fish Log opened from fishing)
    u8    state;                           // F3_* (fish3d_types.h)
    u8    timer;                           // frames left in WAIT / BITE (capped at 255)
    s8    species;                         // FISH[] index, -1 = nothing on the line
    u8    r, g, b;                         // that fish's color
    bool  drip, rare, goldRod, dripRod;
    u8    landed, lost;                    // count up (and wrap) on every catch / escape
    float castDist, castSide;              // where the bobber landed
    float fishPos, fishVel, zonePos, zoneW, progress;   // the reel bar
} CoopFish;
void coopSetLocalFish(const CoopFish* f);  // every frame (active = false when you're not fishing)
bool coopMateFish(int i, CoopFish* out);   // false = that teammate isn't fishing where you are
int  coopMyDockSpot(void);                 // your spot on the co-op dock (= your player color 0..3), -1 = solo
int  coopMateDockSpot(int i);              // a teammate's spot (-1 = empty slot)

#define COOP_PING_MAX 4
enum { PING_HERE = 0, PING_HELP = 1 };
int  coopPingCount(void);
bool coopPingGet(int i, int* cx, int* cy, int* kind, int* age, bool* mine);
const char* coopPingFrom(int i);           // "you" or the teammate's name

// Effects the engine can show
int  coopTandemFlash(int cx, int cy);      // frames left of a Tandem Strike spark on this cell (0 = none)
int  coopFloorLoads(void);                 // bumps when the host's floor replaced the grid (rebuild meshes)

// ---------------------------------------------------------------------------
//  Hooks (one line each inside main.c's mining code)
// ---------------------------------------------------------------------------
void coopLocalHit(int cx, int cy, int* dmg, bool quiet);   // hitBlockEx: replaces hp -= dmg
void coopLocalBossHit(long long* dmg, bool quiet);         // hitBoss: replaces bossHp -= d
void coopOnBreak(int cx, int cy);                          // breakBlock start
void coopOnFloorGenerated(void);                           // generateFloor end
bool coopBlockNextFloor(void);                             // nextFloor start: true = return (guest asks host)
void coopOnFloorCleared(void);                             // onFloorCleared
bool coopBlockRebirth(void);                               // startRebirth start: true = return (wait for both)
bool coopBlockCaveSwitch(int cave);                        // switchCave start: true = return (guest: asked the host to move everyone)
void coopOnCaveSwitched(int cave, u8 by);                  // host, after switching: everyone to that world + the plaza (by 0 = you)
int  coopTradeLocked(int ore);                             // ore on your side of an open trade (can't be sold/used)
bool coopTradePetLocked(int pet);                          // this pet is on the trade table (can't be bought)
int  coopTradeReserve(void);                               // backpack room an accepted trade still needs
bool coopAssistMode(void);                                 // hits land even with a full backpack

// ---------------------------------------------------------------------------
//  Boss clock + rematch (Dec 7). The host runs the boss clock and sends it to
//  everyone. When it runs out the host tells the others, then sends the floor
//  before the boss: you're all knocked back. To fight the boss again EVERY
//  player rings the Boss Gong (like rebirthing); the host then makes the boss
//  floor again. A vote lasts 2 minutes.
// ---------------------------------------------------------------------------
bool coopBossRetryVote(void);     // you rang the gong: true = co-op takes it (waits for everyone), false = solo (retry now)
bool coopBossVoteLocal(void);     // you rang it, waiting for the others
bool coopBossVotePartner(void);   // at least one teammate rang it
void coopOnBossFail(int floor);   // host: the clock ran out on this boss floor (call before making the new floor)
void coopBossClockSync(void);     // host: send the boss clock to everyone
void coopBossClockRequest(void);  // guest: you reached / hit the boss, ask the host to start the clock

// ---------------------------------------------------------------------------
//  Bridge (implemented in main.c, coop bridge block)
// ---------------------------------------------------------------------------
typedef struct {
    u16 floorId;                 // changes every time the host makes a floor
    u8  cave;
    u8  golden;
    u16 floor;
    u8  goldenOre;
    s8  chestX, chestY;
    u8  chestRarity;
    u8  bossActive;
    u8  bossType;
    u8  hpMult;
    u8  pad;
    u32 bossFrac;
    u8  type[COOP_ROWS][COOP_COLS];
    u8  frac[COOP_ROWS][COOP_COLS];      // health left, 0..255 of full (coopFracPack: 0 = gone; fits one net message)
    u16 bossClockLeft;                   // the boss clock: frames left...
    u16 bossBackFloor;                   // a boss on this floor knocked you back (0 = none): the gong is out
    u8  bossClockOn;                     // ...and whether it runs
    u8  bossPad[3];
    u8  hitFrom[COOP_MATES];             // these players' (net ids)...
    u8  hitPad;
    u16 hitN[COOP_MATES];                // ...first hitN hit messages are already in this floor
    u32 nextSeed;                        // the next floor's seed (its first layer shows on the cave face; 0 = none)
} CoopFloor;
static inline u8  coopFracPack(u32 f)  { if (!f) return 0; u32 b = (u32)(((unsigned long long)f * 255 + COOP_FRAC_ONE - 1) / COOP_FRAC_ONE); return (u8)(b > 255 ? 255 : b < 1 ? 1 : b); }
static inline u32 coopFracUnpack(u8 b) { return b >= 255 ? COOP_FRAC_ONE : (u32)((unsigned long long)b * COOP_FRAC_ONE / 255); }
_Static_assert(sizeof(CoopFloor) <= 1200, "a floor must fit one net message (NET_MSG_MAX)");

bool      mhcWorldControls(void);                // the buttons walk, mine and look right now (no menu open): run them through controlsMap
int       mhcCellType(int cx, int cy);           // -1 out of range, 0 = empty
long long mhcCellMaxHp(int cx, int cy);          // local full health incl. the co-op multiplier
u32       mhcCellFrac(int cx, int cy);           // hp/maxHp right now as a fraction
u32       mhcBossFrac(void);
void      mhcSetCellHp(int cx, int cy, u32 frac);// write hp[][] from a fraction (0 does NOT break it)
void      mhcRemoteBreak(int cx, int cy);        // a teammate broke it: break + reward locally
void      mhcRemoteHitFx(int cx, int cy);        // a teammate's hit landed (small shake/sound)
void      mhcScaleFloorHp(int num, int den);     // maxHp/hp (and the boss) x num/den
void      mhcFillFloor(CoopFloor* f);            // host: describe the current floor
void      mhcLoadFloor(const CoopFloor* f);      // guest: replace the current floor
bool      mhcBossActive(void);
long long mhcBossMaxHp(void);
void      mhcSetBossHp(u32 frac);                // write bossHp from a fraction (0 does NOT defeat it)
void      mhcDefeatBoss(void);                   // a teammate finished the boss: payout locally
void      mhcNextFloor(void);                    // host: go to the next floor (as if A was pressed)
bool      mhcFloorCleared(void);
bool      mhcRebirthEligible(char* why, int n);  // floor 100 cleared and enough money
void      mhcStartRebirth(void);                 // run the normal rebirth (skips the co-op gate)
void      mhcGetLook(int look[4]);
void      mhcPack(int* used, int* cap);
// trading (Co-op tab): ore ids are main.c's (1 .. mhcOreTypes()-1)
int       mhcOreTypes(void);
int       mhcInvCount(int ore);                   // how many you carry
void      mhcInvAdd(int ore, int n);              // trade: add (n > 0) or take away (n < 0)
const char* mhcOreName(int ore);
long long mhcOreWorth(int ore, int count);        // what you'd sell them for now
void      mhcDrawOre(int ore, float x, float y);  // 15x15 ore icon on the bottom screen
// what teammates see on the Co-op tab, and pets in trades (pet ids = main.c PETS[], at most COOP_PETS)
#define   COOP_PETS 16          // 15 pets since the per-world pets (masks are 16 bits)
long long mhcMoney(void);
long long mhcBagWorth(void);
int       mhcPetCount(void);
const char* mhcPetName(int pet);
bool      mhcPetOwned(int pet);
int       mhcPetLevel(int pet);
int       mhcPetXp(int pet);
int       mhcPetOut(int which);                   // 0 = first pet out, 1 = second (-1 = none)
void      mhcPetGive(int pet);                    // traded away: no longer yours (put away if it was out)
void      mhcPetTake(int pet, int xp);            // traded to you, with its XP
void      mhcDrawPet(int pet, float cx, float cy);// pet sprite centered at (cx, cy) on the bottom screen
long long mhcTapRefHp(void);                   // health of the block mhcTapFrac is measured against
u32       mhcTapFrac(void);                      // one tap on this floor's commonest ore, as a fraction
int       mhcCave(void);
const char* mhcCaveName(int c);
void mhcSwitchCaveFor(int cave, const char* who);         // host: a guest picked this world: switch + to the plaza
void mhcWorldMoved(int cave, const char* who, bool me);    // guest: the host moved everyone: to the plaza + notice
int       mhcFloor(void);
int       mhcRebirths(void);
void      mhcToast(const char* text);
void      mhcChatNote(const char* name, u32 color, const char* text);   // a teammate wrote: a small card on the top screen
void      mhcSfx(int which);                     // 0 cursor, 1 tab, 2 buy, 3 deny, 4 portal, 5 sell
void      mhcSaveSoon(void);
void      mhcTradeDone(void);                    // a trade went through (stats / achievements)
void      mhcLeaveWorld(int c);                  // a guest's host is moving everyone to world c: the Mine Cart sells first if it should
u8        mhcCartSpot(void);                     // where the shared Mine Cart was left, for the status message (cart3dSpot)
void      mhcCartHeard(u8 spot);                 // a teammate's
u8        mhcCartState(void);                    // your Mine Cart for the status message (COOP_CART_*)
// boss clock + rematch
void      mhcBossClockGet(u8* on, u16* left, u16* backFloor);   // host: for the floor message
void      mhcBossSync(bool on, int left, int backFloor);        // guest: take the host's clock (backFloor < 0 = leave it)
void      mhcBossClockStart(void);                // host: a teammate reached / hit the boss
void      mhcBossFailed(int floor);               // guest: the host's clock ran out on this boss floor
bool      mhcBossRetryReady(void);                // knocked back and still on the floor before the boss
void      mhcBossRetry(void);                     // host: everyone rang the gong
void      mhcBossGongRung(void);                  // a teammate rang the Boss Gong (swing + sound)
const char* mhcFishName(int species, bool drip);  // "Golden Carp" / "Drip Golden Carp" (teammates' catches)

#endif
