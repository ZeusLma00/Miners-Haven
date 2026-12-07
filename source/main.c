// Miner's Haven - 3DS homebrew
// Top screen: town (Marketplace, Shop, Alchemist, caves, Rebirth Room) and HUD.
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
#include "font.h"
#include "scenery.h"
#include "cavefx.h"
#include "blockart.h"
#include "riverside.h"
#include "title.h"

// Debug cheats (set to 0 before you release):
//   ZL = open/close the cheat menu (New 3DS only). Pick a cheat with
//   Up/Down and press A; B or ZL closes it.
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
#define PLAYER_DMG_PCT        90     // all tap/hold damage (and pets, Auto-Miner, Shockwave, which use it) x0.90; 100 = old damage
#define CRIT_MULT             20     // critical click = this many times damage (+2 per Crit Power level)
#define CRIT_SPLASH           7      // extra neighboring blocks a crit breaks
#define OPEN_CELLS            8      // empty "cave pockets" per floor (0 = completely full floors)
#define PLAYER_SPEED          3.0f   // walking speed in town (pixels per frame)

#define HP_PER_FLOOR_PCT      2      // block health grows this many % per floor
#define FADE_IN_MIN_PCT       8      // a new ore starts at this % of its normal frequency...
#define FADE_OUT_FLOORS       6      // ...and an ore thins out over its last few floors

#define REBIRTH_BASE_COST     100000
#define REBIRTH_COST_GROWTH   1.65   // past the REBIRTH_COSTS table, each rebirth costs this many times the last (no cap)
#define REBIRTH_DMG_MULT      2      // permanent damage multiplier per rebirth
#define UPGRADE_REBIRTH_PCT   175    // upgrade prices x(this %) per rebirth, compounding, so the Shop stays meaningful
#define IDLE_PCT_PER_HOUR     2      // away from the game: +2% of your money per hour (on load)...
#define IDLE_MAX_HOURS        24     // ...counting at most this many hours (max +48%)
#define REBIRTH_HP_PCT        160    // block health grows this % per rebirth, compounding (Click Damage doubles, so each rebirth nets ~1.25x)
#define REBIRTH_MONEY_PCT     150    // permanent sell value multiplier per rebirth (150 = 1.5x)
#define REBIRTH_UNLOCK_FLOOR  100    // clearing this floor unlocks rebirthing
#define REBIRTH_DECLINE_FLOOR 76     // saying "no" sends you back to this floor (if you were deeper)
#define REBIRTH_KEEPS_POTIONS 1      // 1 = potions survive a rebirth, 0 = they reset too

#define UPGRADE_SOFT_LEVEL      15   // past this level, upgrade prices grow slower...
#define UPGRADE_LATE_GROWTH_PCT 60   // ...using only this % of the normal growth (1.33 -> 1.20)
#define UPGRADE_COST_PCT        400  // every upgrade price x4.00 (100 = table prices)

#define POTION_FRAMES         (60 * 60 * 15)   // potion lasts 15 minutes
#define ORE_VALUE_PCT         85     // every ore sells for this % of its table price (100 = full price)
#define LUCKY_BASE_PERMILLE   50              // base chance a broken block drops a pricier ore (5%)

#define GOLDEN_FLOOR_PERMILLE 40     // chance a normal floor is a GOLDEN FLOOR (4%): every block is one valuable ore
#define GOLDEN_MIN_FLOOR      3      // no golden floors before this floor
#define COMBO_TAU             90     // combo meter: each hit adds 1 and fades out over about this many frames (1.5s)
#define COMBO_RESET_FRAMES    45     // no hit for this long (0.75s) and the combo drops to zero
#define COMBO_HOLD_WEIGHT     50     // a held (Fast Clicks) tap fills the meter this % as much as a real tap
#define COMBO_MAX             14     // meter cap
#define CART_BASE_PCT         75     // Mine Cart pays this % + 5% per level (Lv 1 = 80% ... Lv 5 = 100%)
#define DEPTH_DELAY           90     // top screen follows you down once you've mined for a bit with no town buttons (1.5s)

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
//  These are DEPTHS, not the floor number you see: Frost, Fungal and
//  Celestial World show floors 1-200, 1-250 and 1-300 but sit at depth
//  101-200, 151-250 and 201-300 (CaveInfo.depthOffset/depthFloors). A world's own ores (Frostite..
//  Everfrost, Mycelite..Bloomstone, Astralite..Celestium) never spawn in
//  an earlier world: see oreHome().
// ===================================================================
enum {
    EMPTY, STONE, COAL, IRON, COPPER,                       // floors 1-25
    TIN, LEAD, ARDITE,                                      // floors 26-50
    GOLD, DIAMOND, COBALT, OBSIDIAN, QUARTZ,                // floors 51-75
    TITANIUM, OSMIUM, URANIUM, DRACONIUM,                   // floors 76-100
    MITHRIL, ADAMANTITE, ORICHALCUM,                        // floors 101-125 (Rebirth Cave)
    STARMETAL, VOIDSTONE, ETERNIUM,                         // floors 126-150 (Rebirth Cave)
    FROSTITE, GLACIUM, CRYOLITE,                            // floors 151-175 (Rebirth Cave 2, frost)
    RIMESTEEL, AURORIUM, EVERFROST,                         // floors 176-200 (Rebirth Cave 2)
    MYCELITE, SPORITE, VENOMITE,                            // floors 201-225 (Rebirth Cave 3, fungal)
    LUMINITE, TOXIUM, BLOOMSTONE,                           // floors 226-250 (Rebirth Cave 3)
    ASTRALITE, SOLARIUM, LUNARITE,                          // floors 251-275 (Rebirth Cave 4, celestial)
    COSMIUM, NEBULITE, CELESTIUM,                           // floors 276-300 (Rebirth Cave 4)
    NUM_TYPES
};
_Static_assert(NUM_TYPES == ORE_ART_COUNT, "every ore needs a texture in blockart_data.c (tools/blockart_gen.py)");
#define FROST_FIRST_ORE     FROSTITE     // first ore that belongs to Frost World (see oreHome)
#define FUNGAL_FIRST_ORE    MYCELITE
#define CELESTIAL_FIRST_ORE ASTRALITE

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
    { "Draconium",  200,  40, 160,   24,   600,    76,  175,  100,   6 },

    { "Mithril",    110, 170, 255,   28,   700,   101,  150,  115,  12 },
    { "Adamantite",  40, 160,  90,   32,   900,   101,  175,  120,  10 },
    { "Plutonium", 240, 150, 120,   30,   800,   101,  125,  124,  12 },

    { "Starmetal",  250, 250, 140,   36,  1200,   126,  200,  135,  12 },
    { "Voidstone",   25,  10,  60,   40,  1500,   126,  200,  145,   8 },
    { "Eternium",   240, 240, 255,   46,  2200,   126,  225,  150,   5 },

    // Rebirth Cave 2 (frost)
    { "Frostite",   180, 230, 255,   50,  2600,   101,  200,  158,  22 },
    { "Glacium",    110, 195, 235,   54,  3000,   101,  200,  165,  16 },
    { "Cryolite",   225, 248, 255,   58,  3600,   101,  200,  172,  10 },

    { "Rimesteel",  150, 170, 215,   62,  4200,   151,  225,  185,  18 },
    { "Aurorium",   110, 255, 190,   66,  5000,   151,  225,  192,  12 },
    { "Everfrost",   80, 130, 255,   72,  6200,   151, 9999,  200,   7 },

    // Rebirth Cave 3 (fungal)
    { "Mycelite",   205, 180, 145,   76,  7000,   151,  250,  208,  22 },
    { "Sporite",    170, 220,  80,   82,  8500,   151,  250,  215,  16 },
    { "Venomite",   110, 200,  40,   88, 10000,   151,  250,  222,  10 },

    { "Luminite",   215, 255, 140,   94, 12000,   201,  275,  235,  18 },
    { "Toxium",      80, 255,  60,  100, 14000,   201,  275,  242,  12 },
    { "Bloomstone", 255, 120, 200,  108, 17000,   201, 9999,  250,   7 },

    // Rebirth Cave 4 (celestial)
    { "Astralite",  180, 160, 255,  116, 20000,   201,  300,  258,  22 },
    { "Solarium",   255, 210,  80,  124, 24000,   201,  300,  265,  16 },
    { "Lunarite",   215, 225, 240,  134, 30000,   201,  300,  272,  10 },

    { "Cosmium",    140,  90, 255,  144, 34000,   251, 9999,  285,  18 },
    { "Nebulite",   255, 110, 220,  156, 42000,   251, 9999,  292,  12 },
    { "Celestium",  255, 250, 200,  170, 55000,   251, 9999,  300,   6 },
};

// ===================================================================
//  Caves, shown to the player as "worlds". Cave 0 is the normal mine.
//  Each rebirth unlocks the next one (rebirth 1 -> Crimson World, ...).
//  To add a cave: raise NUM_CAVES, add a row, a theme in scenery.c
//  (mineTheme) and a music area in sound.c (MUS_CAVEn + PLAYLIST row).
//  Renaming a cave loses its floor in old saves.
// ===================================================================
#define NUM_CAVES 5

typedef struct {
    const char* name;
    int minFloor;     // first floor shown (every world starts at floor 1)
    int maxFloor;
    int depthOffset;  // floor F of this world is as deep as Haven-scale floor F + depthOffset (ores, block health)
    int hpPct;        // ore health multiplier
    int valuePct;     // ore value multiplier
    int tintPct;      // how strongly blocks are tinted
    u8 tr, tg, tb;    // tint color
    int depthFloors;  // how many depths the world spans; its maxFloor floors are stretched over them (Frost: 200 floors over depth 101-200)
} CaveInfo;

static const CaveInfo CAVES[NUM_CAVES] = {
    //  name             min  max  depth  hp%  val%  tint  color
    { "Haven World",       1, 100,    0, 100, 100,  0,   0,   0,   0, 100 },
    { "Crimson World",     1, 150,    0, 225, 175, 45, 150,   8,   8, 150 },   // dark red
    { "Frost World",       1, 200,  100, 350, 225, 30, 120, 200, 255, 100 },   // icy blue  (depth 101-200)
    { "Fungal World",      1, 250,  150, 550, 300, 30, 110, 230,  60, 100 },   // toxic green (depth 151-250)
    { "Celestial World",   1, 300,  200, 800, 400, 25, 235, 200, 255, 100 },   // starlight (depth 201-300)
};
// Names the caves had in older saves (before they were called worlds), so those saves still load
static const char* const CAVE_OLD_NAMES[NUM_CAVES] = {
    "Normal Cave", "Rebirth Cave 1", "Rebirth Cave 2", "Rebirth Cave 3", "Rebirth Cave 4",
};

// ===================================================================
//  Upgrades
// ===================================================================
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_HOLDDMG, UP_CRIT, UP_VALUE, UP_CART,
       UP_LUCK, UP_CRITPOW, UP_PETDMG, UP_CHEST, NUM_UPGRADES };

typedef struct {
    const char* name;
    int baseCost;
    double growth;   // cost is multiplied by this for each level bought
    int maxLevel;      // max level before any rebirth
    int capPerRebirth; // ...plus this many levels per rebirth
    int hardCap;       // ...but never above this
} UpgradeInfo;

static const UpgradeInfo UPGRADES[NUM_UPGRADES] = {
    { "Backpack",          8, 1.25, 40, 0, 40 },
    { "Click Damage",     20, 1.25, 80, 20, 400 },   // taps and held (Fast Clicks) taps: +0.5 damage per level
    { "Fast Clicks",      60, 1.45, 20, 0, 20 },   // unlocks hold-to-tap; Lv 10 = 12 taps/sec, Lv 20 = 24
    { "Fast Click Damage", 90, 1.33, 40, 0, 40 },  // RETIRED: merged into Click Damage, hidden, refunded on load
    { "Crit Chance",      80, 1.40, 25, 0, 25 },
    { "Ore Value",       500, 1.80, 15, 3, 60 },   // +10% sell value per level
    { "Mine Cart",      2500, 3.00,  5, 0, 5 },    // auto-sells a full backpack
    { "Lucky Find",      150, 1.45, 20, 0, 20 },   // +0.5% chance a block drops a pricier ore, per level
    { "Crit Power",      400, 1.50, 15, 0, 15 },   // crits hit +CRIT_POWER_PER harder per level
    { "Pet Training",   2500, 1.50, 20, 0, 20 },   // pets hit +5% harder per level
    { "Treasure Hunter",1500, 1.50, 15, 0, 15 },   // +2% chance a floor has a treasure chest, per level
};
#define CRIT_POWER_PER  2     // Crit Power: crit multiplier added per level
#define LUCK_UP_PERMILLE 5     // Lucky Find: +0.5% lucky drops per level
#define PET_TRAIN_PCT    5     // Pet Training: +5% pet damage per level
#define CHEST_UP_PCT     2     // Treasure Hunter: +2% chest chance per level

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 8 * lv; }
static int tapDmgAt(int lv)   { return DMG_SCALE * (2 + lv) / 2; }      // 1.0, 1.5, 2.0, 2.5... (+0.5 per level)
static int critAt(int lv)     { return 5 * lv; }                        // per-mille: level 1 = 0.5%
static int valueAt(int lv)    { return 1000 + 100 * lv; }               // per-mille: +10% per level
static int intervalAt(int lv) {      // QUARTER-frames between held taps (240 = 1 sec); 0 = off
    if (lv <= 0) return 0;
    if (lv <= 10) return 4 * (45 - 4 * lv);   // Lv 1-10: same as before, Lv 10 = 20 (12 taps/sec)
    int v = 20 - (lv - 10);                   // Lv 11-20: 19 ... 10 (24 taps/sec)
    return v < 10 ? 10 : v;
}
// Combo meter: fast, steady tapping fills it; each tier multiplies your tap damage
#define NUM_COMBO_TIERS 4
static const int COMBO_NEED[NUM_COMBO_TIERS] = { 0, 4, 7, 10 };       // meter needed (4 taps/sec holds ~6, 6.7 taps/sec ~10)
static const int COMBO_PCT[NUM_COMBO_TIERS]  = { 100, 110, 120, 130 }; // tap damage %
static int rateTenthsAt(int lv) {                                       // taps/sec * 10
    int iv = intervalAt(lv);
    return iv ? 2400 / iv : 0;
}

// ===================================================================
//  Potions (crafted at the Alchemist from ores in your backpack)
// ===================================================================
enum { PK_FAST, PK_MONEY, PK_LUCK, NUM_PKINDS };
enum { POT_FAST2, POT_MONEY2, POT_LUCK2, POT_FAST3, POT_MONEY3, POT_LUCK3,
       POT_FAST4, POT_MONEY4, POT_LUCK4, POT_FAST5, POT_MONEY5, POT_LUCK5, NUM_POTIONS };
#define NUM_CRAFTABLE 6        // potions 0-5 are brewed; the x4 / x5 ones are only sold by the traveling merchant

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
    // Traveling merchant only (no recipe)
    { "Quadruple Fast Clicks Potion", PK_FAST,  4, {{0, 0}} },
    { "Quadruple Money Potion",       PK_MONEY, 4, {{0, 0}} },
    { "Quadruple Luck Potion",        PK_LUCK,  4, {{0, 0}} },
    { "Quintuple Fast Clicks Potion", PK_FAST,  5, {{0, 0}} },
    { "Quintuple Money Potion",       PK_MONEY, 5, {{0, 0}} },
    { "Quintuple Luck Potion",        PK_LUCK,  5, {{0, 0}} },
};

// ===================================================================
//  Game state
// ===================================================================
static int grid[ROWS][COLS];
static int hp[ROWS][COLS];
static int maxHp[ROWS][COLS];

static int  floorNum = 1;
static int  curCave = 0;
static int  caveFloor[NUM_CAVES] = { 1, 1, 1, 1, 1 };   // = each cave's minFloor
static long long money = 0;
static long long savedAt;               // time() of the last save (idle money)
static int  inventory[NUM_TYPES];
static int  upgradeLevel[NUM_UPGRADES];
static int  rebirths = 0;
static bool rebirthUnlocked = false;
static bool cavesPortalCheat = false;   // debug cheat: Caves portal shows before the first rebirth
static bool cavesAllCheat = false;      // debug cheat: every cave is open in the Caves portal
static int  potions[NUM_POTIONS];
static int  potMult[NUM_PKINDS];       // active multiplier (0 = none)
static int  potFrames[NUM_PKINDS];     // frames left

static int  targetsLeft;
static bool floorCleared;
static int  clearTimer;
static int  pool[NUM_TYPES], poolN;    // ores that can spawn on the current floor

enum { MENU_NONE, MENU_SHOP, MENU_ALCH, MENU_CAVES, MENU_STATS, MENU_CHEAT, MENU_SELL, MENU_QUEST, MENU_FISH, MENU_MERCHANT, MENU_FISHLOG };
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
static bool  goldenFloor;              // every block on this floor is one valuable ore
static int   goldenOre;                // ...this one
static bool  forceGolden;              // debug cheat: the next generateFloor() is golden
static int   statGolden;               // golden floors found
static float comboMeter;               // combo meter (each hit adds 1, fades over COMBO_TAU frames)
static int   comboIdle = 999;          // frames since your last hit
static bool  cartOn = true;            // Mine Cart auto-sell switch (Select)
static bool  cartWarned;               // told you the cart left your pickaxe ores alone
static int   cartTimer;                // frames into the cart's trip on the top screen (0 = parked)
static float topCam;                   // top screen: 0 = town, 1 = depth view
static float depthScroll = 1.0f;       // floor the depth view is centered on (eases toward floorNum)
static int   townInputAge = 9999;      // frames since you last pressed a town button
static int   mineTapAge = 9999;        // frames since you last touched the mine
static bool  depthAuto = true;         // L: let the top screen follow you down while you mine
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
#define DMG_CAP               60000000    // x30 crit still fits in an int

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

#define NUM_PETS 5
#define PET_SLOT2_COST 5000000   // one-time Shop buy: a second pet can follow you
static const PetInfo PETS[NUM_PETS] = {
    { "Mole",        140, 100,  80,    2500, 180,  50, 1.0f, false, false },
    { "Bat",          90,  70, 120,   30000, 120,  60, 2.0f, true,  false },
    { "Rock Golem",  150, 150, 140,  300000,  90, 100, 0.8f, false, false },
    { "Baby Dragon", 230,  90,  60, 3000000,  60, 150, 1.8f, true,  true  },
    { "Crystal Fox", 120, 200, 255, 25000000, 45, 200, 2.4f, false, true  },
};

// ---- Pet levels: a following pet earns XP for every block you mine, and
//      extra for blocks it breaks itself. Each level adds pet damage, and
//      at PET_ABILITY_LEVEL the pet learns its special ability. ----
#define PET_MAX_LEVEL      10
#define PET_ABILITY_LEVEL  5
#define PET_XP_PER_LEVEL   150   // XP to reach level L = 150 * (L-1)^2  (Lv 5 = 2,400, Lv 10 = 12,150)
#define PET_XP_BLOCK       1     // any block mined while the pet follows you
#define PET_XP_OWN_BLOCK   3     // extra for a block the pet broke itself
#define PET_DMG_PER_LEVEL  10    // +10% pet damage per level above 1
#define PET_ECHO_PCT       50    // Bat: the 4 neighbors take this % of each hit
#define PET_SMASH_EVERY    4     // Rock Golem: every 4th hit...
#define PET_SMASH_MULT     5     // ...deals 5x damage
enum { PAB_CHESTS, PAB_ECHO, PAB_SMASH, PAB_FIRE, PAB_GEMS };   // = pet index in PETS[]
typedef struct { const char* name; const char* text; } PetAbility;
static const PetAbility PET_ABILITY[NUM_PETS] = {   // same order as PETS[]
    { "Treasure Nose", "treasure chests show up twice as often" },
    { "Echo Screech",  "hits also chip the 4 blocks around it" },
    { "Boulder Smash", "every 4th hit deals 5x damage" },
    { "Fire Breath",   "hits also burn the blocks left and right" },
    { "Gem Sense",     "blocks it breaks drop 2 ore" },
};

// ---- Treasure chests: a rare block that drops cash, a potion, or both ----
#define CHEST_FLOOR_PCT   30    // chance a floor has a chest (x2 with the Mole's Treasure Nose)
#define CHEST_CASH_ORES   30    // Basic chest cash = about this many of the floor's priciest ore
#define CHEST_POTION_PCT  30    // loot: potion only
#define CHEST_BOTH_PCT    20    // loot: cash + potion (the rest: cash only)

// Chest rarities: rolled when the chest appears. Rarer chests are tougher
// and hold more money; Elite and Godly always hold cash AND a potion.
typedef struct {
    const char* name;
    int chance;          // out of 1000
    int cashPct;         // cash multiplier, 100 = x1
    int hpMult;          // times tougher than the block it replaced
    u8 wood[3], trim[3]; // box and band colors
} ChestRarity;
enum { CR_BASIC, CR_SILVER, CR_GOLD, CR_ELITE, CR_GODLY, NUM_CHEST_RARITIES };
static const ChestRarity CHEST_RARITY[NUM_CHEST_RARITIES] = {
    { "Basic",  550,   100, 3, {150,  95,  45}, {140, 140, 150} },
    { "Silver", 250,   250, 4, {125,  85,  50}, {215, 225, 240} },
    { "Gold",   130,   600, 5, {140,  80,  35}, {255, 205,  60} },
    { "Elite",   55,  1500, 6, { 90,  45, 130}, {255, 205,  60} },
    { "Godly",   15,  4000, 8, {235, 240, 255}, { 90, 230, 255} },
};

// ===================================================================
//  Achievements. Each one unlocked adds ACH_VALUE_PCT% ore value.
//  To add one: add a row (the id is what the save file remembers, so
//  never change an id once it's been released).
// ===================================================================
enum { ACH_BLOCKS, ACH_FLOOR, ACH_EARNED, ACH_ORE, ACH_CRITS, ACH_POTIONS,
       ACH_PICK, ACH_PETS, ACH_REBIRTHS, ACH_FASTREB, ACH_BOSSES, ACH_PETMAX };   // ACH_PETMAX: pets at max level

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
    { "fast_reb",     "Speedrunner",          "Rebirth within 1 hour",            ACH_FASTREB,  60,        0 },
    { "blocks_250k",  "Continental Drift",    "Break 250,000 blocks",             ACH_BLOCKS,   250000,    0 },
    { "floor_300",    "Edge of the Stars",    "Reach Celestial World floor 300",  ACH_FLOOR,    300,       0 },
    { "money_1t",     "Trillionaire",         "Earn $1 trillion in total",        ACH_EARNED,   1000000000000LL, 0 },
    { "ore_celestium","Starborn",             "Mine 25 Celestium",                ACH_ORE,      25,        CELESTIUM },
    { "boss_10",      "Boss Slayer",          "Defeat 10 bosses",                 ACH_BOSSES,   10,        0 },
    { "boss_50",      "Titan Breaker",        "Defeat 50 bosses",                 ACH_BOSSES,   50,        0 },
    { "petmax_1",     "Best in Show",         "Raise a pet to max level",         ACH_PETMAX,   1,         0 },
    { "petmax_all",   "Legendary Tamer",      "Raise every pet to max level",     ACH_PETMAX,   NUM_PETS,  0 },
    { "reb_15",       "Eternal Return",       "Rebirth 15 times",                 ACH_REBIRTHS, 15,        0 },
};
#define NUM_ACH ((int)(sizeof(ACHS) / sizeof(ACHS[0])))

// ---- Pickaxe, pet, achievement and stats state ----
static int  pickTier;                  // index into PICKS (0 = Wooden)
static bool petOwned[NUM_PETS];
static int  petActive = -1;            // -1 = no pet out
static int  petActive2 = -1;           // second pet (needs the Second Pet Slot)
static int  petXp[NUM_PETS];           // pet levels come from this (saved as petxp.<name>)
static int  petHits[NUM_PETS];         // Rock Golem's Boulder Smash counter
static int  chestX = -1, chestY = -1;  // treasure chest on this floor (-1 = none)
static int  chestRarity;               // CR_* of that chest
static bool gemBonus;                  // true while a Crystal Fox with Gem Sense is hitting
static bool petSlot2;                  // bought the Second Pet Slot (kept on rebirth)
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
static int   alchTab;                  // Alchemist: 0 brew, 1 merchant potions
static int   statFish;                 // fish caught (Riverside)
static int   fishLure;                 // Golden Lure casts left
#define FISH_SPECIES 12
static int   fishCaught[FISH_SPECIES];  // Fish Log: how many of each fish you've landed (FISH[] order)
static int   fishRewards;               // Fish Log milestone rewards already given (bit mask, FL_* below)
#define ANGLER_VALUE_PCT 5              // Master Angler (every fish in the log): ore sells for +5% forever
static const char* fishName(int i);     // FISH[i].name (the table is in the Riverside section)
static int   merchantNight = -1;       // night (sceneryDayNumber) the merchant's stock belongs to
static int   merchantBought;           // sold-out slots of that night (bit mask)
static int   merchantRolled = -1;      // night the deals[] array was filled for (not saved)
static int   merchantForced = -1;      // debug cheat: the merchant comes this night
static int   statsTab;                 // 0 stats, 1 achievements (Trophy Hall), 2 ores
static bool  resetConfirm;             // "wipe your save?" box is open on the Stats Board
static int   autoTimer;
static float petBX = 160.0f, petBY = 120.0f;   // pet on the bottom screen
static float petTopX = 180.0f;                  // pet in town
static int   petTX = -1, petTY = -1, petTimer;  // block the pet is mining
static float pet2BX = 160.0f, pet2BY = 120.0f, pet2TopX = 160.0f;   // same for the second pet
static int   pet2TX = -1, pet2TY = -1, pet2Timer;
static bool  petFaceL, pet2FaceL;               // which way the pets face in the cave

static bool hasPerk(int perk) {
    for (int i = 1; i <= pickTier && i < NUM_PICKS; i++)
        if (PICKS[i].perk == perk) return true;
    return false;
}
static int petXpFor(int lv) { return PET_XP_PER_LEVEL * (lv - 1) * (lv - 1); }
static int petLevel(int id) {
    int lv = 1;
    while (lv < PET_MAX_LEVEL && petXp[id] >= petXpFor(lv + 1)) lv++;
    return lv;
}
static bool petAbilityOn(int id) { return id >= 0 && id < NUM_PETS && PET_ABILITY[id].name && petLevel(id) >= PET_ABILITY_LEVEL; }
static void petGainXp(int id, int xp);   // defined next to breakBlock()
static bool petAbilityActive(int ab) {   // a following pet has learned this ability
    return (petActive == ab && petAbilityOn(ab)) || (petActive2 == ab && petAbilityOn(ab));
}
static int achCount(void) {
    int n = 0;
    for (int i = 0; i < NUM_ACH; i++) if (achDone[i]) n++;
    return n;
}

// ===================================================================
//  Wardrobe: characters, hats, outfits and pickaxe skins. Cosmetic only.
//  Unlocked by achievements, bosses, worlds and other progress; worn in
//  the Shop's WARDROBE tab. Art is in scenery.c (same order as here).
// ===================================================================
enum { UL_FREE, UL_ACH, UL_WORLD, UL_BOSSES, UL_GOLDEN, UL_FISH, UL_ALLACH };
enum { LOOK_CHAR, LOOK_HAT, LOOK_OUTFIT, LOOK_PICK, NUM_LOOK_SLOTS };
typedef struct {
    const char* name;
    int kind;            // UL_*
    const char* ach;     // UL_ACH: achievement id
    int n;               // UL_WORLD: cave, UL_BOSSES/GOLDEN/FISH: how many
    const char* how;     // shown while it's locked
} LookInfo;

