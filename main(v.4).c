// Miner's Haven - 3DS homebrew
// Top screen: town (Seller, Shop, Alchemist, caves, Rebirth Room) and HUD.
// Bottom screen: the cave you mine with the stylus (or the Rebirth Room).

#include <3ds.h>
#include <citro2d.h>
#include <math.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Debug keys (set to 0 before you release):
//   L  = +$10,000      ZL = skip to the next floor (New 3DS only)
//   SELECT = give 20 of every potion ingredient
#define DEBUG_CHEATS 1

#ifndef SAVE_PATH
#define SAVE_PATH "sdmc:/3ds/MinersHaven.sav"
#endif
#define SAVE_TMP_SUFFIX ".tmp"

// ===================================================================
//  TUNING - change these numbers to rebalance the game
// ===================================================================
#define START_BACKPACK        25      // ore slots at the start
#define DMG_SCALE             10     // damage/health are stored x10 so hold taps can do 0.5
#define CRIT_MULT             25     // critical click = this many times damage
#define CRIT_SPLASH           5      // extra neighboring blocks a crit breaks
#define OPEN_CELLS            8      // empty "cave pockets" per floor (0 = completely full floors)
#define PLAYER_SPEED          3.0f   // walking speed in town (pixels per frame)

#define HP_PER_FLOOR_PCT      3      // block health grows this many % per floor
#define FADE_IN_MIN_PCT       8      // a new ore starts at this % of its normal frequency...
#define FADE_OUT_FLOORS       6      // ...and an ore thins out over its last few floors

#define REBIRTH_BASE_COST     100000
#define REBIRTH_COST_GROWTH   5.0    // each rebirth costs this many times more than the last
#define REBIRTH_DMG_MULT      2      // permanent damage multiplier per rebirth
#define REBIRTH_MONEY_PCT     150    // permanent sell value multiplier per rebirth (150 = 1.5x)
#define REBIRTH_UNLOCK_FLOOR  100    // clearing this floor unlocks rebirthing
#define REBIRTH_DECLINE_FLOOR 76     // saying "no" sends you back to this floor (if you were deeper)
#define REBIRTH_KEEPS_POTIONS 1      // 1 = potions survive a rebirth, 0 = they reset too

#define POTION_FRAMES         (60 * 60 * 15)   // potion lasts 15 minutes
#define LUCKY_BASE_PERMILLE   30              // base chance a broken block drops a pricier ore (3%)

// ===================================================================
//  Grid.  The playfield is COLS wide and sits in the middle of the
//  320px bottom screen, leaving a decoration column on each side.
// ===================================================================
#define BLOCK   16
#define COLS    14                       // 20 - 3 - 3
#define ROWS    15
#define FIELD_X (((320 / BLOCK) - COLS) / 2 * BLOCK)   // = 48 pixels

// ===================================================================
//  Block / ore types. To add a new ore: add it to the enum (before
//  NUM_TYPES) and add one row to BLOCKS[] below. That's it.
//  An ore spawns on floors firstFloor..lastFloor. It starts rare, grows
//  to its full weight at peakFloor, and thins out near lastFloor.
// ===================================================================
enum {
    EMPTY, STONE, COAL, IRON, COPPER,                       // floors 1-25
    TIN, LEAD, ARDITE,                                      // floors 26-50
    GOLD, DIAMOND, COBALT, OBSIDIAN, QUARTZ,                // floors 51-75
    TITANIUM, OSMIUM, URANIUM, DRACONIUM,                   // floors 76-100
    MITHRIL, ADAMANTITE, ORICHALCUM,                        // floors 101-125 (Rebirth Cave)
    STARMETAL, VOIDSTONE, ETERNIUM,                         // floors 126-150 (Rebirth Cave)
    NUM_TYPES
};

typedef struct {
    const char* name;
    u8 r, g, b;
    int baseHp;        // taps worth of health on floor 1
    int value;         // sell price
    int firstFloor;    // first floor it can appear on
    int lastFloor;     // last floor it can appear on
    int peakFloor;     // floor where it reaches its full weight
    int weight;        // how common it is compared to the other ores
} BlockInfo;

static const BlockInfo BLOCKS[NUM_TYPES] = {
    //  name          r    g    b    hp  value  first  last  peak  weight
    { "Dirt",        60,  40,  25,    0,     0,     0,    0,    0,   0 },
    { "Stone",      120, 120, 120,    1,     1,     1,   25,    1,  50 },
    { "Coal",        35,  35,  40,    2,     3,     2,   50,    8,  30 },
    { "Iron",       205, 165, 140,    3,     6,     3,   75,   12,  22 },
    { "Copper",     215, 120,  50,    4,    10,     5,   25,   22,  12 },

    { "Tin",        190, 200, 210,    5,    18,    26,   50,   36,  22 },
    { "Lead",        95, 100, 135,    6,    26,    26,   50,   42,  18 },
    { "Ardite",     210,  20,  20,    8,    45,    26,   50,   48,   8 },   // redstone red

    { "Gold",       235, 195,  40,    9,    60,    51,   75,   70,  10 },
    { "Diamond",     90, 225, 235,   12,   120,    51,   75,   74,   6 },
    { "Cobalt",      30,  80, 200,   10,    80,    51,   75,   62,  14 },
    { "Obsidian",    55,  25,  85,   14,    70,    51,  100,   70,  22 },
    { "Quartz",     235, 230, 220,    9,    55,    51,   75,   60,  18 },

    { "Titanium",   140, 150, 175,   16,   200,    76,  125,   88,  20 },
    { "Osmium",      60, 150, 170,   18,   260,    76,  125,   94,  14 },
    { "Uranium",    110, 220,  60,   20,   340,    76,  125,   98,  10 },
    { "Draconium",  200,  40, 160,   24,   500,    76, 9999,  100,   6 },

    { "Mithril",    110, 170, 255,   28,   700,   101,  150,  115,  12 },
    { "Adamantite",  40, 160,  90,   32,   900,   101, 9999,  120,  10 },
    { "Orichalcum", 240, 150, 120,   30,   800,   101,  125,  124,  12 },

    { "Starmetal",  250, 250, 140,   36,  1200,   126, 9999,  135,  12 },
    { "Voidstone",   25,  10,  60,   40,  1500,   126, 9999,  145,   8 },
    { "Eternium",   240, 240, 255,   46,  2200,   126, 9999,  150,   5 },
};

// ===================================================================
//  Caves. Cave 0 is the normal mine. Each rebirth unlocks the next one.
//  To add a cave: raise NUM_CAVES and add a row.
// ===================================================================
#define NUM_CAVES 2

typedef struct {
    const char* name;
    int maxFloor;
    int hpPct;        // ore health multiplier
    int valuePct;     // ore value multiplier
    int tintPct;      // how strongly blocks are tinted
    u8 tr, tg, tb;    // tint color
} CaveInfo;

static const CaveInfo CAVES[NUM_CAVES] = {
    { "Normal Cave",     100, 100, 100,  0,   0, 0, 0 },
    { "Rebirth Cave 1",  150, 225, 175, 45, 150, 8, 8 },   // dark red
};

// ===================================================================
//  Upgrades
// ===================================================================
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_HOLDDMG, UP_CRIT, UP_VALUE, NUM_UPGRADES };

typedef struct {
    const char* name;
    int baseCost;
    double growth;   // cost is multiplied by this for each level bought
    int maxLevel;
} UpgradeInfo;

static const UpgradeInfo UPGRADES[NUM_UPGRADES] = {
    { "Backpack",          8, 1.30, 40 },
    { "Click Damage",     20, 1.45, 40 },   // single taps only
    { "Fast Clicks",      60, 1.55, 10 },   // unlocks hold-to-tap
    { "Fast Click Damage", 90, 1.45, 40 },  // hold taps only, appears after Fast Clicks
    { "Crit Chance",      80, 1.50, 25 },
    { "Ore Value",       350, 4.00,  5 },   // costs 350, 1.4k, 5.6k, 22k, 90k
};

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 5 * lv; }
static int tapDmgAt(int lv)   { return DMG_SCALE * (1 + lv); }          // tenths: 1.0, 2.0, 3.0...
static int holdDmgAt(int lv)  { return DMG_SCALE * (1 + lv) / 2; }      // tenths: 0.5, 1.0, 1.5...
static int critAt(int lv)     { return 5 * lv; }                        // per-mille: level 1 = 0.5%
static int valueAt(int lv)    { return 1000 + 200 * lv; }               // per-mille: +20% per level
static int intervalAt(int lv) {                                         // frames between held taps; 0 = off
    if (lv <= 0) return 0;
    int v = 45 - 4 * lv;
    return v < 5 ? 5 : v;
}
static int rateTenthsAt(int lv) {                                       // taps/sec * 10
    int iv = intervalAt(lv);
    return iv ? 600 / iv : 0;
}

