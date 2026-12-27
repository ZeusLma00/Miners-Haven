// Miner's Haven 3D - co-op mining for 2 to 4 players. See coop.h for the rules.
#include "coop.h"
#include "net.h"
#include "coopsave.h"
#include "font.h"
#include "ui.h"
#include "controls.h"
#include "scenery.h"
#include <citro2d.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------------------------------------------------------------------------
//  Tuning
// ---------------------------------------------------------------------------
#define TANDEM_WINDOW      30      // frames: two players hit the same block within 0.5 s...
#define TANDEM_MULT        2       // ...and that hit does double damage
#define TANDEM_FLASH       24      // spark frames on the cell
#define BUDDY_MIN_PCT      35      // Buddy Boost: your taps chip at least 35% of the strongest teammate's
#define PING_FRAMES        (60 * 6)
#define EMOTE_FRAMES       (60 * 3)
#define POSE_EVERY         2       // frames between position updates
#define STATUS_EVERY       30
#define READY_TIMEOUT      (60 * 120)  // a rebirth "ready" lasts 2 minutes
#define HIT_BATCH          64

// ---------------------------------------------------------------------------
//  Messages (every message goes to every player; net.c tells us who sent it)
// ---------------------------------------------------------------------------
enum {
    M_HELLO = 1, M_START, M_FLOOR, M_REQFLOOR, M_HITS, M_NEXT, M_POSE, M_STATUS,
    M_PING, M_EMOTE, M_TRADE, M_REBIRTH_GO, M_BYE,   // (M_TRADE took Haven Rush's old slot)
    M_BOSS_CLOCK, M_BOSS_FAIL, M_BOSS_VOTE,
    M_LEFT,                                  // host -> everyone: this player's link is gone
    M_COLORS,                                // host -> everyone: each player's tag color (fixed per player, same on every 3DS)
    M_FISH,                                  // anyone: my fishing game at the dock (rod, bobber, bites, catches)
    M_WORLD,                                 // guest -> host: "take us to this world" (req); host -> all: everyone moved there
    M_CHAT,                                  // anyone: a chat message (typed on the 3DS keyboard)
    M_TYPING                                 // anyone: my game is paused (chat keyboard, HOME Menu) / runs again
};

typedef struct {
    u8   ver, hpMult, rebirths, cave;
    u16  floor;
    s8   look[4];
    char name[24];
    u32  whoHi, whoLo;                     // which console this is (coopsave.h): the host finds your miner with it
} MsgHello;

typedef struct { u8 hpMult, players; } MsgStart;
typedef struct { u8 id; } MsgLeft;
typedef struct { u8 n, pad[3]; u8 id[COOP_MAX_PLAYERS]; u8 col[COOP_MAX_PLAYERS]; } MsgColors;

#define HIT_BOSS     255
#define HF_QUIET     1
#define HF_TANDEM    2
#define HF_BREAK     4       // "this cell broke on my side" (no damage value)
typedef struct { u8 cx, cy, flags, pad; u32 frac; } HitEntry;
typedef struct { u16 floorId; u8 n, pad; HitEntry e[HIT_BATCH]; } MsgHits;

typedef struct { float x, z, yaw; u8 anim; s8 aimX, aimY; u8 scene; float y; } MsgPose;   // y = feet height (standing on blocks)

typedef struct {
    u32 tapFrac;
    u16 used, cap;
    u8  eligible, ready, rebirths, cart;   // cart: Mine Cart byte (COOP_CART_*, coop.h)
    s8  look[4];
    u8  bossVote, cartSpot;                // cartSpot: where the shared Mine Cart was left (cart3dSpot, proto 17)
    u16 petMask;                           // pets owned (bit = PETS[] index in main.c; proto 9: 16 bits, 15 pets)
    s8  petOut[2];                         // pets following (-1 = none)
    u8  petLv[COOP_PETS];
    long long money, worth;                // their money and what their backpack sells for (Co-op tab)
} MsgStatus;

// fishing (proto 7): sent every FISH_EVERY frames while fishing, at once (reliable) when
// the state changes, a fish is landed or gets away, and once more when you stop
#define FISH_EVERY   4
#define FISH_TIMEOUT 120                   // frames without word from an angler: stop drawing their line
#define FF_ACTIVE 1
#define FF_DRIP   2
#define FF_RARE   4
#define FF_GOLD   8
#define FF_RAINBOW 16
typedef struct {
    u8    flags, state, timer; s8 species;
    u8    r, g, b, landed;
    u8    lost, pad[3];
    float castDist, castSide, fishPos, fishVel, zonePos, zoneW, progress;
} MsgFish;

typedef struct { u8 cave, by, req, pad; } MsgWorld;   // by = the player who picked the world (net id)

typedef struct { s8 cx, cy; u8 kind; } MsgPing;

// chat (#30, proto 8): one Chat button on the Co-op tab; new messages light its badge and show a small card on the top screen (hudChat)
#define CHAT_LEN    64                     // characters in one message (incl. the end)
#define CHAT_LOG    40                     // messages kept
#define CHAT_GRACE  (60 * 180)             // a teammate at the keyboard isn't timed out for 3 minutes
typedef struct { char text[CHAT_LEN]; } MsgChat;
typedef struct { u8 on; } MsgTyping;       // AWAY_*
enum { AWAY_NO, AWAY_TYPING, AWAY_HOME };  // their game stands still: chat keyboard / HOME Menu or closed lid
typedef struct { u8 what; } MsgRebirth;    // RB_*
enum { RB_ASK, RB_YES, RB_NO, RB_GO };     // host: "still ready?", guests: yes / no, host: everyone go
typedef struct { u8 id; } MsgEmote;

// boss clock + rematch (Dec 7)
typedef struct { u16 floorId; u16 left; u8 on, pad[3]; } MsgBossClock;   // host -> all: the clock; guest -> host: "start it"
typedef struct { u16 floor; u8 pad[2]; } MsgBossFail;                    // host -> all: out of time on this boss floor
typedef struct { u8 yes; } MsgBossVote;                                  // anyone: I rang the Boss Gong (0 = vote dropped)

// ---------------------------------------------------------------------------
//  State
// ---------------------------------------------------------------------------
typedef enum {
    CP_OFF, CP_MENU, CP_HOSTING, CP_SCAN_PENDING, CP_JOINLIST, CP_JOIN_PENDING,
    CP_HANDSHAKE, CP_READY, CP_STARTING, CP_PLAYING, CP_MESSAGE
} Phase;

static Phase  phase = CP_OFF;
static bool   lobbyOpen;
static int    sel;                         // highlighted lobby button
static int    frame;
static bool   host;
static int    hpMult = COOP_HP_MULT_DEF;   // difficulty scale of this game = COOP_SCALE_FOR(players); the host's value wins
static char   msgTitle[40], msgText[96];   // CP_MESSAGE screen

static NetHostInfo hosts[NET_MAX_HOSTS];
static int    hostN, joinIdx;

// shared floor
static u16    floorId;
static bool   floorValid;                  // guest: false until the host's floor arrives
static bool   floorScaled;                 // host: the local floor has the co-op multiplier applied
static bool   loadingFloor;                // inside mhcLoadFloor (ignore the generateFloor hook)
static bool   applyingRemote;              // inside a teammate's break (don't echo it back)
static u32    frac[COOP_ROWS][COOP_COLS];
static u32    bossFrac;
static int    myHitAt[COOP_ROWS][COOP_COLS];
static int    mateHitAt[COOP_ROWS][COOP_COLS];   // last hit by ANY teammate (Tandem Strikes)
static int    myBossHitAt, mateBossHitAt;
static u8     tandemFx[COOP_ROWS][COOP_COLS];
static MsgHits outHits;
// Guest: the last hit messages you sent. A floor the host sends again may have been packed before they got
// there; it says how many it knew (CoopFloor.hitN), and the ones after that are put back in.
#define HIT_LOG 32
static MsgHits hitLog[HIT_LOG];
static u16    hitsSent;
// Guest: hits kept back while the host's game stands still (it would drop you when too many pile up), one entry per block
#define HELD_ANY 0x80
static u32    heldFrac[COOP_ROWS][COOP_COLS], heldBossFrac;
static u8     heldFlags[COOP_ROWS][COOP_COLS], heldBossFlags;
static bool   heldAny;
static int    floorLoads;
static bool   startTaken;                  // main.c picked up the start
static bool   hostPick;                    // "Host a game" was pressed: main.c shows the co-op saves
static bool   sessionEnded;                // a co-op game ended: main.c goes back to the title

// teammates (a slot keeps its player for the whole game)
typedef struct {
    bool  used;
    u8    id;                              // net player id (1 = host)
    char  name[24];
    int   look[4];
    int   rebirths;
    float pX, pZ, pYaw, tX, tZ, tYaw;
    float pY, tY;                          // feet height (standing on a block)
    bool  poseSeen;
    int   anim, scene, aimX, aimY;
    u32   tap;
    int   packUsed, packCap;
    int   cart;                            // their Mine Cart byte (COOP_CART_*): the one shared 3D cart
    int   cartTripsSeen;
    bool  cartTripsInit;
    bool  eligible, ready, bossVote;
    int   emoteId, emoteAge;
    u8    color;                           // PCOL_*: host blue, joiners red / green / purple (the host decides)
    int   heardAt;                         // frame of their last message (the Co-op page's signal bars)
    long long money, worth;                // from their status: money, backpack worth
    u16   petMask;
    u8    petLv[COOP_PETS];
    s8    petOut[2];
    bool  statusSeen;
    CoopFish fish;                         // their fishing game (fishPos / zonePos / progress smoothed toward fishT)
    CoopFish fishT;                        // ...as last heard
    bool  fishSeen;
    int   fishAt;                          // frame it was heard
    u8    away;                            // AWAY_*: their game stands still
    bool  goYes;                           // host: said yes to RB_ASK
    u16   hitsGot;                         // host: hit messages from them so far
} Mate;
static Mate   mates[COOP_MATES];
static int    mateTrips;                   // every teammate auto-sell added up (the shared cart's trips)

// local
static CoopFish myFish, fishSent;          // your fishing game, and what the others last heard of it
static int    fishSentAt;
static float  myX, myZ, myYaw, myY;
static bool   myPoseKnown;                 // the 3D world said where you stand in this game (until then the numbers are the last game's)
static int    myAnim, myScene, myAimX = -1, myAimY = -1;
static bool   myReady;
static int    myReadyAge;
static bool   rebirthBypass, rebirthGoSent;
static int    rebirthGoAge;
static int    rebirthAsk;                  // host: frames left to hear "yes" from everyone (0 = not asking)
static int    rebirthHeld;                 // guest: you said yes, so your vote stands for this many frames
static bool   myBossVote;                  // the Boss Gong: everyone rings it to fight the boss again
static int    bossVoteAge, bossReqAge;
static void   tryBossRetry(void);
static void   tryRebirthGo(void);

// co-op extras
static bool   tandemTold;

typedef struct { int cx, cy, kind, age; int who; bool used; } Ping;   // who: -1 = you, else a mate slot
static Ping   pings[COOP_PING_MAX];

// the chat log (oldest first in a ring)
enum { CHAT_PLAYER, CHAT_SYSTEM };
typedef struct { u8 kind; u32 color; char name[24]; char text[CHAT_LEN]; } ChatLine;
static ChatLine chatLog[CHAT_LOG];
static int    chatHead, chatN;             // ring start, lines in it
static int    chatUnread;                  // messages from others since you last looked at the chat
static bool   chatOpen;                    // the chat window is up on the Co-op tab
static int    chatSeenAt = -100;           // frame the chat window was last drawn (= you're reading it)
static int    chatScroll;                  // lines scrolled up from the newest
static bool   chatWantType;                // open the keyboard at the start of the next frame
static bool   floorOld;                    // guest: back from a pause, the floor here may be out of date: no mining yet
static int    chatResync;                  // guest: frames until asking the host for the floor after a pause
static void chatAdd(int kind, u32 color, const char* name, const char* text, bool fromOther);
static bool chatReading(void) { return chatOpen && frame - chatSeenAt < 3; }   // the chat window is on the screen right now

static const char* const EMOTES[] = { "Over here!", "Nice!", "Thanks!", "Sell run!" };
// Player tag colors (lobby squares, strip, name tags, maps). Fixed per player and
// identical on every 3DS: the host is ALWAYS blue; joiners get red, green, purple
// in the order they joined (the host hands them out and sends M_COLORS).
enum { PCOL_BLUE, PCOL_RED, PCOL_GREEN, PCOL_PURPLE, NUM_PCOL };
static const u8 PCOL_RGB[NUM_PCOL][3] = { { 80, 140, 235 }, { 235, 95, 85 }, { 110, 215, 110 }, { 190, 130, 255 } };
static u8 myColor;                         // your own color (host: blue)
static u8 colTabId[COOP_MAX_PLAYERS], colTabCol[COOP_MAX_PLAYERS];   // guest: the host's last M_COLORS
static int colTabN;

// ---------------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------------
static bool inField(int cx, int cy) { return cx >= 0 && cx < COOP_COLS && cy >= 0 && cy < COOP_ROWS; }

static void toastf(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
#include <stdarg.h>
static void toastf(const char* fmt, ...) {
    char buf[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    mhcToast(buf);
}

static u32 fracOfDamage(long long dmg, long long maxHp) {
    if (dmg <= 0) return 0;
    if (maxHp <= 0) return COOP_FRAC_ONE;
    // ceil(dmg * ONE / maxHp), done in a way that can't overflow for huge damage
    if (dmg >= maxHp) return COOP_FRAC_ONE;
    unsigned long long f = ((unsigned long long)dmg * COOP_FRAC_ONE + (unsigned long long)maxHp - 1) / (unsigned long long)maxHp;
    if (f < 1) f = 1;
    return f > COOP_FRAC_ONE ? COOP_FRAC_ONE : (u32)f;
}

static Mate* findMate(u8 id) {
    if (!id) return NULL;
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && mates[i].id == id) return &mates[i];
    return NULL;
}
static int mateSlot(const Mate* m) { return m ? (int)(m - mates) : -1; }
static int mateCount(void) {
    int n = 0;
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used) n++;
    return n;
}
static Mate* addMate(u8 id) {
    Mate* m = findMate(id);
    if (m) return m;
    for (int i = 0; i < COOP_MATES; i++)
        if (!mates[i].used) {
            m = &mates[i];
            memset(m, 0, sizeof(*m));
            m->used = true;
            m->id = id;
            m->heardAt = frame;
            strcpy(m->name, "Miner");
            m->aimX = m->aimY = -1;
            m->scene = -1;
            m->emoteId = -1;
            m->look[0] = 2; m->look[1] = 3; m->look[2] = 4; m->look[3] = 1;
            int known = -1;
            for (int k = 0; k < colTabN; k++) if (colTabId[k] == id) known = colTabCol[k];
            if (id == NET_HOST_ID) m->color = PCOL_BLUE;
            else if (known >= 0) m->color = (u8)known;    // the host already told us
            else {                                   // first free joiner color (the host's pick wins, see M_COLORS)
                for (int c = PCOL_RED; c < NUM_PCOL; c++) {
                    bool taken = c == myColor;
                    for (int k = 0; k < COOP_MATES; k++)
                        if (k != i && mates[k].used && mates[k].color == c) taken = true;
                    if (!taken) { m->color = (u8)c; break; }
                }
            }
            return m;
        }
    return NULL;
}

// "Bob", "Bob and Ann", "Bob, Ann and Cy" for the mates that pass the test
static const char* joinNames(bool (*pass)(const Mate*)) {
    static char buf[96];
    const char* names[COOP_MATES];
    int n = 0;
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && (!pass || pass(&mates[i]))) names[n++] = mates[i].name;
    buf[0] = 0;
    for (int i = 0; i < n; i++) {
        size_t len = strlen(buf);
        const char* sep = i == 0 ? "" : (i == n - 1 ? " and " : ", ");
        snprintf(buf + len, sizeof(buf) - len, "%s%.20s", sep, names[i]);
    }
    return buf;
}

static void addPing(int cx, int cy, int kind, int who) {
    int slot = 0, oldest = -1;
    for (int i = 0; i < COOP_PING_MAX; i++) {
        if (!pings[i].used) { slot = i; oldest = -2; break; }
        if (pings[i].age > oldest) { oldest = pings[i].age; slot = i; }
    }
    pings[slot] = (Ping){ cx, cy, kind, 0, who, true };
}

static void sendHello(void) {
    MsgHello h;
    memset(&h, 0, sizeof(h));
    h.ver = NET_PROTO_VERSION;
    h.hpMult = (u8)hpMult;
    h.rebirths = (u8)(mhcRebirths() > 255 ? 255 : mhcRebirths());
    h.cave = (u8)mhcCave();
    h.floor = (u16)mhcFloor();
    int look[4];
    mhcGetLook(look);
    for (int i = 0; i < 4; i++) h.look[i] = (s8)look[i];
    snprintf(h.name, sizeof(h.name), "%.23s", netLocalName());
    unsigned long long who = coopSaveMyId();
    h.whoHi = (u32)(who >> 32); h.whoLo = (u32)who;
    netSend(M_HELLO, &h, sizeof(h), true);
}

// host: everyone's color, so every 3DS shows the same ones
static void sendColors(void) {
    if (!host) return;
    MsgColors c;
    memset(&c, 0, sizeof(c));
    c.id[c.n] = NET_HOST_ID; c.col[c.n++] = PCOL_BLUE;
    for (int i = 0; i < COOP_MATES && c.n < COOP_MAX_PLAYERS; i++)
        if (mates[i].used) { c.id[c.n] = mates[i].id; c.col[c.n++] = mates[i].color; }
    netSend(M_COLORS, &c, sizeof(c), true);
}

// Your fishing game, for the others to see (see MsgFish for when it goes out)
static void sendFish(void) {
    bool changed = myFish.active != fishSent.active || myFish.state != fishSent.state
                || myFish.landed != fishSent.landed || myFish.lost != fishSent.lost;
    if (!myFish.active && !changed) return;
    if (!changed && frame - fishSentAt < FISH_EVERY) return;
    MsgFish f;
    memset(&f, 0, sizeof f);
    f.flags = (myFish.active ? FF_ACTIVE : 0) | (myFish.drip ? FF_DRIP : 0) | (myFish.rare ? FF_RARE : 0)
            | (myFish.goldRod ? FF_GOLD : 0) | (myFish.dripRod ? FF_RAINBOW : 0);
    f.state = myFish.state; f.timer = myFish.timer; f.species = myFish.species;
    f.r = myFish.r; f.g = myFish.g; f.b = myFish.b;
    f.landed = myFish.landed; f.lost = myFish.lost;
    f.castDist = myFish.castDist; f.castSide = myFish.castSide;
    f.fishPos = myFish.fishPos; f.fishVel = myFish.fishVel; f.zonePos = myFish.zonePos; f.zoneW = myFish.zoneW; f.progress = myFish.progress;
    netSend(M_FISH, &f, sizeof f, changed);       // state changes must arrive; the steady stream may drop one
    fishSent = myFish;
    fishSentAt = frame;
}