static const LookInfo LOOK_CHARS[NUM_CHARACTERS] = {
    { "Max the Miner",        UL_FREE,   0, 0,  "" },
    { "Ruby the Prospector",  UL_ACH,    "floor_50", 0, "Reach floor 50" },
    { "Brokk the Dwarf",      UL_ACH,    "reb_1", 0, "Rebirth once" },
    { "Yuki the Yeti",        UL_WORLD,  0, 2,  "Reach Frost World" },
    { "Spore the Shroomling", UL_WORLD,  0, 3,  "Reach Fungal World" },
    { "Bolt the Robot",       UL_BOSSES, 0, 10, "Defeat 10 bosses" },
    { "Nova the Star Knight", UL_WORLD,  0, 4,  "Reach Celestial World" },
};
static const LookInfo LOOK_HATS[NUM_HATS] = {
    { "Miner Helmet",  UL_FREE,   0, 0, "" },
    { "No Hat",        UL_FREE,   0, 0, "" },
    { "Cowboy Hat",    UL_ACH,    "floor_25", 0, "Reach floor 25" },
    { "Wool Beanie",   UL_ACH,    "money_1m", 0, "Earn $1,000,000 in total" },
    { "Viking Helm",   UL_BOSSES, 0, 1, "Defeat your first boss" },
    { "Wizard Hat",    UL_ACH,    "potion_25", 0, "Craft 25 potions" },
    { "Fox Ears",      UL_ACH,    "pet_all", 0, "Adopt every pet" },
    { "Top Hat",       UL_ACH,    "money_100m", 0, "Earn $100,000,000 in total" },
    { "Royal Crown",   UL_ACH,    "boss_50", 0, "Defeat 50 bosses" },
    { "Halo",          UL_ACH,    "floor_300", 0, "Reach Celestial World floor 300" },
};
static const LookInfo LOOK_OUTFITS[NUM_OUTFITS] = {
    { "Classic Overalls",  UL_FREE,   0, 0, "" },
    { "Forest Ranger",     UL_ACH,    "blocks_1k", 0, "Break 1,000 blocks" },
    { "Fisher's Raincoat", UL_FISH,   0, 25, "Catch 25 fish" },
    { "Diamond Suit",      UL_ACH,    "ore_diamond", 0, "Mine 50 Diamonds" },
    { "Shadow Ninja",      UL_ACH,    "crit_1000", 0, "Land 1,000 critical hits" },
    { "Dragon Scale",      UL_ACH,    "ore_draconium", 0, "Mine 25 Draconium" },
    { "Speedrunner",       UL_ACH,    "fast_reb", 0, "Rebirth within 1 hour" },
    { "Golden Suit",       UL_GOLDEN, 0, 10, "Find 10 golden floors" },
    { "Royal Robes",       UL_ACH,    "reb_5", 0, "Rebirth 5 times" },
    { "Starweave",         UL_ACH,    "ore_celestium", 0, "Mine 25 Celestium" },
};
static const LookInfo LOOK_PICKS[NUM_PICKSKINS] = {
    { "Iron Pick",      UL_FREE,   0, 0, "" },
    { "Golden Pick",    UL_ACH,    "pick_1", 0, "Craft your first pickaxe" },
    { "Candy Cane",     UL_ACH,    "pet_1", 0, "Adopt a pet" },
    { "Crystal Pick",   UL_ACH,    "floor_100", 0, "Reach floor 100" },
    { "Flame Pick",     UL_ACH,    "crit_100", 0, "Land 100 critical hits" },
    { "Bone Pick",      UL_BOSSES, 0, 25, "Defeat 25 bosses" },
    { "Eternium Edge",  UL_ACH,    "pick_max", 0, "Craft the Eternium Pickaxe" },
    { "Starfall Pick",  UL_ACH,    "money_1t", 0, "Earn $1 trillion in total" },
    { "Prism Pick",     UL_ALLACH, 0, 0, "Unlock every achievement" },
};
static const LookInfo* const LOOKS[NUM_LOOK_SLOTS] = { LOOK_CHARS, LOOK_HATS, LOOK_OUTFITS, LOOK_PICKS };
static const int LOOK_N[NUM_LOOK_SLOTS] = { NUM_CHARACTERS, NUM_HATS, NUM_OUTFITS, NUM_PICKSKINS };
static const char* const LOOK_SLOT_NAMES[NUM_LOOK_SLOTS] = { "CHARACTER", "HAT", "OUTFIT", "PICKAXE SKIN" };

static int  lookSel[NUM_LOOK_SLOTS];       // what you wear (saved as look.*)
static int  wardBrowse[NUM_LOOK_SLOTS];    // what the Wardrobe shows (can be a locked try-on)
static u32  lookSeen[NUM_LOOK_SLOTS];      // bit per item: already announced (saved)
static bool looksCheat;                    // debug: every look unlocked (not saved)

// ===================================================================
//  Helpers
// ===================================================================
#define MONEY_CAP 1000000000000000000LL   // 10^18: only an overflow guard, money is 64-bit

static const CaveInfo* cave(void) { return &CAVES[curCave]; }
static int maxFloor(void)      { return cave()->maxFloor; }
static int backpackCap(void)   { return packCapAt(upgradeLevel[UP_PACK]); }
static int critPermille(void)  {
    return critAt(upgradeLevel[UP_CRIT]) + (hasPerk(PERK_CRIT) ? CRIT_PERK_PERMILLE : 0)
         + (hasPerk(PERK_MASTER) ? MASTER_CRIT_PERMILLE : 0);
}

static int critMult(void) { return CRIT_MULT + CRIT_POWER_PER * upgradeLevel[UP_CRITPOW]; }

static int damageMult(void) {
    long long m = 1;
    for (int i = 0; i < rebirths; i++) { m *= REBIRTH_DMG_MULT; if (m > 100000000) break; }
    return (int)m;
}
static int scaleDmg(int base) {     // rebirth bonus and pickaxe applied to an upgrade's damage
    long long d = (long long)base * damageMult() * PICKS[pickTier].dmgPct / 100;
    d = d * PLAYER_DMG_PCT / 100;      // overall damage tuning
    if (d < DMG_SCALE) d = DMG_SCALE;  // never below 1.0, so a fresh game still breaks Stone in one tap
    return d > DMG_CAP ? DMG_CAP : (int)d;
}
static int tapDamage(void)  { return scaleDmg(tapDmgAt(upgradeLevel[UP_DAMAGE])); }
static int holdDamage(void) { return tapDamage(); }   // Click Damage covers held taps too

static int potionMultOf(int kind) { return potFrames[kind] > 0 ? potMult[kind] : 1; }

static int holdInterval(void) {        // quarter-frames between held taps (0 = Fast Clicks not unlocked)
    int iv = intervalAt(upgradeLevel[UP_SPEED]);
    if (iv <= 0) return 0;
    iv /= potionMultOf(PK_FAST);
    return iv < 4 ? 4 : iv;                // potions can push it up to 1 tap per frame
}

static int moneyPct(void) {            // permanent rebirth bonus, 100 = no bonus
    long long p = 100;
    for (int i = 0; i < rebirths; i++) { p = p * REBIRTH_MONEY_PCT / 100; if (p > 1000000) break; }
    return (int)p;
}
// Town weather events (drawn in riverside.c, run in the Riverside section): ore sells for more for a while
#define WX_GOLD_PCT      150    // Gold Rush: ore sells for +50%...
#define WX_GOLD_SECS     180    // ...for 3 minutes
#define WX_METEOR_PCT    200    // Meteor Shower: ore sells for double...
#define WX_METEOR_SECS   90     // ...for 90 seconds
#define WX_GAP_MIN_SECS  720    // the next event comes 12-24 minutes of play after the last one
#define WX_GAP_MAX_SECS  1440   // (about +7% income on average if you sell during them)
static int wxKind, wxFrames, wxTotal, wxGap;
static void startWeather(int kind);
static int weatherValuePct(void) {
    if (wxFrames <= 0) return 100;
    return wxKind == TOWNWX_GOLDRUSH ? WX_GOLD_PCT : WX_METEOR_PCT;
}
static long long valuePermille(void) { // everything that multiplies what ore sells for, x1000
    long long v = valueAt(upgradeLevel[UP_VALUE]);
    v = v * ORE_VALUE_PCT / 100;       // global ore price tuning
    v = v * moneyPct() / 100;
    v = v * cave()->valuePct / 100;
    v = v * potionMultOf(PK_MONEY);
    v = v * weatherValuePct() / 100;
    if (fishRewards & 4) v = v * (100 + ANGLER_VALUE_PCT) / 100;   // Master Angler
    v = v * (100 + ACH_VALUE_PCT * achCount()) / 100;
    return v;
}
static long long worthOf(int type, int count) {
    double v = (double)count * BLOCKS[type].value * (double)valuePermille() / 1000.0;
    return v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
}
static long long sellTotal(void) {
    double sum = 0;
    for (int t = STONE; t < NUM_TYPES; t++) sum += (double)inventory[t] * BLOCKS[t].value;
    double v = sum * (double)valuePermille() / 1000.0;
    return v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
}
static void addMoney(long long v) {
    long long m = money + v;
    money = m > MONEY_CAP ? MONEY_CAP : m;
}

// What each rebirth costs (1st, 2nd, ...). Roughly one to two runs' worth of
// income, so every run means clearing the newest world and then some.
static const double REBIRTH_COSTS[] = { REBIRTH_BASE_COST, 100e6, 2e9, 15e9, 100e9, 400e9 };
#define NUM_REBIRTH_COSTS ((int)(sizeof(REBIRTH_COSTS) / sizeof(REBIRTH_COSTS[0])))
static long long rebirthCost(void) {
    double c;
    if (rebirths < NUM_REBIRTH_COSTS) c = REBIRTH_COSTS[rebirths];
    else {
        c = REBIRTH_COSTS[NUM_REBIRTH_COSTS - 1];
        for (int i = NUM_REBIRTH_COSTS - 1; i < rebirths; i++) c *= REBIRTH_COST_GROWTH;
    }
    return c > (double)MONEY_CAP ? MONEY_CAP : (long long)c;
}

// Money text: "12,345" below a million, then "1.25M", "3.40B", "7.0T", "2.5Qa", "1.1Qi"
static const char* moneyStr(long long v) {
    static char bufs[4][24];
    static int k;
    char* b = bufs[k++ & 3];
    static const char* const suf[] = { "M", "B", "T", "Qa", "Qi" };
    if (v < 1000000) {
        char tmp[24]; snprintf(tmp, sizeof(tmp), "%lld", v < 0 ? -v : v);
        int len = (int)strlen(tmp), o = 0;
        if (v < 0) b[o++] = '-';
        for (int i = 0; i < len; i++) { if (i > 0 && (len - i) % 3 == 0) b[o++] = ','; b[o++] = tmp[i]; }
        b[o] = '\0';
        return b;
    }
    double d = (double)v / 1000000.0;
    int i = 0;
    while (d >= 1000.0 && i < 4) { d /= 1000.0; i++; }
    snprintf(b, 24, d < 10 ? "%.2f%s" : d < 100 ? "%.1f%s" : "%.0f%s", d, suf[i]);
    return b;
}

static long long rebirthHpPct(void) {   // block health bonus from rebirths, 100 = none
    double p = 100;
    for (int i = 0; i < rebirths; i++) p = p * REBIRTH_HP_PCT / 100;
    return p > 1e12 ? 1000000000000LL : (long long)p;
}
static int depthOf(int c, int f) {   // floor f of world c -> ore depth (later worlds stretch 100 depths over more floors)
    return CAVES[c].depthOffset + (f * CAVES[c].depthFloors + CAVES[c].maxFloor - 1) / CAVES[c].maxFloor;
}
static long long blockHpAt(int t, int f, int c) {   // health of one block of ore t on floor f of cave c
    double h = (double)BLOCKS[t].baseHp * (100 + HP_PER_FLOOR_PCT * (depthOf(c, f) - 1)) * CAVES[c].hpPct * DMG_SCALE / 10000
             * (double)rebirthHpPct() / 100;
    if (h < DMG_SCALE) h = DMG_SCALE;
    return h > 250000000.0 ? 250000000LL : (long long)h;   // x8 for a Godly chest still fits in an int
}

static int backpackCount(void) {
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) n += inventory[t];
    return n;
}

static long long upgradeCost(int id) {
    double c = UPGRADES[id].baseCost;
    double late = 1.0 + (UPGRADES[id].growth - 1.0) * UPGRADE_LATE_GROWTH_PCT / 100.0;
    for (int i = 0; i < upgradeLevel[id]; i++) c *= (i < UPGRADE_SOFT_LEVEL) ? UPGRADES[id].growth : late;
    c = c * UPGRADE_COST_PCT / 100.0;
    for (int i = 0; i < rebirths; i++) c = c * UPGRADE_REBIRTH_PCT / 100.0;   // prices keep up with rebirth income
    return c > (double)MONEY_CAP ? MONEY_CAP : (long long)c;
}
static int upgradeMax(int id) {        // max level rises with every rebirth, up to hardCap
    int m = UPGRADES[id].maxLevel + UPGRADES[id].capPerRebirth * rebirths;
    return m > UPGRADES[id].hardCap ? UPGRADES[id].hardCap : m;
}

static bool upgradeVisible(int id) {   // Fast Click Damage is retired (merged into Click Damage)
    return id != UP_HOLDDMG;
}

static void setToast(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastTimer = 120;
}

// The world an ore belongs to (it never spawns in an earlier world); 0 = any world
static int oreHome(int t) {
    if (t >= CELESTIAL_FIRST_ORE) return 4;
    if (t >= FUNGAL_FIRST_ORE) return 3;
    if (t >= FROST_FIRST_ORE) return 2;
    return 0;
}
// How common ore t is on floor f of world c, 0..100 (0 = not on this floor)
static int orePctAt(int t, int c, int f) {
    const BlockInfo* b = &BLOCKS[t];
    if (oreHome(t) > c) return 0;
    f = depthOf(c, f);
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
static int orePct(int t, int f) { return orePctAt(t, curCave, f); }   // ...in the current world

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

// Block breaks: each material has 3 sound variants; pick one at random,
// never the same one twice in a row. Ore ids are defined above (EMPTY, STONE, ...).
static int breakFamilyOf(int t) {
    switch (t) {
        case IRON: case COPPER: case TIN: case LEAD: case ARDITE: case GOLD: case COBALT:
        case TITANIUM: case OSMIUM: case URANIUM: case MITHRIL: case ADAMANTITE:
        case ORICHALCUM: case STARMETAL: case ETERNIUM: case RIMESTEEL:
            return 1;                                            // metal ore
        case DIAMOND: case QUARTZ: case OBSIDIAN: case DRACONIUM: case AURORIUM: case LUMINITE:
            return 2;                                            // gem / crystal
        case FROSTITE: case GLACIUM: case CRYOLITE: case EVERFROST:
            return 3;                                            // ice
        case MYCELITE: case SPORITE: case VENOMITE: case TOXIUM: case BLOOMSTONE:
            return 4;                                            // fungal
        case VOIDSTONE: case ASTRALITE: case SOLARIUM: case LUNARITE: case COSMIUM:
        case NEBULITE: case CELESTIUM:
            return 5;                                            // cosmic
        default:
            return 0;                                            // stone, coal, chests
    }
}

static void playBreak(int t) {
    static const int SETS[6][3] = {
        { SFX_BREAK,         SFX_BREAK_STONE2,  SFX_BREAK_STONE3  },
        { SFX_BREAK_METAL1,  SFX_BREAK_METAL2,  SFX_BREAK_METAL3  },
        { SFX_BREAK_GEM1,    SFX_BREAK_GEM2,    SFX_BREAK_GEM3    },
        { SFX_BREAK_ICE1,    SFX_BREAK_ICE2,    SFX_BREAK_ICE3    },
        { SFX_BREAK_FUNGAL1, SFX_BREAK_FUNGAL2, SFX_BREAK_FUNGAL3 },
        { SFX_BREAK_COSMIC1, SFX_BREAK_COSMIC2, SFX_BREAK_COSMIC3 },
    };
    static int last = -1;
    int f = breakFamilyOf(t);
    int v = rand() % 3;
    if (SETS[f][v] == last) v = (v + 1 + rand() % 2) % 3;
    last = SETS[f][v];
    playSfx(last);
}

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
// Maybe turn one block of the new floor into a treasure chest
static void placeChest(bool force) {
    chestX = chestY = -1;
    int pct = (CHEST_FLOOR_PCT + CHEST_UP_PCT * upgradeLevel[UP_CHEST]) * (petAbilityActive(PAB_CHESTS) ? 2 : 1);
    if (!force && rand() % 100 >= pct) return;
    int n = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) if (grid[y][x] != EMPTY) n++;
    if (n == 0) return;
    int r = rand() % 1000;
    chestRarity = CR_BASIC;
    for (int i = 0; i < NUM_CHEST_RARITIES; i++) {
        r -= CHEST_RARITY[i].chance;
        if (r < 0) { chestRarity = i; break; }
    }
    int k = rand() % n;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY && k-- == 0) { chestX = x; chestY = y; }
    long long h = (long long)maxHp[chestY][chestX] * CHEST_RARITY[chestRarity].hpMult;
    if (h > 2000000000LL) h = 2000000000LL;
    maxHp[chestY][chestX] = hp[chestY][chestX] = (int)h;
}

// ---- Boss floors, daily quests and cave hazards (the code is further down, above breakBlock) ----
#define BOSS_EVERY        25    // every 25th floor is a boss floor: one giant ore with a health bar
#define BOSS_CELLS        8     // the boss covers 8 x 8 cells in the middle of the field
#define BOSS_X0           3
#define BOSS_Y0           4
#define BOSS_HP_BLOCKS    120   // boss health = this many normal blocks of its ore
#define BOSS_PAYOUT_ORES  250   // defeating it pays cash worth this many of its ore (all bonuses apply)
#define BOSS_PET_XP       150   // pet XP for a boss kill
static bool      bossActive;           // the current floor is a boss that's still standing
static bool      bossRedig;            // re-digging the last floor: the boss only shows up the first time
static int       bossType;             // ore the boss is made of
static long long bossHp, bossMaxHp;    // in tenths, like block health
static int       bossFlash;            // frames of hit shake/flash left
static long long bossPayout;           // cash from the last boss (shown on the cleared screen)
static int       statBosses;           // bosses defeated
static bool isBossFloor(int f) { return f % BOSS_EVERY == 0; }
static void setupBossFloor(void);
static void questRefresh(bool rebirth);
enum { Q_ORE, Q_BLOCKS, Q_FLOORS, Q_EARN, NUM_QKINDS };
#define NUM_QUESTS        3
#define QUEST_ORE_FLOORS  3     // "mine N <ore>" asks for about this many floors' worth of it
#define QUEST_CASH_FLOORS 2     // cash rewards are worth about this many floors of ore
typedef struct {
    int kind, ore;              // ore: for Q_ORE
    long long goal, prog;
    long long cash;             // cash reward, or 0
    int recipe;                 // ...or ingredients for one of RECIPES[] (-1 = none)
    bool claimed;
} Quest;
static Quest quests[NUM_QUESTS];
static long long questDay = -1;        // day number the quests belong to
static bool questToldDone[NUM_QUESTS]; // "quest complete" toast already shown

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

    // Golden floor: once in a while every block is one of the floor's priciest ores
    goldenFloor = false;
    if (poolN > 0 && !isBossFloor(floorNum) &&
        (forceGolden || (floorNum >= GOLDEN_MIN_FLOOR && rand() % 1000 < GOLDEN_FLOOR_PERMILLE))) {
        int top[3] = { -1, -1, -1 };                   // the 3 priciest ores here
        for (int i = 0; i < poolN; i++) {
            int t = pool[i];
            for (int k = 0; k < 3; k++)
                if (top[k] < 0 || BLOCKS[t].value > BLOCKS[top[k]].value) {
                    for (int j = 2; j > k; j--) top[j] = top[j - 1];
                    top[k] = t;
                    break;
                }
        }
        int r = rand() % 100, k = r < 50 ? 0 : r < 80 ? 1 : 2;   // usually the priciest
        while (k > 0 && top[k] < 0) k--;
        goldenOre = top[k];
        goldenFloor = true;
        for (int yy = 0; yy < ROWS; yy++)
            for (int xx = 0; xx < COLS; xx++) grid[yy][xx] = goldenOre;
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
            maxHp[cy][cx] = hp[cy][cx] = (int)blockHpAt(t, floorNum, curCave);
            targetsLeft++;
        }
    if (goldenFloor) chestX = chestY = -1;   // a golden floor is all ore, no chest
    else placeChest(false);
    if (goldenFloor) statGolden++;
    setupBossFloor();                 // every 25th floor: one giant ore instead (no chest)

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
//  ignored. To save something new, add a put line in buildSave() and a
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

// Fills saveBuf with the save text (fast, no SD card access)
static bool buildSave(void) {
    caveFloor[curCave] = floorNum;
    saveLen = 0;
    saveOverflow = false;
    putLine("%s\n", SAVE_HEADER);

    putInt("floorNum", floorNum);
    putLine("curCave=%s\n", CAVES[curCave].name);
    putInt("money", money);
    putInt("savedAt", (long long)time(NULL));   // for idle money when you come back
    putInt("rebirths", rebirths);
    putInt("rebirthUnlocked", rebirthUnlocked);
    putInt("cavesPortalCheat", cavesPortalCheat);
    putInt("cavesAllCheat", cavesAllCheat);
    putInt("playerX", (int)playerX);
    putInt("townArea", townArea);
    putInt("fish.caught", statFish);
    putInt("fish.lure", fishLure);
    putInt("fish.rewards", fishRewards);
    for (int i = 0; i < FISH_SPECIES; i++) if (fishCaught[i]) putNamed("fishlog", fishName(i), fishCaught[i]);
    putInt("merchant.night", merchantNight);
    putInt("merchant.bought", merchantBought);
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
    putLine("petActive2=%s\n", petActive2 >= 0 ? PETS[petActive2].name : "none");
    putInt("petSlot2", petSlot2 ? 1 : 0);
    for (int i = 0; i < NUM_PETS; i++) if (petXp[i]) putNamed("petxp", PETS[i].name, petXp[i]);
    putInt("chestX", chestX);
    putInt("chestY", chestY);
    putLine("chestRarity=%s\n", CHEST_RARITY[chestRarity].name);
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
    for (int i = 0; i < NUM_LOOK_SLOTS; i++) {
        char k[24];
        snprintf(k, sizeof(k), "look.%d", i);
        putInt(k, lookSel[i]);
        snprintf(k, sizeof(k), "lookSeen.%d", i);
        putInt(k, lookSeen[i]);
    }
    putInt("stat.runTimed", runTimed);
    putInt("stat.bosses", statBosses);
    putInt("stat.golden", statGolden);
    putInt("cartOn", cartOn);
    putInt("depthAuto", depthAuto);
    if (goldenFloor) putLine("goldenOre=%s\n", BLOCKS[goldenOre].name);

    // Boss on the current floor (only while it's standing)
    if (bossActive) {
        putLine("boss.type=%s\n", BLOCKS[bossType].name);
        putInt("boss.hp", bossHp);
        putInt("boss.max", bossMaxHp);
    }
    // Daily quests
    putInt("quest.day", questDay);
    for (int i = 0; i < NUM_QUESTS; i++) {
        char k[24];
        snprintf(k, sizeof(k), "quest%d.kind", i);   putInt(k, quests[i].kind);
        snprintf(k, sizeof(k), "quest%d.ore", i);    putLine("%s=%s\n", k, quests[i].ore >= 0 ? BLOCKS[quests[i].ore].name : "none");
        snprintf(k, sizeof(k), "quest%d.goal", i);   putInt(k, quests[i].goal);
        snprintf(k, sizeof(k), "quest%d.prog", i);   putInt(k, quests[i].prog);
        snprintf(k, sizeof(k), "quest%d.cash", i);   putInt(k, quests[i].cash);
        snprintf(k, sizeof(k), "quest%d.recipe", i); putLine("%s=%s\n", k, quests[i].recipe >= 0 ? RECIPES[quests[i].recipe].name : "none");
        snprintf(k, sizeof(k), "quest%d.claimed", i); putInt(k, quests[i].claimed);
    }

    // The floor you're on (thrown away and re-dug if the ore list changes)
    putInt("numTypes", NUM_TYPES);
    for (int y = 0; y < ROWS; y++) putRow("grid", y, grid[y], COLS);
    for (int y = 0; y < ROWS; y++) putRow("hp", y, hp[y], COLS);
    for (int y = 0; y < ROWS; y++) putRow("maxHp", y, maxHp[y], COLS);

    if (saveOverflow) return false;
    putChecksum();
    return !saveOverflow;
}

// Writes finished save text to the SD card. This is the slow part
// (tens to hundreds of ms), so during play it runs on a background thread.
static bool writeSaveFile(const char* data, int len) {
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    if (!writeFile(tmp, data, len)) return false;
    remove(SAVE_PATH);
    if (rename(tmp, SAVE_PATH) != 0) return false;   // if this fails the .tmp copy is still loadable
    return true;
}

// ---- Background saving. Anything that sets saveDirty gets saved within
//      about a second without freezing the game: the text is built here
//      (quick), copied, and a worker thread writes it while you keep playing.
//      Rapid changes (spam-buying upgrades) are bundled into one write.
#define SAVE_MIN_GAP 60                   // frames between background saves

static char           saveOut[SAVE_BUF];  // the copy the worker is writing
static int            saveOutLen;
static volatile bool  saveBusy;           // worker is writing saveOut
static volatile bool  saveQuit;
static bool           savePending;
static int            saveCooldown;
static LightEvent     saveEvent;
static Thread         saveThread;

static void saveWorker(void* arg) {
    (void)arg;
    for (;;) {
        LightEvent_Wait(&saveEvent);
        if (saveBusy) { writeSaveFile(saveOut, saveOutLen); saveBusy = false; }
        if (saveQuit) break;
    }
}

static void saveWorkerStart(void) {
    LightEvent_Init(&saveEvent, RESET_ONESHOT);
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (prio < 0x3F) prio++;              // just below the game loop, so it never steals frames
    saveThread = threadCreate(saveWorker, NULL, 32 * 1024, prio, -2, false);
}

static void saveWorkerWait(void) {        // until the worker has finished writing
    while (saveBusy) svcSleepThread(1000000LL);
}

static void saveWorkerStop(void) {
    if (!saveThread) return;
    saveWorkerWait();
    saveQuit = true;
    LightEvent_Signal(&saveEvent);
    threadJoin(saveThread, U64_MAX);
    threadFree(saveThread);
    saveThread = NULL;
}

// Saves right now and waits for the SD card (used when quitting)
static bool saveGame(void) {
    saveWorkerWait();
    savePending = false;
    return buildSave() && writeSaveFile(saveBuf, saveLen);
}