// ===================================================================
//  Potions (crafted at the Alchemist from ores in your backpack)
// ===================================================================
enum { PK_FAST, PK_MONEY, PK_LUCK, NUM_PKINDS };
enum { POT_FAST2, POT_MONEY2, POT_LUCK2, POT_FAST3, POT_MONEY3, POT_LUCK3, NUM_POTIONS };

typedef struct {
    const char* name;
    int kind;
    int mult;
    int ing[4][2];     // { ore, count } - unused slots have count 0
} Recipe;

static const char* KIND_NAMES[NUM_PKINDS] = { "Fast Clicks", "Money", "Luck" };

static const Recipe RECIPES[NUM_POTIONS] = {
    // Doubles use the ores of floors 26-50
    { "Double Fast Clicks Potion", PK_FAST,  2, {{TIN, 16}, {LEAD, 10}, {ARDITE,  4}, {0, 0}} },
    { "Double Money Potion",       PK_MONEY, 2, {{TIN, 10}, {LEAD, 16}, {ARDITE,  6}, {0, 0}} },
    { "Double Luck Potion",        PK_LUCK,  2, {{TIN, 12}, {LEAD,  8}, {ARDITE, 10}, {0, 0}} },
    // Triples use the ores of floors 76-100
    { "Triple Fast Clicks Potion", PK_FAST,  3, {{TITANIUM, 20}, {OSMIUM, 12}, {URANIUM,  6}, {DRACONIUM, 2}} },
    { "Triple Money Potion",       PK_MONEY, 3, {{TITANIUM, 14}, {OSMIUM, 16}, {URANIUM,  8}, {DRACONIUM, 3}} },
    { "Triple Luck Potion",        PK_LUCK,  3, {{TITANIUM, 16}, {OSMIUM, 10}, {URANIUM, 10}, {DRACONIUM, 4}} },
};

// ===================================================================
//  Game state
// ===================================================================
static int grid[ROWS][COLS];
static int hp[ROWS][COLS];
static int maxHp[ROWS][COLS];

static int  floorNum = 1;
static int  curCave = 0;
static int  caveFloor[NUM_CAVES] = { 1, 1 };
static int  money = 0;
static int  inventory[NUM_TYPES];
static int  upgradeLevel[NUM_UPGRADES];
static int  rebirths = 0;
static bool rebirthUnlocked = false;
static int  potions[NUM_POTIONS];
static int  potMult[NUM_PKINDS];       // active multiplier (0 = none)
static int  potFrames[NUM_PKINDS];     // frames left

static int  targetsLeft;
static bool floorCleared;
static int  clearTimer;
static int  pool[NUM_TYPES], poolN;    // ores that can spawn on the current floor

enum { MENU_NONE, MENU_SHOP, MENU_ALCH, MENU_CAVES };
enum { SCENE_TOWN, SCENE_ROOM };
enum { PROMPT_NONE, PROMPT_ASK, PROMPT_BROKE };

static int   menu = MENU_NONE;
static int   menuSel;
static bool  invOpen;
static int   scene = SCENE_TOWN;

static float playerX = 200.0f;
static float jumpH = 0.0f, jumpV = 0.0f;

static float roomX = 160.0f, roomY = 220.0f;
static int   roomPrompt = PROMPT_NONE;
static bool  promptCooldown;
static int   fxTimer;                  // rebirth explosion timeline (0 = not running)

static int  holdTimer;
static int  frameCount;
static int  saveTimer;
static bool saveDirty;
static char toastText[64];
static int  toastTimer;
static int  noticeTimer;

static C2D_TextBuf textBuf;

// ===================================================================
//  Helpers
// ===================================================================
#define MONEY_CAP 1500000000

static const CaveInfo* cave(void) { return &CAVES[curCave]; }
static int maxFloor(void)      { return cave()->maxFloor; }
static int backpackCap(void)   { return packCapAt(upgradeLevel[UP_PACK]); }
static int critPermille(void)  { return critAt(upgradeLevel[UP_CRIT]); }

static int damageMult(void) {
    long long m = 1;
    for (int i = 0; i < rebirths; i++) { m *= REBIRTH_DMG_MULT; if (m > 1000000) break; }
    return (int)m;
}
static int tapDamage(void)  { return tapDmgAt(upgradeLevel[UP_DAMAGE]) * damageMult(); }
static int holdDamage(void) { return holdDmgAt(upgradeLevel[UP_HOLDDMG]) * damageMult(); }

static int potionMultOf(int kind) { return potFrames[kind] > 0 ? potMult[kind] : 1; }

static int holdInterval(void) {        // frames between held taps (0 = Fast Clicks not unlocked)
    int iv = intervalAt(upgradeLevel[UP_SPEED]);
    if (iv <= 0) return 0;
    iv /= potionMultOf(PK_FAST);
    return iv < 2 ? 2 : iv;
}

static int moneyPct(void) {            // permanent rebirth bonus, 100 = no bonus
    long long p = 100;
    for (int i = 0; i < rebirths; i++) { p = p * REBIRTH_MONEY_PCT / 100; if (p > 1000000) break; }
    return (int)p;
}
static long long valuePermille(void) { // everything that multiplies what ore sells for, x1000
    long long v = valueAt(upgradeLevel[UP_VALUE]);
    v = v * moneyPct() / 100;
    v = v * cave()->valuePct / 100;
    v = v * potionMultOf(PK_MONEY);
    return v;
}
static int worthOf(int type, int count) {
    long long v = (long long)count * BLOCKS[type].value * valuePermille() / 1000;
    return v > MONEY_CAP ? MONEY_CAP : (int)v;
}
static int sellTotal(void) {
    long long sum = 0;
    for (int t = STONE; t < NUM_TYPES; t++) sum += (long long)inventory[t] * BLOCKS[t].value;
    long long v = sum * valuePermille() / 1000;
    return v > MONEY_CAP ? MONEY_CAP : (int)v;
}
static void addMoney(int v) {
    long long m = (long long)money + v;
    money = m > MONEY_CAP ? MONEY_CAP : (int)m;
}

static int rebirthCost(void) {
    double c = REBIRTH_BASE_COST;
    for (int i = 0; i < rebirths; i++) c *= REBIRTH_COST_GROWTH;
    return c > MONEY_CAP ? MONEY_CAP : (int)c;
}

static int backpackCount(void) {
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) n += inventory[t];
    return n;
}

static int upgradeCost(int id) {
    double c = UPGRADES[id].baseCost;
    for (int i = 0; i < upgradeLevel[id]; i++) c *= UPGRADES[id].growth;
    return c > MONEY_CAP ? MONEY_CAP : (int)c;
}

static bool upgradeVisible(int id) {   // Fast Click Damage appears once Fast Clicks is unlocked
    return id != UP_HOLDDMG || upgradeLevel[UP_SPEED] >= 1;
}

static void setToast(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastTimer = 120;
}

// How common ore t is on floor f, 0..100 (0 = not on this floor)
static int orePct(int t, int f) {
    const BlockInfo* b = &BLOCKS[t];
    if (f < b->firstFloor || f > b->lastFloor) return 0;
    int pct = 100;
    if (f < b->peakFloor)
        pct = FADE_IN_MIN_PCT + (100 - FADE_IN_MIN_PCT) * (f - b->firstFloor) / (b->peakFloor - b->firstFloor);
    // Cheap ores thin out near the end of their range; the priciest ores of a section peak at the end instead
    if (b->lastFloor < 9999 && b->peakFloor <= b->lastFloor - FADE_OUT_FLOORS && f > b->lastFloor - FADE_OUT_FLOORS) {
        int out = 100 - 70 * (f - (b->lastFloor - FADE_OUT_FLOORS)) / FADE_OUT_FLOORS;
        if (out < pct) pct = out;
    }
    return pct < 1 ? 1 : pct;
}

static void buildPool(void) {
    poolN = 0;
    for (int t = STONE; t < NUM_TYPES; t++)
        if (orePct(t, floorNum) > 0) pool[poolN++] = t;
}

// ===================================================================
//  Audio: one synthesized explosion (no sound files needed yet).
//  Needs dspfirm.cdc on the console; if it's missing the game is just silent.
// ===================================================================
#define SFX_RATE    22050
#define SFX_SAMPLES (SFX_RATE * 2)

static bool audioReady;
static s16* sfxBuf;
static ndspWaveBuf sfxWave;