static void sendStatus(void) {
    MsgStatus s;
    memset(&s, 0, sizeof(s));
    int used, cap;
    mhcPack(&used, &cap);
    s.tapFrac = mhcTapFrac();
    s.used = (u16)(used > 65535 ? 65535 : used);
    s.cap  = (u16)(cap > 65535 ? 65535 : cap);
    s.eligible = mhcRebirthEligible(NULL, 0);
    s.ready = myReady;
    s.rebirths = (u8)(mhcRebirths() > 255 ? 255 : mhcRebirths());
    s.cart = mhcCartState();
    s.cartSpot = mhcCartSpot();
    s.bossVote = myBossVote;
    int look[4];
    mhcGetLook(look);
    for (int i = 0; i < 4; i++) s.look[i] = (s8)look[i];
    int np = mhcPetCount();
    for (int i = 0; i < np && i < COOP_PETS; i++) {
        if (mhcPetOwned(i)) s.petMask |= (u16)(1 << i);
        s.petLv[i] = (u8)mhcPetLevel(i);
    }
    s.petOut[0] = (s8)mhcPetOut(0); s.petOut[1] = (s8)mhcPetOut(1);
    s.money = mhcMoney();
    s.worth = mhcBagWorth();
    netSend(M_STATUS, &s, sizeof(s), false);
}

static void sendFloor(void) {
    static CoopFloor f;                       // ~1 KB, keep it off the stack
    memset(&f, 0, sizeof(f));
    mhcFillFloor(&f);
    f.floorId = floorId;
    f.hpMult = (u8)hpMult;
    for (int y = 0; y < COOP_ROWS; y++)
        for (int x = 0; x < COOP_COLS; x++) {
            f.frac[y][x] = coopFracPack(frac[y][x]);
            u32 v = coopFracUnpack(f.frac[y][x]);          // you play on with the rounded health the others get,
            if (v != frac[y][x]) { frac[y][x] = v; mhcSetCellHp(x, y, v); }   // or a block could break on one 3DS only
        }
    f.bossFrac = bossFrac;
    mhcBossClockGet(&f.bossClockOn, &f.bossClockLeft, &f.bossBackFloor);
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used) { f.hitFrom[i] = mates[i].id; f.hitN[i] = mates[i].hitsGot; }
    netSend(M_FLOOR, &f, sizeof(f), true);
}

// Host: read the current local floor into the shared fractions
static void hostCaptureFloor(void) {
    for (int y = 0; y < COOP_ROWS; y++)
        for (int x = 0; x < COOP_COLS; x++) frac[y][x] = mhcCellType(x, y) > 0 ? mhcCellFrac(x, y) : 0;
    bossFrac = mhcBossActive() ? mhcBossFrac() : 0;
    memset(myHitAt, 0, sizeof(myHitAt));
    memset(mateHitAt, 0, sizeof(mateHitAt));
    memset(tandemFx, 0, sizeof(tandemFx));
    outHits.n = 0;
}

// A teammate's game stands still (chat keyboard, HOME Menu)
static bool mateAway(u8 id) { const Mate* m = findMate(id); return m && m->away; }
static bool hostAway(void)  { return !host && mateAway(NET_HOST_ID); }

static void sendHits(MsgHits* h) {
    if (h->n == 0) return;
    h->floorId = floorId;
    hitLog[hitsSent++ % HIT_LOG] = *h;
    netSend(M_HITS, h, (u16)(4 + h->n * sizeof(HitEntry)), true);
    h->n = 0;
}
static void holdHit(const HitEntry* e) {
    bool boss = e->cx == HIT_BOSS;
    u32* f = boss ? &heldBossFrac : &heldFrac[e->cy][e->cx];
    u8* fl = boss ? &heldBossFlags : &heldFlags[e->cy][e->cx];
    if (!(*fl & HELD_ANY)) *f = 0;
    *f = *f + e->frac > COOP_FRAC_ONE ? COOP_FRAC_ONE : *f + e->frac;
    *fl = (u8)(*fl | HELD_ANY | (e->flags & HF_BREAK));
    heldAny = true;
}
static void dropHeld(void) {
    memset(heldFlags, 0, sizeof heldFlags);
    heldBossFlags = 0;
    heldAny = false;
}
static void sendHeld(void) {                      // the host is back: everything you did meanwhile, one hit per block
    static MsgHits h;
    h.n = 0; h.pad = 0;
    for (int y = 0; y < COOP_ROWS; y++)
        for (int x = 0; x < COOP_COLS; x++) {
            if (!heldFlags[y][x]) continue;
            h.e[h.n++] = (HitEntry){ (u8)x, (u8)y, (u8)((heldFlags[y][x] & HF_BREAK) | HF_QUIET), 0, heldFrac[y][x] };
            if (h.n >= HIT_BATCH) sendHits(&h);
        }
    if (heldBossFlags) h.e[h.n++] = (HitEntry){ HIT_BOSS, HIT_BOSS, HF_QUIET, 0, heldBossFrac };
    sendHits(&h);
    dropHeld();
}
static void flushHits(void) {
    if (hostAway()) {
        for (int i = 0; i < outHits.n; i++) holdHit(&outHits.e[i]);
        outHits.n = 0;
        return;
    }
    if (heldAny) sendHeld();
    sendHits(&outHits);
}
static void queueHit(int cx, int cy, int flags, u32 f) {
    if (outHits.n >= HIT_BATCH) flushHits();      // a big frame: send what we have now
    HitEntry* e = &outHits.e[outHits.n++];
    e->cx = (u8)cx; e->cy = (u8)cy; e->flags = (u8)flags; e->pad = 0; e->frac = f;
}

// ---------------------------------------------------------------------------
//  Session start / end
// ---------------------------------------------------------------------------
// Players in this game: you + every teammate who has said hello. Co-op
// difficulty (hpMult) is COOP_SCALE_FOR(this).
static int playersInGame(void) { return 1 + mateCount(); }
static int linkedNotIntroduced(void) {            // host: guests linked but not said hello yet
    int n = netPeerCount() - mateCount();
    return n > 0 ? n : 0;
}

static void hostBeacon(void) {                    // host: what the Join list shows
    if (!host) return;
    NetHostInfo info;
    memset(&info, 0, sizeof(info));
    info.cave = (u8)mhcCave(); info.floor = (u16)mhcFloor();
    info.rebirths = (u8)(mhcRebirths() > 255 ? 255 : mhcRebirths());
    info.hpMult = (u8)COOP_SCALE_FOR(playersInGame());
    info.players = (u8)(1 + netPeerCount());
    info.open = (phase == CP_HOSTING || phase == CP_READY) ? 1 : 0;
    netUpdateHostInfo(&info);
}

static void showMessage(const char* title, const char* text) {
    snprintf(msgTitle, sizeof(msgTitle), "%s", title);
    snprintf(msgText, sizeof(msgText), "%s", text);
    phase = CP_MESSAGE;
    sel = 0;
    lobbyOpen = true;
}

// ---------------------------------------------------------------------------
//  Trading ores (Co-op tab): two players each put ores from their backpack on
//  the table; any change takes back both "Accept"s; when both have accepted
//  the same two offers, each 3DS swaps the ores in its own backpack.
//  An accept is sent with the revision of both offers it saw.
//  One side finishes the trade: the player with the lower net id (tradeLead).
//  It swaps as soon as both accepts match and says TR_DONE; the other 3DS
//  swaps when that arrives. So the other side's accept is a promise: to take
//  it back it has to ask (TR_UNDO) and wait for the answer (TR_FREE), or the
//  trade could go through on one 3DS only.
// ---------------------------------------------------------------------------
#define TRADE_ORES 64                      // ore ids (main.c NUM_TYPES is 41)
#define TRADE_LIST 16                      // most kinds of ore in one offer
enum { TR_OPEN, TR_OFFER, TR_READY, TR_CANCEL, TR_BUSY, TR_DONE, TR_UNDO, TR_FREE };
typedef struct { u8 kind, target, rev, seen, n, pad; u16 pets; u8 ore[TRADE_LIST]; u16 cnt[TRADE_LIST]; u32 petXp[COOP_PETS]; } MsgTrade;

static bool trOn;                          // trading with trWith
static bool trWindow;                      // the trade window is open on the Co-op tab
static bool trNew;                         // they opened it and you haven't looked yet
static u8   trWith;
static u16  trMine[TRADE_ORES], trTheirs[TRADE_ORES];
static u16  trMinePets, trTheirsPets;      // pets on the table (bit = pet id)
static u32  trTheirsPetXp[COOP_PETS];      // their pets' XP (the level comes with the pet)
static u8   trMyRev, trTheirRev;
static bool trMyReady, trTheirReady;
static u8   trTheirReadyRev, trTheirReadySeen;
static int  trScroll;
static int  trUndo;                        // asked to take your accept back: 1 = to change the offer, 2 = to cancel the trade

static void tradeReset(void) {
    trOn = trWindow = trNew = false; trWith = 0;
    memset(trMine, 0, sizeof trMine); memset(trTheirs, 0, sizeof trTheirs);
    trMinePets = trTheirsPets = 0; memset(trTheirsPetXp, 0, sizeof trTheirsPetXp);
    trMyRev++;                             // (never the number of an older trade: a late accept can't fit this one)
    trTheirRev = 0; trMyReady = trTheirReady = false; trScroll = 0; trUndo = 0;
}
static void tradeSend(u8 kind) {
    MsgTrade t;
    memset(&t, 0, sizeof t);
    t.kind = kind; t.target = trWith; t.rev = trMyRev; t.seen = trTheirRev;
    if (kind == TR_OFFER)
        for (int o = 0; o < TRADE_ORES && t.n < TRADE_LIST; o++)
            if (trMine[o]) { t.ore[t.n] = (u8)o; t.cnt[t.n] = trMine[o]; t.n++; }
    if (kind == TR_OFFER) {
        t.pets = trMinePets;
        for (int i = 0; i < COOP_PETS; i++) if (trMinePets & (1 << i)) t.petXp[i] = (u32)mhcPetXp(i);
    }
    netSend(M_TRADE, &t, sizeof t, true);
}
static int offerCount(const u16* o) { int n = 0; for (int i = 0; i < TRADE_ORES; i++) n += o[i]; return n; }
static int offerKinds(const u16* o) { int n = 0; for (int i = 0; i < TRADE_ORES; i++) n += o[i] > 0; return n; }
static int petBits(u16 m) { int n = 0; for (; m; m &= (u16)(m - 1)) n++; return n; }
static bool tableEmpty(void) { return !offerCount(trMine) && !offerCount(trTheirs) && !trMinePets && !trTheirsPets; }
static const char* trName(void) { Mate* m = findMate(trWith); return m ? m->name : "your teammate"; }
// Room your accepted trade still needs: while your accept stands, the ore coming in is held free
// in your backpack, so mining can't fill it before the trade lands (and overfill it)
int coopTradeReserve(void) {
    if (!trOn || !trMyReady) return 0;
    int n = offerCount(trTheirs) - offerCount(trMine);
    return n > 0 ? n : 0;
}

// Ore you put on the trade table is locked while the trade is open: selling, the Mine Cart and
// crafting can't use it, so the trade can always pay what your teammate was promised (no dupes)
int coopTradeLocked(int ore) {
    if (!trOn || ore <= 0 || ore >= TRADE_ORES) return 0;
    return trMine[ore];
}

bool coopTradePetLocked(int pet) { return trOn && pet >= 0 && pet < COOP_PETS && ((trMinePets | trTheirsPets) & (1 << pet)); }

static bool rebirthSoon(void) { return myReady || rebirthGoSent; }   // everything in your backpack goes: no trades now
static bool tradeLead(void) { return netLocalId() < trWith; }
// Your accept is a promise (see above): true = you can't just change or cancel. Asks to take it back.
static bool tradePromised(int undo) {
    if (!trMyReady || tradeLead()) return false;
    if (!trUndo) tradeSend(TR_UNDO);
    if (undo > trUndo) trUndo = undo;
    return true;
}

static void tradeOpen(const Mate* m) {            // you tapped Trade on their card
    if (rebirthSoon()) { mhcToast("Not while you're about to rebirth"); mhcSfx(3); return; }
    if (trOn && trWith == m->id) { trWindow = true; trNew = false; return; }
    if (trOn) { mhcToast("Finish or cancel your other trade first"); mhcSfx(3); return; }
    tradeReset();
    trOn = trWindow = true; trWith = m->id;
    tradeSend(TR_OPEN);
    mhcSfx(1);
}
static void tradeCancel(void) {
    if (!trOn || tradePromised(2)) return;
    tradeSend(TR_CANCEL);
    tradeReset();
    mhcToast("Trade cancelled");
    mhcSfx(3);
}
static void tradeChanged(void) {                   // your offer changed: both accepts are off
    trMyRev++;
    trMyReady = false;
    tradeSend(TR_OFFER);
}
// Add d of ore o to your offer (clamped to what you carry); true if it changed
static bool tradeWait(void) {                       // can your offer change now?
    if (tradePromised(1)) return true;
    if (mateAway(trWith) || hostAway()) { toastf("%s is away for a moment", mateAway(trWith) ? trName() : "The host"); return true; }
    return false;
}
static bool tradeAdjust(int o, int d) {
    if (o <= 0 || o >= TRADE_ORES || tradeWait()) return false;
    int have = mhcInvCount(o), v = trMine[o] + d;
    if (v > have) v = have;
    if (v < 0) v = 0;
    if (v == trMine[o]) return false;
    if (v > 0 && !trMine[o] && offerKinds(trMine) >= TRADE_LIST) { mhcToast("That's as many kinds of ore as one trade can hold"); return false; }
    trMine[o] = (u16)v;
    tradeChanged();
    return true;
}
// Put one of your pets on the table / take it back; true if it changed
static bool tradeTogglePet(int id, bool on) {
    if (id < 0 || id >= COOP_PETS || id >= mhcPetCount()) return false;
    if ((on && !mhcPetOwned(id)) || tradeWait()) return false;
    Mate* m = findMate(trWith);
    if (on && m && m->statusSeen && (m->petMask & (1 << id))) {
        toastf("%s already has a %s", m->name, mhcPetName(id));
        mhcSfx(3);
        return false;
    }
    u16 bit = (u16)(1 << id), was = trMinePets;
    trMinePets = on ? (u16)(trMinePets | bit) : (u16)(trMinePets & ~bit);
    if (trMinePets == was) return false;
    tradeChanged();
    return true;
}
static void tradeSwap(void) {
    for (int o = 0; o < TRADE_ORES; o++) {
        if (trMine[o]) { int have = mhcInvCount(o); mhcInvAdd(o, -(trMine[o] < have ? trMine[o] : have)); }
        if (trTheirs[o]) mhcInvAdd(o, trTheirs[o]);
    }
    for (int i = 0; i < COOP_PETS; i++) {           // pets change hands with their level
        if ((trMinePets & (1 << i)) && mhcPetOwned(i)) mhcPetGive(i);
        if ((trTheirsPets & (1 << i)) && !mhcPetOwned(i)) mhcPetTake(i, (int)trTheirsPetXp[i]);
    }
    toastf("Traded with %s!", trName());
    mhcTradeDone();
    mhcSfx(2);
    mhcSaveSoon();
    if (!host) coopSaveFlush(false);               // both sides are saved at once: neither gets lost or doubled if a 3DS drops out
    tradeReset();
}
static void tradeTryFinish(void) {
    if (!trOn || !trMyReady || !trTheirReady || !tradeLead()) return;
    if (trTheirReadyRev != trTheirRev || trTheirReadySeen != trMyRev) return;   // they accepted other offers
    tradeSend(TR_DONE);
    tradeSwap();
}
static void tradeAccept(void) {
    if (!trOn || trMyReady) return;
    if (rebirthSoon()) { mhcToast("Not while you're about to rebirth"); mhcSfx(3); return; }
    if (tableEmpty()) { mhcToast("Put some ore or a pet on the table first"); mhcSfx(3); return; }
    for (int i = 0; i < COOP_PETS; i++)
        if ((trTheirsPets & (1 << i)) && mhcPetOwned(i)) { toastf("You already have a %s", mhcPetName(i)); mhcSfx(3); return; }
    bool fixed = false;                            // carry fewer now (sold?): offer what you have
    for (int o = 0; o < TRADE_ORES; o++) {
        int have = o > 0 ? mhcInvCount(o) : 0;
        if (trMine[o] > have) { trMine[o] = (u16)have; fixed = true; }
    }
    for (int i = 0; i < COOP_PETS; i++)
        if ((trMinePets & (1 << i)) && !mhcPetOwned(i)) { trMinePets &= (u16)~(1 << i); fixed = true; }
    if (fixed) { tradeChanged(); mhcToast("You carry less ore now: your offer changed"); mhcSfx(3); return; }
    int used, cap;
    mhcPack(&used, &cap);
    if (used - offerCount(trMine) + offerCount(trTheirs) > cap) { mhcToast("Not enough room in your backpack"); mhcSfx(3); return; }
    trMyReady = true;
    tradeSend(TR_READY);
    mhcSfx(1);
    tradeTryFinish();
}
static void onTrade(Mate* m, const MsgTrade* t) {
    if (phase != CP_PLAYING || t->target != netLocalId()) return;
    switch (t->kind) {
    case TR_OPEN:
        if ((trOn && trWith != m->id) || (!trOn && rebirthSoon())) {   // busy with someone else, or about to lose it all
            u8 keep = trWith; trWith = m->id; tradeSend(TR_BUSY); trWith = keep;
            return;
        }
        if (!trOn) { tradeReset(); trOn = true; trWith = m->id; trNew = true; }
        memset(trTheirs, 0, sizeof trTheirs); trTheirsPets = 0;   // their side starts empty, whatever was there before
        trMyReady = trTheirReady = false; trUndo = 0;
        trTheirRev = t->rev;
        tradeSend(TR_OFFER);                       // yours, with its number
        toastf("%s wants to trade! Open the Co-op tab", m->name);
        mhcSfx(4);
        break;
    case TR_OFFER:
        if (!trOn || trWith != m->id) return;
        memset(trTheirs, 0, sizeof trTheirs);
        for (int i = 0; i < t->n && i < TRADE_LIST; i++) if (t->ore[i] < TRADE_ORES) trTheirs[t->ore[i]] = t->cnt[i];
        trTheirsPets = t->pets;
        memcpy(trTheirsPetXp, t->petXp, sizeof trTheirsPetXp);
        if (t->rev == trTheirRev) break;           // nothing new: accepts stay
        trTheirRev = t->rev;
        trMyReady = trTheirReady = false;          // you accepted their old offer
        if (trUndo == 2) { trUndo = 0; tradeCancel(); }   // you asked to cancel, and nothing holds you now
        trUndo = 0;
        break;
    case TR_READY:
        if (!trOn || trWith != m->id) return;
        trTheirReady = true; trTheirReadyRev = t->rev; trTheirReadySeen = t->seen;
        tradeTryFinish();
        break;
    case TR_DONE:                                  // they finished it: your half of the swap
        if (!trOn || trWith != m->id || t->rev != trTheirRev || t->seen != trMyRev) return;
        tradeSwap();
        break;
    case TR_UNDO:
        if (!trOn || trWith != m->id) return;      // (closed or finished here: that message is on its way to them)
        if (t->rev != trTheirRev || t->seen != trMyRev) return;   // your newer offer is on its way and frees them anyway
        trTheirReady = false;
        tradeSend(TR_FREE);
        break;
    case TR_FREE: {
        if (!trOn || trWith != m->id || !trUndo) return;
        if (t->rev != trTheirRev || t->seen != trMyRev) return;   // the answer to an older ask: this accept still stands
        bool close = trUndo == 2;
        trUndo = 0;
        trMyReady = false;
        if (close) tradeCancel();
        break;
    }
    case TR_CANCEL:
        if (!trOn || trWith != m->id) return;
        tradeReset();
        toastf("%s closed the trade", m->name);
        mhcSfx(3);
        break;
    case TR_BUSY:
        if (!trOn || trWith != m->id) return;
        tradeReset();
        toastf("%s can't trade right now", m->name);
        mhcSfx(3);
        break;
    }
}