// Call once per frame: starts a background save when something changed
static void saveTick(void) {
    if (saveDirty) { savePending = true; saveDirty = false; }
    if (saveCooldown > 0) saveCooldown--;
    if (!savePending || saveCooldown > 0 || saveBusy) return;
    savePending = false;
    saveCooldown = SAVE_MIN_GAP;
    if (!buildSave()) return;
    if (!saveThread) { writeSaveFile(saveBuf, saveLen); return; }   // no thread: old behaviour
    memcpy(saveOut, saveBuf, saveLen);
    saveOutLen = saveLen;
    saveBusy = true;
    LightEvent_Signal(&saveEvent);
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
    for (int c = 0; c < NUM_CAVES; c++)
        if (cs && (strcmp(cs, CAVES[c].name) == 0 || strcmp(cs, CAVE_OLD_NAMES[c]) == 0)) curCave = c;
    for (int c = 0; c < NUM_CAVES; c++) {
        long long oldFloor = getNamed("caveFloor", CAVE_OLD_NAMES[c], CAVES[c].minFloor);   // pre-"world" saves
        caveFloor[c] = (int)clampLL(getNamed("caveFloor", CAVES[c].name, oldFloor), CAVES[c].minFloor, CAVES[c].maxFloor);
        // a cave that starts deep and was never entered has no "deepest" yet (keeps floor achievements honest)
        int defDeep = (c > 0 && caveFloor[c] <= CAVES[c].minFloor) ? 0 : caveFloor[c];   // fresh save: only Haven counts (else Celestial floor 1 = depth 201 unlocks floor achievements)
        long long oldDeep = getNamed("deepest", CAVE_OLD_NAMES[c], defDeep);
        deepest[c]   = (int)clampLL(getNamed("deepest", CAVES[c].name, oldDeep), 0, CAVES[c].maxFloor);
    }
    floorNum = (int)clampLL(getInt("floorNum", 1), CAVES[curCave].minFloor, CAVES[curCave].maxFloor);
    caveFloor[curCave] = floorNum;
    money = clampLL(getInt("money", 0), 0, MONEY_CAP);
    savedAt = getInt("savedAt", 0);
    rebirths = (int)clampLL(getInt("rebirths", 0), 0, 1000);
    rebirthUnlocked = getInt("rebirthUnlocked", 0) != 0;
    cavesPortalCheat = getInt("cavesPortalCheat", 0) != 0;
    cavesAllCheat = getInt("cavesAllCheat", 0) != 0;
    playerX = (float)clampLL(getInt("playerX", 200), 8, 392);
    townArea = (int)clampLL(getInt("townArea", 0), 0, 2);
    statFish = (int)clampLL(getInt("fish.caught", 0), 0, 2000000000);
    fishLure = (int)clampLL(getInt("fish.lure", 0), 0, 100000);
    fishRewards = (int)clampLL(getInt("fish.rewards", 0), 0, 7);
    for (int i = 0; i < FISH_SPECIES; i++) fishCaught[i] = (int)clampLL(getNamed("fishlog", fishName(i), 0), 0, 2000000000);
    merchantNight = (int)clampLL(getInt("merchant.night", -1), -1, 2000000000);
    merchantBought = (int)clampLL(getInt("merchant.bought", 0), 0, 255);
    merchantRolled = -1;
    petTopX = playerX - 18.0f;

    for (int t = 0; t < NUM_TYPES; t++) {
        inventory[t] = t == EMPTY ? 0 : (int)clampLL(getNamed("inv", BLOCKS[t].name, 0), 0, 1000000);
        oreMined[t]  = t == EMPTY ? 0 : (int)clampLL(getNamed("mined", BLOCKS[t].name, 0), 0, 2000000000);
    }
    for (int u = 0; u < NUM_UPGRADES; u++)
        upgradeLevel[u] = (int)clampLL(getNamed("up", UPGRADES[u].name, 0), 0, upgradeMax(u));
    if (upgradeLevel[UP_HOLDDMG] > 0) {   // Fast Click Damage was merged into Click Damage: refund it
        double c = UPGRADES[UP_HOLDDMG].baseCost, refund = 0;
        for (int i = 0; i < upgradeLevel[UP_HOLDDMG]; i++) { refund += c; c *= UPGRADES[UP_HOLDDMG].growth; }
        long long m = (long long)money + (long long)(refund > MONEY_CAP ? MONEY_CAP : refund);
        money = m > MONEY_CAP ? MONEY_CAP : m;
        upgradeLevel[UP_HOLDDMG] = 0;
    }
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
    petSlot2 = getInt("petSlot2", 0) != 0;
    for (int i = 0; i < NUM_PETS; i++)
        petXp[i] = (int)clampLL(getNamed("petxp", PETS[i].name, 0), 0, petXpFor(PET_MAX_LEVEL));
    const char* pa2 = getStr("petActive2");
    petActive2 = -1;
    for (int i = 0; i < NUM_PETS; i++)
        if (petSlot2 && petOwned[i] && i != petActive && pa2 && strcmp(pa2, PETS[i].name) == 0) petActive2 = i;
    pet2TopX = playerX - 34.0f;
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
    statBosses        = (int)clampLL(getInt("stat.bosses", 0), 0, 2000000000);
    for (int i = 0; i < NUM_LOOK_SLOTS; i++) {         // looks you no longer have fall back in looksTick()
        char k[24];
        snprintf(k, sizeof(k), "look.%d", i);
        lookSel[i] = (int)clampLL(getInt(k, 0), 0, LOOK_N[i] - 1);
        wardBrowse[i] = lookSel[i];
        snprintf(k, sizeof(k), "lookSeen.%d", i);
        lookSeen[i] = (u32)clampLL(getInt(k, 0), 0, 0xFFFFFFFFLL);
    }
    statGolden        = (int)clampLL(getInt("stat.golden", 0), 0, 2000000000);
    cartOn            = getInt("cartOn", 1) != 0;
    depthAuto         = getInt("depthAuto", 1) != 0;

    questDay = getInt("quest.day", -1);
    for (int i = 0; i < NUM_QUESTS && questDay >= 0; i++) {
        char k[24];
        Quest* q = &quests[i];
        snprintf(k, sizeof(k), "quest%d.kind", i);   q->kind = (int)clampLL(getInt(k, Q_BLOCKS), 0, NUM_QKINDS - 1);
        snprintf(k, sizeof(k), "quest%d.ore", i);
        const char* on = getStr(k);
        q->ore = -1;
        for (int t = STONE; t < NUM_TYPES; t++) if (on && strcmp(on, BLOCKS[t].name) == 0) q->ore = t;
        snprintf(k, sizeof(k), "quest%d.goal", i);   q->goal = clampLL(getInt(k, 100), 1, 1LL << 50);
        snprintf(k, sizeof(k), "quest%d.prog", i);   q->prog = clampLL(getInt(k, 0), 0, q->goal);
        snprintf(k, sizeof(k), "quest%d.cash", i);   q->cash = clampLL(getInt(k, 0), 0, MONEY_CAP);
        snprintf(k, sizeof(k), "quest%d.recipe", i);
        const char* rn = getStr(k);
        q->recipe = -1;
        for (int r = 0; r < NUM_POTIONS; r++) if (rn && strcmp(rn, RECIPES[r].name) == 0) q->recipe = r;
        snprintf(k, sizeof(k), "quest%d.claimed", i); q->claimed = getInt(k, 0) != 0;
        if (q->kind == Q_ORE && q->ore < 0) questDay = -1;      // broken entry: roll new quests
        questToldDone[i] = q->prog >= q->goal;
    }

    // The current floor, if it's still valid for this version's ore list
    bool ok = getInt("numTypes", -1) == NUM_TYPES;
    for (int y = 0; y < ROWS && ok; y++)
        ok = getRow("grid", y, grid[y], COLS) && getRow("hp", y, hp[y], COLS) && getRow("maxHp", y, maxHp[y], COLS);
    for (int y = 0; y < ROWS && ok; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] < 0 || grid[y][x] >= NUM_TYPES) ok = false;
    if (!ok) generateFloor();
    else {
        chestX = (int)getInt("chestX", -1);
        chestY = (int)getInt("chestY", -1);
        const char* cr = getStr("chestRarity");
        chestRarity = CR_BASIC;
        for (int i = 0; i < NUM_CHEST_RARITIES; i++) if (cr && strcmp(cr, CHEST_RARITY[i].name) == 0) chestRarity = i;
        if (chestX < 0 || chestX >= COLS || chestY < 0 || chestY >= ROWS || grid[chestY][chestX] == EMPTY)
            chestX = chestY = -1;
        const char* go = getStr("goldenOre");
        goldenFloor = false;
        for (int t = STONE; t < NUM_TYPES; t++)
            if (go && strcmp(go, BLOCKS[t].name) == 0) { goldenFloor = true; goldenOre = t; }

        // Boss floor: bring the boss back, or re-dig if the saved floor doesn't match
        bossActive = false;
        bool anyLeft = false;
        for (int y = 0; y < ROWS; y++) for (int x = 0; x < COLS; x++) if (grid[y][x] != EMPTY) anyLeft = true;
        if (isBossFloor(floorNum) && anyLeft) {
            const char* bt = getStr("boss.type");
            bossType = -1;
            for (int t = STONE; t < NUM_TYPES; t++) if (bt && strcmp(bt, BLOCKS[t].name) == 0) bossType = t;
            bossMaxHp = getInt("boss.max", 0);
            bossHp = clampLL(getInt("boss.hp", 0), 0, bossMaxHp);
            if (bossType >= 0 && bossHp > 0 && grid[BOSS_Y0][BOSS_X0] == bossType) bossActive = true;
            else generateFloor();
        } else if (!isBossFloor(floorNum) && getInt("boss.max", 0) > 0) {
            generateFloor();
        }
    }
}

// Idle money: IDLE_PCT_PER_HOUR % of your money for every hour the game was
// off (whole minutes count), up to IDLE_MAX_HOURS. Shown as a toast on load.
static void grantIdleMoney(long long secsAway) {
    if (secsAway < 600 || money <= 0) return;          // under 10 minutes: nothing
    long long mins = secsAway / 60;
    if (mins > IDLE_MAX_HOURS * 60) mins = IDLE_MAX_HOURS * 60;
    double bonus = (double)money * IDLE_PCT_PER_HOUR / 100.0 * (double)mins / 60.0;
    long long b = bonus > (double)MONEY_CAP ? MONEY_CAP : (long long)bonus;
    if (b <= 0) return;
    addMoney(b);
    statEarned += b;
    setToast("While you were away (%lldh %02lldm): +$%s", mins / 60, mins % 60, moneyStr(b));
    toastTimer = 300;
    saveDirty = true;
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
    if (savedAt > 0) grantIdleMoney((long long)time(NULL) - savedAt);
    return true;
}

// Stats Board > X > Y: deletes the save file and starts a brand new game.
// Waits for any background save that's mid-write and cancels queued ones,
// so the old save can't be written back afterwards.
static void wipeSave(void) {
    saveWorkerWait();
    saveDirty = false;
    savePending = false;
    saveCooldown = 0;

    char path[160];
    snprintf(path, sizeof(path), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    remove(path);
    snprintf(path, sizeof(path), "%s.v42-backup", SAVE_PATH);
    remove(path);
    remove(SAVE_PATH);

    // Load "nothing": every saved value falls back to its new-game default
    keyCount = 0;
    applySave();

    targetsLeft = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY) targetsLeft++;
    floorCleared = (targetsLeft == 0);
    clearTimer = 0;
    holdTimer = 0;
    autoTimer = 0;
    petTX = -1;
    buildPool();
    menu = MENU_NONE;
    scene = SCENE_TOWN;
    invOpen = false;
    resetConfirm = false;
    jumpH = jumpV = 0.0f;
    playSfx(SFX_PORTAL);
    setToast("Save wiped. Fresh start!");
}

// ===================================================================
//  Floors
// ===================================================================
static void nextFloor(void) {
    if (floorNum < maxFloor()) floorNum++;
    caveFloor[curCave] = floorNum;
    generateFloor();
    if (bossActive) setToast("BOSS FLOOR %d! A giant %s appears", floorNum, BLOCKS[bossType].name);
    else if (goldenFloor) { setToast("GOLDEN FLOOR! Every block is %s", BLOCKS[goldenOre].name); playSfx(SFX_BUY); }
    else setToast("Floor %d", floorNum);
    saveDirty = true;
}

#if DEBUG_CHEATS
// ---- Debug cheat menu (ZL) ----
enum { CH_MONEY, CH_NEXT, CH_PLUS10, CH_FLOOR100, CH_REBIRTH, CH_ALLCAVES, CH_INGRED, CH_CLOCK, CH_CHEST, CH_PETXP, CH_WEATHER, CH_MERCHANT, CH_GOLDEN, CH_LOOKS, NUM_CHEATS };
static const char* const CHEAT_NAMES[NUM_CHEATS] = {
    "+$100,000", "Next floor", "+10 floors", "Skip to floor 100",
    "Spawn Rebirth Portals", "Unlock all worlds", "+20 potion ingredients", "Clock +1 minute",
    "Spawn treasure chest", "+1,000 pet XP", "Start a weather event", "Bring the merchant now", "Golden floor",
    "Unlock all looks",
};

static void cheatJumpFloor(int f) {
    if (f > maxFloor()) f = maxFloor();
    if (f < cave()->minFloor) f = cave()->minFloor;
    floorNum = f;
    caveFloor[curCave] = floorNum;
    generateFloor();
    setToast("Debug: floor %d", floorNum);
    saveDirty = true;
}

static void runCheat(int id) {
    switch (id) {
        case CH_MONEY:    addMoney(100000); setToast("Debug: +$100,000"); break;
        case CH_NEXT:
            if (floorNum < maxFloor()) nextFloor();
            else { generateFloor(); setToast("Digging floor %d again", floorNum); }
            break;
        case CH_PLUS10:   cheatJumpFloor(floorNum + 10); break;
        case CH_FLOOR100: cheatJumpFloor(100); break;
        case CH_REBIRTH:
            if (rebirthUnlocked && cavesPortalCheat) { setToast("Rebirth portals are already open"); break; }
            if (!rebirthUnlocked) noticeTimer = 600;
            rebirthUnlocked = true;
            cavesPortalCheat = true;
            setToast("Debug: Worlds portal + Rebirth Room door opened");
            break;
        case CH_ALLCAVES:
            cavesPortalCheat = true;
            cavesAllCheat = true;
            setToast("Debug: every world is open in the Worlds portal");
            break;
        case CH_INGRED: {
            const int ores[] = { TIN, LEAD, ARDITE, TITANIUM, OSMIUM, URANIUM, DRACONIUM };
            for (size_t i = 0; i < sizeof(ores) / sizeof(ores[0]); i++) inventory[ores[i]] += 20;
            setToast("Debug: potion ingredients added");
            break;
        }
        case CH_CLOCK:    sceneryAddTime(60); setToast("Debug: clock +1 minute"); break;
        case CH_CHEST:
            placeChest(true);
            if (chestX >= 0) setToast("Debug: a %s chest appeared", CHEST_RARITY[chestRarity].name);
            else             setToast("No blocks left for a chest");
            break;
        case CH_LOOKS:
            looksCheat = true;
            for (int i = 0; i < NUM_LOOK_SLOTS; i++) lookSeen[i] = 0xFFFFFFFFu;   // no toast for each one
            setToast("Debug: every Wardrobe look unlocked");
            break;
        case CH_GOLDEN:
            if (isBossFloor(floorNum)) { setToast("Not on a boss floor"); break; }
            forceGolden = true; generateFloor(); forceGolden = false;
            setToast("Debug: golden floor of %s", BLOCKS[goldenOre].name);
            break;
        case CH_PETXP:
            if (petActive < 0) { setToast("No pet is following you"); break; }
            setToast("Debug: +1,000 pet XP");
            petGainXp(petActive, 1000);
            petGainXp(petActive2, 1000);
            break;
        case CH_WEATHER:                       // gold rush, then meteor shower, then gold rush...
            startWeather(wxFrames > 0 && wxKind == TOWNWX_GOLDRUSH ? TOWNWX_METEORS : TOWNWX_GOLDRUSH);
            break;
        case CH_MERCHANT:
            if (!sceneryIsNight()) sceneryAddTime(scenerySecsToSwitch() + 1);   // skip to nightfall
            merchantForced = sceneryDayNumber();
            merchantRolled = -1;
            setToast("Debug: the merchant is at the Riverside tonight");
            break;
    }
    saveDirty = true;
}

#endif

static void switchCave(int c) {
    caveFloor[curCave] = floorNum;
    curCave = c;
    floorNum = caveFloor[c];
    generateFloor();
    questRefresh(false);
    playSfx(SFX_PORTAL);
    setToast("Entered %s", CAVES[c].name);
    saveDirty = true;
}

// ===================================================================
//  Mining
// ===================================================================
static int luckyPermille(void) {
    return (LUCKY_BASE_PERMILLE + LUCK_UP_PERMILLE * upgradeLevel[UP_LUCK] + (hasPerk(PERK_LUCK) ? LUCK_PERK_PERMILLE : 0)) * potionMultOf(PK_LUCK);
}

// Pet XP: every following pet learns a little from each block mined
static void petGainXp(int id, int xp) {
    if (id < 0 || id >= NUM_PETS || xp <= 0) return;
    int before = petLevel(id);
    long long v = (long long)petXp[id] + xp, cap = petXpFor(PET_MAX_LEVEL);
    petXp[id] = (int)(v > cap ? cap : v);
    int after = petLevel(id);
    if (after > before) {
        if (after >= PET_ABILITY_LEVEL && before < PET_ABILITY_LEVEL && PET_ABILITY[id].name)
            setToast("%s reached Lv %d and learned %s!", PETS[id].name, after, PET_ABILITY[id].name);
        else
            setToast("%s reached Lv %d!", PETS[id].name, after);
        playSfx(SFX_POTION);
        saveDirty = true;
    }
}

// Treasure chest loot: cash, a potion, or both (more cash the rarer it is)
static void openChest(int rarity) {
    const ChestRarity* cr = &CHEST_RARITY[rarity];
    int roll = rand() % 100;
    bool potion = roll < CHEST_POTION_PCT + CHEST_BOTH_PCT || rarity >= CR_ELITE;
    bool cash = roll >= CHEST_POTION_PCT || rarity >= CR_ELITE;
    char msg[64] = "";
    long long amt = 0;
    if (cash) {
        int best = STONE;
        for (int i = 0; i < poolN; i++) if (BLOCKS[pool[i]].value > BLOCKS[best].value) best = pool[i];
        long long v = (long long)worthOf(best, CHEST_CASH_ORES) * cr->cashPct / 100 * (75 + rand() % 51) / 100;
        amt = v > MONEY_CAP ? MONEY_CAP : v;
        if (amt < 25) amt = 25;
        addMoney(amt);
        statEarned += amt;
    }
    if (potion) {
        bool deep = floorNum >= 76 || curCave > 0;         // triples once you reach their ores
        int id = rand() % 3 + (deep && rand() % 2 ? 3 : 0); // POT_*2 = 0..2, POT_*3 = 3..5
        potions[id]++;
        if (cash) snprintf(msg, sizeof(msg), "%s Chest! +$%s + %s", cr->name, moneyStr(amt), RECIPES[id].name);
        else      snprintf(msg, sizeof(msg), "%s Chest! You found a %s", cr->name, RECIPES[id].name);
        playSfx(SFX_POTION);
    } else {
        snprintf(msg, sizeof(msg), "%s Chest! +$%s", cr->name, moneyStr(amt));
        playSfx(SFX_SELL);
    }
    setToast("%s", msg);
    saveDirty = true;
}

// ===================================================================
//  Boss floors: every BOSS_EVERY-th floor is one giant ore made of the
//  priciest ore that spawns there. Its cells in grid[] hold the ore type
//  (so taps, pets and the Auto-Miner all find it), but damage goes to
//  bossHp instead of the cells. No backpack room needed: it pays cash.
// ===================================================================
static bool inBoss(int cx, int cy) {
    return bossActive && cx >= BOSS_X0 && cx < BOSS_X0 + BOSS_CELLS && cy >= BOSS_Y0 && cy < BOSS_Y0 + BOSS_CELLS;
}

static long long blockHpOf(int t) {    // normal health of one block of ore t on this floor
    return blockHpAt(t, floorNum, curCave);
}

static void setupBossFloor(void) {
    bossActive = false;
    bossFlash = 0;
    bossPayout = 0;
    if (!isBossFloor(floorNum) || poolN <= 0 || bossRedig) return;
    bossType = pool[0];
    for (int i = 1; i < poolN; i++) if (BLOCKS[pool[i]].value > BLOCKS[bossType].value) bossType = pool[i];
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) { grid[y][x] = EMPTY; hp[y][x] = maxHp[y][x] = 0; }
    for (int y = BOSS_Y0; y < BOSS_Y0 + BOSS_CELLS; y++)
        for (int x = BOSS_X0; x < BOSS_X0 + BOSS_CELLS; x++) { grid[y][x] = bossType; hp[y][x] = maxHp[y][x] = 1; }
    targetsLeft = BOSS_CELLS * BOSS_CELLS;
    chestX = chestY = -1;                       // no treasure chest on a boss floor
    bossMaxHp = bossHp = blockHpOf(bossType) * BOSS_HP_BLOCKS;
    if (bossMaxHp > 1000000000000000LL) bossMaxHp = bossHp = 1000000000000000LL;
    bossActive = true;
}

// Shared by normal floors and bosses
static void questEvent(int kind, int ore, long long amount);
static void onFloorCleared(void) {
    floorCleared = true;
    clearTimer = 0;
    statFloors++;
    saveDirty = true;
    questEvent(Q_FLOORS, -1, 1);
    if (floorNum >= REBIRTH_UNLOCK_FLOOR && !rebirthUnlocked) {
        rebirthUnlocked = true;
        noticeTimer = 600;
    }
}

static void defeatBoss(void) {
    bossActive = false;
    bossHp = 0;
    bossPayout = worthOf(bossType, BOSS_PAYOUT_ORES);
    addMoney(bossPayout);
    statEarned += bossPayout;
    statBosses++;
    petGainXp(petActive, BOSS_PET_XP);
    petGainXp(petActive2, BOSS_PET_XP);
    for (int y = BOSS_Y0; y < BOSS_Y0 + BOSS_CELLS; y++)
        for (int x = BOSS_X0; x < BOSS_X0 + BOSS_CELLS; x++) { grid[y][x] = EMPTY; hp[y][x] = maxHp[y][x] = 0; }
    targetsLeft = 0;
    playExplosion();
    playSfx(SFX_SELL);
    setToast("BOSS DEFEATED! +$%s", moneyStr(bossPayout));
    onFloorCleared();
}

// Returns true if this hit defeated the boss
static bool hitBoss(int dmg, bool canCrit, bool quiet) {
    bool crit = canCrit && critPermille() > 0 && (rand() % 1000) < critPermille();
    long long d = dmg;
    if (crit) { d *= critMult(); statCrits++; setToast("CRITICAL HIT!"); }
    bossHp -= d;
    if (bossFlash < 6) bossFlash = quiet ? 3 : 6;
    if (bossHp <= 0) { defeatBoss(); return true; }
    if (!quiet) playMineHit();
    return false;
}

// ===================================================================
//  Quest Board (stands on the Hall of Fame plot): three daily tasks.
//  New quests every real day (3DS clock); finished ones are claimed
//  at the board for cash or a potion's worth of ingredients.
// ===================================================================

static int deepestAny(void);
static long long todayNum(void) { return (long long)(time(NULL) / 86400); }
static int secsToNewDay(void) { return 86400 - (int)(time(NULL) % 86400); }

// Weighted share of each ore on the current floor, and what a whole floor is worth
static long long floorWeightTotal(void) {
    long long tw = 0;
    for (int i = 0; i < poolN; i++) tw += (long long)BLOCKS[pool[i]].weight * orePct(pool[i], floorNum);
    return tw > 0 ? tw : 1;
}
static long long floorWorth(void) {
    long long tw = floorWeightTotal(), v = 0;
    for (int i = 0; i < poolN; i++)
        v += (long long)BLOCKS[pool[i]].weight * orePct(pool[i], floorNum) * BLOCKS[pool[i]].value;
    v = v * (COLS * ROWS - OPEN_CELLS) / tw;
    return v * valuePermille() / 1000;
}
static long long niceRound(long long v) {   // 1234 -> 1250, 87 -> 85
    long long step = 5;
    while (v / step >= 40) step *= 10;
    long long r = (v + step / 2) / step * step;
    return r < step ? step : r;
}

static void rollQuestTask(Quest* q, int kind) {
    q->kind = kind;
    q->prog = 0;
    q->ore = -1;
    if (kind == Q_ORE) {
        // Pick an ore of this floor that's still around a few floors deeper (not plain Stone if possible)
        int cand[NUM_TYPES], n = 0;
        for (int i = 0; i < poolN; i++) {
            int t = pool[i];
            if (t == STONE && poolN > 1) continue;
            if (orePct(t, floorNum + 3 > maxFloor() ? floorNum : floorNum + 3) <= 0) continue;
            cand[n++] = t;
        }
        if (n == 0) { cand[0] = poolN > 0 ? pool[0] : STONE; n = 1; }
        q->ore = cand[rand() % n];
        long long per = (long long)BLOCKS[q->ore].weight * orePct(q->ore, floorNum) * (COLS * ROWS - OPEN_CELLS) / floorWeightTotal();
        long long g = per * QUEST_ORE_FLOORS;
        if (g < 10) g = 10;
        if (g > 500) g = 500;
        q->goal = niceRound(g);
    } else if (kind == Q_BLOCKS) {
        q->goal = 300 + (rand() % 5) * 50;
    } else if (kind == Q_FLOORS) {
        q->goal = 3 + rand() % 3;
    } else {
        long long g = floorWorth() * 3;
        if (g < 100) g = 100;
        q->goal = niceRound(g);
    }
}

static void rollQuestReward(Quest* q, bool ingredients) {
    q->cash = 0;
    q->recipe = -1;
    if (ingredients) {
        bool deep = rebirths > 0 || deepestAny() >= 76;           // triple potions use floor 76-100 ores
        q->recipe = (deep ? NUM_CRAFTABLE / 2 : 0) + rand() % (NUM_CRAFTABLE / 2);
    } else {
        long long c = floorWorth() * QUEST_CASH_FLOORS;
        if (c < 200) c = 200;
        if (c > MONEY_CAP / 4) c = MONEY_CAP / 4;
        q->cash = niceRound(c);
    }
}

static void newQuests(void) {
    rollQuestTask(&quests[0], Q_ORE);
    rollQuestTask(&quests[1], (rand() % 2) ? Q_BLOCKS : Q_FLOORS);
    rollQuestTask(&quests[2], (rand() % 2) ? Q_EARN : Q_ORE);
    if (quests[2].kind == Q_ORE && quests[2].ore == quests[0].ore) rollQuestTask(&quests[2], Q_EARN);
    rollQuestReward(&quests[0], true);
    rollQuestReward(&quests[1], false);
    rollQuestReward(&quests[2], rand() % 2);
    for (int i = 0; i < NUM_QUESTS; i++) { quests[i].claimed = false; questToldDone[i] = false; }
}

static void questCheckDay(bool announce) {
    long long d = todayNum();
    if (d == questDay) return;
    questDay = d;
    newQuests();
    if (announce) setToast("New quests on the Quest Board!");
    saveDirty = true;
}

// After a rebirth or a cave switch, unfinished quests that can't be done any more get a new task
static void questRefresh(bool rebirth) {
    for (int i = 0; i < NUM_QUESTS; i++) {
        Quest* q = &quests[i];
        if (q->claimed || q->prog >= q->goal) continue;
        bool stuck = rebirth && q->kind == Q_EARN;
        if (q->kind == Q_ORE) {
            stuck = true;
            for (int f = floorNum; f <= maxFloor() && stuck; f++) if (orePct(q->ore, f) > 0) stuck = false;
        }
        if (stuck) rollQuestTask(q, q->kind);
    }
}

static bool questReady(int i) { return !quests[i].claimed && quests[i].prog >= quests[i].goal; }
static bool anyQuestReady(void) {
    for (int i = 0; i < NUM_QUESTS; i++) if (questReady(i)) return true;
    return false;
}

static void questEvent(int kind, int ore, long long amount) {
    for (int i = 0; i < NUM_QUESTS; i++) {
        Quest* q = &quests[i];
        if (q->claimed || q->kind != kind || q->prog >= q->goal) continue;
        if (kind == Q_ORE && q->ore != ore) continue;
        q->prog += amount;
        if (q->prog >= q->goal) {
            q->prog = q->goal;
            if (!questToldDone[i]) { questToldDone[i] = true; setToast("Quest complete! Claim it at the Quest Board"); }
        }
    }
}