static void audioInit(void) {
    if (R_FAILED(ndspInit())) return;
    sfxBuf = (s16*)linearAlloc(SFX_SAMPLES * sizeof(s16));
    if (!sfxBuf) { ndspExit(); return; }

    float lp = 0.0f;
    for (int i = 0; i < SFX_SAMPLES; i++) {
        float t = (float)i / SFX_RATE;
        float noise = (float)(rand() % 20001 - 10000) / 10000.0f;
        float a = 0.5f * expf(-t * 2.5f) + 0.04f;
        lp += (noise - lp) * a;                                           // rumbling noise
        float boom = sinf(6.2832f * (60.0f - 25.0f * t) * t) * expf(-t * 3.0f);
        float s = lp * 1.6f * expf(-t * 2.2f) + boom * 0.9f;
        if (s > 1.0f) s = 1.0f;
        if (s < -1.0f) s = -1.0f;
        sfxBuf[i] = (s16)(s * 28000.0f);
    }
    DSP_FlushDataCache(sfxBuf, SFX_SAMPLES * sizeof(s16));

    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_LINEAR);
    ndspChnSetRate(0, SFX_RATE);
    ndspChnSetFormat(0, NDSP_FORMAT_MONO_PCM16);
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = 1.0f;
    mix[1] = 1.0f;
    ndspChnSetMix(0, mix);

    memset(&sfxWave, 0, sizeof(sfxWave));
    sfxWave.data_vaddr = sfxBuf;
    sfxWave.nsamples = SFX_SAMPLES;
    sfxWave.looping = false;
    sfxWave.status = NDSP_WBUF_DONE;
    audioReady = true;
}

static void audioExit(void) {
    if (!audioReady) return;
    ndspChnWaveBufClear(0);
    ndspExit();
    linearFree(sfxBuf);
    audioReady = false;
}

static void playExplosion(void) {
    if (!audioReady) return;
    if (sfxWave.status == NDSP_WBUF_QUEUED || sfxWave.status == NDSP_WBUF_PLAYING) return;
    ndspChnWaveBufAdd(0, &sfxWave);
}

// ===================================================================
//  Floor generation: every cell is filled with an ore that belongs to
//  this floor, new ores fade in gradually, then a few cave pockets
//  are carved out.
// ===================================================================
static void generateFloor(void) {
    buildPool();

    long long weight[NUM_TYPES], totalW = 0;
    for (int i = 0; i < poolN; i++) {
        int t = pool[i];
        weight[t] = (long long)BLOCKS[t].weight * orePct(t, floorNum);
        totalW += weight[t];
    }

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            long long roll = rand() % totalW;
            int pick = pool[0];
            for (int i = 0; i < poolN; i++) {
                roll -= weight[pool[i]];
                if (roll < 0) { pick = pool[i]; break; }
            }
            grid[y][x] = pick;
        }

    // Carve a few small cave pockets with a random walk
    int x = rand() % COLS, y = rand() % ROWS;
    int carved = 0;
    for (int steps = 0; carved < OPEN_CELLS && steps < 5000; steps++) {
        if (grid[y][x] != EMPTY) { grid[y][x] = EMPTY; carved++; }
        switch (rand() % 4) {
            case 0:  if (x > 0)        x--; break;
            case 1:  if (x < COLS - 1) x++; break;
            case 2:  if (y > 0)        y--; break;
            default: if (y < ROWS - 1) y++; break;
        }
    }

    // Health + objective: clear every block
    targetsLeft = 0;
    for (int cy = 0; cy < ROWS; cy++)
        for (int cx = 0; cx < COLS; cx++) {
            int t = grid[cy][cx];
            if (t == EMPTY) { hp[cy][cx] = maxHp[cy][cx] = 0; continue; }
            long long h = (long long)BLOCKS[t].baseHp * (100 + HP_PER_FLOOR_PCT * (floorNum - 1))
                          * cave()->hpPct * DMG_SCALE / 10000;
            if (h < DMG_SCALE) h = DMG_SCALE;
            maxHp[cy][cx] = hp[cy][cx] = (int)h;
            targetsLeft++;
        }

    floorCleared = false;
    clearTimer = 0;
    holdTimer = 0;
}

// ===================================================================
//  Saving / loading
// ===================================================================
#define SAVE_MAGIC   0x4D48564Eu   // "MHVN"
#define SAVE_VERSION 3u

typedef struct {
    u32 magic, version;
    int floorNum, curCave, caveFloor[NUM_CAVES];
    int money, rebirths, rebirthUnlocked;
    int inventory[NUM_TYPES];
    int upgradeLevel[NUM_UPGRADES];
    int potions[NUM_POTIONS];
    int potMult[NUM_PKINDS], potFrames[NUM_PKINDS];
    int grid[ROWS][COLS], hp[ROWS][COLS], maxHp[ROWS][COLS];
    float playerX;
    u32 checksum;
} SaveData;

static u32 saveChecksum(const SaveData* s) {
    const unsigned char* p = (const unsigned char*)s;
    u32 sum = 0x1234ABCDu;
    for (size_t i = 0; i < sizeof(SaveData) - sizeof(u32); i++) sum = (sum << 5) + (sum >> 27) + p[i];
    return sum;
}

static bool saveGame(void) {
    static SaveData s;
    memset(&s, 0, sizeof(s));
    s.magic = SAVE_MAGIC;
    s.version = SAVE_VERSION;
    s.floorNum = floorNum;
    s.curCave = curCave;
    caveFloor[curCave] = floorNum;
    memcpy(s.caveFloor, caveFloor, sizeof(caveFloor));
    s.money = money;
    s.rebirths = rebirths;
    s.rebirthUnlocked = rebirthUnlocked;
    memcpy(s.inventory, inventory, sizeof(inventory));
    memcpy(s.upgradeLevel, upgradeLevel, sizeof(upgradeLevel));
    memcpy(s.potions, potions, sizeof(potions));
    memcpy(s.potMult, potMult, sizeof(potMult));
    memcpy(s.potFrames, potFrames, sizeof(potFrames));
    memcpy(s.grid, grid, sizeof(grid));
    memcpy(s.hp, hp, sizeof(hp));
    memcpy(s.maxHp, maxHp, sizeof(maxHp));
    s.playerX = playerX;
    s.checksum = saveChecksum(&s);

    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    FILE* f = fopen(tmp, "wb");
    if (!f) return false;
    size_t n = fwrite(&s, sizeof(s), 1, f);
    fclose(f);
    if (n != 1) return false;
    remove(SAVE_PATH);
    if (rename(tmp, SAVE_PATH) != 0) return false;   // if this fails the .tmp copy is still loadable
    return true;
}

static bool readSaveFile(const char* path, SaveData* s) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    size_t n = fread(s, sizeof(*s), 1, f);
    fclose(f);
    if (n != 1) return false;
    if (s->magic != SAVE_MAGIC || s->version != SAVE_VERSION) return false;
    if (s->checksum != saveChecksum(s)) return false;
    if (s->curCave < 0 || s->curCave >= NUM_CAVES) return false;
    if (s->floorNum < 1 || s->floorNum > CAVES[s->curCave].maxFloor) return false;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (s->grid[y][x] < 0 || s->grid[y][x] >= NUM_TYPES) return false;
    return true;
}

static bool loadGame(void) {
    static SaveData s;
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    if (!readSaveFile(SAVE_PATH, &s) && !readSaveFile(tmp, &s)) return false;

    floorNum = s.floorNum;
    curCave = s.curCave;
    memcpy(caveFloor, s.caveFloor, sizeof(caveFloor));
    money = s.money;
    rebirths = s.rebirths;
    rebirthUnlocked = s.rebirthUnlocked != 0;
    memcpy(inventory, s.inventory, sizeof(inventory));
    memcpy(upgradeLevel, s.upgradeLevel, sizeof(upgradeLevel));
    memcpy(potions, s.potions, sizeof(potions));
    memcpy(potMult, s.potMult, sizeof(potMult));
    memcpy(potFrames, s.potFrames, sizeof(potFrames));
    memcpy(grid, s.grid, sizeof(grid));
    memcpy(hp, s.hp, sizeof(hp));
    memcpy(maxHp, s.maxHp, sizeof(maxHp));
    playerX = s.playerX;

    targetsLeft = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY) targetsLeft++;
    floorCleared = (targetsLeft == 0);
    clearTimer = 0;
    holdTimer = 0;
    buildPool();
    menu = MENU_NONE;
    scene = SCENE_TOWN;
    invOpen = false;
    return true;
}