#ifdef __3DS__
static void onApt(APT_HookType h, void* param);
#endif
static void resetShared(void) {
    memset(mates, 0, sizeof(mates));
    memset(&myFish, 0, sizeof myFish); memset(&fishSent, 0, sizeof fishSent);
    mateTrips = 0;
    myReady = false;
    rebirthGoSent = false;
    rebirthAsk = rebirthHeld = 0;
    hitsSent = 0;
    dropHeld();
    tandemTold = false;
    tradeReset();
    coopSaveReset();
    memset(pings, 0, sizeof(pings));
    floorValid = false;
    outHits.n = 0;
    myBossVote = false;
    myColor = 0; colTabN = 0;                  // host: blue; a guest learns its color from the host (M_COLORS)
}

static void beginPlaying(void) {
    phase = CP_PLAYING;
#ifdef __3DS__
    static aptHookCookie cookie;
    static bool hooked;
    if (!hooked) { hooked = true; aptHook(&cookie, onApt, NULL); }   // the HOME Menu
    aptSetSleepAllowed(false);                // closing the lid would cut the wireless
#endif
    chatHead = chatN = chatUnread = chatScroll = 0;
    chatOpen = chatWantType = false;
    chatResync = 0;
    floorOld = false;
    myPoseKnown = false;                      // nobody sees you before you're really there
    myX = myY = myYaw = 0; myZ = 22.0f; myAnim = myScene = 0; myAimX = myAimY = -1;      // (the plaza)
    chatAdd(CHAT_SYSTEM, 0, "", "Co-op started. Tap \"Type a message\" to chat.", false);
    lobbyOpen = false;
    tradeReset();
    if (host) {
        // turn the floor we're on into a co-op floor: same damage taken so far,
        // x hpMult health (scales with the number of players)
        hpMult = COOP_SCALE_FOR(playersInGame());
        mhcScaleFloorHp(hpMult, 1);
        floorScaled = true;
        floorId++;
        hostCaptureFloor();
        floorValid = true;
        sendFloor();
    } else {
        floorValid = false;                   // wait for the host's floor
        netSend(M_REQFLOOR, NULL, 0, true);
    }
    toastf("CO-OP! %d players: ores and bosses have x%d health", playersInGame(), hpMult);
    mhcSfx(4);
    mhcSaveSoon();
}

static void endSession(const char* why) {
    bool wasPlaying = phase == CP_PLAYING;
    if (wasPlaying) sessionEnded = true;
#ifdef __3DS__
    if (wasPlaying) aptSetSleepAllowed(true);
#endif
    bool wasHost = host;
    if (netState() == NET_CONNECTED) {
        netSend(M_BYE, NULL, 0, false);
        netPump();                            // try to get the goodbye out
    }
    netStop();
    phase = CP_OFF;                           // coopActive() is false from here on
    if (wasPlaying && wasHost) {
        if (floorScaled) mhcScaleFloorHp(1, hpMult);
        coopSaveStoreAll();                   // the guests' last texts
    }
    floorScaled = false;
    resetShared();
    if (why) showMessage("Co-op ended", why);
    else if (wasPlaying) lobbyOpen = false;
    else { phase = CP_MENU; sel = 0; }        // left the lobby: back to Host / Join
}

// You leave on purpose. Everyone's miner is saved on the host's 3DS, so the newest goes there before the
// link is cut (not called from inside a message: it waits for the other side)
static void leaveSession(const char* why) {
    if (phase == CP_PLAYING && netState() == NET_CONNECTED) {
        if (host) coopSaveCollect();
        else if (!hostAway()) coopSaveFlush(true);
        else coopSaveFlush(false);
    }
    if (phase != CP_OFF && phase != CP_MENU && phase != CP_MESSAGE) endSession(why);   // (the link can drop while we wait)
}

// Host: the number of players changed mid-game. Health follows it (x players),
// and everyone gets the floor again with the new scale. Fractions stay the same,
// so the damage done so far is kept.
static void hostRescale(void) {
    if (!host || phase != CP_PLAYING) return;
    int want = COOP_SCALE_FOR(playersInGame());
    if (want == hpMult) return;
    if (floorScaled) mhcScaleFloorHp(want, hpMult);
    hpMult = want;
    sendFloor();
    toastf("%d players now: x%d health", playersInGame(), hpMult);
}

// A teammate's link is gone (they left, timed out or the host dropped them)
static void mateLeft(u8 id, bool told) {
    Mate* m = findMate(id);
    if (!m) return;
    char name[24];
    snprintf(name, sizeof(name), "%s", m->name);
    for (int i = 0; i < COOP_PING_MAX; i++) if (pings[i].used && pings[i].who == mateSlot(m)) pings[i].used = false;
    if (trOn && trWith == id) { tradeReset(); if (phase == CP_PLAYING) toastf("Trade closed: %s left", name); }
    m->used = false;
    if (host && phase != CP_PLAYING) coopSaveGuestGone(id);
    if (host && !told) {                      // tell the others
        MsgLeft l = { id };
        netSend(M_LEFT, &l, sizeof(l), true);
    }
    if (phase == CP_PLAYING) {
        if (host && mateCount() == 0) { endSession("Everyone else left. The co-op game is saved here, with everyone's progress."); return; }
        toastf("%s left co-op", name);
        char line[CHAT_LEN];
        snprintf(line, sizeof(line), "%s left co-op", name);
        chatAdd(CHAT_SYSTEM, 0, "", line, false);
        mhcSfx(3);
        hostRescale();
        tryRebirthGo();                       // the ones still here may all be ready now
        tryBossRetry();
    } else if (phase == CP_READY && host && mateCount() == 0) {
        phase = CP_HOSTING;                   // back to waiting
        sel = 0;
    }
    if (host) hostBeacon();
}

// net.c (host only): a guest's link came up or went away
static void onPeer(u8 id, bool joined) {
    if (joined) {
        if (phase != CP_HOSTING && phase != CP_READY) { netKick(id); return; }   // the game has started (or we're leaving)
        sendHello();                          // they learn who we are (and the others re-introduce themselves)
        hostBeacon();
        mhcSfx(0);
    } else mateLeft(id, false);
}

// ---------------------------------------------------------------------------
//  Receiving
// ---------------------------------------------------------------------------
#define ROOM_SCENE 2       // the Rebirth Room (coopSetLocalScene)
static bool mateOutOfRoom(const Mate* m) { return m->scene != ROOM_SCENE; }
static bool mateNotReady(const Mate* m)  { return !m->ready; }
static bool mateReady(const Mate* m)     { return m->ready; }
static bool mateNoGong(const Mate* m)    { return !m->bossVote; }
static bool mateGong(const Mate* m)      { return m->bossVote; }
static bool mateNotEligible(const Mate* m) { return !m->eligible; }
static bool mateIsHost(const Mate* m)    { return m->id == NET_HOST_ID; }
static bool mateRiding(const Mate* m)    { return (m->anim & COOP_ANIM_RIDING) && m->scene == myScene && m->poseSeen; }

static bool allMates(bool (*pass)(const Mate*)) {
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && !pass(&mates[i])) return false;
    return true;
}
static bool anyMate(bool (*pass)(const Mate*)) {
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && pass(&mates[i])) return true;
    return false;
}

// Everyone ready, everyone eligible, everyone in the Rebirth Room: you all rebirth together.
// What we know of the others can be half a second old, so the host asks first (RB_ASK). A guest who says
// yes can't take the vote back for a moment; when everyone did, the host says RB_GO. One "no" stops it.
static bool rebirthReadyHere(void) { return myReady && myScene == ROOM_SCENE && mhcRebirthEligible(NULL, 0); }
static bool mateNoYes(const Mate* m) { return !m->goYes; }
static void sendRebirth(int what) { MsgRebirth r = { (u8)what }; netSend(M_REBIRTH_GO, &r, sizeof r, true); }
static void rebirthNow(void) {
    if (trOn) { trMyReady = false; tradeCancel(); }     // (your ore is about to go: no trade may pay out after this)
    rebirthGoSent = true;
    rebirthGoAge = 0;
    rebirthAsk = rebirthHeld = 0;
    myReady = false;
    rebirthBypass = true;
    mhcStartRebirth();
    rebirthBypass = false;
}
static void tryRebirthGo(void) {
    if (!host || phase != CP_PLAYING || !myReady || rebirthGoSent || mateCount() == 0) return;
    if (!rebirthAsk) {
        if (!allMates(mateReady) || anyMate(mateNotEligible)) return;
        if (myScene != ROOM_SCENE || anyMate(mateOutOfRoom)) return;   // everyone must be in the Rebirth Room
        if (!mhcRebirthEligible(NULL, 0)) { myReady = false; return; }
        for (int i = 0; i < COOP_MATES; i++) mates[i].goYes = false;
        rebirthAsk = 120;
        sendRebirth(RB_ASK);
        return;
    }
    if (anyMate(mateNoYes)) return;                      // still waiting for an answer
    if (!rebirthReadyHere()) { rebirthAsk = 0; return; }
    sendRebirth(RB_GO);
    rebirthNow();
}

static void applyRemoteHit(const HitEntry* e) {
    if (e->cx == HIT_BOSS) {
        if (!mhcBossActive() || bossFrac == 0) return;
        if (e->flags & HF_BREAK) { bossFrac = 0; }
        else {
            bossFrac = bossFrac > e->frac ? bossFrac - e->frac : 0;
            if (!(e->flags & HF_QUIET)) { mateBossHitAt = frame; if (host) mhcBossClockStart(); }   // their swing starts the clock too
        }
        if (bossFrac == 0) {
            applyingRemote = true;
            mhcSetBossHp(0);
            mhcDefeatBoss();
            applyingRemote = false;
        } else {
            mhcSetBossHp(bossFrac);
            if (!(e->flags & HF_QUIET)) mhcRemoteHitFx(-1, -1);
        }
        return;
    }
    int cx = e->cx, cy = e->cy;
    if (!inField(cx, cy) || mhcCellType(cx, cy) <= 0) return;   // already gone here
    if (e->flags & HF_BREAK) frac[cy][cx] = 0;
    else {
        frac[cy][cx] = frac[cy][cx] > e->frac ? frac[cy][cx] - e->frac : 0;
        if (!(e->flags & HF_QUIET)) mateHitAt[cy][cx] = frame;
        if (e->flags & HF_TANDEM) tandemFx[cy][cx] = TANDEM_FLASH;
    }
    if (frac[cy][cx] == 0) {
        applyingRemote = true;
        mhcRemoteBreak(cx, cy);
        applyingRemote = false;
    } else {
        mhcSetCellHp(cx, cy, frac[cy][cx]);
        if (!(e->flags & HF_QUIET)) mhcRemoteHitFx(cx, cy);
    }
}

// The floor you're on came again: put your own hits back in that the host hadn't heard of when it packed it.
// (Without this the block you just broke is back, and pays its ore a second time.)
static void replayHit(const HitEntry* e) {
    if (e->cx == HIT_BOSS) {
        if (!mhcBossActive()) return;
        bossFrac = bossFrac > e->frac ? bossFrac - e->frac : 1;            // (never the last hit: you already had its purse)
        if (!bossFrac) bossFrac = 1;
        mhcSetBossHp(bossFrac);
        return;
    }
    int cx = e->cx, cy = e->cy;
    if (!inField(cx, cy) || mhcCellType(cx, cy) <= 0) return;
    frac[cy][cx] = (e->flags & HF_BREAK) || frac[cy][cx] <= e->frac ? 0 : frac[cy][cx] - e->frac;
    if (frac[cy][cx]) { mhcSetCellHp(cx, cy, frac[cy][cx]); return; }
    applyingRemote = true;
    mhcRemoteBreak(cx, cy);                                                // (no ore: you had it when you broke it)
    applyingRemote = false;
}
static void replayHits(const CoopFloor* f) {
    int known = -1;
    for (int i = 0; i < COOP_MATES; i++) if (f->hitFrom[i] && f->hitFrom[i] == netLocalId()) known = f->hitN[i];
    if (known >= 0) {
        int late = (u16)(hitsSent - known);
        if (late > HIT_LOG) late = HIT_LOG;
        for (int k = late; k > 0; k--) {
            const MsgHits* h = &hitLog[(u16)(hitsSent - k) % HIT_LOG];
            if (h->floorId == floorId) for (int i = 0; i < h->n; i++) replayHit(&h->e[i]);
        }
    }
    for (int y = 0; heldAny && y < COOP_ROWS; y++)                         // ...and what waits here for the host
        for (int x = 0; x < COOP_COLS; x++)
            if (heldFlags[y][x]) replayHit(&(HitEntry){ (u8)x, (u8)y, (u8)(heldFlags[y][x] & HF_BREAK), 0, heldFrac[y][x] });
    if (heldBossFlags) replayHit(&(HitEntry){ HIT_BOSS, HIT_BOSS, 0, 0, heldBossFrac });
    for (int i = 0; i < outHits.n; i++) replayHit(&outHits.e[i]);
}