static void fmtNum(char* out, size_t n, long long v);
static void describeQuest(const Quest* q, char* out, size_t n) {
    char g[24];
    fmtNum(g, sizeof(g), q->goal);
    switch (q->kind) {
        case Q_ORE:    snprintf(out, n, "Mine %s %s", g, BLOCKS[q->ore].name); break;
        case Q_BLOCKS: snprintf(out, n, "Break %s blocks", g); break;
        case Q_FLOORS: snprintf(out, n, "Clear %s floors", g); break;
        default:       snprintf(out, n, "Earn $%s at the Marketplace", g); break;
    }
}

static void claimQuest(int i) {
    Quest* q = &quests[i];
    if (q->claimed) { setToast("Already claimed. New quests tomorrow!"); playSfx(SFX_DENY); return; }
    if (q->prog < q->goal) { setToast("Not finished yet"); playSfx(SFX_DENY); return; }
    q->claimed = true;
    if (q->cash > 0) {
        addMoney(q->cash);
        setToast("Quest reward: +$%s", moneyStr(q->cash));
    } else if (q->recipe >= 0) {
        for (int j = 0; j < 4; j++)                                // ingredients may overfill the backpack
            if (RECIPES[q->recipe].ing[j][1] > 0) inventory[RECIPES[q->recipe].ing[j][0]] += RECIPES[q->recipe].ing[j][1];
        setToast("Got ingredients for a %s", RECIPES[q->recipe].name);
    }
    playSfx(SFX_BUY);
    saveDirty = true;
}

// ===================================================================
//  Cave hazards: decoration only (gas pockets, lava, cave-ins) on deep
//  floors. They never hurt you or slow mining. Art is in cavefx.c.
// ===================================================================
#define HAZ_GAS_FLOOR    41
#define HAZ_CAVEIN_FLOOR 51
#define HAZ_LAVA_FLOOR   76
static int hazardMask(void) {
    int m = 0, d = depthOf(curCave, floorNum);   // deep worlds have hazards from floor 1
    if (d >= HAZ_GAS_FLOOR)    m |= HAZ_GAS;
    if (d >= HAZ_CAVEIN_FLOOR) m |= HAZ_CAVEIN;
    if (d >= HAZ_LAVA_FLOOR && mineTheme(curCave, floorNum) != THEME_FROST) m |= HAZ_LAVA;   // no lava in the ice cave
    return m;
}

static void breakBlock(int cx, int cy) {
    if (inBoss(cx, cy)) return;               // the boss only takes damage through hitBoss()
    int t = grid[cy][cx];
    int drop = t;
    petGainXp(petActive, PET_XP_BLOCK);
    petGainXp(petActive2, PET_XP_BLOCK);

    if (cx == chestX && cy == chestY) {       // treasure chest: loot instead of ore
        chestX = chestY = -1;
        statBlocks++;
        openChest(chestRarity);
    } else {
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
        questEvent(Q_ORE, drop, 1);
        if (hasPerk(PERK_DOUBLE) && (rand() % 1000) < DOUBLE_HAUL_PERMILLE && backpackCount() < backpackCap()) {
            inventory[drop]++;                    // Double Haul perk
            oreMined[drop]++;
        }
        if (gemBonus && backpackCount() < backpackCap()) {
            inventory[drop]++;                    // Crystal Fox: Gem Sense
            oreMined[drop]++;
        }
    }
    questEvent(Q_BLOCKS, -1, 1);
    grid[cy][cx] = EMPTY;
    hp[cy][cx] = 0;
    targetsLeft--;
    if (targetsLeft <= 0) onFloorCleared();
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
    if (inBoss(cx, cy)) return hitBoss(dmg, canCrit, quiet);   // boss: no backpack room needed
    if (backpackCount() >= backpackCap()) return false;   // backpack full: sell first

    bool crit = canCrit && critPermille() > 0 && (rand() % 1000) < critPermille();
    if (crit) { dmg = (int)((long long)dmg * critMult() > 2000000000LL ? 2000000000LL : (long long)dmg * critMult()); statCrits++; }

    bool broke = false;
    hp[cy][cx] -= dmg;
    if (hp[cy][cx] <= 0) { int bt = grid[cy][cx]; breakBlock(cx, cy); playBreak(bt); broke = true; }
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
    if (!hasPerk(PERK_SHOCK) || bossActive) return;     // the boss is one block: no extra chips
    int d = dmg * SHOCKWAVE_PCT / 100;
    if (d < 1) d = 1;
    static const int ox[4] = { 1, -1, 0, 0 }, oy[4] = { 0, 0, 1, -1 };
    for (int k = 0; k < 4; k++) hitBlockEx(cx + ox[k], cy + oy[k], d, false, true);
}

// ---- Combo meter: every tap that lands fills it, it drains on its own,
//      and it drops to zero if you stop. Higher tiers multiply tap damage. ----
static int comboTier(void) {
    int t = 0;
    for (int i = 1; i < NUM_COMBO_TIERS; i++) if (comboMeter >= COMBO_NEED[i]) t = i;
    return t;
}
static int comboDamage(int base) {
    long long d = (long long)base * COMBO_PCT[comboTier()] / 100;
    return d > DMG_CAP ? DMG_CAP : (int)d;
}
static void comboHit(int cx, int cy, int weightPct) {
    if (!inBoss(cx, cy) && backpackCount() >= backpackCap()) return;   // a full backpack: the tap doesn't land
    int before = comboTier();
    comboMeter += weightPct / 100.0f;
    if (comboMeter > COMBO_MAX) comboMeter = COMBO_MAX;
    comboIdle = 0;
    if (comboTier() == NUM_COMBO_TIERS - 1 && before < NUM_COMBO_TIERS - 1 && toastTimer < 60)
        setToast("MAX COMBO! Tap damage x%d.%d", COMBO_PCT[NUM_COMBO_TIERS - 1] / 100, COMBO_PCT[NUM_COMBO_TIERS - 1] % 100 / 10);
}
static void comboTick(void) {
    if (floorCleared || fxTimer > 0) return;         // the "Next Floor" screen doesn't break your combo
    comboMeter -= comboMeter / COMBO_TAU;
    if (++comboIdle >= COMBO_RESET_FRAMES) comboMeter = 0;
}

static void singleTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    int d = comboDamage(tapDamage());
    comboHit(cx, cy, 100);
    hitBlock(cx, cy, d);
    shockwave(cx, cy, d);
}
static void holdTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    int d = comboDamage(holdDamage());
    comboHit(cx, cy, COMBO_HOLD_WEIGHT);
    hitBlock(cx, cy, d);
    shockwave(cx, cy, d);
}

// Convert a touch on the bottom screen into a cell on the playfield
static bool touchCell(touchPosition t, int* cx, int* cy) {
    if (t.px < FIELD_X) return false;
    *cx = (t.px - FIELD_X) / BLOCK;
    *cy = t.py / BLOCK;
    return true;
}

// ===================================================================
//  Marketplace, Shop, Alchemist, Rebirth
// ===================================================================
static void sellAll(void) {
    long long total = sellTotal();
    for (int t = STONE; t < NUM_TYPES; t++) inventory[t] = 0;
    if (total > 0) {
        addMoney(total);
        statEarned += total;
        questEvent(Q_EARN, -1, total);
        playSfx(SFX_SELL);
        setToast("Sold everything for $%s", moneyStr(total));
    } else {
        setToast("Nothing to sell");
    }
    saveDirty = true;
}

// Mine Cart (Shop upgrade): when the backpack fills up, the cart hauls the
// ore to the surface and sells it for CART_BASE_PCT + 5% per level of its
// price. It leaves the ores your next pickaxe needs, plus enough of each
// potion ingredient for a brew (if that still leaves something to sell).
// Select = on/off.
static int cartPct(void) { return CART_BASE_PCT + 5 * upgradeLevel[UP_CART]; }
static int cartKeep(int t, bool potionsToo) {
    int keep = 0, tier = pickTier + 1;
    if (tier < NUM_PICKS)
        for (int j = 0; j < 3; j++)
            if (PICKS[tier].ing[j][1] > 0 && PICKS[tier].ing[j][0] == t) keep = PICKS[tier].ing[j][1];
    if (potionsToo)
        for (int r = 0; r < NUM_CRAFTABLE; r++)
            for (int j = 0; j < 4; j++)
                if (RECIPES[r].ing[j][1] > keep && RECIPES[r].ing[j][0] == t) keep = RECIPES[r].ing[j][1];
    return keep;
}
static void cartTick(void) {
    if (cartTimer > 0 && ++cartTimer >= DEPTH_CART_TRIP) cartTimer = 0;
    if (upgradeLevel[UP_CART] <= 0 || !cartOn) return;
    if (backpackCount() < backpackCap()) { cartWarned = false; return; }
    double sum = 0;
    int n = 0;
    bool potionsToo = true;
    for (int pass = 0; pass < 2 && n == 0; pass++) {
        potionsToo = pass == 0;                     // 2nd try: only keep the pickaxe ores
        for (int t = STONE; t < NUM_TYPES; t++) {
            int sell = inventory[t] - cartKeep(t, potionsToo);
            if (sell > 0) { sum += (double)sell * BLOCKS[t].value; n += sell; }
        }
    }
    if (n == 0) {                                   // nothing but pickaxe ores: leave them
        if (!cartWarned) { setToast("Cart kept your pickaxe ores. Sell or craft!"); cartWarned = true; }
        return;
    }
    for (int t = STONE; t < NUM_TYPES; t++) {
        int sell = inventory[t] - cartKeep(t, potionsToo);
        if (sell > 0) inventory[t] -= sell;
    }
    double v = sum * (double)valuePermille() / 1000.0 * cartPct() / 100.0;
    long long total = v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
    addMoney(total);
    statEarned += total;
    questEvent(Q_EARN, -1, total);
    playSfx(SFX_SELL);
    cartTimer = 1;
    setToast("Mine cart sold %d ore for $%s", n, moneyStr(total));
    saveDirty = true;
}

// Marketplace sell menu (Y): pick an ore and how many of it to sell
#define SELL_ROWS_SHOWN 7
static int sellQty;                  // amount picked for the selected ore
static int sellScroll;               // first row shown in the list
static int sellRowCount(void) {
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) if (inventory[t] > 0) n++;
    return n;
}
static int sellRowType(int row) {    // ore type shown on a row, or -1
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++)
        if (inventory[t] > 0) { if (n == row) return t; n++; }
    return -1;
}
static void sellSome(int type, int count) {
    if (type < 0 || count <= 0) return;
    if (count > inventory[type]) count = inventory[type];
    long long total = worthOf(type, count);
    inventory[type] -= count;
    addMoney(total);
    statEarned += total;
    questEvent(Q_EARN, -1, total);
    playSfx(SFX_SELL);
    setToast("Sold %d %s for $%s", count, BLOCKS[type].name, moneyStr(total));
    saveDirty = true;
}

static void buyUpgrade(int id) {
    if (upgradeLevel[id] >= upgradeMax(id)) { setToast("Already maxed"); playSfx(SFX_DENY); return; }
    long long cost = upgradeCost(id);
    if (money < cost) { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    money -= cost;
    upgradeLevel[id]++;
    playSfx(SFX_BUY);
    setToast("%s upgraded!", UPGRADES[id].name);
    if (id == UP_SPEED && upgradeLevel[id] == 1) setToast("Fast Clicks unlocked! Hold the stylus.");
    saveDirty = true;
}

static void fmtTenths(char* out, size_t n, int tenths) {
    snprintf(out, n, "%d.%d", tenths / 10, tenths % 10);
}

static void describeUpgrade(int id, char* out, size_t n) {
    int lv = upgradeLevel[id];
    bool maxed = lv >= upgradeMax(id);
    int nx = maxed ? lv : lv + 1;
    char a[16], b[16];
    switch (id) {
        case UP_PACK:
            snprintf(out, n, "Backpack size: %d -> %d", packCapAt(lv), packCapAt(nx));
            break;
        case UP_DAMAGE:
            fmtTenths(a, sizeof(a), scaleDmg(tapDmgAt(lv)));
            fmtTenths(b, sizeof(b), scaleDmg(tapDmgAt(nx)));
            snprintf(out, n, "Tap & hold damage: %s -> %s", a, b);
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
        case UP_CRIT:
            snprintf(out, n, "Crit chance: %d.%d%% -> %d.%d%%",
                     critAt(lv) / 10, critAt(lv) % 10, critAt(nx) / 10, critAt(nx) % 10);
            break;
        case UP_VALUE:
            snprintf(out, n, "Ore sell value: %d%% -> %d%%", valueAt(lv) / 10, valueAt(nx) / 10);
            break;
        case UP_LUCK:
            snprintf(out, n, "Lucky drop chance: +%d.%d%% -> +%d.%d%%", LUCK_UP_PERMILLE * lv / 10, LUCK_UP_PERMILLE * lv % 10,
                     LUCK_UP_PERMILLE * nx / 10, LUCK_UP_PERMILLE * nx % 10);
            break;
        case UP_CRITPOW:
            snprintf(out, n, "Crits hit x%d -> x%d", CRIT_MULT + CRIT_POWER_PER * lv, CRIT_MULT + CRIT_POWER_PER * nx);
            break;
        case UP_PETDMG:
            snprintf(out, n, "Pet damage: +%d%% -> +%d%%", PET_TRAIN_PCT * lv, PET_TRAIN_PCT * nx);
            break;
        case UP_CHEST:
            snprintf(out, n, "Chest chance per floor: %d%% -> %d%%", CHEST_FLOOR_PCT + CHEST_UP_PCT * lv, CHEST_FLOOR_PCT + CHEST_UP_PCT * nx);
            break;
        case UP_CART:
            if (lv == 0) snprintf(out, n, "Auto-sells a full backpack at %d%% (Select: on/off)", CART_BASE_PCT + 5 * nx);
            else if (maxed) snprintf(out, n, "Auto-sells at full price (Select: on/off)");
            else snprintf(out, n, "Auto-sell price: %d%% -> %d%%   (Select: on/off)", CART_BASE_PCT + 5 * lv, CART_BASE_PCT + 5 * nx);
            break;
        default:
            out[0] = '\0';
    }
}

static bool canCraft(int id) {
    if (id < 0 || id >= NUM_CRAFTABLE) return false;     // merchant-only potion
    for (int j = 0; j < 4; j++)
        if (RECIPES[id].ing[j][1] > 0 && inventory[RECIPES[id].ing[j][0]] < RECIPES[id].ing[j][1]) return false;
    return true;
}

static void craftPotion(int id) {
    if (!canCraft(id)) { setToast("Missing ingredients"); playSfx(SFX_DENY); return; }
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
    setToast("%s x%d for 15 minutes", KIND_NAMES[k], m);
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
#endif
    petActive = -1;                    // pets rest after a rebirth (re-equip in the Shop)
    petActive2 = -1;
    money = 0;
    for (int t = 0; t < NUM_TYPES; t++) inventory[t] = 0;
    for (int u = 0; u < NUM_UPGRADES; u++) upgradeLevel[u] = 0;
#if !REBIRTH_KEEPS_POTIONS
    for (int p = 0; p < NUM_POTIONS; p++) potions[p] = 0;
    for (int k = 0; k < NUM_PKINDS; k++) { potFrames[k] = 0; potMult[k] = 0; }
#endif
    for (int c = 0; c < NUM_CAVES; c++) caveFloor[c] = CAVES[c].minFloor;
    curCave = 0;
    floorNum = 1;
    menu = MENU_NONE;
    invOpen = false;
    scene = SCENE_TOWN;
    playerX = 200.0f;
    townArea = 0;
    jumpH = jumpV = 0.0f;
    cartTimer = 0;
    comboMeter = 0;
    depthScroll = 1.0f;
    generateFloor();
    questRefresh(true);
    if (rebirths < NUM_CAVES) setToast("REBORN! %s unlocked", CAVES[rebirths].name);
    else setToast("REBORN! Rebirth #%d", rebirths);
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
    int back = REBIRTH_DECLINE_FLOOR;
    if (back < cave()->minFloor) back = cave()->minFloor;
    if (floorNum > back) {
        floorNum = back;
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
    if (!canCraftPick(tier)) { setToast("Missing ores"); playSfx(SFX_DENY); return; }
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

// Puts a pet in a free slot (slot 1 first). With both slots full the
// second one is swapped; without the Second Pet Slot the only one is.
static void petCallOut(int id, bool adopted) {
    if (petActive < 0 || !petSlot2) {
        petActive = id;
        petTX = -1;
        petTopX = playerX - 18.0f;
    } else {
        if (petActive2 >= 0 && !adopted) setToast("%s swapped in for %s", PETS[id].name, PETS[petActive2].name);
        else if (!adopted)               setToast("%s is following you", PETS[id].name);
        petActive2 = id;
        pet2TX = -1;
        pet2TopX = playerX - 34.0f;
        pet2BX = petBX; pet2BY = petBY;
        return;
    }
    if (!adopted) setToast("%s is following you", PETS[id].name);
}

// A on the last row of the Pets tab: buy the Second Pet Slot (once)
static void buyPetSlot2(void) {
    if (petSlot2)                 { setToast("You already have the Second Pet Slot"); return; }
    if (money < PET_SLOT2_COST)   { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    money -= PET_SLOT2_COST;
    petSlot2 = true;
    playSfx(SFX_BUY);
    setToast("Second Pet Slot unlocked! Two pets can follow you");
    saveDirty = true;
}

// A in the Pets tab: adopt, call out, or send the pet to rest
static void petAction(int id) {
    if (id == NUM_PETS) { buyPetSlot2(); return; }
    if (id < 0 || id >= NUM_PETS) return;
    if (petOwned[id]) {
        if (petActive == id) {
            petActive = petActive2;          // the second pet moves up to slot 1
            petActive2 = -1;
            if (petActive >= 0) { petBX = pet2BX; petBY = pet2BY; petTopX = pet2TopX; petTX = pet2TX; petTY = pet2TY; petTimer = pet2Timer; }
            setToast("%s is resting", PETS[id].name);
        }
        else if (petActive2 == id) { petActive2 = -1; setToast("%s is resting", PETS[id].name); }
        else petCallOut(id, false);
        saveDirty = true;
        return;
    }
    if (money < PETS[id].cost) { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    money -= PETS[id].cost;
    petOwned[id] = true;
    petCallOut(id, true);
    playSfx(SFX_BUY);
    setToast("You adopted a %s!", PETS[id].name);
    saveDirty = true;
}

static int deepestAny(void) {          // as a depth: Celestial World floor 300 = 300
    int d = 0;
    for (int c = 0; c < NUM_CAVES; c++) if (deepest[c] > 0 && depthOf(c, deepest[c]) > d) d = depthOf(c, deepest[c]);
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
        case ACH_BOSSES:   return statBosses;
        case ACH_PETMAX:   { int n = 0; for (int p = 0; p < NUM_PETS; p++) if (petOwned[p] && petLevel(p) >= PET_MAX_LEVEL) n++; return n; }
    }
    return 0;
}
static long long achGoal(int i) { return ACHS[i].kind == ACH_FASTREB ? 1 : ACHS[i].target; }

static bool lookUnlocked(int slot, int i) {
    if (slot < 0 || slot >= NUM_LOOK_SLOTS || i < 0 || i >= LOOK_N[slot]) return false;
    const LookInfo* L = &LOOKS[slot][i];
    if (L->kind == UL_FREE || looksCheat) return true;
    switch (L->kind) {
        case UL_ACH:
            for (int a = 0; a < NUM_ACH; a++) if (strcmp(ACHS[a].id, L->ach) == 0) return achDone[a];
            return false;
        case UL_WORLD:  return L->n < NUM_CAVES && (deepest[L->n] > 0 || curCave == L->n);
        case UL_BOSSES: return statBosses >= L->n;
        case UL_GOLDEN: return statGolden >= L->n;
        case UL_FISH:   return statFish >= L->n;
        case UL_ALLACH: return achCount() >= NUM_ACH;
    }
    return false;
}
static int looksUnlockedCount(void) {
    int n = 0;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) for (int i = 0; i < LOOK_N[s]; i++) if (lookUnlocked(s, i)) n++;
    return n;
}
static void wardrobeStep(int slot, int dir) {          // Wardrobe: show the next/previous item, wear it if unlocked
    int n = LOOK_N[slot];
    wardBrowse[slot] = (wardBrowse[slot] + dir + n) % n;
    if (lookUnlocked(slot, wardBrowse[slot])) { lookSel[slot] = wardBrowse[slot]; saveDirty = true; playSfx(SFX_TAB); }
    else playSfx(SFX_CURSOR);
}
static void looksTick(void) {                          // every frame: tell the art what you wear, announce new looks
    bool inWardrobe = menu == MENU_SHOP && shopTab == 3;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) {
        if (!lookUnlocked(s, lookSel[s])) lookSel[s] = 0;
        if (!inWardrobe) wardBrowse[s] = lookSel[s];
    }
    scenerySetLook(lookSel[LOOK_CHAR], lookSel[LOOK_HAT], lookSel[LOOK_OUTFIT], lookSel[LOOK_PICK]);
    if (frameCount % 30 != 15 || toastTimer > 0) return;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++)
        for (int i = 0; i < LOOK_N[s]; i++) {
            if ((lookSeen[s] >> i) & 1 || !lookUnlocked(s, i)) continue;
            lookSeen[s] |= 1u << i;
            saveDirty = true;
            if (LOOKS[s][i].kind == UL_FREE) continue;
            setToast("New look: %s! Try it on in the Shop", LOOKS[s][i].name);
            playSfx(SFX_BUY);
            return;
        }
}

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

// One pet hit. Returns true if the block broke.
static bool petHit(int id, int cx, int cy, int dmg, bool canCrit) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return false;
    gemBonus = (id == PAB_GEMS && petAbilityOn(id));
    bool broke = hitBlockEx(cx, cy, dmg, canCrit, true);
    gemBonus = false;
    if (broke) { statPetBlocks++; petGainXp(id, PET_XP_OWN_BLOCK); }
    return broke;
}

// A pet's attack: level bonus, then its special ability once learned
static void petStrike(int id, int cx, int cy) {
    const PetInfo* p = &PETS[id];
    long long dmg = (long long)tapDamage() * p->dmgPct / 100 * (100 + PET_DMG_PER_LEVEL * (petLevel(id) - 1)) / 100
                    * (100 + PET_TRAIN_PCT * upgradeLevel[UP_PETDMG]) / 100;
    bool ab = petAbilityOn(id);
    if (ab && id == PAB_SMASH && ++petHits[id] >= PET_SMASH_EVERY) { petHits[id] = 0; dmg *= PET_SMASH_MULT; }
    if (dmg < 1) dmg = 1;
    if (dmg > DMG_CAP) dmg = DMG_CAP;
    petHit(id, cx, cy, (int)dmg, p->canCrit);
    if (!ab) return;
    if (id == PAB_ECHO) {
        int d = (int)(dmg * PET_ECHO_PCT / 100);
        if (d < 1) d = 1;
        static const int ox[4] = { 1, -1, 0, 0 }, oy[4] = { 0, 0, 1, -1 };
        for (int k = 0; k < 4; k++) petHit(id, cx + ox[k], cy + oy[k], d, false);
    } else if (id == PAB_FIRE) {
        petHit(id, cx - 1, cy, (int)dmg, false);
        petHit(id, cx + 1, cy, (int)dmg, false);
    }
}

// One pet: trails you in town (gap px behind) and mines a block in the cave
static void petTickOne(int id, float gap, float* topX, float* bx, float* by,
                       int* ptx, int* pty, int* timer, bool* faceL) {
    const PetInfo* p = &PETS[id];

    // In town it trails behind you
    float want = playerX + (*topX < playerX ? -gap : gap);
    *topX += (want - *topX) * 0.08f;

    // In the cave it flies to a block and chips away at it
    if (floorCleared) return;
    if (*ptx < 0 || grid[*pty][*ptx] == EMPTY) {
        if (!randomBlock(ptx, pty)) { *ptx = -1; return; }
        *timer = 0;
    }
    float tx = FIELD_X + *ptx * BLOCK + BLOCK / 2;
    float ty = *pty * BLOCK + BLOCK / 2 - 6;
    float dx = tx - *bx, dy = ty - *by;
    float d = sqrtf(dx * dx + dy * dy);
    if (d > 0.5f) {
        float s = p->speed < d ? p->speed : d;
        *bx += dx / d * s;
        *by += dy / d * s;
        if (fabsf(dx) > 1.0f) *faceL = dx < 0;
    }
    if (d < 8.0f && ++*timer >= p->interval) {
        *timer = 0;
        petStrike(id, *ptx, *pty);
    }
}

static void petTick(void) {
    if (petActive >= 0)
        petTickOne(petActive, 18.0f, &petTopX, &petBX, &petBY, &petTX, &petTY, &petTimer, &petFaceL);
    if (petActive2 >= 0)
        petTickOne(petActive2, 34.0f, &pet2TopX, &pet2BX, &pet2BY, &pet2TX, &pet2TY, &pet2Timer, &pet2FaceL);
}

// Runs every frame (outside the rebirth explosion)
// ===================================================================
//  Riverside (walk off the right edge of town): fishing, the traveling
//  merchant, and town weather events (meteor showers, gold rushes).
// ===================================================================
static u32 mixHash(u32 n) {
    n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
    return n;
}

// ---- Income estimate: what the player earns per minute right now ----
// Merchant prices are "minutes of income", so they stay fair at every stage.
#define INCOME_MINUTES 10
static long long earnHist[INCOME_MINUTES];   // statEarned at the start of each of the last 10 minutes
static int       earnHistN;
static void incomeTick(void) {
    if (frameCount % 3600 != 0) return;      // once a minute
    for (int i = INCOME_MINUTES - 1; i > 0; i--) earnHist[i] = earnHist[i - 1];
    earnHist[0] = statEarned;
    if (earnHistN < INCOME_MINUTES) earnHistN++;
}
static long long incomePerMinute(void) {
    long long rate = 0;
    if (earnHistN >= 2) rate = (statEarned - earnHist[earnHistN - 1]) / (earnHistN - 1);
    // never below about two floors' worth of ore per minute (what steady mining earns), weather boost removed
    long long fw = floorWorth() * 2 * 100 / weatherValuePct();
    return rate > fw ? rate : fw;
}

// ---- Town weather events ----
static void startWeather(int kind) {
    wxKind = kind;
    wxTotal = wxFrames = 60 * (kind == TOWNWX_GOLDRUSH ? WX_GOLD_SECS : WX_METEOR_SECS);
    if (kind == TOWNWX_GOLDRUSH) { setToast("GOLD RUSH! Ore sells for +50%% for 3 minutes"); playSfx(SFX_SELL); }
    else                         { setToast("METEOR SHOWER! Ore sells for double for 90s"); playSfx(SFX_ALCH_OPEN); }
}
static void weatherTick(void) {
    if (wxFrames > 0) {
        if (--wxFrames == 0) {
            setToast(wxKind == TOWNWX_GOLDRUSH ? "The gold rush is over" : "The meteor shower has passed");
            wxGap = 60 * (WX_GAP_MIN_SECS + rand() % (WX_GAP_MAX_SECS - WX_GAP_MIN_SECS + 1));
        }
        return;
    }
    if (wxGap <= 0) wxGap = 60 * (WX_GAP_MIN_SECS + rand() % (WX_GAP_MAX_SECS - WX_GAP_MIN_SECS + 1));
    if (--wxGap == 0) startWeather(rand() % 2 ? TOWNWX_GOLDRUSH : TOWNWX_METEORS);
}
static float wxStrength(void) {             // fades the sky effect in and out
    if (wxFrames <= 0) return 0;
    float in = (wxTotal - wxFrames) / 120.0f, out = wxFrames / 180.0f;
    float s = in < out ? in : out;
    return s > 1 ? 1 : s;
}