// ===================================================================
//  Floors
// ===================================================================
static void nextFloor(void) {
    if (floorNum < maxFloor()) floorNum++;
    caveFloor[curCave] = floorNum;
    generateFloor();
    setToast("Floor %d", floorNum);
    saveDirty = true;
}

static void switchCave(int c) {
    caveFloor[curCave] = floorNum;
    curCave = c;
    floorNum = caveFloor[c];
    generateFloor();
    setToast("Entered %s", CAVES[c].name);
    saveDirty = true;
}

// ===================================================================
//  Mining
// ===================================================================
static int luckyPermille(void) { return LUCKY_BASE_PERMILLE * potionMultOf(PK_LUCK); }

static void breakBlock(int cx, int cy) {
    int t = grid[cy][cx];
    int drop = t;

    // Lucky drop: sometimes the block turns out to be a pricier ore from this floor
    int lp = luckyPermille();
    if (lp > 0 && (rand() % 1000) < lp) {
        int cand[NUM_TYPES], n = 0;
        for (int i = 0; i < poolN; i++)
            if (BLOCKS[pool[i]].value > BLOCKS[t].value) cand[n++] = pool[i];
        if (n > 0) drop = cand[rand() % n];
    }

    inventory[drop]++;
    grid[cy][cx] = EMPTY;
    hp[cy][cx] = 0;
    targetsLeft--;
    if (targetsLeft <= 0) {
        floorCleared = true;
        clearTimer = 0;
        saveDirty = true;
        if (floorNum >= REBIRTH_UNLOCK_FLOOR && !rebirthUnlocked) {
            rebirthUnlocked = true;
            noticeTimer = 600;
        }
    }
}

// A critical hit also breaks up to CRIT_SPLASH random neighbors (as long as the backpack has room)
static void critSplash(int cx, int cy) {
    int nx[8], ny[8], n = 0;
    for (int dy = -1; dy <= 1; dy++)
        for (int dx = -1; dx <= 1; dx++) {
            if (dx == 0 && dy == 0) continue;
            int x = cx + dx, y = cy + dy;
            if (x < 0 || x >= COLS || y < 0 || y >= ROWS) continue;
            if (grid[y][x] == EMPTY) continue;
            nx[n] = x; ny[n] = y; n++;
        }
    for (int i = n - 1; i > 0; i--) {           // shuffle
        int j = rand() % (i + 1);
        int tx = nx[i], ty = ny[i];
        nx[i] = nx[j]; ny[i] = ny[j];
        nx[j] = tx;    ny[j] = ty;
    }
    for (int i = 0; i < n && i < CRIT_SPLASH; i++) {
        if (backpackCount() >= backpackCap()) break;
        breakBlock(nx[i], ny[i]);
    }
}

// dmg is in tenths (10 = one full point of damage)
static void hitBlock(int cx, int cy, int dmg) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return;
    if (grid[cy][cx] == EMPTY) return;
    if (backpackCount() >= backpackCap()) return;     // backpack full: sell first

    bool crit = critPermille() > 0 && (rand() % 1000) < critPermille();
    if (crit) dmg *= CRIT_MULT;

    hp[cy][cx] -= dmg;
    if (hp[cy][cx] <= 0) breakBlock(cx, cy);

    if (crit) {
        critSplash(cx, cy);
        setToast("CRITICAL HIT!");
    }
}

static void singleTapBlock(int cx, int cy) { hitBlock(cx, cy, tapDamage()); }
static void holdTapBlock(int cx, int cy)   { hitBlock(cx, cy, holdDamage()); }

// Convert a touch on the bottom screen into a cell on the playfield
static bool touchCell(touchPosition t, int* cx, int* cy) {
    if (t.px < FIELD_X) return false;
    *cx = (t.px - FIELD_X) / BLOCK;
    *cy = t.py / BLOCK;
    return true;
}

// ===================================================================
//  Seller, Shop, Alchemist, Rebirth
// ===================================================================
static void sellAll(void) {
    int total = sellTotal();
    for (int t = STONE; t < NUM_TYPES; t++) inventory[t] = 0;
    if (total > 0) {
        addMoney(total);
        setToast("Sold everything for $%d", total);
    } else {
        setToast("Nothing to sell");
    }
    saveDirty = true;
}

static void buyUpgrade(int id) {
    if (upgradeLevel[id] >= UPGRADES[id].maxLevel) { setToast("Already maxed"); return; }
    int cost = upgradeCost(id);
    if (money < cost) { setToast("Not enough money"); return; }
    money -= cost;
    upgradeLevel[id]++;
    setToast("%s upgraded!", UPGRADES[id].name);
    if (id == UP_SPEED && upgradeLevel[id] == 1) setToast("Fast Clicks unlocked! Hold the stylus.");
    saveDirty = true;
}

static void fmtTenths(char* out, size_t n, int tenths) {
    snprintf(out, n, "%d.%d", tenths / 10, tenths % 10);
}

static void describeUpgrade(int id, char* out, size_t n) {
    int lv = upgradeLevel[id];
    bool maxed = lv >= UPGRADES[id].maxLevel;
    int nx = maxed ? lv : lv + 1;
    char a[16], b[16];
    switch (id) {
        case UP_PACK:
            snprintf(out, n, "Backpack size: %d -> %d", packCapAt(lv), packCapAt(nx));
            break;
        case UP_DAMAGE:
            fmtTenths(a, sizeof(a), tapDmgAt(lv) * damageMult());
            fmtTenths(b, sizeof(b), tapDmgAt(nx) * damageMult());
            snprintf(out, n, "Single tap damage: %s -> %s", a, b);
            break;
        case UP_SPEED:
            if (lv == 0)
                snprintf(out, n, "Hold to keep tapping: off -> %d.%d taps/sec",
                         rateTenthsAt(nx) / 10, rateTenthsAt(nx) % 10);
            else
                snprintf(out, n, "Hold tap speed: %d.%d -> %d.%d taps/sec",
                         rateTenthsAt(lv) / 10, rateTenthsAt(lv) % 10,
                         rateTenthsAt(nx) / 10, rateTenthsAt(nx) % 10);
            break;
        case UP_HOLDDMG:
            fmtTenths(a, sizeof(a), holdDmgAt(lv) * damageMult());
            fmtTenths(b, sizeof(b), holdDmgAt(nx) * damageMult());
            snprintf(out, n, "Hold tap damage: %s -> %s", a, b);
            break;
        case UP_CRIT:
            snprintf(out, n, "Crit chance: %d.%d%% -> %d.%d%%",
                     critAt(lv) / 10, critAt(lv) % 10, critAt(nx) / 10, critAt(nx) % 10);
            break;
        case UP_VALUE:
            snprintf(out, n, "Ore sell value: %d%% -> %d%%", valueAt(lv) / 10, valueAt(nx) / 10);
            break;
        default:
            out[0] = '\0';
    }
}

static bool canCraft(int id) {
    for (int j = 0; j < 4; j++)
        if (RECIPES[id].ing[j][1] > 0 && inventory[RECIPES[id].ing[j][0]] < RECIPES[id].ing[j][1]) return false;
    return true;
}

static void craftPotion(int id) {
    if (!canCraft(id)) { setToast("Missing ingredients"); return; }
    for (int j = 0; j < 4; j++)
        if (RECIPES[id].ing[j][1] > 0) inventory[RECIPES[id].ing[j][0]] -= RECIPES[id].ing[j][1];
    potions[id]++;
    setToast("Crafted: %s", RECIPES[id].name);
    saveDirty = true;
}

static void drinkPotion(int id) {
    if (potions[id] <= 0) { setToast("You don't have that potion"); return; }
    int k = RECIPES[id].kind, m = RECIPES[id].mult;
    if (potFrames[k] > 0 && potMult[k] > m) { setToast("A stronger potion is active"); return; }
    potions[id]--;
    potMult[k] = m;
    potFrames[k] = POTION_FRAMES;
    setToast("%s x%d for 5 minutes", KIND_NAMES[k], m);
    saveDirty = true;
}

static void doRebirth(void) {
    rebirths++;
    money = 0;
    for (int t = 0; t < NUM_TYPES; t++) inventory[t] = 0;
    for (int u = 0; u < NUM_UPGRADES; u++) upgradeLevel[u] = 0;
#if !REBIRTH_KEEPS_POTIONS
    for (int p = 0; p < NUM_POTIONS; p++) potions[p] = 0;
    for (int k = 0; k < NUM_PKINDS; k++) { potFrames[k] = 0; potMult[k] = 0; }
#endif
    for (int c = 0; c < NUM_CAVES; c++) caveFloor[c] = 1;
    curCave = 0;
    floorNum = 1;
    menu = MENU_NONE;
    invOpen = false;
    scene = SCENE_TOWN;
    playerX = 200.0f;
    jumpH = jumpV = 0.0f;
    generateFloor();
    setToast("REBORN! Rebirth #%d", rebirths);
    saveDirty = true;
}