static void onMessage(u8 from, u8 type, const void* data, u16 len) {
    bool fromHost = from == NET_HOST_ID;
    Mate* m = findMate(from);
    if (m) m->heardAt = frame;
    if (type & NET_PRIVATE) { coopSaveMessage(from, type, data, len); return; }
    switch (type) {
    case M_HELLO: {
        if (len < sizeof(MsgHello)) return;
        const MsgHello* h = data;
        if (h->ver != NET_PROTO_VERSION) {
            if (fromHost || !host) { endSession("A player has a different version of the game."); return; }
            netKick(from);                                       // host: just drop that one guest
            return;
        }
        bool isNew = m == NULL;
        if (isNew) {
            if (phase == CP_PLAYING || phase == CP_STARTING) {   // late: the host locked the game
                if (host) netKick(from);
                return;
            }
            m = addMate(from);
            if (!m) { if (host) netKick(from); return; }         // full
        }
        memcpy(m->name, h->name, sizeof(m->name));
        m->name[sizeof(m->name) - 1] = 0;
        if (!m->name[0]) strcpy(m->name, "Miner");
        for (int i = 0; i < 4; i++) m->look[i] = h->look[i];
        m->rebirths = h->rebirths;
        if (fromHost && !host) hpMult = h->hpMult ? h->hpMult : COOP_HP_MULT_DEF;
        if (isNew) {
            sendHello();                                         // so they know us too (they may have joined after us)
            if (host) coopSaveGuestJoined(from, ((unsigned long long)h->whoHi << 32) | h->whoLo);   // their miner is in our save
            if (phase == CP_READY || phase == CP_HOSTING || phase == CP_HANDSHAKE) mhcSfx(2);
        }
        if (host) sendColors();
        if (host && phase == CP_HOSTING) { phase = CP_READY; sel = 0; }
        if (!host && phase == CP_HANDSHAKE && findMate(NET_HOST_ID)) { phase = CP_READY; sel = 0; }
        if (host) hostBeacon();
        break;
    }
    case M_START: {
        if (host || !fromHost || len < sizeof(MsgStart)) return;
        const MsgStart* s = data;
        hpMult = s->hpMult ? s->hpMult : COOP_HP_MULT_DEF;
        if (phase == CP_READY) { phase = CP_STARTING; startTaken = false; }   // main.c loads the co-op save, then coopBegin()
        break;
    }
    case M_COLORS: {
        if (host || !fromHost || len < sizeof(MsgColors)) return;
        const MsgColors* c = data;
        u8 me = netLocalId();
        colTabN = 0;
        for (int k = 0; k < c->n && k < COOP_MAX_PLAYERS; k++) {
            u8 col = c->col[k] < NUM_PCOL ? c->col[k] : PCOL_RED;
            colTabId[colTabN] = c->id[k]; colTabCol[colTabN++] = col;
            if (c->id[k] == me) myColor = col;
            else { Mate* mm = findMate(c->id[k]); if (mm) mm->color = col; }
        }
        break;
    }
    case M_LEFT: {
        if (host || !fromHost || len < sizeof(MsgLeft)) return;
        const MsgLeft* l = data;
        if (l->id != NET_HOST_ID) mateLeft(l->id, true);
        break;
    }
    case M_FLOOR: {
        if (host || !fromHost || len < sizeof(CoopFloor) || phase != CP_PLAYING) return;
        const CoopFloor* f = data;
        bool again = floorValid && f->floorId == floorId;   // the floor you're on, sent again
        floorId = f->floorId;
        hpMult = f->hpMult ? f->hpMult : hpMult;
        for (int y = 0; y < COOP_ROWS; y++)
            for (int x = 0; x < COOP_COLS; x++) frac[y][x] = coopFracUnpack(f->frac[y][x]);
        bossFrac = f->bossFrac;
        if (floorValid) mhcLeaveWorld(f->cave);        // (not the first floor after joining)
        loadingFloor = true;
        mhcLoadFloor(f);
        loadingFloor = false;
        mhcBossSync(f->bossClockOn != 0, f->bossClockLeft, f->bossBackFloor);
        memset(myHitAt, 0, sizeof(myHitAt));
        memset(mateHitAt, 0, sizeof(mateHitAt));
        memset(tandemFx, 0, sizeof(tandemFx));
        memset(pings, 0, sizeof(pings));
        floorValid = true;
        floorOld = false;
        floorLoads++;
        if (again) replayHits(f);
        else { outHits.n = 0; dropHeld(); }
        break;
    }
    case M_REQFLOOR:
        if (host && phase == CP_PLAYING) sendFloor();
        break;
    case M_HITS: {
        if (m) m->hitsGot++;                  // (every one, also the ones skipped below: see CoopFloor.hitN)
        if (len < 4 || phase != CP_PLAYING || !floorValid || !m) return;
        const MsgHits* h = data;
        if (h->floorId != floorId) return;    // from an older floor
        int n = h->n;
        if (len < 4 + n * (int)sizeof(HitEntry)) return;
        for (int i = 0; i < n; i++) applyRemoteHit(&h->e[i]);
        break;
    }
    case M_NEXT:
        if (host && phase == CP_PLAYING && mhcFloorCleared()) mhcNextFloor();
        break;
    case M_POSE: {
        if (len < sizeof(MsgPose) || !m) return;
        const MsgPose* p = data;
        m->tX = p->x; m->tZ = p->z; m->tYaw = p->yaw; m->tY = p->y;
        if (!m->poseSeen || m->scene != p->scene) { m->pX = m->tX; m->pZ = m->tZ; m->pYaw = m->tYaw; m->pY = m->tY; m->poseSeen = true; }
        m->anim = p->anim; m->scene = p->scene; m->aimX = p->aimX; m->aimY = p->aimY;
        break;
    }
    case M_FISH: {
        if (len < sizeof(MsgFish) || !m) return;
        const MsgFish* f = data;
        CoopFish n;
        memset(&n, 0, sizeof n);
        n.active = (f->flags & FF_ACTIVE) != 0;
        n.state = f->state > 4 ? 0 : f->state; n.timer = f->timer; n.species = f->species;
        n.r = f->r; n.g = f->g; n.b = f->b;
        n.drip = (f->flags & FF_DRIP) != 0; n.rare = (f->flags & FF_RARE) != 0;
        n.goldRod = (f->flags & FF_GOLD) != 0; n.dripRod = (f->flags & FF_RAINBOW) != 0;
        n.landed = f->landed; n.lost = f->lost;
        n.castDist = f->castDist; n.castSide = f->castSide;
        n.fishPos = f->fishPos; n.fishVel = f->fishVel; n.zonePos = f->zonePos; n.zoneW = f->zoneW; n.progress = f->progress;
        // a big catch: tell everyone nearby (Drip fish and the rare ones)
        if (m->fishSeen && m->fishT.active && n.active && n.landed != m->fishT.landed && n.species >= 0 && (n.drip || n.rare)
            && m->scene == myScene)
            toastf("%s landed a %s!", m->name, mhcFishName(n.species, n.drip));
        bool fresh = !m->fishSeen || !m->fish.active || n.state != m->fishT.state;
        m->fishT = n;
        if (fresh) m->fish = n;                       // a new cast / state: no gliding from the old one
        else {                                        // same state: keep the smoothed reel bar, take the rest
            float fp = m->fish.fishPos, zp = m->fish.zonePos, pr = m->fish.progress;
            m->fish = n;
            m->fish.fishPos = fp; m->fish.zonePos = zp; m->fish.progress = pr;
        }
        m->fishSeen = true;
        m->fishAt = frame;
        break;
    }
    case M_STATUS: {
        if (len < sizeof(MsgStatus) || !m) return;
        const MsgStatus* s = data;
        m->tap = s->tapFrac;
        m->packUsed = s->used; m->packCap = s->cap;
        m->cart = s->cart;
        mhcCartHeard(s->cartSpot);
        if (m->cart & COOP_CART_OWNED) {          // their auto-sells move the one shared cart
            int t = COOP_CART_TRIPS(m->cart);
            if (!m->cartTripsInit) { m->cartTripsInit = true; m->cartTripsSeen = t; }
            else if (t != m->cartTripsSeen) { mateTrips += (t - m->cartTripsSeen) & 7; m->cartTripsSeen = t; }
        } else m->cartTripsInit = false;
        bool wasReady = m->ready;
        m->eligible = s->eligible;
        m->ready = s->ready;
        m->rebirths = s->rebirths;
        for (int i = 0; i < 4; i++) m->look[i] = s->look[i];
        m->petMask = s->petMask; memcpy(m->petLv, s->petLv, sizeof m->petLv);
        m->petOut[0] = s->petOut[0]; m->petOut[1] = s->petOut[1];
        m->money = s->money; m->worth = s->worth;
        m->statusSeen = true;
        if (s->bossVote && !m->bossVote && mhcBossRetryReady()) m->bossVote = true;   // a vote message got lost: the status carries it too
        if (m->ready && !wasReady && !myReady) toastf("%s is ready to REBIRTH!", m->name);
        tryRebirthGo();
        break;
    }
    case M_PING: {
        if (len < sizeof(MsgPing) || !m) return;
        const MsgPing* p = data;
        if (inField(p->cx, p->cy)) addPing(p->cx, p->cy, p->kind, mateSlot(m));
        m->emoteId = 0; m->emoteAge = 0;
        toastf("%s: %s", m->name, p->kind == PING_HELP ? "Help me here!" : "Over here!");
        mhcSfx(0);
        break;
    }
    case M_EMOTE: {
        if (len < sizeof(MsgEmote) || !m) return;
        const MsgEmote* e = data;
        if (e->id >= sizeof(EMOTES) / sizeof(EMOTES[0])) return;
        m->emoteId = e->id; m->emoteAge = 0;
        toastf("%s: %s", m->name, EMOTES[e->id]);
        chatAdd(CHAT_PLAYER, coopMateColor(mateSlot(m)), m->name, EMOTES[e->id], false);   // in the log too (no badge)
        mhcSfx(0);
        break;
    }
    case M_CHAT: {
        if (len < sizeof(MsgChat) || !m || phase != CP_PLAYING) return;
        MsgChat c;
        memcpy(&c, data, sizeof c);
        c.text[CHAT_LEN - 1] = 0;
        m->away = AWAY_NO;
        chatAdd(CHAT_PLAYER, coopMateColor(mateSlot(m)), m->name, c.text, true);
        if (!chatReading()) mhcChatNote(m->name, coopMateColor(mateSlot(m)), c.text);   // a small card on the top screen
        mhcSfx(0);                                // a soft blip; the Chat button's badge stays until you look
        break;
    }
    case M_TYPING: {
        if (len < sizeof(MsgTyping) || !m) return;
        const MsgTyping* t = data;
        m->away = t->on;
        netGrace(from, t->on ? CHAT_GRACE : 0);  // their game stands still: don't time them out
        break;
    }
    case M_TRADE:
        if (len >= sizeof(MsgTrade) && m) onTrade(m, data);
        break;
    case M_REBIRTH_GO: {
        if (phase != CP_PLAYING || len < sizeof(MsgRebirth) || !m) break;
        int what = ((const MsgRebirth*)data)->what;
        if (host) {
            if (!rebirthAsk) break;
            if (what == RB_YES) { m->goYes = true; tryRebirthGo(); }
            else if (what == RB_NO) { m->ready = false; rebirthAsk = 0; }
        } else if (fromHost) {
            if (what == RB_ASK) {
                bool yes = rebirthReadyHere() && !rebirthGoSent;
                if (yes) rebirthHeld = 300;
                sendRebirth(yes ? RB_YES : RB_NO);
            } else if (what == RB_GO && !rebirthGoSent && (rebirthHeld || rebirthReadyHere())) rebirthNow();
        }
        break;
    }
    case M_BYE:
        if (fromHost && !host) endSession("The host closed the game. Your progress is saved on their 3DS.");
        else if (host) { netKick(from); }                  // net.c tells onPeer, which tells the others
        else mateLeft(from, true);
        break;
    case M_BOSS_CLOCK: {
        if (len < sizeof(MsgBossClock) || phase != CP_PLAYING) return;
        const MsgBossClock* c = data;
        if (c->floorId != floorId) return;               // from an older floor
        if (host) { if (c->on) mhcBossClockStart(); }     // a guest reached / hit the boss
        else if (fromHost && floorValid) mhcBossSync(c->on != 0, c->left, -1);
        break;
    }
    case M_BOSS_FAIL: {
        if (host || !fromHost || len < sizeof(MsgBossFail) || phase != CP_PLAYING) return;
        const MsgBossFail* f = data;
        myBossVote = false;
        for (int i = 0; i < COOP_MATES; i++) mates[i].bossVote = false;
        mhcBossFailed(f->floor);                          // the host's new floor (the one before the boss) follows
        break;
    }
    case M_WORLD: {
        if (len < sizeof(MsgWorld) || phase != CP_PLAYING) return;
        const MsgWorld* w = data;
        if (w->req) {                                     // a guest picked a world (the others see the relay: skip)
            if (!host || !m) return;
            mhcSwitchCaveFor(w->cave, m->name);           // new floor -> everyone (generateFloor hook)
            coopOnCaveSwitched(w->cave, from);
        } else if (fromHost && !host) {                   // the host moved everyone (its floor came first)
            const Mate* who = findMate(w->by);
            bool me = w->by == netLocalId();
            mhcWorldMoved(w->cave, me ? "You" : who ? who->name : "A teammate", me);
        }
        break;
    }
    case M_BOSS_VOTE: {
        if (len < sizeof(MsgBossVote) || phase != CP_PLAYING || !m) return;
        const MsgBossVote* v = data;
        bool was = m->bossVote;
        m->bossVote = v->yes != 0;
        if (m->bossVote && !was) {
            mhcBossGongRung();
            int rung = (myBossVote ? 1 : 0);
            for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && mates[i].bossVote) rung++;
            if (rung >= playersInGame()) toastf("%s rang the Boss Gong too. FIGHT!", m->name);
            else if (myBossVote) toastf("%s rang the Boss Gong (%d/%d)", m->name, rung, playersInGame());
            else toastf("%s rang the Boss Gong! Ring it too (%d/%d)", m->name, rung, playersInGame());
        }
        tryBossRetry();
        break;
    }
    }
}

// ---------------------------------------------------------------------------
//  Engine API
// ---------------------------------------------------------------------------
bool coopActive(void)  { return phase == CP_PLAYING; }
bool coopLocalReady(void)   { return phase == CP_PLAYING && myReady; }
bool coopPartnerReady(void) { return phase == CP_PLAYING && anyMate(mateReady); }
bool coopTakeStart(void) {
    if (phase != CP_STARTING || startTaken) return false;
    startTaken = true;
    return true;
}
void coopBegin(void) { if (phase == CP_STARTING) beginPlaying(); }
bool coopTakeEnded(void) { bool e = sessionEnded; sessionEnded = false; return e; }
static const char* leftText(void) { return host ? "You closed the game. Everyone's progress is saved here." : "You left co-op. Your progress is saved on the host's 3DS."; }
void coopLeave(void) { if (phase == CP_PLAYING) leaveSession(leftText()); }
bool coopIsHost(void)  { return phase == CP_PLAYING && host; }
bool coopIsGuest(void) { return phase == CP_PLAYING && !host; }
int  coopPlayerCount(void) { return phase == CP_PLAYING ? playersInGame() : 1; }
int  coopScale(void) { return phase == CP_PLAYING ? hpMult : 1; }
int  coopHpMult(void) { return coopScale(); }
bool coopLobbyOpen(void) { return lobbyOpen; }
int  coopFloorLoads(void) { return floorLoads; }
bool coopAssistMode(void) { return phase == CP_PLAYING; }

// teammates by slot
static const Mate* slotMate(int i) {
    if (!coopActive() || i < 0 || i >= COOP_MATES || !mates[i].used) return NULL;
    return &mates[i];
}
bool coopMateHere(int i) { return slotMate(i) != NULL; }
bool coopMatePose(int i, float* x, float* z, float* yaw, int* anim, int look[4]) {
    const Mate* m = slotMate(i);
    if (!m || !m->poseSeen) return false;
    if (x) *x = m->pX;
    if (z) *z = m->pZ;
    if (yaw) *yaw = m->pYaw;
    if (anim) *anim = m->anim;
    if (look) for (int k = 0; k < 4; k++) look[k] = m->look[k];
    return true;
}
int  coopMateScene(int i) { const Mate* m = slotMate(i); return m ? m->scene : -1; }
bool coopMateNearby(int i) { const Mate* m = slotMate(i); return m && m->poseSeen && m->scene == myScene; }
bool coopMateTarget(int i, int* cx, int* cy) {
    const Mate* m = slotMate(i);
    if (!m || !inField(m->aimX, m->aimY)) return false;
    *cx = m->aimX; *cy = m->aimY;
    return true;
}
const char* coopMateName(int i) { const Mate* m = slotMate(i); return m ? m->name : ""; }
bool coopMateEmote(int i, const char** text, int* age) {
    const Mate* m = slotMate(i);
    if (!m || m->emoteId < 0 || m->emoteAge >= EMOTE_FRAMES) return false;
    *text = EMOTES[m->emoteId];
    *age = m->emoteAge;
    return true;
}
static u32 pcolU32(int c) {
    if (c < 0 || c >= NUM_PCOL) c = PCOL_RED;
    return C2D_Color32(PCOL_RGB[c][0], PCOL_RGB[c][1], PCOL_RGB[c][2], 255);
}
u32 coopMateColor(int i) {
    if (i < 0 || i >= COOP_MATES) return pcolU32(PCOL_RED);
    return pcolU32(mates[i].color);
}
u32 coopMyColor(void) { return pcolU32(host ? PCOL_BLUE : myColor); }

// everyone
bool coopPartnerNearby(void) {
    for (int i = 0; i < COOP_MATES; i++) if (coopMateNearby(i)) return true;
    return false;
}
bool coopAllInScene(int scene) {
    if (!coopActive()) return true;
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && mates[i].scene != scene) return false;
    return true;
}
const char* coopPartnerName(void) {
    const char* s = joinNames(NULL);
    return s[0] ? s : "your team";
}
const char* coopNames(int which) {
    switch (which) {
    case COOP_NAMES_OUT_OF_ROOM:   return joinNames(mateOutOfRoom);
    case COOP_NAMES_NOT_READY:     return joinNames(mateNotReady);
    case COOP_NAMES_READY:         return joinNames(mateReady);
    case COOP_NAMES_NOT_GONG:      return joinNames(mateNoGong);
    case COOP_NAMES_GONG:          return joinNames(mateGong);
    case COOP_NAMES_NOT_ELIGIBLE:  return joinNames(mateNotEligible);
    case COOP_NAMES_RIDER:         return joinNames(mateRiding);
    case COOP_NAMES_HOST:          return joinNames(mateIsHost);
    default:                       return joinNames(NULL);
    }
}

void coopMatesCart(bool* owned, bool* on, float* fill, int* trips, int* rider) {
    bool o = false, n = false;
    float f = 0;
    int r = -1;
    if (coopActive())
        for (int i = 0; i < COOP_MATES; i++) {
            const Mate* m = &mates[i];
            if (!m->used) continue;
            if (m->cart & COOP_CART_OWNED) {
                o = true;
                if (m->cart & COOP_CART_ON) {
                    n = true;
                    float mf = COOP_CART_FILL(m->cart) / 7.0f;
                    if (mf > f) f = mf;
                }
            }
            if (r < 0 && mateRiding(m)) r = i;
        }
    if (owned) *owned = o;
    if (on) *on = n;
    if (fill) *fill = f;
    if (trips) *trips = mateTrips;
    if (rider) *rider = r;
}

int coopTandemFlash(int cx, int cy) {
    if (!coopActive() || !inField(cx, cy)) return 0;
    return tandemFx[cy][cx];
}

void coopOpenLobby(void) {
    lobbyOpen = true;
    sel = 0;
    if (phase == CP_OFF) phase = CP_MENU;
    mhcSfx(1);
}

bool coopTakeHostPick(void) { bool p = hostPick; hostPick = false; return p; }

// The host's co-op save is loaded: open the game for others to join
void coopHostGame(void) {
    lobbyOpen = true;
    sel = 0;
    NetHostInfo info;
    memset(&info, 0, sizeof(info));
    info.cave = (u8)mhcCave(); info.floor = (u16)mhcFloor();
    info.rebirths = (u8)(mhcRebirths() > 255 ? 255 : mhcRebirths());
    info.hpMult = 1;
    info.players = 1;
    info.open = 1;
    if (!netStart() || !netHost(&info)) {
        netStop();
        showMessage("Can't host", "Turn on the wireless switch, then try again.");
        return;
    }
    host = true;
    resetShared();
    phase = CP_HOSTING;
    netSetPeerHandler(onPeer);
}

void coopSetLocalPose(float x, float z, float yaw, int anim) { if (host || floorValid) myPoseKnown = true; myX = x; myZ = z; myYaw = yaw; myAnim = anim; }
void coopSetLocalY(float y) { myY = y; }
float coopMateY(int i) { const Mate* m = slotMate(i); return m && m->poseSeen ? m->pY : 0.0f; }
void coopSetLocalAim(int cx, int cy) { myAimX = cx; myAimY = cy; }
void coopSetLocalScene(int scene) { myScene = scene; }
void coopSetLocalFish(const CoopFish* f) { myFish = *f; }
bool coopMateFish(int i, CoopFish* out) {
    const Mate* m = slotMate(i);
    if (!m || !m->fishSeen || !m->fish.active || !m->poseSeen || m->scene != myScene) return false;
    if (frame - m->fishAt > FISH_TIMEOUT) return false;     // lost touch: don't leave a frozen line in the water
    *out = m->fish;
    return true;
}
int coopMyDockSpot(void) { return coopActive() ? (host ? PCOL_BLUE : myColor) : -1; }
int coopMateDockSpot(int i) { const Mate* m = slotMate(i); return m ? m->color : -1; }

int coopPingCount(void) { return COOP_PING_MAX; }
bool coopPingGet(int i, int* cx, int* cy, int* kind, int* age, bool* mine) {
    if (!coopActive() || i < 0 || i >= COOP_PING_MAX || !pings[i].used) return false;
    *cx = pings[i].cx; *cy = pings[i].cy; *kind = pings[i].kind; *age = pings[i].age;
    if (mine) *mine = pings[i].who < 0;
    return true;
}
const char* coopPingFrom(int i) {
    if (i < 0 || i >= COOP_PING_MAX || !pings[i].used || pings[i].who < 0) return "you";
    const Mate* m = slotMate(pings[i].who);
    return m ? m->name : "";
}

static void sendEmote(int id) {
    MsgEmote e = { (u8)id };
    netSend(M_EMOTE, &e, sizeof(e), true);
    toastf("You: %s", EMOTES[id]);
    mhcSfx(0);
}

static void sendPing(void) {
    MsgPing p = { (s8)myAimX, (s8)myAimY, PING_HERE };
    if (!inField(myAimX, myAimY)) p.cx = p.cy = -1;
    else addPing(myAimX, myAimY, PING_HERE, -1);
    netSend(M_PING, &p, sizeof(p), true);
    mhcToast("You: Over here!");
    mhcSfx(0);
}

// ---------------------------------------------------------------------------
//  Lobby input
// ---------------------------------------------------------------------------
typedef struct { int x, y, w, h; const char* label; } Btn;

static int lobbyButtons(Btn* b) {
    int n = 0;
    switch (phase) {
    case CP_MENU:
        b[n++] = (Btn){ 22, 36, 136, 82, "Host a game" };
        b[n++] = (Btn){ 162, 36, 136, 82, "Join a game" };
        b[n++] = (Btn){ 100, 193, 120, 34, "Back" };
        break;
    case CP_HOSTING: case CP_HANDSHAKE: case CP_JOIN_PENDING: case CP_SCAN_PENDING:
        b[n++] = (Btn){ 100, 193, 120, 34, "Cancel" };
        break;
    case CP_JOINLIST:
        for (int i = 0; i < hostN && i < 4; i++) b[n++] = (Btn){ 18, 35 + i * 39, 284, 37, "" };
        b[n++] = (Btn){ 28, 193, 130, 34, "Refresh" };
        b[n++] = (Btn){ 162, 193, 130, 34, "Back" };
        break;
    case CP_READY:
        if (host) b[n++] = (Btn){ 40, 151, 240, 40, "Start mining!" };
        b[n++] = (Btn){ 100, 193, 120, 34, "Leave" };
        break;
    case CP_PLAYING:
        b[n++] = (Btn){ 40, 151, 240, 40, "Keep mining" };
        b[n++] = (Btn){ 85, 193, 150, 34, "Leave co-op" };
        break;
    case CP_MESSAGE:
        b[n++] = (Btn){ 100, 184, 120, 38, "OK" };
        break;
    default: break;
    }
    return n;
}