// ---- Fishing ----
#define FISH_LURE_CASTS   20    // Golden Lure: this many fish bite with rare fish 3x as likely
enum { FS_READY, FS_WAIT, FS_BITE, FS_REEL, FS_DONE };
enum { FC_ANY, FC_NIGHT, FC_GOLDRUSH, FC_METEORS };         // when a fish bites
enum { FSP_NONE, FSP_RECIPES, FSP_TRIPLE, FSP_CASH };        // special catches
typedef struct {
    const char* name;
    u8 r, g, b;
    int weight;         // how often it bites (when it can)
    int zonePct;        // width of the green catch zone (% of the bar): smaller = harder
    int speed;          // how fast it darts around
    int ore1, min1, max1, ore2, min2, max2;   // ingredients it brings up (ore2 = -1: none)
    u8 cond;            // FC_*: any time, night only, Gold Rush only, Meteor Shower only
    u8 special;         // FSP_*
    bool rare;          // the Golden Lure makes it 3x as likely
} FishInfo;
#define NUM_FISH FISH_SPECIES
static const FishInfo FISH[NUM_FISH] = {
    { "Pebble Perch",  150, 150, 165, 30, 34, 10, TIN,       3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false },
    { "Leadfin Loach", 105, 115, 160, 26, 32, 11, LEAD,      3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false },
    { "Ruby Minnow",   235,  60,  70, 16, 28, 14, ARDITE,    2, 3, -1,      0, 0, FC_ANY,      FSP_NONE,    false },
    { "Steel Trout",   170, 185, 210, 12, 26, 16, TITANIUM,  3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false },
    { "Glow Eel",      130, 240, 100,  9, 22, 19, OSMIUM,    2, 4, URANIUM, 1, 3, FC_ANY,      FSP_NONE,    true  },
    { "Dragon Koi",    230,  70, 180,  5, 18, 23, DRACONIUM, 1, 2, URANIUM, 2, 3, FC_ANY,      FSP_NONE,    true  },
    { "Golden Carp",   255, 215,  60,  2, 16, 26, -1,        0, 0, -1,      0, 0, FC_ANY,      FSP_RECIPES, true  },   // a Double + a Triple recipe
    { "Moonfin",       175, 195, 255, 10, 26, 15, OSMIUM,    3, 5, URANIUM, 2, 3, FC_NIGHT,    FSP_NONE,    false },
    { "Lantern Eel",   255, 220, 110,  5, 20, 21, DRACONIUM, 2, 3, OSMIUM,  2, 3, FC_NIGHT,    FSP_NONE,    true  },
    { "Ghost Pike",    215, 230, 245,  2, 16, 25, -1,        0, 0, -1,      0, 0, FC_NIGHT,    FSP_TRIPLE,  true  },   // a Triple recipe
    { "Gilded Goby",   255, 195,  40, 12, 24, 17, -1,        0, 0, -1,      0, 0, FC_GOLDRUSH, FSP_CASH,    false },   // coughs up gold coins
    { "Starfall Ray",  255, 140, 100, 10, 18, 24, DRACONIUM, 2, 4, URANIUM, 3, 5, FC_METEORS,  FSP_NONE,    true  },
};
static const char* fishName(int i) { return FISH[i].name; }
#define GOBY_CASH_MINUTES 2     // Gilded Goby: cash worth this many minutes of your income
// Fish Log milestones: species caught -> reward (given once)
#define FL_LURE_AT    4         // 4 species: a free Golden Lure
#define FL_POTION_AT  8         // 8 species: a Quintuple Money Potion
enum { FL_LURE = 1, FL_POTION = 2, FL_ANGLER = 4 };   // all 12: Master Angler (+5% ore value, golden rod)

static int   fishState, fishTimer, fishType;   // fishLure, statFish, fishCaught: with the game state (saved)
static float fishPos, fishVel, fishGoal, zonePos, zoneVel, fishProg, fishBobX;
static char  fishMsg[72];
static bool  fishNew;                           // the fish just landed is new to the log
static int   fishLogSel;
static bool  fishLogFromFishing;                // B in the log goes back to fishing

static bool fishCanBite(int i) {
    switch (FISH[i].cond) {
    case FC_NIGHT:    return sceneryIsNight();
    case FC_GOLDRUSH: return wxFrames > 0 && wxKind == TOWNWX_GOLDRUSH;
    case FC_METEORS:  return wxFrames > 0 && wxKind == TOWNWX_METEORS;
    default:          return true;
    }
}
static int fishSpecies(void) {
    int n = 0;
    for (int i = 0; i < NUM_FISH; i++) if (fishCaught[i] > 0) n++;
    return n;
}
static int rollFish(void) {
    int w[NUM_FISH], tot = 0;
    for (int i = 0; i < NUM_FISH; i++) {
        w[i] = fishCanBite(i) ? FISH[i].weight * (fishLure > 0 && FISH[i].rare ? 3 : 1) : 0;
        tot += w[i];
    }
    int r = rand() % tot;
    for (int i = 0; i < NUM_FISH; i++) { if (r < w[i]) return i; r -= w[i]; }
    return 0;
}
static void addRecipeIngredients(int recipe) {
    for (int j = 0; j < 4; j++)
        if (RECIPES[recipe].ing[j][1] > 0) inventory[RECIPES[recipe].ing[j][0]] += RECIPES[recipe].ing[j][1];
}
static void fishLogMilestones(void) {
    int n = fishSpecies();
    if (n >= FL_LURE_AT && !(fishRewards & FL_LURE)) {
        fishRewards |= FL_LURE;
        fishLure += FISH_LURE_CASTS;
        setToast("Fish Log %d/%d! Reward: a Golden Lure", n, NUM_FISH);
    }
    if (n >= FL_POTION_AT && !(fishRewards & FL_POTION)) {
        fishRewards |= FL_POTION;
        potions[POT_MONEY5]++;
        setToast("Fish Log %d/%d! Reward: a Quintuple Money Potion", n, NUM_FISH);
    }
    if (n >= NUM_FISH && !(fishRewards & FL_ANGLER)) {
        fishRewards |= FL_ANGLER;
        setToast("MASTER ANGLER! Ore sells for +%d%% forever", ANGLER_VALUE_PCT);
    }
}
static void landFish(void) {
    const FishInfo* f = &FISH[fishType];
    statFish++;
    fishNew = fishCaught[fishType] == 0;
    if (fishCaught[fishType] < 2000000000) fishCaught[fishType]++;
    playSfx(SFX_BUY);
    if (f->special == FSP_RECIPES) {          // ingredients may overfill the backpack, like quest rewards
        int d = rand() % (NUM_CRAFTABLE / 2), t = NUM_CRAFTABLE / 2 + rand() % (NUM_CRAFTABLE / 2);
        addRecipeIngredients(d);
        addRecipeIngredients(t);
        snprintf(fishMsg, sizeof(fishMsg), "GOLDEN CARP! Ingredients for 2 potions!");
    } else if (f->special == FSP_TRIPLE) {
        int t = NUM_CRAFTABLE / 2 + rand() % (NUM_CRAFTABLE / 2);
        addRecipeIngredients(t);
        snprintf(fishMsg, sizeof(fishMsg), "GHOST PIKE! Ingredients for a %s", RECIPES[t].name);
    } else if (f->special == FSP_CASH) {
        long long c = niceRound(incomePerMinute() * GOBY_CASH_MINUTES);
        addMoney(c);
        statEarned += c;
        snprintf(fishMsg, sizeof(fishMsg), "%s! It coughed up $%s", f->name, moneyStr(c));
    } else {
        int a = f->min1 + rand() % (f->max1 - f->min1 + 1);
        inventory[f->ore1] += a;
        if (f->ore2 >= 0) {
            int b = f->min2 + rand() % (f->max2 - f->min2 + 1);
            inventory[f->ore2] += b;
            snprintf(fishMsg, sizeof(fishMsg), "%s! +%d %s, +%d %s", f->name, a, BLOCKS[f->ore1].name, b, BLOCKS[f->ore2].name);
        } else {
            snprintf(fishMsg, sizeof(fishMsg), "%s! +%d %s", f->name, a, BLOCKS[f->ore1].name);
        }
    }
    if (fishNew) {
        setToast("NEW FISH! %s added to your Fish Log (%d/%d)", f->name, fishSpecies(), NUM_FISH);
        fishLogMilestones();                  // a milestone toast replaces the "new fish" one
    }
    saveDirty = true;
}
static void openFishLog(bool fromFishing) {
    menu = MENU_FISHLOG;
    fishLogFromFishing = fromFishing;
    invOpen = false;
    playSfx(SFX_TAB);
}
static void fishLogTick(u32 kDown) {
    int s0 = fishLogSel;
    if (kDown & KEY_DUP)    fishLogSel = (fishLogSel + NUM_FISH - 1) % NUM_FISH;
    if (kDown & KEY_DDOWN)  fishLogSel = (fishLogSel + 1) % NUM_FISH;
    if (kDown & (KEY_DLEFT | KEY_DRIGHT)) fishLogSel = (fishLogSel + NUM_FISH / 2) % NUM_FISH;   // other column
    if (fishLogSel != s0) playSfx(SFX_CURSOR);
    if (kDown & (KEY_B | KEY_Y)) {
        if (fishLogFromFishing) { menu = MENU_FISH; fishState = FS_READY; }
        else menu = MENU_NONE;
    }
}
static void fishEnd(const char* msg, int state) {
    snprintf(fishMsg, sizeof(fishMsg), "%s", msg);
    fishState = state;
    fishTimer = 110;
}
static void castLine(void) {
    fishState = FS_WAIT;
    fishTimer = 90 + rand() % 240;                      // 1.5 - 5.5 s until a bite
    fishBobX = 292 + rand() % 70;
    playSfx(SFX_CURSOR);
}
static void fishTick(u32 kDown, u32 kHeld) {
    if (kDown & KEY_B) { menu = MENU_NONE; return; }
    if ((kDown & KEY_Y) && (fishState == FS_READY || fishState == FS_DONE)) { openFishLog(true); return; }
    bool a = (kDown & KEY_A) != 0;
    switch (fishState) {
    case FS_READY:
        if (a) castLine();
        break;
    case FS_WAIT:
        if (a) { fishEnd("Too soon! The fish swam off.", FS_DONE); fishType = -1; playSfx(SFX_DENY); break; }
        if (--fishTimer <= 0) { fishState = FS_BITE; fishTimer = 45; playSfx(SFX_TAB); }
        break;
    case FS_BITE:
        if (a) {
            fishType = rollFish();
            if (fishLure > 0) fishLure--;
            fishState = FS_REEL;
            fishPos = 0.5f; fishVel = 0; fishGoal = (rand() % 100) / 100.0f;
            zonePos = 0.5f - FISH[fishType].zonePct / 200.0f; zoneVel = 0;
            fishProg = 0.3f;
            fishTimer = 0;
        } else if (--fishTimer <= 0) { fishEnd("It got away... Press A right when it bites.", FS_DONE); fishType = -1; playSfx(SFX_DENY); }
        break;
    case FS_REEL: {
        const FishInfo* f = &FISH[fishType];
        float zw = f->zonePct / 100.0f;
        // the green zone: hold A to push it right, let go and it drifts back left
        zoneVel += (kHeld & KEY_A) ? 0.0011f : -0.0009f;
        zoneVel *= 0.94f;
        zonePos += zoneVel;
        if (zonePos < 0)      { zonePos = 0;      zoneVel = 0; }
        if (zonePos > 1 - zw) { zonePos = 1 - zw; zoneVel = 0; }
        // the fish darts between random spots
        if (++fishTimer % (40 - f->speed) == 0 || fabsf(fishGoal - fishPos) < 0.02f) fishGoal = (rand() % 100) / 100.0f;
        float sp = f->speed * 0.00045f;
        fishVel += (fishGoal > fishPos ? sp : -sp) * 0.25f;
        if (fishVel >  sp * 2.2f) fishVel =  sp * 2.2f;
        if (fishVel < -sp * 2.2f) fishVel = -sp * 2.2f;
        fishPos += fishVel;
        if (fishPos < 0) { fishPos = 0; fishVel = 0; }
        if (fishPos > 1) { fishPos = 1; fishVel = 0; }
        bool inside = fishPos >= zonePos && fishPos <= zonePos + zw;
        fishProg += inside ? 0.0065f : -0.0042f;
        if (fishProg >= 1) { landFish(); fishState = FS_DONE; fishTimer = 130; }
        else if (fishProg <= 0) {
            char m[72];
            snprintf(m, sizeof(m), "The %s slipped off the hook!", f->name);
            fishEnd(m, FS_DONE);
            fishType = -1;
            playSfx(SFX_DENY);
        }
        break;
    }
    case FS_DONE:
        if (a) castLine();                              // A casts again right away
        else if (--fishTimer <= 0) fishState = FS_READY;
        break;
    }
}
static void startFishing(void) {
    menu = MENU_FISH;
    invOpen = false;
    fishState = FS_READY;
    fishType = -1;
    fishMsg[0] = 0;
    playSfx(SFX_TAB);
}

// ---- Traveling merchant: visits on some nights ----
#define MERCHANT_NIGHT_PCT  40   // chance the merchant comes on any given night
#define MERCHANT_SLOTS      4
#define DEAL_POT4_MINUTES   3    // prices = minutes of your current income
#define DEAL_POT5_MINUTES   6
#define DEAL_CRATE_MINUTES  3
#define DEAL_TREAT_MINUTES  2
#define DEAL_LURE_MINUTES   1
#define DEAL_TREAT_XP       1500 // Pet Treat: XP for each pet following you
enum { DEAL_POTION, DEAL_CRATE, DEAL_TREAT, DEAL_LURE, NUM_DEAL_KINDS };
typedef struct { int kind, potion; long long price; } Deal;
static Deal deals[MERCHANT_SLOTS];

static bool merchantComesOn(int night) {
    return night == merchantForced || (int)(mixHash((u32)night * 2654435761u + 77u) % 100) < MERCHANT_NIGHT_PCT;
}
static bool merchantHere(void) { return sceneryIsNight() && merchantComesOn(sceneryDayNumber()); }

static long long dealPrice(int minutes) {
    long long p = incomePerMinute() * minutes;
    if (p < 250) p = 250;
    return niceRound(p);
}
static void merchantRoll(void) {                // stock for tonight (same every time you load this night)
    int night = sceneryDayNumber();
    if (merchantRolled == night) return;
    merchantRolled = night;
    if (merchantNight != night) { merchantNight = night; merchantBought = 0; }
    u32 h = mixHash((u32)night * 40503u + 991u);
    int k1 = h % 3, k2 = (k1 + 1 + (h >> 4) % 2) % 3;
    bool five = (h >> 8) % 100 < 55;
    deals[0].kind = DEAL_POTION; deals[0].potion = POT_FAST4 + k1;
    deals[1].kind = DEAL_POTION; deals[1].potion = (five ? POT_FAST5 : POT_FAST4) + k2;
    int d1 = 1 + (h >> 12) % 3, d2 = 1 + ((h >> 12) % 3 + 1 + (h >> 16) % 2) % 3;   // two different deals
    deals[2].kind = d1; deals[2].potion = -1;
    deals[3].kind = d2; deals[3].potion = -1;
    for (int i = 0; i < MERCHANT_SLOTS; i++) {
        int m = deals[i].kind == DEAL_POTION ? (RECIPES[deals[i].potion].mult >= 5 ? DEAL_POT5_MINUTES : DEAL_POT4_MINUTES)
              : deals[i].kind == DEAL_CRATE ? DEAL_CRATE_MINUTES : deals[i].kind == DEAL_TREAT ? DEAL_TREAT_MINUTES : DEAL_LURE_MINUTES;
        deals[i].price = dealPrice(m);
    }
}
static const char* dealName(int i) {
    switch (deals[i].kind) {
    case DEAL_POTION: return RECIPES[deals[i].potion].name;
    case DEAL_CRATE:  return "Ingredient Crate";
    case DEAL_TREAT:  return "Pet Treat";
    default:          return "Golden Lure";
    }
}
static void dealInfo(int i, char* out, size_t n) {
    switch (deals[i].kind) {
    case DEAL_POTION: snprintf(out, n, "%s x%d for 15 minutes", KIND_NAMES[RECIPES[deals[i].potion].kind], RECIPES[deals[i].potion].mult); break;
    case DEAL_CRATE:  snprintf(out, n, "Ingredients for 2 Triple potions"); break;
    case DEAL_TREAT:  snprintf(out, n, "+%d XP for each pet following you", DEAL_TREAT_XP); break;
    default:          snprintf(out, n, "Next %d fish: rare fish 3x as likely", FISH_LURE_CASTS); break;
    }
}
static void buyDeal(int i) {
    if (i < 0 || i >= MERCHANT_SLOTS) return;
    if (merchantBought & (1 << i)) { setToast("Sold out! Come back another night"); playSfx(SFX_DENY); return; }
    if (money < deals[i].price)    { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    switch (deals[i].kind) {
    case DEAL_POTION:
        potions[deals[i].potion]++;
        setToast("Bought! Drink it at the Alchemist (Merchant tab)");
        break;
    case DEAL_CRATE: {
        int a = NUM_CRAFTABLE / 2 + rand() % (NUM_CRAFTABLE / 2), b = NUM_CRAFTABLE / 2 + rand() % (NUM_CRAFTABLE / 2);
        addRecipeIngredients(a);
        addRecipeIngredients(b);
        setToast("Ingredients for a %s + %s", KIND_NAMES[RECIPES[a].kind], KIND_NAMES[RECIPES[b].kind]);
        break;
    }
    case DEAL_TREAT: {
        bool any = (petActive >= 0 && petLevel(petActive) < PET_MAX_LEVEL) || (petActive2 >= 0 && petLevel(petActive2) < PET_MAX_LEVEL);
        if (!any) { setToast(petActive < 0 ? "Bring a pet along first" : "Your pets are already max level"); playSfx(SFX_DENY); return; }
        petGainXp(petActive, DEAL_TREAT_XP);
        petGainXp(petActive2, DEAL_TREAT_XP);
        setToast("Your pets loved the treat! +%d XP", DEAL_TREAT_XP);
        break;
    }
    default:
        fishLure += FISH_LURE_CASTS;
        setToast("Golden Lure: rare fish bite more for %d casts", fishLure);
        break;
    }
    money -= deals[i].price;
    merchantBought |= 1 << i;
    playSfx(SFX_BUY);
    saveDirty = true;
}

static void riversideTick(void) {
    incomeTick();
    weatherTick();
    if (menu == MENU_MERCHANT && !merchantHere()) { menu = MENU_NONE; setToast("The merchant packed up at sunrise"); }
}

static void extrasTick(void) {
    for (int c = 0; c < NUM_CAVES; c++)
        if (c == curCave && floorNum > deepest[c]) deepest[c] = floorNum;
    if (scene == SCENE_TOWN) {
        autoMineTick();
        petTick();
    }
    cartTick();                                   // Mine Cart: sells a full backpack
    if (frameCount % 30 == 0 || toastTimer == 0) checkAchievements();
    looksTick();                                  // Wardrobe: what the miner wears + new-look toasts
    if (frameCount % 300 == 1) questCheckDay(questDay >= 0);   // new quests every real day
    riversideTick();                                           // weather, merchant, income estimate
    if (bossFlash > 0) bossFlash--;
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
static bool nearQuestBoard(void) { return townArea == 1 && playerX >= HALL_PLOT_X0 && playerX <= HALL_PLOT_X1; }
static bool nearTrophies(void) { return townArea == 1 && playerX >= HALL_TROPHY_X0 && playerX <= HALL_TROPHY_X1; }
static bool nearSeller(void) { return inZone(SELLER_X0, SELLER_X1); }
static bool nearShop(void)   { return inZone(SHOP_X0, SHOP_X1); }
static bool nearAlch(void)   { return inZone(ALCH_X0, ALCH_X1); }
static bool cavesPortalOpen(void) { return rebirths >= 1 || cavesPortalCheat || cavesAllCheat; }
static bool nearPortal(void) { return cavesPortalOpen() && inZone(PORTAL_X0, PORTAL_X1); }
static bool nearDoor(void)   { return rebirthUnlocked && inZone(DOOR_X0, DOOR_X1); }
static bool nearFishSpot(void) { return townArea == 2 && playerX >= FISH_SPOT_X0 && playerX <= FISH_SPOT_X1; }
static bool nearMerchant(void) { return townArea == 2 && playerX >= MERCHANT_X0 && playerX <= MERCHANT_X1; }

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
    if (menu == MENU_SHOP && shopTab == 3) return NUM_LOOK_SLOTS;
    if (menu == MENU_SHOP && shopTab == 1) return NUM_PICKS - 1;
    if (menu == MENU_SHOP && shopTab == 2) return NUM_PETS + 1;      // + Second Pet Slot row
    if (menu == MENU_STATS) return statsTab == 1 ? NUM_ACH : 1;
    if (menu == MENU_QUEST) return NUM_QUESTS;
    if (menu == MENU_SHOP) {
        int n = 0;
        for (int i = 0; i < NUM_UPGRADES; i++) if (upgradeVisible(i)) n++;
        return n;
    }
    if (menu == MENU_ALCH) return NUM_CRAFTABLE;              // per tab
    if (menu == MENU_MERCHANT) return MERCHANT_SLOTS;
    if (menu == MENU_SELL) { int n = sellRowCount(); return n > 0 ? n : 1; }
    if (menu == MENU_CAVES) {
        int unlocked = (rebirths < 1 && cavesPortalCheat) ? 1 : rebirths;   // cheat opens Crimson World
        if (cavesAllCheat) unlocked = NUM_CAVES - 1;
        return unlocked + 1 < NUM_CAVES ? unlocked + 1 : NUM_CAVES;
    }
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

// Top screen camera: slides down into the depth view once you've been mining
// for a moment without touching the town buttons, and back up as soon as you
// press one (or open a menu, or need to sell).
static bool depthWanted(void) {
    if (!depthAuto || scene != SCENE_TOWN || menu != MENU_NONE || invOpen || fxTimer > 0 || noticeTimer > 0) return false;
    if (backpackCount() >= backpackCap() && !(upgradeLevel[UP_CART] > 0 && cartOn)) return false;   // time to sell
    return townInputAge > DEPTH_DELAY && mineTapAge < townInputAge;
}
static void cameraTick(u32 kDown, u32 kHeld, circlePosition cp) {
    if (townInputAge < 100000) townInputAge++;
    if (mineTapAge < 100000) mineTapAge++;
    if ((kDown & (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_ZL))
        || (kHeld & (KEY_DLEFT | KEY_DRIGHT)) || cp.dx < -30 || cp.dx > 30)
        townInputAge = 0;
    if (kHeld & KEY_TOUCH) mineTapAge = 0;
    float want = depthWanted() ? 1.0f : 0.0f;
    topCam += (want - topCam) * 0.12f;
    if (fabsf(want - topCam) < 0.002f) topCam = want;
    float d = (float)floorNum - depthScroll;
    if (d > 30 || d < -30) depthScroll = (float)floorNum;   // new world or rebirth: jump there
    else depthScroll += d * 0.08f;
}

static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    frameCount++;
    playFrames++;
    runFrames++;
    cameraTick(kDown, kHeld, cp);
    comboTick();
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

    extrasTick();                                 // pets, Auto-Miner, achievements

#if DEBUG_CHEATS
    if (kDown & KEY_ZL) {                         // ZL toggles the cheat menu from anywhere
        if (menu == MENU_CHEAT) menu = MENU_NONE;
        else { menu = MENU_CHEAT; menuSel = 0; invOpen = false; roomPrompt = PROMPT_NONE; }
        goto done;
    }
    if (menu == MENU_CHEAT) {
        if (kDown & KEY_DUP)   menuSel = (menuSel + NUM_CHEATS - 1) % NUM_CHEATS;
        if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % NUM_CHEATS;
        if (kDown & KEY_B)     menu = MENU_NONE;
        else if (kDown & KEY_A) runCheat(menuSel);
        goto done;
    }
#endif

    if ((kDown & KEY_SELECT) && upgradeLevel[UP_CART] > 0) {   // Mine Cart on/off, from anywhere
        cartOn = !cartOn;
        setToast(cartOn ? "Mine cart ON: auto-sells a full backpack" : "Mine cart OFF: your ore stays for crafting");
        playSfx(SFX_TAB);
        saveDirty = true;
    }

    if (scene == SCENE_ROOM) { updateRoom(kDown, kHeld, touch, cp); goto done; }

    // "Wipe your save?" box: only Y wipes, A/B/X back out
    if (menu == MENU_STATS && resetConfirm) {
        if (kDown & KEY_Y) wipeSave();
        else if (kDown & (KEY_A | KEY_B | KEY_X)) { resetConfirm = false; playSfx(SFX_CURSOR); }
        goto done;
    }

    if (menu == MENU_FISH) { fishTick(kDown, kHeld); goto done; }   // fishing uses A (hold) itself
    if (menu == MENU_FISHLOG) { fishLogTick(kDown); goto done; }

    // ---- Menus ----
    if (menu != MENU_NONE) {
        int rows = menuRowCount();
        if (menuSel >= rows) menuSel = rows - 1;
        if (kDown & KEY_DUP)   menuSel = (menuSel + rows - 1) % rows;
        if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % rows;
        if ((kDown & (KEY_DUP | KEY_DDOWN)) && rows > 1) playSfx(SFX_CURSOR);
        if (kDown & KEY_B)     menu = MENU_NONE;

        if (menu == MENU_SHOP) {
            if (kDown & (KEY_DLEFT | KEY_DRIGHT)) {          // switch tab
                shopTab = (shopTab + ((kDown & KEY_DRIGHT) ? 1 : 3)) % 4;
                playSfx(SFX_TAB);
                menuSel = 0;
            } else if (shopTab == 3) {                       // Wardrobe: A/R next look, Y/L previous
                int step = (kDown & (KEY_A | KEY_R)) ? 1 : (kDown & (KEY_Y | KEY_L)) ? -1 : 0;
                if (step) wardrobeStep(menuSel, step);
            } else if (kDown & KEY_A) {
                if (shopTab == 0)      buyUpgrade(shopUpgradeAt(menuSel));
                else if (shopTab == 1) craftPick(menuSel + 1);
                else                   petAction(menuSel);
            }
        } else if (menu == MENU_STATS) {
            if ((kDown & (KEY_DLEFT | KEY_DRIGHT)) && statsTab != 1) {   // board: stats <-> ores
                statsTab = statsTab == 0 ? 2 : 0;
                playSfx(SFX_TAB);
                menuSel = 0;
            } else if ((kDown & KEY_X) && statsTab == 0) {
                resetConfirm = true;                                 // asks first, see above
                playSfx(SFX_CURSOR);
            }
        } else if (menu == MENU_SELL) {
            int type = sellRowType(menuSel);
            int have = type >= 0 ? inventory[type] : 0;
            if (kDown & (KEY_DUP | KEY_DDOWN)) sellQty = have;          // new ore: start at all of it
            int step = 0;
            if (kDown & KEY_DRIGHT) step += 1;
            if (kDown & KEY_DLEFT)  step -= 1;
            if (kDown & KEY_R)      step += 10;
            if (kDown & KEY_L)      step -= 10;
            if (step) {
                int q = sellQty + step;
                if (q < 1) q = 1;
                if (q > have) q = have;
                if (q != sellQty) playSfx(SFX_CURSOR);
                sellQty = q;
            }
            if (kDown & KEY_X) { sellQty = have; playSfx(SFX_CURSOR); }   // X: all of this ore
            if (sellQty > have) sellQty = have;
            if ((kDown & KEY_A) && type >= 0) {
                sellSome(type, sellQty);
                int rows = sellRowCount();
                if (rows == 0) menu = MENU_NONE;
                else {
                    if (menuSel >= rows) menuSel = rows - 1;
                    int nt = sellRowType(menuSel);
                    sellQty = nt >= 0 ? inventory[nt] : 0;
                }
            }
        } else if (menu == MENU_ALCH) {
            if (kDown & (KEY_DLEFT | KEY_DRIGHT)) {          // Brew <-> Merchant potions
                alchTab ^= 1;
                playSfx(SFX_TAB);
            } else if (kDown & KEY_A) {
                if (alchTab == 0) craftPotion(menuSel);
                else { setToast("Only the traveling merchant sells these"); playSfx(SFX_DENY); }
            }
            if (kDown & KEY_X) drinkPotion(alchTab * NUM_CRAFTABLE + menuSel);
        } else if (menu == MENU_MERCHANT) {
            if (kDown & KEY_A) buyDeal(menuSel);
        } else if (menu == MENU_QUEST) {
            if (kDown & KEY_A) claimQuest(menuSel);
        } else if (menu == MENU_CAVES) {
            if (kDown & KEY_A) {
                if (menuSel == curCave)            setToast("You're already here");
                else if (backpackCount() > 0)      setToast("Sell your ore before switching worlds");
                else { switchCave(menuSel); menu = MENU_NONE; }
            }
        }
        goto done;
    }

    // ---- Town ----
    if (kDown & KEY_R) invOpen = !invOpen;
    if (kDown & KEY_L) {                                      // depth view on/off
        depthAuto = !depthAuto;
        setToast(depthAuto ? "Depth view ON: the top screen follows you down" : "Depth view OFF: the top screen stays in town");
        playSfx(SFX_TAB);
        saveDirty = true;
    }

    float move = 0.0f;
    if ((kHeld & KEY_DLEFT)  || cp.dx < -30) move -= PLAYER_SPEED;
    if ((kHeld & KEY_DRIGHT) || cp.dx >  30) move += PLAYER_SPEED;
    playerX += move;
    if (townArea == 0 && playerX < 8.0f && move < 0)        { townArea = 1; playerX = 384.0f; petTopX = 400.0f; }   // walk left: Hall of Fame
    else if (townArea == 1 && playerX > 392.0f && move > 0) { townArea = 0; playerX = 16.0f;  petTopX = 0.0f; }     // walk right: back to town
    else if (townArea == 0 && playerX > 392.0f && move > 0) { townArea = 2; playerX = 16.0f;  petTopX = 0.0f; }     // walk right: Riverside
    else if (townArea == 2 && playerX < 8.0f && move < 0)   { townArea = 0; playerX = 384.0f; petTopX = 400.0f; }   // walk left: back to town
    if (playerX < 8.0f)   playerX = 8.0f;
    if (playerX > 392.0f) playerX = 392.0f;
    if (townArea == 2 && playerX > RIVERSIDE_MAX_X) playerX = RIVERSIDE_MAX_X;   // end of the dock

    if ((kDown & KEY_B) && jumpH == 0.0f) jumpV = 6.5f;      // just for fun
    if (jumpH > 0.0f || jumpV > 0.0f) {
        jumpH += jumpV;
        jumpV -= 0.55f;
        if (jumpH <= 0.0f) { jumpH = 0.0f; jumpV = 0.0f; }
    }

    if (kDown & KEY_A) {
        if (nearSeller())     sellAll();
        else if (nearShop())  { menu = MENU_SHOP;  menuSel = 0; invOpen = false; playSfx(SFX_SHOP_OPEN); }
        else if (nearAlch())  { menu = MENU_ALCH;  menuSel = 0; invOpen = false; playSfx(SFX_ALCH_OPEN); }
        else if (nearBoard())    { menu = MENU_STATS; statsTab = 0; menuSel = 0; invOpen = false; resetConfirm = false; }
        else if (nearTrophies()) { menu = MENU_STATS; statsTab = 1; menuSel = 0; invOpen = false; }
        else if (nearQuestBoard()) { questCheckDay(false); menu = MENU_QUEST; menuSel = 0; invOpen = false; playSfx(SFX_TAB); }
        else if (nearFishSpot()) startFishing();
        else if (nearMerchant()) {
            if (merchantHere()) { merchantRoll(); menu = MENU_MERCHANT; menuSel = 0; invOpen = false; playSfx(SFX_SHOP_OPEN); }
            else setToast("The merchant only visits on some nights");
        }
    }
    if ((kDown & KEY_Y) && nearFishSpot()) openFishLog(false);
    if ((kDown & KEY_Y) && nearSeller()) {                    // Marketplace: choose what to sell
        if (sellRowCount() == 0) { setToast("Nothing to sell"); playSfx(SFX_DENY); }
        else {
            menu = MENU_SELL; menuSel = 0; sellScroll = 0; invOpen = false;
            sellQty = inventory[sellRowType(0)];
            playSfx(SFX_TAB);
        }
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
            else {
                bossRedig = true; generateFloor(); bossRedig = false;
                if (goldenFloor) { setToast("GOLDEN FLOOR! Every block is %s", BLOCKS[goldenOre].name); playSfx(SFX_BUY); }
                else setToast("Digging floor %d again", floorNum);
            }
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
            holdTimer += 4;                                           // quarter-frames
            if (iv > 0 && holdTimer >= iv) {
                if (touchCell(touch, &cx, &cy)) holdTapBlock(cx, cy);
                holdTimer -= iv;                                      // keep the remainder for exact rates
                if (holdTimer >= iv) holdTimer = 0;
            } else if (iv <= 0) holdTimer = 0;
        }
    }

done:
    saveTick();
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

    // Smooth baked font (font.c): outline, shadow and shine are in the letters, 1 draw each
    float w = fontWidth(buf, scale);
    if (align == AL_CENTER)     x -= w / 2.0f;
    else if (align == AL_RIGHT) x -= w;
    fontDraw(buf, x, y, scale, color);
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
static u32 grey(void)   { return C2D_Color32(205, 205, 222, 255); }
static u32 green(void)  { return C2D_Color32(130, 238, 130, 255); }
static u32 red(void)    { return C2D_Color32(255, 125, 120, 255); }
static u32 gold(void)   { return C2D_Color32(255, 200, 70, 255); }
static u32 purple(void) { return C2D_Color32(225, 175, 255, 255); }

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
        x += drawTextf(AL_LEFT, x, 18, 0.5f, i == sel ? gold() : C2D_Color32(150, 150, 175, 255), "%s", names[i]) + 14;
}