static void startRebirth(void) {
    roomPrompt = PROMPT_NONE;
    fxTimer = 1;
    playExplosion();
}

static void declineRebirth(void) {
    roomPrompt = PROMPT_NONE;
    scene = SCENE_TOWN;
    if (floorNum > REBIRTH_DECLINE_FLOOR) {
        floorNum = REBIRTH_DECLINE_FLOOR;
        caveFloor[curCave] = floorNum;
        generateFloor();
        setToast("Sent back to floor %d", floorNum);
    } else {
        setToast("Maybe next time");
    }
    saveDirty = true;
}

// ===================================================================
//  Town layout (top screen)
// ===================================================================
#define SELLER_X0  14
#define SELLER_X1  84
#define SHOP_X0   100
#define SHOP_X1   170
#define ALCH_X0   186
#define ALCH_X1   256
#define PORTAL_X0 272
#define PORTAL_X1 332
#define DOOR_X0   346
#define DOOR_X1   394

static bool inZone(float a, float b) { return playerX >= a && playerX <= b; }
static bool nearSeller(void) { return inZone(SELLER_X0, SELLER_X1); }
static bool nearShop(void)   { return inZone(SHOP_X0, SHOP_X1); }
static bool nearAlch(void)   { return inZone(ALCH_X0, ALCH_X1); }
static bool nearPortal(void) { return rebirths >= 1 && inZone(PORTAL_X0, PORTAL_X1); }
static bool nearDoor(void)   { return rebirthUnlocked && inZone(DOOR_X0, DOOR_X1); }

// Buttons on the bottom screen
#define BTN_X 60
#define BTN_Y 110
#define BTN_W 200
#define BTN_H 56

#define YES_X 36
#define NO_X  174
#define PBTN_Y 168
#define PBTN_W 110
#define PBTN_H 44
#define OK_X  105

static bool inRect(touchPosition t, int x, int y, int w, int h) {
    return t.px >= x && t.px < x + w && t.py >= y && t.py < y + h;
}

// ===================================================================
//  Update
// ===================================================================
static void enterRoom(void) {
    scene = SCENE_ROOM;
    roomX = 160.0f;
    roomY = 222.0f;
    roomPrompt = PROMPT_NONE;
    promptCooldown = false;
    menu = MENU_NONE;
    invOpen = false;
}

static int menuRowCount(void) {
    if (menu == MENU_SHOP) {
        int n = 0;
        for (int i = 0; i < NUM_UPGRADES; i++) if (upgradeVisible(i)) n++;
        return n;
    }
    if (menu == MENU_ALCH) return NUM_POTIONS;
    if (menu == MENU_CAVES) return rebirths + 1 < NUM_CAVES ? rebirths + 1 : NUM_CAVES;
    return 1;
}

static int shopUpgradeAt(int row) {        // map a visible row to an upgrade id
    int n = 0;
    for (int i = 0; i < NUM_UPGRADES; i++)
        if (upgradeVisible(i)) { if (n == row) return i; n++; }
    return 0;
}

static void updateRoom(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    (void)kHeld;
    if (roomPrompt == PROMPT_ASK) {
        bool yes = (kDown & KEY_A) || ((kDown & KEY_TOUCH) && inRect(touch, YES_X, PBTN_Y, PBTN_W, PBTN_H));
        bool no  = (kDown & KEY_B) || ((kDown & KEY_TOUCH) && inRect(touch, NO_X, PBTN_Y, PBTN_W, PBTN_H));
        if (yes) startRebirth();
        else if (no) declineRebirth();
        return;
    }
    if (roomPrompt == PROMPT_BROKE) {
        if ((kDown & (KEY_A | KEY_B)) || ((kDown & KEY_TOUCH) && inRect(touch, OK_X, PBTN_Y, PBTN_W, PBTN_H))) {
            roomPrompt = PROMPT_NONE;
            promptCooldown = true;
        }
        return;
    }

    float dx = 0.0f, dy = 0.0f;
    if ((kHeld & KEY_DLEFT)  || cp.dx < -30) dx -= 2.2f;
    if ((kHeld & KEY_DRIGHT) || cp.dx >  30) dx += 2.2f;
    if ((kHeld & KEY_DUP)    || cp.dy >  30) dy -= 2.2f;
    if ((kHeld & KEY_DDOWN)  || cp.dy < -30) dy += 2.2f;
    roomX += dx;
    roomY += dy;
    if (roomX < 22.0f)  roomX = 22.0f;
    if (roomX > 298.0f) roomX = 298.0f;
    if (roomY < 34.0f)  roomY = 34.0f;
    if (roomY > 226.0f) roomY = 226.0f;

    if (kDown & KEY_B) { scene = SCENE_TOWN; return; }

    bool nearNpc = roomY < 98.0f && fabsf(roomX - 160.0f) < 46.0f;
    if (!nearNpc && roomY > 122.0f) promptCooldown = false;
    if (nearNpc && !promptCooldown)
        roomPrompt = (money >= rebirthCost()) ? PROMPT_ASK : PROMPT_BROKE;
}

static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    frameCount++;
    if (toastTimer > 0) toastTimer--;
    if (noticeTimer > 0) noticeTimer--;
    for (int k = 0; k < NUM_PKINDS; k++)
        if (potFrames[k] > 0 && --potFrames[k] == 0) potMult[k] = 0;

    if (++saveTimer >= 60 * 30) { saveTimer = 0; saveDirty = true; }

    // Rebirth explosion: nothing else happens until it finishes
    if (fxTimer > 0) {
        fxTimer++;
        if (fxTimer == 70) doRebirth();          // the screen is fully black here
        if (fxTimer >= 160) fxTimer = 0;
        return;
    }

#if DEBUG_CHEATS
    if (kDown & KEY_L)      addMoney(10000);
    if (kDown & KEY_ZL) {
        if (floorNum < maxFloor()) nextFloor();
        else { generateFloor(); setToast("Digging floor %d again", floorNum); }
    }
    if (kDown & KEY_SELECT) {
        const int ores[] = { TIN, LEAD, ARDITE, TITANIUM, OSMIUM, URANIUM, DRACONIUM };
        for (size_t i = 0; i < sizeof(ores) / sizeof(ores[0]); i++) inventory[ores[i]] += 20;
        setToast("Debug: potion ingredients added");
    }
#endif

    if (scene == SCENE_ROOM) { updateRoom(kDown, kHeld, touch, cp); goto done; }

    // ---- Menus ----
    if (menu != MENU_NONE) {
        int rows = menuRowCount();
        if (menuSel >= rows) menuSel = rows - 1;
        if (kDown & KEY_DUP)   menuSel = (menuSel + rows - 1) % rows;
        if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % rows;
        if (kDown & KEY_B)     menu = MENU_NONE;

        if (menu == MENU_SHOP) {
            if (kDown & KEY_A) buyUpgrade(shopUpgradeAt(menuSel));
        } else if (menu == MENU_ALCH) {
            if (kDown & KEY_A) craftPotion(menuSel);
            if (kDown & KEY_X) drinkPotion(menuSel);
        } else if (menu == MENU_CAVES) {
            if (kDown & KEY_A) {
                if (menuSel == curCave)            setToast("You're already here");
                else if (backpackCount() > 0)      setToast("Sell your ore before switching caves");
                else { switchCave(menuSel); menu = MENU_NONE; }
            }
        }
        goto done;
    }

    // ---- Town ----
    if (kDown & KEY_R) invOpen = !invOpen;

    float move = 0.0f;
    if ((kHeld & KEY_DLEFT)  || cp.dx < -30) move -= PLAYER_SPEED;
    if ((kHeld & KEY_DRIGHT) || cp.dx >  30) move += PLAYER_SPEED;
    playerX += move;
    if (playerX < 8.0f)   playerX = 8.0f;
    if (playerX > 392.0f) playerX = 392.0f;

    if ((kDown & KEY_B) && jumpH == 0.0f) jumpV = 6.5f;      // just for fun
    if (jumpH > 0.0f || jumpV > 0.0f) {
        jumpH += jumpV;
        jumpV -= 0.55f;
        if (jumpH <= 0.0f) { jumpH = 0.0f; jumpV = 0.0f; }
    }

    if (kDown & KEY_A) {
        if (nearSeller())     sellAll();
        else if (nearShop())  { menu = MENU_SHOP;  menuSel = 0; invOpen = false; }
        else if (nearAlch())  { menu = MENU_ALCH;  menuSel = 0; invOpen = false; }
    }
    if (kDown & KEY_X) {
        if (nearDoor())        enterRoom();
        else if (nearPortal()) { menu = MENU_CAVES; menuSel = curCave; invOpen = false; }
    }

    // ---- Mining on the bottom screen ----
    if (floorCleared) {
        clearTimer++;
        if ((kDown & KEY_TOUCH) && clearTimer > 20 && inRect(touch, BTN_X, BTN_Y, BTN_W, BTN_H)) {
            if (floorNum < maxFloor()) nextFloor();
            else { generateFloor(); setToast("Digging floor %d again", floorNum); }
        }
        goto done;
    }

    {
        int cx, cy;
        if (kDown & KEY_TOUCH) {
            if (touchCell(touch, &cx, &cy)) singleTapBlock(cx, cy);   // a fresh tap
            holdTimer = 0;
        } else if (kHeld & KEY_TOUCH) {
            int iv = holdInterval();                                  // holding needs Fast Clicks
            if (iv > 0 && ++holdTimer >= iv) {
                if (touchCell(touch, &cx, &cy)) holdTapBlock(cx, cy);
                holdTimer = 0;
            }
        }
    }