static void lobbyPress(int i) {
    Btn b[8];
    int n = lobbyButtons(b);
    if (i < 0 || i >= n) return;
    mhcSfx(1);
    switch (phase) {
    case CP_MENU:
        if (i == 0) {                              // pick the save first (main.c), then coopHostGame()
            hostPick = true;
            lobbyOpen = false;
            phase = CP_OFF;
        } else if (i == 1) {
            if (!netStart()) { netStop(); showMessage("Can't search", "Turn on the wireless switch, then try again."); return; }
            host = false;
            resetShared();
            phase = CP_SCAN_PENDING;              // scan next frame, after "Searching..." is on screen
        } else {
            lobbyOpen = false;
            phase = CP_OFF;
        }
        break;
    case CP_HOSTING: case CP_HANDSHAKE: case CP_JOIN_PENDING: case CP_SCAN_PENDING:
        netStop();
        resetShared();
        phase = CP_MENU;
        sel = 0;
        break;
    case CP_JOINLIST:
        if (i < hostN && i < 4) {
            if (hosts[i].ver != NET_PROTO_VERSION) { showMessage("Can't join", "That game is a different version of Miner's Haven 3D."); netStop(); return; }
            joinIdx = i;
            phase = CP_JOIN_PENDING;
        } else if (i == n - 2) phase = CP_SCAN_PENDING;
        else { netStop(); phase = CP_MENU; sel = 1; }
        break;
    case CP_READY:
        if (host && i == 0) {
            if (linkedNotIntroduced() > 0 || mateCount() == 0 || !coopSaveGuestsReady()) { mhcSfx(3); return; }   // someone is still connecting
            hpMult = COOP_SCALE_FOR(playersInGame());
            MsgStart s = { (u8)hpMult, (u8)playersInGame() };
            netSend(M_START, &s, sizeof(s), true);
            netLockLobby(true);                    // nobody new once you're mining
            phase = CP_STARTING;
            startTaken = false;
            hostBeacon();
        } else endSession(NULL);
        break;
    case CP_PLAYING:
        if (i == 0) lobbyOpen = false;
        else leaveSession(leftText());
        break;
    case CP_MESSAGE:
        phase = CP_MENU;
        sel = 0;
        break;
    default: break;
    }
}

static void lobbyInput(void) {
    u32 down = hidKeysDown();
    Btn b[8];
    int n = lobbyButtons(b);
    if (n == 0) return;
    if (sel >= n) sel = n - 1;
    // Up/Down move between rows, Left/Right between buttons that sit side by side
    // (e.g. Refresh | Back on the empty join list)
    if (down & (KEY_DUP | KEY_DDOWN)) {
        int step = (down & KEY_DUP) ? n - 1 : 1, i = sel;
        for (int k = 1; k < n; k++) {
            int j = (sel + step * k) % n;
            if (b[j].y != b[sel].y) { i = j; break; }
        }
        if (i != sel) {
            while (i > 0 && b[i - 1].y == b[i].y) i--;    // land on the row's first button
            sel = i; mhcSfx(0);
        }
    }
    if (down & (KEY_DLEFT | KEY_DRIGHT)) {
        bool right = (down & KEY_DRIGHT) != 0;
        int best = -1;
        for (int i = 0; i < n; i++) {
            if (i == sel || b[i].y != b[sel].y) continue;
            if (right ? b[i].x <= b[sel].x : b[i].x >= b[sel].x) continue;
            if (best < 0 || (right ? b[i].x < b[best].x : b[i].x > b[best].x)) best = i;
        }
        if (best >= 0) { sel = best; mhcSfx(0); }
    }
    if (down & KEY_A) { lobbyPress(sel); return; }
    if (down & KEY_B) {
        if (phase == CP_PLAYING) { lobbyOpen = false; return; }
        lobbyPress(n - 1);                         // the last button is always Back/Cancel/Leave/OK
        return;
    }
    if (down & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        for (int i = 0; i < n; i++)
            if (t.px >= b[i].x && t.px < b[i].x + b[i].w && t.py >= b[i].y && t.py < b[i].y + b[i].h) {
                sel = i;
                lobbyPress(i);
                return;
            }
    }
}

// ---------------------------------------------------------------------------
//  Chat (#30)
// ---------------------------------------------------------------------------
static void chatAdd(int kind, u32 color, const char* name, const char* text, bool fromOther) {
    ChatLine* l;
    if (chatN < CHAT_LOG) l = &chatLog[(chatHead + chatN++) % CHAT_LOG];
    else { l = &chatLog[chatHead]; chatHead = (chatHead + 1) % CHAT_LOG; }   // full: the oldest goes
    l->kind = (u8)kind;
    l->color = color;
    snprintf(l->name, sizeof(l->name), "%s", name ? name : "");
    snprintf(l->text, sizeof(l->text), "%s", text ? text : "");
    if (chatScroll > 0) chatScroll++;                 // scrolled back: keep the same lines in view
    if (fromOther && !chatReading()) chatUnread++;
}

// Keep what the font can draw: printable ASCII; anything else (accents, emoji) becomes '?'.
// Runs of spaces shrink to one; false = nothing left to send.
static bool chatClean(char* s) {
    char* o = s;
    for (const unsigned char* p = (const unsigned char*)s; *p; p++) {
        unsigned char ch = *p;
        if (ch >= 0x80) {                              // a UTF-8 sequence: one '?' for the whole character
            if ((ch & 0xC0) == 0x80) continue;
            ch = '?';
        } else if (ch < 32 || ch == 127) ch = ' ';
        if (ch == ' ' && (o == s || o[-1] == ' ')) continue;
        *o++ = (char)ch;
    }
    while (o > s && o[-1] == ' ') o--;
    *o = 0;
    return o > s;
}

// This console's game is about to stand still (keyboard, HOME Menu), or runs again. The others are told
// first, so they don't time us out; a guest asks the host for the floor once it's back.
static void setAway(int what) {
    if (what == AWAY_HOME && !host && !hostAway()) coopSaveFlush(false);   // the game might not come back (closed from the HOME Menu, battery)
    MsgTyping t = { (u8)what };
    netSend(M_TYPING, &t, sizeof(t), true);
    if (!what) {
        if (!host) { chatResync = 45; floorOld = true; }                   // after the host's queued messages are in
        return;
    }
    // everyone has to know before the game stops, or they time you out: a few frames, half a second at worst
    for (int i = 0; i < 30 && phase == CP_PLAYING && netState() == NET_CONNECTED; i++) {
        netPump();
        if (netAllReceived()) break;
#ifdef __3DS__
        svcSleepThread(16000000LL);
#endif
    }
}
// What a teammate whose game stands still can do without: a guest asks for the floor when it's back
static bool skipWhileAway(u8 to, u8 type, const void* data) {
    if (type == M_FISH) return true;
    return host && (type == M_HITS || type == M_FLOOR || type == M_BOSS_CLOCK || (type == M_TRADE && ((const MsgTrade*)data)->target != to));
}
#ifdef __3DS__
static bool keyboardUp;
static void onApt(APT_HookType h, void* param) {
    (void)param;
    if (phase != CP_PLAYING || keyboardUp) return;
    if (h == APTHOOK_ONSUSPEND || h == APTHOOK_ONSLEEP) setAway(AWAY_HOME);
    else if (h == APTHOOK_ONRESTORE || h == APTHOOK_ONWAKEUP) setAway(AWAY_NO);
}
#endif

static void chatType(void) {
    chatWantType = false;
    setAway(AWAY_TYPING);
    if (phase != CP_PLAYING) return;
    char buf[CHAT_LEN * 3] = "";                       // room for UTF-8 from the keyboard
    bool sent = false;
#ifdef __3DS__
    SwkbdState kb;
    swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, CHAT_LEN - 1);
    swkbdSetHintText(&kb, "Message your team");
    swkbdSetButton(&kb, SWKBD_BUTTON_LEFT, "Cancel", false);
    swkbdSetButton(&kb, SWKBD_BUTTON_RIGHT, "Send", true);
    swkbdSetValidation(&kb, SWKBD_NOTEMPTY_NOTBLANK, 0, 0);
    keyboardUp = true;
    SwkbdButton b = swkbdInputText(&kb, buf, sizeof(buf));
    keyboardUp = false;
    sent = b == SWKBD_BUTTON_RIGHT || b == SWKBD_BUTTON_CONFIRM;
#endif
    setAway(AWAY_NO);
    if (sent && chatClean(buf)) {
        MsgChat c;
        memset(&c, 0, sizeof c);
        snprintf(c.text, sizeof(c.text), "%.*s", CHAT_LEN - 1, buf);
        netSend(M_CHAT, &c, sizeof(c), true);
        chatAdd(CHAT_PLAYER, coopMyColor(), netLocalName(), c.text, false);
        chatScroll = 0;
        mhcSfx(0);
    }
}

// ---------------------------------------------------------------------------
//  Per frame
// ---------------------------------------------------------------------------
void coopTick(void) {
    frame++;
    if (phase == CP_PLAYING && chatWantType) chatType();
    if (phase != CP_PLAYING) chatWantType = false;

    if (phase == CP_SCAN_PENDING && lobbyOpen) {
        static int wait;
        if (++wait >= 2) {                        // let "Searching..." show for a frame first
            wait = 0;
            hostN = netScan(hosts, NET_MAX_HOSTS);
            phase = CP_JOINLIST;
            sel = 0;
        }
    } else if (phase == CP_JOIN_PENDING) {
        static int wait;
        if (++wait >= 2) {
            wait = 0;
            if (netJoin(joinIdx)) {
                phase = CP_HANDSHAKE;
                netSetHandler(onMessage);
                mhcGuestStart();                  // no save needed: the host sends your miner
                coopSaveGuestBegin();
                sendHello();
            } else {
                netStop();
                showMessage("Can't join", "The game is full, already mining or out of range.");
            }
        }
    }

    netSetHandler(onMessage);
    netSetSkip(skipWhileAway);
    if (host) netSetPeerHandler(onPeer);
    netPump();
    NetState ns = netState();

    if ((phase == CP_HANDSHAKE || phase == CP_READY || phase == CP_STARTING || phase == CP_PLAYING) && ns == NET_LOST) {
        if (phase == CP_PLAYING) endSession(host ? "Lost the wireless link." : coopSaveHostClosing() ? "The host closed the game. Your progress is saved on their 3DS." : "Lost the wireless link. The host's 3DS has your progress from a moment ago.");
        else endSession("The connection dropped.");
    }
    if (host && phase == CP_STARTING && mateCount() == 0) endSession("Everyone else left before the game started.");

    if (ns == NET_CONNECTED && netState() == NET_CONNECTED) {
        static CoopSaveGuest was;
        coopSaveTick();
        CoopSaveGuest now = coopSaveGuestState();
        if (!host && was == CSG_WAIT && (now == CSG_FRESH || now == CSG_BACK)) sendHello();   // your look and rebirths, for the cards
        was = now;
    }

    if (lobbyOpen) lobbyInput();
    if (phase != CP_PLAYING) return;

    // ---- playing ----
    for (int y = 0; y < COOP_ROWS; y++)
        for (int x = 0; x < COOP_COLS; x++) if (tandemFx[y][x]) tandemFx[y][x]--;
    for (int i = 0; i < COOP_PING_MAX; i++)
        if (pings[i].used && ++pings[i].age >= PING_FRAMES) pings[i].used = false;
    if (rebirthGoSent && ++rebirthGoAge > 300) { rebirthGoSent = false; rebirthGoAge = 0; }
    if (rebirthAsk > 0) rebirthAsk--;
    if (rebirthHeld > 0) rebirthHeld--;
    if (myReady && !rebirthHeld && myScene != ROOM_SCENE) { myReady = false; sendStatus(); }   // leaving the room takes back your vote
    if (myReady && ++myReadyAge > READY_TIMEOUT && !rebirthHeld) { myReady = false; mhcToast("Rebirth vote timed out"); }
    if (bossReqAge > 0) bossReqAge--;
    if (!mhcBossRetryReady()) {                    // the boss is back (or beaten): every gong vote is spent
        myBossVote = false;
        for (int i = 0; i < COOP_MATES; i++) mates[i].bossVote = false;
    }
    if (myBossVote && ++bossVoteAge > READY_TIMEOUT) {
        myBossVote = false;
        MsgBossVote v = { 0 };
        netSend(M_BOSS_VOTE, &v, sizeof(v), true);
        mhcToast("Boss Gong vote timed out. Ring it again when you're ready");
    }

    // smooth each teammate toward the last position we heard
    for (int i = 0; i < COOP_MATES; i++) {
        Mate* m = &mates[i];
        if (!m->used) continue;
        if (m->emoteId >= 0 && m->emoteAge < EMOTE_FRAMES) m->emoteAge++;
        if (m->fishSeen && m->fish.active) {          // their reel bar glides between messages
            m->fish.fishPos  += (m->fishT.fishPos  - m->fish.fishPos)  * 0.35f;
            m->fish.zonePos  += (m->fishT.zonePos  - m->fish.zonePos)  * 0.35f;
            m->fish.progress += (m->fishT.progress - m->fish.progress) * 0.35f;
        }
        if (!m->poseSeen) continue;
        m->pX += (m->tX - m->pX) * 0.35f;
        m->pZ += (m->tZ - m->pZ) * 0.35f;
        m->pY += (m->tY - m->pY) * 0.35f;
        float d = m->tYaw - m->pYaw;
        while (d > 3.14159265f) d -= 6.2831853f;
        while (d < -3.14159265f) d += 6.2831853f;
        m->pYaw += d * 0.35f;
    }

    // quick-chat: L + D-pad (L alone is sprint in the 3D view)
    if (!lobbyOpen) {
        u32 down = hidKeysDown(), held = hidKeysHeld();
        if (mhcWorldControls()) { down = controlsMap(down); held = controlsMap(held); }   // Settings > Controls
        if (held & KEY_L) {
            if (down & KEY_DUP)    sendPing();
            if (down & KEY_DLEFT)  sendEmote(1);
            if (down & KEY_DRIGHT) sendEmote(2);
            if (down & KEY_DDOWN)  sendEmote(3);
        }
    }

    if (chatResync > 0 && --chatResync == 0 && !host) netSend(M_REQFLOOR, NULL, 0, true);

    flushHits();
    if (frame % POSE_EVERY == 0 && myPoseKnown) {
        MsgPose p = { myX, myZ, myYaw, (u8)myAnim, (s8)myAimX, (s8)myAimY, (u8)myScene, myY };
        netSend(M_POSE, &p, sizeof(p), false);
    }
    if (frame % STATUS_EVERY == 0) sendStatus();
    sendFish();
}

void coopExit(void) {
    if (phase != CP_OFF && phase != CP_MESSAGE && phase != CP_MENU) leaveSession(NULL);
    netStop();
}

// ---------------------------------------------------------------------------
//  Hooks from main.c
// ---------------------------------------------------------------------------
static u32 bestMateTap(void) {
    u32 t = 0;
    for (int i = 0; i < COOP_MATES; i++) if (mates[i].used && mates[i].tap > t) t = mates[i].tap;
    return t;
}

void coopLocalHit(int cx, int cy, int* dmg, bool quiet) {
    if (!coopActive() || !inField(cx, cy)) return;
    if (!floorValid || floorOld) { *dmg = 0; return; }           // the host's floor hasn't arrived yet
    long long d = *dmg;
    int flags = quiet ? HF_QUIET : 0;
    if (!quiet && mateHitAt[cy][cx] && frame - mateHitAt[cy][cx] <= TANDEM_WINDOW) {
        d *= TANDEM_MULT;
        flags |= HF_TANDEM;
        tandemFx[cy][cx] = TANDEM_FLASH;
        if (!tandemTold) { tandemTold = true; mhcToast("TANDEM STRIKE! x2 damage"); }
    }
    u32 f = fracOfDamage(d, mhcCellMaxHp(cx, cy));
    u32 tap = bestMateTap();
    if (!quiet && tap > 0) {                         // Buddy Boost
        u32 minF = (u32)((unsigned long long)tap * BUDDY_MIN_PCT / 100);
        if (f < minF) f = minF;
    }
    if (!quiet) myHitAt[cy][cx] = frame;
    frac[cy][cx] = frac[cy][cx] > f ? frac[cy][cx] - f : 0;
    mhcSetCellHp(cx, cy, frac[cy][cx]);
    queueHit(cx, cy, flags, f);
    *dmg = (int)(d > 2000000000LL ? 2000000000LL : d);
}

void coopLocalBossHit(long long* dmg, bool quiet) {
    if (!coopActive()) return;
    if (!floorValid || floorOld) { *dmg = 0; return; }
    long long d = *dmg;
    int flags = quiet ? HF_QUIET : 0;
    if (!quiet && mateBossHitAt && frame - mateBossHitAt <= TANDEM_WINDOW) {
        d *= TANDEM_MULT;
        flags |= HF_TANDEM;
        if (!tandemTold) { tandemTold = true; mhcToast("TANDEM STRIKE! x2 damage"); }
    }
    u32 f = fracOfDamage(d, mhcBossMaxHp());
    u32 tap = bestMateTap();
    if (!quiet && tap > 0) {
        // the tap is a fraction of one normal block: rescale it to the boss's real health
        // (2000+ blocks of a pricier ore, x3 for final bosses), not a fixed guess
        long long ref = mhcTapRefHp();
        if (ref > 0) {
            double minF = (double)tap * BUDDY_MIN_PCT / 100.0 * (double)ref / (double)mhcBossMaxHp();
            if (f < (u32)minF) f = (u32)minF;
        }
    }
    if (!quiet) myBossHitAt = frame;
    bossFrac = bossFrac > f ? bossFrac - f : 0;
    mhcSetBossHp(bossFrac);
    queueHit(HIT_BOSS, HIT_BOSS, flags, f);
    *dmg = d;
}

void coopOnBreak(int cx, int cy) {
    if (!coopActive() || !inField(cx, cy)) return;
    if (!applyingRemote) queueHit(cx, cy, HF_BREAK, 0);   // broke on our side (also crit splashes): tell everyone
    frac[cy][cx] = 0;
}

void coopOnFloorGenerated(void) {
    if (!coopActive() || loadingFloor) return;
    if (host) {
        mhcScaleFloorHp(hpMult, 1);
        floorScaled = true;
        floorId++;
        hostCaptureFloor();
        floorValid = true;
        sendFloor();
    } else {
        floorValid = false;                       // a guest's own floor doesn't count: ask for the host's
        netSend(M_REQFLOOR, NULL, 0, true);
    }
}

