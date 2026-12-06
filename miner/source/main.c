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

#include "sound.h"
#include "scenery.h"

// Debug keys (set to 0 before you release):
//   L  = +$10,000      ZL = skip to the next floor (New 3DS only)
//   SELECT = give 20 of every potion ingredient
//   ZR = fast-forward the day/night clock by 1 minute (New 3DS only)
#define DEBUG_CHEATS 1

#ifndef SAVE_PATH
#define SAVE_PATH "sdmc:/3ds/MinersHaven.sav"
#endif
#define SAVE_TMP_SUFFIX ".tmp"

// ===================================================================
//  TUNING - change these numbers to rebalance the game
// ===================================================================
#define START_BACKPACK        40      // ore slots at the start
#define DMG_SCALE             20     // damage/health are stored x10 so hold taps can do 0.5
#define CRIT_MULT             30     // critical click = this many times damage
#define CRIT_SPLASH           7      // extra neighboring blocks a crit breaks
#define OPEN_CELLS            8      // empty "cave pockets" per floor (0 = completely full floors)
#define PLAYER_SPEED          3.0f   // walking speed in town (pixels per frame)

#define HP_PER_FLOOR_PCT      2      // block health grows this many % per floor
#define FADE_IN_MIN_PCT       8      // a new ore starts at this % of its normal frequency...
#define FADE_OUT_FLOORS       6      // ...and an ore thins out over its last few floors

#define REBIRTH_BASE_COST     100000
#define REBIRTH_COST_GROWTH   2.5    // each rebirth costs this many times more than the last
#define REBIRTH_DMG_MULT      2      // permanent damage multiplier per rebirth
#define REBIRTH_MONEY_PCT     150    // permanent sell value multiplier per rebirth (150 = 1.5x)
#define REBIRTH_UNLOCK_FLOOR  100    // clearing this floor unlocks rebirthing
#define REBIRTH_DECLINE_FLOOR 76     // saying "no" sends you back to this floor (if you were deeper)
#define REBIRTH_KEEPS_POTIONS 1      // 1 = potions survive a rebirth, 0 = they reset too

#define POTION_FRAMES         (60 * 60 * 15)   // potion lasts 15 minutes
#define LUCKY_BASE_PERMILLE   50              // base chance a broken block drops a pricier ore (5%)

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
    { "Coal",        35,  35,  40,    2,     4,     2,   50,    8,  30 },
    { "Iron",       205, 165, 140,    3,     7,     3,   75,   12,  22 },
    { "Copper",     215, 120,  50,    4,    11,     5,   25,   22,  12 },

    { "Tin",        190, 200, 210,    5,    20,    26,   75,   36,  22 },
    { "Lead",        95, 100, 135,    6,    30,    26,   75,   42,  18 },
    { "Ardite",     210,  20,  20,    8,    65,    26,   75,   48,   8 },   // redstone red

    { "Gold",       235, 195,  40,    9,   120,    51,   75,   70,  10 },
    { "Diamond",     90, 225, 235,   12,   150,    51,   75,   74,   6 },
    { "Cobalt",      30,  80, 200,   10,    95,    51,   75,   62,  14 },
    { "Obsidian",    55,  25,  85,   14,    75,    51,  100,   70,  22 },
    { "Quartz",     235, 230, 220,    9,    80,    51,   75,   60,  18 },

    { "Titanium",   140, 150, 175,   16,   250,    76,  125,   88,  20 },
    { "Osmium",      60, 150, 170,   18,   300,    76,  125,   94,  14 },
    { "Uranium",    110, 220,  60,   20,   380,    76,  125,   98,  10 },
    { "Draconium",  200,  40, 160,   24,   600,    76, 9999,  100,   6 },

    { "Mithril",    110, 170, 255,   28,   700,   101,  150,  115,  12 },
    { "Adamantite",  40, 160,  90,   32,   900,   101, 9999,  120,  10 },
    { "Plutonium", 240, 150, 120,   30,   800,   101,  125,  124,  12 },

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
    { "Backpack",          8, 1.25, 40 },
    { "Click Damage",     20, 1.33, 40 },   // single taps only
    { "Fast Clicks",      60, 1.45, 10 },   // unlocks hold-to-tap
    { "Fast Click Damage", 90, 1.33, 40 },  // hold taps only, appears after Fast Clicks
    { "Crit Chance",      80, 1.40, 25 },
    { "Ore Value",       300, 3.00,  5 },   // costs 300, 900, 2.7k, 8.1k, 24k
};

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 8 * lv; }
static int tapDmgAt(int lv)   { return DMG_SCALE * (1 + lv); }          // tenths: 1.0, 2.0, 3.0...
static int holdDmgAt(int lv)  { return DMG_SCALE * (1 + lv) / 2; }      // tenths: 0.5, 1.0, 1.5...
static int critAt(int lv)     { return 5 * lv; }                        // per-mille: level 1 = 0.5%
static int valueAt(int lv)    { return 1000 + 250 * lv; }               // per-mille: +25% per level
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

enum { MENU_NONE, MENU_SHOP, MENU_ALCH, MENU_CAVES, MENU_STATS };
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
//  Pickaxes: crafted in the Shop (Pickaxes tab) from ores in your
//  backpack, one tier at a time. Each tier multiplies all of your
//  damage and adds a perk, and you keep the perks of earlier tiers.
// ===================================================================
#define REBIRTH_KEEPS_PICKAXE 0     // 1 = pickaxes survive a rebirth, 0 = back to Wooden
#define REBIRTH_KEEPS_PETS    1     // 1 = pets survive a rebirth
#define LUCK_PERK_PERMILLE    20    // Prospector perk: +2% lucky drops
#define CRIT_PERK_PERMILLE    30    // Sharp Edge perk: +3% crit chance
#define MASTER_CRIT_PERMILLE  50    // Master perk: another +5% crit chance
#define AUTO_MINE_FRAMES      120   // Auto-Miner perk: hits a random block this often (2s)
#define SHOCKWAVE_PCT         25    // Shockwave perk: the 4 neighbors take this % of each tap
#define DOUBLE_HAUL_PERMILLE  150   // Double Haul perk: chance a block drops 2 ore
#define ACH_VALUE_PCT         2     // every achievement adds this % to ore sell value
#define DMG_CAP               50000000

enum { PERK_NONE, PERK_LUCK, PERK_CRIT, PERK_AUTO, PERK_SHOCK, PERK_DOUBLE, PERK_MASTER };

typedef struct {
    const char* name;
    u8 r, g, b;
    int dmgPct;          // damage multiplier, 100 = x1
    int perk;
    const char* perkText;
    int ing[3][2];       // { ore, count } - unused slots have count 0
} PickInfo;

#define NUM_PICKS 7
static const PickInfo PICKS[NUM_PICKS] = {
    { "Wooden Pickaxe",    150, 110,  60,  100, PERK_NONE,   "No perk",                          {{0, 0}, {0, 0}, {0, 0}} },
    { "Copper Pickaxe",    215, 120,  50,  150, PERK_LUCK,   "Prospector: +2% lucky drops",      {{COPPER, 15}, {IRON, 20}, {0, 0}} },
    { "Ardite Pickaxe",    210,  20,  20,  200, PERK_CRIT,   "Sharp Edge: +3% crit chance",      {{TIN, 25}, {LEAD, 20}, {ARDITE, 8}} },
    { "Diamond Pickaxe",    90, 225, 235,  300, PERK_AUTO,   "Auto-Miner: hits a block every 2s", {{GOLD, 15}, {DIAMOND, 10}, {COBALT, 20}} },
    { "Draconium Pickaxe", 200,  40, 160,  450, PERK_SHOCK,  "Shockwave: taps also hit neighbors", {{TITANIUM, 25}, {URANIUM, 15}, {DRACONIUM, 6}} },
    { "Mithril Pickaxe",   110, 170, 255,  700, PERK_DOUBLE, "Double Haul: 15% chance of 2 ore",  {{MITHRIL, 20}, {ADAMANTITE, 15}, {ORICHALCUM, 15}} },
    { "Eternium Pickaxe",  240, 240, 255, 1000, PERK_MASTER, "Master: Auto-Miner 2x, +5% crit",   {{STARMETAL, 20}, {VOIDSTONE, 12}, {ETERNIUM, 6}} },
};

// ===================================================================
//  Pets: adopted with money in the Shop (Pets tab). The active pet
//  follows you around town and flies around the cave mining by itself.
// ===================================================================
typedef struct {
    const char* name;
    u8 r, g, b;
    int cost;
    int interval;        // frames between hits
    int dmgPct;          // % of your single tap damage
    float speed;         // flying speed in pixels per frame
    bool flies;          // drawn with wings
    bool canCrit;
} PetInfo;

#define NUM_PETS 4
static const PetInfo PETS[NUM_PETS] = {
    { "Mole",        140, 100,  80,    2500, 180,  50, 1.0f, false, false },
    { "Bat",          90,  70, 120,   30000, 120,  60, 2.0f, true,  false },
    { "Rock Golem",  150, 150, 140,  300000,  90, 100, 0.8f, false, false },
    { "Baby Dragon", 230,  90,  60, 3000000,  60, 150, 1.8f, true,  true  },
};