done:
    if (saveDirty) { saveGame(); saveDirty = false; }
}

// ===================================================================
//  Drawing helpers
// ===================================================================
enum { AL_LEFT, AL_CENTER, AL_RIGHT };

static float drawTextf(int align, float x, float y, float scale, u32 color, const char* fmt, ...) {
    char buf[96];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);

    C2D_Text t;
    C2D_TextParse(&t, textBuf, buf);
    C2D_TextOptimize(&t);

    float w, h;
    C2D_TextGetDimensions(&t, scale, scale, &w, &h);
    if (align == AL_CENTER)     x -= w / 2.0f;
    else if (align == AL_RIGHT) x -= w;

    C2D_DrawText(&t, C2D_WithColor, x, y, 0.0f, scale, scale, color);
    return w;
}

static void rect(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r, g, b, a));
}

// Tint a block color for the current cave (the Rebirth Cave is dark red)
static void caveTint(int* r, int* g, int* b) {
    const CaveInfo* c = cave();
    if (c->tintPct <= 0) return;
    *r = (*r * (100 - c->tintPct) + c->tr * c->tintPct) / 100 * 85 / 100;
    *g = (*g * (100 - c->tintPct) + c->tg * c->tintPct) / 100 * 85 / 100;
    *b = (*b * (100 - c->tintPct) + c->tb * c->tintPct) / 100 * 85 / 100;
}

static u32 white(void)  { return C2D_Color32(255, 255, 255, 255); }
static u32 grey(void)   { return C2D_Color32(190, 190, 215, 255); }
static u32 green(void)  { return C2D_Color32(120, 230, 120, 255); }
static u32 red(void)    { return C2D_Color32(230, 110, 110, 255); }
static u32 gold(void)   { return C2D_Color32(255, 220, 120, 255); }
static u32 purple(void) { return C2D_Color32(220, 140, 255, 255); }

// ===================================================================
//  Menus (drawn on the top screen)
// ===================================================================
static void drawShop(void) {
    rect(16, 14, 368, 224, 12, 12, 22, 247);
    drawTextf(AL_LEFT,  28,  18, 0.6f, gold(), "SHOP");
    drawTextf(AL_RIGHT, 372, 18, 0.6f, green(), "$%d", money);

    int n = menuRowCount();
    for (int i = 0; i < n; i++) {
        int id = shopUpgradeAt(i);
        float y = 42 + i * 28;
        bool sel = (i == menuSel);
        if (sel) rect(24, y - 2, 352, 26, 55, 65, 110, 255);
        else     rect(24, y - 2, 352, 26, 30, 32, 52, 255);

        drawTextf(AL_LEFT, 32, y - 2, 0.48f, white(), "%s   Lv %d/%d", UPGRADES[id].name, upgradeLevel[id], UPGRADES[id].maxLevel);

        char desc[64];
        describeUpgrade(id, desc, sizeof(desc));
        drawTextf(AL_LEFT, 32, y + 11, 0.37f, grey(), "%s", desc);

        if (upgradeLevel[id] >= UPGRADES[id].maxLevel) {
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, C2D_Color32(160, 160, 160, 255), "MAX");
        } else {
            int cost = upgradeCost(id);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, money >= cost ? green() : red(), "$%d", cost);
        }
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: select    A: buy    B: close");
}