bool coopBlockNextFloor(void) {
    if (!coopActive() || host) return false;
    if (!hostAway()) netSend(M_NEXT, NULL, 0, true);
    return true;
}

void coopOnFloorCleared(void) {
    if (!coopActive()) return;
}

bool coopBlockRebirth(void) {
    if (!coopActive() || rebirthBypass) return false;
    if (myScene != ROOM_SCENE || anyMate(mateOutOfRoom)) {
        toastf("Waiting for %s in the Rebirth Room", coopNames(COOP_NAMES_OUT_OF_ROOM));
        mhcSfx(3);
        return true;
    }
    char why[64];
    if (!mhcRebirthEligible(why, sizeof(why))) { mhcToast(why); mhcSfx(3); return true; }
    if (anyMate(mateNotEligible)) {
        toastf("Not ready to rebirth yet: %s", coopNames(COOP_NAMES_NOT_ELIGIBLE));
        mhcSfx(3);
        return true;
    }
    if (trOn) {                                       // your backpack is emptied: the trade goes first
        if (tradePromised(2)) { mhcToast("Your trade is closing. Try again in a moment"); mhcSfx(3); return true; }
        tradeCancel();
    }
    myReady = true;
    myReadyAge = 0;
    sendStatus();
    tryRebirthGo();
    if (!allMates(mateReady)) toastf("Ready! Waiting for %s", coopNames(COOP_NAMES_NOT_READY));
    return true;
}

// ---- Boss clock + rematch (Dec 7) ----
// Host: everyone rang the Boss Gong, so the boss comes back (its new floor goes to the others)
static void tryBossRetry(void) {
    if (!host || phase != CP_PLAYING || !myBossVote || !allMates(mateGong)) return;
    myBossVote = false;
    for (int i = 0; i < COOP_MATES; i++) mates[i].bossVote = false;
    if (mhcBossRetryReady()) mhcBossRetry();
}

bool coopBossRetryVote(void) {
    if (!coopActive()) return false;                  // solo: the fight starts right away
    if (!myBossVote) {
        myBossVote = true;
        bossVoteAge = 0;
        MsgBossVote v = { 1 };
        netSend(M_BOSS_VOTE, &v, sizeof(v), true);
    }
    if (allMates(mateGong)) tryBossRetry();           // host: go now (guest: the host goes when your vote lands)
    else toastf("You rang the Boss Gong! Waiting for %s", coopNames(COOP_NAMES_NOT_GONG));
    return true;
}
bool coopBossVoteLocal(void)   { return coopActive() && myBossVote; }
bool coopBossVotePartner(void) { return coopActive() && anyMate(mateGong); }

void coopOnBossFail(int floor) {
    if (!coopActive() || !host) return;
    myBossVote = false;
    for (int i = 0; i < COOP_MATES; i++) mates[i].bossVote = false;
    MsgBossFail f;
    memset(&f, 0, sizeof(f));
    f.floor = (u16)(floor > 0 ? floor : 0);
    netSend(M_BOSS_FAIL, &f, sizeof(f), true);
}

void coopBossClockSync(void) {
    if (!coopActive() || !host) return;
    MsgBossClock c;
    memset(&c, 0, sizeof(c));
    u16 back;
    mhcBossClockGet(&c.on, &c.left, &back);
    c.floorId = floorId;
    netSend(M_BOSS_CLOCK, &c, sizeof(c), true);
}

void coopBossClockRequest(void) {
    if (!coopActive() || host || !floorValid || bossReqAge > 0 || hostAway()) return;
    bossReqAge = 30;                                  // asked every half second at most
    MsgBossClock c;
    memset(&c, 0, sizeof(c));
    c.floorId = floorId;
    c.on = 1;
    netSend(M_BOSS_CLOCK, &c, sizeof(c), true);
}

// World switches (chase, Dec 10): anyone can pick a world, and EVERYONE goes there and lands in
// the plaza. A guest asks the host (M_WORLD req); the host switches (its floor goes to everyone),
// then tells everyone who picked it (M_WORLD), and each 3DS moves its player to the plaza.
bool coopBlockCaveSwitch(int cave) {
    if (!coopActive() || host) return false;
    MsgWorld w = { (u8)cave, netLocalId(), 1, 0 };
    netSend(M_WORLD, &w, sizeof(w), true);
    toastf("Taking everyone to %s...", mhcCaveName(cave));
    return true;
}
void coopOnCaveSwitched(int cave, u8 by) {
    if (!coopActive() || !host) return;
    MsgWorld w = { (u8)cave, by ? by : netLocalId(), 0, 0 };
    netSend(M_WORLD, &w, sizeof(w), true);
}

// ---------------------------------------------------------------------------
//  Drawing
// ---------------------------------------------------------------------------
static u32 rgb(int r, int g, int b) { return C2D_Color32(r, g, b, 255); }
// Depth 0, like every other 2D helper and the font. On the title screen citro2d's own depth test
// (GEQUAL) is still on, so rects at 0.5 hid all the text drawn on top of them (font = depth 0).
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.0f, w, h, c); }

static void text(const char* s, float x, float y, float sc, u32 c) { fontDraw(s, x, y, sc, c); }
static float text3(const char* s, float x, float y, float sc, u32 c) { return fontDraw(s, x, y, sc, c); }   // returns the width
static void textC(const char* s, float cx, float y, float sc, u32 c) { fontDraw(s, cx - fontWidthC(s, sc, c) / 2, y, sc, c); }


static void dots(char* out, const char* base) {
    int n = (frame / 20) % 4;
    snprintf(out, 48, "%s%.*s", base, n, "...");
}

// ---- the lobby (menu kit: ui.h, wearing the world of the picked co-op save) ----
static u32 textCol(void) { return uiCol(UIC_TEXT); }
static u32 dimCol(void)  { return uiCol(UIC_DIM); }
static void line(float y, float sc, u32 c, const char* s) { uiTextFit(UI_CENTER, 160, y, sc, 288, c, "%s", s); }
static void lobbyButton(const Btn* b, bool on, int icon) { uiButton(b->x, b->y, b->w, b->h, b->label, icon, on ? UIB_ON : UIB_IDLE); }

// A player's card: their miner lit in their own color, name, host / you, rebirths (name NULL = an open spot)
static void playerCardLobby(int slot, const char* name, const char* tag, u32 color, int rebirths, const int look[4]) {
    float x = 18 + (slot & 1) * 144, y = 35 + (slot >> 1) * 49, w = 140, h = 47;
    if (!name) {
        uiWell(x, y, w, h);
        uiIcon(UI_IC_PEOPLE, x + 14, y + 15, 1.0f, 0.25f + 0.1f * sinf(uiFrame() * 0.06f + slot));
        text("Open spot", x + 44, y + 15, 0.42f, uiCol(UIC_OFF));
        return;
    }
    uiRow(x, y, w, h, false);
    rect(x + 1, y + 3, 3, h - 6, color);                                  // their color runs down the side
    uiWell(x + 6, y + 3, 36, 41);
    uiGlow(x + 24, y + 30, 22, color, 0.75f);
    drawMinerPreview(x + 24, y + 43, 2, 0, look[0], look[1], look[2]);
    uiTextFit(UI_LEFT, x + 48, y + 3, 0.46f, w - 54, textCol(), "%.20s", name);
    uiText(UI_LEFT, x + 48, y + 18, 0.38f, color, "%s", tag);
    uiText(UI_LEFT, x + 48, y + 30, 0.36f, dimCol(), "Rebirths %d", rebirths);
}
static void playerCards(void) {                                            // in color order, the host first
    int slot = 0, look[4] = { 0 };
    for (int c = 0; c < NUM_PCOL; c++) {
        if ((host ? PCOL_BLUE : myColor) == c) {
            mhcGetLook(look);
            playerCardLobby(slot++, netLocalName(), host ? "You, the host" : "You", coopMyColor(), mhcRebirths(), look);
        }
        for (int i = 0; i < COOP_MATES; i++)
            if (mates[i].used && mates[i].color == c)
                playerCardLobby(slot++, mates[i].name, mates[i].id == NET_HOST_ID ? "The host" : !host ? "Teammate" : coopSaveGuestKnown(mates[i].id) ? "Back again" : "New here", coopMateColor(i), mates[i].rebirths, mates[i].look);
    }
    for (; slot < COOP_MAX_PLAYERS; slot++) playerCardLobby(slot, NULL, NULL, 0, 0, NULL);
}
static void waiting(const char* what) {                                    // "Connecting" and friends
    uiGlow(160, 84, 60, uiCol(UIC_GLOW), 0.35f);
    uiIcon(UI_IC_COOP, 144, 62 + floorf(sinf(frame * 0.08f) * 2), 2.0f, 1.0f);
    line(104, 0.56f, textCol(), what);
    uiWait(160, 134);
}
// Rings of signal spreading from the antenna
static void rings(float cx, float cy) {
    for (int k = 0; k < 3; k++) {
        float t = fmodf(frame / 90.0f + k / 3.0f, 1.0f), r = 14 + t * 46;
        u32 c = uiFade(uiCol(UIC_GLOW), 0.7f * (1 - t));
        for (int i = 0; i < 28; i++) {
            float a = i * 6.2832f / 28;
            rect(floorf(cx + cosf(a) * r), floorf(cy + sinf(a) * r * 0.62f), 2, 2, c);
        }
    }
}

void coopDrawLobby(void) {
    static int shown = -1, shownT;                                         // slides a new page of the lobby in
    if (phase != shown) { shown = phase; shownT = 0; }
    shownT++;
    uiSetTheme(mhcCave());
    uiScreen(320);
    uiSign(160, 0, phase == CP_MESSAGE ? "Co-op" : phase == CP_JOINLIST ? "Pick a game" : phase == CP_READY ? "The crew" : "Co-op Mining", UI_IC_COOP);

    char buf[96];
    Btn b[8];
    int n = lobbyButtons(b);
    if (n && sel >= n) sel = n - 1;
    float in = uiSlideIn(shownT, 14, 200);

    switch (phase) {
    case CP_MENU:
        uiTile(b[0].x - in, b[0].y, b[0].w, b[0].h, "Host a game", "Pick a co-op save", UI_IC_HOST, sel == 0 ? UIB_ON : UIB_IDLE);
        uiTile(b[1].x + in, b[1].y, b[1].w, b[1].h, "Join a game", "No save needed", UI_IC_JOIN, sel == 1 ? UIB_ON : UIB_IDLE);
        uiWell(22, 122, 276, 66);
        line(125, 0.42f, textCol(), "2 to 4 consoles, local wireless");
        for (int p = 2; p <= COOP_MAX_PLAYERS; p++) {                      // the rock gets tougher with every miner
            float cx = 160 + (p - 3) * 90;
            for (int i = 0; i < p; i++) uiIcon(UI_IC_PEOPLE, cx - p * 7 + i * 14 - 1, 141, 1.0f, 1.0f);
            uiText(UI_CENTER, cx, 158, 0.38f, uiCol(UIC_GOLD), "x%d rock health", COOP_SCALE_FOR(p));
        }
        line(171, 0.38f, dimCol(), "Hit a block together for a TANDEM STRIKE!");
        lobbyButton(&b[2], sel == 2, UI_KEY_B);
        break;
    case CP_HOSTING:
        rings(160, 78);
        uiGlow(160, 78, 40, uiCol(UIC_GLOW), 0.4f);
        uiIcon(UI_IC_HOST, 144, 60, 2.0f, 1.0f);
        dots(buf, "Waiting for players");
        line(112, 0.54f, textCol(), buf);
        uiWell(28, 134, 264, 54);
        snprintf(buf, sizeof(buf), "Your game: %s", netLocalName());
        line(138, 0.44f, uiCol(UIC_TITLE), buf);
        line(154, 0.38f, dimCol(), "On up to 3 other consoles, open Co-op");
        line(167, 0.38f, dimCol(), "and pick \"Join a game\".");
        lobbyButton(&b[0], true, UI_KEY_B);
        break;
    case CP_SCAN_PENDING: waiting("Looking for games"); lobbyButton(&b[0], true, UI_KEY_B); break;
    case CP_HANDSHAKE:    waiting("Connecting");        lobbyButton(&b[0], true, UI_KEY_B); break;
    case CP_STARTING:     waiting("Starting the co-op game"); break;
    case CP_JOIN_PENDING:
        snprintf(buf, sizeof(buf), "Joining %.24s", hosts[joinIdx].name);
        waiting(buf);
        lobbyButton(&b[0], true, UI_KEY_B);
        break;
    case CP_JOINLIST:
        if (hostN == 0) {
            uiGlow(160, 74, 50, uiCol(UIC_GLOW), 0.25f);
            uiIcon(UI_IC_SIGNAL, 144, 54, 2.0f, 0.5f);
            line(96, 0.56f, textCol(), "No games found nearby");
            line(124, 0.42f, dimCol(), "Ask a friend to pick \"Host a game\",");
            line(140, 0.42f, dimCol(), "then press Refresh.");
        }
        for (int i = 0; i < n; i++) {
            if (i < hostN && i < 4) {                                      // a game: its world's colors and sign
                const NetHostInfo* H = &hosts[i];
                float x = b[i].x + uiSlideIn(shownT - i * 3, 12, 320), y = b[i].y;
                int was = uiTheme(), now = H->players ? H->players : 1, max = H->maxPlayers ? H->maxPlayers : COOP_MAX_PLAYERS;
                uiSetTheme(H->cave);
                uiRow(x, y, b[i].w, b[i].h, i == sel);
                uiEmblem(H->cave, x + 5, y + 2, 1.0f);
                uiTextFit(UI_LEFT, x + 42, y + 3, 0.5f, 164, i == sel ? C2D_Color32(255, 255, 255, 255) : textCol(), "%.24s", H->name);
                uiTextFit(UI_LEFT, x + 42, y + 20, 0.38f, 172, dimCol(), "%s, floor %d, rebirths %d", mhcCaveName(H->cave), H->floor, H->rebirths);
                for (int p = 0; p < max && p < 4; p++) uiIcon(UI_IC_PEOPLE, x + b[i].w - 66 + p * 14, y + 3, 1.0f, p < now ? 1.0f : 0.2f);
                uiText(UI_CENTER, x + b[i].w - 37, y + 20, 0.38f, dimCol(), "%d of %d", now, max);
                if (i == sel) uiPointer(x - 1, y + b[i].h / 2);
                uiSetTheme(was);
            } else lobbyButton(&b[i], i == sel, i == n - 2 ? UI_IC_REFRESH : UI_KEY_B);
        }
        break;
    case CP_READY: {
        int players = playersInGame();
        playerCards();
        if (host) {
            if (linkedNotIntroduced() > 0 || !coopSaveGuestsReady()) { dots(buf, "Someone is connecting"); line(134, 0.42f, uiCol(UIC_TITLE), buf); }
            else {
                snprintf(buf, sizeof buf, players < COOP_MAX_PLAYERS ? "x%d rock health. More can still join." : "x%d rock health. The crew is full!", COOP_SCALE_FOR(players));
                line(134, 0.42f, uiCol(UIC_GOOD), buf);
            }
            lobbyButton(&b[0], sel == 0, UI_IC_PICK);
            lobbyButton(&b[1], sel == 1, UI_KEY_B);
        } else {
            uiWait(160, 136);
            line(160, 0.46f, uiCol(UIC_TITLE), "Waiting for the host to start");
            CoopSaveGuest g = coopSaveGuestState();
            line(176, 0.38f, dimCol(), g == CSG_BACK ? "The host kept your miner from last time." : g == CSG_FRESH ? "You start fresh. The host's 3DS saves your progress." : "Getting your miner from the host...");
            lobbyButton(&b[0], true, UI_KEY_B);
        }
        break;
    }
    case CP_PLAYING: {
        static const char* const TIP[3][2] = { { "{L} + {UD}", "Up: ping a block. Down: Sell run!" }, { "{L} + {LR}", "Left: Nice! Right: Thanks!" }, { NULL, NULL } };
        snprintf(buf, sizeof(buf), "Mining with %s", coopPartnerName());
        line(36, 0.5f, uiCol(UIC_GOOD), buf);
        for (int q = 0; q < 3; q++) rect(86 + q * 5, 60 - q * 3, 4, 5 + q * 3, q < netLinkQuality() ? uiCol(UIC_GOOD) : uiCol(UIC_OFF));
        uiText(UI_LEFT, 108, 54, 0.40f, textCol(), "%d players, x%d rock health", playersInGame(), hpMult);
        uiWell(22, 72, 276, 74);
        for (int i = 0; TIP[i][0]; i++) {
            uiHintMap(controlsHintIcons);                   // (these work in the world: show the buttons you picked)
            float tw = uiHint(32, 77 + i * 17, UI_LEFT, TIP[i][0]);
            uiHintMap(NULL);
            uiText(UI_LEFT, tw > 56 ? 36 + tw : 92, 77 + i * 17, 0.40f, textCol(), "%s", TIP[i][1]);
        }
        uiTextFit(UI_LEFT, 32, 112, 0.38f, 258, dimCol(), "%s", host ? "You pick the world. Trade on the Co-op tab." : "The host picks the world. Trade on the Co-op tab.");
        uiTextFit(UI_LEFT, 32, 126, 0.38f, 258, dimCol(), "Rebirths and Boss Gong rematches need everyone.");
        lobbyButton(&b[0], sel == 0, UI_IC_PICK);
        lobbyButton(&b[1], sel == 1, UI_IC_DOOR);
        break;
    }
    case CP_MESSAGE:
        uiGlow(160, 62, 46, uiCol(UIC_GLOW), 0.3f);
        uiIcon(UI_IC_BELL, 144, 44, 2.0f, 1.0f);
        uiTitle(UI_CENTER, 160, 80, 0, msgTitle);
        {   // up to three lines, each centered
            char l[3][64];
            int k = 0;
            const char* p = msgText;
            for (; *p && k < 3; k++) {
                int len = 0, cut = 0;
                while (*p == ' ') p++;
                while (p[len] && len < 63) {
                    snprintf(l[k], sizeof l[k], "%.*s", len + 1, p);
                    if (fontWidthC(l[k], 0.46f, textCol()) > 260) break;
                    len++;
                    if (!p[len] || p[len] == ' ') cut = len;
                }
                if (!cut) cut = len;
                snprintf(l[k], sizeof l[k], "%.*s", cut, p);
                line(116 + k * 18, 0.46f, textCol(), l[k]);
                p += cut;
            }
        }
        lobbyButton(&b[0], true, UI_KEY_A);
        break;
    default: break;
    }
}

void coopDrawLobbyTop(void) {
    uiSetTheme(mhcCave());
    uiPanel(84, 66, 232, 108);
    uiSign(200, 58, "Co-op Mining", UI_IC_COOP);
    uiText(UI_CENTER, 200, 106, 0.46f, textCol(), "Local wireless, 2 to 4 players");
    uiHint(200, 134, UI_CENTER, "{TOUCH} Use the touch screen");
}