// ===================================================================
//  Achievements. Each one unlocked adds ACH_VALUE_PCT% ore value.
//  To add one: add a row (the id is what the save file remembers, so
//  never change an id once it's been released).
// ===================================================================
enum { ACH_BLOCKS, ACH_FLOOR, ACH_EARNED, ACH_ORE, ACH_CRITS, ACH_POTIONS,
       ACH_PICK, ACH_PETS, ACH_REBIRTHS, ACH_FASTREB };

typedef struct {
    const char* id;
    const char* name;
    const char* desc;
    int kind;
    long long target;    // ACH_FASTREB: minutes
    int param;           // ACH_ORE: which ore
} AchInfo;

static const AchInfo ACHS[] = {
    { "first_block",  "First Swing",          "Break your first block",           ACH_BLOCKS,   1,         0 },
    { "blocks_1k",    "Rock Breaker",         "Break 1,000 blocks",               ACH_BLOCKS,   1000,      0 },
    { "blocks_10k",   "Tunnel Digger",        "Break 10,000 blocks",              ACH_BLOCKS,   10000,     0 },
    { "blocks_100k",  "Mountain Mover",       "Break 100,000 blocks",             ACH_BLOCKS,   100000,    0 },
    { "floor_25",     "Getting Deeper",       "Reach floor 25",                   ACH_FLOOR,    25,        0 },
    { "floor_50",     "Halfway Down",         "Reach floor 50",                   ACH_FLOOR,    50,        0 },
    { "floor_100",    "Rock Bottom",          "Reach floor 100",                  ACH_FLOOR,    100,       0 },
    { "floor_150",    "Abyss Walker",         "Reach floor 150",                  ACH_FLOOR,    150,       0 },
    { "money_10k",    "Pocket Change",        "Earn $10,000 in total",            ACH_EARNED,   10000,     0 },
    { "money_1m",     "Millionaire",          "Earn $1,000,000 in total",         ACH_EARNED,   1000000,   0 },
    { "money_100m",   "Ore Tycoon",           "Earn $100,000,000 in total",       ACH_EARNED,   100000000, 0 },
    { "ore_diamond",  "Shiny!",               "Mine 50 Diamonds",                 ACH_ORE,      50,        DIAMOND },
    { "ore_draconium","Dragon Hoard",         "Mine 25 Draconium",                ACH_ORE,      25,        DRACONIUM },
    { "ore_eternium", "Forever Stone",        "Mine 10 Eternium",                 ACH_ORE,      10,        ETERNIUM },
    { "crit_100",     "Critical Thinker",     "Land 100 critical hits",           ACH_CRITS,    100,       0 },
    { "crit_1000",    "Crit Machine",         "Land 1,000 critical hits",         ACH_CRITS,    1000,      0 },
    { "potion_1",     "Apprentice Alchemist", "Craft a potion",                   ACH_POTIONS,  1,         0 },
    { "potion_25",    "Master Brewer",        "Craft 25 potions",                 ACH_POTIONS,  25,        0 },
    { "pick_1",       "Upgrade!",             "Craft your first pickaxe",         ACH_PICK,     1,         0 },
    { "pick_max",     "Legendary Tool",       "Craft the Eternium Pickaxe",       ACH_PICK,     NUM_PICKS - 1, 0 },
    { "pet_1",        "Best Friend",          "Adopt a pet",                      ACH_PETS,     1,         0 },
    { "pet_all",      "Zookeeper",            "Adopt every pet",                  ACH_PETS,     NUM_PETS,  0 },
    { "reb_1",        "Born Again",           "Rebirth once",                     ACH_REBIRTHS, 1,         0 },
    { "reb_5",        "Cycle of Life",        "Rebirth 5 times",                  ACH_REBIRTHS, 5,         0 },
    { "fast_reb",     "Speedrunner",          "Rebirth within 30 minutes",        ACH_FASTREB,  30,        0 },
};
#define NUM_ACH ((int)(sizeof(ACHS) / sizeof(ACHS[0])))

// ---- Pickaxe, pet, achievement and stats state ----
static int  pickTier;                  // index into PICKS (0 = Wooden)
static bool petOwned[NUM_PETS];
static int  petActive = -1;            // -1 = no pet out
static bool achDone[NUM_ACH];
static bool achShown[NUM_ACH];         // already announced with a toast

static long long statBlocks, statEarned, statCrits, statPetBlocks;
static int  statPotions, statPicks, statBestPick, statFloors;
static int  oreMined[NUM_TYPES];
static int  deepest[NUM_CAVES];
static long long playFrames, runFrames, bestRebirthFrames;   // 60 frames = 1 second
static bool runTimed = true;           // false if this run started before stats existed

static int   townArea;                 // 0 = town, 1 = Hall of Fame (walk off the left edge)
static int   shopTab;                  // 0 upgrades, 1 pickaxes, 2 pets
static int   statsTab;                 // 0 stats, 1 achievements (Trophy Hall), 2 ores
static int   autoTimer;
static float petBX = 160.0f, petBY = 120.0f;   // pet on the bottom screen
static float petTopX = 180.0f;                  // pet in town
static int   petTX = -1, petTY = -1, petTimer;  // block the pet is mining

static bool hasPerk(int perk) {
    for (int i = 1; i <= pickTier && i < NUM_PICKS; i++)
        if (PICKS[i].perk == perk) return true;
    return false;
}
static int achCount(void) {
    int n = 0;
    for (int i = 0; i < NUM_ACH; i++) if (achDone[i]) n++;
    return n;
}

// ===================================================================
//  Helpers
// ===================================================================
#define MONEY_CAP 1500000000

static const CaveInfo* cave(void) { return &CAVES[curCave]; }
static int maxFloor(void)      { return cave()->maxFloor; }
static int backpackCap(void)   { return packCapAt(upgradeLevel[UP_PACK]); }
static int critPermille(void)  {
    return critAt(upgradeLevel[UP_CRIT]) + (hasPerk(PERK_CRIT) ? CRIT_PERK_PERMILLE : 0)
         + (hasPerk(PERK_MASTER) ? MASTER_CRIT_PERMILLE : 0);
}

static int damageMult(void) {
    long long m = 1;
    for (int i = 0; i < rebirths; i++) { m *= REBIRTH_DMG_MULT; if (m > 1000000) break; }
    return (int)m;
}
static int scaleDmg(int base) {     // rebirth bonus and pickaxe applied to an upgrade's damage
    long long d = (long long)base * damageMult() * PICKS[pickTier].dmgPct / 100;
    return d > DMG_CAP ? DMG_CAP : (int)d;
}
static int tapDamage(void)  { return scaleDmg(tapDmgAt(upgradeLevel[UP_DAMAGE])); }
static int holdDamage(void) { return scaleDmg(holdDmgAt(upgradeLevel[UP_HOLDDMG])); }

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
    v = v * (100 + ACH_VALUE_PCT * achCount()) / 100;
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
//  Audio: everything is synthesized (see sound.c), no sound files needed.
//  Channel 0 = rebirth explosion, 1-4 = other effects, 8 = music.
//  Needs dspfirm.cdc on the console; if it's missing the game is just silent.
// ===================================================================
#define SFX_RATE        22050
#define SFX_SAMPLES     (SFX_RATE * 2)
#define SFX_CH_FIRST    1
#define SFX_CH_COUNT    4
#define MUSIC_CH        8
#define MUSIC_VOLUME    0.55f          // music loudness (0.0 - 1.0)
#define MUSIC_BUFS      4
#define MUSIC_CHUNK     2048           // samples per music buffer (~93 ms each)

static bool audioReady;
static s16* sfxBuf;
static ndspWaveBuf sfxWave;

static s16*        fxData[NUM_SFX];
static ndspWaveBuf fxWave[SFX_CH_COUNT];
static int         fxNext;
static s16*        musBuf;
static ndspWaveBuf musWave[MUSIC_BUFS];

static void setupChannel(int ch, float vol) {
    ndspChnReset(ch);
    ndspChnSetInterp(ch, NDSP_INTERP_LINEAR);
    ndspChnSetRate(ch, SFX_RATE);
    ndspChnSetFormat(ch, NDSP_FORMAT_MONO_PCM16);
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = vol;
    mix[1] = vol;
    ndspChnSetMix(ch, mix);
}