static void drawAlchemy(void) {
    rect(16, 14, 368, 224, 16, 10, 28, 247);
    drawTextf(AL_LEFT,  28,  18, 0.6f, purple(), "ALCHEMIST");
    drawTextf(AL_RIGHT, 372, 18, 0.4f, grey(), "Ingredients come from your backpack");

    for (int i = 0; i < NUM_POTIONS; i++) {
        float y = 42 + i * 28;
        bool sel = (i == menuSel);
        if (sel) rect(24, y - 2, 352, 26, 70, 45, 110, 255);
        else     rect(24, y - 2, 352, 26, 32, 28, 50, 255);

        drawTextf(AL_LEFT, 32, y - 2, 0.46f, canCraft(i) ? white() : grey(), "%s", RECIPES[i].name);
        drawTextf(AL_RIGHT, 368, y - 2, 0.46f, potions[i] > 0 ? gold() : grey(), "Owned: %d", potions[i]);

        float x = 32;
        for (int j = 0; j < 4; j++) {
            int ore = RECIPES[i].ing[j][0], need = RECIPES[i].ing[j][1];
            if (need <= 0) continue;
            bool ok = inventory[ore] >= need;
            x += drawTextf(AL_LEFT, x, y + 11, 0.37f, ok ? green() : red(), "%s %d/%d", BLOCKS[ore].name, inventory[ore], need) + 10;
        }
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: select   A: craft   X: drink   B: close");
}

static void drawCaves(void) {
    rect(30, 40, 340, 160, 12, 12, 22, 247);
    drawTextf(AL_CENTER, 200, 46, 0.55f, gold(), "CHOOSE A CAVE");
    int n = menuRowCount();
    for (int i = 0; i < n; i++) {
        float y = 80 + i * 40;
        bool sel = (i == menuSel);
        if (sel) rect(40, y - 4, 320, 36, 55, 65, 110, 255);
        else     rect(40, y - 4, 320, 36, 30, 32, 52, 255);
        int fl = (i == curCave) ? floorNum : caveFloor[i];
        drawTextf(AL_LEFT, 48, y - 3, 0.5f, white(), "%s%s", CAVES[i].name, i == curCave ? "  (here)" : "");
        drawTextf(AL_LEFT, 48, y + 13, 0.38f, grey(), "Floor %d/%d    Ore health x%d.%02d    Ore value x%d.%02d",
                  fl, CAVES[i].maxFloor, CAVES[i].hpPct / 100, CAVES[i].hpPct % 100,
                  CAVES[i].valuePct / 100, CAVES[i].valuePct % 100);
    }
    drawTextf(AL_CENTER, 200, 178, 0.4f, grey(), "Up/Down: select   A: go   B: close   (backpack must be empty)");
}

static void drawInventoryPopup(void) {
    rect(40, 24, 320, 176, 12, 12, 22, 240);
    drawTextf(AL_LEFT,  52,  28, 0.55f, gold(), "BACKPACK  %d/%d", backpackCount(), backpackCap());
    drawTextf(AL_RIGHT, 348, 28, 0.42f, grey(), "R: close");

    int row = 0;
    for (int t = STONE; t < NUM_TYPES; t++) {
        if (inventory[t] <= 0) continue;
        int col = row / 6, r = row % 6;
        if (col > 1) break;
        float x = 52 + col * 150, y = 56 + r * 22;
        rect(x, y + 2, 12, 12, BLOCKS[t].r, BLOCKS[t].g, BLOCKS[t].b, 255);
        drawTextf(AL_LEFT, x + 18, y - 1, 0.45f, white(), "%s x%d", BLOCKS[t].name, inventory[t]);
        drawTextf(AL_LEFT, x + 18, y + 11, 0.32f, green(), "worth $%d", worthOf(t, inventory[t]));
        row++;
    }
    if (row == 0)
        drawTextf(AL_CENTER, 200, 100, 0.5f, C2D_Color32(170, 170, 190, 255), "Your backpack is empty");
    else
        drawTextf(AL_CENTER, 200, 182, 0.45f, green(), "Total value: $%d", sellTotal());
}

// ===================================================================
//  Top screen
// ===================================================================
static void drawTown(void) {
    bool full = backpackCount() >= backpackCap();

    // Ground
    rect(0, 190, 400, 50, 50, 90, 50, 255);

    // Seller
    rect(SELLER_X0, 130, 70, 60, 150, 100, 60, 255);
    rect(SELLER_X0 - 5, 120, 80, 12, 110, 50, 40, 255);
    rect(SELLER_X0 + 25, 160, 18, 30, 60, 35, 20, 255);
    drawTextf(AL_CENTER, 49, 100, 0.5f, white(), "SELLER");

    // Shop
    rect(SHOP_X0, 130, 70, 60, 70, 100, 160, 255);
    rect(SHOP_X0 - 5, 120, 80, 12, 40, 50, 100, 255);
    rect(SHOP_X0 + 25, 160, 18, 30, 30, 40, 80, 255);
    drawTextf(AL_CENTER, 135, 100, 0.5f, white(), "SHOP");

    // Alchemist
    rect(ALCH_X0, 130, 70, 60, 60, 120, 90, 255);
    rect(ALCH_X0 - 5, 120, 80, 12, 30, 70, 60, 255);
    rect(ALCH_X0 + 25, 160, 18, 30, 25, 50, 40, 255);
    rect(ALCH_X0 + 52, 140, 8, 12, 200, 120, 255, 255);                      // little potion bottle
    drawTextf(AL_CENTER, 221, 100, 0.5f, white(), "ALCHEMIST");

    // Cave portal (after the first rebirth)
    if (rebirths >= 1) {
        rect(PORTAL_X0, 135, 60, 55, 60, 20, 20, 255);
        rect(PORTAL_X0 + 12, 150, 36, 40, 15, 4, 4, 255);
        rect(PORTAL_X0 + 4, 125, 52, 12, 100, 30, 30, 255);
        drawTextf(AL_CENTER, 302, 100, 0.5f, C2D_Color32(255, 130, 110, 255), "CAVES");
    }

    // Rebirth door (once unlocked)
    if (rebirthUnlocked) {
        int glow = 150 + (int)(90.0f * sinf(frameCount * 0.08f));
        rect(DOOR_X0 + 2, 128, 44, 62, 70, 40, 110, 255);
        rect(DOOR_X0 + 10, 138, 28, 52, glow, 60, 255, 255);
        drawTextf(AL_CENTER, 370, 100, 0.45f, purple(), "REBIRTH");
    }

    // Player (can jump with B)
    rect(playerX - 6, 166 - jumpH, 12, 24, 240, 210, 120, 255);

    // Hint under the player
    const char* hint = "D-Pad / Circle Pad: walk    B: jump";
    u32 hintCol = C2D_Color32(170, 190, 170, 255);
    if (nearSeller())      { hint = "A: Sell everything"; hintCol = white(); }
    else if (nearShop())   { hint = "A: Open shop"; hintCol = white(); }
    else if (nearAlch())   { hint = "A: Alchemist"; hintCol = white(); }
    else if (nearPortal()) { hint = "X: Choose a cave"; hintCol = white(); }
    else if (nearDoor())   { hint = "X: Enter the Rebirth Room"; hintCol = purple(); }
    drawTextf(AL_CENTER, 200, 198, 0.5f, hintCol, "%s", hint);

    if (noticeTimer > 0)
        drawTextf(AL_CENTER, 200, 218, 0.42f, purple(), "Rebirthing has been unlocked! Walk to the right and press X.");

    // HUD
    drawTextf(AL_LEFT,   8,   4, 0.6f, white(), "Floor %d/%d", floorNum, maxFloor());
    drawTextf(AL_CENTER, 200, 4, 0.6f, green(), "$%d", money);
    drawTextf(AL_RIGHT,  392, 4, 0.6f, full ? C2D_Color32(255, 160, 60, 255) : white(), "Backpack %d/%d", backpackCount(), backpackCap());

    rect(300, 26, 92, 6, 50, 52, 76, 255);
    rect(300, 26, 92.0f * backpackCount() / backpackCap(), 6,
         full ? 255 : 120, full ? 160 : 200, full ? 60 : 255, 255);

    drawTextf(AL_LEFT, 8, 24, 0.45f, C2D_Color32(200, 200, 230, 255), "Blocks left: %d", targetsLeft);
    drawTextf(AL_LEFT, 8, 40, 0.4f, curCave > 0 ? C2D_Color32(255, 130, 110, 255) : C2D_Color32(170, 170, 200, 255),
              "%s", cave()->name);
    if (rebirths > 0)
        drawTextf(AL_RIGHT, 392, 40, 0.4f, purple(), "Rebirths: %d", rebirths);

    if (full)
        drawTextf(AL_CENTER, 200, 56, 0.5f, C2D_Color32(255, 160, 60, 255), "Backpack full! Visit the Seller.");

    // Active potions
    int line = 0;
    for (int k = 0; k < NUM_PKINDS; k++) {
        if (potFrames[k] <= 0) continue;
        int secs = potFrames[k] / 60;
        drawTextf(AL_LEFT, 8, 58 + line * 12, 0.38f, gold(), "%s x%d  %d:%02d", KIND_NAMES[k], potMult[k], secs / 60, secs % 60);
        line++;
    }

    if (menu == MENU_NONE) {
        if (invOpen) drawInventoryPopup();
        else drawTextf(AL_RIGHT, 392, 56, 0.36f, C2D_Color32(150, 150, 180, 255), "R: backpack");
    }

    if (menu == MENU_SHOP)   drawShop();
    if (menu == MENU_ALCH)   drawAlchemy();
    if (menu == MENU_CAVES)  drawCaves();

    if (toastTimer > 0)
        drawTextf(AL_CENTER, 200, (menu != MENU_NONE && menu != MENU_CAVES) ? 2 : 76, 0.55f, C2D_Color32(255, 225, 110, 255), "%s", toastText);
}

static void drawRoomTop(void) {
    rect(0, 0, 400, 240, 18, 10, 30, 255);

    // brick wall
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 14; col++) {
            float x = col * 30 - (row % 2) * 15;
            rect(x, 4 + row * 17, 28, 15, 38 + (row + col) % 3 * 4, 28, 58, 255);
        }
    // floor
    rect(0, 150, 400, 90, 36, 26, 56, 255);
    for (int i = 0; i < 14; i++) rect(i * 30, 150, 2, 90, 22, 14, 38, 255);
    for (int i = 0; i < 4; i++)  rect(0, 150 + i * 24, 400, 2, 22, 14, 38, 255);

    // pillars with glowing crystals
    int pulse = 160 + (int)(80.0f * sinf(frameCount * 0.07f));
    float px[4] = { 30, 110, 270, 350 };
    for (int i = 0; i < 4; i++) {
        rect(px[i], 60, 24, 130, 78, 62, 110, 255);
        rect(px[i] - 4, 52, 32, 10, 100, 82, 140, 255);
        rect(px[i] + 5, 36 + (int)(3.0f * sinf(frameCount * 0.05f + i)), 14, 14, pulse, 80, 255, 255);
    }

    // torches
    int flick = (frameCount / 5) % 2 ? 4 : 0;
    float tx[2] = { 70, 330 };
    for (int i = 0; i < 2; i++) {
        rect(tx[i], 100, 6, 24, 90, 60, 40, 255);
        rect(tx[i] - 2, 84 - flick, 10, 16 + flick, 255, 150, 40, 255);
        rect(tx[i] + 1, 90 - flick, 4, 10 + flick, 255, 230, 120, 255);
    }

    // rune circle in the middle
    float cx = 200, cy = 175;
    int rp = 120 + (int)(100.0f * sinf(frameCount * 0.06f));
    rect(cx - 70, cy - 22, 140, 44, 50, 20, 80, 255);
    rect(cx - 58, cy - 17, 116, 34, rp, 40, 200, 255);
    rect(cx - 44, cy - 12, 88, 24, 40, 14, 60, 255);
    rect(cx - 30, cy - 7, 60, 14, rp / 2 + 80, 60, 255, 255);

    // floating crystals
    for (int i = 0; i < 3; i++) {
        float fx = 160 + i * 40, fy = 120 + 8.0f * sinf(frameCount * 0.05f + i * 2.0f);
        rect(fx, fy, 12, 16, 230, 150, 255, 255);
        rect(fx + 3, fy + 3, 4, 6, 255, 255, 255, 255);
    }

    // info
    drawTextf(AL_CENTER, 200, 4, 0.65f, purple(), "REBIRTH ROOM");
    int next = moneyPct() * REBIRTH_MONEY_PCT / 100;
    rect(110, 26, 180, 52, 8, 4, 16, 200);
    drawTextf(AL_CENTER, 200, 28, 0.42f, gold(), "Cost: $%d", rebirthCost());
    drawTextf(AL_CENTER, 200, 42, 0.38f, money >= rebirthCost() ? green() : red(), "You have: $%d", money);
    drawTextf(AL_CENTER, 200, 55, 0.36f, grey(), "Next: Click damage x%d,  Ore value x%d.%02d", damageMult() * REBIRTH_DMG_MULT, next / 100, next % 100);
    drawTextf(AL_LEFT, 8, 226, 0.4f, grey(), "B: leave");
}