// ---------------------------------------------------------------------------
//  The "Co-op" page on the bottom screen's tab rail (x 0-271; main.c draws the rail).
//  Top: up to 4 player cards in slot-color order (host blue first); tap one to
//  pick it. Bottom, split in two: the picked player's info (money, backpack
//  worth, pets) and trading with them. While a trade is open the page is the
//  trade window: what you give (pets + backpack ores) and what you get.
// ---------------------------------------------------------------------------
#define PAGE_W      272
#define CARD_X      2
#define CARD_W      268
#define CARD_Y0     24
#define CARD_H      26
#define CARD_GAP    2
#define BAG_X       150
#define BAG_W       62
#define SIG_X       222
#define PANEL_Y     138
#define PANEL_H     100
#define INFO_X      2
#define INFO_W      150
#define TRP_X       156
#define TRP_W       114
#define TRP_BTN_Y   (PANEL_Y + 48)
#define TRP_BTN_H   26
#define TRP_CAN_Y   (PANEL_Y + 78)
#define MENU_BTN_X  194
#define MENU_BTN_W  74
// trade window
#define CHAT_BTN_X  144                    // the Chat button, left of "Co-op menu"
#define CHAT_BTN_W  46
#define CW_LOG_Y    24                     // chat window: the log box...
#define CW_LOG_H    178
#define CW_LINE_H   13
#define CW_SC       0.36f
#define CW_TEXT_W   238                    // ...text width (the scroll arrows sit right of it)
#define CW_ARROW_X  248
#define TW_ROWS     8
#define TW_ROW_H    16
#define TW_LIST_Y   41
#define TW_MINUS_X  96
#define TW_PLUS_X   115
#define TW_PM_W     17
#define TW_GET_X    138
#define TW_BTN_Y    206
#define TW_BTN_H    28
#define TW_BACK_X   6
#define TW_BACK_W   80
#define TW_OK_X     94
#define TW_OK_W     172

static int cardRowOfSlot[COOP_MATES];      // which card row each teammate got this frame (-1 = none)
static int myCardRow;
static int pickSlot = -2;                  // the picked card: -1 = you, 0.. = teammate slot, -2 = not picked yet

// Signal bars for one teammate: the link they talk through (host: theirs, guest: the host's),
// lowered when nothing has come from them for a while
static int mateSignal(const Mate* m) {
    int q = netPeerQuality(m->id);
    int quiet = frame - m->heardAt;
    if (quiet > 90 && q > 1) q = 1;
    else if (quiet > 30 && q > 2) q = 2;
    return q;
}
static void signalBars(float x, float y, int q) {         // 3 bars, bottom-aligned at y + 10
    for (int i = 0; i < 3; i++) {
        rect(x + i * 6, y + 9 - (4 + i * 3), 5, 5 + i * 3, rgb(10, 8, 12));
        rect(x + 1 + i * 6, y + 10 - (4 + i * 3), 3, 3 + i * 3, i < q ? uiCol(UIC_GOOD) : uiFade(uiCol(UIC_OFF), 0.5f));
    }
}
static const char* placeText(int scene, int anim, float z, bool seen) {
    if (scene == ROOM_SCENE) return "In the Rebirth Room";
    if (!seen) return "On the way...";
    if (anim & COOP_ANIM_RIDING) return "Riding the Mine Cart";
    return z < 0 ? "In the cave" : "In town";
}
static void pageButton(float x, float y, float w, float h, const char* label, int icon, bool hot, bool on) {
    if (h >= 26) uiButton(x, y, w, h, label, icon, !on ? UIB_OFF : hot ? UIB_ON : UIB_IDLE);
    else         uiMini(x, y, w, h, label, icon, !on ? UIB_OFF : hot ? UIB_ON : UIB_IDLE);
}

static void moneyText(char* out, int n, long long v) {     // $950, $12.4K, $3.10M, $1.20B
    if (v < 10000) snprintf(out, n, "$%lld", v);
    else if (v < 1000000LL) snprintf(out, n, "$%lld.%lldK", v / 1000, v % 1000 / 100);
    else if (v < 1000000000LL) snprintf(out, n, "$%lld.%02lldM", v / 1000000, v % 1000000 / 10000);
    else if (v < 1000000000000LL) snprintf(out, n, "$%lld.%02lldB", v / 1000000000LL, v % 1000000000LL / 10000000);
    else snprintf(out, n, "$%lld.%02lldT", v / 1000000000000LL, v % 1000000000000LL / 10000000000LL);
}

// One player's card. tag: " (host)" / " (You)" / NULL
static void playerCard(int row, bool picked, const char* name, const char* tag, u32 color, const char* place,
                       const char* vote, int used, int cap, int signal, const int look[4]) {
    float y = CARD_Y0 + row * (CARD_H + CARD_GAP);
    uiRow(CARD_X, y, CARD_W, CARD_H, picked);
    rect(CARD_X + 2, y + 3, 3, CARD_H - 6, color);              // the player's color, same as their name tag in 3D
    uiGlow(CARD_X + 17, y + 15, 15, color, 0.7f);
    drawMinerPreview(CARD_X + 17, y + CARD_H - 2, 1, 0, look[0], look[1], look[2]);
    char buf[48];
    snprintf(buf, sizeof(buf), "%.12s", name);
    float nw = uiText(UI_LEFT, CARD_X + 31, y, 0.42f, picked ? uiCol(UIC_TITLE) : uiCol(UIC_TEXT), "%s", buf);
    if (tag && CARD_X + 35 + nw + fontWidth(tag, 0.33f) < BAG_X - 2) uiText(UI_LEFT, CARD_X + 32 + nw, y + 2, 0.33f, tag[2] == 'h' ? uiCol(UIC_GOLD) : uiCol(UIC_DIM), "%s", tag);
    bool partner = false;                                       // your trade partner's card says so
    for (int i = 0; i < COOP_MATES && trOn; i++) if (cardRowOfSlot[i] == row && mates[i].id == trWith) partner = true;
    const float tw = BAG_X - CARD_X - 35;
    if (vote) uiTextFit(UI_LEFT, CARD_X + 31, y + 13, 0.36f, tw, rgb(255, 180, 230), "%s", vote);
    else if (partner) uiTextFit(UI_LEFT, CARD_X + 31, y + 13, 0.36f, tw, (trNew && (frame / 15) % 2) ? uiCol(UIC_TEXT) : uiCol(UIC_GOOD), trNew ? "Wants to trade!" : "Trading with you");
    else uiTextFit(UI_LEFT, CARD_X + 31, y + 13, 0.36f, tw, uiCol(UIC_DIM), "%s", place);
    uiIcon(UI_IC_BAG, BAG_X - 4, y + 5, 1.0f, 0.9f);
    if (cap > 0) {
        bool full = used >= cap;
        float bw = BAG_W - 14, fill = floorf((bw - 2) * used / cap);
        if (fill > bw - 2) fill = bw - 2;
        rect(BAG_X + 14, y + 16, bw, 6, rgb(8, 6, 12));
        rect(BAG_X + 15, y + 17, fill, 4, full ? uiCol(UIC_BAD) : uiCol(UIC_GLOW));
        rect(BAG_X + 15, y + 17, fill, 1, C2D_Color32(255, 255, 255, 110));
        snprintf(buf, sizeof(buf), full ? "Full" : "%d/%d", used, cap);
        uiTextFit(UI_RIGHT, BAG_X + BAG_W, y + 2, 0.36f, bw, full ? uiCol(UIC_BAD) : uiCol(UIC_TEXT), "%s", buf);
    } else uiText(UI_RIGHT, BAG_X + BAG_W, y + 6, 0.36f, uiCol(UIC_DIM), "...");
    signalBars(SIG_X, y + 7, signal);
    uiIcon(UI_IC_EYE, SIG_X + 22, y + 5, 1.0f, picked ? 1.0f : 0.25f);
}

// The picked player's money, backpack worth and pets
static void drawInfoPanel(void) {
    char buf[64], m1[24];
    const Mate* m = pickSlot >= 0 ? &mates[pickSlot] : NULL;
    u32 col = m ? coopMateColor(pickSlot) : coopMyColor();
    uiCard(INFO_X, PANEL_Y, INFO_W, PANEL_H, NULL, UI_IC_NONE, false);
    rect(INFO_X + 6, PANEL_Y + 5, 7, 7, col);
    uiTextFit(UI_LEFT, INFO_X + 17, PANEL_Y + 1, 0.40f, 74, uiCol(UIC_TITLE), "%.12s", m ? m->name : netLocalName());
    float w = uiText(UI_RIGHT, INFO_X + INFO_W - 6, PANEL_Y + 1, 0.36f, uiCol(UIC_DIM), "%d", m ? m->rebirths : mhcRebirths());
    uiIcon(UI_IC_RESET, INFO_X + INFO_W - 24 - w, PANEL_Y, 1.0f, 1.0f);
    if (m && !m->statusSeen) { uiWait(INFO_X + INFO_W / 2, PANEL_Y + 34); textC("Waiting for their info", INFO_X + INFO_W / 2.0f, PANEL_Y + 54, 0.36f, uiCol(UIC_DIM)); return; }
    long long money = m ? m->money : mhcMoney(), worth = m ? m->worth : mhcBagWorth();
    uiIcon(UI_IC_COIN, INFO_X + 4, PANEL_Y + 17, 1.0f, 1.0f);
    uiText(UI_LEFT, INFO_X + 23, PANEL_Y + 18, 0.40f, uiCol(UIC_DIM), "Money");
    moneyText(m1, sizeof m1, money);
    uiText(UI_RIGHT, INFO_X + INFO_W - 6, PANEL_Y + 18, 0.42f, uiCol(UIC_GOOD), "%s", m1);
    uiIcon(UI_IC_BAG, INFO_X + 4, PANEL_Y + 32, 1.0f, 1.0f);
    uiText(UI_LEFT, INFO_X + 23, PANEL_Y + 33, 0.40f, uiCol(UIC_DIM), "Bag worth");
    moneyText(m1, sizeof m1, worth);
    uiText(UI_RIGHT, INFO_X + INFO_W - 6, PANEL_Y + 33, 0.42f, uiCol(UIC_TEXT), "%s", m1);
    uiWell(INFO_X + 4, PANEL_Y + 49, INFO_W - 8, 46);
    int np = mhcPetCount(), shown = 0, owned = 0;
    for (int i = 0; i < np && i < COOP_PETS; i++) if (m ? (m->petMask & (1 << i)) != 0 : mhcPetOwned(i)) owned++;
    int room = owned > 5 ? 4 : 5;                       // 15 pets now: the ones out first, then the newest, "+N"
    for (int pass = 0; pass < 2; pass++)
        for (int i = (pass ? np - 1 : 0); pass ? i >= 0 : i < np; i += pass ? -1 : 1) {
            if (i >= COOP_PETS || shown >= room) continue;
            bool have = m ? (m->petMask & (1 << i)) != 0 : mhcPetOwned(i);
            if (!have) continue;
            bool out = m ? (m->petOut[0] == i || m->petOut[1] == i) : (mhcPetOut(0) == i || mhcPetOut(1) == i);
            if (out != !pass) continue;
            int lv = m ? m->petLv[i] : mhcPetLevel(i);
            float cx = INFO_X + 19 + shown * 28, cy = PANEL_Y + 66;
            if (out) uiGlow(cx, cy, 16, uiCol(UIC_GOOD), 0.6f);            // following you right now
            mhcDrawPet(i, cx, cy);
            snprintf(buf, sizeof(buf), "Lv%d", lv);
            textC(buf, cx, PANEL_Y + 80, 0.33f, out ? uiCol(UIC_GOOD) : uiCol(UIC_TEXT));
            shown++;
        }
    if (owned > shown) { snprintf(buf, sizeof(buf), "+%d", owned - shown); textC(buf, INFO_X + 17 + shown * 28, PANEL_Y + 64, 0.40f, uiCol(UIC_TEXT)); }
    if (!shown) textC("No pets yet", INFO_X + INFO_W / 2, PANEL_Y + 64, 0.40f, uiCol(UIC_DIM));
}

// Trading with the picked teammate (or the trade that's going on)
static void drawTradePanel(void) {
    const float x = TRP_X + 6, w = TRP_W - 12;
    uiCard(TRP_X, PANEL_Y, TRP_W, PANEL_H, "Trade", UI_IC_SCALES, trOn);
    if (trOn) {
        bool blink = trNew && (frame / 15) % 2;
        uiTextFit(UI_LEFT, x, PANEL_Y + 18, 0.42f, w, uiCol(UIC_TEXT), "%.10s", trName());
        uiTextFit(UI_LEFT, x, PANEL_Y + 32, 0.36f, w, trNew ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), trNew ? "wants to trade!" : "is trading with you");
        pageButton(TRP_X + 4, TRP_BTN_Y, TRP_W - 8, TRP_BTN_H, "Open trade", -1, blink, true);
        pageButton(TRP_X + 4, TRP_CAN_Y, TRP_W - 8, 16, "Cancel", -1, false, true);
    } else if (pickSlot >= 0 && mates[pickSlot].used) {
        uiTextFit(UI_LEFT, x, PANEL_Y + 18, 0.42f, w, uiCol(UIC_TEXT), "with %.10s", mates[pickSlot].name);
        uiText(UI_LEFT, x, PANEL_Y + 32, 0.36f, uiCol(UIC_DIM), "Ores and pets");
        pageButton(TRP_X + 4, TRP_BTN_Y, TRP_W - 8, TRP_BTN_H, "Trade", UI_IC_SCALES, false, true);
    } else uiTextWrap(x, PANEL_Y + 22, w, 0.40f, 15, uiCol(UIC_DIM), 4, "Tap a teammate's card to trade ores and pets with them");
}

// What you give: your pets first, then the ores you carry (most valuable first).
// Entries < 0 are pets (-1 - id).
static int giveList(int* out) {
    int n = 0, types = mhcOreTypes(), np = mhcPetCount();
    if (types > TRADE_ORES) types = TRADE_ORES;
    for (int i = 0; i < np && i < COOP_PETS; i++) if (mhcPetOwned(i)) out[n++] = -1 - i;
    int o0 = n;
    for (int o = 1; o < types; o++) if (mhcInvCount(o) > 0 || trMine[o] > 0) out[n++] = o;
    for (int i = o0 + 1; i < n; i++)
        for (int j = i; j > o0 && mhcOreWorth(out[j], 1) > mhcOreWorth(out[j - 1], 1); j--) { int k = out[j]; out[j] = out[j - 1]; out[j - 1] = k; }
    return n;
}

static void pageHead(void) { uiRock(0, 0, PAGE_W, 240); uiHead(PAGE_W, NULL, UI_IC_NONE); }
static void drawTradeWindow(void) {
    char buf[64], b2[24];
    Mate* m = findMate(trWith);
    pageHead();
    uiIcon(UI_IC_SCALES, 4, 2, 1.0f, 1.0f);
    if (m) rect(24, 7, 7, 7, coopMateColor(mateSlot(m)));
    uiTextFit(UI_LEFT, 35, 2, 0.46f, MENU_BTN_X - 40, uiCol(UIC_TEXT), "Trade with %.12s", trName());
    pageButton(MENU_BTN_X, 2, MENU_BTN_W, 17, "Cancel trade", -1, false, true);

    // you give
    uiCard(2, 24, 132, 148, "You give", UI_IC_NONE, false);
    int list[TRADE_ORES + COOP_PETS];
    int n = giveList(list);
    int pages = (n + TW_ROWS - 1) / TW_ROWS;
    if (trScroll >= pages) trScroll = pages > 0 ? pages - 1 : 0;
    if (pages > 1) {
        pageButton(98, 26, 16, 13, "<", -1, false, trScroll > 0);
        pageButton(116, 26, 16, 13, ">", -1, false, trScroll < pages - 1);
    }
    if (n == 0) textC("Nothing to give yet", 68, 90, 0.36f, uiCol(UIC_DIM));
    for (int r = 0; r < TW_ROWS; r++) {
        int i = trScroll * TW_ROWS + r;
        if (i >= n) break;
        int e = list[i];
        float y = TW_LIST_Y + r * TW_ROW_H;
        if (e < 0) {                                                // a pet
            int p = -1 - e;
            bool on = (trMinePets & (1 << p)) != 0;
            if (on) rect(5, y, 126, TW_ROW_H - 1, uiFade(uiCol(UIC_GLOW), 0.30f));
            mhcDrawPet(p, 13, y + 7);
            snprintf(buf, sizeof(buf), "%.7s", mhcPetName(p));
            text(buf, 24, y + 1, 0.33f, on ? uiCol(UIC_TITLE) : uiCol(UIC_TEXT));
            uiText(UI_RIGHT, TW_MINUS_X - 3, y + 1, 0.33f, uiCol(UIC_DIM), "%d", mhcPetLevel(p));
            pageButton(TW_MINUS_X, y, TW_PM_W, 15, "-", -1, false, on);
            pageButton(TW_PLUS_X, y, TW_PM_W, 15, "+", -1, false, !on);
            continue;
        }
        int o = e;
        if (trMine[o]) rect(5, y, 126, TW_ROW_H - 1, uiFade(uiCol(UIC_GLOW), 0.30f));
        mhcDrawOre(o, 6, y);
        snprintf(buf, sizeof(buf), "%d", trMine[o]);
        text(buf, 24, y + 1, 0.40f, trMine[o] ? uiCol(UIC_TITLE) : uiCol(UIC_DIM));
        snprintf(buf, sizeof(buf), "/ %d", mhcInvCount(o));
        text(buf, 52, y + 2, 0.36f, uiCol(UIC_DIM));
        pageButton(TW_MINUS_X, y, TW_PM_W, 15, "-", -1, false, trMine[o] > 0);
        pageButton(TW_PLUS_X, y, TW_PM_W, 15, "+", -1, false, trMine[o] < mhcInvCount(o));
    }

    // you get: their pets, then their ores
    uiCard(TW_GET_X, 24, 132, 148, "You get", UI_IC_NONE, false);
    int r = 0, more = 0;
    for (int p = 0; p < COOP_PETS; p++) {
        if (!(trTheirsPets & (1 << p))) continue;
        if (r >= TW_ROWS) { more++; continue; }
        float y = TW_LIST_Y + r * TW_ROW_H;
        rect(TW_GET_X + 3, y, 126, TW_ROW_H - 1, C2D_Color32(170, 130, 255, 60));
        mhcDrawPet(p, TW_GET_X + 11, y + 7);
        snprintf(buf, sizeof(buf), "%.11s", mhcPetName(p));
        text(buf, TW_GET_X + 22, y + 1, 0.36f, rgb(225, 200, 255));
        int lv = m ? m->petLv[p] : 1;
        snprintf(buf, sizeof(buf), "Lv%d", lv);
        uiText(UI_RIGHT, TW_GET_X + 127, y + 1, 0.33f, mhcPetOwned(p) ? uiCol(UIC_BAD) : uiCol(UIC_TEXT), "%s", buf);
        r++;
    }
    for (int o = 1; o < TRADE_ORES; o++) {
        if (!trTheirs[o]) continue;
        if (r >= TW_ROWS) { more++; continue; }
        float y = TW_LIST_Y + r * TW_ROW_H;
        mhcDrawOre(o, TW_GET_X + 4, y);
        snprintf(buf, sizeof(buf), "%d", trTheirs[o]);
        text(buf, TW_GET_X + 22, y + 1, 0.40f, uiCol(UIC_TITLE));
        snprintf(buf, sizeof(buf), "%.11s", mhcOreName(o));
        text(buf, TW_GET_X + 50, y + 2, 0.36f, uiCol(UIC_TEXT));
        r++;
    }
    if (r == 0) { snprintf(buf, sizeof(buf), "%.12s hasn't", trName()); textC(buf, TW_GET_X + 66, 84, 0.36f, uiCol(UIC_DIM)); textC("offered anything yet", TW_GET_X + 66, 97, 0.36f, uiCol(UIC_DIM)); }
    if (more) uiText(UI_RIGHT, TW_GET_X + 126, 25, 0.36f, uiCol(UIC_DIM), "+%d more", more);

    // what the ore is worth (at your sell prices), whose turn it is, and the buttons
    long long give = 0, get = 0;
    for (int o = 1; o < TRADE_ORES; o++) {
        if (trMine[o]) give += mhcOreWorth(o, trMine[o]);
        if (trTheirs[o]) get += mhcOreWorth(o, trTheirs[o]);
    }
    moneyText(b2, sizeof b2, give);
    snprintf(buf, sizeof(buf), "You give %s", b2);
    float wx = 6;
    wx += text3(buf, wx, 174, 0.36f, uiCol(UIC_TEXT));
    moneyText(b2, sizeof b2, get);
    snprintf(buf, sizeof(buf), "  get %s", b2);
    text(buf, wx, 174, 0.36f, get >= give ? uiCol(UIC_GOOD) : uiCol(UIC_TEXT));
    if (trMinePets || trTheirsPets) {
        uiText(UI_RIGHT, PAGE_W - 6, 174, 0.36f, rgb(225, 200, 255), "Pets %d / %d", petBits(trMinePets), petBits(trTheirsPets));
    }
    const char* st;
    bool theyOk = trTheirReady && trTheirReadyRev == trTheirRev && trTheirReadySeen == trMyRev;
    if (trMyReady) snprintf(buf, sizeof(buf), "You accepted. Waiting for %.12s...", trName()), st = buf;
    else if (theyOk) snprintf(buf, sizeof(buf), "%.12s accepted! Accept to swap", trName()), st = buf;
    else st = "Change your offer, then both Accept";
    uiTextFit(UI_CENTER, PAGE_W / 2, 189, 0.40f, PAGE_W - 12, theyOk && !trMyReady ? uiCol(UIC_GOOD) : trMyReady ? uiCol(UIC_GOLD) : uiCol(UIC_DIM), "%s", st);
    pageButton(TW_BACK_X, TW_BTN_Y, TW_BACK_W, TW_BTN_H + 3, "Back", -1, false, true);
    bool canOk = !trMyReady && !tableEmpty();
    pageButton(TW_OK_X, TW_BTN_Y, TW_OK_W, TW_BTN_H + 3, trMyReady ? "Accepted" : "Accept trade", UI_IC_CHECK, theyOk || (frame / 30) % 2, canOk);
}