static void audioInit(void) {
    if (R_FAILED(ndspInit())) return;
    sfxBuf = (s16*)linearAlloc(SFX_SAMPLES * sizeof(s16));
    musBuf = (s16*)linearAlloc(MUSIC_BUFS * MUSIC_CHUNK * sizeof(s16));
    if (!sfxBuf || !musBuf) {
        if (sfxBuf) linearFree(sfxBuf);
        if (musBuf) linearFree(musBuf);
        ndspExit();
        return;
    }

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

    // The other effects (mining, selling, potions, portals)
    for (int i = 0; i < NUM_SFX; i++) {
        fxData[i] = (s16*)linearAlloc(sfx_length(i) * sizeof(s16));
        if (!fxData[i]) continue;
        sfx_render(i, fxData[i]);
        DSP_FlushDataCache(fxData[i], sfx_length(i) * sizeof(s16));
    }

    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    setupChannel(0, 1.0f);
    for (int c = 0; c < SFX_CH_COUNT; c++) {
        setupChannel(SFX_CH_FIRST + c, 1.0f);
        memset(&fxWave[c], 0, sizeof(ndspWaveBuf));
        fxWave[c].status = NDSP_WBUF_DONE;
    }
    setupChannel(MUSIC_CH, MUSIC_VOLUME);

    memset(&sfxWave, 0, sizeof(sfxWave));
    sfxWave.data_vaddr = sfxBuf;
    sfxWave.nsamples = SFX_SAMPLES;
    sfxWave.looping = false;
    sfxWave.status = NDSP_WBUF_DONE;

    // Music streams through a few small buffers that are refilled every frame
    music_init();
    memset(musWave, 0, sizeof(musWave));
    for (int i = 0; i < MUSIC_BUFS; i++) {
        musWave[i].data_vaddr = musBuf + i * MUSIC_CHUNK;
        musWave[i].nsamples = MUSIC_CHUNK;
        musWave[i].status = NDSP_WBUF_DONE;
    }
    audioReady = true;
}

static void audioExit(void) {
    if (!audioReady) return;
    ndspChnWaveBufClear(0);
    for (int c = 0; c < SFX_CH_COUNT; c++) ndspChnWaveBufClear(SFX_CH_FIRST + c);
    ndspChnWaveBufClear(MUSIC_CH);
    ndspExit();
    linearFree(sfxBuf);
    linearFree(musBuf);
    for (int i = 0; i < NUM_SFX; i++) if (fxData[i]) linearFree(fxData[i]);
    audioReady = false;
}

static void playExplosion(void) {
    if (!audioReady) return;
    if (sfxWave.status == NDSP_WBUF_QUEUED || sfxWave.status == NDSP_WBUF_PLAYING) return;
    ndspChnWaveBufAdd(0, &sfxWave);
}

// Plays an effect on the next free effect channel (or cuts off the oldest one)
static void playSfx(int id) {
    if (!audioReady || !fxData[id]) return;
    int c = -1;
    for (int k = 0; k < SFX_CH_COUNT; k++) {
        int i = (fxNext + k) % SFX_CH_COUNT;
        if (fxWave[i].status == NDSP_WBUF_DONE || fxWave[i].status == NDSP_WBUF_FREE) { c = i; break; }
    }
    if (c < 0) {
        c = fxNext;
        ndspChnWaveBufClear(SFX_CH_FIRST + c);
    }
    fxNext = (c + 1) % SFX_CH_COUNT;
    memset(&fxWave[c], 0, sizeof(ndspWaveBuf));
    fxWave[c].data_vaddr = fxData[id];
    fxWave[c].nsamples = sfx_length(id);
    ndspChnWaveBufAdd(SFX_CH_FIRST + c, &fxWave[c]);
}

static void playMineHit(void) { playSfx(SFX_MINE1 + rand() % 3); }

