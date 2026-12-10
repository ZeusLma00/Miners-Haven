// Miner's Haven 3D - co-op mining for 2 to 4 players. See coop.h for the rules.
#include "coop.h"
#include "net.h"
#include "font.h"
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
#define LINK_MAX           100
#define LINK_PER_BREAK     1       // every block anyone breaks
#define LINK_PER_TANDEM    3       // every Tandem Strike
#define LINK_PER_CLEAR     10      // every floor cleared together
#define RUSH_FRAMES        (60 * 15)   // Haven Rush: 15 seconds...
#define RUSH_DMG_MULT      2           // ...of double damage and bonus ore for everyone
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
    M_PING, M_EMOTE, M_RUSH, M_REBIRTH_GO, M_BYE,
    M_BOSS_CLOCK, M_BOSS_FAIL, M_BOSS_VOTE,
    M_LEFT,                                  // host -> everyone: this player's link is gone
    M_COLORS                                 // host -> everyone: each player's tag color (fixed per player, same on every 3DS)
};

typedef struct {
    u8   ver, hpMult, rebirths, cave;
    u16  floor;
    s8   look[4];
    char name[24];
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

typedef struct { float x, z, yaw; u8 anim; s8 aimX, aimY; u8 scene; } MsgPose;

typedef struct {
    u32 tapFrac;
    u16 used, cap;
    u8  eligible, ready, rebirths, cart;   // cart: Mine Cart byte (COOP_CART_*, coop.h)
    s8  look[4];
    u8  bossVote, pad[3];
} MsgStatus;

typedef struct { s8 cx, cy; u8 kind; } MsgPing;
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
static int    floorLoads;
static bool   startTaken;                  // main.c picked up the start (loads the co-op save first)
static bool   sessionEnded;                // a co-op game ended: main.c goes back to the title

// teammates (a slot keeps its player for the whole game)
typedef struct {
    bool  used;
    u8    id;                              // net player id (1 = host)
    char  name[24];
    int   look[4];
    int   rebirths;
    float pX, pZ, pYaw, tX, tZ, tYaw;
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
} Mate;
static Mate   mates[COOP_MATES];
static int    mateTrips;                   // every teammate auto-sell added up (the shared cart's trips)

// local
static float  myX, myZ, myYaw;
static int    myAnim, myScene, myAimX = -1, myAimY = -1;
static bool   myReady;
static int    myReadyAge;
static bool   rebirthBypass, rebirthGoSent;
static int    rebirthGoAge;
static bool   myBossVote;                  // the Boss Gong: everyone rings it to fight the boss again
static int    bossVoteAge, bossReqAge;
static void   tryBossRetry(void);
static void   tryRebirthGo(void);

// co-op extras
static int    link;                       // 0-100
static bool   linkAnnounced;
static int    rushFrames;
static bool   tandemTold;

typedef struct { int cx, cy, kind, age; int who; bool used; } Ping;   // who: -1 = you, else a mate slot
static Ping   pings[COOP_PING_MAX];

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

static void addLink(int n) {
    if (rushFrames > 0) return;               // the meter rests during a Rush
    link += n;
    if (link > LINK_MAX) link = LINK_MAX;
    if (link >= LINK_MAX && !linkAnnounced) {
        linkAnnounced = true;
        mhcToast("LINK FULL! L + X for HAVEN RUSH");
        mhcSfx(2);
    }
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
    s.bossVote = myBossVote;
    int look[4];
    mhcGetLook(look);
    for (int i = 0; i < 4; i++) s.look[i] = (s8)look[i];
    netSend(M_STATUS, &s, sizeof(s), false);
}

static void sendFloor(void) {
    static CoopFloor f;                       // ~1 KB, keep it off the stack
    memset(&f, 0, sizeof(f));
    mhcFillFloor(&f);
    f.floorId = floorId;
    f.hpMult = (u8)hpMult;
    memcpy(f.frac, frac, sizeof(frac));
    f.bossFrac = bossFrac;
    mhcBossClockGet(&f.bossClockOn, &f.bossClockLeft, &f.bossBackFloor);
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

static void queueHit(int cx, int cy, int flags, u32 f) {
    if (outHits.n >= HIT_BATCH) {             // a big frame: send what we have now
        outHits.floorId = floorId;
        netSend(M_HITS, &outHits, (u16)(4 + outHits.n * sizeof(HitEntry)), true);
        outHits.n = 0;
    }
    HitEntry* e = &outHits.e[outHits.n++];
    e->cx = (u8)cx; e->cy = (u8)cy; e->flags = (u8)flags; e->pad = 0; e->frac = f;
}

static void flushHits(void) {
    if (outHits.n == 0) return;
    outHits.floorId = floorId;
    netSend(M_HITS, &outHits, (u16)(4 + outHits.n * sizeof(HitEntry)), true);
    outHits.n = 0;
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

static void resetShared(void) {
    memset(mates, 0, sizeof(mates));
    mateTrips = 0;
    myReady = false;
    rebirthGoSent = false;
    link = 0; linkAnnounced = false; rushFrames = 0; tandemTold = false;
    memset(pings, 0, sizeof(pings));
    floorValid = false;
    outHits.n = 0;
    myBossVote = false;
    myColor = 0; colTabN = 0;                  // host: blue; a guest learns its color from the host (M_COLORS)
}

static void beginPlaying(void) {
    phase = CP_PLAYING;
    lobbyOpen = false;
    link = 0; linkAnnounced = false; rushFrames = 0;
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
        mhcSoloSave();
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
    bool wasHost = host;
    if (netState() == NET_CONNECTED) {
        netSend(M_BYE, NULL, 0, false);
        netPump();                            // try to get the goodbye out
    }
    netStop();
    phase = CP_OFF;                           // coopActive() is false from here on
    if (wasPlaying) {
        if (wasHost) {
            if (floorScaled) mhcScaleFloorHp(1, hpMult);
        } else {
            mhcSoloRestore();
        }
    }
    floorScaled = false;
    resetShared();
    if (why) showMessage("Co-op ended", why);
    else lobbyOpen = false;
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
    m->used = false;
    if (host && !told) {                      // tell the others
        MsgLeft l = { id };
        netSend(M_LEFT, &l, sizeof(l), true);
    }
    if (phase == CP_PLAYING) {
        if (host && mateCount() == 0) { endSession("Everyone else left the game. Your co-op game is saved."); return; }
        toastf("%s left co-op", name);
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

// Everyone ready, everyone eligible, everyone in the Rebirth Room: you all rebirth together
static void tryRebirthGo(void) {
    if (phase != CP_PLAYING || !myReady || rebirthGoSent || mateCount() == 0) return;
    if (!allMates(mateReady) || anyMate(mateNotEligible)) return;
    if (myScene != ROOM_SCENE || anyMate(mateOutOfRoom)) return;   // everyone must be in the Rebirth Room
    if (!mhcRebirthEligible(NULL, 0)) { myReady = false; return; }
    rebirthGoSent = true;                     // also "done": the others' GOs that cross ours are ignored
    rebirthGoAge = 0;
    netSend(M_REBIRTH_GO, NULL, 0, true);
    myReady = false;
    rebirthBypass = true;
    mhcStartRebirth();
    rebirthBypass = false;
}

static void applyRemoteHit(const HitEntry* e) {
    if (e->cx == HIT_BOSS) {
        if (!mhcBossActive() || bossFrac == 0) return;
        if (e->flags & HF_BREAK) { bossFrac = 0; }
        else {
            bossFrac = bossFrac > e->frac ? bossFrac - e->frac : 0;
            if (!(e->flags & HF_QUIET)) { mateBossHitAt = frame; if (host) mhcBossClockStart(); }   // their swing starts the clock too
            if (e->flags & HF_TANDEM) addLink(LINK_PER_TANDEM);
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
        if (e->flags & HF_TANDEM) { tandemFx[cy][cx] = TANDEM_FLASH; addLink(LINK_PER_TANDEM); }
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

static void onMessage(u8 from, u8 type, const void* data, u16 len) {
    bool fromHost = from == NET_HOST_ID;
    Mate* m = findMate(from);
    if (m) m->heardAt = frame;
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
        floorId = f->floorId;
        hpMult = f->hpMult ? f->hpMult : hpMult;
        memcpy(frac, f->frac, sizeof(frac));
        bossFrac = f->bossFrac;
        loadingFloor = true;
        mhcLoadFloor(f);
        loadingFloor = false;
        mhcBossSync(f->bossClockOn != 0, f->bossClockLeft, f->bossBackFloor);
        memset(myHitAt, 0, sizeof(myHitAt));
        memset(mateHitAt, 0, sizeof(mateHitAt));
        memset(tandemFx, 0, sizeof(tandemFx));
        memset(pings, 0, sizeof(pings));
        outHits.n = 0;
        floorValid = true;
        floorLoads++;
        break;
    }
    case M_REQFLOOR:
        if (host && phase == CP_PLAYING) sendFloor();
        break;
    case M_HITS: {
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
        m->tX = p->x; m->tZ = p->z; m->tYaw = p->yaw;
        if (!m->poseSeen || m->scene != p->scene) { m->pX = m->tX; m->pZ = m->tZ; m->pYaw = m->tYaw; m->poseSeen = true; }
        m->anim = p->anim; m->scene = p->scene; m->aimX = p->aimX; m->aimY = p->aimY;
        break;
    }
    case M_STATUS: {
        if (len < sizeof(MsgStatus) || !m) return;
        const MsgStatus* s = data;
        m->tap = s->tapFrac;
        m->packUsed = s->used; m->packCap = s->cap;
        m->cart = s->cart;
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
        mhcSfx(0);
        break;
    }
    case M_RUSH:
        if (rushFrames == 0 && phase == CP_PLAYING) {
            rushFrames = RUSH_FRAMES;
            link = 0; linkAnnounced = false;
            toastf("%s started a HAVEN RUSH! x2 damage + bonus ore", m ? m->name : "A teammate");
            mhcSfx(4);
        }
        break;
    case M_REBIRTH_GO:
        if (phase != CP_PLAYING || rebirthGoSent) break;   // we already went (several GOs can cross)
        rebirthGoSent = true;
        rebirthGoAge = 0;
        if (mhcRebirthEligible(NULL, 0)) {
            myReady = false;
            rebirthBypass = true;
            mhcStartRebirth();
            rebirthBypass = false;
        }
        break;
    case M_BYE:
        if (fromHost && !host) endSession("The host closed the game.");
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
void coopLeave(void) { if (phase == CP_PLAYING) endSession("You left co-op. Your co-op game is saved."); }
bool coopIsHost(void)  { return phase == CP_PLAYING && host; }
bool coopIsGuest(void) { return phase == CP_PLAYING && !host; }
int  coopPlayerCount(void) { return phase == CP_PLAYING ? playersInGame() : 1; }
int  coopScale(void) { return phase == CP_PLAYING ? hpMult : 1; }
int  coopHpMult(void) { return coopScale(); }
bool coopLobbyOpen(void) { return lobbyOpen; }
int  coopLinkMeter(void) { return link; }
int  coopFloorLoads(void) { return floorLoads; }
int  coopRushFrames(void) { return rushFrames; }
bool coopRushActive(void) { return phase == CP_PLAYING && rushFrames > 0; }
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

void coopSetLocalPose(float x, float z, float yaw, int anim) { myX = x; myZ = z; myYaw = yaw; myAnim = anim; }
void coopSetLocalAim(int cx, int cy) { myAimX = cx; myAimY = cy; }
void coopSetLocalScene(int scene) { myScene = scene; }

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

static void startRush(void) {
    if (link < LINK_MAX || rushFrames > 0) { mhcSfx(3); return; }
    rushFrames = RUSH_FRAMES;
    link = 0; linkAnnounced = false;
    netSend(M_RUSH, NULL, 0, true);
    mhcToast("HAVEN RUSH! x2 damage + bonus ore for 15s");
    mhcSfx(4);
}

// ---------------------------------------------------------------------------
//  Lobby input
// ---------------------------------------------------------------------------
typedef struct { int x, y, w, h; const char* label; } Btn;

static int lobbyButtons(Btn* b) {
    int n = 0;
    switch (phase) {
    case CP_MENU:
        b[n++] = (Btn){ 40, 92, 240, 30, "Host a game" };
        b[n++] = (Btn){ 40, 128, 240, 30, "Join a game" };
        b[n++] = (Btn){ 110, 200, 100, 26, "Back" };
        break;
    case CP_HOSTING: case CP_HANDSHAKE: case CP_JOIN_PENDING: case CP_SCAN_PENDING:
        b[n++] = (Btn){ 110, 200, 100, 26, "Cancel" };
        break;
    case CP_JOINLIST:
        for (int i = 0; i < hostN && i < 4; i++) b[n++] = (Btn){ 20, 52 + i * 34, 280, 30, "" };
        b[n++] = (Btn){ 40, 200, 110, 26, "Refresh" };
        b[n++] = (Btn){ 170, 200, 110, 26, "Back" };
        break;
    case CP_READY:
        if (host) b[n++] = (Btn){ 40, 160, 240, 32, "Start mining!" };
        b[n++] = (Btn){ 110, 200, 100, 26, "Leave" };
        break;
    case CP_PLAYING:
        b[n++] = (Btn){ 40, 150, 240, 30, "Keep mining" };
        b[n++] = (Btn){ 40, 190, 240, 30, "Leave co-op" };
        break;
    case CP_MESSAGE:
        b[n++] = (Btn){ 110, 190, 100, 30, "OK" };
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
        if (i == 0) {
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
            if (linkedNotIntroduced() > 0 || mateCount() == 0) { mhcSfx(3); return; }   // someone is still connecting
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
        else endSession("You left co-op. Your own world and floor are back.");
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
//  Per frame
// ---------------------------------------------------------------------------
void coopTick(void) {
    frame++;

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
                sendHello();
            } else {
                netStop();
                showMessage("Can't join", "The game is full, already mining or out of range.");
            }
        }
    }

    netSetHandler(onMessage);
    if (host) netSetPeerHandler(onPeer);
    netPump();
    NetState ns = netState();

    if ((phase == CP_HANDSHAKE || phase == CP_READY || phase == CP_STARTING || phase == CP_PLAYING) && ns == NET_LOST) {
        if (phase == CP_PLAYING) endSession(host ? "Lost the wireless link." : "Lost the wireless link to the host.");
        else endSession("The connection dropped.");
    }
    if (host && phase == CP_STARTING && mateCount() == 0) endSession("Everyone else left before the game started.");

    if (lobbyOpen) lobbyInput();
    if (phase != CP_PLAYING) return;

    // ---- playing ----
    if (rushFrames > 0) rushFrames--;
    for (int y = 0; y < COOP_ROWS; y++)
        for (int x = 0; x < COOP_COLS; x++) if (tandemFx[y][x]) tandemFx[y][x]--;
    for (int i = 0; i < COOP_PING_MAX; i++)
        if (pings[i].used && ++pings[i].age >= PING_FRAMES) pings[i].used = false;
    if (rebirthGoSent && ++rebirthGoAge > 300) { rebirthGoSent = false; rebirthGoAge = 0; }
    if (myReady && myScene != ROOM_SCENE) { myReady = false; sendStatus(); }   // leaving the room takes back your vote
    if (myReady && ++myReadyAge > READY_TIMEOUT) { myReady = false; mhcToast("Rebirth vote timed out"); }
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
        if (!m->poseSeen) continue;
        m->pX += (m->tX - m->pX) * 0.35f;
        m->pZ += (m->tZ - m->pZ) * 0.35f;
        float d = m->tYaw - m->pYaw;
        while (d > 3.14159265f) d -= 6.2831853f;
        while (d < -3.14159265f) d += 6.2831853f;
        m->pYaw += d * 0.35f;
    }

    // quick-chat: L + D-pad, Haven Rush: L + X (L alone is sprint in the 3D view)
    if (!lobbyOpen) {
        u32 down = hidKeysDown(), held = hidKeysHeld();
        if (held & KEY_L) {
            if (down & KEY_DUP)    sendPing();
            if (down & KEY_DLEFT)  sendEmote(1);
            if (down & KEY_DRIGHT) sendEmote(2);
            if (down & KEY_DDOWN)  sendEmote(3);
            if (down & KEY_X)      startRush();
        }
    }

    flushHits();
    if (frame % POSE_EVERY == 0) {
        MsgPose p = { myX, myZ, myYaw, (u8)myAnim, (s8)myAimX, (s8)myAimY, (u8)myScene };
        netSend(M_POSE, &p, sizeof(p), false);
    }
    if (frame % STATUS_EVERY == 0) sendStatus();
}

void coopExit(void) {
    if (phase != CP_OFF && phase != CP_MESSAGE && phase != CP_MENU) endSession(NULL);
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
    if (!floorValid) { *dmg = 0; return; }           // the host's floor hasn't arrived yet
    long long d = *dmg;
    int flags = quiet ? HF_QUIET : 0;
    if (!quiet && mateHitAt[cy][cx] && frame - mateHitAt[cy][cx] <= TANDEM_WINDOW) {
        d *= TANDEM_MULT;
        flags |= HF_TANDEM;
        tandemFx[cy][cx] = TANDEM_FLASH;
        addLink(LINK_PER_TANDEM);
        if (!tandemTold) { tandemTold = true; mhcToast("TANDEM STRIKE! x2 damage"); }
    }
    if (rushFrames > 0) d *= RUSH_DMG_MULT;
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
    if (!floorValid) { *dmg = 0; return; }
    long long d = *dmg;
    int flags = quiet ? HF_QUIET : 0;
    if (!quiet && mateBossHitAt && frame - mateBossHitAt <= TANDEM_WINDOW) {
        d *= TANDEM_MULT;
        flags |= HF_TANDEM;
        addLink(LINK_PER_TANDEM);
        if (!tandemTold) { tandemTold = true; mhcToast("TANDEM STRIKE! x2 damage"); }
    }
    if (rushFrames > 0) d *= RUSH_DMG_MULT;
    u32 f = fracOfDamage(d, mhcBossMaxHp());
    u32 tap = bestMateTap();
    if (!quiet && tap > 0) {
        // boss health = 120 blocks, so scale the buddy floor down to match
        u32 minF = (u32)((unsigned long long)tap * BUDDY_MIN_PCT / 100 / 120);
        if (f < minF) f = minF;
    }
    if (!quiet) myBossHitAt = frame;
    bossFrac = bossFrac > f ? bossFrac - f : 0;
    mhcSetBossHp(bossFrac);
    queueHit(HIT_BOSS, HIT_BOSS, flags, f);
    *dmg = d;
}

void coopOnBreak(int cx, int cy) {
    if (!coopActive() || !inField(cx, cy)) return;
    addLink(LINK_PER_BREAK);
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
    netSend(M_NEXT, NULL, 0, true);
    return true;
}

void coopOnFloorCleared(void) {
    if (!coopActive()) return;
    addLink(LINK_PER_CLEAR);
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
    myReady = true;
    myReadyAge = 0;
    sendStatus();
    if (allMates(mateReady)) tryRebirthGo();
    else toastf("Ready! Waiting for %s", coopNames(COOP_NAMES_NOT_READY));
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
    if (!coopActive() || host || !floorValid || bossReqAge > 0) return;
    bossReqAge = 30;                                  // asked every half second at most
    MsgBossClock c;
    memset(&c, 0, sizeof(c));
    c.floorId = floorId;
    c.on = 1;
    netSend(M_BOSS_CLOCK, &c, sizeof(c), true);
}

bool coopBlockCaveSwitch(void) {
    if (!coopActive() || host) return false;
    toastf("In co-op, the host (%s) picks the world", coopNames(COOP_NAMES_HOST));
    mhcSfx(3);
    return true;
}

// ---------------------------------------------------------------------------
//  Drawing
// ---------------------------------------------------------------------------
static u32 rgb(int r, int g, int b) { return C2D_Color32(r, g, b, 255); }
static u32 rgba(int r, int g, int b, int a) { return C2D_Color32(r, g, b, a); }
// Depth 0, like every other 2D helper and the font. On the title screen citro2d's own depth test
// (GEQUAL) is still on, so rects at 0.5 hid all the text drawn on top of them (font = depth 0).
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.0f, w, h, c); }

static void text(const char* s, float x, float y, float sc, u32 c) { fontDraw(s, x, y, sc, c); }
static void textC(const char* s, float cx, float y, float sc, u32 c) { fontDraw(s, cx - fontWidthC(s, sc, c) / 2, y, sc, c); }

// wood + brass panels, same look as the Shop menu
#define WOOD_DARK  rgb(46, 29, 18)
#define WOOD       rgb(90, 58, 34)
#define WOOD_LIGHT rgb(122, 82, 48)
#define BRASS      rgb(217, 164, 65)
#define CREAM      rgb(244, 227, 193)
#define DIM        rgb(190, 165, 130)
#define GREEN      rgb(120, 220, 120)
#define RED        rgb(235, 110, 90)
#define CYAN       rgb(120, 220, 255)

static void panel(float x, float y, float w, float h) {
    rect(x, y, w, h, WOOD_DARK);
    rect(x + 2, y + 2, w - 4, h - 4, WOOD);
    for (float yy = y + 9; yy < y + h - 4; yy += 11) rect(x + 3, yy, w - 6, 1, rgba(46, 29, 18, 90));   // planks
    rect(x + 2, y + 2, w - 4, 1, WOOD_LIGHT);
    // brass corner studs
    rect(x + 4, y + 4, 3, 3, BRASS); rect(x + w - 7, y + 4, 3, 3, BRASS);
    rect(x + 4, y + h - 7, 3, 3, BRASS); rect(x + w - 7, y + h - 7, 3, 3, BRASS);
}

static void button(const Btn* b, bool hot, const char* label) {
    rect(b->x, b->y, b->w, b->h, hot ? BRASS : WOOD_DARK);
    rect(b->x + 2, b->y + 2, b->w - 4, b->h - 4, hot ? rgb(150, 100, 52) : WOOD_LIGHT);
    rect(b->x + 2, b->y + 2, b->w - 4, 2, hot ? rgb(240, 200, 110) : rgb(140, 98, 60));
    float sc = b->h >= 30 ? 0.5f : 0.45f;
    textC(label, b->x + b->w / 2.0f, b->y + (b->h - 14 * sc / 0.5f) / 2.0f, sc, hot ? rgb(255, 245, 220) : CREAM);
}

static void miniMiner(float x, float y, u32 shirt) {      // tiny miner icon for the lobby header
    rect(x + 2, y, 6, 3, BRASS);                // helmet
    rect(x + 4, y - 1, 2, 1, rgb(255, 240, 150));
    rect(x + 2, y + 3, 6, 4, rgb(240, 200, 160));
    rect(x + 1, y + 7, 8, 6, shirt);
    rect(x + 2, y + 13, 2, 3, rgb(60, 40, 30)); rect(x + 6, y + 13, 2, 3, rgb(60, 40, 30));
}

static void dots(char* out, const char* base) {
    int n = (frame / 20) % 4;
    snprintf(out, 48, "%s%.*s", base, n, "...");
}

// One line of the lobby's player list (name NULL = an open slot)
static void rosterRow(int row, const char* name, const char* tag, u32 color, int rebirths) {
    float y = 64 + row * 20;
    rect(36, y, 248, 18, name ? WOOD_DARK : rgba(46, 29, 18, 120));
    if (!name) { textC("- open -", 160, y + 3, 0.34f, rgba(190, 165, 130, 140)); return; }
    rect(42, y + 5, 8, 8, color);
    char buf[48];
    snprintf(buf, sizeof(buf), "%.20s%s", name, tag ? tag : "");
    text(buf, 56, y + 2, 0.4f, CREAM);
    snprintf(buf, sizeof(buf), "Rebirths %d", rebirths);
    text(buf, 278 - fontWidth(buf, 0.34f), y + 3, 0.34f, DIM);
}

void coopDrawLobby(void) {
    rect(0, 0, 320, 240, rgb(24, 16, 10));
    panel(6, 6, 308, 228);
    // header
    miniMiner(98, 14, pcolU32(PCOL_BLUE));                // the four player colors: blue (host), red, green, purple
    miniMiner(118, 14, pcolU32(PCOL_RED));
    miniMiner(192, 14, pcolU32(PCOL_GREEN));
    miniMiner(212, 14, pcolU32(PCOL_PURPLE));
    float bob = sinf(frame * 0.15f) * 2.0f;
    rect(150, 18 + bob, 20, 2, rgb(200, 200, 210));       // a little swinging pickaxe between them
    rect(158, 14 + bob, 4, 10, rgb(130, 90, 50));
    textC("CO-OP MINING", 160, 34, 0.6f, BRASS);

    char buf[96];
    Btn b[8];
    int n = lobbyButtons(b);
    if (sel >= n) sel = n - 1;

    switch (phase) {
    case CP_MENU:
        textC("2 to 4 3DS systems, local wireless", 160, 56, 0.42f, CREAM);
        textC("Mine the same floor together. Hit a block", 160, 70, 0.38f, DIM);
        textC("at the same time for a TANDEM STRIKE!", 160, 80, 0.38f, DIM);
        textC("Difficulty scales with the number of players:", 160, 168, 0.38f, CREAM);
        snprintf(buf, sizeof(buf), "2 players = x%d health ... %d players = x%d", COOP_SCALE_FOR(2), COOP_MAX_PLAYERS, COOP_SCALE_FOR(COOP_MAX_PLAYERS));
        textC(buf, 160, 180, 0.36f, DIM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    case CP_HOSTING:
        dots(buf, "Waiting for players");
        textC(buf, 160, 70, 0.5f, CREAM);
        snprintf(buf, sizeof(buf), "Your game: \"%s\"", netLocalName());
        textC(buf, 160, 96, 0.42f, BRASS);
        textC("On the other 3DS systems (up to 3), open", 160, 122, 0.38f, DIM);
        textC("Co-op and pick \"Join a game\".", 160, 134, 0.38f, DIM);
        snprintf(buf, sizeof(buf), "2-%d players: x2 to x%d health for ores and bosses", COOP_MAX_PLAYERS, COOP_SCALE_FOR(COOP_MAX_PLAYERS));
        textC(buf, 160, 160, 0.4f, CREAM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    case CP_SCAN_PENDING:
        dots(buf, "Looking for games");
        textC(buf, 160, 100, 0.5f, CREAM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    case CP_JOIN_PENDING:
        snprintf(buf, sizeof(buf), "Joining %s...", hosts[joinIdx].name);
        textC(buf, 160, 100, 0.5f, CREAM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    case CP_JOINLIST:
        if (hostN == 0) {
            textC("No games found nearby.", 160, 80, 0.5f, CREAM);
            textC("Ask your friend to pick \"Host a game\",", 160, 108, 0.38f, DIM);
            textC("then tap Refresh.", 160, 120, 0.38f, DIM);
        }
        for (int i = 0; i < n; i++) {
            if (i < hostN && i < 4) {
                button(&b[i], i == sel, "");
                text(hosts[i].name, b[i].x + 10, b[i].y + 3, 0.45f, i == sel ? rgb(255, 245, 220) : CREAM);
                snprintf(buf, sizeof(buf), "%s  Floor %d  -  Rebirths %d  -  %d/%d players",
                         mhcCaveName(hosts[i].cave), hosts[i].floor, hosts[i].rebirths,
                         hosts[i].players ? hosts[i].players : 1, hosts[i].maxPlayers ? hosts[i].maxPlayers : COOP_MAX_PLAYERS);
                text(buf, b[i].x + 10, b[i].y + 17, 0.32f, i == sel ? CREAM : DIM);
            } else button(&b[i], i == sel, b[i].label);
        }
        break;
    case CP_HANDSHAKE:
        dots(buf, "Connecting");
        textC(buf, 160, 100, 0.5f, CREAM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    case CP_READY: {
        int players = playersInGame();
        snprintf(buf, sizeof(buf), "Players %d/%d   -   x%d health", players, COOP_MAX_PLAYERS, COOP_SCALE_FOR(players));
        textC(buf, 160, 50, 0.45f, GREEN);
        int row = 0;
        // real names in color order (host first): the host's gets " (host)", your own " (You)"
        for (int c = 0; c < NUM_PCOL; c++) {
            if ((host ? PCOL_BLUE : myColor) == c)
                rosterRow(row++, netLocalName(), host ? " (host)" : " (You)", coopMyColor(), mhcRebirths());
            for (int i = 0; i < COOP_MATES; i++)
                if (mates[i].used && mates[i].color == c)
                    rosterRow(row++, mates[i].name, mates[i].id == NET_HOST_ID ? " (host)" : "", coopMateColor(i), mates[i].rebirths);
        }
        for (; row < COOP_MAX_PLAYERS; row++) rosterRow(row, NULL, NULL, 0, 0);
        if (host) {
            if (linkedNotIntroduced() > 0) { dots(buf, "Someone is connecting"); textC(buf, 160, 146, 0.38f, BRASS); }
            else if (players < COOP_MAX_PLAYERS) textC("More can join until you press Start", 160, 146, 0.36f, DIM);
            else textC("The game is full!", 160, 146, 0.38f, GREEN);
        } else { dots(buf, "Waiting for the host to start"); textC(buf, 160, 146, 0.4f, BRASS); }
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    }
    case CP_PLAYING: {
        snprintf(buf, sizeof(buf), "Mining with %s", coopPartnerName());
        textC(buf, 160, 56, fontWidth(buf, 0.5f) > 290 ? 0.36f : 0.5f, GREEN);
        snprintf(buf, sizeof(buf), "x%d health, %d players  -  Link %d%%  -  Signal %d/3", hpMult, playersInGame(), link, netLinkQuality());
        textC(buf, 160, 76, 0.36f, CREAM);
        textC("L + Up: ping   L + Left: Nice!   L + Right: Thanks!", 160, 96, 0.34f, DIM);
        textC("L + Down: Sell run!   L + X: Haven Rush (Link full)", 160, 107, 0.34f, DIM);
        textC(host ? "You pick the world and floor." : "The host picks the world and floor.", 160, 124, 0.36f, DIM);
        textC("Rebirths and Boss Gong rematches need everyone.", 160, 135, 0.34f, DIM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    }
    case CP_STARTING:
        dots(buf, "Loading your co-op game");
        textC(buf, 160, 100, 0.5f, CREAM);
        break;
    case CP_MESSAGE:
        textC(msgTitle, 160, 70, 0.55f, BRASS);
        textC(msgText, 160, 104, 0.38f, CREAM);
        for (int i = 0; i < n; i++) button(&b[i], i == sel, b[i].label);
        break;
    default: break;
    }
}

void coopDrawLobbyTop(void) {
    rect(100, 70, 200, 100, rgba(0, 0, 0, 150));
    panel(104, 74, 192, 92);
    textC("CO-OP MINING", 200, 90, 0.6f, BRASS);
    textC("Local wireless - 2 to 4 players", 200, 116, 0.4f, CREAM);
    textC("Use the Touch Screen", 200, 136, 0.38f, DIM);
}

// ---------------------------------------------------------------------------
//  The "Co-op" page on the bottom screen's tab rail (x 0-271; main.c draws the rail).
//  Up to 4 player cards in slot-color order (host blue first), then the team panel
//  (Link meter + votes) and the chat panel. The chat panel holds the quick-chat
//  buttons for now; it is where the Chat button goes.
// ---------------------------------------------------------------------------
#define PAGE_W      272
#define CARD_X      2
#define CARD_W      268
#define CARD_Y0     25
#define CARD_H      33
#define CARD_GAP    3
#define TEAM_Y      172
#define TEAM_H      66
#define TEAM_X      2
#define TEAM_W      150
#define CHAT_X      156
#define CHAT_W      114
#define MENU_BTN_X  194
#define MENU_BTN_W  74
static const char* const PAGE_CHAT[4] = { "Ping", "Nice!", "Thx", "Sell" };
static void pageChatRect(int i, int* x, int* y, int* w, int* h) {
    *x = CHAT_X + 4 + (i % 2) * 54; *y = TEAM_Y + 18 + (i / 2) * 23; *w = 52; *h = 21;
}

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
    for (int i = 0; i < 3; i++)
        rect(x + i * 5, y + 10 - (4 + i * 3), 3, 4 + i * 3, i < q ? GREEN : rgb(80, 60, 45));
}
static const char* placeText(int scene, int anim, float z, bool seen) {
    if (scene == ROOM_SCENE) return "In the Rebirth Room";
    if (!seen) return "On the way...";
    if (anim & COOP_ANIM_RIDING) return "Riding the Mine Cart";
    return z < 0 ? "In the cave" : "In town";
}

// One player's card. tag: " (host)" / " (You)" / NULL
static void playerCard(int row, const char* name, const char* tag, u32 color, const char* place,
                       const char* vote, int used, int cap, int signal) {
    float y = CARD_Y0 + row * (CARD_H + CARD_GAP);
    rect(CARD_X, y, CARD_W, CARD_H, rgb(34, 26, 22));
    rect(CARD_X, y, CARD_W, 1, rgb(90, 66, 40));
    rect(CARD_X, y + CARD_H - 2, CARD_W, 2, rgb(14, 10, 8));
    rect(CARD_X, y, 4, CARD_H, color);                          // the player's color, same as their name tag in 3D
    miniMiner(CARD_X + 9, y + 9, color);
    char buf[48];
    snprintf(buf, sizeof(buf), "%.12s", name);
    text(buf, CARD_X + 25, y + 3, 0.42f, CREAM);
    if (tag) text(tag, CARD_X + 27 + fontWidth(buf, 0.42f), y + 5, 0.34f, tag[2] == 'h' ? BRASS : DIM);
    if (vote) text(vote, CARD_X + 25, y + 19, 0.32f, rgb(255, 170, 230));
    else text(place, CARD_X + 25, y + 19, 0.32f, DIM);
    // backpack
    float bx = 160, bw = 78;
    text("BAG", bx, y + 4, 0.3f, DIM);
    if (cap > 0) {
        bool full = used >= cap;
        int fill = (int)(bw * used / cap);
        if (fill > bw) fill = (int)bw;
        rect(bx, y + 15, bw, 6, rgb(60, 40, 28));
        rect(bx, y + 15, fill, 6, full ? RED : BRASS);
        snprintf(buf, sizeof(buf), full ? "FULL" : "%d/%d", used, cap);
        text(buf, bx + bw - fontWidthC(buf, 0.3f, full ? RED : CREAM), y + 4, 0.3f, full ? RED : CREAM);
    } else text("...", bx + bw - 10, y + 4, 0.3f, DIM);
    signalBars(CARD_X + CARD_W - 20, y + 11, signal);
}

void coopDrawPage(void) {
    if (!coopActive()) return;
    char buf[64];
    // header, like the other pages
    rect(0, 0, PAGE_W, 20, rgb(60, 40, 24));
    rect(0, 20, PAGE_W, 2, rgb(200, 150, 60));
    snprintf(buf, sizeof(buf), "Co-op  -  %d players, x%d health", playersInGame(), hpMult);
    text(buf, 5, 4, 0.38f, rgb(255, 255, 255));
    rect(MENU_BTN_X, 2, MENU_BTN_W, 16, WOOD_DARK);
    rect(MENU_BTN_X + 1, 3, MENU_BTN_W - 2, 14, WOOD_LIGHT);
    textC("Co-op menu", MENU_BTN_X + MENU_BTN_W / 2.0f, 4, 0.32f, CREAM);

    // the players, in color order (host first): same order and colors on every 3DS
    int used = 0, cap = 0;
    mhcPack(&used, &cap);
    int row = 0;
    for (int c = 0; c < NUM_PCOL && row < COOP_MAX_PLAYERS; c++) {
        if ((host ? PCOL_BLUE : myColor) == c) {
            const char* vote = myReady ? "Ready to rebirth" : myBossVote ? "Rang the Boss Gong" : NULL;
            playerCard(row++, netLocalName(), host ? " (host)" : " (You)", coopMyColor(),
                       placeText(myScene, myAnim, myZ, true), vote, used, cap, netLinkQuality());
        }
        for (int i = 0; i < COOP_MATES && row < COOP_MAX_PLAYERS; i++) {
            const Mate* m = &mates[i];
            if (!m->used || m->color != c) continue;
            const char* vote = m->ready ? "Ready to rebirth" : m->bossVote ? "Rang the Boss Gong" : NULL;
            playerCard(row++, m->name, m->id == NET_HOST_ID ? " (host)" : NULL, coopMateColor(i),
                       placeText(m->scene, m->anim, m->pZ, m->poseSeen), vote, m->packUsed, m->packCap, mateSignal(m));
        }
    }

    // team panel: the Link meter / Haven Rush, then votes and the floor sync
    rect(TEAM_X, TEAM_Y, TEAM_W, TEAM_H, rgb(34, 26, 22));
    rect(TEAM_X, TEAM_Y, TEAM_W, 2, rgb(200, 150, 60));
    rect(TEAM_X, TEAM_Y + TEAM_H - 2, TEAM_W, 2, rgb(14, 10, 8));
    int mx = TEAM_X + 6, mw = TEAM_W - 12, my = TEAM_Y + 18;
    rect(mx, my, mw, 10, rgb(60, 40, 28));
    if (rushFrames > 0) {
        int w = mw * rushFrames / RUSH_FRAMES;
        rect(mx, my, w, 10, (frame / 4) % 2 ? rgb(255, 210, 90) : rgb(255, 150, 60));
        snprintf(buf, sizeof(buf), "HAVEN RUSH %ds", (rushFrames + 59) / 60);
        text(buf, TEAM_X + 5, TEAM_Y + 4, 0.34f, rgb(255, 220, 120));
    } else {
        rect(mx, my, mw * link / LINK_MAX, 10, link >= LINK_MAX ? ((frame / 8) % 2 ? CYAN : rgb(200, 250, 255)) : rgb(90, 170, 220));
        text(link >= LINK_MAX ? "LINK FULL: tap or L+X" : "TEAM LINK", TEAM_X + 5, TEAM_Y + 4, 0.34f, link >= LINK_MAX ? CYAN : BRASS);
    }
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
    if (status) {
        float sc = fontWidth(status, 0.32f) > TEAM_W - 10 ? 0.28f : 0.32f;
        text(status, TEAM_X + 5, TEAM_Y + 34, sc, rgb(255, 180, 220));
    } else text(host ? "You pick the world and floor" : "The host picks the floor", TEAM_X + 5, TEAM_Y + 34, 0.3f, DIM);
    text("L + D-Pad: quick chat", TEAM_X + 5, TEAM_Y + 48, 0.3f, DIM);

    // chat panel: quick-chat buttons for now (the Chat button goes here)
    rect(CHAT_X, TEAM_Y, CHAT_W, TEAM_H, rgb(34, 26, 22));
    rect(CHAT_X, TEAM_Y, CHAT_W, 2, rgb(200, 150, 60));
    rect(CHAT_X, TEAM_Y + TEAM_H - 2, CHAT_W, 2, rgb(14, 10, 8));
    text("QUICK CHAT", CHAT_X + 5, TEAM_Y + 4, 0.34f, BRASS);
    for (int i = 0; i < 4; i++) {
        int x, y, w, h;
        pageChatRect(i, &x, &y, &w, &h);
        rect(x, y, w, h, WOOD_DARK);
        rect(x + 1, y + 1, w - 2, h - 2, WOOD_LIGHT);
        rect(x + 1, y + 1, w - 2, 1, rgb(140, 98, 60));
        textC(PAGE_CHAT[i], x + w / 2.0f, y + 5, 0.36f, CREAM);
    }
}

bool coopTouchPage(touchPosition t) {
    if (!coopActive() || t.px >= PAGE_W) return false;
    if (!(hidKeysDown() & KEY_TOUCH)) return false;
    for (int i = 0; i < 4; i++) {
        int x, y, w, h;
        pageChatRect(i, &x, &y, &w, &h);
        if (t.px >= x && t.px < x + w && t.py >= y && t.py < y + h) {
            if (i == 0) sendPing(); else sendEmote(i);
            return true;
        }
    }
    if (t.px >= TEAM_X && t.px < TEAM_X + TEAM_W && t.py >= TEAM_Y && t.py < TEAM_Y + 32) {
        if (link >= LINK_MAX) startRush();                             // tap the full meter
        return true;
    }
    if (t.px >= MENU_BTN_X && t.px < MENU_BTN_X + MENU_BTN_W && t.py < 20) { coopOpenLobby(); return true; }
    return false;
}

// The Co-op tab wants a look: a teammate voted for something you haven't, or the Link is full
bool coopPageAlert(void) {
    if (!coopActive()) return false;
    return (!myReady && anyMate(mateReady)) || (!myBossVote && anyMate(mateGong)) || (link >= LINK_MAX && rushFrames == 0);
}