static void drawTop(C3D_RenderTarget* top) {
    C2D_TargetClear(top, C2D_Color32(24, 26, 44, 255));
    C2D_SceneBegin(top);
    if (scene == SCENE_ROOM) drawRoomTop();
    else drawTown();
}

// ===================================================================
//  Bottom screen
// ===================================================================
static void drawRoomBottom(void) {
    rect(0, 0, 320, 240, 26, 18, 40, 255);
    for (int i = 0; i < 16; i++) rect(i * 20, 0, 1, 240, 16, 10, 28, 255);
    for (int i = 0; i < 12; i++) rect(0, i * 20, 320, 1, 16, 10, 28, 255);

    rect(0, 0, 18, 240, 60, 42, 84, 255);
    rect(302, 0, 18, 240, 60, 42, 84, 255);

    int flick = (frameCount / 5) % 2 ? 3 : 0;
    float ty[2] = { 90, 160 };
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 2; i++) {
            float x = s ? 306 : 6;
            rect(x + 3, ty[i] + 8, 4, 16, 90, 60, 40, 255);
            rect(x, ty[i] - flick, 10, 10 + flick, 255, 150, 40, 255);
        }

    // dais and red carpet
    rect(100, 28, 120, 44, 70, 54, 100, 255);
    rect(132, 70, 56, 170, 150, 20, 30, 255);
    rect(130, 70, 2, 170, 230, 190, 60, 255);
    rect(188, 70, 2, 170, 230, 190, 60, 255);
    for (int i = 0; i < 8; i++) rect(138, 84 + i * 20, 44, 2, 120, 14, 24, 255);

    // NPC
    float bob = 2.0f * sinf(frameCount * 0.07f);
    rect(144, 30, 32, 38, 90, 40, 140, 255);
    rect(148, 18, 24, 16, 60, 20, 100, 255);
    rect(153, 24, 4, 4, 255, 230, 120, 255);
    rect(163, 24, 4, 4, 255, 230, 120, 255);
    rect(156, 6 + bob, 8, 8, 220, 140, 255, 255);

    // player
    rect(roomX - 5, roomY - 7, 10, 14, 240, 210, 120, 255);

    if (roomPrompt == PROMPT_NONE)
        drawTextf(AL_CENTER, 160, 222, 0.42f, grey(), "Walk up to the guide     B: leave");
}

static void drawRoomPrompt(void) {
    rect(20, 92, 280, 136, 8, 4, 16, 240);
    if (roomPrompt == PROMPT_ASK) {
        drawTextf(AL_CENTER, 160, 98, 0.6f, purple(), "Ready to be reborn?");
        drawTextf(AL_CENTER, 160, 124, 0.45f, gold(), "Cost: $%d", rebirthCost());
        drawTextf(AL_CENTER, 160, 142, 0.38f, grey(), "Everything resets, but you keep your rebirth bonuses.");
        rect(YES_X, PBTN_Y, PBTN_W, PBTN_H, 40, 140, 70, 255);
        drawTextf(AL_CENTER, YES_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "Yes (A)");
        rect(NO_X, PBTN_Y, PBTN_W, PBTN_H, 150, 50, 50, 255);
        drawTextf(AL_CENTER, NO_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "No (B)");
    } else {
        drawTextf(AL_CENTER, 160, 104, 0.55f, purple(), "Not yet...");
        drawTextf(AL_CENTER, 160, 132, 0.45f, gold(), "Come back with $%d", rebirthCost());
        rect(OK_X, PBTN_Y, PBTN_W, PBTN_H, 70, 80, 130, 255);
        drawTextf(AL_CENTER, OK_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "OK");
    }
}

static void drawBottom(C3D_RenderTarget* bot) {
    C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(bot);

    if (scene == SCENE_ROOM) {
        drawRoomBottom();
        if (roomPrompt != PROMPT_NONE) drawRoomPrompt();
        return;
    }

    // Side decoration areas (placeholders for now) and a frame around the field
    int sr = 28, sg = 26, sb = 36, fr = 80, fg = 66, fb = 50;
    caveTint(&sr, &sg, &sb);
    caveTint(&fr, &fg, &fb);
    rect(0, 0, FIELD_X, 240, sr, sg, sb, 255);
    rect(FIELD_X + COLS * BLOCK, 0, 320 - FIELD_X - COLS * BLOCK, 240, sr, sg, sb, 255);
    rect(FIELD_X - 3, 0, COLS * BLOCK + 6, 240, fr, fg, fb, 255);

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int t = grid[y][x];
            int r = BLOCKS[t].r, g = BLOCKS[t].g, b = BLOCKS[t].b;
            if (t != EMPTY && maxHp[y][x] > 0) {            // damaged blocks get darker
                int f = 45 + 55 * hp[y][x] / maxHp[y][x];
                r = r * f / 100;
                g = g * f / 100;
                b = b * f / 100;
            }
            caveTint(&r, &g, &b);
            rect(FIELD_X + x * BLOCK, y * BLOCK, BLOCK - 1, BLOCK - 1, r, g, b, 255);
        }

    if (floorCleared) {
        rect(0, 0, 320, 240, 0, 0, 0, 170);
        bool last = floorNum >= maxFloor();
        drawTextf(AL_CENTER, 160, 40, 0.8f, white(), "FLOOR %d CLEARED!", floorNum);
        if (last)
            drawTextf(AL_CENTER, 160, 80, 0.45f, grey(), "Last floor of this cave. Dig again to farm.");
        rect(BTN_X, BTN_Y, BTN_W, BTN_H, 40, 140, 70, 255);
        drawTextf(AL_CENTER, 160, BTN_Y + 12, 0.8f, white(), last ? "Dig Again" : "Next Floor");
    }
}

// ===================================================================
//  Rebirth explosion + fade (drawn on both screens)
// ===================================================================
static void drawFx(float cx, float cy) {
    if (fxTimer <= 0) return;
    int t = fxTimer;

    if (t < 45) {
        float s = t * 9.0f;
        rect(cx - s, cy - s, s * 2, s * 2, 255, 120, 30, 255);
        rect(cx - s * 0.7f, cy - s * 0.7f, s * 1.4f, s * 1.4f, 255, 200, 60, 255);
        rect(cx - s * 0.35f, cy - s * 0.35f, s * 0.7f, s * 0.7f, 255, 255, 220, 255);
        for (int i = 0; i < 28; i++) {
            float a = i * 0.2244f;
            float d = t * (2.0f + (i % 5)) * 2.4f;
            rect(cx + cosf(a) * d - 3, cy + sinf(a) * d - 3, 6, 6, 255, (i % 2) ? 200 : 90, 40, 255);
        }
    }

    // Screen overlay: flash to white, fade to black, hold, fade back in
    int r = 0, g = 0, b = 0, a = 0;
    if (t < 40)       { r = g = b = 255; a = 255 * t / 40; }
    else if (t < 70)  { r = g = b = 255 * (70 - t) / 30; a = 255; }
    else if (t < 110) { a = 255; }
    else if (t < 160) { a = 255 * (160 - t) / 50; }
    if (a > 0) rect(0, 0, 400, 240, r, g, b, a);
}

// ===================================================================
//  Main
// ===================================================================
int main(void) {
    gfxInitDefault();
    cfguInit();                         // needed by citro2d's system font
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(4096);

    srand(time(NULL));
    audioInit();
    if (!loadGame()) generateFloor();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        touchPosition touch = {0};
        circlePosition cp;
        if (kHeld & KEY_TOUCH) hidTouchRead(&touch);
        hidCircleRead(&cp);

        if (kDown & KEY_START) break;

        update(kDown, kHeld, touch, cp);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(textBuf);
        drawTop(top);
        C2D_SceneBegin(top);
        drawFx(200, 120);
        drawBottom(bot);
        C2D_SceneBegin(bot);
        drawFx(160, 120);
        C3D_FrameEnd(0);
    }

    saveGame();                          // resume exactly where you left off
    audioExit();
    C2D_TextBufDelete(textBuf);
    C2D_Fini();
    C3D_Fini();
    cfguExit();
    gfxExit();
    return 0;
}