// Call once per frame: picks the song for where the player is and keeps it fed
static void audioUpdate(int track) {
    if (!audioReady) return;
    music_set(track);
    for (int i = 0; i < MUSIC_BUFS; i++) {
        if (musWave[i].status != NDSP_WBUF_DONE && musWave[i].status != NDSP_WBUF_FREE) continue;
        s16* d = musBuf + i * MUSIC_CHUNK;
        music_render(d, MUSIC_CHUNK);
        DSP_FlushDataCache(d, MUSIC_CHUNK * sizeof(s16));
        ndspChnWaveBufAdd(MUSIC_CH, &musWave[i]);
    }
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
//
//  The save is a small text file of "key=value" lines. Lists are saved
//  by name (inv.Coal=12, up.Backpack=3, pet.Mole=1...), so adding ores,
//  upgrades, caves, pickaxes, pets or achievements never breaks an old
//  save: anything missing starts at its default, unknown lines are
//  ignored. To save something new, add a put line in saveGame() and a
//  get line in applySave().
//
//  Saves from v4.2 and earlier were a raw struct; those are converted
//  once (and the old file is kept as MinersHaven.sav.v42-backup).
// ===================================================================
#define SAVE_MAGIC   0x4D48564Eu   // "MHVN" (old binary saves)
#define SAVE_HEADER  "MHVN-SAVE 4"
#define SAVE_BUF     65536
#define SAVE_MAX_KEYS 1536

static char  saveBuf[SAVE_BUF];
static int   saveLen;
static bool  saveOverflow;
static char* keyName[SAVE_MAX_KEYS];
static char* keyVal[SAVE_MAX_KEYS];
static int   keyCount;

static void putLine(const char* fmt, ...) {
    if (saveOverflow) return;
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(saveBuf + saveLen, SAVE_BUF - saveLen, fmt, ap);
    va_end(ap);
    if (n < 0 || saveLen + n >= SAVE_BUF - 64) { saveOverflow = true; return; }
    saveLen += n;
}
static void putInt(const char* key, long long v) { putLine("%s=%lld\n", key, v); }
static void putNamed(const char* group, const char* name, long long v) { putLine("%s.%s=%lld\n", group, name, v); }
static void putRow(const char* group, int row, const int* vals, int n) {
    putLine("%s.%d=", group, row);
    for (int i = 0; i < n; i++) putLine(i ? ",%d" : "%d", vals[i]);
    putLine("\n");
}

static u32 textChecksum(const char* p, int n) {
    u32 sum = 0x1234ABCDu;
    for (int i = 0; i < n; i++) sum = (sum << 5) + (sum >> 27) + (unsigned char)p[i];
    return sum;
}
static void putChecksum(void) {
    u32 sum = textChecksum(saveBuf, saveLen);
    putLine("end=%lu\n", (unsigned long)sum);
}

static bool writeFile(const char* path, const void* data, size_t len) {
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    size_t n = fwrite(data, 1, len, f);
    fclose(f);
    return n == len;
}

static bool saveGame(void) {
    caveFloor[curCave] = floorNum;
    saveLen = 0;
    saveOverflow = false;
    putLine("%s\n", SAVE_HEADER);

    putInt("floorNum", floorNum);
    putLine("curCave=%s\n", CAVES[curCave].name);
    putInt("money", money);
    putInt("rebirths", rebirths);
    putInt("rebirthUnlocked", rebirthUnlocked);
    putInt("playerX", (int)playerX);
    putInt("townArea", townArea);
    for (int c = 0; c < NUM_CAVES; c++) {
        putNamed("caveFloor", CAVES[c].name, caveFloor[c]);
        putNamed("deepest", CAVES[c].name, deepest[c]);
    }
    for (int t = STONE; t < NUM_TYPES; t++) {
        if (inventory[t]) putNamed("inv", BLOCKS[t].name, inventory[t]);
        if (oreMined[t])  putNamed("mined", BLOCKS[t].name, oreMined[t]);
    }
    for (int u = 0; u < NUM_UPGRADES; u++) putNamed("up", UPGRADES[u].name, upgradeLevel[u]);
    for (int p = 0; p < NUM_POTIONS; p++)  putNamed("potion", RECIPES[p].name, potions[p]);
    for (int k = 0; k < NUM_PKINDS; k++) {
        putNamed("potMult", KIND_NAMES[k], potMult[k]);
        putNamed("potFrames", KIND_NAMES[k], potFrames[k]);
    }

    putLine("pickaxe=%s\n", PICKS[pickTier].name);
    for (int i = 0; i < NUM_PETS; i++) if (petOwned[i]) putNamed("pet", PETS[i].name, 1);
    putLine("petActive=%s\n", petActive >= 0 ? PETS[petActive].name : "none");
    for (int i = 0; i < NUM_ACH; i++) if (achDone[i]) putNamed("ach", ACHS[i].id, 1);

    putInt("stat.blocks", statBlocks);
    putInt("stat.earned", statEarned);
    putInt("stat.crits", statCrits);
    putInt("stat.petBlocks", statPetBlocks);
    putInt("stat.potions", statPotions);
    putInt("stat.picks", statPicks);
    putInt("stat.bestPick", statBestPick);
    putInt("stat.floors", statFloors);
    putInt("stat.playFrames", playFrames);
    putInt("stat.runFrames", runFrames);
    putInt("stat.bestRebirth", bestRebirthFrames);
    putInt("stat.runTimed", runTimed);

    // The floor you're on (thrown away and re-dug if the ore list changes)
    putInt("numTypes", NUM_TYPES);
    for (int y = 0; y < ROWS; y++) putRow("grid", y, grid[y], COLS);
    for (int y = 0; y < ROWS; y++) putRow("hp", y, hp[y], COLS);
    for (int y = 0; y < ROWS; y++) putRow("maxHp", y, maxHp[y], COLS);

    if (saveOverflow) return false;
    putChecksum();
    if (saveOverflow) return false;

    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    if (!writeFile(tmp, saveBuf, saveLen)) return false;
    remove(SAVE_PATH);
    if (rename(tmp, SAVE_PATH) != 0) return false;   // if this fails the .tmp copy is still loadable
    return true;
}

// Checks the checksum and splits saveBuf (n bytes) into key/value pairs
static bool parseSave(int n) {
    saveBuf[n] = '\0';
    if (strncmp(saveBuf, SAVE_HEADER, strlen(SAVE_HEADER)) != 0) return false;
    char* end = NULL;
    for (char* p = strstr(saveBuf, "\nend="); p; p = strstr(p + 1, "\nend=")) end = p;
    if (!end) return false;
    u32 want = (u32)strtoul(end + 5, NULL, 10);
    if (textChecksum(saveBuf, (int)(end + 1 - saveBuf)) != want) return false;
    *end = '\0';

    keyCount = 0;
    char* line = saveBuf;
    while (line && *line && keyCount < SAVE_MAX_KEYS) {
        char* nl = strchr(line, '\n');
        if (nl) *nl = '\0';
        char* eq = strchr(line, '=');
        if (eq) {
            *eq = '\0';
            keyName[keyCount] = line;
            keyVal[keyCount] = eq + 1;
            keyCount++;
        }
        line = nl ? nl + 1 : NULL;
    }
    return true;
}

static bool readTextSave(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    size_t n = fread(saveBuf, 1, SAVE_BUF - 1, f);
    fclose(f);
    if (n == 0) return false;
    return parseSave((int)n);
}

static const char* getStr(const char* key) {
    for (int i = 0; i < keyCount; i++)
        if (strcmp(keyName[i], key) == 0) return keyVal[i];
    return NULL;
}
static long long getInt(const char* key, long long def) {
    const char* v = getStr(key);
    return v ? strtoll(v, NULL, 10) : def;
}
static long long getNamed(const char* group, const char* name, long long def) {
    char k[96];
    snprintf(k, sizeof(k), "%s.%s", group, name);
    return getInt(k, def);
}
static bool getRow(const char* group, int row, int* out, int n) {
    char k[32];
    snprintf(k, sizeof(k), "%s.%d", group, row);
    const char* v = getStr(k);
    if (!v) return false;
    for (int i = 0; i < n; i++) {
        char* e;
        long x = strtol(v, &e, 10);
        if (e == v) return false;
        out[i] = (int)x;
        v = e;
        if (i < n - 1) {
            if (*v != ',') return false;
            v++;
        }
    }
    return true;
}
static long long clampLL(long long v, long long lo, long long hi) { return v < lo ? lo : v > hi ? hi : v; }

// ---- Old (v4.2 and earlier) binary saves. These lists are frozen copies
//      of the ones from v4.2, so old saves are read by name even after
//      the lists above change. Don't edit them. ----
static const char* const V3_ORES[23] = {
    "Dirt", "Stone", "Coal", "Iron", "Copper", "Tin", "Lead", "Ardite",
    "Gold", "Diamond", "Cobalt", "Obsidian", "Quartz",
    "Titanium", "Osmium", "Uranium", "Draconium",
    "Mithril", "Adamantite", "Plutonium", "Starmetal", "Voidstone", "Eternium",
};
static const char* const V3_UPGRADES[6] = {
    "Backpack", "Click Damage", "Fast Clicks", "Fast Click Damage", "Crit Chance", "Ore Value",
};
static const char* const V3_POTIONS[6] = {
    "Double Fast Clicks Potion", "Double Money Potion", "Double Luck Potion",
    "Triple Fast Clicks Potion", "Triple Money Potion", "Triple Luck Potion",
};
static const char* const V3_KINDS[3] = { "Fast Clicks", "Money", "Luck" };
static const char* const V3_CAVES[2] = { "Normal Cave", "Rebirth Cave 1" };

typedef struct {
    u32 magic, version;
    int floorNum, curCave, caveFloor[2];
    int money, rebirths, rebirthUnlocked;
    int inventory[23];
    int upgradeLevel[6];
    int potions[6];
    int potMult[3], potFrames[3];
    int grid[15][14], hp[15][14], maxHp[15][14];
    float playerX;
    u32 checksum;
} SaveV3;

// Reads an old binary save and rewrites it into saveBuf in the new text format
static bool convertOldSave(const char* path) {
    static SaveV3 s;
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    size_t n = fread(&s, sizeof(s), 1, f);
    fclose(f);
    if (n != 1 || s.magic != SAVE_MAGIC) return false;
    const unsigned char* p = (const unsigned char*)&s;
    u32 sum = 0x1234ABCDu;
    for (size_t i = 0; i < sizeof(SaveV3) - sizeof(u32); i++) sum = (sum << 5) + (sum >> 27) + p[i];
    if (sum != s.checksum) return false;
    if (s.curCave < 0 || s.curCave > 1) return false;

    char bak[160];
    snprintf(bak, sizeof(bak), "%s.v42-backup", SAVE_PATH);
    writeFile(bak, &s, sizeof(s));

    s.caveFloor[s.curCave] = s.floorNum;
    saveLen = 0;
    saveOverflow = false;
    putLine("%s\n", SAVE_HEADER);
    putInt("floorNum", s.floorNum);
    putLine("curCave=%s\n", V3_CAVES[s.curCave]);
    putInt("money", s.money);
    putInt("rebirths", s.rebirths);
    putInt("rebirthUnlocked", s.rebirthUnlocked);
    putInt("playerX", (int)s.playerX);
    for (int c = 0; c < 2; c++) {
        putNamed("caveFloor", V3_CAVES[c], s.caveFloor[c]);
        putNamed("deepest", V3_CAVES[c], s.caveFloor[c]);
    }
    for (int t = 1; t < 23; t++) putNamed("inv", V3_ORES[t], s.inventory[t]);
    for (int u = 0; u < 6; u++)  putNamed("up", V3_UPGRADES[u], s.upgradeLevel[u]);
    for (int i = 0; i < 6; i++)  putNamed("potion", V3_POTIONS[i], s.potions[i]);
    for (int k = 0; k < 3; k++) {
        putNamed("potMult", V3_KINDS[k], s.potMult[k]);
        putNamed("potFrames", V3_KINDS[k], s.potFrames[k]);
    }
    putInt("stat.runTimed", 0);
    putInt("numTypes", 23);
    for (int y = 0; y < 15; y++) putRow("grid", y, s.grid[y], 14);
    for (int y = 0; y < 15; y++) putRow("hp", y, s.hp[y], 14);
    for (int y = 0; y < 15; y++) putRow("maxHp", y, s.maxHp[y], 14);
    putChecksum();
    if (saveOverflow) return false;
    return parseSave(saveLen);
}

// Copies the parsed key/value pairs into the game
static void applySave(void) {
    const char* cs = getStr("curCave");
    curCave = 0;
    for (int c = 0; c < NUM_CAVES; c++) if (cs && strcmp(cs, CAVES[c].name) == 0) curCave = c;
    for (int c = 0; c < NUM_CAVES; c++) {
        caveFloor[c] = (int)clampLL(getNamed("caveFloor", CAVES[c].name, 1), 1, CAVES[c].maxFloor);
        deepest[c]   = (int)clampLL(getNamed("deepest", CAVES[c].name, caveFloor[c]), 0, CAVES[c].maxFloor);
    }
    floorNum = (int)clampLL(getInt("floorNum", 1), 1, CAVES[curCave].maxFloor);
    caveFloor[curCave] = floorNum;
    money = (int)clampLL(getInt("money", 0), 0, MONEY_CAP);
    rebirths = (int)clampLL(getInt("rebirths", 0), 0, 1000);
    rebirthUnlocked = getInt("rebirthUnlocked", 0) != 0;
    playerX = (float)clampLL(getInt("playerX", 200), 8, 392);
    townArea = (int)clampLL(getInt("townArea", 0), 0, 1);
    petTopX = playerX - 18.0f;

    for (int t = 0; t < NUM_TYPES; t++) {
        inventory[t] = t == EMPTY ? 0 : (int)clampLL(getNamed("inv", BLOCKS[t].name, 0), 0, 1000000);
        oreMined[t]  = t == EMPTY ? 0 : (int)clampLL(getNamed("mined", BLOCKS[t].name, 0), 0, 2000000000);
    }
    for (int u = 0; u < NUM_UPGRADES; u++)
        upgradeLevel[u] = (int)clampLL(getNamed("up", UPGRADES[u].name, 0), 0, UPGRADES[u].maxLevel);
    for (int i = 0; i < NUM_POTIONS; i++)
        potions[i] = (int)clampLL(getNamed("potion", RECIPES[i].name, 0), 0, 100000);
    for (int k = 0; k < NUM_PKINDS; k++) {
        potMult[k]   = (int)clampLL(getNamed("potMult", KIND_NAMES[k], 0), 0, 10);
        potFrames[k] = (int)clampLL(getNamed("potFrames", KIND_NAMES[k], 0), 0, POTION_FRAMES);
    }

    const char* pk = getStr("pickaxe");
    pickTier = 0;
    for (int i = 0; i < NUM_PICKS; i++) if (pk && strcmp(pk, PICKS[i].name) == 0) pickTier = i;
    const char* pa = getStr("petActive");
    petActive = -1;
    for (int i = 0; i < NUM_PETS; i++) {
        petOwned[i] = getNamed("pet", PETS[i].name, 0) != 0;
        if (petOwned[i] && pa && strcmp(pa, PETS[i].name) == 0) petActive = i;
    }
    for (int i = 0; i < NUM_ACH; i++) achShown[i] = achDone[i] = getNamed("ach", ACHS[i].id, 0) != 0;

    statBlocks        = clampLL(getInt("stat.blocks", 0), 0, 1LL << 60);
    statEarned        = clampLL(getInt("stat.earned", 0), 0, 1LL << 60);
    statCrits         = clampLL(getInt("stat.crits", 0), 0, 1LL << 60);
    statPetBlocks     = clampLL(getInt("stat.petBlocks", 0), 0, 1LL << 60);
    statPotions       = (int)clampLL(getInt("stat.potions", 0), 0, 2000000000);
    statPicks         = (int)clampLL(getInt("stat.picks", 0), 0, 2000000000);
    statBestPick      = (int)clampLL(getInt("stat.bestPick", pickTier), pickTier, NUM_PICKS - 1);
    statFloors        = (int)clampLL(getInt("stat.floors", 0), 0, 2000000000);
    playFrames        = clampLL(getInt("stat.playFrames", 0), 0, 1LL << 60);
    runFrames         = clampLL(getInt("stat.runFrames", 0), 0, 1LL << 60);
    bestRebirthFrames = clampLL(getInt("stat.bestRebirth", 0), 0, 1LL << 60);
    runTimed          = getInt("stat.runTimed", 1) != 0;

    // The current floor, if it's still valid for this version's ore list
    bool ok = getInt("numTypes", -1) == NUM_TYPES;
    for (int y = 0; y < ROWS && ok; y++)
        ok = getRow("grid", y, grid[y], COLS) && getRow("hp", y, hp[y], COLS) && getRow("maxHp", y, maxHp[y], COLS);
    for (int y = 0; y < ROWS && ok; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] < 0 || grid[y][x] >= NUM_TYPES) ok = false;
    if (!ok) generateFloor();
}