// ---- Shop look: a wooden shop counter with brass trim ----
static void shopPanel(void) {
    rect(16, 14, 368, 224, 22, 16, 12, 250);                 // dark wood border
    rect(18, 16, 364, 220, 46, 34, 25, 250);                 // planks
    for (int x = 18; x < 382; x += 26) rect(x, 38, 1, 174, 40, 29, 21, 250);
    rect(18, 16, 364, 21, 30, 22, 16, 255);                  // header bar
    rect(18, 37, 364, 1, 205, 160, 80, 255);                 // brass trim
    rect(18, 212, 364, 1, 205, 160, 80, 255);
    static const int rx[2] = { 19, 378 }, ry[2] = { 17, 232 };
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) rect(rx[i], ry[j], 3, 3, 230, 190, 100, 255);   // rivets
}

// One row of the list: a plank card, brass-outlined when selected
static void shopRow(float y, float h, bool sel) {
    if (sel) {
        rect(22, y - 4, 356, h + 4, 230, 188, 90, 255);
        rect(23, y - 3, 354, h + 2, 120, 90, 50, 255);
    }
    rect(24, y - 2, 352, h, sel ? 98 : 60, sel ? 74 : 45, sel ? 48 : 32, 255);
    rect(24, y - 2, 352, 1, sel ? 134 : 78, sel ? 104 : 59, sel ? 66 : 42, 255);       // top highlight
    rect(24, y - 3 + h, 352, 1, 34, 24, 17, 255);                                        // bottom shadow
    if (sel) {                                                                           // little pointer
        float b = (frameCount / 15) % 2 ? 1.0f : 0.0f;
        rect(18 - b, y + h / 2 - 5, 2, 8, 255, 220, 110, 255);
        rect(20 - b, y + h / 2 - 4, 2, 6, 255, 220, 110, 255);
        rect(22 - b, y + h / 2 - 3, 2, 4, 255, 220, 110, 255);
    }
}

// 12 x 12 pixel icon for each upgrade
static void upgradeIcon(int id, float x, float y) {
    switch (id) {
    case UP_PACK:       // backpack
        rect(x + 2, y + 3, 8, 9, 150, 100, 56, 255);
        rect(x + 4, y + 1, 4, 3, 120, 80, 44, 255);
        rect(x + 3, y + 7, 6, 3, 120, 80, 44, 255);
        rect(x + 5, y + 8, 2, 1, 230, 200, 90, 255);
        break;
    case UP_DAMAGE:     // pickaxe
        rect(x + 1, y + 1, 10, 3, 190, 196, 210, 255);
        rect(x + 1, y + 4, 2, 2, 190, 196, 210, 255);
        rect(x + 9, y + 4, 2, 2, 190, 196, 210, 255);
        rect(x + 5, y + 4, 2, 8, 150, 100, 56, 255);
        break;
    case UP_SPEED:      // lightning bolt
        rect(x + 6, y, 4, 2, 255, 220, 80, 255);
        rect(x + 4, y + 2, 4, 3, 255, 220, 80, 255);
        rect(x + 3, y + 5, 7, 2, 255, 220, 80, 255);
        rect(x + 5, y + 7, 3, 2, 255, 220, 80, 255);
        rect(x + 3, y + 9, 3, 3, 255, 220, 80, 255);
        break;
    case UP_CRIT:       // star
        rect(x + 5, y, 2, 3, 255, 120, 90, 255);
        rect(x, y + 3, 12, 3, 255, 120, 90, 255);
        rect(x + 2, y + 6, 8, 2, 255, 120, 90, 255);
        rect(x + 1, y + 8, 4, 3, 255, 120, 90, 255);
        rect(x + 7, y + 8, 4, 3, 255, 120, 90, 255);
        break;
    case UP_CART:       // mine cart
        rect(x, y + 3, 12, 6, 118, 84, 52, 255);
        rect(x, y + 3, 12, 1, 180, 180, 190, 255);
        rect(x + 2, y + 1, 3, 2, 235, 195, 40, 255);
        rect(x + 6, y + 1, 3, 2, 90, 225, 235, 255);
        rect(x + 1, y + 9, 3, 3, 50, 50, 56, 255);
        rect(x + 8, y + 9, 3, 3, 50, 50, 56, 255);
        break;
    case UP_VALUE:      // gold coin
        rect(x + 3, y + 1, 6, 10, 240, 196, 60, 255);
        rect(x + 1, y + 3, 10, 6, 240, 196, 60, 255);
        rect(x + 5, y + 3, 2, 6, 190, 140, 30, 255);
        rect(x + 3, y + 2, 2, 2, 255, 240, 160, 255);
        break;
    case UP_LUCK:       // four-leaf clover
        rect(x + 2, y + 1, 4, 4, 90, 200, 90, 255);
        rect(x + 6, y + 1, 4, 4, 90, 200, 90, 255);
        rect(x + 2, y + 5, 4, 4, 90, 200, 90, 255);
        rect(x + 6, y + 5, 4, 4, 90, 200, 90, 255);
        rect(x + 5, y + 8, 2, 4, 60, 140, 60, 255);
        break;
    case UP_CRITPOW:    // fist-sized burst
        rect(x + 4, y, 4, 12, 255, 90, 60, 255);
        rect(x, y + 4, 12, 4, 255, 90, 60, 255);
        rect(x + 4, y + 4, 4, 4, 255, 230, 120, 255);
        break;
    case UP_PETDMG:     // paw print
        rect(x + 3, y + 6, 6, 5, 200, 150, 110, 255);
        rect(x + 1, y + 3, 2, 3, 200, 150, 110, 255);
        rect(x + 4, y + 1, 2, 3, 200, 150, 110, 255);
        rect(x + 7, y + 1, 2, 3, 200, 150, 110, 255);
        rect(x + 10, y + 3, 2, 3, 200, 150, 110, 255);
        break;
    case UP_CHEST:      // treasure chest
        rect(x, y + 3, 12, 8, 150, 95, 45, 255);
        rect(x, y + 6, 12, 1, 240, 196, 60, 255);
        rect(x + 5, y + 5, 2, 3, 240, 196, 60, 255);
        break;
    default:            // anything else: a gem
        rect(x + 3, y + 2, 6, 8, 120, 200, 255, 255);
        rect(x + 1, y + 4, 10, 4, 120, 200, 255, 255);
        break;
    }
}

static void drawShopTabs(void) {
    static const char* const names[4] = { "UPGRADES", "PICKAXES", "PETS", "WARDROBE" };
    for (int i = 0; i < 4; i++) {
        float x = 22 + i * 68;
        bool sel = (i == shopTab);
        if (sel) {
            rect(x, 17, 66, 21, 205, 160, 80, 255);
            rect(x + 1, 18, 64, 20, 98, 74, 48, 255);
        } else {
            rect(x + 1, 19, 64, 17, 40, 30, 22, 255);
        }
        drawTextf(AL_CENTER, x + 33, 20, 0.42f, sel ? gold() : C2D_Color32(160, 145, 125, 255), "%s", names[i]);
    }
}

static void drawPickTab(void) {
    for (int i = 1; i < NUM_PICKS; i++) {
        int row = i - 1;
        float y = 42 + row * 28;
        bool sel = (row == menuSel);
        const PickInfo* pk = &PICKS[i];
        shopRow(y, 26, sel);
        rect(29, y + 2, 10, 3, pk->r, pk->g, pk->b, 255);            // little pickaxe in its metal color
        rect(29, y + 5, 2, 2, pk->r, pk->g, pk->b, 255);
        rect(37, y + 5, 2, 2, pk->r, pk->g, pk->b, 255);
        rect(33, y + 5, 2, 12, 150, 100, 56, 255);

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
        else if (owned)     drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(185, 185, 195, 255), "OWNED");
        else if (next)      drawTextf(AL_RIGHT, 368, y + 3, 0.45f, canCraftPick(i) ? green() : red(), "CRAFT");
        else                drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(145, 145, 165, 255), "LOCKED");
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: craft   B: close");
}

// Pet sprites (16 x 14 pixel art) live in scenery.c. Flyers flap all the
// time; walkers only step while they move.
static void drawPetEx(float x, float y, int id, bool moving, bool faceLeft, bool lit) {
    int anim = PETS[id].flies ? (frameCount / 6) % 2 : moving ? (frameCount / 8) % 2 : 0;
    drawPetSprite(id, x, y, anim, faceLeft, lit);
}
static void drawPetAt(float x, float y, int id, float sc) {     // menus: standing, facing right
    (void)sc;
    drawPetEx(x, y, id, false, false, false);
}

// The active pets trotting (or flying) behind you in town
static void drawPetTopOne(int id, float topX, float gap) {
    float bob = PETS[id].flies ? 3.0f * sinf(frameCount * 0.1f + gap) - 18.0f : -fabsf(2.0f * sinf(frameCount * 0.15f));
    bool moving = fabsf(fabsf(playerX - topX) - gap) > 1.5f;
    drawPetEx(topX, 183 + (PETS[id].flies ? bob : 0), id, moving, topX > playerX, true);
}
static void drawPetTop(void) {
    if (petActive2 >= 0) drawPetTopOne(petActive2, pet2TopX, 34.0f);
    if (petActive >= 0)  drawPetTopOne(petActive, petTopX, 18.0f);
}

// The active pets mining in the cave
static void drawPetBottomOne(int id, float bx, float by, int ptx, int pty, int timer, bool faceL, int k) {
    float bob = 1.5f * sinf(frameCount * 0.12f + k * 2.0f);
    const PetInfo* p = &PETS[id];
    if (ptx >= 0 && !floorCleared && timer > p->interval - 8)   // little swing flash right before a hit
        rect(FIELD_X + ptx * BLOCK + 4, pty * BLOCK + 4, 7, 7, 255, 240, 180, 200);
    drawPetEx(bx, by + bob, id, true, faceL, false);
}
static void drawPetBottom(void) {
    if (petActive >= 0)  drawPetBottomOne(petActive, petBX, petBY, petTX, petTY, petTimer, petFaceL, 0);
    if (petActive2 >= 0) drawPetBottomOne(petActive2, pet2BX, pet2BY, pet2TX, pet2TY, pet2Timer, pet2FaceL, 1);
}

static void drawPetTab(void) {
    for (int i = 0; i < NUM_PETS; i++) {
        float y = 40 + i * 26;
        bool sel = (i == menuSel);
        const PetInfo* p = &PETS[i];
        shopRow(y, 24, sel);
        drawPetAt(38, y + 11, i, 1.0f);
        int lv = petLevel(i);
        float w = drawTextf(AL_LEFT, 52, y - 2, 0.46f, white(), "%s", p->name);
        if (petOwned[i]) {
            w += drawTextf(AL_LEFT, 57 + w, y - 1, 0.4f, gold(), "Lv %d", lv) + 5;
            if (PET_ABILITY[i].name)
                drawTextf(AL_LEFT, 57 + w, y, 0.34f, lv >= PET_ABILITY_LEVEL ? green() : grey(),
                          lv >= PET_ABILITY_LEVEL ? "%s" : "Lv 5: %s", PET_ABILITY[i].name);
            int pct = p->dmgPct * (100 + PET_DMG_PER_LEVEL * (lv - 1)) / 100;
            float x2 = 52 + drawTextf(AL_LEFT, 52, y + 11, 0.37f, grey(), "Every %d.%ds, %d%% tap dmg%s",
                                      p->interval / 60, p->interval % 60 / 6, pct, p->canCrit ? ", crits" : "");
            if (lv >= PET_MAX_LEVEL) drawTextf(AL_LEFT, x2 + 8, y + 11, 0.37f, gold(), "MAX LEVEL");
            else {
                int lo = petXpFor(lv), hi = petXpFor(lv + 1);
                rect(x2 + 8, y + 15, 50, 4, 50, 52, 76, 255);
                rect(x2 + 8, y + 15, 50.0f * (petXp[i] - lo) / (hi - lo), 4, 120, 200, 255, 255);
                drawTextf(AL_LEFT, x2 + 62, y + 11, 0.34f, grey(), "%d/%d XP", petXp[i], hi);
            }
        } else
            drawTextf(AL_LEFT, 52, y + 11, 0.37f, grey(), "Mines every %d.%ds for %d%% of your tap damage%s",
                      p->interval / 60, p->interval % 60 / 6, p->dmgPct, p->canCrit ? ", can crit" : "");
        if (petActive == i || petActive2 == i) drawTextf(AL_RIGHT, 368, y + 3, 0.45f, green(), "FOLLOWING");
        else if (petOwned[i])  drawTextf(AL_RIGHT, 368, y + 3, 0.45f, C2D_Color32(185, 185, 195, 255), "RESTING");
        else {
            char c[24];
            fmtNum(c, sizeof(c), p->cost);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, money >= p->cost ? green() : red(), "$%s", c);
        }
    }
    {   // one-time upgrade: Second Pet Slot
        float y = 40 + NUM_PETS * 26;
        bool sel = (menuSel == NUM_PETS);
        shopRow(y, 24, sel);
        rect(31, y + 3, 6, 12, 120, 110, 150, 255);              // two little leash tags
        rect(39, y + 5, 6, 12, 255, 210, 90, 255);
        drawTextf(AL_LEFT, 52, y - 2, 0.46f, white(), "Second Pet Slot");
        drawTextf(AL_LEFT, 52, y + 11, 0.37f, grey(), "One-time upgrade: two pets follow you and mine together");
        if (petSlot2) drawTextf(AL_RIGHT, 368, y + 3, 0.45f, green(), "OWNED");
        else {
            char c[24];
            fmtNum(c, sizeof(c), PET_SLOT2_COST);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, money >= PET_SLOT2_COST ? green() : red(), "$%s", c);
        }
    }
    if (menuSel >= 0 && menuSel < NUM_PETS && PET_ABILITY[menuSel].name)
        drawTextf(AL_CENTER, 200, 197, 0.38f, petLevel(menuSel) >= PET_ABILITY_LEVEL && petOwned[menuSel] ? green() : grey(),
                  "%s (Lv %d): %s", PET_ABILITY[menuSel].name, PET_ABILITY_LEVEL, PET_ABILITY[menuSel].text);
    else
        drawTextf(AL_CENTER, 200, 197, 0.38f, grey(), petSlot2 ? "Pets mine on their own. Two can follow you at once."
                                                               : "Pets mine on their own. One can follow you at a time.");
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: adopt / call / rest   B: close");
}

static void statLine(float x, float y, const char* label, const char* value) {
    drawTextf(AL_LEFT, x, y, 0.42f, grey(), "%s", label);
    drawTextf(AL_RIGHT, x + 164, y, 0.42f, white(), "%s", value);
}

static void drawResetConfirm(void) {
    rect(0, 0, 400, 240, 0, 0, 0, 150);
    rect(60, 62, 280, 116, 40, 12, 16, 252);
    rect(60, 62, 280, 3, 230, 90, 90, 255);
    drawTextf(AL_CENTER, 200, 72, 0.6f, red(), "RESET SAVE?");
    drawTextf(AL_CENTER, 200, 100, 0.42f, white(), "This deletes your whole save file:");
    drawTextf(AL_CENTER, 200, 114, 0.42f, white(), "money, ores, upgrades, rebirths, pets,");
    drawTextf(AL_CENTER, 200, 128, 0.42f, white(), "achievements and stats. It can't be undone.");
    drawTextf(AL_CENTER, 200, 154, 0.46f, gold(), "Y: Yes, wipe everything      B: No");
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
        snprintf(v, sizeof(v), "%d", deepestAny());   statLine(28, y + 4 * d, "Max depth", v);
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
            if (petActive2 >= 0) drawTextf(AL_LEFT, 42, 187, 0.42f, gold(), "Pets: %s Lv %d + %s Lv %d", PETS[petActive].name,
                                           petLevel(petActive), PETS[petActive2].name, petLevel(petActive2));
            else                 drawTextf(AL_LEFT, 42, 187, 0.42f, gold(), "Pet: %s Lv %d", PETS[petActive].name, petLevel(petActive));
        } else {
            drawTextf(AL_LEFT, 42, 187, 0.42f, grey(), "No pet (adopt one in the Shop)");
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: switch page   X: reset save   B: close");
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
            drawTextf(AL_LEFT, x + 14, y, 0.4f, seen ? white() : C2D_Color32(145, 145, 165, 255), "%s", BLOCKS[t].name);
            fmtNum(v, sizeof(v), oreMined[t]);
            drawTextf(AL_RIGHT, x + 164, y, 0.4f, seen ? green() : C2D_Color32(145, 145, 165, 255), "%s", v);
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Ore mined in total     Left/Right: switch page   B: close");
    }
}

// ===================================================================
//  Hall of Fame: the part of town left of the Marketplace (art in scenery.c).
//  Holds the Stats Board and the Trophy Hall, plus an empty plot that's
//  saved for a future building.
// ===================================================================
static void drawHall(void) {
    drawQuestBoard(HALL_PLOT_X0, frameCount, anyQuestReady());   // was the empty plot
    drawStatsBoard(HALL_BOARD_X0, frameCount);
    drawTrophyHall(HALL_TROPHY_X0, frameCount, achDone, NUM_ACH);

    // Numbers chalked on the board
    char a[24], b[24];
    fmtNum(a, sizeof(a), statBlocks);
    fmtNum(b, sizeof(b), statEarned);
    u32 chalk = C2D_Color32(228, 236, 226, 255);
    float bx = HALL_BOARD_X0 + 8;
    drawTextf(AL_LEFT, bx, 119, 0.34f, chalk, "Max depth: %d", deepestAny());
    drawTextf(AL_LEFT, bx, 131, 0.34f, chalk, "Blocks: %s", a);
    drawTextf(AL_LEFT, bx, 143, 0.34f, chalk, "Earned: $%s", b);
}

static void drawHallLabels(void) {
    drawTextf(AL_CENTER, (HALL_BOARD_X0 + HALL_BOARD_X1) / 2, 86, 0.5f, white(), "STATS BOARD");
    drawTextf(AL_CENTER, (HALL_PLOT_X0 + HALL_PLOT_X1) / 2, 84, 0.5f, anyQuestReady() ? gold() : white(), "QUEST BOARD");
    drawTextf(AL_CENTER, (HALL_TROPHY_X0 + HALL_TROPHY_X1) / 2, 80, 0.5f, gold(), "TROPHY HALL");
    drawTextf(AL_RIGHT, 396, 226, 0.36f, white(), "TOWN >");
}

// Wardrobe tab: a tall mirror with your miner on the left, the four
// look slots on the right. Browsing a locked item tries it on in the mirror.
static void drawWardrobeTab(void) {
    rect(24, 42, 116, 168, 30, 22, 16, 255);                 // mirror: dark wood frame
    rect(27, 45, 110, 162, 205, 160, 80, 255);               // brass
    rect(29, 47, 106, 158, 52, 62, 88, 255);                 // glass
    rect(29, 47, 106, 3, 74, 86, 116, 255);
    for (int i = 0; i < 6; i++) rect(36 + i * 3, 56 + i * 3, 3, 24, 70, 82, 112, 255);   // shine
    rect(29, 186, 106, 19, 92, 66, 44, 255);                 // floorboards
    rect(29, 186, 106, 1, 128, 96, 62, 255);
    rect(29, 195, 106, 1, 70, 50, 34, 255);
    drawMinerPreview(74, 198, 4, frameCount, wardBrowse[0], wardBrowse[1], wardBrowse[2], wardBrowse[3]);
    bool tryOn = false;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) if (!lookUnlocked(s, wardBrowse[s])) tryOn = true;
    if (tryOn) {
        rect(29, 51, 106, 15, 120, 30, 34, 230);
        drawTextf(AL_CENTER, 82, 51, 0.38f, white(), "LOCKED - TRY-ON ONLY");
    }

    for (int s = 0; s < NUM_LOOK_SLOTS; s++) {
        float y = 44 + s * 38;
        bool sel = (s == menuSel);
        int id = wardBrowse[s];
        bool open = lookUnlocked(s, id);
        if (sel) {
            rect(144, y - 2, 234, 38, 230, 188, 90, 255);
            rect(145, y - 1, 232, 36, 120, 90, 50, 255);
        }
        rect(146, y, 230, 34, sel ? 98 : 60, sel ? 74 : 45, sel ? 48 : 32, 255);
        rect(146, y, 230, 1, sel ? 134 : 78, sel ? 104 : 59, sel ? 66 : 42, 255);
        drawTextf(AL_LEFT, 152, y, 0.34f, C2D_Color32(200, 180, 150, 255), "%s", LOOK_SLOT_NAMES[s]);
        drawTextf(AL_RIGHT, 370, y, 0.34f, C2D_Color32(200, 180, 150, 255), "%d / %d", id + 1, LOOK_N[s]);
        drawTextf(AL_LEFT, 152, y + 9, 0.46f, open ? white() : grey(), sel ? "< %s >" : "%s", LOOKS[s][id].name);
        if (open) drawTextf(AL_LEFT, 152, y + 21, 0.34f, green(), "Wearing");
        else      drawTextf(AL_LEFT, 152, y + 21, 0.34f, red(), "Locked: %s", LOOKS[s][id].how);
        if (s == LOOK_PICK) drawPickSkinIcon(354, y + 13, 2, id, frameCount);
    }
    drawTextf(AL_CENTER, 260, 196, 0.38f, gold(), "Looks unlocked: %d / %d", looksUnlockedCount(),
              NUM_CHARACTERS + NUM_HATS + NUM_OUTFITS + NUM_PICKSKINS);
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: slot   A/R: next   Y/L: back   Left/Right: tab");
}