// The unread count on the Chat button: a red pill at its top-right corner
static void chatBadge(float x, float y) {
    if (chatUnread <= 0) return;
    char b[8];
    snprintf(b, sizeof(b), chatUnread > 9 ? "9+" : "%d", chatUnread);
    float w = fontWidth(b, 0.28f) + 6;
    if (w < 11) w = 11;
    float bx = x - w / 2;
    rect(bx + 1, y, w - 2, 11, rgb(120, 10, 10));
    rect(bx, y + 1, w, 9, rgb(120, 10, 10));
    rect(bx + 1, y + 1, w - 2, 9, rgb(220, 40, 40));
    rect(bx + 2, y + 1, w - 4, 1, rgb(255, 120, 110));
    textC(b, x, y + 1, 0.28f, rgb(255, 255, 255));
}

// Word-wraps one chat line into rows of at most maxW pixels. first = the prefix ("Name: ")
// already on the first row. Returns the rows (pointers into buf, each row ends with a 0).
#define CHAT_ROWS_MAX 6
static int chatWrap(const char* s, float firstW, float maxW, char buf[CHAT_ROWS_MAX][CHAT_LEN]) {
    int n = 0;
    const char* p = s;
    float avail = maxW - firstW;
    while (*p && n < CHAT_ROWS_MAX) {
        int len = (int)strlen(p), take = len, lastSpace = -1;
        char tmp[CHAT_LEN];
        for (int i = 1; i <= len; i++) {               // the longest piece that fits
            snprintf(tmp, sizeof(tmp), "%.*s", i, p);
            if (p[i - 1] == ' ') lastSpace = i - 1;
            if (fontWidth(tmp, CW_SC) > avail) { take = i - 1; break; }
        }
        if (take < len && lastSpace > 0) take = lastSpace;   // break at a space when there is one
        if (take <= 0) take = (n == 0 && firstW > 0) ? 0 : 1;   // a long word right after the name: start on the next row
        snprintf(buf[n++], CHAT_LEN, "%.*s", take, p);
        p += take;
        while (*p == ' ') p++;
        avail = maxW;
    }
    return n;
}

static int chatRows(const ChatLine* l, char rows[CHAT_ROWS_MAX][CHAT_LEN], float* nameW) {
    char pre[32];
    *nameW = 0;
    if (l->kind == CHAT_PLAYER) { snprintf(pre, sizeof(pre), "%.12s: ", l->name); *nameW = fontWidth(pre, CW_SC); }
    return chatWrap(l->text, *nameW, CW_TEXT_W, rows);
}

static void drawChatWindow(void) {
    chatSeenAt = frame;
    chatUnread = 0;
    pageHead();
    uiIcon(UI_IC_CHAT, 5, 2, 1.0f, 1.0f);
    uiText(UI_LEFT, 25, 2, 0.46f, uiCol(UIC_TEXT), "Team chat");
    pageButton(MENU_BTN_X, 2, MENU_BTN_W, 17, "Back", -1, false, true);

    // the log, newest at the bottom
    uiWell(2, CW_LOG_Y, 268, CW_LOG_H);
    int visRows = (CW_LOG_H - 20) / CW_LINE_H;            // (the last line is for who's typing)
    // every row of every line, newest last (only as many as fit + the scroll)
    int total = 0;
    for (int i = 0; i < chatN; i++) {
        char rows[CHAT_ROWS_MAX][CHAT_LEN]; float nw;
        total += chatRows(&chatLog[(chatHead + i) % CHAT_LOG], rows, &nw);
    }
    int maxScroll = total > visRows ? total - visRows : 0;
    if (chatScroll > maxScroll) chatScroll = maxScroll;
    int first = total - visRows - chatScroll;          // row index at the top of the box
    int r = 0;
    for (int i = 0; i < chatN; i++) {
        const ChatLine* l = &chatLog[(chatHead + i) % CHAT_LOG];
        char rows[CHAT_ROWS_MAX][CHAT_LEN]; float nw;
        int n = chatRows(l, rows, &nw);
        for (int k = 0; k < n; k++, r++) {
            int vr = r - first;
            if (vr < 0 || vr >= visRows) continue;
            float y = CW_LOG_Y + 5 + vr * CW_LINE_H;
            if (l->kind == CHAT_SYSTEM) { text(rows[k], 8, y, CW_SC, uiCol(UIC_DIM)); continue; }
            float x = 8;
            if (k == 0) {
                char pre[32]; snprintf(pre, sizeof(pre), "%.12s:", l->name);
                text(pre, 8, y, CW_SC, l->color);
                x += nw;
            }
            text(rows[k], x, y, CW_SC, uiCol(UIC_TEXT));
        }
    }
    if (!chatN) { uiIcon(UI_IC_CHAT, 120, CW_LOG_Y + 56, 2.0f, 0.5f); textC("No messages yet", 136, CW_LOG_Y + 94, 0.44f, uiCol(UIC_DIM)); }
    // scroll arrows (only when there's more)
    bool up = chatScroll < maxScroll, dn = chatScroll > 0;
    pageButton(CW_ARROW_X, CW_LOG_Y + 6, 18, 22, "^", -1, false, up);
    pageButton(CW_ARROW_X, CW_LOG_Y + CW_LOG_H - 28, 18, 22, "v", -1, false, dn);
    if (maxScroll > 0) {                               // where you are in the log
        float track = CW_LOG_H - 64, th = track * visRows / total;
        if (th < 6) th = 6;
        float ty = CW_LOG_Y + 32 + (track - th) * (maxScroll - chatScroll) / maxScroll;
        rect(CW_ARROW_X + 8, CW_LOG_Y + 32, 2, track, uiFade(uiCol(UIC_OFF), 0.6f));
        rect(CW_ARROW_X + 7, ty, 4, th, uiCol(UIC_GLOW));
    }

    // who's typing right now
    char who[64] = "";
    int typers = 0;
    for (int i = 0; i < COOP_MATES; i++)
        if (mates[i].used && mates[i].away == AWAY_TYPING) {
            if (typers++ == 0) snprintf(who, sizeof(who), "%.12s is typing...", mates[i].name);
            else snprintf(who, sizeof(who), "%d players are typing...", typers);
        }

    // the one button: type a message on the 3DS keyboard
    if (typers) uiTextFit(UI_LEFT, 10, CW_LOG_Y + CW_LOG_H - 15, 0.36f, 230, uiCol(UIC_GLOW), "%s", who);
    pageButton(6, TW_BTN_Y, 260, TW_BTN_H + 3, "Type a message", UI_IC_CHAT, false, true);
}

static bool chatTouch(touchPosition t, bool down) {
    if (!down) return true;
    if (t.py < 20 && t.px >= MENU_BTN_X && t.px < MENU_BTN_X + MENU_BTN_W) { chatOpen = false; mhcSfx(1); return true; }
    if (t.px >= CW_ARROW_X - 4 && t.px < CW_ARROW_X + 22) {
        if (t.py >= CW_LOG_Y + 2 && t.py < CW_LOG_Y + 32) { chatScroll += 3; mhcSfx(0); return true; }     // older (clamped when drawn)
        if (t.py >= CW_LOG_Y + CW_LOG_H - 32 && t.py < CW_LOG_Y + CW_LOG_H) {
            chatScroll = chatScroll > 3 ? chatScroll - 3 : 0; mhcSfx(0); return true;
        }
    }
    if (t.py >= TW_BTN_Y && t.py < TW_BTN_Y + TW_BTN_H && t.px >= 6 && t.px < 266) {
        chatWantType = true;                               // opens at the start of the next frame
        mhcSfx(1);
    }
    return true;
}

void coopDrawPage(void) {
    if (!coopActive()) return;
    if (chatOpen) { drawChatWindow(); return; }
    if (trOn && trWindow) { drawTradeWindow(); return; }
    char buf[64];
    // header: the team, or a vote that's going on
    pageHead();
    const char* status = NULL;
    if (myReady || anyMate(mateReady)) {
        if (myReady) snprintf(buf, sizeof(buf), "Rebirth: waiting for %s", coopNames(COOP_NAMES_NOT_READY));
        else snprintf(buf, sizeof(buf), "Ready to rebirth: %s", coopNames(COOP_NAMES_READY));
        status = buf;
    } else if (myBossVote || anyMate(mateGong)) {
        if (myBossVote) snprintf(buf, sizeof(buf), "Gong: waiting for %s", coopNames(COOP_NAMES_NOT_GONG));
        else snprintf(buf, sizeof(buf), "Rang the gong: %s", coopNames(COOP_NAMES_GONG));
        status = buf;
    } else if (!floorValid) status = "Getting the floor...";
    if (status) uiTextFit(UI_LEFT, 6, 4, 0.40f, CHAT_BTN_X - 10, rgb(255, 190, 226), "%s", status);
    else {
        snprintf(buf, sizeof(buf), "%d players, x%d health", playersInGame(), hpMult);
        uiTextFit(UI_LEFT, 6, 4, 0.42f, CHAT_BTN_X - 10, uiCol(UIC_TEXT), "%s", buf);
    }
    pageButton(CHAT_BTN_X, 2, CHAT_BTN_W, 17, "Chat", -1, chatUnread > 0 && (frame / 20) % 2, true);
    chatBadge(CHAT_BTN_X + CHAT_BTN_W - 3, 0);
    pageButton(MENU_BTN_X, 2, MENU_BTN_W, 17, "Co-op menu", -1, false, true);

    // pick: keep it on a player who's still here (first teammate by default)
    if (pickSlot >= 0 && !mates[pickSlot].used) pickSlot = -2;
    if (pickSlot == -2) {
        pickSlot = -1;
        for (int i = 0; i < COOP_MATES; i++) if (mates[i].used) { pickSlot = i; break; }
    }

    // the players, in color order (host first): same order and colors on every 3DS
    int used = 0, cap = 0;
    mhcPack(&used, &cap);
    int row = 0;
    for (int i = 0; i < COOP_MATES; i++) cardRowOfSlot[i] = -1;
    for (int c = 0; c < NUM_PCOL && row < COOP_MAX_PLAYERS; c++) {          // rows first (the trade mark needs them)
        if ((host ? PCOL_BLUE : myColor) == c) myCardRow = row++;
        for (int i = 0; i < COOP_MATES && row < COOP_MAX_PLAYERS; i++)
            if (mates[i].used && mates[i].color == c) cardRowOfSlot[i] = row++;
    }
    {
        int look[4] = { 0 };
        mhcGetLook(look);
        const char* vote = myReady ? "Ready to rebirth" : myBossVote ? "Rang the Boss Gong" : NULL;
        playerCard(myCardRow, pickSlot == -1, netLocalName(), host ? " (host)" : " (You)", coopMyColor(),
                   placeText(myScene, myAnim, myZ, true), vote, used, cap, netLinkQuality(), look);
    }
    for (int i = 0; i < COOP_MATES; i++) {
        const Mate* m = &mates[i];
        if (cardRowOfSlot[i] < 0) continue;
        const char* vote = m->ready ? "Ready to rebirth" : m->bossVote ? "Rang the Boss Gong" : m->away == AWAY_TYPING ? "Typing a chat message..." : m->away ? "In the HOME Menu" : NULL;
        playerCard(cardRowOfSlot[i], pickSlot == i, m->name, m->id == NET_HOST_ID ? " (host)" : NULL, coopMateColor(i),
                   placeText(m->scene, m->anim, m->pZ, m->poseSeen), vote, m->packUsed, m->packCap, mateSignal(m), m->look);
    }

    drawInfoPanel();
    drawTradePanel();
}

// Held touches repeat the trade window's + / - (after a short wait)
static int  holdFrames;
static bool pageTouchWindow(touchPosition t, bool down) {
    int list[TRADE_ORES + COOP_PETS];
    int n = giveList(list);
    for (int r = 0; r < TW_ROWS; r++) {
        int i = trScroll * TW_ROWS + r;
        if (i >= n) break;
        float y = TW_LIST_Y + r * TW_ROW_H;
        if (t.py < y || t.py >= y + 14 || t.px >= TW_PLUS_X + TW_PM_W) continue;
        int d = (t.px >= TW_MINUS_X && t.px < TW_MINUS_X + TW_PM_W) ? -1 : (t.px >= TW_PLUS_X) ? 1 : 0;
        int e = list[i];
        if (e < 0) {                                                  // a pet: on or off the table
            if (!down) return true;
            int p = -1 - e;
            bool on = d ? d > 0 : !(trMinePets & (1 << p));
            if (tradeTogglePet(p, on)) mhcSfx(0);
            return true;
        }
        if (!d) {                                                     // tap the ore: all of it / none
            if (down && tradeAdjust(e, trMine[e] ? -trMine[e] : mhcInvCount(e))) mhcSfx(0);
            return true;
        }
        int f = down ? 0 : holdFrames;
        if (down || (f > 18 && f % 3 == 0)) {
            int step = f > 90 ? 10 : 1;                                // hold longer: 10 at a time
            if (tradeAdjust(e, d * step)) mhcSfx(0);
        }
        return true;
    }
    if (!down) return true;
    if (t.py >= 26 && t.py < 40 && t.px >= 98 && t.px < 114 && trScroll > 0) { trScroll--; mhcSfx(0); return true; }
    if (t.py >= 26 && t.py < 40 && t.px >= 116 && t.px < 132 && (trScroll + 1) * TW_ROWS < n) { trScroll++; mhcSfx(0); return true; }
    if (t.py < 20 && t.px >= MENU_BTN_X && t.px < MENU_BTN_X + MENU_BTN_W) { tradeCancel(); return true; }
    if (t.py >= TW_BTN_Y && t.py < TW_BTN_Y + TW_BTN_H) {
        if (t.px >= TW_BACK_X && t.px < TW_BACK_X + TW_BACK_W) { trWindow = false; mhcSfx(1); return true; }
        if (t.px >= TW_OK_X && t.px < TW_OK_X + TW_OK_W) { tradeAccept(); return true; }
    }
    return true;                                                       // the window takes every touch on the page
}

bool coopTouchPage(touchPosition t) {
    if (!coopActive() || t.px >= PAGE_W) return false;
    bool down = (hidKeysDown() & KEY_TOUCH) != 0;
    holdFrames = down ? 0 : holdFrames + 1;
    if (chatOpen) return chatTouch(t, down);
    if (trOn && trWindow) return pageTouchWindow(t, down);
    if (!down) return true;
    if (t.px >= CHAT_BTN_X && t.px < CHAT_BTN_X + CHAT_BTN_W && t.py < 20) { chatOpen = true; chatScroll = 0; mhcSfx(1); return true; }
    if (t.px >= MENU_BTN_X && t.px < MENU_BTN_X + MENU_BTN_W && t.py < 20) { coopOpenLobby(); return true; }
    if (t.py >= CARD_Y0 && t.py < PANEL_Y - 2) {                       // tap a card: pick that player
        int row = (t.py - CARD_Y0) / (CARD_H + CARD_GAP);
        if (row == myCardRow) { pickSlot = -1; mhcSfx(0); return true; }
        for (int i = 0; i < COOP_MATES; i++)
            if (cardRowOfSlot[i] == row && mates[i].used) { pickSlot = i; mhcSfx(0); return true; }
        return true;
    }
    if (t.px >= TRP_X + 4 && t.px < TRP_X + TRP_W - 4) {               // trade panel buttons
        if (t.py >= TRP_BTN_Y && t.py < TRP_BTN_Y + TRP_BTN_H) {
            if (trOn) { trWindow = true; trNew = false; mhcSfx(1); }
            else if (pickSlot >= 0 && mates[pickSlot].used) tradeOpen(&mates[pickSlot]);
            return true;
        }
        if (trOn && t.py >= TRP_CAN_Y && t.py < TRP_CAN_Y + 16) { tradeCancel(); return true; }
    }
    return true;
}

// The Co-op tab wants a look: a teammate wants to trade or accepted, or voted for something you haven't
bool coopPageAlert(void) {
    if (!coopActive()) return false;
    bool theyOk = trOn && trTheirReady && !trMyReady && trTheirReadyRev == trTheirRev && trTheirReadySeen == trMyRev;
    return trNew || theyOk || chatUnread > 0 || (!myReady && anyMate(mateReady)) || (!myBossVote && anyMate(mateGong));
}