static bool loadGame(void) {
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    bool converted = false;
    if (!readTextSave(SAVE_PATH) && !readTextSave(tmp)) {
        if (!convertOldSave(SAVE_PATH) && !convertOldSave(tmp)) return false;
        converted = true;
    }
    applySave();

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
    if (converted) saveDirty = true;     // rewrite it in the new format right away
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
    playSfx(SFX_PORTAL);
    setToast("Entered %s", CAVES[c].name);
    saveDirty = true;
}

// ===================================================================
//  Mining
// ===================================================================
static int luckyPermille(void) {
    return (LUCKY_BASE_PERMILLE + (hasPerk(PERK_LUCK) ? LUCK_PERK_PERMILLE : 0)) * potionMultOf(PK_LUCK);
}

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
    oreMined[drop]++;
    statBlocks++;
    if (hasPerk(PERK_DOUBLE) && (rand() % 1000) < DOUBLE_HAUL_PERMILLE && backpackCount() < backpackCap()) {
        inventory[drop]++;                    // Double Haul perk
        oreMined[drop]++;
    }
    grid[cy][cx] = EMPTY;
    hp[cy][cx] = 0;
    targetsLeft--;
    if (targetsLeft <= 0) {
        floorCleared = true;
        clearTimer = 0;
        statFloors++;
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

// dmg is in tenths (10 = one full point of damage). Returns true if the block broke.
// Pets and perks hit quietly (no mining sound) and usually can't crit.
static bool hitBlockEx(int cx, int cy, int dmg, bool canCrit, bool quiet) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return false;
    if (grid[cy][cx] == EMPTY) return false;
    if (backpackCount() >= backpackCap()) return false;   // backpack full: sell first

    bool crit = canCrit && critPermille() > 0 && (rand() % 1000) < critPermille();
    if (crit) { dmg *= CRIT_MULT; statCrits++; }

    bool broke = false;
    hp[cy][cx] -= dmg;
    if (hp[cy][cx] <= 0) { breakBlock(cx, cy); playSfx(SFX_BREAK); broke = true; }
    else if (!quiet) playMineHit();

    if (crit) {
        critSplash(cx, cy);
        setToast("CRITICAL HIT!");
    }
    return broke;
}
static void hitBlock(int cx, int cy, int dmg) { hitBlockEx(cx, cy, dmg, true, false); }

// Shockwave perk: each of your taps also chips the 4 blocks around it
static void shockwave(int cx, int cy, int dmg) {
    if (!hasPerk(PERK_SHOCK)) return;
    int d = dmg * SHOCKWAVE_PCT / 100;
    if (d < 1) d = 1;
    static const int ox[4] = { 1, -1, 0, 0 }, oy[4] = { 0, 0, 1, -1 };
    for (int k = 0; k < 4; k++) hitBlockEx(cx + ox[k], cy + oy[k], d, false, true);
}

static void singleTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    hitBlock(cx, cy, tapDamage());
    shockwave(cx, cy, tapDamage());
}
static void holdTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    hitBlock(cx, cy, holdDamage());
    shockwave(cx, cy, holdDamage());
}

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
        statEarned += total;
        playSfx(SFX_SELL);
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
            fmtTenths(a, sizeof(a), scaleDmg(tapDmgAt(lv)));
            fmtTenths(b, sizeof(b), scaleDmg(tapDmgAt(nx)));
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
            fmtTenths(a, sizeof(a), scaleDmg(holdDmgAt(lv)));
            fmtTenths(b, sizeof(b), scaleDmg(holdDmgAt(nx)));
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
    statPotions++;
    playSfx(SFX_POTION);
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
    if (runTimed && (bestRebirthFrames == 0 || runFrames < bestRebirthFrames)) bestRebirthFrames = runFrames;
    runFrames = 0;
    runTimed = true;
#if !REBIRTH_KEEPS_PICKAXE
    pickTier = 0;
#endif
#if !REBIRTH_KEEPS_PETS
    for (int i = 0; i < NUM_PETS; i++) petOwned[i] = false;
    petActive = -1;
#endif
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
    townArea = 0;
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
//  Pickaxes, pets, achievements (logic)
// ===================================================================
static bool canCraftPick(int tier) {
    if (tier != pickTier + 1 || tier >= NUM_PICKS) return false;
    for (int j = 0; j < 3; j++)
        if (PICKS[tier].ing[j][1] > 0 && inventory[PICKS[tier].ing[j][0]] < PICKS[tier].ing[j][1]) return false;
    return true;
}

static void craftPick(int tier) {
    if (tier < 1 || tier >= NUM_PICKS) return;
    if (tier <= pickTier)    { setToast("You already have this pickaxe"); return; }
    if (tier > pickTier + 1) { setToast("Craft the %s first", PICKS[pickTier + 1].name); return; }
    if (!canCraftPick(tier)) { setToast("Missing ores"); return; }
    for (int j = 0; j < 3; j++)
        if (PICKS[tier].ing[j][1] > 0) inventory[PICKS[tier].ing[j][0]] -= PICKS[tier].ing[j][1];
    pickTier = tier;
    statPicks++;
    if (tier > statBestPick) statBestPick = tier;
    playSfx(SFX_POTION);
    setToast("Crafted the %s!", PICKS[tier].name);
    saveDirty = true;
}

static int petsOwned(void) {
    int n = 0;
    for (int i = 0; i < NUM_PETS; i++) if (petOwned[i]) n++;
    return n;
}

// A in the Pets tab: adopt, call out, or send the pet to rest
static void petAction(int id) {
    if (id < 0 || id >= NUM_PETS) return;
    if (petOwned[id]) {
        if (petActive == id) { petActive = -1; setToast("%s is resting", PETS[id].name); }
        else {
            petActive = id;
            petTX = -1;
            petTopX = playerX - 18.0f;
            setToast("%s is following you", PETS[id].name);
        }
        saveDirty = true;
        return;
    }
    if (money < PETS[id].cost) { setToast("Not enough money"); return; }
    money -= PETS[id].cost;
    petOwned[id] = true;
    petActive = id;
    petTX = -1;
    petTopX = playerX - 18.0f;
    playSfx(SFX_SELL);
    setToast("You adopted a %s!", PETS[id].name);
    saveDirty = true;
}

static int deepestAny(void) {
    int d = 0;
    for (int c = 0; c < NUM_CAVES; c++) if (deepest[c] > d) d = deepest[c];
    return d;
}