static void drawShop(void) {
    shopPanel();
    drawShopTabs();
    drawTextf(AL_RIGHT, 372, 18, 0.55f, green(), "$%s", moneyStr(money));
    if (shopTab == 3) { drawWardrobeTab(); return; }
    if (shopTab == 1) { drawPickTab(); return; }
    if (shopTab == 2) { drawPetTab(); return; }

    int n = menuRowCount();
    enum { UP_VIS = 7 };                               // 7 rows fit above the footer; the list scrolls
    int first = menuSel - UP_VIS / 2;
    if (first > n - UP_VIS) first = n - UP_VIS;
    if (first < 0) first = 0;
    if (first > 0)          drawTextf(AL_RIGHT, 372, 34, 0.4f, grey(), "more ^");
    if (first + UP_VIS < n) drawTextf(AL_RIGHT, 372, 206, 0.4f, grey(), "more v");
    for (int i = first; i < n && i < first + UP_VIS; i++) {
        int id = shopUpgradeAt(i);
        float y = 42 + (i - first) * 24;
        bool sel = (i == menuSel);
        shopRow(y, 23, sel);
        upgradeIcon(id, 30, y + 4);

        float w = drawTextf(AL_LEFT, 48, y - 2, 0.48f, white(), "%s", UPGRADES[id].name);
        {   // level pips: one per 10% of max level
            int pips = 10, full = upgradeLevel[id] * pips / UPGRADES[id].maxLevel;
            for (int k = 0; k < pips; k++)
                rect(56 + w + k * 6, y + 3, 4, 4, k < full ? 255 : 70, k < full ? 210 : 54, k < full ? 90 : 40, 255);
            drawTextf(AL_LEFT, 56 + w + pips * 6 + 4, y, 0.36f, C2D_Color32(200, 180, 150, 255), "Lv %d/%d",
                      upgradeLevel[id], upgradeMax(id));
        }

        char desc[96];                  // longest upgrade description can reach 65 bytes
        describeUpgrade(id, desc, sizeof(desc));
        drawTextf(AL_LEFT, 48, y + 11, 0.37f, C2D_Color32(205, 192, 170, 255), "%s", desc);

        if (upgradeLevel[id] >= upgradeMax(id)) {
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, C2D_Color32(185, 185, 195, 255), "MAX");
        } else {
            long long cost = upgradeCost(id);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, money >= cost ? green() : red(), "$%s", moneyStr(cost));
        }
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   Up/Down: select   A: buy   B: close");
}