static long long achValue(int i) {
    switch (ACHS[i].kind) {
        case ACH_BLOCKS:   return statBlocks;
        case ACH_FLOOR:    return deepestAny();
        case ACH_EARNED:   return statEarned;
        case ACH_ORE:      return oreMined[ACHS[i].param];
        case ACH_CRITS:    return statCrits;
        case ACH_POTIONS:  return statPotions;
        case ACH_PICK:     return statBestPick;
        case ACH_PETS:     return petsOwned();
        case ACH_REBIRTHS: return rebirths;
        case ACH_FASTREB:  return bestRebirthFrames > 0 && bestRebirthFrames <= ACHS[i].target * 3600 ? 1 : 0;
    }
    return 0;
}
static long long achGoal(int i) { return ACHS[i].kind == ACH_FASTREB ? 1 : ACHS[i].target; }

static void checkAchievements(void) {
    for (int i = 0; i < NUM_ACH; i++)
        if (!achDone[i] && achValue(i) >= achGoal(i)) { achDone[i] = true; saveDirty = true; }
    // Announce new ones one at a time
    if (toastTimer > 0) return;
    for (int i = 0; i < NUM_ACH; i++)
        if (achDone[i] && !achShown[i]) {
            achShown[i] = true;
            setToast("Achievement: %s! (+%d%% ore value)", ACHS[i].name, ACH_VALUE_PCT);
            playSfx(SFX_POTION);
            return;
        }
}

// Picks a random block that hasn't been mined yet
static bool randomBlock(int* cx, int* cy) {
    if (targetsLeft <= 0) return false;
    int n = rand() % targetsLeft;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY && n-- == 0) { *cx = x; *cy = y; return true; }
    return false;
}

static void autoMineTick(void) {
    if (!hasPerk(PERK_AUTO) || floorCleared) { autoTimer = 0; return; }
    int iv = hasPerk(PERK_MASTER) ? AUTO_MINE_FRAMES / 2 : AUTO_MINE_FRAMES;
    if (++autoTimer < iv) return;
    autoTimer = 0;
    int cx, cy;
    if (randomBlock(&cx, &cy)) hitBlockEx(cx, cy, tapDamage(), false, true);
}

static void petTick(void) {
    if (petActive < 0) return;
    const PetInfo* p = &PETS[petActive];

    // In town it trails behind you
    float want = playerX + (petTopX < playerX ? -18.0f : 18.0f);
    petTopX += (want - petTopX) * 0.08f;

    // In the cave it flies to a block and chips away at it
    if (floorCleared) return;
    if (petTX < 0 || grid[petTY][petTX] == EMPTY) {
        if (!randomBlock(&petTX, &petTY)) { petTX = -1; return; }
        petTimer = 0;
    }
    float tx = FIELD_X + petTX * BLOCK + BLOCK / 2;
    float ty = petTY * BLOCK + BLOCK / 2 - 6;
    float dx = tx - petBX, dy = ty - petBY;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > 0.5f) {
        float s = p->speed < d ? p->speed : d;
        petBX += dx / d * s;
        petBY += dy / d * s;
    }
    if (d < 8.0f && ++petTimer >= p->interval) {
        petTimer = 0;
        long long dmg = (long long)tapDamage() * p->dmgPct / 100;
        if (dmg < 1) dmg = 1;
        if (hitBlockEx(petTX, petTY, (int)dmg, p->canCrit, true)) statPetBlocks++;
    }
}

// Runs every frame (outside the rebirth explosion)
static void extrasTick(void) {
    for (int c = 0; c < NUM_CAVES; c++)
        if (c == curCave && floorNum > deepest[c]) deepest[c] = floorNum;
    if (scene == SCENE_TOWN) {
        autoMineTick();
        petTick();
    }
    if (frameCount % 30 == 0 || toastTimer == 0) checkAchievements();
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

static bool inZone(float a, float b) { return townArea == 0 && playerX >= a && playerX <= b; }
static bool nearBoard(void)   { return townArea == 1 && playerX >= HALL_BOARD_X0 && playerX <= HALL_BOARD_X1; }
static bool nearTrophies(void) { return townArea == 1 && playerX >= HALL_TROPHY_X0 && playerX <= HALL_TROPHY_X1; }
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
    playSfx(SFX_PORTAL);
    roomX = 160.0f;
    roomY = 222.0f;
    roomPrompt = PROMPT_NONE;
    promptCooldown = false;
    menu = MENU_NONE;
    invOpen = false;
}

static int menuRowCount(void) {
    if (menu == MENU_SHOP && shopTab == 1) return NUM_PICKS - 1;
    if (menu == MENU_SHOP && shopTab == 2) return NUM_PETS;
    if (menu == MENU_STATS) return statsTab == 1 ? NUM_ACH : 1;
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

    if (kDown & KEY_B) { scene = SCENE_TOWN; playSfx(SFX_PORTAL); return; }

    bool nearNpc = roomY < 98.0f && fabsf(roomX - 160.0f) < 46.0f;
    if (!nearNpc && roomY > 122.0f) promptCooldown = false;
    if (nearNpc && !promptCooldown)
        roomPrompt = (money >= rebirthCost()) ? PROMPT_ASK : PROMPT_BROKE;
}

static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    frameCount++;
    playFrames++;
    runFrames++;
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
    if (kDown & KEY_L)      addMoney(100000);
    if (kDown & KEY_ZL) {
        if (floorNum < maxFloor()) nextFloor();
        else { generateFloor(); setToast("Digging floor %d again", floorNum); }
    }
    if (kDown & KEY_ZR) {
        sceneryAddTime(60);
        setToast("Debug: clock +1 minute");
    }
    if (kDown & KEY_SELECT) {
        const int ores[] = { TIN, LEAD, ARDITE, TITANIUM, OSMIUM, URANIUM, DRACONIUM };
        for (size_t i = 0; i < sizeof(ores) / sizeof(ores[0]); i++) inventory[ores[i]] += 20;
        setToast("Debug: potion ingredients added");
    }
#endif

    extrasTick();                                 // pets, Auto-Miner, achievements

    if (scene == SCENE_ROOM) { updateRoom(kDown, kHeld, touch, cp); goto done; }

    // ---- Menus ----
    if (menu != MENU_NONE) {
        int rows = menuRowCount();
        if (menuSel >= rows) menuSel = rows - 1;
        if (kDown & KEY_DUP)   menuSel = (menuSel + rows - 1) % rows;
        if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % rows;
        if (kDown & KEY_B)     menu = MENU_NONE;

        if (menu == MENU_SHOP) {
            if (kDown & (KEY_DLEFT | KEY_DRIGHT)) {          // switch tab
                shopTab = (shopTab + ((kDown & KEY_DRIGHT) ? 1 : 2)) % 3;
                menuSel = 0;
            } else if (kDown & KEY_A) {
                if (shopTab == 0)      buyUpgrade(shopUpgradeAt(menuSel));
                else if (shopTab == 1) craftPick(menuSel + 1);
                else                   petAction(menuSel);
            }
        } else if (menu == MENU_STATS) {
            if ((kDown & (KEY_DLEFT | KEY_DRIGHT)) && statsTab != 1) {   // board: stats <-> ores
                statsTab = statsTab == 0 ? 2 : 0;
                menuSel = 0;
            }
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
    if (townArea == 0 && playerX < 8.0f && move < 0)        { townArea = 1; playerX = 384.0f; petTopX = 400.0f; }   // walk left: Hall of Fame
    else if (townArea == 1 && playerX > 392.0f && move > 0) { townArea = 0; playerX = 16.0f;  petTopX = 0.0f; }     // walk right: back to town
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
        else if (nearBoard())    { menu = MENU_STATS; statsTab = 0; menuSel = 0; invOpen = false; }
        else if (nearTrophies()) { menu = MENU_STATS; statsTab = 1; menuSel = 0; invOpen = false; }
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
// ===================================================================
//  Pickaxe / pet shop tabs, pets, and the stats screen (Y in town)
// ===================================================================
static void fmtNum(char* out, size_t n, long long v) {
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%lld", v < 0 ? -v : v);
    int len = (int)strlen(tmp), o = 0;
    if (v < 0 && o < (int)n - 1) out[o++] = '-';
    for (int i = 0; i < len && o < (int)n - 2; i++) {
        if (i > 0 && (len - i) % 3 == 0) out[o++] = ',';
        out[o++] = tmp[i];
    }
    out[o] = '\0';
}

static void fmtTime(char* out, size_t n, long long frames) {
    long long s = frames / 60;
    snprintf(out, n, "%lld:%02lld:%02lld", s / 3600, (s / 60) % 60, s % 60);
}

static void drawTabs(const char* const* names, int count, int sel) {
    float x = 28;
    for (int i = 0; i < count; i++)
        x += drawTextf(AL_LEFT, x, 18, 0.5f, i == sel ? gold() : C2D_Color32(120, 120, 150, 255), "%s", names[i]) + 14;
}

static void drawShopTabs(void) {
    static const char* const names[3] = { "UPGRADES", "PICKAXES", "PETS" };
    drawTabs(names, 3, shopTab);
}

static void drawPickTab(void) {
    for (int i = 1; i < NUM_PICKS; i++) {
        int row = i - 1;
        float y = 42 + row * 28;
        bool sel = (row == menuSel);
        const PickInfo* pk = &PICKS[i];
        if (sel) rect(24, y - 2, 352, 26, 55, 65, 110, 255);
        else     rect(24, y - 2, 352, 26, 30, 32, 52, 255);
        rect(30, y + 3, 8, 14, pk->r, pk->g, pk->b, 255);

        bool owned = i <= pickTier, next = i == pickTier + 1;
        float w = drawTextf(AL_LEFT, 44, y - 2, 0.46f, owned || next ? white() : grey(), "%s", pk->name);
        drawTextf(AL_LEFT, 50 + w, y + 1, 0.34f, owned ? green() : grey(), "%s", pk->perkText);

        float x = 44;
        x += drawTextf(AL_LEFT, x, y + 11, 0.37f, gold(), "Damage x%d.%02d", pk->dmgPct / 100, pk->dmgPct % 100) + 10;
        if (!owned) {
            for (int j = 0; j < 3; j++) {
                int ore = pk->ing[j][0], need = pk->ing[j][1];
                if (need <= 0) continue;
                u32 col = !next ? grey() : inventory[ore] >= need ? green() : red();
                x += drawTextf(AL_LEFT, x, y + 11, 0.37f, col, "%s %d/%d", BLOCKS[ore].name, inventory[ore], need) + 8;
            }
        }
        if (i == pickTier)  drawTextf(AL_RIGHT, 368, y + 3, 0.45f, green(), "IN HAND");
        else if (owned)     drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(160, 160, 160, 255), "OWNED");
        else if (next)      drawTextf(AL_RIGHT, 368, y + 3, 0.45f, canCraftPick(i) ? green() : red(), "CRAFT");
        else                drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(110, 110, 130, 255), "LOCKED");
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: craft   B: close");
}

static void drawPetAt(float x, float y, int id, float sc) {
    const PetInfo* p = &PETS[id];
    float w = 10 * sc, h = 8 * sc;
    if (p->flies) {                                  // flapping wings
        float flap = ((frameCount / 6) % 2) ? -2 * sc : 1 * sc;
        rect(x - w / 2 - 4 * sc, y - 2 * sc + flap, 4 * sc, 3 * sc, p->r * 3 / 4, p->g * 3 / 4, p->b * 3 / 4, 255);
        rect(x + w / 2,          y - 2 * sc + flap, 4 * sc, 3 * sc, p->r * 3 / 4, p->g * 3 / 4, p->b * 3 / 4, 255);
    }
    rect(x - w / 2 - 1, y - h / 2 - 1, w + 2, h + 2, 20, 16, 24, 255);
    rect(x - w / 2, y - h / 2, w, h, p->r, p->g, p->b, 255);
    rect(x - w / 2 + 2 * sc, y - h / 2 + 2 * sc, 2 * sc, 2 * sc, 255, 255, 255, 255);
    rect(x + w / 2 - 4 * sc, y - h / 2 + 2 * sc, 2 * sc, 2 * sc, 255, 255, 255, 255);
}

// The active pet trotting (or flying) behind you in town
static void drawPetTop(void) {
    if (petActive < 0) return;
    float bob = PETS[petActive].flies ? 3.0f * sinf(frameCount * 0.1f) - 18.0f : -fabsf(2.0f * sinf(frameCount * 0.15f));
    drawPetAt(petTopX, 183 + bob, petActive, 1.4f);
}

// The active pet mining in the cave
static void drawPetBottom(void) {
    if (petActive < 0) return;
    float bob = 1.5f * sinf(frameCount * 0.12f);
    const PetInfo* p = &PETS[petActive];
    if (petTX >= 0 && !floorCleared && petTimer > p->interval - 8)   // little swing flash right before a hit
        rect(FIELD_X + petTX * BLOCK + 4, petTY * BLOCK + 4, 7, 7, 255, 240, 180, 200);
    drawPetAt(petBX, petBY + bob, petActive, 1.0f);
}

static void drawPetTab(void) {
    for (int i = 0; i < NUM_PETS; i++) {
        float y = 42 + i * 28;
        bool sel = (i == menuSel);
        const PetInfo* p = &PETS[i];
        if (sel) rect(24, y - 2, 352, 26, 55, 65, 110, 255);
        else     rect(24, y - 2, 352, 26, 30, 32, 52, 255);
        drawPetAt(38, y + 11, i, 1.0f);
        drawTextf(AL_LEFT, 52, y - 2, 0.46f, white(), "%s", p->name);
        drawTextf(AL_LEFT, 52, y + 11, 0.37f, grey(), "Mines every %d.%ds for %d%% of your tap damage%s",
                  p->interval / 60, p->interval % 60 / 6, p->dmgPct, p->canCrit ? ", can crit" : "");
        if (petActive == i)    drawTextf(AL_RIGHT, 368, y + 3, 0.45f, green(), "FOLLOWING");
        else if (petOwned[i])  drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(160, 160, 160, 255), "RESTING");
        else {
            char c[24];
            fmtNum(c, sizeof(c), p->cost);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, money >= p->cost ? green() : red(), "$%s", c);
        }
    }
    drawTextf(AL_CENTER, 200, 160, 0.38f, grey(), "Pets fly around the cave and mine on their own.");
    drawTextf(AL_CENTER, 200, 174, 0.38f, grey(), "You keep them after a rebirth. One can follow you at a time.");
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: adopt / call / rest   B: close");
}

static void statLine(float x, float y, const char* label, const char* value) {
    drawTextf(AL_LEFT, x, y, 0.42f, grey(), "%s", label);
    drawTextf(AL_RIGHT, x + 164, y, 0.42f, white(), "%s", value);
}