static void drawAlchemy(void) {
    rect(16, 14, 368, 224, 16, 10, 28, 247);
    static const char* const tabs[2] = { "BREW", "MERCHANT POTIONS" };
    drawTabs(tabs, 2, alchTab);
    if (alchTab == 1) {                    // x4 / x5 potions: bought from the traveling merchant, drink here
        drawTextf(AL_RIGHT, 372, 20, 0.4f, grey(), "Sold by the traveling merchant");
        for (int r = 0; r < NUM_CRAFTABLE; r++) {
            int i = NUM_CRAFTABLE + r;
            float y = 42 + r * 28;
            rect(24, y - 2, 352, 26, r == menuSel ? 70 : 32, r == menuSel ? 45 : 28, r == menuSel ? 110 : 50, 255);
            drawTextf(AL_LEFT, 32, y - 2, 0.46f, potions[i] > 0 ? white() : grey(), "%s", RECIPES[i].name);
            drawTextf(AL_RIGHT, 368, y - 2, 0.46f, potions[i] > 0 ? gold() : grey(), "Owned: %d", potions[i]);
            drawTextf(AL_LEFT, 32, y + 11, 0.37f, purple(), "%s x%d for 15 minutes", KIND_NAMES[RECIPES[i].kind], RECIPES[i].mult);
        }
        drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   X: drink   B: close");
        return;
    }
    drawTextf(AL_RIGHT, 372, 20, 0.4f, grey(), "Ingredients come from your backpack");

    for (int i = 0; i < NUM_CRAFTABLE; i++) {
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
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Left/Right: tab   A: craft   X: drink   B: close");
}

static void drawSellMenu(void) {
    rect(30, 14, 340, 224, 12, 16, 14, 247);
    rect(30, 14, 340, 2, 120, 220, 120, 255);
    drawTextf(AL_LEFT,  42,  18, 0.6f, green(), "MARKETPLACE");
    drawTextf(AL_RIGHT, 358, 22, 0.4f, grey(), "Choose what to sell");

    int rows = sellRowCount();
    if (menuSel < sellScroll) sellScroll = menuSel;
    if (menuSel >= sellScroll + SELL_ROWS_SHOWN) sellScroll = menuSel - SELL_ROWS_SHOWN + 1;
    if (sellScroll > rows - SELL_ROWS_SHOWN) sellScroll = rows - SELL_ROWS_SHOWN;
    if (sellScroll < 0) sellScroll = 0;

    for (int k = 0; k < SELL_ROWS_SHOWN && sellScroll + k < rows; k++) {
        int row = sellScroll + k, t = sellRowType(row);
        float y = 44 + k * 22;
        bool sel = (row == menuSel);
        rect(40, y - 2, 320, 20, sel ? 45 : 26, sel ? 85 : 32, sel ? 55 : 30, 255);
        rect(46, y + 2, 12, 12, BLOCKS[t].r, BLOCKS[t].g, BLOCKS[t].b, 255);
        drawTextf(AL_LEFT, 64, y, 0.45f, white(), "%s", BLOCKS[t].name);
        drawTextf(AL_LEFT, 170, y, 0.42f, grey(), "x%d", inventory[t]);
        if (sel) {
            drawTextf(AL_LEFT, 214, y, 0.45f, gold(), "< %d >", sellQty);
            drawTextf(AL_RIGHT, 352, y, 0.45f, green(), "$%s", moneyStr(worthOf(t, sellQty)));
        } else {
            drawTextf(AL_RIGHT, 352, y + 1, 0.38f, grey(), "$%s each", moneyStr(worthOf(t, 1)));
        }
    }
    if (sellScroll > 0)                    drawTextf(AL_RIGHT, 364, 34, 0.38f, grey(), "^");
    if (sellScroll + SELL_ROWS_SHOWN < rows) drawTextf(AL_RIGHT, 364, 44 + SELL_ROWS_SHOWN * 22 - 6, 0.38f, grey(), "v");

    drawTextf(AL_CENTER, 200, 200, 0.42f, green(), "Whole backpack is worth $%s", moneyStr(sellTotal()));
    drawTextf(AL_CENTER, 200, 218, 0.36f, grey(), "Up/Down: ore   Left/Right: -/+1   L/R: -/+10   X: all   A: sell   B: close");
}

static void drawCaves(void) {
    // Up to 5 caves fit; the next locked cave is shown greyed out as a teaser
    rect(30, 22, 340, 200, 12, 12, 22, 247);
    drawTextf(AL_CENTER, 200, 26, 0.55f, gold(), "CHOOSE A WORLD");
    int n = menuRowCount();
    int shown = n < NUM_CAVES ? n + 1 : n;
    for (int i = 0; i < shown; i++) {
        float y = 50 + i * 31;
        bool locked = i >= n;
        bool sel = (i == menuSel);
        if (locked)   rect(40, y - 3, 320, 28, 22, 22, 30, 255);
        else if (sel) rect(40, y - 3, 320, 28, 55, 65, 110, 255);
        else          rect(40, y - 3, 320, 28, 30, 32, 52, 255);
        if (locked) {
            drawTextf(AL_LEFT, 48, y - 2, 0.45f, grey(), "%s  (locked)", CAVES[i].name);
            if (i == 1) drawTextf(AL_LEFT, 48, y + 11, 0.36f, grey(), "Rebirth once to open this world");
            else drawTextf(AL_LEFT, 48, y + 11, 0.36f, grey(), "Rebirth %d times to open this world", i);
            continue;
        }
        int fl = (i == curCave) ? floorNum : caveFloor[i];
        drawTextf(AL_LEFT, 48, y - 2, 0.45f, white(), "%s%s", CAVES[i].name, i == curCave ? "  (here)" : "");
        drawTextf(AL_LEFT, 48, y + 11, 0.36f, grey(), "Floor %d/%d    Ore health x%d.%02d    Ore value x%d.%02d",
                  fl, CAVES[i].maxFloor, CAVES[i].hpPct / 100, CAVES[i].hpPct % 100,
                  CAVES[i].valuePct / 100, CAVES[i].valuePct % 100);
    }
    drawTextf(AL_CENTER, 200, 206, 0.38f, grey(), "Up/Down: select   A: go   B: close   (backpack must be empty)");
}

#if DEBUG_CHEATS
static void drawCheatMenu(void) {
    // panel
    rect(16, 14, 368, 212, 8, 8, 14, 250);
    rect(16, 14, 368, 24, 60, 20, 28, 255);                     // header bar
    rect(16, 38, 368, 1, 255, 110, 110, 255);
    drawTextf(AL_LEFT, 26, 17, 0.55f, C2D_Color32(255, 140, 140, 255), "CHEAT MENU");
    drawTextf(AL_RIGHT, 374, 20, 0.42f, white(), "Floor %d   $%s", floorNum, moneyStr(money));

    // list: one line per cheat, scrolls if there are more than fit
    const int VIS = 8, ROW_H = 19;      // plain ints, not an enum: comparing them with NUM_CHEATS warned (-Wenum-compare)
    int first = 0;
    if (NUM_CHEATS > VIS) {
        first = menuSel - VIS / 2;
        if (first > NUM_CHEATS - VIS) first = NUM_CHEATS - VIS;
        if (first < 0) first = 0;
    }
    for (int r = 0; r < VIS && first + r < NUM_CHEATS; r++) {
        int i = first + r;
        float y = 42 + r * ROW_H;
        bool sel = (i == menuSel);
        if (sel) {
            rect(20, y, 354, ROW_H - 1, 80, 34, 44, 255);
            rect(20, y, 3, ROW_H - 1, 255, 120, 120, 255);
            drawTextf(AL_LEFT, 28, y + 2, 0.46f, C2D_Color32(255, 200, 120, 255), ">");
            drawTextf(AL_RIGHT, 368, y + 3, 0.38f, C2D_Color32(255, 200, 120, 255), "A: use");
        } else if (r > 0 && i - 1 != menuSel) {
            rect(36, y - 1, 332, 1, 40, 36, 52, 255);           // divider
        }
        drawTextf(AL_LEFT, 40, y + 2, 0.46f, sel ? white() : grey(), "%2d. %s", i + 1, CHEAT_NAMES[i]);
    }
    if (NUM_CHEATS > VIS) {                                     // scrollbar
        int track = VIS * ROW_H - 1, thumb = track * VIS / NUM_CHEATS;
        rect(377, 42, 3, track, 40, 36, 52, 255);
        rect(377, 42 + (track - thumb) * first / (NUM_CHEATS - VIS), 3, thumb, 255, 120, 120, 255);
    }
    rect(16, 204, 368, 1, 255, 110, 110, 255);
    drawTextf(AL_CENTER, 200, 208, 0.4f, grey(), "Up/Down: select   A: use   B or ZL: close");
}

#endif

// Quest Board (A at the board in the Hall of Fame)
static void drawQuests(void) {
    rect(16, 14, 368, 224, 30, 22, 14, 247);
    drawTextf(AL_LEFT, 28, 18, 0.6f, gold(), "QUEST BOARD");
    int s = secsToNewDay();
    drawTextf(AL_RIGHT, 372, 20, 0.4f, grey(), "New quests in %dh %02dm", s / 3600, (s / 60) % 60);

    for (int i = 0; i < NUM_QUESTS; i++) {
        const Quest* q = &quests[i];
        float y = 44 + i * 54;
        bool sel = (i == menuSel), ready = questReady(i);
        rect(24, y - 2, 352, 50, sel ? 92 : 56, sel ? 70 : 42, sel ? 40 : 26, 255);
        rect(26, y, 4, 46, ready ? 255 : q->claimed ? 90 : 170, ready ? 200 : q->claimed ? 90 : 120, ready ? 70 : q->claimed ? 90 : 60, 255);

        char d[64];
        describeQuest(q, d, sizeof(d));
        drawTextf(AL_LEFT, 36, y, 0.5f, q->claimed ? grey() : white(), "%s", d);
        if (q->kind == Q_ORE && q->ore >= 0)
            rect(354, y + 3, 12, 12, BLOCKS[q->ore].r, BLOCKS[q->ore].g, BLOCKS[q->ore].b, 255);

        // progress bar
        float frac = q->goal > 0 ? (float)q->prog / (float)q->goal : 0;
        rect(36, y + 19, 200, 7, 24, 18, 12, 255);
        rect(36, y + 19, 200 * frac, 7, ready || q->claimed ? 120 : 90, ready || q->claimed ? 220 : 170, ready || q->claimed ? 110 : 230, 255);
        char a[24], b[24];
        fmtNum(a, sizeof(a), q->prog);
        fmtNum(b, sizeof(b), q->goal);
        drawTextf(AL_LEFT, 244, y + 15, 0.38f, grey(), "%s / %s", a, b);

        if (q->cash > 0) { fmtNum(a, sizeof(a), q->cash); drawTextf(AL_LEFT, 36, y + 30, 0.38f, green(), "Reward: $%s", a); }
        else if (q->recipe >= 0) drawTextf(AL_LEFT, 36, y + 30, 0.38f, purple(), "Reward: ingredients for a %s", RECIPES[q->recipe].name);

        if (q->claimed)   drawTextf(AL_RIGHT, 368, y + 29, 0.42f, grey(), "CLAIMED");
        else if (ready)   drawTextf(AL_RIGHT, 368, y + 29, 0.42f, gold(), "A: Claim!");
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: select   A: claim   B: close");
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
        drawTextf(AL_LEFT, x + 18, y + 11, 0.32f, green(), "worth $%s", moneyStr(worthOf(t, inventory[t])));
        row++;
    }
    if (row == 0)
        drawTextf(AL_CENTER, 200, 100, 0.5f, C2D_Color32(170, 170, 190, 255), "Your backpack is empty");
    else
        drawTextf(AL_CENTER, 200, 182, 0.45f, green(), "Total value: $%s", moneyStr(sellTotal()));
}

// ===================================================================
//  Top screen
// ===================================================================
// ---- Riverside: fishing panel, merchant menu, labels ----
static void drawFishing(void) {
    rect(64, 54, 272, 100, 10, 18, 34, 225);
    rect(64, 54, 272, 2, 90, 150, 220, 255);
    drawTextf(AL_LEFT, 74, 57, 0.5f, C2D_Color32(140, 200, 255, 255), "FISHING");
    if (fishLure > 0) drawTextf(AL_CENTER, 200, 59, 0.38f, gold(), "Golden Lure: %d", fishLure);
    drawTextf(AL_RIGHT, 326, 59, 0.38f, grey(), "Fish caught: %d", statFish);

    switch (fishState) {
    case FS_READY:
        drawTextf(AL_CENTER, 200, 80, 0.55f, white(), "A: Cast your line");
        if (wxFrames > 0)          drawTextf(AL_CENTER, 200, 100, 0.38f, gold(), "Weather fish are biting right now!");
        else if (sceneryIsNight()) drawTextf(AL_CENTER, 200, 100, 0.38f, C2D_Color32(175, 195, 255, 255), "Night fish are biting!");
        else                       drawTextf(AL_CENTER, 200, 100, 0.38f, grey(), "Fish bring up potion ingredients");
        drawTextf(AL_CENTER, 200, 114, 0.38f, grey(), "Y: Fish Log (%d/%d)", fishSpecies(), NUM_FISH);
        break;
    case FS_WAIT: {
        static const char* const dots[4] = { "", ".", "..", "..." };
        drawTextf(AL_CENTER, 200, 84, 0.55f, white(), "Waiting for a bite%s", dots[(frameCount / 20) % 4]);
        drawTextf(AL_CENTER, 200, 104, 0.38f, grey(), "Press A the moment the bobber dips");
        break;
    }
    case FS_BITE:
        drawTextf(AL_CENTER, 200, 80, 0.8f, (frameCount / 4) % 2 ? gold() : white(), "! A: HOOK IT !");
        break;
    case FS_REEL: {
        const FishInfo* f = &FISH[fishType];
        float bx = 80, bw = 240, by = 98;
        drawTextf(AL_CENTER, 200, 76, 0.42f, white(), "Hold A: green zone right.  Let go: it drifts left.");
        rect(bx - 2, by - 2, bw + 4, 18, 30, 50, 80, 255);
        rect(bx, by, bw, 14, 20, 60, 110, 255);
        float zw = f->zonePct / 100.0f;
        bool inside = fishPos >= zonePos && fishPos <= zonePos + zw;
        rect(bx + zonePos * bw, by, zw * bw, 14, inside ? 90 : 60, inside ? 230 : 170, inside ? 110 : 90, 200);
        drawFishIcon(bx + fishPos * bw - 8, by + 2, 2, f->r, f->g, f->b, fishVel < 0);
        // catch progress
        rect(bx, by + 22, bw, 6, 24, 30, 44, 255);
        rect(bx, by + 22, bw * fishProg, 6, 255, 200, 70, 255);
        drawTextf(AL_CENTER, 200, by + 32, 0.38f, grey(), "Something's on the line!");
        break;
    }
    case FS_DONE:
        if (fishType >= 0) {
            const FishInfo* f = &FISH[fishType];
            drawFishIcon(84, 82, 3, f->r, f->g, f->b, false);
            drawTextf(AL_LEFT, 116, 80, 0.44f, FISH[fishType].rare ? gold() : green(), "%s", fishMsg);
            if (fishNew) drawTextf(AL_LEFT, 116, 92, 0.38f, purple(), "New to your Fish Log!");
        } else {
            drawTextf(AL_CENTER, 200, 82, 0.44f, red(), "%s", fishMsg);
        }
        drawTextf(AL_CENTER, 200, 108, 0.38f, grey(), "A: Cast again    Y: Fish Log");
        break;
    }
    drawTextf(AL_CENTER, 200, 136, 0.38f, grey(), "B: Stop fishing");
}

static void drawFishLog(void) {
    rect(16, 14, 368, 224, 10, 22, 38, 247);
    rect(16, 14, 368, 2, 90, 150, 220, 255);
    drawTextf(AL_LEFT, 28, 18, 0.6f, C2D_Color32(140, 200, 255, 255), "FISH LOG");
    drawTextf(AL_RIGHT, 372, 20, 0.42f, fishSpecies() >= NUM_FISH ? gold() : green(), "%d/%d species   %d caught", fishSpecies(), NUM_FISH, statFish);

    for (int i = 0; i < NUM_FISH; i++) {
        const FishInfo* f = &FISH[i];
        int col = i / (NUM_FISH / 2), row = i % (NUM_FISH / 2);
        float x = 24 + col * 178, y = 40 + row * 24;
        bool sel = (i == fishLogSel), got = fishCaught[i] > 0;
        rect(x, y, 174, 22, sel ? 40 : 22, sel ? 70 : 36, sel ? 110 : 58, 255);
        if (got) drawFishIcon(x + 5, y + 6, 2, f->r, f->g, f->b, false);
        else     drawFishIcon(x + 5, y + 6, 2, 46, 58, 80, false);          // silhouette
        if (got) {
            drawTextf(AL_LEFT, x + 26, y + 3, 0.44f, f->rare ? gold() : white(), "%s", f->name);
            drawTextf(AL_RIGHT, x + 168, y + 4, 0.4f, grey(), "x%d", fishCaught[i]);
        } else {
            drawTextf(AL_LEFT, x + 26, y + 3, 0.44f, C2D_Color32(110, 120, 150, 255), "???");
        }
    }

    // details of the selected fish
    const FishInfo* f = &FISH[fishLogSel];
    static const char* const when[4] = { "Bites any time", "Only bites at night", "Only bites during a Gold Rush", "Only bites during a Meteor Shower" };
    char d[64];
    if (fishCaught[fishLogSel] <= 0) snprintf(d, sizeof(d), "Not caught yet");
    else if (f->special == FSP_RECIPES) snprintf(d, sizeof(d), "Brings up a Double + a Triple recipe");
    else if (f->special == FSP_TRIPLE)  snprintf(d, sizeof(d), "Brings up a Triple potion recipe");
    else if (f->special == FSP_CASH)    snprintf(d, sizeof(d), "Coughs up gold coins");
    else if (f->ore2 >= 0) snprintf(d, sizeof(d), "Brings up %s + %s", BLOCKS[f->ore1].name, BLOCKS[f->ore2].name);
    else snprintf(d, sizeof(d), "Brings up %s", BLOCKS[f->ore1].name);
    drawTextf(AL_LEFT, 28, 186, 0.4f, f->cond == FC_ANY ? grey() : C2D_Color32(175, 195, 255, 255), "%s%s", when[f->cond], f->rare ? " (rare)" : "");
    drawTextf(AL_RIGHT, 372, 186, 0.4f, grey(), "%s", d);

    // milestone rewards
    float x = 28;
    x += drawTextf(AL_LEFT, x, 202, 0.36f, (fishRewards & FL_LURE) ? green() : grey(), "%d: Golden Lure", FL_LURE_AT) + 12;
    x += drawTextf(AL_LEFT, x, 202, 0.36f, (fishRewards & FL_POTION) ? green() : grey(), "%d: Quintuple Money Potion", FL_POTION_AT) + 12;
    drawTextf(AL_LEFT, x, 202, 0.36f, (fishRewards & FL_ANGLER) ? gold() : grey(), "%d: Master Angler (+%d%% ore value)", NUM_FISH, ANGLER_VALUE_PCT);
    drawTextf(AL_CENTER, 200, 218, 0.38f, grey(), "D-Pad: select   B: back");
}

static void drawMerchantMenu(void) {
    rect(16, 14, 368, 224, 26, 14, 36, 247);
    rect(16, 14, 368, 2, 236, 196, 90, 255);
    drawTextf(AL_LEFT, 28, 18, 0.6f, purple(), "TRAVELING MERCHANT");
    int s = scenerySecsToSwitch();
    drawTextf(AL_RIGHT, 372, 20, 0.4f, grey(), "Leaves at sunrise: %d:%02d", s / 60, s % 60);
    drawTextf(AL_LEFT, 28, 36, 0.38f, gold(), "\"Rare brews and one-night deals, friend!\"");

    for (int i = 0; i < MERCHANT_SLOTS; i++) {
        float y = 54 + i * 38;
        bool sel = (i == menuSel), sold = (merchantBought & (1 << i)) != 0;
        rect(24, y - 2, 352, 34, sel ? 84 : 44, sel ? 52 : 30, sel ? 110 : 60, 255);
        u8 r = 236, g = 196, b = 90;
        if (deals[i].kind == DEAL_POTION) {
            int k = RECIPES[deals[i].potion].kind;
            r = k == PK_MONEY ? 255 : k == PK_FAST ? 120 : 120; g = k == PK_MONEY ? 210 : k == PK_FAST ? 230 : 255; b = k == PK_MONEY ? 60 : k == PK_FAST ? 255 : 140;
        }
        rect(30, y + 4, 8, 12, r, g, b, 255);                       // a little bottle / item swatch
        rect(32, y + 1, 4, 3, 200, 190, 170, 255);
        drawTextf(AL_LEFT, 46, y - 1, 0.48f, sold ? grey() : white(), "%s", dealName(i));
        char d[64];
        dealInfo(i, d, sizeof(d));
        drawTextf(AL_LEFT, 46, y + 14, 0.37f, sold ? grey() : purple(), "%s", d);
        if (sold) drawTextf(AL_RIGHT, 368, y + 6, 0.48f, grey(), "SOLD OUT");
        else drawTextf(AL_RIGHT, 368, y + 6, 0.48f, money >= deals[i].price ? green() : red(), "$%s", moneyStr(deals[i].price));
    }
    drawTextf(AL_CENTER, 200, 216, 0.4f, grey(), "Up/Down: select   A: buy   B: close");
}

static void drawRiversideLabels(void) {
    bool here = merchantHere();
    drawTextf(AL_LEFT, 4, 226, 0.36f, white(), "< TOWN");
    drawTextf(AL_CENTER, (DOCK_X0 + DOCK_X1) / 2, 140, 0.45f, C2D_Color32(140, 200, 255, 255), "FISHING DOCK");
    if (here) drawTextf(AL_CENTER, (MERCHANT_X0 + MERCHANT_X1) / 2 + 6, 106, 0.45f, purple(), "MERCHANT");
}

static void drawTownScene(void) {

    // Sky, sun/moon, mountains, trees and ground (changes with the day/night clock)
    scenerySetWorld(curCave);                                           // the outside matches your world
    if (townArea == 1)      drawHallBack(frameCount);
    else if (townArea == 2) drawRiversideBack(curCave, frameCount);        // river + fishing dock (right of town)
    else                    drawOutsideBack(frameCount);

    if (townArea == 1) drawHall();                                      // Hall of Fame (left of town)
    else if (townArea == 2) drawMerchantWagon(MERCHANT_X0, frameCount, merchantHere());
    else {
    drawSellerStall(SELLER_X0);
    drawShopHouse(SHOP_X0);
    drawAlchemistHut(ALCH_X0, frameCount);
    if (cavesPortalOpen()) drawCavePortal(PORTAL_X0, frameCount);          // after the first rebirth
    if (rebirthUnlocked) drawRebirthTemple(DOOR_X0, frameCount);        // once unlocked
    }

    drawPlayerSprite(playerX, 190 - jumpH, frameCount);                 // can jump with B
    if (townArea == 2 && (menu == MENU_FISH || (menu == MENU_FISHLOG && fishLogFromFishing))) {
        int rs = fishState == FS_WAIT ? 1 : fishState == FS_BITE ? 2 : fishState == FS_REEL ? 3 : 0;
        drawFishingRod(playerX, 190 - jumpH, fishBobX, rs, frameCount, (fishRewards & FL_ANGLER) != 0);
    }
    drawPetTop();
    if (townArea == 1)      drawHallFront(frameCount);
    else if (townArea == 2) drawRiversideFront(curCave, frameCount);
    else                    drawOutsideFront(frameCount);               // lamp posts, fireflies
    drawTownWeather(wxKind, frameCount, wxStrength());                  // meteor shower / gold rush

    // Building labels
    if (townArea == 1) drawHallLabels();
    else if (townArea == 2) drawRiversideLabels();
    else {
    drawTextf(AL_LEFT, 4, 226, 0.36f, white(), "< HALL OF FAME");
    if (merchantHere()) drawTextf(AL_RIGHT, 396, 226, 0.36f, purple(), "MERCHANT TONIGHT! RIVERSIDE >");
    else                drawTextf(AL_RIGHT, 396, 226, 0.36f, white(), "RIVERSIDE >");
    drawTextf(AL_CENTER, 49, 100, 0.45f, white(), "MARKETPLACE");
    drawTextf(AL_CENTER, 135, 100, 0.5f, white(), "SHOP");
    drawTextf(AL_CENTER, 221, 100, 0.5f, white(), "ALCHEMIST");
    if (cavesPortalOpen()) drawTextf(AL_CENTER, 302, 100, 0.5f, C2D_Color32(255, 130, 110, 255), "WORLDS");
    if (rebirthUnlocked) drawTextf(AL_CENTER, 370, 100, 0.45f, purple(), "REBIRTH");
    }

    // Hint under the player
    const char* hint = "D-Pad / Circle Pad: walk    B: jump";
    u32 hintCol = C2D_Color32(200, 225, 200, 255);
    if (nearSeller())      { hint = "A: Sell everything    Y: Choose what to sell"; hintCol = white(); }
    else if (nearShop())   { hint = "A: Open shop"; hintCol = white(); }
    else if (nearAlch())   { hint = "A: Alchemist"; hintCol = white(); }
    else if (nearPortal()) { hint = "X: Choose a world"; hintCol = white(); }
    else if (nearDoor())   { hint = "X: Enter the Rebirth Room"; hintCol = purple(); }
    else if (nearBoard())    { hint = "A: Read the Stats Board"; hintCol = white(); }
    else if (nearTrophies()) { hint = "A: Look at your trophies"; hintCol = gold(); }
    else if (nearQuestBoard()) { hint = anyQuestReady() ? "A: Claim your quest reward!" : "A: Read the Quest Board"; hintCol = anyQuestReady() ? gold() : white(); }
    else if (nearFishSpot()) { hint = "A: Fish    Y: Fish Log"; hintCol = C2D_Color32(140, 200, 255, 255); }
    else if (nearMerchant()) { hint = merchantHere() ? "A: See the merchant's wares" : "A traveling merchant camps here on some nights"; hintCol = merchantHere() ? purple() : grey(); }
    else if (townArea == 1)  { hint = "Walk right to go back to town"; }
    else if (townArea == 2)  { hint = "Walk left to go back to town"; }
    drawTextf(AL_CENTER, 200, 198, 0.5f, hintCol, "%s", hint);
}

// Depth view ore specks: one of the ores found on floor f
static bool depthOreColor(int f, unsigned pick, u8 rgb[3]) {
    int cand[NUM_TYPES], n = 0;
    for (int t = COAL; t < NUM_TYPES; t++) if (orePct(t, f) > 0) cand[n++] = t;
    if (n == 0) return false;
    int t = cand[pick % n];
    int r = BLOCKS[t].r, g = BLOCKS[t].g, b = BLOCKS[t].b;
    caveTint(&r, &g, &b);
    rgb[0] = (u8)r; rgb[1] = (u8)g; rgb[2] = (u8)b;
    return true;
}
static void oreRgb(int t, u8* out) {
    int r = BLOCKS[t].r, g = BLOCKS[t].g, b = BLOCKS[t].b;
    caveTint(&r, &g, &b);
    out[0] = (u8)r; out[1] = (u8)g; out[2] = (u8)b;
}

// Top screen while you mine: the world in cross-section, following you down (scenery.c)
static void drawDepth(void) {
    DepthView v;
    memset(&v, 0, sizeof(v));
    v.cave = curCave;
    v.floor = floorNum;
    v.minFloor = cave()->minFloor;
    v.maxFloor = maxFloor();
    v.scroll = depthScroll;
    v.golden = goldenFloor && !floorCleared;
    if (goldenFloor) oreRgb(goldenOre, v.goldRgb);
    v.boss = bossActive;
    if (bossActive) oreRgb(bossType, v.bossRgb);
    v.mining = comboIdle < 20 && !floorCleared;
    v.hasCart = upgradeLevel[UP_CART] > 0;
    v.cartOn = cartOn;
    v.cartTimer = cartTimer;
    v.oreColorAt = depthOreColor;
    scenerySetWorld(curCave);
    drawDepthView(&v, frameCount);

    // floor signs beside the shaft, every 5 floors above you
    for (int f = ((int)depthScroll - 14) / 5 * 5; f < floorNum - 1; f += 5) {
        if (f < 1) continue;
        float y = depthFloorScreenY(&v, f) - 13;
        if (y < 52 || y > 196) continue;                   // keep clear of the HUD
        rect(156, y, 24, 11, 70, 50, 30, 230);
        rect(156, y, 24, 1, 120, 86, 52, 255);
        drawTextf(AL_CENTER, 168, y - 1, 0.34f, isBossFloor(f) ? C2D_Color32(255, 150, 120, 255) : white(), "%d", f);
    }
    float feet = depthFloorScreenY(&v, floorNum);
    if (bossActive)
        drawTextf(AL_CENTER, 200, feet - 48, 0.48f, C2D_Color32(255, 150, 120, 255), "BOSS: Giant %s", BLOCKS[bossType].name);
    else if (goldenFloor && !floorCleared)
        drawTextf(AL_CENTER, 200, feet - 48, 0.48f, gold(), "GOLDEN FLOOR: %s", BLOCKS[goldenOre].name);

    rect(0, 204, 172, 36, 0, 0, 0, 110);
    drawTextf(AL_LEFT, 8, 205, 0.48f, white(), "%s", mineSectionName(mineSection(curCave, floorNum)));
    drawTextf(AL_LEFT, 8, 222, 0.36f, C2D_Color32(190, 190, 210, 255), "Floor %d  -  %dm underground", floorNum, floorNum * 8);
    drawTextf(AL_RIGHT, 380, 226, 0.34f, C2D_Color32(170, 170, 195, 255), "D-Pad: town    L: depth view off");
}

static void drawTownHud(void) {
    bool full = backpackCount() >= backpackCap();

    // Dark band so the HUD stays readable over a bright sky
    rect(0, 0, 400, 50, 0, 0, 0, 80);

    if (noticeTimer > 0)
        drawTextf(AL_CENTER, 200, 218, 0.42f, purple(), "Rebirthing has been unlocked! Walk to the right and press X.");

    // HUD
    drawTextf(AL_LEFT,   8,   4, 0.6f, white(), "Floor %d/%d", floorNum, maxFloor());
    drawTextf(AL_CENTER, 200, 4, 0.6f, green(), "$%s", moneyStr(money));
    drawTextf(AL_RIGHT,  392, 4, 0.6f, full ? C2D_Color32(255, 160, 60, 255) : white(), "Backpack %d/%d", backpackCount(), backpackCap());

    rect(300, 26, 92, 6, 50, 52, 76, 255);
    rect(300, 26, 92.0f * backpackCount() / backpackCap(), 6,
         full ? 255 : 120, full ? 160 : 200, full ? 60 : 255, 255);

    // Blocks left and rebirths are shown on the bottom screen, beside the mine (drawMineStats)
    drawTextf(AL_LEFT, 8, 26, 0.45f, curCave > 0 ? C2D_Color32(255, 130, 110, 255) : C2D_Color32(195, 195, 220, 255),
              "%s", cave()->name);

    if (upgradeLevel[UP_CART] > 0)
        drawTextf(AL_RIGHT, 392, 34, 0.34f, cartOn ? C2D_Color32(150, 220, 150, 255) : C2D_Color32(200, 150, 150, 255),
                  cartOn ? "Mine cart ON (Select)" : "Mine cart OFF (Select)");
    if (full)
        drawTextf(AL_CENTER, 200, 56, 0.5f, C2D_Color32(255, 160, 60, 255), "Backpack full! Visit the Marketplace.");

    // Active potions
    int line = 0;
    for (int k = 0; k < NUM_PKINDS; k++) {
        if (potFrames[k] <= 0) continue;
        int secs = potFrames[k] / 60;
        drawTextf(AL_LEFT, 8, 58 + line * 12, 0.38f, gold(), "%s x%d  %d:%02d", KIND_NAMES[k], potMult[k], secs / 60, secs % 60);
        line++;
    }
    if (wxFrames > 0) {
        int secs = wxFrames / 60;
        if (wxKind == TOWNWX_GOLDRUSH) drawTextf(AL_LEFT, 8, 58 + line * 12, 0.38f, C2D_Color32(255, 220, 90, 255), "GOLD RUSH: ore +50%%  %d:%02d", secs / 60, secs % 60);
        else                           drawTextf(AL_LEFT, 8, 58 + line * 12, 0.38f, C2D_Color32(255, 170, 120, 255), "METEOR SHOWER: ore x2  %d:%02d", secs / 60, secs % 60);
        line++;
    }

    if (menu == MENU_NONE) {
        if (invOpen) drawInventoryPopup();
        else drawTextf(AL_RIGHT, 392, 56, 0.36f, C2D_Color32(180, 180, 205, 255), "R: backpack");
    }

    if (menu == MENU_SHOP)   drawShop();
    if (menu == MENU_ALCH)   drawAlchemy();
    if (menu == MENU_SELL)   drawSellMenu();
    if (menu == MENU_CAVES)  drawCaves();
    if (menu == MENU_STATS)  drawStats();
    if (menu == MENU_STATS && resetConfirm) drawResetConfirm();
    if (menu == MENU_QUEST)  drawQuests();
    if (menu == MENU_FISH)   drawFishing();
    if (menu == MENU_FISHLOG) drawFishLog();
    if (menu == MENU_MERCHANT) drawMerchantMenu();

    if (toastTimer > 0)
        drawTextf(AL_CENTER, 200, (menu != MENU_NONE && menu != MENU_CAVES) ? 2 : 76, 0.55f, gold(), "%s", toastText);
}

static void drawRoomTop(void) {
    drawRebirthRoomTop(frameCount);         // wall, floor, pillars, star braziers, torches, rune circle (scenery.c)

    // info
    drawTextf(AL_CENTER, 200, 4, 0.65f, purple(), "REBIRTH ROOM");
    int next = moneyPct() * REBIRTH_MONEY_PCT / 100;
    rect(110, 26, 180, 52, 8, 4, 16, 200);
    drawTextf(AL_CENTER, 200, 28, 0.42f, gold(), "Cost: $%s", moneyStr(rebirthCost()));
    drawTextf(AL_CENTER, 200, 42, 0.38f, money >= rebirthCost() ? green() : red(), "You have: $%s", moneyStr(money));
    drawTextf(AL_CENTER, 200, 55, 0.36f, grey(), "Next: Click damage x%d,  Ore value x%d.%02d", damageMult() * REBIRTH_DMG_MULT, next / 100, next % 100);
    drawTextf(AL_LEFT, 8, 226, 0.4f, grey(), "B: leave");
}

static void drawTop(C3D_RenderTarget* top) {
    C2D_TargetClear(top, C2D_Color32(24, 26, 44, 255));
    C2D_SceneBegin(top);
    if (scene == SCENE_ROOM) drawRoomTop();
    else {
        // The town slides up and the depth view comes up from below
        float k = topCam * topCam * (3.0f - 2.0f * topCam);
        float off = k * 240.0f;
        if (off < 239.5f) { C2D_ViewTranslate(0, -off); drawTownScene(); C2D_ViewReset(); }
        if (off > 0.5f)   { C2D_ViewTranslate(0, 240.0f - off); drawDepth(); C2D_ViewReset(); }
        drawTownHud();
    }
#if DEBUG_CHEATS
    if (menu == MENU_CHEAT) {
        drawCheatMenu();
        if (toastTimer > 0 && scene == SCENE_ROOM)   // the town already draws toasts
            drawTextf(AL_CENTER, 200, 2, 0.55f, C2D_Color32(255, 225, 110, 255), "%s", toastText);
    }
#endif
}

// ===================================================================
//  Bottom screen
// ===================================================================
static void drawRoomBottom(void) {
    drawRebirthRoomBottom(frameCount);      // floor, walls, torches, dais, carpet, the guide (scenery.c)
    drawRoomPlayer(roomX, roomY, frameCount);

    if (roomPrompt == PROMPT_NONE)
        drawTextf(AL_CENTER, 160, 222, 0.42f, grey(), "Walk up to the guide     B: leave");
}

static void drawRoomPrompt(void) {
    rect(20, 92, 280, 136, 8, 4, 16, 240);
    if (roomPrompt == PROMPT_ASK) {
        drawTextf(AL_CENTER, 160, 98, 0.6f, purple(), "Ready to be reborn?");
        drawTextf(AL_CENTER, 160, 124, 0.45f, gold(), "Cost: $%s", moneyStr(rebirthCost()));
        drawTextf(AL_CENTER, 160, 142, 0.38f, grey(), "Everything resets, but you keep your rebirth bonuses.");
        rect(YES_X, PBTN_Y, PBTN_W, PBTN_H, 40, 140, 70, 255);
        drawTextf(AL_CENTER, YES_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "Yes (A)");
        rect(NO_X, PBTN_Y, PBTN_W, PBTN_H, 150, 50, 50, 255);
        drawTextf(AL_CENTER, NO_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "No (B)");
    } else {
        drawTextf(AL_CENTER, 160, 104, 0.55f, purple(), "Not yet...");
        drawTextf(AL_CENTER, 160, 132, 0.45f, gold(), "Come back with $%s", moneyStr(rebirthCost()));
        rect(OK_X, PBTN_Y, PBTN_W, PBTN_H, 70, 80, 130, 255);
        drawTextf(AL_CENTER, OK_X + PBTN_W / 2, PBTN_Y + 10, 0.6f, white(), "OK");
    }
}

// Treasure chest block: wooden box with gold bands and a lock, and a twinkle.
// f = damage shading in % (100 = untouched, 45 = almost broken)
static void drawChest(float x, float y, int f, int rarity) {
    const ChestRarity* cr = &CHEST_RARITY[rarity];
#define CH_SH(c) (u8)((c) * f / 100)
    const u8 *w = cr->wood, *t = cr->trim;
    if (rarity >= CR_ELITE) {                                                     // glow behind rare chests
        int a = 70 + (int)(50 * sinf(frameCount * 0.08f));
        rect(x - 1, y - 1, BLOCK + 1, BLOCK + 1, t[0], t[1], t[2], (u8)a);
    }
    rect(x, y, BLOCK - 1, BLOCK - 1, CH_SH(w[0] / 3), CH_SH(w[1] / 3), CH_SH(w[2] / 3), 255);   // dark backing
    rect(x + 1, y + 6, 13, 8, CH_SH(w[0]), CH_SH(w[1]), CH_SH(w[2]), 255);                     // box
    rect(x + 1, y + 2, 13, 4, CH_SH(w[0] * 4 / 5), CH_SH(w[1] * 4 / 5), CH_SH(w[2] * 4 / 5), 255);   // lid
    rect(x + 2, y + 1, 11, 1, CH_SH(w[0] * 4 / 5), CH_SH(w[1] * 4 / 5), CH_SH(w[2] * 4 / 5), 255);
    rect(x + 1, y + 6, 13, 1, CH_SH(t[0]), CH_SH(t[1]), CH_SH(t[2]), 255);        // band
    rect(x + 1, y + 2, 1, 12, CH_SH(t[0]), CH_SH(t[1]), CH_SH(t[2]), 255);        // corners
    rect(x + 13, y + 2, 1, 12, CH_SH(t[0]), CH_SH(t[1]), CH_SH(t[2]), 255);
    rect(x + 6, y + 5, 3, 4, CH_SH(255), CH_SH(225), CH_SH(110), 255);            // lock
    rect(x + 7, y + 7, 1, 1, CH_SH(50), CH_SH(30), CH_SH(15), 255);
#undef CH_SH
    int every = rarity >= CR_GOLD ? 4 : 10;                                       // rarer chests twinkle more
    if ((frameCount / 8) % every == 0) {
        rect(x + 10, y + 3, 3, 1, 255, 255, 230, 230);
        rect(x + 11, y + 2, 1, 3, 255, 255, 230, 230);
    }
    if (rarity == CR_GODLY && (frameCount / 8) % 4 == 2) {
        rect(x + 2, y + 10, 3, 1, 255, 140, 255, 230);
        rect(x + 3, y + 9, 1, 3, 255, 140, 255, 230);
    }
}

// Small stat plates on the cave walls left and right of the mine (bottom screen)
// Combo meter on the left wall of the mine
static void drawCombo(void) {
    int tier = comboTier();
    rect(4, 44, FIELD_X - 8, 186, 0, 0, 0, 140);
    drawTextf(AL_CENTER, FIELD_X / 2, 46, 0.32f, C2D_Color32(200, 200, 220, 255), "COMBO");
    float bx = 17, by = 62, bw = 14, bh = 140;
    rect(bx - 1, by - 1, bw + 2, bh + 2, 70, 70, 90, 255);
    rect(bx, by, bw, bh, 18, 18, 28, 255);
    static const u8 col[NUM_COMBO_TIERS][3] = { { 150, 150, 170 }, { 110, 220, 120 }, { 255, 215, 80 }, { 255, 120, 60 } };
    float fill = bh * comboMeter / COMBO_MAX;
    bool flash = tier == NUM_COMBO_TIERS - 1 && (frameCount / 5) % 2;
    rect(bx, by + bh - fill, bw, fill, flash ? 255 : col[tier][0], flash ? 200 : col[tier][1], flash ? 120 : col[tier][2], 255);
    for (int i = 1; i < NUM_COMBO_TIERS; i++) {             // tier marks
        float ty = by + bh - bh * COMBO_NEED[i] / COMBO_MAX;
        rect(bx - 3, ty, bw + 6, 1, col[i][0], col[i][1], col[i][2], 255);
    }
    drawTextf(AL_CENTER, FIELD_X / 2, 206, 0.5f, tier ? C2D_Color32(col[tier][0], col[tier][1], col[tier][2], 255) : grey(),
              "x%d.%d", COMBO_PCT[tier] / 100, COMBO_PCT[tier] % 100 / 10);
}

static void drawMineStats(void) {
    drawCombo();
    rect(2, 3, FIELD_X - 4, 34, 0, 0, 0, 150);
    if (bossActive) {
        drawTextf(AL_CENTER, FIELD_X / 2, 5, 0.36f, C2D_Color32(255, 150, 120, 255), "BOSS");
        drawTextf(AL_CENTER, FIELD_X / 2, 17, 0.5f, white(), "%d%%",
                  (int)((bossHp * 100 + bossMaxHp - 1) / (bossMaxHp > 0 ? bossMaxHp : 1)));
    } else {
        drawTextf(AL_CENTER, FIELD_X / 2, 5, 0.34f, goldenFloor ? gold() : grey(), goldenFloor ? "GOLDEN" : "BLOCKS");
        drawTextf(AL_CENTER, FIELD_X / 2, 17, 0.5f, white(), "%d", targetsLeft);
    }
    if (rebirths > 0) {
        float x0 = FIELD_X + COLS * BLOCK;
        float w = 320 - x0;
        rect(x0 + 2, 3, w - 4, 34, 0, 0, 0, 150);
        drawTextf(AL_CENTER, x0 + w / 2, 5, 0.34f, purple(), "REBIRTH");
        drawTextf(AL_CENTER, x0 + w / 2, 17, 0.5f, white(), "%d", rebirths);
    }
    if (wxFrames > 0) {                    // town weather event: sell while it lasts
        int secs = wxFrames / 60;
        bool gold = wxKind == TOWNWX_GOLDRUSH;
        rect(2, 40, FIELD_X - 4, 34, gold ? 60 : 50, gold ? 44 : 20, gold ? 0 : 60, 190);
        drawTextf(AL_CENTER, FIELD_X / 2, 42, 0.32f, gold ? C2D_Color32(255, 220, 90, 255) : C2D_Color32(255, 170, 120, 255), gold ? "ORE +50%%" : "ORE x2");
        drawTextf(AL_CENTER, FIELD_X / 2, 55, 0.42f, white(), "%d:%02d", secs / 60, secs % 60);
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
    int section = mineSection(curCave, floorNum);          // back wall behind dug-out blocks
    static int bakedCave = -1;                             // ore textures carry the world's tint
    if (bakedCave != curCave) {
        static unsigned char rgb[NUM_TYPES][3];
        for (int i = 0; i < NUM_TYPES; i++) { rgb[i][0] = BLOCKS[i].r; rgb[i][1] = BLOCKS[i].g; rgb[i][2] = BLOCKS[i].b; }
        blockArtBake(rgb, cave()->tintPct, cave()->tr, cave()->tg, cave()->tb);
        bakedCave = curCave;
    }
    drawMineSides(theme, FIELD_X, COLS * BLOCK, frameCount);
    drawMineFrame(theme, FIELD_X, COLS * BLOCK);
    if (goldenFloor && !floorCleared) {                    // golden floor: a shimmering gold frame
        int p = 170 + (int)(60 * sinf(frameCount * 0.08f));
        rect(FIELD_X - 3, 0, COLS * BLOCK + 6, 240, 255, 200, 60, 255);
        rect(FIELD_X - 2, 0, COLS * BLOCK + 4, 240, p, p * 4 / 5, 40, 255);
    }

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int t = grid[y][x];
            if (t == EMPTY || inBoss(x, y)) {                // dug out (or under the boss): the section's back wall
                drawBackWall(section, FIELD_X + x * BLOCK, y * BLOCK, x, y, (unsigned)(curCave * 1000 + floorNum));
                continue;
            }
            if (x == chestX && y == chestY) {                // treasure chest
                drawChest(FIELD_X + x * BLOCK, y * BLOCK,
                          maxHp[y][x] > 0 ? (int)(45 + 55LL * hp[y][x] / maxHp[y][x]) : 100, chestRarity);
                continue;
            }
            int f = 100, crack = 0;                          // damaged blocks get darker and crack
            if (maxHp[y][x] > 0 && hp[y][x] < maxHp[y][x]) {
                int left = (int)(100LL * hp[y][x] / maxHp[y][x]);
                f = 55 + 45 * left / 100;
                crack = left > 75 ? 1 : left > 40 ? 2 : 3;
            }
            drawOreBlock(t, FIELD_X + x * BLOCK, y * BLOCK, f, crack);   // pixel-art texture (blockart.c)
        }

    // Golden floor sparkles
    if (goldenFloor && !floorCleared)
        for (int i = 0; i < 10; i++) {
            u32 h = (u32)(i * 2654435761u) ^ (u32)(frameCount / 10) * 40503u;
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            int x = h % COLS, y = (h >> 8) % ROWS;
            if (grid[y][x] == EMPTY) continue;
            float sx = FIELD_X + x * BLOCK + (h >> 16) % 12 + 2, sy = y * BLOCK + (h >> 20) % 12 + 2;
            rect(sx - 1, sy, 3, 1, 255, 250, 210, 230);
            rect(sx, sy - 1, 1, 3, 255, 250, 210, 230);
        }

    // Gas pockets, lava and cave-ins on deep floors (just for looks)
    int hz = hazardMask();
    if (hz) {
        static unsigned char emptyCells[ROWS * COLS];
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++) emptyCells[y * COLS + x] = grid[y][x] == EMPTY;
        drawCaveHazards(hz, emptyCells, COLS, ROWS, FIELD_X, BLOCK, (unsigned)(curCave * 1000 + floorNum), frameCount);
    }

    // Boss: one giant ore with a health bar
    if (bossActive) {
        int r = BLOCKS[bossType].r, g = BLOCKS[bossType].g, b = BLOCKS[bossType].b;
        caveTint(&r, &g, &b);
        float frac = bossMaxHp > 0 ? (float)bossHp / (float)bossMaxHp : 0;
        drawBossOre(FIELD_X + (BOSS_X0 + BOSS_CELLS / 2.0f) * BLOCK, (BOSS_Y0 + BOSS_CELLS / 2.0f) * BLOCK,
                    BOSS_CELLS * BLOCK, r, g, b, frac, frameCount, bossFlash);
        drawTextf(AL_CENTER, 160, 8, 0.5f, C2D_Color32(255, 150, 120, 255), "BOSS: Giant %s", BLOCKS[bossType].name);
        rect(FIELD_X + 16, 30, COLS * BLOCK - 32, 12, 10, 6, 8, 255);
        rect(FIELD_X + 18, 32, (COLS * BLOCK - 36) * frac, 8, 220, 50, 40, 255);
        rect(FIELD_X + 18, 32, (COLS * BLOCK - 36) * frac, 2, 255, 120, 100, 255);
        drawTextf(AL_CENTER, 160, 44, 0.38f, white(), "%d%%", (int)(frac * 100 + 0.99f));
    }

    drawPetBottom();
    drawMineStats();

    if (floorCleared) {
        rect(0, 0, 320, 240, 0, 0, 0, 170);
        bool last = floorNum >= maxFloor();
        if (isBossFloor(floorNum) && bossPayout > 0) {
            drawTextf(AL_CENTER, 160, 30, 0.8f, gold(), "BOSS DEFEATED!");
            char pay[24];
            fmtNum(pay, sizeof(pay), bossPayout);
            drawTextf(AL_CENTER, 160, 60, 0.55f, green(), "+$%s", pay);
        } else
        drawTextf(AL_CENTER, 160, 40, 0.8f, white(), "FLOOR %d CLEARED!", floorNum);
        if (last)
            drawTextf(AL_CENTER, 160, 80, 0.45f, grey(), "Last floor of this world. Dig again to farm.");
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
    osSetSpeedupEnable(true);           // New 3DS: 804 MHz + extra cache (does nothing on old models)
    cfguInit();                         // needed by citro2d's system font
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 8);  // 2 MB GPU command list: outlined text in busy menus (Pickaxes tab) switches font sheets thousands of times a frame and overflowed the 256 KB default
    C2D_Init(16384);                    // pixel-art scenery is many small rects, and outlined text draws each glyph 5x
    C2D_Prepare();
    fontInit();                         // smooth game font (font.c)
    blockArtInit();                     // ore textures + mine back walls (blockart.c)

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    textBuf = C2D_TextBufNew(4096);

    srand(time(NULL));
    audioInit();
    bool hadSave = loadGame();
    if (!hadSave) generateFloor();
    {   // title screen + intro (title.c): shows your world's sky and your miner's look
        TitleInfo ti;
        memset(&ti, 0, sizeof ti);
        ti.world = curCave;
        for (int s = 0; s < 4 && s < NUM_LOOK_SLOTS; s++) ti.look[s] = lookSel[s];
        if (hadSave) snprintf(ti.line, sizeof ti.line, "Continue - %s - Floor %d", CAVES[curCave].name, floorNum);
        else         snprintf(ti.line, sizeof ti.line, "New Game");
        ti.version = "v1.0.2";
        titleStart(&ti);
    }
    saveWorkerStart();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        touchPosition touch = {0};
        circlePosition cp;
        if (kHeld & KEY_TOUCH) hidTouchRead(&touch);
        hidCircleRead(&cp);

        if (titleActive()) {            // title screen: START starts the game here instead of quitting
            sceneryUpdate();
            scenerySetLook(lookSel[LOOK_CHAR], lookSel[LOOK_HAT], lookSel[LOOK_OUTFIT], lookSel[LOOK_PICK]);
            titleUpdate(kDown & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_TOUCH),
                        kDown & (KEY_A | KEY_START | KEY_TOUCH), playSfx);
            audioUpdate(titleMusic());
            C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            C2D_TextBufClear(textBuf);
            C2D_TargetClear(top, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(top);
            titleDrawTop();
            C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(bot);
            titleDrawBottom();
            C3D_FrameEnd(0);
            continue;
        }

        if (kDown & KEY_START) break;

        sceneryUpdate();
        update(kDown, kHeld, touch, cp);

        // Music: silent during the rebirth explosion, then by location
        int track = MUS_HAVEN;
        if (fxTimer > 0)               track = MUS_NONE;
        else if (scene == SCENE_ROOM)  track = MUS_ROOM;
        else if (curCave >= 1)         track = MUS_CAVE1 + (curCave - 1);   // each rebirth cave has its own 6-song rotation
        audioUpdate(track);

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        C2D_TextBufClear(textBuf);
        drawTop(top);
        C2D_SceneBegin(top);
        drawFx(200, 120);
        titleDrawFadeIn(400);           // the game fades in after the title
        drawBottom(bot);
        C2D_SceneBegin(bot);
        drawFx(160, 120);
        titleDrawFadeIn(320);
        C3D_FrameEnd(0);
    }

    saveGame();                          // resume exactly where you left off
    saveWorkerStop();
    audioExit();
    C2D_TextBufDelete(textBuf);
    blockArtExit();
    fontExit();
    C2D_Fini();
    C3D_Fini();
    cfguExit();
    gfxExit();
    return 0;
}