static void drawStats(void) {
    rect(16, 14, 368, 224, 12, 14, 26, 247);
    if (statsTab == 1) {
        drawTextf(AL_LEFT, 28, 18, 0.55f, gold(), "TROPHY HALL");
    } else {
        static const char* const names[2] = { "STATS BOARD", "ORE COLLECTION" };
        drawTabs(names, 2, statsTab == 2 ? 1 : 0);
    }
    drawTextf(AL_RIGHT, 372, 20, 0.4f, green(), "%d/%d unlocked", achCount(), NUM_ACH);

    char v[40];
    if (statsTab == 0) {
        float y = 44, d = 17;
        long long ore = 0;
        for (int t = STONE; t < NUM_TYPES; t++) ore += oreMined[t];

        fmtTime(v, sizeof(v), playFrames);            statLine(28, y + 0 * d, "Play time", v);
        fmtTime(v, sizeof(v), runFrames);             statLine(28, y + 1 * d, "This run", v);
        if (bestRebirthFrames > 0) fmtTime(v, sizeof(v), bestRebirthFrames); else snprintf(v, sizeof(v), "--");
                                                      statLine(28, y + 2 * d, "Fastest rebirth", v);
        snprintf(v, sizeof(v), "%d", rebirths);       statLine(28, y + 3 * d, "Rebirths", v);
        snprintf(v, sizeof(v), "%d", deepestAny());   statLine(28, y + 4 * d, "Deepest floor", v);
        fmtNum(v, sizeof(v), statFloors);             statLine(28, y + 5 * d, "Floors cleared", v);
        fmtNum(v, sizeof(v), statBlocks);             statLine(28, y + 6 * d, "Blocks broken", v);

        fmtNum(v, sizeof(v), ore);                    statLine(208, y + 0 * d, "Ore collected", v);
        char m[32]; fmtNum(m, sizeof(m), statEarned); snprintf(v, sizeof(v), "$%s", m);
                                                      statLine(208, y + 1 * d, "Money earned", v);
        fmtNum(v, sizeof(v), statCrits);              statLine(208, y + 2 * d, "Critical hits", v);
        fmtNum(v, sizeof(v), statPotions);            statLine(208, y + 3 * d, "Potions crafted", v);
        fmtNum(v, sizeof(v), statPicks);              statLine(208, y + 4 * d, "Pickaxes crafted", v);
        fmtNum(v, sizeof(v), statPetBlocks);          statLine(208, y + 5 * d, "Mined by pets", v);
        snprintf(v, sizeof(v), "+%d%%", achCount() * ACH_VALUE_PCT);
                                                      statLine(208, y + 6 * d, "Achievement bonus", v);

        const PickInfo* pk = &PICKS[pickTier];
        rect(28, 172, 8, 12, pk->r, pk->g, pk->b, 255);
        drawTextf(AL_LEFT, 42, 170, 0.42f, gold(), "%s  (x%d.%02d damage)", pk->name, pk->dmgPct / 100, pk->dmgPct % 100);
        if (petActive >= 0) {
            drawPetAt(32, 194, petActive, 0.9f);
            drawTextf(AL_LEFT, 42, 187, 0.42f, gold(), "Pet: %s", PETS[petActive].name);
        } else {
            drawTextf(AL_LEFT, 42, 187, 0.42f, grey(), "No pet (adopt one in the Shop)");
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: switch page   B: close");
    } else if (statsTab == 1) {
        const int VIS = 7;
        int first = menuSel - VIS / 2;
        if (first > NUM_ACH - VIS) first = NUM_ACH - VIS;
        if (first < 0) first = 0;
        for (int r = 0; r < VIS && first + r < NUM_ACH; r++) {
            int i = first + r;
            float y = 42 + r * 24;
            if (i == menuSel) rect(24, y - 2, 352, 23, 55, 65, 110, 255);
            else              rect(24, y - 2, 352, 23, 30, 32, 52, 255);
            if (achDone[i]) rect(30, y + 4, 10, 10, 120, 230, 120, 255);
            else { rect(30, y + 4, 10, 10, 90, 90, 110, 255); rect(32, y + 6, 6, 6, 30, 32, 52, 255); }
            drawTextf(AL_LEFT, 46, y - 3, 0.44f, achDone[i] ? white() : grey(), "%s", ACHS[i].name);
            drawTextf(AL_LEFT, 46, y + 9, 0.34f, grey(), "%s", ACHS[i].desc);
            if (achDone[i]) {
                drawTextf(AL_RIGHT, 368, y + 2, 0.45f, green(), "DONE");
            } else if (ACHS[i].kind == ACH_FASTREB) {
                if (bestRebirthFrames > 0) { fmtTime(v, sizeof(v), bestRebirthFrames); }
                else snprintf(v, sizeof(v), "--");
                drawTextf(AL_RIGHT, 368, y + 2, 0.4f, grey(), "best %s", v);
            } else {
                char a[24], b[24];
                long long have = achValue(i), goal = achGoal(i);
                fmtNum(a, sizeof(a), have > goal ? goal : have);
                fmtNum(b, sizeof(b), goal);
                drawTextf(AL_RIGHT, 368, y + 2, 0.4f, grey(), "%s / %s", a, b);
            }
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: scroll   B: close");
    } else {
        int n = NUM_TYPES - STONE;
        int perCol = (n + 1) / 2;
        float rowH = perCol > 0 && 165.0f / perCol < 15.0f ? 165.0f / perCol : 15.0f;
        for (int k = 0; k < n; k++) {
            int t = STONE + k;
            float x = 30 + (k / perCol) * 176, y = 42 + (k % perCol) * rowH;
            bool seen = oreMined[t] > 0;
            rect(x, y + 3, 9, 9, BLOCKS[t].r, BLOCKS[t].g, BLOCKS[t].b, seen ? 255 : 90);
            drawTextf(AL_LEFT, x + 14, y, 0.4f, seen ? white() : C2D_Color32(110, 110, 130, 255), "%s", BLOCKS[t].name);
            fmtNum(v, sizeof(v), oreMined[t]);
            drawTextf(AL_RIGHT, x + 164, y, 0.4f, seen ? green() : C2D_Color32(110, 110, 130, 255), "%s", v);
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Ore mined in total     Left/Right: switch page   B: close");
    }
}

// ===================================================================
//  Hall of Fame: the part of town left of the Seller (art in scenery.c).
//  Holds the Stats Board and the Trophy Hall, plus an empty plot that's
//  saved for a future building.
// ===================================================================
static void drawHall(void) {
    drawEmptyPlot(HALL_PLOT_X0);
    drawStatsBoard(HALL_BOARD_X0, frameCount);
    drawTrophyHall(HALL_TROPHY_X0, frameCount, achDone, NUM_ACH);

    // Numbers chalked on the board
    char a[24], b[24];
    fmtNum(a, sizeof(a), statBlocks);
    fmtNum(b, sizeof(b), statEarned);
    u32 chalk = C2D_Color32(228, 236, 226, 255);
    float bx = HALL_BOARD_X0 + 8;
    drawTextf(AL_LEFT, bx, 119, 0.34f, chalk, "Deepest: %d", deepestAny());
    drawTextf(AL_LEFT, bx, 131, 0.34f, chalk, "Blocks: %s", a);
    drawTextf(AL_LEFT, bx, 143, 0.34f, chalk, "Earned: $%s", b);
}

static void drawHallLabels(void) {
    drawTextf(AL_CENTER, (HALL_BOARD_X0 + HALL_BOARD_X1) / 2, 86, 0.5f, white(), "STATS BOARD");
    drawTextf(AL_CENTER, (HALL_TROPHY_X0 + HALL_TROPHY_X1) / 2, 80, 0.5f, gold(), "TROPHY HALL");
    drawTextf(AL_RIGHT, 396, 226, 0.36f, white(), "TOWN >");
}

static void drawShop(void) {
    rect(16, 14, 368, 224, 12, 12, 22, 247);
    drawShopTabs();
    drawTextf(AL_RIGHT, 372, 18, 0.55f, green(), "$%d", money);
    if (shopTab == 1) { drawPickTab(); return; }
    if (shopTab == 2) { drawPetTab(); return; }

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
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: buy   B: close");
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

    // Sky, sun/moon, mountains, trees and ground (changes with the day/night clock)
    if (townArea == 1) drawHallBack(frameCount);
    else               drawOutsideBack(frameCount);

    if (townArea == 1) drawHall();                                      // Hall of Fame (left of town)
    else {
    drawSellerStall(SELLER_X0);
    drawShopHouse(SHOP_X0);
    drawAlchemistHut(ALCH_X0, frameCount);
    if (rebirths >= 1) drawCavePortal(PORTAL_X0, frameCount);          // after the first rebirth
    if (rebirthUnlocked) drawRebirthTemple(DOOR_X0, frameCount);        // once unlocked
    }

    drawPlayerSprite(playerX, 190 - jumpH, frameCount);                 // can jump with B
    drawPetTop();
    if (townArea == 1) drawHallFront(frameCount);
    else               drawOutsideFront(frameCount);                    // lamp posts, fireflies

    // Building labels
    if (townArea == 1) drawHallLabels();
    else {
    drawTextf(AL_LEFT, 4, 226, 0.36f, white(), "< HALL OF FAME");
    drawTextf(AL_CENTER, 49, 100, 0.5f, white(), "SELLER");
    drawTextf(AL_CENTER, 135, 100, 0.5f, white(), "SHOP");
    drawTextf(AL_CENTER, 221, 100, 0.5f, white(), "ALCHEMIST");
    if (rebirths >= 1)   drawTextf(AL_CENTER, 302, 100, 0.5f, C2D_Color32(255, 130, 110, 255), "CAVES");
    if (rebirthUnlocked) drawTextf(AL_CENTER, 370, 100, 0.45f, purple(), "REBIRTH");
    }

    // Dark band so the HUD stays readable over a bright sky
    rect(0, 0, 400, 50, 0, 0, 0, 80);

    // Hint under the player
    const char* hint = "D-Pad / Circle Pad: walk    B: jump";
    u32 hintCol = C2D_Color32(170, 190, 170, 255);
    if (nearSeller())      { hint = "A: Sell everything"; hintCol = white(); }
    else if (nearShop())   { hint = "A: Open shop"; hintCol = white(); }
    else if (nearAlch())   { hint = "A: Alchemist"; hintCol = white(); }
    else if (nearPortal()) { hint = "X: Choose a cave"; hintCol = white(); }
    else if (nearDoor())   { hint = "X: Enter the Rebirth Room"; hintCol = purple(); }
    else if (nearBoard())    { hint = "A: Read the Stats Board"; hintCol = white(); }
    else if (nearTrophies()) { hint = "A: Look at your trophies"; hintCol = gold(); }
    else if (townArea == 1)  { hint = "Walk right to go back to town"; }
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
    {   // day/night clock
        int secs = scenerySecsToSwitch();
        bool nightNow = sceneryIsNight();
        drawTextf(AL_CENTER, 200, 26, 0.4f, nightNow ? C2D_Color32(170, 190, 255, 255) : C2D_Color32(255, 225, 140, 255),
                  "%s  %d:%02d", nightNow ? "Sunrise in" : "Sunset in", secs / 60, secs % 60);
    }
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
    if (menu == MENU_STATS)  drawStats();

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

    drawRebirthRoomBackdrop(frameCount);     // banners, light shafts, carpet, mist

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

    // Cave walls on both sides; the look changes with the cave and the depth
    int theme = mineTheme(curCave, floorNum);
    drawMineSides(theme, FIELD_X, COLS * BLOCK, frameCount);
    drawMineFrame(theme, FIELD_X, COLS * BLOCK);

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int t = grid[y][x];
            if (t == EMPTY) {                                // dug out: show the cave's back wall
                C2D_DrawRectSolid(FIELD_X + x * BLOCK, y * BLOCK, 0.0f, BLOCK - 1, BLOCK - 1, mineEmptyColor(theme));
                continue;
            }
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

    drawPetBottom();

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
    C2D_Init(8192);                     // the pixel-art scenery draws a lot of small rectangles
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

        sceneryUpdate();
        update(kDown, kHeld, touch, cp);

        // Music: silent during the rebirth explosion, then by location
        int track = MUS_HAVEN;
        if (fxTimer > 0)               track = MUS_NONE;
        else if (scene == SCENE_ROOM)  track = MUS_ROOM;
        else if (curCave >= 1)         track = MUS_CAVE1;
        audioUpdate(track);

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