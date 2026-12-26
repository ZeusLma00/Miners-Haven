// Miner's Haven - 3DS homebrew
// Top screen: town (Marketplace, Shop, Alchemist, caves, Rebirth Room) and HUD.
// Bottom screen: the cave you mine with the stylus (or the Rebirth Room).

#ifndef APP_VERSION_STR
#define APP_VERSION_STR "V1.6.0"   // fallback; the Makefile passes the real one
#endif
#include <3ds.h>
#include <citro2d.h>
#include <ctype.h>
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
#include "blockart.h"
#include "riverside.h"
#include "title.h"
#include "ui.h"
#include "hud.h"            // the top screen: money, Bag meter, notifications, ore pickups
#include "townart.h"         // the town menus' scenes and portraits
#include "update.h"
#include "saveslots.h"
#include "coop.h"
#include "coopsave.h"
#if defined(__has_include)
#if __has_include("settings.h")
#include "settings.h"
#include "controls.h"
#include "battery.h"
#define HAVE_SETTINGS 1
#endif
#endif
#include "fish3d.h"
#include "itemart.h"
#include "keyart.h"
#include "trophy3d.h"        // the Trophy Walk's pedestals
#include "cave3d.h"
#include "actors3d.h"       // 3D miner, partner and pets (voxel models)
#include "pets3d.h"         // ACC_* outfits, TRICK_* tricks
#include "cart3d.h"         // the Mine Cart as one 3D cart on rails (shared in co-op)
#include "boss3d.h"         // boss floors in 3D: the giant boss ore + the Boss Gong
#include "bossmech.h"       // each world's boss fights its own way (chase #49)
#include "rebmods.h"        // Rebirth Room modifiers + the Star Altar (chase #50)
#include "gfx3d.h"
#include "mesh3d.h"         // meshSetOriginZ
#include "amb3d.h"          // amb3dKeep
#include "intro3d.h"        // the opening intro
#include "room3d.h"         // the 3D Rebirth Room (room3d.c) and its GPU side
#include "room3d_gpu.h"
#include "wx3d.h"            // weather event props + the color they cast
#include "places3d.h"       // Shop room + Barnaby, Wardrobe, Pet Corner, board writing
#include "bigjob3d.h"       // the Big Job post next to the Quest Board
#include "boards3d.h"
#include "shops3d.h"        // every world's own Shop: name, room, keeper (shopkeep3d.c)
#include "wardrobe3d.h"      // tool models -> Shop icons
#include "npcui.h"         // NPC dialogue box
#include "laglog.h"         // the lag log (debug builds)

// Debug cheats: ZL = open/close the cheat menu (New 3DS only). Pick a cheat
// with Up/Down and press A; B or ZL closes it.
// The Makefile sets this: plain "make" (the debug .3dsx) passes 1, and
// "make cia" always builds the release with 0, so a .cia can't ship cheats.
#ifndef DEBUG_CHEATS
#define DEBUG_CHEATS 0
#endif

#ifndef SAVE_PATH
#define SAVE_PATH "sdmc:/3ds/MinersHaven.sav"
#endif
#define SAVE_TMP_SUFFIX ".tmp"

// ===================================================================
//  TUNING - change these numbers to rebalance the game
// ===================================================================
#define START_BACKPACK        40      // ore slots at the start
#define DMG_SCALE             20     // damage/health are stored x10 so hold taps can do 0.5
#define PLAYER_DMG_PCT        90     // all tap/hold damage (and pets, Shockwave, which use it) x0.90; 100 = old damage
#define CRIT_MULT             20     // critical click = this many times damage (+2 per Crit Power level)
#define CRIT_SPLASH           7      // extra neighboring blocks a crit breaks
#define OPEN_CELLS            8      // empty "cave pockets" per floor (0 = completely full floors)
#define PLAYER_SPEED          3.0f   // Walk Speed stat at Lv 0 (Shop shows 3.0 -> 8.0). In 3D, 3.0 = the old walk of 0.078 blocks/frame
#define WALK_SPEED_MAX        8.0f   // Walk Speed upgrade: +0.1 per level up to this (Lv 50 = 2.67x walk and sprint)

#define HP_PER_FLOOR_PCT      2      // block health grows this many % per floor
#define FADE_IN_MIN_PCT       8      // a new ore starts at this % of its normal frequency...
#define FADE_OUT_FLOORS       6      // ...and an ore thins out over its last few floors

// V1.3.0 balance rework (Dec 11 2026). BACKUP: set this to 1 to get the V1.2.0 economy back
// exactly (rebirth costs, boss health, Crimson health, pickaxe reset, Celestial key, co-op Team Share).
#define BALANCE_V120          0
#if BALANCE_V120
#define REBIRTH_BASE_COST     100000
#define REBIRTH_COST_GROWTH   1.65
#define CRIMSON_HP_PCT        225
#define FROST_HP_PCT          350
#define FUNGAL_HP_PCT         550
#define CELESTIAL_HP_PCT      800
#else
#define REBIRTH_BASE_COST     1500000  // about what you have when Haven's final boss drops its key (was $100k: 8-14x too little)
#define REBIRTH_COST_GROWTH   1.35   // past the REBIRTH_COSTS table, each rebirth costs this many times the last (no cap).
                                     // Slower than income grows, so late runs get a little shorter (Dec 11 sim: 1.4 h -> 1.0 h relaxed)
#define CRIMSON_HP_PCT        450    // was 225: under 1 tap per block, by far the easiest world
// V1.4.0 per-world tools + pets: each world's own tool set and pets hit much harder than the old
// 7 pickaxes / 5 pets, so the later worlds' blocks are tougher to keep the 12 h / 20 h pacing
#ifndef FROST_HP_PCT
#define FROST_HP_PCT          500    // was 350
#endif
#ifndef FUNGAL_HP_PCT
#define FUNGAL_HP_PCT         880    // was 550
#endif
#ifndef CELESTIAL_HP_PCT
#define CELESTIAL_HP_PCT      1600   // was 800
#endif
#endif
#define REBIRTH_DMG_MULT      2      // permanent damage multiplier per rebirth
#define UPGRADE_REBIRTH_PCT   175    // upgrade prices x(this %) per rebirth, compounding, so the Shop stays meaningful
#define IDLE_PCT_PER_HOUR     2      // away from the game: +2% of your money per hour (on load)...
#define IDLE_MAX_HOURS        24     // ...counting at most this many hours (max +48%)
#define REBIRTH_HP_PCT        160    // block health grows this % per rebirth, compounding (Click Damage doubles, so each rebirth nets ~1.25x)
#define REBIRTH_MONEY_PCT     150    // permanent sell value multiplier per rebirth (150 = 1.5x)
#define REBIRTH_UNLOCK_FLOOR  100    // clearing this floor unlocks rebirthing
#define REBIRTH_KEEPS_POTIONS 1      // 1 = potions survive a rebirth, 0 = they reset too

#define UPGRADE_SOFT_LEVEL      15   // past this level, upgrade prices grow slower...
#define UPGRADE_LATE_GROWTH_PCT 60   // ...using only this % of the normal growth (1.33 -> 1.20)
#define UPGRADE_COST_PCT        400  // every upgrade price x4.00 (100 = table prices)

#define POTION_FRAMES         (60 * 60 * 15)   // potion lasts 15 minutes
#define POTION_STACK          4                // drinking the same potion again adds 15 min, up to 4x (chase #60)
#define POTION_MAX_FRAMES     (POTION_FRAMES * POTION_STACK)
#define ORE_VALUE_PCT         85     // every ore except Stone sells for this % of its table price (100 = full price); Stone stays $1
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
#define ROWS    32                                      // = C3_ROWS: 4 tall x up to 8 long in 3D (cave3d.h)
static int floorRows(void);                             // rows this floor uses: 4 x its length (6-8, chase #63); the rest is rock
#define STD_ROWS 16                                     // a 4-long floor: the yardstick for prices, quest goals and rewards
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
    { "Crimson World",     1, 150,    0, CRIMSON_HP_PCT, 175, 45, 150,   8,   8, 150 },   // dark red
    { "Frost World",       1, 200,  100, FROST_HP_PCT, 225, 30, 120, 200, 255, 100 },   // icy blue  (depth 101-200)
    { "Fungal World",      1, 250,  150, FUNGAL_HP_PCT, 300, 30, 110, 230,  60, 100 },   // toxic green (depth 151-250)
    { "Celestial World",   1, 300,  200, CELESTIAL_HP_PCT, 400, 25, 235, 200, 255, 100 },   // starlight (depth 201-300)
};
// Names the caves had in older saves (before they were called worlds), so those saves still load
static const char* const CAVE_OLD_NAMES[NUM_CAVES] = {
    "Normal Cave", "Rebirth Cave 1", "Rebirth Cave 2", "Rebirth Cave 3", "Rebirth Cave 4",
};

// ===================================================================
//  Upgrades
// ===================================================================
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_HOLDDMG, UP_CRIT, UP_VALUE, UP_CART,
       UP_LUCK, UP_CRITPOW, UP_PETDMG, UP_CHEST, UP_WALK,
       // world-only upgrades (V1.4.3): sold only in that world's Shop, and they only work there
       UP_RHYTHM, UP_POLISH,          // Haven: The Shop (Barnaby)
       UP_TEMPER, UP_MOLTEN,          // Crimson: The Ember Forge (Cinda)
       UP_FURPACK, UP_WARMERS,        // Frost: Frostbite Outfitters (Sigrid)
       UP_SPOREFEED, UP_TRUFFLE,      // Fungal: Spore & Sprout (Granny Morel)
       UP_STARCHART, UP_METEOR,       // Celestial: Starfall Emporium (Astra)
       // to-do 57 (chase, Dec 17): new upgrades for the tabbed Shop
       UP_STEADY, UP_SLAYER, UP_HAGGLE, UP_BOUNTY, UP_BREW, UP_TACKLE,   // every Shop
       UP_TREASMAP, UP_BELLOWS, UP_SKATES, UP_STEW, UP_NEBULA,            // one per world (Haven .. Celestial)
       NUM_UPGRADES };

typedef struct {
    const char* name;
    int baseCost;
    double growth;   // cost is multiplied by this for each level bought
    int maxLevel;      // max level before any rebirth
    int capPerRebirth; // ...plus this many levels per rebirth
    int hardCap;       // ...but never above this
    int onlyIn;        // 0: every Shop; w + 1: only world w's Shop sells it, and it only works in world w
} UpgradeInfo;
#define WORLD_ONLY(w) ((w) + 1)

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
    { "Walk Speed",      500, 1.80, 15, 3, 50 },   // same price curve and caps as Ore Value: +0.1 speed per level, 3.0 -> 8.0
    // world-only (player-local effects only, so co-op floors stay in sync); listed first in their Shop
    { "Rhythm Gloves",     60, 1.45, 10, 0, 10, WORLD_ONLY(0) },   // combo meter fills +8% faster per level
    { "Polishing Kit",    300, 1.60, 15, 0, 15, WORLD_ONLY(0) },   // ore sells for +3% per level
    { "Tempered Edge",    400, 1.45, 15, 0, 15, WORLD_ONLY(1) },   // +5% tap damage per level
    { "Molten Crits",     600, 1.50, 10, 0, 10, WORLD_ONLY(1) },   // crits hit +x2 harder per level
    { "Fur-Lined Pack",   300, 1.45, 10, 0, 10, WORLD_ONLY(2) },   // +10 backpack space per level
    { "Hand Warmers",     800, 1.50, 10, 0, 10, WORLD_ONLY(2) },   // held taps come 5% faster per level
    { "Spore Feed",      1500, 1.50, 15, 0, 15, WORLD_ONLY(3) },   // pets hit +6% harder per level
    { "Truffle Nose",     900, 1.50, 10, 0, 10, WORLD_ONLY(3) },   // +1% lucky drop chance per level
    { "Star Chart",      1200, 1.50, 15, 0, 15, WORLD_ONLY(4) },   // +0.4% crit chance per level
    { "Meteor Hammer",   2500, 1.55, 10, 0, 10, WORLD_ONLY(4) },   // +8% damage to bosses per level
    // to-do 57: every Shop (player-local effects only, so co-op stays in sync)
    { "Steady Hands",     250, 1.50, 10, 0, 10 },   // combo meter drains 8% slower per level, and waits longer before it drops
    { "Giant Slayer",    1200, 1.50, 15, 0, 15 },   // +5% damage to bosses per level
    { "Haggler",          800, 1.55, 10, 0, 10 },   // traveling merchant prices -3% per level
    { "Bounty Hunter",    600, 1.50, 10, 0, 10 },   // quest cash rewards +10% per level
    { "Long Brew",        400, 1.50, 10, 0, 10 },   // each potion you drink lasts +10% per level
    { "Bait & Tackle",    300, 1.45, 10, 0, 10 },   // fish bite 5% sooner per level
    // to-do 57: one more world-only upgrade per Shop
    { "Treasure Map",     500, 1.50, 10, 0, 10, WORLD_ONLY(0) },   // chest cash +15% per level
    { "Forge Bellows",    700, 1.50, 10, 0, 10, WORLD_ONLY(1) },   // held taps hit +6% harder per level
    { "Ice Skates",       400, 1.50, 10, 0, 10, WORLD_ONLY(2) },   // walk +0.2 per level
    { "Mushroom Stew",    600, 1.50, 10, 0, 10, WORLD_ONLY(3) },   // potion timers run 5% slower per level
    { "Nebula Pouch",    1500, 1.50, 10, 0, 10, WORLD_ONLY(4) },   // +12 backpack space per level
};
#define RHYTHM_PCT      8      // Rhythm Gloves: combo fills +8% faster per level
#define POLISH_PCT      3      // Polishing Kit: ore sells +3% per level
#define TEMPER_PCT      5      // Tempered Edge: +5% tap damage per level
#define MOLTEN_PER      2      // Molten Crits: crit multiplier +2 per level
#define FURPACK_PER     10     // Fur-Lined Pack: +10 backpack per level
#define WARMERS_PCT     5      // Hand Warmers: held taps 5% faster per level
#define SPOREFEED_PCT   6      // Spore Feed: pets +6% per level
#define TRUFFLE_PERMILLE 10    // Truffle Nose: +1% lucky drops per level
#define STARCHART_PERMILLE 4   // Star Chart: +0.4% crit chance per level
#define METEOR_PCT      8      // Meteor Hammer: +8% boss damage per level
#define STEADY_PCT      8      // Steady Hands: combo drains 8% slower per level...
#define STEADY_WAIT     4      // ...and waits 4 more frames per level before it drops to zero
#define SLAYER_PCT      5      // Giant Slayer: +5% boss damage per level
#define HAGGLE_PCT      3      // Haggler: merchant prices -3% per level
#define BOUNTY_PCT      10     // Bounty Hunter: quest cash +10% per level
#define BREW_PCT        10     // Long Brew: each potion lasts +10% per level
#define TACKLE_PCT      5      // Bait & Tackle: fish bite 5% sooner per level
#define TREASMAP_PCT    15     // Treasure Map: chest cash +15% per level (Haven)
#define BELLOWS_PCT     6      // Forge Bellows: held taps +6% per level (Crimson)
#define SKATES_TENTHS   2      // Ice Skates: walk +0.2 per level (Frost)
#define STEW_PCT        5      // Mushroom Stew: potion timers 5% slower per level (Fungal)
#define NEBULA_PER      12     // Nebula Pouch: +12 backpack per level (Celestial)
#define CRIT_POWER_PER  2     // Crit Power: crit multiplier added per level
#define LUCK_UP_PERMILLE 5     // Lucky Find: +0.5% lucky drops per level
#define PET_TRAIN_PCT    5     // Pet Training: +5% pet damage per level
#define CHEST_UP_PCT     2     // Treasure Hunter: +2% chest chance per level

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 8 * lv; }
static int tapDmgAt(int lv)   { return DMG_SCALE * (2 + lv) / 2; }      // 1.0, 1.5, 2.0, 2.5... (+0.5 per level)
static int critAt(int lv)     { return 5 * lv; }                        // per-mille: level 1 = 0.5%
static int valueAt(int lv)    { return 1000 + 100 * lv; }               // per-mille: +10% per level
static int walkTenthsAt(int lv) {                                       // Walk Speed x10: 30, 31, 32... up to 80
    int t = (int)(PLAYER_SPEED * 10 + 0.5f) + lv, mx = (int)(WALK_SPEED_MAX * 10 + 0.5f);
    return t > mx ? mx : t;
}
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
enum { PK_FAST, PK_MONEY, PK_LUCK,                                            // one per potion family: the save keys and boost panels index by these
       PK_EMBER, PK_FROST, PK_SPORE, PK_STAR, NUM_PKINDS };                    // V1.7 World Brews (Hermes): tail-appended — save keys never move
enum { POT_FAST2, POT_MONEY2, POT_LUCK2, POT_FAST3, POT_MONEY3, POT_LUCK3,    // brewable in the Alchemist
       POT_EMBER, POT_FROST, POT_SPORE, POT_STAR,                             // V1.7 World Brews (Hermes): also brewable
       POT_FAST4, POT_MONEY4, POT_LUCK4, POT_FAST5, POT_MONEY5, POT_LUCK5, NUM_POTIONS };  // x4 / x5: merchant-only
#define NUM_CRAFTABLE 10      // everything you can brew: the six classics + the World Brews; x4/x5 stay merchant-only
#define NUM_CLASSIC_KINDS 3   // Fast Clicks / Money / Luck families only — each brew kind is one fixed strength
#define NUM_CLASSICS 6        // POT_FAST2 .. POT_LUCK3: three Doubles, then three Triples (Haven's ores)
#define NUM_BREWS (NUM_CRAFTABLE - NUM_CLASSICS)
#define SPORE_PET_PCT 50      // Spore Tea: pets also hit this much harder
static int randDouble(void) { return POT_FAST2 + rand() % NUM_CLASSIC_KINDS; }
static int randTriple(void) { return POT_FAST3 + rand() % NUM_CLASSIC_KINDS; }
static int brewPotionOf(int world) { return world > 0 && world <= NUM_BREWS ? POT_EMBER + world - 1 : -1; }   // Haven: none

typedef struct {
    const char* name;
    int kind;
    int mult;
    int ing[4][2];     // { ore, count } - unused slots have count 0
} Recipe;

static const char* KIND_NAMES[NUM_PKINDS] = { "Fast Clicks", "Money", "Luck", "Ember", "Frost", "Spore", "Stardust" };   // save keys: never rename; V1.7 brews tail-appended
static const char* KIND_LABELS[NUM_PKINDS] = { "Fast Clicks", "Sell Value", "Luck", "Boss Damage", "Combo Time", "Pet XP", "Chest Chance" }; // what the effect is called on screen

// What each World Brew does, in full (Alchemist, Merchant)
static const char* const BREW_INFO[4] = {
    "Double damage to bosses",
    "Combo drains half as fast, waits twice as long",
    "Pets earn double XP and hit 50% harder",
    "Twice the treasure chests, and rarer ones",
};

static const Recipe RECIPES[NUM_POTIONS] = {
    // Doubles use the ores of floors 26-50
    { "Double Fast Clicks Potion", PK_FAST,  2, {{TIN, 16}, {LEAD, 10}, {ARDITE,  4}, {0, 0}} },
    { "Double Money Potion",       PK_MONEY, 2, {{TIN, 10}, {LEAD, 16}, {ARDITE,  6}, {0, 0}} },
    { "Double Luck Potion",        PK_LUCK,  2, {{TIN, 12}, {LEAD,  8}, {ARDITE, 10}, {0, 0}} },
    // Triples use the ores of floors 76-100
    { "Triple Fast Clicks Potion", PK_FAST,  3, {{TITANIUM, 20}, {OSMIUM, 12}, {URANIUM,  6}, {DRACONIUM, 2}} },
    { "Triple Money Potion",       PK_MONEY, 3, {{TITANIUM, 14}, {OSMIUM, 16}, {URANIUM,  8}, {DRACONIUM, 3}} },
    { "Triple Luck Potion",        PK_LUCK,  3, {{TITANIUM, 16}, {OSMIUM, 10}, {URANIUM, 10}, {DRACONIUM, 4}} },

    // V1.7 World Brews (Hermes): one per rebirth world, brewed from that world's own ores —
    // gives the late-game bands a use besides selling and forging. Co-op: they boost your
    // own player only, like the world-only upgrades.
    { "Ember Tonic",            PK_EMBER, 2, {{MITHRIL, 16}, {ADAMANTITE, 12}, {STARMETAL, 7}, {VOIDSTONE, 4}} },   // boss damage x2
    { "Frost Draught",          PK_FROST, 2, {{FROSTITE, 16}, {GLACIUM, 12}, {CRYOLITE, 9}, {RIMESTEEL, 5}} },     // the combo drains half as fast and waits twice as long
    { "Spore Tea",              PK_SPORE, 2, {{MYCELITE, 14}, {SPORITE, 10}, {VENOMITE, 8}, {LUMINITE, 5}} },      // pet XP x2, pets hit 50% harder
    { "Stardust Elixir",        PK_STAR,  2, {{ASTRALITE, 12}, {SOLARIUM, 9}, {LUNARITE, 7}, {CELESTIUM, 4}} },    // chests x2; past "every floor has one", the rest makes them rarer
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
static int floorRows(void) { return c3FloorRows(curCave, floorNum); }
// A world-only upgrade's level, but only while you're in its world (0 anywhere else)
static int worldUp(int id);
static int  caveFloor[NUM_CAVES] = { 1, 1, 1, 1, 1 };   // = each cave's minFloor
static int  floorBannered[NUM_CAVES];   // newest floor whose "Floor N" banner was shown, per world: each floor pops it once, ever
static long long money = 0;
static long long savedAt;               // time() of the last save (idle money)
static bool clockBack;                  // the 3DS clock went back since the last idle money: skip the next one
static int  inventory[NUM_TYPES];
static int  upgradeLevel[NUM_UPGRADES];
static bool upEver[NUM_UPGRADES];      // bought at least once on this save (the Shop's NEW tag goes away; save key upEver)
static int worldUp(int id) { return UPGRADES[id].onlyIn && UPGRADES[id].onlyIn - 1 == curCave ? upgradeLevel[id] : 0; }
static int  rebirths = 0;
static bool rebirthUnlocked = false;
static bool cavesPortalCheat = false;   // debug cheat: Caves portal shows before the first rebirth
// World keys (chase #42): each world's final boss (its last floor) drops that world's key.
// A rebirth costs money AND the key of your newest world (it's used up), so every run ends
// with beating the final boss. 0 = never had it, 1 = holding it, 2 = used on a rebirth.
enum { KEY_NONE, KEY_HELD, KEY_USED };
static u8   worldKey[5];                // = NUM_CAVES
static int  keyBanner;                  // frames left of the "you got the key" banner (top screen)
static int  keyBannerWorld;
static int  bossKeyWorld = -1;          // the boss on this floor dropped this world's key (cleared overlay)
// Rebirth modifiers (chase #50, rebmods.c): pick one of three when you're reborn, it lasts the
// whole run. The Star Altar in the Rebirth Room levels them up for Star Shards.
static int  modLevel[NUM_MODS];         // 1..MOD_MAX_LVL (all start at 1)
static int  runMod = -1;                // this run's modifier (-1 = none yet)
static int  debugBossWorld __attribute__((unused));             // debug cheat: which world's boss mechanic to try next
static int  pendingMod = -1;            // picked at the guide, takes effect at the rebirth
static int  starShards;
static int  modOffers[MOD_OFFER];       // the guide's offer for this rebirth...
static int  modOfferRb = -1;            // ...rolled for this many rebirths (so leaving the room doesn't reroll it)
static int  modSel, altarSel;           // cursor on the pick cards / the altar list
static int  runModPct(int m) { return runMod == m ? modValue(m, modLevel[m]) : 100; }
static int  runModCrit(void) { return runMod == MOD_LUCK ? modValue(MOD_LUCK, modLevel[MOD_LUCK]) : 0; }
static bool cavesAllCheat = false;      // debug cheat: every cave is open in the Caves portal
static int  potions[NUM_POTIONS];
static int  potMult[NUM_PKINDS];       // active multiplier (0 = none)
static int  potFrames[NUM_PKINDS];     // frames left

static int  targetsLeft;
static bool floorCleared;
static int  clearTimer;
static int  pool[NUM_TYPES], poolN;    // ores that can spawn on the current floor

enum { MENU_NONE, MENU_SHOP, MENU_ALCH, MENU_CAVES, MENU_STATS, MENU_CHEAT, MENU_SELL, MENU_QUEST, MENU_FISH, MENU_MERCHANT, MENU_FISHLOG,
       MENU_WARDROBE, MENU_PETS, MENU_TALK, MENU_FORGE,
      MENU_TROPHY, MENU_GEMS };   // GEMS = the Gem Cutter. Wardrobe coat stand, Willow's Pet Corner, talking to an NPC; touch GUIs: the Shop's tool wall, the Trophy Walk (Y at the Hall of Fame)
enum { SCENE_TOWN, SCENE_ROOM };
enum { PROMPT_NONE, PROMPT_ASK, PROMPT_BROKE, PROMPT_MOD, PROMPT_ALTAR };   // BROKE = short of the money or the world key; MOD = pick a modifier; ALTAR = the Star Altar shop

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
// The rebirth blast timeline (chase #41): flash, the blast tearing through the Rebirth Room
// (room3d.c buildBlast), a star swelling out of the dying fire, all white at 2.2 s (chase: 2.5 s at most), white to black, reborn, fade back in.
// Its sound (renderRebirthBlast) runs 5 s, so the last rumble dies as you come back.
#define FX_WHITE   106                   // start fading to white
#define FX_BLACK   132                   // fully white: start fading to black (room3d.c BLAST_LAST)
#define FX_REBIRTH 156                   // fully black: the rebirth happens here
#define FX_FADEIN  180
#define FX_END     240

static int  holdTimer;
static int  frameCount;
static bool  goldenFloor;              // every block on this floor is one valuable ore
static int   goldenOre;                // ...this one
static bool  forceGolden;              // debug cheat: the next generateFloor() is golden
static int   statGolden;               // golden floors cleared
static int   statQuests;               // Quest Board rewards claimed (V1.4.0)
static long long statMech[BM_NUM];     // hits that used each world's boss mechanic (V1.7)
static int   statBigJobs;              // Big Jobs finished (V1.7)
static int   statCoopFloors;           // floors cleared in co-op with a teammate there (V1.4.0)
static int   statTrades;               // co-op trades completed (V1.4.0)
static float comboMeter;               // combo meter (each hit adds 1, fades over COMBO_TAU frames)
static int   comboIdle = 999;          // frames since your last hit
static bool  cartOn = true;            // Mine Cart auto-sell switch (Select)
enum { CART_AUTO, CART_SELL, CART_KEEP };  // an ore's own cart switch: never touched, sold, not sold
static u8    cartRule[NUM_TYPES];          // saved as cartOre.<ore>
static bool  cartWarned;               // told you the cart left your pickaxe ores alone
static int   cartTimer;                // frames into the cart's trip on the top screen (0 = parked)
static int   cartTrips;                // auto-sells so far (the 3D cart rolls up to town on each one; co-op tells the partner)
static float topCam;                   // top screen: 0 = town, 1 = depth view
static float depthScroll = 1.0f;       // floor the depth view is centered on (eases toward floorNum)
static int   townInputAge = 9999;      // frames since you last pressed a town button
static int   mineTapAge = 9999;        // frames since you last touched the mine
static bool  depthAuto = true;         // L: let the top screen follow you down while you mine
static int  saveTimer;
static bool saveDirty;
static char toastText[64];
static int  toastTimer;
static int  comboFlash;     // "Max combo!" shows by the combo meter (bottom screen) while this runs
static int  critFlash;      // "CRITICAL HIT!" shows in the Home tab's BOOSTS panel, not on the top screen
static int  critCount;      // crits landed while the notice is up (shown as x2, x3...)
static int  noticeTimer;

static C2D_TextBuf textBuf;

// ===================================================================
//  Pickaxes and drills: every world has its own SET of tools, forged in
//  the Shop (Pickaxes tab) from that world's ores. Haven and Crimson
//  forge pickaxes, Frost forges ice pickaxes, Fungal and Celestial forge
//  DRILLS. Inside a set you forge the tools in order; the sets don't wait
//  on each other. You hold the strongest tool you own (its damage
//  multiplier counts), and every tool you own adds its perk.
// ===================================================================
#define REBIRTH_KEEPS_PICKAXE (!BALANCE_V120)    // 1 = tools survive a rebirth, 0 = back to Wooden (from Frost on, the ores for
                                    // the early pickaxes don't spawn, so a reset left you on Wooden for good)
#define REBIRTH_KEEPS_PETS    1     // 1 = pets survive a rebirth
#define LUCK_PERK_PERMILLE    20    // Prospector perk: +2% lucky drops
#define CRIT_PERK_PERMILLE    30    // Sharp Edge perk: +3% crit chance
#define MASTER_CRIT_PERMILLE  50    // Master perk: another +5% crit chance
#define DMG_PERK_PCT          15    // Honed Edge (Diamond): +15% damage (replaced the Auto-Miner)
#define SHOCKWAVE_PCT         25    // Shockwave perk: the 4 neighbors take this % of each tap
#define DOUBLE_HAUL_PERMILLE  150   // Double Haul perk: chance a block drops 2 ore
#define VOID_CRIT_PCT         25    // Void Edge (Voidsteel): crits hit this % harder
#define FROSTBITE_SPLASH      1     // Frostbite (Frostite): a crit shatters this many more blocks
#define COLDSNAP_SHOCK_PCT    35    // Cold Snap (Rimesteel): Shockwave chips this % instead
#define PERMAFROST_PERMILLE   40    // Permafrost (Everfrost): +4% crit chance
#define SPORE_HAUL_PERMILLE   100   // Spore Spread (Mycelite Drill): Double Haul +10%
#define BLOOM_LUCK_PERMILLE   40    // Bloom (Bloomstone Drill): +4% lucky drops
#define STARPULL_PET_PCT      25    // Star Pull (Astral Drill): pets hit this % harder
#define SUPERNOVA_CRIT_PCT    50    // Supernova (Celestium Drill): crits hit this % harder
#define MASTER_DMG_PCT        10    // Master (Eternium): +10% damage
#define OVERDRIVE_DMG_PCT     15    // Overdrive (Venom Drill): +15% damage
#define FORGE_DMG_PCT         25    // Starforge (Starforge Drill): +25% damage
#define ACH_VALUE_PCT         2     // every achievement adds this % to ore sell value
#define DMG_CAP               60000000    // x30 crit still fits in an int

enum { PERK_NONE, PERK_LUCK, PERK_CRIT, PERK_DMG, PERK_SHOCK, PERK_DOUBLE, PERK_MASTER,
       PERK_VOID, PERK_FROSTBITE, PERK_COLDSNAP, PERK_PERMAFROST,       // Crimson's middle pick, the Frost set
       PERK_SPORE, PERK_OVERDRIVE, PERK_BLOOM,                          // Fungal drills
       PERK_STARPULL, PERK_GRAVITY, PERK_SUPERNOVA, PERK_FORGE };       // Celestial drills

#define PICK_ORES 2      // raw ores a tool takes, next to its Perfect gems
typedef struct {
    const char* name;
    u8 r, g, b;
    int dmgPct;          // damage multiplier, 100 = x1 (only the tool you hold counts)
    int perk;
    const char* perkText;
    int ing[PICK_ORES][2];   // { ore, count }: raw ore from your bag
    int gem[2];          // { ore, count }: Perfect gems of the set's rarest ores, cut at the Gem Cutter (gemcutter.h)
    int world;           // the world (CAVES[]) whose set it belongs to; forged in order inside a set
    bool drill;          // a drill (Fungal, Celestial): drawn + animated as one
} PickInfo;

// Same order as wardrobe3d.c's tool models (crafted tool i = model i). Names are save keys.
#define NUM_PICKS 18
static const PickInfo PICKS[NUM_PICKS] = {
    // ---- Haven World ----
    { "Wooden Pickaxe",    150, 110,  60,  100, PERK_NONE,   "No perk",                          {{0, 0}, {0, 0}}, {0, 0}, 0, false },
    { "Copper Pickaxe",    215, 120,  50,  150, PERK_LUCK,   "Prospector: +2% lucky drops",      {{IRON, 20}, {0, 0}}, {COPPER, 3}, 0, false },
    { "Ardite Pickaxe",    210,  20,  20,  200, PERK_CRIT,   "Sharp Edge: +3% crit chance",      {{TIN, 25}, {LEAD, 20}}, {ARDITE, 2}, 0, false },
    { "Diamond Pickaxe",    90, 225, 235,  300, PERK_DMG,    "Honed Edge: +15% damage", {{GOLD, 15}, {COBALT, 20}}, {DIAMOND, 2}, 0, false },
    { "Draconium Pickaxe", 200,  40, 160,  450, PERK_SHOCK,  "Shockwave: taps also hit neighbors", {{TITANIUM, 25}, {URANIUM, 15}}, {DRACONIUM, 2}, 0, false },
    // ---- Crimson World ----
    { "Mithril Pickaxe",   110, 170, 255,  600, PERK_DOUBLE, "Double Haul: 15% chance of 2 ore",  {{MITHRIL, 20}, {ADAMANTITE, 15}}, {ORICHALCUM, 3}, 1, false },
    { "Voidsteel Pickaxe",  90,  50, 150,  700, PERK_VOID,   "Void Edge: crits hit 25% harder",   {{STARMETAL, 20}, {ADAMANTITE, 20}}, {VOIDSTONE, 3}, 1, false },
    { "Eternium Pickaxe",  240, 240, 255,  800, PERK_MASTER, "Master: +5% crit, +10% damage",   {{VOIDSTONE, 15}, {MITHRIL, 25}}, {ETERNIUM, 2}, 1, false },
    // ---- Frost World ----
    { "Frostite Pickaxe",  180, 230, 255,  880, PERK_FROSTBITE, "Frostbite: crits shatter 1 more block",  {{FROSTITE, 30}, {GLACIUM, 20}}, {CRYOLITE, 2}, 2, false },
    { "Rimesteel Pickaxe", 150, 170, 215,  960, PERK_COLDSNAP,  "Cold Snap: Shockwave chips 35%",         {{RIMESTEEL, 30}, {GLACIUM, 25}}, {AURORIUM, 3}, 2, false },
    { "Everfrost Pickaxe",  80, 130, 255, 1040, PERK_PERMAFROST,"Permafrost: +4% crit chance",            {{AURORIUM, 20}, {CRYOLITE, 25}}, {EVERFROST, 2}, 2, false },
    // ---- Fungal World: drills ----
    { "Mycelite Drill",    205, 180, 145, 1120, PERK_SPORE,     "Spore Spread: Double Haul 25%",          {{MYCELITE, 30}, {SPORITE, 20}}, {VENOMITE, 2}, 3, true },
    { "Venom Drill",       110, 200,  40, 1200, PERK_OVERDRIVE, "Overdrive: +15% damage",       {{VENOMITE, 20}, {LUMINITE, 25}}, {TOXIUM, 3}, 3, true },
    { "Bloomstone Drill",  255, 120, 200, 1280, PERK_BLOOM,     "Bloom: +4% lucky drops",                 {{TOXIUM, 20}, {LUMINITE, 30}}, {BLOOMSTONE, 2}, 3, true },
    // ---- Celestial World: drills ----
    { "Astral Drill",      180, 160, 255, 1360, PERK_STARPULL,  "Star Pull: pets hit 25% harder",         {{ASTRALITE, 30}, {SOLARIUM, 20}}, {LUNARITE, 2}, 4, true },
    { "Nebula Drill",      255, 110, 220, 1440, PERK_GRAVITY,   "Gravity Well: Shockwave hits 8",          {{COSMIUM, 25}, {LUNARITE, 20}}, {NEBULITE, 3}, 4, true },
    { "Celestium Drill",   255, 250, 200, 1520, PERK_SUPERNOVA, "Supernova: crits hit 50% harder",        {{NEBULITE, 20}, {COSMIUM, 30}}, {CELESTIUM, 3}, 4, true },
    { "Starforge Drill",   255, 170,  90, 1650, PERK_FORGE,     "Starforge: +25% damage",      {{NEBULITE, 60}, {SOLARIUM, 120}}, {CELESTIUM, 9}, 4, true },
};
// What forging a tool costs in money, on top of its ores (chase #56). Scaled per world: each set climbs
// toward that world's rebirth cost ($1.5M Haven, $100M Crimson, $2B Frost, $15B Fungal, $60B Celestial),
// about the price range of the same world's pets, so a new tool is a real buy but never a wall.
static const long long PICK_COST[NUM_PICKS] = {
    0LL, 5000LL, 40000LL, 200000LL, 750000LL,                       // Haven: Wooden (you start with it)..Draconium
    6000000LL, 18000000LL, 45000000LL,                              // Crimson
    250000000LL, 600000000LL, 1200000000LL,                         // Frost
    3000000000LL, 6000000000LL, 11000000000LL,                      // Fungal drills
    25000000000LL, 40000000000LL, 60000000000LL, 100000000000LL,    // Celestial drills
};

// ===================================================================
//  Pets: every world has its own three, adopted with money at that
//  world's Pet Corner (Willow's pen holds the world's pets). Once yours,
//  a pet follows you into every world.
// ===================================================================
typedef struct {
    const char* name;
    u8 r, g, b;
    long long cost;
    int interval;        // frames between hits
    int dmgPct;          // % of your single tap damage
    float speed;         // flying speed in pixels per frame
    bool flies;          // drawn with wings
    bool canCrit;
    int world;           // the world whose Pet Corner sells it (CAVES[])
} PetInfo;

// Order = pets3d.c DEFS[], scenery.c PET_SPRITES[], PET_ABILITY[] and the PAB_* ids. Names are save keys.
#define NUM_PETS 15
#define PETS_PER_WORLD 3
#define PET_SLOT2_COST 5000000   // one-time Shop buy: a second pet can follow you
static const PetInfo PETS[NUM_PETS] = {
    { "Mole",          140, 100,  80,          2500LL, 180,  50, 1.0f, false, false, 0 },
    { "Bat",            90,  70, 120,         30000LL, 120,  60, 2.0f, true,  false, 0 },
    { "Rock Golem",    150, 150, 140,        300000LL,  90, 100, 0.8f, false, false, 0 },
    { "Baby Dragon",   230,  90,  60,       3000000LL,  60, 150, 1.8f, true,  true,  1 },
    { "Magma Crab",    220,  80,  40,      10000000LL,  58, 160, 1.0f, false, false, 1 },
    { "Cinder Imp",    255, 130,  50,      30000000LL,  54, 170, 2.2f, true,  true,  1 },
    { "Crystal Fox",   120, 200, 255,     150000000LL,  48, 185, 2.4f, false, true,  2 },
    { "Yeti Cub",      225, 240, 255,     400000000LL,  46, 200, 1.2f, false, false, 2 },
    { "Snow Owl",      240, 245, 255,    1000000000LL,  44, 215, 2.2f, true,  true,  2 },
    { "Shroomling",    230,  70,  70,    2500000000LL,  44, 230, 1.2f, false, false, 3 },
    { "Spore Toad",    120, 180,  90,    5000000000LL,  42, 245, 1.6f, false, false, 3 },
    { "Glow Moth",     190, 255, 150,   10000000000LL,  40, 260, 2.4f, true,  true,  3 },
    { "Moon Rabbit",   235, 235, 250,   20000000000LL,  38, 275, 2.6f, false, true,  4 },
    { "Star Whale",     90, 120, 230,   35000000000LL,  38, 290, 1.4f, true,  false, 4 },
    { "Astral Phoenix",255, 200, 120,   60000000000LL,  36, 310, 2.6f, true,  true,  4 },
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
#define PET_EMBER_EVERY    5     // Cinder Imp: every 5th hit rains embers...
#define PET_EMBER_N        3     // ...on this many random blocks (full damage)
#define PET_OWL_PERMILLE   30    // Snow Owl: +3% crit chance while it follows you
#define PET_SPORE_PCT      50    // Shroomling: a block it breaks puffs spores, the 4 around take this %
#define PET_TONGUE_EVERY   4     // Spore Toad: every 4th hit its tongue snaps a random block...
#define PET_TONGUE_MULT    4     // ...for this many times its damage
#define PET_GLOW_PCT       10    // Glow Moth: ore sells for +10% while it follows you
#define PET_HOP_N          2     // Moon Rabbit: each hit also lands on this many random blocks
#define PET_SONG_PCT       20    // Star Whale: your taps hit +20% while it follows you
#define PET_NOVA_PCT       40    // Astral Phoenix: the 8 blocks around take this % of each hit
enum { PAB_CHESTS, PAB_ECHO, PAB_SMASH,          // = pet index in PETS[]
       PAB_FIRE, PAB_LAVA, PAB_EMBER,
       PAB_GEMS, PAB_SNOWBALL, PAB_KEEN,
       PAB_SPORES, PAB_TONGUE, PAB_GLOW,
       PAB_HOP, PAB_SONG, PAB_NOVA };
typedef struct { const char* name; const char* text; } PetAbility;
static const PetAbility PET_ABILITY[NUM_PETS] = {   // same order as PETS[]
    { "Treasure Nose", "treasure chests show up twice as often" },
    { "Echo Screech",  "hits also chip the 4 blocks around it" },
    { "Boulder Smash", "every 4th hit deals 5x damage" },
    { "Fire Breath",   "hits also burn the blocks left and right" },
    { "Lava Pinch",    "hits also melt the blocks above and below" },
    { "Ember Rain",    "every 5th hit rains embers on 3 blocks" },
    { "Gem Sense",     "blocks it breaks drop 2 ore" },
    { "Snowball",      "a block it breaks rolls into the next one" },
    { "Keen Eyes",     "+3% crit chance while it follows you" },
    { "Spore Pop",     "blocks it breaks puff spores on the 4 around" },
    { "Tongue Snap",   "every 4th hit snaps a far block for 4x" },
    { "Moonglow",      "ore sells for +10% while it follows you" },
    { "Moon Hop",      "each hit also lands on 2 more blocks" },
    { "Starsong",      "your taps hit 20% harder while it follows you" },
    { "Phoenix Flame", "hits burn all 8 blocks around it" },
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
//  Achievements. Together they add up to ACH_BONUS_MAX_PCT% ore value (achBonusPct).
//  To add one: add a row (the id is what the save file remembers, so
//  never change an id once it's been released).
// ===================================================================
enum { ACH_BLOCKS, ACH_FLOOR, ACH_EARNED, ACH_ORE, ACH_CRITS, ACH_POTIONS,
       ACH_PICK, ACH_PETS, ACH_REBIRTHS, ACH_FASTREB, ACH_BOSSES, ACH_PETMAX,    // ACH_PETMAX: pets at max level
       // V1.4.0 (chase #51): fishing, world keys, co-op, Wardrobe and the Quest Board
       ACH_FISH, ACH_DRIP, ACH_KEYS, ACH_COOP, ACH_TRADES, ACH_LOOKS, ACH_QUESTS,
       ACH_TOOL,                                                             // ACH_TOOL: own PICKS[param]
       // V1.7.0, one set per rebirth world. param = world (CAVES[] order)
       ACH_CAVEFLOOR,                                                        // deepest floor reached IN that world
       ACH_WORLDKEY,                                                         // its final boss beaten (you got its key)
       ACH_MECH,                                                             // hits that used its boss mechanic (param = BM_*)
       ACH_BIGJOB,                                                           // weekly Big Jobs finished
       ACH_GEMS };                                                           // Perfect gems cut
// chase (Dec 11): achievements add at most +50% ore value. The 50% is shared out over the solo
// achievements; co-op ones count too, so a co-op player reaches 50% sooner.
#define ACH_BONUS_MAX_PCT     50

typedef struct {
    const char* id;
    const char* name;
    const char* desc;
    int kind;
    long long target;    // ACH_FASTREB: minutes
    int param;           // ACH_ORE: which ore, ACH_TOOL: which tool, V1.7 world ones: which world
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
    { "pick_max",     "Legendary Tool",       "Craft the Eternium Pickaxe",       ACH_TOOL,     1,         7 },
    { "pet_1",        "Best Friend",          "Adopt a pet",                      ACH_PETS,     1,         0 },
    { "pet_all",      "Zookeeper",            "Adopt every pet",                  ACH_PETS,     NUM_PETS,  0 },
    { "reb_1",        "Born Again",           "Rebirth once",                     ACH_REBIRTHS, 1,         0 },
    { "reb_5",        "Cycle of Life",        "Rebirth 5 times",                  ACH_REBIRTHS, 5,         0 },
    { "fast_reb",     "Speedrunner",          "Rebirth within 1 hour 45 minutes", ACH_FASTREB,  105,        0 },
    { "blocks_250k",  "Continental Drift",    "Break 250,000 blocks",             ACH_BLOCKS,   250000,    0 },
    { "floor_300",    "Edge of the Stars",    "Reach Celestial World floor 300",  ACH_FLOOR,    300,       0 },
    { "money_1t",     "Trillionaire",         "Earn $1 trillion in total",        ACH_EARNED,   1000000000000LL, 0 },
    { "ore_celestium","Starborn",             "Mine 25 Celestium",                ACH_ORE,      25,        CELESTIUM },
    { "boss_10",      "Boss Slayer",          "Defeat 10 bosses",                 ACH_BOSSES,   10,        0 },
    { "boss_50",      "Titan Breaker",        "Defeat 50 bosses",                 ACH_BOSSES,   50,        0 },
    { "petmax_1",     "Best in Show",         "Raise a pet to max level",         ACH_PETMAX,   1,         0 },
    { "petmax_all",   "Legendary Tamer",      "Raise every pet to max level",     ACH_PETMAX,   NUM_PETS,  0 },
    { "reb_15",       "Eternal Return",       "Rebirth 15 times",                 ACH_REBIRTHS, 15,        0 },
    // V1.4.0 (chase #51). The co-op ones (ACH_COOP, ACH_TRADES) aren't needed for the Prism Pick.
    { "fish_1",       "Gone Fishing",         "Catch your first fish",            ACH_FISH,     1,         0 },
    { "fish_100",     "Seasoned Angler",      "Catch 100 fish",                   ACH_FISH,     100,       0 },
    { "fish_500",     "Reel Legend",          "Catch 500 fish",                   ACH_FISH,     500,       0 },
    { "drip_1",       "Dripped Out",          "Catch a Drip fish",                ACH_DRIP,     1,         0 },
    { "drip_25",      "Drip Collector",       "Catch 25 Drip fish",               ACH_DRIP,     25,        0 },
    { "key_1",        "Keymaster",            "Earn your first world key",        ACH_KEYS,     1,         0 },
    { "key_all",      "Key Ring",             "Earn all 5 world keys",            ACH_KEYS,     NUM_CAVES, 0 },
    { "coop_1",       "Better Together",      "Clear a floor in co-op",           ACH_COOP,     1,         0 },
    { "coop_100",     "Dream Team",           "Clear 100 floors in co-op",        ACH_COOP,     100,       0 },
    { "trade_1",      "Fair Trade",           "Trade with a teammate",            ACH_TRADES,   1,         0 },
    { "trade_10",     "Trading Post",         "Complete 10 co-op trades",         ACH_TRADES,   10,        0 },
    { "looks_15",     "Fashionista",          "Unlock 15 Wardrobe items",         ACH_LOOKS,    15,        0 },
    { "looks_30",     "Style Icon",           "Unlock 30 Wardrobe items",         ACH_LOOKS,    30,        0 },
    { "quest_1",      "Helping Hand",         "Claim a Quest Board reward",       ACH_QUESTS,   1,         0 },
    { "quest_50",     "Quest Master",         "Claim 50 Quest Board rewards",     ACH_QUESTS,   50,        0 },
    { "tools_all",    "Master Smith",         "Forge every pickaxe and drill",    ACH_PICK,     NUM_PICKS - 1, 0 },
    // V1.7.0: the boss mechanics, the weekly Big Job, and a set for every rebirth world: go deep
    // (unlocks its hat), beat its final boss (unlocks its outfit), master its boss mechanic, fill up on its ores.
    { "bigjob_1",     "Big Job, Big Pay",     "Finish a weekly Big Job",               ACH_BIGJOB,    1,   0 },
    { "mech_haven",   "Giant Slayer",         "Hit boss weak spots 250 times",         ACH_MECH,      250, BM_WEAKSPOT },
    { "crimson_50",   "Ember Trail",          "Reach Crimson World floor 50",          ACH_CAVEFLOOR, 50,  1 },
    { "crimson_key",  "Heart of the Forge",   "Beat Crimson World's final boss",     ACH_WORLDKEY,  1,   1 },
    { "mech_crimson", "Strike While It's Hot","Hit white-hot bosses 300 times",        ACH_MECH,      300, BM_MOLTEN },
    { "ore_mithril",  "Ember Vein",           "Mine 1,000 Mithril",                    ACH_ORE,       1000, MITHRIL },
    { "ore_voidstone","Void Touched",         "Mine 250 Voidstone",                    ACH_ORE,       250, VOIDSTONE },
    { "frost_75",     "Frostfoot",            "Reach Frost World floor 75",            ACH_CAVEFLOOR, 75,  2 },
    { "frost_key",    "Icebreaker",           "Beat Frost World's final boss",       ACH_WORLDKEY,  1,   2 },
    { "mech_frost",   "Shatterpoint",         "Land 25 crits on frozen bosses",        ACH_MECH,      25,  BM_FREEZE },
    { "ore_frostite", "Glacier Miner",        "Mine 1,000 Frostite",                   ACH_ORE,       1000, FROSTITE },
    { "ore_everfrost","Everfrozen",           "Mine 250 Everfrost",                    ACH_ORE,       250, EVERFROST },
    { "fungal_100",   "Spore Delver",         "Reach Fungal World floor 100",          ACH_CAVEFLOOR, 100, 3 },
    { "fungal_key",   "Root of the Matter",   "Beat Fungal World's final boss",      ACH_WORLDKEY,  1,   3 },
    { "mech_fungal",  "Going Viral",          "Hit spore-covered bosses 300 times",    ACH_MECH,      300, BM_SPORES },
    { "ore_mycelite", "Mycelial Cache",       "Mine 1,000 Mycelite",                   ACH_ORE,       1000, MYCELITE },
    { "ore_toxium",   "Poison Prospector",    "Mine 250 Toxium",                       ACH_ORE,       250, TOXIUM },
    { "celestial_150","Starlit Strider",      "Reach Celestial World floor 150",       ACH_CAVEFLOOR, 150, 4 },
    { "celestial_key","Star Voyager",         "Beat Celestial World's final boss",   ACH_WORLDKEY,  1,   4 },
    { "mech_celestial","Wish Upon a Star",    "Hit bosses 120 times during starfall",  ACH_MECH,      120, BM_ECLIPSE },
    { "ore_astralite","Astral Claim",         "Mine 1,000 Astralite",                  ACH_ORE,       1000, ASTRALITE },
    { "ore_lunarite", "Lunar Layers",         "Mine 250 Lunarite",                     ACH_ORE,       250, LUNARITE },
    { "gem_1",        "A Cut Above",          "Cut a Perfect gem",                     ACH_GEMS,      1,   0 },
    { "gem_50",       "Flawless",             "Cut 50 Perfect gems",                   ACH_GEMS,      50,  0 },
};
#define NUM_ACH ((int)(sizeof(ACHS) / sizeof(ACHS[0])))
#define ACH_ROWS 7                     // rows the Trophy Hall list shows at once

// ---- Pickaxe, pet, achievement and stats state ----
static int  pickTier;                  // the tool you hold: your strongest (index into PICKS, 0 = Wooden)
static bool pickOwned[NUM_PICKS] = { true };   // tools you've forged (the Wooden Pickaxe is always yours)
static int  gemsCut[NUM_TYPES];        // the gem pouch: Perfect gems by ore (gemcutter.h; saved as gem.<ore>, kept on rebirth)
static int  gemTry[NUM_TYPES];         // cuts since the last Perfect one (gemTry.<ore>): the bright line widens
static int  statGems;                  // Perfect gems cut so far
static bool gemIntroSeen;              // Opal explained the Gem Cutter once
static bool gemTipSeen;                // the one-time "you can cut this" note
static bool petOwned[NUM_PETS];
static int  petActive = -1;            // -1 = no pet out
static int  petActive2 = -1;           // second pet (needs the Second Pet Slot)
static int  petXp[NUM_PETS];           // pet levels come from this (saved as petxp.<name>)
static int  petHits[NUM_PETS];         // Rock Golem's Boulder Smash counter
static int  chestX = -1, chestY = -1;  // treasure chest on this floor (-1 = none)
static int  chestRarity;               // CR_* of that chest
static bool gemBonus;                  // true while a Crystal Fox with Gem Sense is hitting
static bool petSlot2;                  // bought the Second Pet Slot (kept on rebirth)
// Pets tab (3D): Mining = pets join in once you start digging; Following = they just stay with you
enum { PET_MODE_MINING, PET_MODE_FOLLOWING };
static int  petMode = PET_MODE_MINING;     // saved as petMode
static int  lastDigFrame = -100000;        // frameCount of your last swing that landed on a block
static int  petCallHold[2];                // frames a called pet stays at your side before it digs again
#define PET_DIG_LINGER 600                 // pets keep digging this long after your last swing (10 s)
#define PET_CALL_HOLD  240                 // a called pet stays with you 4 s
static bool achDone[NUM_ACH];
static bool achShown[NUM_ACH];         // already announced with a toast

static long long statBlocks, statEarned, statCrits, statPetBlocks;
static int  statPotions, statPicks, statBestPick, statFloors;
static int  oreMined[NUM_TYPES];
static int  deepest[NUM_CAVES];
static long long playFrames, runFrames, bestRebirthFrames;   // 60 frames = 1 second
static bool runTimed = true;           // false if this run started before stats existed

static int   townArea;                 // 0 = town, 1 = Hall of Fame (walk off the left edge)
static int   shopTab;                  // ST_MINING .. ST_TOOLS (to-do 57); pets + wardrobe have their own places
static bool  petIntroSeen;             // Willow's one-time Pet Corner intro (same dialogue box as Barnaby's)
static bool  shopIntroSeen;            // Barnaby explained the shop + the game once (saved, never repeats)
static int   shopIntroWorlds;          // bit w: world w's shopkeeper has said hello once (saved as shopIntroW)
static int   roomFade;                 // black fade when you walk in or out of the Shop
static int   alchTab;                  // Alchemist: 0 brew, 1 merchant potions
static int   statFish;                 // fish caught (Riverside)
static int   fishLure;                 // Golden Lure casts left
#define FISH_SPECIES 24          // 12 that bite anywhere + 3 that live in each rebirth world
static int   fishCaught[FISH_SPECIES];  // Fish Log: how many of each fish you've landed (FISH[] order)
static int   fishRewards;               // Fish Log milestone rewards already given (bit mask, FL_* below)
#define ANGLER_VALUE_PCT 5              // Master Angler (every fish in the log): ore sells for +5% forever
static const char* fishName(int i);     // FISH[i].name (the table is in the Riverside section)
// Drip fish (3D beta): every species has a rare "Drip" variant (shades, gold chain,
// shimmering scales). Rarer than the normal fish, harder to reel, much bigger rewards.
static int   dripCaught[FISH_SPECIES];  // Drip Log: how many Drip versions of each fish you've landed
static int   dripRewards;               // Drip Log milestones already given (bit mask, DL_* in the Riverside section)
static int   statDrip;                  // Drip fish caught in total
#define DRIP_VALUE_PCT 5                // Drip Lord (every Drip fish): ore sells for another +5% forever
static int   dripSpecies(void);         // Drip species caught (Riverside section)
static int   merchantNight = -1;       // night (sceneryDayNumber) the merchant's stock belongs to
static int   merchantBought;           // sold out tonight (bit mask, MB_* in the Merchant section)
static int   merchantTab;              // 0 tonight's goods, 1 Star Exchange
static int   dripCharm;                // Drip Charm casts left: every fish that bites is a Drip fish
static int   bossBait;                 // V1.7: Boss Bait charges from the merchant (+50% payout on a boss win)
static int   merchantForced = -1;      // debug cheat: the merchant comes this night
static int   statsTab;                 // 0 Stats Board + ore collection, 1 Trophy Hall (achievements)
static bool  resetConfirm;             // "wipe your save?" box is open on the Stats Board
static float petBX = 160.0f, petBY = 120.0f;   // pet on the bottom screen
static float petTopX = 180.0f;                  // pet in town
static int   petTX = -1, petTY = -1, petTimer;  // block the pet is mining
static float pet2BX = 160.0f, pet2BY = 120.0f, pet2TopX = 160.0f;   // same for the second pet
static int   pet2TX = -1, pet2TY = -1, pet2Timer;
static bool  petFaceL, pet2FaceL;               // which way the pets face in the cave

// Perks stack, but only inside one world's set (chase #61, replaces V1.4.5's stacking across
// all 18): the tool in hand gives its own perk plus the perk of every tool before it in ITS
// world's set (sets are forged in order, so those are all yours).
static bool perkActive(int i) {        // tool i's perk counts right now
    if (i < 1 || i > pickTier || i >= NUM_PICKS) return false;
    return PICKS[i].world == PICKS[pickTier].world;
}
static bool hasPerk(int perk) {
    for (int i = 1; i <= pickTier && i < NUM_PICKS; i++)
        if (PICKS[i].perk == perk && perkActive(i)) return true;
    return false;
}
static int perkDmgPct(void) {      // flat damage perks (Diamond, Eternium, Venom, Starforge), stacked
    return (hasPerk(PERK_DMG) ? DMG_PERK_PCT : 0) + (hasPerk(PERK_MASTER) ? MASTER_DMG_PCT : 0)
         + (hasPerk(PERK_OVERDRIVE) ? OVERDRIVE_DMG_PCT : 0) + (hasPerk(PERK_FORGE) ? FORGE_DMG_PCT : 0);
}
// After forging (or loading): hold the strongest tool you own
static void pickRefresh(void) {
    pickOwned[0] = true;
    pickTier = 0;
    for (int i = 0; i < NUM_PICKS; i++) if (pickOwned[i] && PICKS[i].dmgPct > PICKS[pickTier].dmgPct) pickTier = i;
}
static int picksOwnedCount(void) {     // forged tools (Wooden not counted)
    int n = 0;
    for (int i = 1; i < NUM_PICKS; i++) if (pickOwned[i]) n++;
    return n;
}
// The next tool to forge in world w's set (-1 = the set is done). Sets go in order.
static int nextPickIn(int w) {
    for (int i = 0; i < NUM_PICKS; i++) if (PICKS[i].world == w && !pickOwned[i]) return i;
    return -1;
}
static int pickWorldFirst(int w) {
    for (int i = 0; i < NUM_PICKS; i++) if (PICKS[i].world == w) return i;
    return 0;
}
static int pickWorldCount(int w) {
    int n = 0;
    for (int i = 0; i < NUM_PICKS; i++) if (PICKS[i].world == w) n++;
    return n;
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
static int petWorldFirst(int w) { return w * PETS_PER_WORLD; }   // PETS[] lists each world's three together
static int achCount(void) {
    int n = 0;
    for (int i = 0; i < NUM_ACH; i++) if (achDone[i]) n++;
    return n;
}
static bool achIsCoop(int i);
static int achBonusNow = -1;           // achBonusPct, -1 = work it out again
static int achBonusPct(void) {
#if BALANCE_V120
    return achCount() * ACH_VALUE_PCT;                     // the V1.2.0 backup: 2% each, no cap
#else
    if (achBonusNow < 0) {                                 // (asked for dozens of times a frame: worked out when one unlocks)
        int solo = 0;
        for (int i = 0; i < NUM_ACH; i++) if (!achIsCoop(i)) solo++;
        int p = achCount() * ACH_BONUS_MAX_PCT / (solo > 0 ? solo : 1);
        achBonusNow = p < ACH_BONUS_MAX_PCT ? p : ACH_BONUS_MAX_PCT;
    }
    return achBonusNow;
#endif
}
static int  looksUnlockedCount(void);
// ===================================================================
//  Wardrobe: characters, hats and outfits. Cosmetic only.
//  Unlocked by achievements, bosses, worlds and other progress; worn in
//  the Shop's WARDROBE tab. Art is in scenery.c (same order as here).
// ===================================================================
enum { UL_FREE, UL_ACH, UL_WORLD, UL_BOSSES, UL_GOLDEN, UL_FISH, UL_DRIP };
enum { LOOK_CHAR, LOOK_HAT, LOOK_OUTFIT, NUM_LOOK_SLOTS };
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
    { "Drip Cap",      UL_DRIP,   0, 6, "Catch 6 different Drip fish" },
    { "Bucket Hat",    UL_ACH,    "fish_100", 0, "Catch 100 fish" },
    { "Pith Helmet",   UL_ACH,    "quest_50", 0, "Claim 50 Quest Board rewards" },
    { "Team Bandana",  UL_ACH,    "coop_1", 0, "Clear a floor in co-op" },
    // V1.7.0: one hat per rebirth world
    { "Ember Visor",   UL_ACH,    "crimson_50",     0, "Reach Crimson World floor 50" },
    { "Frost Crown",   UL_ACH,    "frost_75",      0, "Reach Frost World floor 75" },
    { "Spore Cap",     UL_ACH,    "fungal_100",    0, "Reach Fungal World floor 100" },
    { "Star Diadem",   UL_ACH,    "celestial_150", 0, "Reach Celestial World floor 150" },
};
static const LookInfo LOOK_OUTFITS[NUM_OUTFITS] = {
    { "Classic Overalls",  UL_FREE,   0, 0, "" },
    { "Forest Ranger",     UL_ACH,    "blocks_1k", 0, "Break 1,000 blocks" },
    { "Fisher's Raincoat", UL_FISH,   0, 25, "Catch 25 fish" },
    { "Diamond Suit",      UL_ACH,    "ore_diamond", 0, "Mine 50 Diamonds" },
    { "Shadow Ninja",      UL_ACH,    "crit_1000", 0, "Land 1,000 critical hits" },
    { "Dragon Scale",      UL_ACH,    "ore_draconium", 0, "Mine 25 Draconium" },
    { "Speedrunner",       UL_ACH,    "fast_reb", 0, "Rebirth within 1 hour 45 minutes" },
    { "Golden Suit",       UL_GOLDEN, 0, 10, "Find 10 golden floors" },
    { "Royal Robes",       UL_ACH,    "reb_5", 0, "Rebirth 5 times" },
    { "Starweave",         UL_ACH,    "ore_celestium", 0, "Mine 25 Celestium" },
    { "Drip Tracksuit",    UL_ACH,    "drip_25", 0, "Catch 25 Drip fish" },
    { "Keybearer Armor",   UL_ACH,    "key_all", 0, "Earn all 5 world keys" },
    { "Trader's Vest",     UL_ACH,    "trade_10", 0, "Complete 10 co-op trades" },
    // V1.7.0: one outfit per rebirth world, for beating its final boss
    { "Emberforge Plate",  UL_ACH,    "crimson_key",   0, "Beat Crimson World's final boss" },
    { "Glacier Parka",     UL_ACH,    "frost_key",     0, "Beat Frost World's final boss" },
    { "Mycelium Mantle",   UL_ACH,    "fungal_key",    0, "Beat Fungal World's final boss" },
    { "Star Voyager Suit", UL_ACH,    "celestial_key", 0, "Beat Celestial World's final boss" },
};
static const LookInfo* const LOOKS[NUM_LOOK_SLOTS] = { LOOK_CHARS, LOOK_HATS, LOOK_OUTFITS };
static const int LOOK_N[NUM_LOOK_SLOTS] = { NUM_CHARACTERS, NUM_HATS, NUM_OUTFITS };

static int  lookSel[NUM_LOOK_SLOTS];       // what you wear (saved as look.*)
static int  wardBrowse[NUM_LOOK_SLOTS];    // what the Wardrobe shows (can be a locked try-on)
static int  wardShown[NUM_LOOK_SLOTS];     // the look on your 3D miner there: follows wardBrowse once you stop scrolling (its model is built then)
static float wardSpin;                     // the Circle Pad turns you round in front of the Wardrobe
static u32  lookSeen[NUM_LOOK_SLOTS];      // bit per item: already announced (saved)
static bool looksCheat;                    // debug: every look unlocked (not saved)
static int  accSel[NUM_PETS];              // what each pet wears (ACC_*, pets3d.h)
static u32  accSeen;                       // bit per accessory kind: already announced (saved)

// ===================================================================
//  Helpers
// ===================================================================
#define MONEY_CAP 1000000000000000000LL   // 10^18: only an overflow guard, money is 64-bit

static const CaveInfo* cave(void) { return &CAVES[curCave]; }
static int maxFloor(void)      { return cave()->maxFloor; }
static int backpackCapIn(int w) {                  // in world w: two upgrades only work in theirs
    return packCapAt(upgradeLevel[UP_PACK]) + (w == 2 ? FURPACK_PER * upgradeLevel[UP_FURPACK] : 0)          // + Fur-Lined Pack (Frost)
         + (w == 4 ? NEBULA_PER * upgradeLevel[UP_NEBULA] : 0);                                              // + Nebula Pouch (Celestial)
}
static int backpackCap(void)   { return backpackCapIn(curCave); }
// ===================================================================
//  Town weather events: Gold Rush and Meteor Shower can come to any world, and
//  since V1.7.0 every world has a signature event of its own. A signature event
//  only happens in its world: leave while it's on and it isn't there where you
//  went (wxNow), come back in time and it still is.
#define WX_GOLD_PCT      150    // Gold Rush: ore sells for +50%...
#define WX_GOLD_SECS     180    // ...for 3 minutes
#define WX_METEOR_PCT    200    // Meteor Shower: ore sells for double...
#define WX_METEOR_SECS   90     // ...for 90 seconds
#define WX_GAP_MIN_SECS  720    // the next event comes 12-24 minutes of play after the last one
#define WX_GAP_MAX_SECS  1440   // (about +7% income on average if you sell during them)
#define WX_EMBER_CRIT    200    // Ember Storm (Crimson): crit chance +20 percentage points (permille)
#define WX_EMBER_SECS    120    // ...for 2 minutes
#define WX_AURORA_DRIP    6     // Aurora Night (Frost): drip-fish bite chance goes up by this much
#define WX_AURORA_SECS   150
#define WX_SPORE_XP_MULT   2    // Spore Bloom (Fungal): pet XP from mining is doubled
#define WX_SPORE_SECS     120
#define WX_STARFALL_PCT   50    // Starfall (Celestial): new floors hide a chest +50% as often (relative)
#define WX_STARFALL_SECS  150
#define WX_MARKET_PCT     25    // Market Day (Haven): the Merchant comes, day or night, and his deals cost -25%
#define WX_MARKET_SECS   240
// Haven..Celestial -> that world's signature event (V1.7 Hermes)
static const int WX_WORLD[NUM_CAVES] = { TOWNWX_MARKET, TOWNWX_EMBER, TOWNWX_AURORA, TOWNWX_SPORE, TOWNWX_STARFALL };
static int wxKind, wxFrames, wxTotal, wxGap;
// The event that's on where you are now (TOWNWX_NONE: clear sky)
static int wxNow(void) {
    if (wxFrames <= 0) return TOWNWX_NONE;
    if (wxKind >= TOWNWX_EMBER && WX_WORLD[curCave] != wxKind) return TOWNWX_NONE;   // another world's own event
    return wxKind;
}
static int critPermille(void)  {
    return critAt(upgradeLevel[UP_CRIT]) + (hasPerk(PERK_CRIT) ? CRIT_PERK_PERMILLE : 0)
         + (hasPerk(PERK_MASTER) ? MASTER_CRIT_PERMILLE : 0) + (hasPerk(PERK_PERMAFROST) ? PERMAFROST_PERMILLE : 0)
         + (petAbilityActive(PAB_KEEN) ? PET_OWL_PERMILLE : 0) + runModCrit()    // + Lucky Strike
         + STARCHART_PERMILLE * worldUp(UP_STARCHART)                         // + Star Chart (Celestial)
         + (wxNow() == TOWNWX_EMBER ? WX_EMBER_CRIT : 0);                      // + Ember Storm
}

static int critMult(void) {
    int m = CRIT_MULT + CRIT_POWER_PER * upgradeLevel[UP_CRITPOW] + MOLTEN_PER * worldUp(UP_MOLTEN);   // + Molten Crits (Crimson)
    int pct = 100 + (hasPerk(PERK_VOID) ? VOID_CRIT_PCT : 0) + (hasPerk(PERK_SUPERNOVA) ? SUPERNOVA_CRIT_PCT : 0);
    return m * pct / 100;
}

static int damageMult(void) {
    long long m = 1;
    for (int i = 0; i < rebirths; i++) { m *= REBIRTH_DMG_MULT; if (m > 100000000) break; }
    return (int)m;
}
static int scaleDmg(int base) {     // rebirth bonus and pickaxe applied to an upgrade's damage
    long long d = (long long)base * damageMult() * PICKS[pickTier].dmgPct / 100;
    d = d * (100 + perkDmgPct()) / 100;   // stacked damage perks
    d = d * PLAYER_DMG_PCT / 100;      // overall damage tuning
    if (d < DMG_SCALE) d = DMG_SCALE;  // never below 1.0, so a fresh game still breaks Stone in one tap
    return d > DMG_CAP ? DMG_CAP : (int)d;
}
static int tapDamage(void)  {                   // + Iron Arms (pets build on this too)
    long long d = (long long)scaleDmg(tapDmgAt(upgradeLevel[UP_DAMAGE])) * runModPct(MOD_ARMS) / 100;
    if (petAbilityActive(PAB_SONG)) d = d * (100 + PET_SONG_PCT) / 100;   // Star Whale: Starsong
    d = d * (100 + TEMPER_PCT * worldUp(UP_TEMPER)) / 100;                // Tempered Edge (Crimson)
    return d > DMG_CAP ? DMG_CAP : (int)d;
}
static int holdDamage(void) {                   // Click Damage covers held taps too, + Forge Bellows (Crimson)
    long long d = (long long)tapDamage() * (100 + BELLOWS_PCT * worldUp(UP_BELLOWS)) / 100;
    return d > DMG_CAP ? DMG_CAP : (int)d;
}

static int potionMultOf(int kind) { return potFrames[kind] > 0 ? potMult[kind] : 1; }

static int holdInterval(void) {        // quarter-frames between held taps (0 = Fast Clicks not unlocked)
    int iv = intervalAt(upgradeLevel[UP_SPEED]);
    if (iv <= 0) return 0;
    iv /= potionMultOf(PK_FAST);
    iv = iv * 100 / (100 + WARMERS_PCT * worldUp(UP_WARMERS));           // Hand Warmers (Frost)
    return iv < 4 ? 4 : iv;                // potions can push it up to 1 tap per frame
}

static int moneyPct(void) {            // permanent rebirth bonus, 100 = no bonus
    long long p = 100;
    for (int i = 0; i < rebirths; i++) { p = p * REBIRTH_MONEY_PCT / 100; if (p > 1000000) break; }
    return (int)p;
}
// Town weather events (drawn in riverside.c, run in the Riverside section): ore sells for more for a while
static void startWeather(int kind);
static int weatherValuePct(void) {
    switch (wxNow()) {
    case TOWNWX_GOLDRUSH: return WX_GOLD_PCT;
    case TOWNWX_METEORS:  return WX_METEOR_PCT;
    default:              return 100;       // the worlds' own events help with other things
    }
}
// Money potions and Gold Rush / Meteor Shower boost SELLING ore only (x100, 100 = none).
// Chest cash, boss payouts, quest goals/rewards and merchant prices use baseValuePermille(),
// so a potion never doubles prices, rewards or anything else.
static long long sellBoostPct(void) { return (long long)potionMultOf(PK_MONEY) * weatherValuePct(); }
// An ore's table price x100 after the global ORE_VALUE_PCT tuning. Stone is left out of the
// tuning so a base Stone is worth exactly $1 (40 Stone used to show "Worth $34").
static long long orePriceX100(int t) {
    return t == STONE ? (long long)BLOCKS[t].value * 100 : (long long)BLOCKS[t].value * ORE_VALUE_PCT;
}
static long long baseValuePermille(void) { // permanent multipliers on ore value, x1000 (no potion/weather)
    long long v = valueAt(upgradeLevel[UP_VALUE]);
    v = v * moneyPct() / 100;
    v = v * cave()->valuePct / 100;
    if (fishRewards & 4) v = v * (100 + ANGLER_VALUE_PCT) / 100;   // Master Angler
    if (dripRewards & 4) v = v * (100 + DRIP_VALUE_PCT) / 100;     // Drip Lord
    v = v * (100 + achBonusPct()) / 100;
    v = v * runModPct(MOD_GOLD) / 100;                              // Gold Rush (rebirth modifier)
    v = v * runModPct(MOD_HARD) / 100;                              // Hardcore: tougher rock, richer ore
    if (petAbilityActive(PAB_GLOW)) v = v * (100 + PET_GLOW_PCT) / 100;   // Glow Moth: Moonglow
    return v;
}
// Co-op Team Share: only the player who breaks a block gets its ore, and block health is x players,
// so each player mined 1/N of solo ore per hour. Ore (and chest cash) pays x players to even it out.
// Boss cash already goes to everyone in full, so it stays out of this.
static long long teamSharePct(void) { return BALANCE_V120 ? 100 : 100LL * coopScale(); }
static long long valuePermille(void) { // what ore SELLS for, x1000: base x Money potion x weather x co-op Team Share
    return baseValuePermille() * sellBoostPct() / 100 * teamSharePct() / 100
         * (100 + POLISH_PCT * worldUp(UP_POLISH)) / 100;                  // Polishing Kit (Haven)
}
static long long worthOf(int type, int count) {       // sell price (potion + weather included)
    double v = (double)count * orePriceX100(type) / 100.0 * (double)valuePermille() / 1000.0;
    return v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
}
static long long baseWorthOf(int type, int count) {   // for cash rewards: no potion or weather
    double v = (double)count * orePriceX100(type) / 100.0 * (double)baseValuePermille() / 1000.0;
    return v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
}
static int       earnHistN;            // minutes of income remembered (see incomePerMinute)
static long long saleBoostExtra;       // what potions/weather added to sales (not saved), kept out of incomePerMinute()
static void noteSale(long long total) {
    long long b = sellBoostPct();
    if (b > 100 && total > 0) saleBoostExtra += total - total * 100 / b;
}
static int gemHeldOre(int t);                   // ore on the Gem Cutter's wheel (gemcutter.h)
static void gemCutStop(bool refund);
static bool gemCuttable(int t);
static int gemWorld(int t) {                    // the world a gem belongs to: that of the tool it's for
    for (int i = 1; i < NUM_PICKS; i++) if (PICKS[i].gem[0] == t) return PICKS[i].world;
    return 0;
}
#define GEM_SURE 6                              // this many cuts in a row without a Perfect one can't happen
static int invFree(int t) {                     // ore you can sell or spend (not locked in a co-op trade)
    int n = inventory[t] - coopTradeLocked(t);
    return n > 0 ? n : 0;
}
static long long sellTotal(void) {
    double sum = 0;
    for (int t = STONE; t < NUM_TYPES; t++) sum += (double)invFree(t) * orePriceX100(t) / 100.0;
    double v = sum * (double)valuePermille() / 1000.0;
    return v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
}
static void addMoney(long long v) {
    long long m = money + v;
    money = m > MONEY_CAP ? MONEY_CAP : m;
}

// What each rebirth costs (1st, 2nd, ...). Roughly one to two runs' worth of
// income, so every run means clearing the newest world and then some.
#if BALANCE_V120
static const double REBIRTH_COSTS[] = { REBIRTH_BASE_COST, 100e6, 2e9, 15e9, 100e9, 400e9 };
#else
static const double REBIRTH_COSTS[] = { REBIRTH_BASE_COST, 100e6, 2e9, 15e9, 60e9 };   // then x REBIRTH_COST_GROWTH
#endif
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

// The key a rebirth needs: your newest world's (after the last world: Celestial's, every time)
static const char* const KEY_NAMES[NUM_CAVES] = { "Haven Key", "Crimson Key", "Frost Key", "Fungal Key", "Celestial Key" };
static int  rebirthKeyWorld(void) { return rebirths < NUM_CAVES ? rebirths : NUM_CAVES - 1; }
// After your first Celestial clear the Celestial Key stays yours: rebirths 6+ only cost money
// (a fresh 300-floor climb every time pushed 100% past 60 hours)
static bool hasRebirthKey(void)   {
    if (!BALANCE_V120 && rebirths >= NUM_CAVES && worldKey[NUM_CAVES - 1] != KEY_NONE) return true;
    return worldKey[rebirthKeyWorld()] == KEY_HELD;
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
    if (runMod == MOD_HARD) h = h * MOD_HARD_HP / 100;   // Hardcore (rebirth modifier)
    if (h < DMG_SCALE) h = DMG_SCALE;
    return h > 250000000.0 ? 250000000LL : (long long)h;   // x8 for a Godly chest still fits in an int
}

static int backpackOre(void) {                 // ore actually in the bag
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) n += inventory[t];
    return n;
}
static int backpackCount(void) {               // + room held for a co-op trade you accepted
    return backpackOre() + coopTradeReserve();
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
    if (UPGRADES[id].onlyIn) return UPGRADES[id].onlyIn - 1 == curCave;   // world-only: just in that world's Shop
    return id != UP_HOLDDMG;
}

static void setToast(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastTimer = 120;
    hudNote(toastText);                          // the card on the top screen (hud.c); it stays while toastTimer runs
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
#define SFX_SAMPLES     (SFX_RATE * 5)     // the rebirth blast: 5 s, rolling thunder and all
#define SFX_CH_FIRST    1
#define SFX_CH_COUNT    4
#define MUSIC_CH        8
#define MUSIC_VOLUME    0.55f          // music loudness (0.0 - 1.0)
#define MUSIC_BUFS      16             // same ~370 ms of music queued as before, in small slices:
#define MUSIC_CHUNK     512            // samples per music buffer (~23 ms each). The song is synthesized
                                       // on the CPU, so 2048-sample buffers cost ~4 ms in one frame every
                                       // 5-6 frames (and up to 4 at once): small ones spread it evenly.
#define MUSIC_PER_FRAME 2              // most buffers synthesized in one frame (1 frame plays ~368 samples)

static bool audioReady;
static s16* sfxBuf;
static ndspWaveBuf sfxWave;

static s16*        fxData[NUM_SFX];
static ndspWaveBuf fxWave[SFX_CH_COUNT];
static int         fxNext;
static s16*        musBuf;
static ndspWaveBuf musWave[MUSIC_BUFS];
static int         musNext;            // the next buffer to refill: always in play order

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

// The rebirth blast (chase #41: "nuclear magnitude"): a split-second white crack, a sub-bass
// boom that falls through the floor, a roaring fireball that swells for half a second and rolls
// on for seconds, the shock front slamming back off the walls twice, rubble raining down, and
// thunder rumbling away into the distance. Soft-clipped so it's as loud as the 3DS speakers go.
static void renderRebirthBlast(s16* out, int n) {
    uint32_t seed = 0x5eed1234u;
    float lp1 = 0, lp2 = 0, lp3 = 0, hp = 0, ph = 0, ph2 = 0;
    // rubble: fixed hit times so it sounds the same every time
    float rt[48], rf[48], ra[48];
    for (int k = 0; k < 48; k++) {
        seed = seed * 1664525u + 1013904223u; float u = (seed >> 8) / 16777216.0f;
        seed = seed * 1664525u + 1013904223u; float v = (seed >> 8) / 16777216.0f;
        rt[k] = 0.35f + u * u * 2.6f; rf[k] = 90.0f + v * 260.0f; ra[k] = 0.35f + 0.65f * (1.0f - u);
    }
    for (int i = 0; i < n; i++) {
        float t = (float)i / SFX_RATE;
        seed = seed * 1664525u + 1013904223u;
        float nz = (float)(int)(seed >> 9) / 4194304.0f - 1.0f;      // white noise -1..1
        // 1. the crack: bright noise for the first ~40 ms
        hp += (nz - hp) * 0.6f;
        float crack = (nz - hp) * expf(-t * 70.0f) * 1.6f;
        // 2. the boom: a sine dropping from 70 Hz to ~24 Hz, ringing for 2 s, plus its octave
        float f = 24.0f + 46.0f * expf(-t * 3.5f);
        ph += f / SFX_RATE; if (ph >= 1) ph -= 1;
        ph2 += f * 2.02f / SFX_RATE; if (ph2 >= 1) ph2 -= 1;
        float boomEnv = (1.0f - expf(-t * 120.0f)) * expf(-t * 1.25f);
        float boom = (sinf(6.2832f * ph) * 1.25f + sinf(6.2832f * ph2) * 0.35f) * boomEnv;
        // 3. the roar: dark noise swelling for 0.4 s, then rolling (slow wobble) for seconds
        lp1 += (nz - lp1) * 0.035f;
        lp2 += (lp1 - lp2) * 0.08f;
        float roarEnv = (1.0f - expf(-t * 7.0f)) * expf(-t * 0.75f);
        float roll = 0.75f + 0.25f * sinf(t * 6.2832f * 3.1f) * sinf(t * 6.2832f * 0.7f + 1.0f);
        float roar = lp2 * 5.5f * roarEnv * roll;
        // 4. the shock front coming back off the walls / hills: two big thumps
        float echo = 0;
        static const float ET[2] = { 0.42f, 1.05f }, EA[2] = { 0.8f, 0.45f };
        for (int k = 0; k < 2; k++) {
            float u = t - ET[k];
            if (u > 0 && u < 1.2f) echo += sinf(6.2832f * (38.0f - 10.0f * u) * u) * expf(-u * 4.5f) * EA[k]
                                           + lp1 * 2.0f * expf(-u * 9.0f) * EA[k];
        }
        // 5. rubble raining down: short dull knocks
        lp3 += (nz - lp3) * 0.3f;
        float rub = 0;
        for (int k = 0; k < 48; k++) {
            float u = t - rt[k];
            if (u < 0 || u > 0.07f) continue;
            rub += (sinf(6.2832f * rf[k] * u) * 0.6f + lp3 * 1.2f) * expf(-u * 70.0f) * ra[k] * 0.5f;
        }
        // 6. distant thunder rumbling away at the end
        float thEnv = t > 1.6f ? (1.0f - expf(-(t - 1.6f) * 2.0f)) * expf(-(t - 1.6f) * 0.9f) : 0;
        float thunder = lp2 * 3.0f * thEnv * (0.6f + 0.4f * sinf(t * 6.2832f * 1.3f));
        float sOut = crack + boom + roar + echo + rub + thunder;
        float fade = t > 4.6f ? (5.0f - t) / 0.4f : 1.0f;            // no click at the end
        if (fade < 0) fade = 0;
        sOut = tanhf(sOut * 1.15f) * fade;                           // soft clip: loud, never harsh
        out[i] = (s16)(sOut * 31000.0f);
    }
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

    renderRebirthBlast(sfxBuf, SFX_SAMPLES);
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

static void setVolume(int ch, float vol);
// Plays an effect on the next free effect channel (or cuts off the oldest one)
static void playSfxAt(int id, float vol) {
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
    setVolume(SFX_CH_FIRST + c, vol * gSettings.sfxVol / 10.0f);
    ndspChnWaveBufAdd(SFX_CH_FIRST + c, &fxWave[c]);
}
static void playSfx(int id) { playSfxAt(id, 1.0f); }
// The title's sounds: the intro's big ones often sound together, so they're turned down to leave each other room
static void playTitleSfx(int id) {
    if (id == TITLE_HUSH) {
        for (int c = 0; audioReady && c < SFX_CH_COUNT; c++) ndspChnWaveBufClear(SFX_CH_FIRST + c);
        return;
    }
    playSfxAt(id, id == SFX_INTRO_STRIKE || id == SFX_INTRO_CRASH || id == SFX_INTRO_SHINE ? 0.9f
                : id == SFX_INTRO_SHATTER || id == SFX_GEM_PERFECT || id == SFX_INTRO_LOGO || id == SFX_INTRO_3D ? 0.75f : 1.0f);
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
// Settings: music and sound volume (applied when they change)
static void setVolume(int ch, float vol) {
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = vol;
    mix[1] = vol;
    ndspChnSetMix(ch, mix);
}
static void applyVolumes(void) {
    static int lastM = -1, lastS = -1;
    if (gSettings.musicVol == lastM && gSettings.sfxVol == lastS) return;
    lastM = gSettings.musicVol; lastS = gSettings.sfxVol;
    setVolume(MUSIC_CH, MUSIC_VOLUME * lastM / 10.0f);
    setVolume(0, lastS / 10.0f);
    for (int c = 0; c < SFX_CH_COUNT; c++) setVolume(SFX_CH_FIRST + c, lastS / 10.0f);
}

static void audioUpdate(int track) {
    if (!audioReady) return;
    applyVolumes();
    music_set(track);
    // Perf (hermes/perf-3ds): while music is muted the synth still ran at full rate and ndsp
    // just multiplied by zero. Fill silence instead — the ring stays fed, so unmuting resumes
    // instantly from wherever the song clock stopped (music_set keeps queueing scene changes).
    const bool muted = (gSettings.musicVol == 0);
    for (int n = 0; n < MUSIC_PER_FRAME; n++) {   // buffers finish in the order they were queued
        ndspWaveBuf* w = &musWave[musNext];
        if (w->status != NDSP_WBUF_DONE && w->status != NDSP_WBUF_FREE) break;
        s16* d = musBuf + musNext * MUSIC_CHUNK;
        if (muted) memset(d, 0, MUSIC_CHUNK * sizeof(s16));
        else music_render(d, MUSIC_CHUNK);
        DSP_FlushDataCache(d, MUSIC_CHUNK * sizeof(s16));
        ndspChnWaveBufAdd(MUSIC_CH, w);
        musNext = (musNext + 1) % MUSIC_BUFS;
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
    pct = pct * potionMultOf(PK_STAR);               // Stardust Elixir (V1.7 Hermes): World Brew doubles the chest roll
    if (wxNow() == TOWNWX_STARFALL) pct = pct * (100 + WX_STARFALL_PCT) / 100;   // V1.7 Hermes: Starfall brings more chests
    pct = pct * floorRows() / STD_ROWS;              // longer floors: as many chests per minute as before
    int spare = potFrames[PK_STAR] > 0 && pct > 100 ? pct - 100 : 0;      // Stardust Elixir past a sure chest: a better one instead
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
    if (rand() % 100 < spare && chestRarity < NUM_CHEST_RARITIES - 1) chestRarity++;
    int k = rand() % n;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY && k-- == 0) { chestX = x; chestY = y; }
    long long h = (long long)maxHp[chestY][chestX] * CHEST_RARITY[chestRarity].hpMult;
    if (h > 2000000000LL) h = 2000000000LL;
    maxHp[chestY][chestX] = hp[chestY][chestX] = (int)h;
}

// ---- Boss floors and daily quests (the code is further down, above breakBlock) ----
#define BOSS_EVERY        25    // every 25th floor is a boss floor: one giant ore with a health bar
_Static_assert(BOSS_EVERY == C3_BOSS_EVERY && ROWS == C3_ROWS && ROWS == COOP_ROWS && COLS == COOP_COLS, "floor sizes must match cave3d.h / coop.h");
#define BOSS_CELLS        8     // the boss covers 8 x 8 cells in the middle of the field
#define BOSS_X0           3
#define BOSS_Y0           6     // rows 6-13 = depth slices 1-3 of the 4-tall chunk (3D)
#if BALANCE_V120
#define BOSS_HP_BLOCKS    120
#define BOSS_FINAL_MULT   1
#else
#define BOSS_HP_BLOCKS    2000  // boss health = this many normal blocks of its ore (120 died in under 3 s)
#define BOSS_FINAL_MULT   3     // a world's final boss (the one with the key) has this many times more
#endif
#define BOSS_PAYOUT_ORES  250   // defeating it pays cash worth this many of its ore (all bonuses apply)
#define BOSS_PET_XP       150   // pet XP for a boss kill
#define BOSS_TIME_SECS    60    // the boss clock (chase, Dec 7): break it in this many seconds or it knocks you
                                // back a floor. The clock starts when you walk up to it or first hit it.
#define BOSS_WARN_SECS    10    // the last seconds tick and flash red
static int       bossClock;            // frames left on the boss clock
static bool      bossClockOn;          // the clock is running
static int       bossBackCave = -1;    // a boss in this world...
static int       bossBackFloor;        // ...on this floor beat the clock (0 = none): dig the floor before it, ring the gong to retry
static bool      bossKnock3;           // 3D: put the miner in front of the floor they were knocked back to
static int       bossTimeUpFx;         // frames left of the "TIME'S UP!" banner
static int       gongRingAge = 999;    // frames since the Boss Gong was rung
static bool      bossActive;           // the current floor is a boss that's still standing
static bool      bossRedig;            // re-digging the last floor: the boss only shows up the first time
static int       bossType;             // ore the boss is made of
static long long bossHp, bossMaxHp;    // in tenths, like block health
static int       bossFlash;            // frames of hit shake/flash left
static long long bossPayout;           // cash from the last boss (shown on the cleared screen)
static int       statBosses;           // bosses defeated
static bool isBossFloor(int f) { return f % BOSS_EVERY == 0; }
static int  bossHpMult(void)    { return floorNum >= maxFloor() ? BOSS_FINAL_MULT : 1; }
// Boss health in "blocks of its ore": the world's mechanic tunes it so a steady player needs about as long as in V1.3.0
static long long bossHpBlocks(void) { return (long long)BOSS_HP_BLOCKS * bossHpMult() * bmHpPct(curCave) / 100; }
static void setupBossFloor(void);
// Knocked back by a boss and still on the floor before it: the gong is out, A after a clear digs it again
static bool bossRetryReady(void) {
    return bossBackFloor > 0 && curCave == bossBackCave && floorNum == bossBackFloor - 1 && !bossActive;
}
static void bossClockStart(void);
static void questRefresh(void);
static void questEvent(int kind, int ore, long long amount);
// (chase #51, V1.4.0: fishing, crits, chests, potions, bosses and co-op floors joined the board;
//  new kinds go at the end, the save file stores the number)
enum { Q_ORE, Q_BLOCKS, Q_FLOORS, Q_EARN, Q_FISH, Q_CRITS, Q_CHESTS, Q_POTIONS, Q_BOSS, Q_COOP,
       Q_MECH, Q_GOLDEN, Q_DRIP, Q_PETLVL, Q_GEMS, NUM_QKINDS };
#define NUM_DAILY         3     // quests[0..2]: today's quests
#define QUEST_BIG         3     // quests[3]: the Big Job, one large quest a week (Monday to Sunday)
#define NUM_QUESTS        4
#define QUEST_ORE_FLOORS  3     // "mine N <ore>" asks for about this many floors' worth of it
#define QUEST_CASH_FLOORS 2     // cash rewards are worth about this many floors of ore
#define BIG_ORE_FLOORS    12    // the Big Job's versions of the two above
#define BIG_CASH_FLOORS   10
typedef struct {
    int kind, ore;              // ore: for Q_ORE
    long long goal, prog;
    long long cash;             // cash reward, or 0
    int recipe;                 // ...or ingredients for one of RECIPES[] (-1 = none)
    int shards;                 // Star Shards on top (the Big Job)
    bool claimed;
} Quest;
static Quest quests[NUM_QUESTS];
static long long questCash(const Quest* q);    // q->cash + Bounty Hunter (below the upgrades)
static long long questDay = -1;        // day number the daily quests belong to
static long long bigWeek = -1;         // week number the Big Job belongs to
static bool questToldDone[NUM_QUESTS]; // "quest complete" toast already shown

// ---- Floor layouts + the next floor's preview (3D: the cave face past this floor shows it) ----
// A floor's blocks come from its own seed, so the next floor can be rolled ahead of time:
// the cave face behind the current floor shows its first layer as real ore, and when you
// get there it is exactly that floor. In co-op the host sends the seed with the floor.
static u32  floorRng;
static u32  rngNext(void) { floorRng ^= floorRng << 13; floorRng ^= floorRng >> 17; floorRng ^= floorRng << 5; return floorRng; }
static u32  newSeed(void) { u32 v = ((u32)rand() << 16) ^ (u32)rand() ^ (u32)frameCount * 2654435761u; return v ? v : 0x9E3779B9u; }
static u32  nextSeed;                  // seed of the next floor
static int  nextCave = -1, nextFloorN = -1;   // which floor nextGrid is (-1 = none: last floor of the world)
static int  nextGrid[ROWS][COLS];
static bool nextGolden;
static int  nextGoldenOre, nextBossType;

// Rolls floor f of the current world from a seed: the ores, a golden floor now and then, the cave pockets
static void rollFloor(int f, u32 seed, int out[ROWS][COLS], bool* golden, int* gOre) {
    floorRng = seed ? seed : 1u;
    const int R = c3FloorRows(curCave, f);           // 6-8 long = 24-32 rows (chase #63): rows past it are rock
    int lp[NUM_TYPES], ln = 0;
    long long weight[NUM_TYPES], totalW = 0;
    for (int t = STONE; t < NUM_TYPES; t++)
        if (orePct(t, f) > 0) { lp[ln++] = t; weight[t] = (long long)BLOCKS[t].weight * orePct(t, f); totalW += weight[t]; }
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int pick = ln > 0 ? lp[0] : STONE;
            if (totalW > 0) {
                long long roll = (long long)(rngNext() % (u32)totalW);
                for (int i = 0; i < ln; i++) {
                    roll -= weight[lp[i]];
                    if (roll < 0) { pick = lp[i]; break; }
                }
            }
            out[y][x] = y < R ? pick : EMPTY;
        }

    // Golden floor: once in a while every block is one of the floor's priciest ores
    *golden = false;
    if (ln > 0 && !isBossFloor(f) &&
        (forceGolden || (f >= GOLDEN_MIN_FLOOR && rngNext() % 1000 < (u32)(GOLDEN_FLOOR_PERMILLE * R / STD_ROWS)))) {
        int top[3] = { -1, -1, -1 };                   // the 3 priciest ores here
        for (int i = 0; i < ln; i++) {
            int t = lp[i];
            for (int k = 0; k < 3; k++)
                if (top[k] < 0 || BLOCKS[t].value > BLOCKS[top[k]].value) {
                    for (int j = 2; j > k; j--) top[j] = top[j - 1];
                    top[k] = t;
                    break;
                }
        }
        int r = (int)(rngNext() % 100), k = r < 50 ? 0 : r < 80 ? 1 : 2;   // usually the priciest
        while (k > 0 && top[k] < 0) k--;
        *gOre = top[k];
        *golden = true;
        for (int yy = 0; yy < R; yy++)
            for (int xx = 0; xx < COLS; xx++) out[yy][xx] = *gOre;
    }

    // Carve a few small cave pockets with a random walk
    int x = (int)(rngNext() % COLS), y = (int)(rngNext() % R);
    int carved = 0;
    for (int steps = 0; carved < OPEN_CELLS && steps < 5000; steps++) {
        if (out[y][x] != EMPTY) { out[y][x] = EMPTY; carved++; }
        switch (rngNext() % 4) {
            case 0:  if (x > 0)        x--; break;
            case 1:  if (x < COLS - 1) x++; break;
            case 2:  if (y > 0)        y--; break;
            default: if (y < R - 1)    y++; break;
        }
    }
}

// Rolls the floor after the current one from nextSeed (nothing after a world's last floor)
static void rollNext(void) {
    if (floorNum >= maxFloor()) { nextFloorN = -1; return; }
    nextCave = curCave;
    nextFloorN = floorNum + 1;
    rollFloor(nextFloorN, nextSeed, nextGrid, &nextGolden, &nextGoldenOre);
    nextBossType = -1;                                 // a boss floor: the same ore setupBossFloor picks
    for (int t = STONE; t < NUM_TYPES; t++)
        if (orePct(t, nextFloorN) > 0 && (nextBossType < 0 || BLOCKS[t].value > BLOCKS[nextBossType].value)) nextBossType = t;
}
static bool nextReady(void) { return nextCave == curCave && nextFloorN == floorNum + 1; }

static void generateFloor(void) {
    lagMark(LAG_M_FLOOR);
    buildPool();

    if (nextCave == curCave && nextFloorN == floorNum && !forceGolden) {   // the floor you saw coming
        memcpy(grid, nextGrid, sizeof grid);
        goldenFloor = nextGolden;
        goldenOre = nextGoldenOre;
    } else {
        rollFloor(floorNum, newSeed(), grid, &goldenFloor, &goldenOre);
    }
    if (!nextReady()) { nextSeed = newSeed(); rollNext(); }   // (digging a floor again keeps the same next floor)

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
    setupBossFloor();                 // every 25th floor: one giant ore instead (no chest)

    floorCleared = false;
    clearTimer = 0;
    holdTimer = 0;
    coopOnFloorGenerated();           // co-op: host shares the floor, guest asks for the host's
}

// ===================================================================
//  Saving / loading
//
//  Save slots (saveslots.c): every save path below is the active slot's
//  file in sdmc:/3ds/MinersHaven3D/, picked on the title screen.
#undef  SAVE_PATH
#define SAVE_PATH saveSlotPath()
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
// The numbers (over a thousand a save, about once a second while you mine) are written by hand:
// printf took long enough to drop a frame every time
static void putText(const char* s) {
    if (saveOverflow) return;
    int n = (int)strlen(s);
    if (saveLen + n >= SAVE_BUF - 64) { saveOverflow = true; return; }
    memcpy(saveBuf + saveLen, s, n + 1);
    saveLen += n;
}
static void putNum(long long v) {
    char b[24];
    int at = sizeof b - 1;
    b[at] = '\0';
    unsigned long long u = v < 0 ? 0ULL - (unsigned long long)v : (unsigned long long)v;
    while (u > 0xFFFFFFFFu) { b[--at] = (char)('0' + u % 10); u /= 10; }
    u32 w = (u32)u;                       // (64-bit division is slow on the 3DS)
    do { b[--at] = (char)('0' + w % 10); w /= 10; } while (w);
    if (v < 0) b[--at] = '-';
    putText(b + at);
}
static void putInt(const char* key, long long v) { putText(key); putText("="); putNum(v); putText("\n"); }
static void putNamed(const char* group, const char* name, long long v) { putText(group); putText("."); putInt(name, v); }
static void putRow(const char* group, int row, const int* vals, int n) {
    putText(group); putText("."); putNum(row); putText("=");
    for (int i = 0; i < n; i++) { if (i) putText(","); putNum(vals[i]); }
    putText("\n");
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
    return fclose(f) == 0 && n == len;              // a full SD card often only shows when the file is closed
}

// Fills saveBuf with the save text (fast, no SD card access)
// ---- The Trophy Walk (V1.7, idea 7; Y at the Hall of Fame): eight pedestals in trophy3d.c ----
// Every trophy stands on one pedestal at most: placing it somewhere else moves it.
static int trophyKind[TROPHY_SLOTS] = { -1, -1, -1, -1, -1, -1, -1, -1 };   // TROPHY_* (-1 = empty)
static int trophyIdx[TROPHY_SLOTS];             // world / FISH[] / PICKS[] / PETS[] index
static int trophyCount(int kind) {
    static const int N[NUM_TROPHY_KINDS] = { NUM_CAVES, NUM_CAVES, FISH_SPECIES, NUM_PICKS, NUM_PETS };
    return kind < 0 || kind >= NUM_TROPHY_KINDS ? 0 : N[kind];
}
static bool trophyEarned(int kind, int idx) {
    if (idx < 0 || idx >= trophyCount(kind)) return false;
    switch (kind) {
    case TROPHY_BOSS: case TROPHY_KEY: return worldKey[idx] != KEY_NONE;       // that world's final boss is beaten
    case TROPHY_DRIP: return dripCaught[idx] > 0;
    case TROPHY_TOOL: return pickOwned[idx];
    case TROPHY_PET:  return petOwned[idx] && petLevel(idx) >= PET_MAX_LEVEL;
    }
    return false;
}
static int trophyAt(int kind, int idx) {        // the pedestal it stands on, -1 = none
    for (int i = 0; i < TROPHY_SLOTS; i++) if (trophyKind[i] == kind && trophyIdx[i] == idx) return i;
    return -1;
}

// Co-op guest: your miner is saved on the host's 3DS (coopsave.h), and nothing on this one. The save text
// leaves out what belongs to the host's save: the floor, its boss and the Boss Gong.
static bool guestGame;
static bool bossBeatenHere(void) { return isBossFloor(floorNum) && !bossActive; }

static bool buildSave(void) {
    caveFloor[curCave] = floorNum;
    saveLen = 0;
    saveOverflow = false;
    putLine("%s\n", SAVE_HEADER);

    putInt("floorNum", floorNum);
    putLine("curCave=%s\n", CAVES[curCave].name);
    putInt("money", money);
    putInt("savedAt", (long long)time(NULL));   // for idle money when you come back
    putInt("clockBack", clockBack);
    putInt("rebirths", rebirths);
    putInt("rebirthUnlocked", rebirthUnlocked);
    putInt("cavesPortalCheat", cavesPortalCheat);
    putInt("cavesAllCheat", cavesAllCheat);
    putInt("playerX", (int)playerX);
    putInt("townArea", townArea);
    {   // 3D beta: where you stand, which way you look (inside a room: the spot outside it)
        float sx = c3p.x, sz = c3p.z, syaw = c3p.yaw;
        c3OutsidePos(&sx, &sz, &syaw);
        putInt("p3.x", (long long)(sx * 100));
        putInt("p3.z", (long long)(sz * 100));
        putInt("p3.yaw", (long long)(syaw * 1000));
    }
    putInt("shopIntro", shopIntroSeen ? 1 : 0);
    putInt("shopIntroW", shopIntroWorlds);
    putInt("petIntro", petIntroSeen ? 1 : 0);
    putInt("gemIntro", gemIntroSeen ? 1 : 0);
    putInt("gemTip", gemTipSeen ? 1 : 0);
    putInt("fish.caught", statFish);
    putInt("fish.lure", fishLure);
    putInt("fish.rewards", fishRewards);
    for (int i = 0; i < FISH_SPECIES; i++) if (fishCaught[i]) putNamed("fishlog", fishName(i), fishCaught[i]);
    putInt("fish.drip", statDrip);
    putInt("fish.driprewards", dripRewards);
    for (int i = 0; i < FISH_SPECIES; i++) if (dripCaught[i]) putNamed("driplog", fishName(i), dripCaught[i]);
    putInt("merchant.night", merchantNight);
    putInt("merchant.bought", merchantBought);
    putInt("merchant.bait", bossBait);        // V1.7: Boss Bait charges survive nights and saves
    putInt("fish.charm", dripCharm);
    for (int c = 0; c < NUM_CAVES; c++) {
        putNamed("caveFloor", CAVES[c].name, caveFloor[c]);
        putNamed("deepest", CAVES[c].name, deepest[c]);
        if (worldKey[c]) putNamed("key", CAVES[c].name, worldKey[c]);
    }
    for (int t = STONE; t < NUM_TYPES; t++) {
        int have = inventory[t] + gemHeldOre(t);                    // (the ore on the Gem Cutter's wheel is still yours)
        if (have)         putNamed("inv", BLOCKS[t].name, have);
        if (gemsCut[t])   putNamed("gem", BLOCKS[t].name, gemsCut[t]);
        if (gemTry[t])    putNamed("gemTry", BLOCKS[t].name, gemTry[t]);
        if (cartRule[t])  putNamed("cartOre", BLOCKS[t].name, cartRule[t]);
        if (oreMined[t])  putNamed("mined", BLOCKS[t].name, oreMined[t]);
    }
    for (int u = 0; u < NUM_UPGRADES; u++) putNamed("up", UPGRADES[u].name, upgradeLevel[u]);
    for (int u = 0; u < NUM_UPGRADES; u++) if (upEver[u]) putNamed("upEver", UPGRADES[u].name, 1);
    for (int p = 0; p < NUM_POTIONS; p++)  putNamed("potion", RECIPES[p].name, potions[p]);
    for (int k = 0; k < NUM_PKINDS; k++) {
        putNamed("potMult", KIND_NAMES[k], potMult[k]);
        putNamed("potFrames", KIND_NAMES[k], potFrames[k]);
    }

    putLine("pickaxe=%s\n", PICKS[pickTier].name);                  // the tool in hand (older builds read only this)
    for (int i = 1; i < NUM_PICKS; i++) if (pickOwned[i]) putNamed("pick", PICKS[i].name, 1);
    for (int i = 0; i < NUM_PETS; i++) if (petOwned[i]) putNamed("pet", PETS[i].name, 1);
    putLine("petActive=%s\n", petActive >= 0 ? PETS[petActive].name : "none");
    putLine("petActive2=%s\n", petActive2 >= 0 ? PETS[petActive2].name : "none");
    putInt("petSlot2", petSlot2 ? 1 : 0);
    putInt("petMode", petMode);
    for (int i = 0; i < NUM_PETS; i++) if (petXp[i]) putNamed("petxp", PETS[i].name, petXp[i]);
    if (!guestGame) putInt("chestX", chestX);
    putInt("chestY", chestY);
    putLine("chestRarity=%s\n", CHEST_RARITY[chestRarity].name);
    for (int i = 0; i < NUM_ACH; i++) if (achDone[i]) putNamed("ach", ACHS[i].id, 1);

    int shelf[TROPHY_SLOTS * 2];                        // the Trophy Walk: one row of kind, index pairs
    for (int i = 0; i < TROPHY_SLOTS; i++) { shelf[i * 2] = trophyKind[i]; shelf[i * 2 + 1] = trophyIdx[i]; }
    putRow("shelf", 0, shelf, TROPHY_SLOTS * 2);

    putInt("stat.blocks", statBlocks);
    putInt("stat.earned", statEarned);
    putInt("stat.crits", statCrits);
    putInt("stat.petBlocks", statPetBlocks);
    putInt("stat.potions", statPotions);
    putInt("stat.gems", statGems);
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
    for (int i = 0; i < NUM_PETS; i++) if (accSel[i] > ACC_NONE) putNamed("acc", PETS[i].name, accSel[i]);
    putInt("accseen", accSeen);
    putInt("stat.runTimed", runTimed);
    putInt("stat.bosses", statBosses);
    putInt("mod.run", runMod);
    putInt("mod.shards", starShards);
    putInt("mod.offerRb", modOfferRb);
    for (int i = 0; i < NUM_MODS; i++) { char k[24]; snprintf(k, sizeof k, "mod.lvl.%d", i); putInt(k, modLevel[i]); }
    for (int i = 0; i < MOD_OFFER; i++) { char k[24]; snprintf(k, sizeof k, "mod.offer.%d", i); putInt(k, modOffers[i]); }
    putInt("stat.golden", statGolden);
    for (int m = 0; m < BM_NUM; m++) { char k[24]; snprintf(k, sizeof k, "stat.mech%d", m); putInt(k, statMech[m]); }
    putInt("stat.quests", statQuests);
    putInt("stat.bigJobs", statBigJobs);
    putInt("stat.coopFloors", statCoopFloors);
    putInt("stat.trades", statTrades);
    putInt("cartOn", cartOn);
    putInt("depthAuto", depthAuto);
    if (goldenFloor && !guestGame) putLine("goldenOre=%s\n", BLOCKS[goldenOre].name);

    // Boss on the current floor (only while it's standing)
    if (!guestGame && bossBeatenHere()) putInt("floor.redig", 1);   // its boss is beaten: it doesn't come back when you load
    if (bossActive && !guestGame) {
        putLine("boss.type=%s\n", BLOCKS[bossType].name);
        long long cs = coopScale();          // co-op: save solo health (the scale goes back on when co-op starts)
        putInt("boss.hp", bossHp > 0 && bossHp / cs < 1 ? 1 : bossHp / cs);
        putInt("boss.max", bossMaxHp / cs < 1 ? 1 : bossMaxHp / cs);
        putInt("boss.clock", bossClock);     // frames left (it waits again after loading)
    }
    if (bossBackFloor > 0 && !guestGame) {   // knocked back by a boss: the gong stays out
        putInt("bossBack.cave", bossBackCave);
        putInt("bossBack.floor", bossBackFloor);
    }
    // The Quest Board: three daily quests + the Big Job
    putInt("quest.day", questDay);
    putInt("quest.week", bigWeek);
    for (int i = 0; i < NUM_QUESTS; i++) {
        char k[24];
        snprintf(k, sizeof(k), "quest%d.kind", i);   putInt(k, quests[i].kind);
        snprintf(k, sizeof(k), "quest%d.ore", i);    putLine("%s=%s\n", k, quests[i].ore >= 0 ? BLOCKS[quests[i].ore].name : "none");
        snprintf(k, sizeof(k), "quest%d.goal", i);   putInt(k, quests[i].goal);
        snprintf(k, sizeof(k), "quest%d.prog", i);   putInt(k, quests[i].prog);
        snprintf(k, sizeof(k), "quest%d.cash", i);   putInt(k, quests[i].cash);
        snprintf(k, sizeof(k), "quest%d.recipe", i); putLine("%s=%s\n", k, quests[i].recipe >= 0 ? RECIPES[quests[i].recipe].name : "none");
        snprintf(k, sizeof(k), "quest%d.shards", i); putInt(k, quests[i].shards);
        snprintf(k, sizeof(k), "quest%d.claimed", i); putInt(k, quests[i].claimed);
    }

    if (guestGame) goto done;                      // the floor is in the host's own save
    // The floor you're on (thrown away and re-dug if the ore list changes)
    putInt("numTypes", NUM_TYPES);
    putInt("gridRows", ROWS);                      // 32 since floors got 6-8 long (chase #63)
    for (int y = 0; y < ROWS; y++) putRow("grid", y, grid[y], COLS);
    int hpScale = coopScale();            // co-op: save solo health, or it scales up again on the next co-op start
    for (int y = 0; y < ROWS; y++) {
        int row[COLS];
        for (int x = 0; x < COLS; x++) row[x] = hp[y][x] > 0 && hp[y][x] / hpScale < 1 ? 1 : hp[y][x] / hpScale;
        putRow("hp", y, row, COLS);
    }
    for (int y = 0; y < ROWS; y++) {
        int row[COLS];
        for (int x = 0; x < COLS; x++) row[x] = maxHp[y][x] > 0 && maxHp[y][x] / hpScale < 1 ? 1 : maxHp[y][x] / hpScale;
        putRow("maxHp", y, row, COLS);
    }

done:
    if (saveOverflow) return false;
    putChecksum();
    return !saveOverflow;
}

// Writes finished save text to the SD card. This is the slow part
// (tens to hundreds of ms), so during play it runs on a background thread.
static bool writeSaveFile(const char* path, const char* data, int len) {
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", path, SAVE_TMP_SUFFIX);
    if (!writeFile(tmp, data, len)) return false;
    remove(path);
    if (rename(tmp, path) != 0) return false;   // if this fails the .tmp copy is still loadable
    return true;
}

// ---- Background saving. Anything that sets saveDirty gets saved within
//      about a second without freezing the game: the text is built here
//      (quick), copied, and a worker thread writes it while you keep playing.
//      Rapid changes (spam-buying upgrades) are bundled into one write.
#define SAVE_MIN_GAP 60                   // frames between background saves

static char           saveOut[SAVE_BUF];  // the copy the worker is writing
static int            saveOutLen;
static char           saveOutPath[140];  // where it goes: your save, or a co-op guest's next to it
static volatile bool  saveBusy;           // worker is writing saveOut
static volatile bool  saveQuit;
static volatile bool  saveFailed;         // the last write didn't work (SD card full, locked or taken out)
static bool           savePending;
static int            saveCooldown;
static LightEvent     saveEvent;
static Thread         saveThread;

static void saveWorker(void* arg) {
    (void)arg;
    for (;;) {
        LightEvent_Wait(&saveEvent);
        if (saveBusy) { saveFailed = !writeSaveFile(saveOutPath, saveOut, saveOutLen); saveBusy = false; }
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
    if (guestGame) return true;            // (the host has it: coop.c sent it)
    return buildSave() && writeSaveFile(SAVE_PATH, saveBuf, saveLen);
}

static void saveInBackground(const char* path, const char* text, int len) {   // (only while !saveBusy)
    if (!saveThread) { saveFailed = !writeSaveFile(path, text, len); return; }  // no thread: write it now
    memcpy(saveOut, text, len);
    saveOutLen = len;
    snprintf(saveOutPath, sizeof saveOutPath, "%s", path);
    lagMark(LAG_M_SAVE);
    saveBusy = true;
    LightEvent_Signal(&saveEvent);
}

// Call once per frame: starts a background save when something changed
static void saveTick(void) {
    static bool told;                     // said once, until a save works again
    if (!saveBusy && saveFailed != told) {
        told = saveFailed;
        if (told) { setToast("Couldn't save! Is the SD card full or locked?"); playSfx(SFX_DENY); }
    }
    if (saveDirty) { savePending = true; saveDirty = false; }
    if (guestGame) {                      // co-op guest: the text goes to the host
        if (savePending && coopActive() && coopSaveCanSend() && buildSave()) { savePending = false; coopSaveSend(saveBuf, saveLen); }
        return;
    }
    if (saveCooldown > 0) saveCooldown--;
    if (!savePending || saveCooldown > 0 || saveBusy) return;
    savePending = false;
    saveCooldown = SAVE_MIN_GAP;
    if (buildSave()) saveInBackground(SAVE_PATH, saveBuf, saveLen);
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
    int potions[6];                    // the v4.2 file's own sizes: never grow them with the game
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
static bool g3Old = true;                     // g3 (what the 3D world reads) isn't about this save yet: fill3d() first
static void applySave(void) {
    g3Old = true;
    wxFrames = wxGap = 0;                     // the weather isn't saved: a loaded game starts under a clear sky
    earnHistN = 0; saleBoostExtra = 0;        // nor what the last game earned per minute (it sets fish cash and Merchant prices)
    nextCave = nextFloorN = -1;               // nor is the next floor's preview: it belonged to the last game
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
        floorBannered[c] = caveFloor[c];          // the floor you saved on was already announced
        worldKey[c] = (u8)clampLL(getNamed("key", CAVES[c].name, KEY_NONE), KEY_NONE, KEY_USED);
    }
    floorNum = (int)clampLL(getInt("floorNum", 1), CAVES[curCave].minFloor, CAVES[curCave].maxFloor);
    caveFloor[curCave] = floorNum;
    money = clampLL(getInt("money", 0), 0, MONEY_CAP);
    savedAt = getInt("savedAt", 0);
    clockBack = getInt("clockBack", 0) != 0;
    rebirths = (int)clampLL(getInt("rebirths", 0), 0, 1000);
    rebirthUnlocked = getInt("rebirthUnlocked", 0) != 0;
    cavesPortalCheat = getInt("cavesPortalCheat", 0) != 0;
    cavesAllCheat = getInt("cavesAllCheat", 0) != 0;
    playerX = (float)clampLL(getInt("playerX", 200), 8, 392);
    townArea = (int)clampLL(getInt("townArea", 0), 0, 2);
    c3p.x = clampLL(getInt("p3.x", 0), -4000, 6000) / 100.0f;      // 3D beta (default: the plaza)
    c3p.z = clampLL(getInt("p3.z", 2200), -300000, 6000) / 100.0f;   // floor 300 is about z -2100
    c3p.yaw = clampLL(getInt("p3.yaw", 0), -3142, 3142) / 1000.0f;
    c3p.thirdPerson = gSettings.thirdPerson;          // camera view lives in Settings (settings.cfg)
    c3p.y = 0.0f; c3p.vy = 0.0f; c3p.pitch = -0.08f; c3p.ground = true; c3p.riding = false;
    c3ForgetRoom();                                                 // a loaded game starts outside
    shopIntroSeen = getInt("shopIntro", 0) != 0;
    shopIntroWorlds = (int)getInt("shopIntroW", 0) & 0x1e;
    petIntroSeen = getInt("petIntro", 0) != 0;
    gemIntroSeen = getInt("gemIntro", 0) != 0;
    gemTipSeen = getInt("gemTip", 0) != 0;
    statFish = (int)clampLL(getInt("fish.caught", 0), 0, 2000000000);
    fishLure = (int)clampLL(getInt("fish.lure", 0), 0, 100000);
    dripCharm = (int)clampLL(getInt("fish.charm", 0), 0, 1000);
    fishRewards = (int)clampLL(getInt("fish.rewards", 0), 0, 127);   // FL_* + one bit per world's own fish
    for (int i = 0; i < FISH_SPECIES; i++) fishCaught[i] = (int)clampLL(getNamed("fishlog", fishName(i), 0), 0, 2000000000);
    statDrip = (int)clampLL(getInt("fish.drip", 0), 0, 2000000000);
    dripRewards = (int)clampLL(getInt("fish.driprewards", 0), 0, 7);
    for (int i = 0; i < FISH_SPECIES; i++) dripCaught[i] = (int)clampLL(getNamed("driplog", fishName(i), 0), 0, 2000000000);
    merchantNight = (int)clampLL(getInt("merchant.night", -1), -1, 2000000000);
    merchantBought = (int)clampLL(getInt("merchant.bought", 0), 0, 0xffff);
    bossBait        = (int)clampLL(getInt("merchant.bait", 0), 0, 3);   // V1.7: Boss Bait charges (old saves: 0)
    petTopX = playerX - 18.0f;

    gemCutStop(false);                                              // whatever was on the wheel belonged to the other game
    for (int t = 0; t < NUM_TYPES; t++) {
        inventory[t] = t == EMPTY ? 0 : (int)clampLL(getNamed("inv", BLOCKS[t].name, 0), 0, 1000000);
        gemsCut[t]   = t == EMPTY ? 0 : (int)clampLL(getNamed("gem", BLOCKS[t].name, 0), 0, 999);
        gemTry[t]    = t == EMPTY ? 0 : (int)clampLL(getNamed("gemTry", BLOCKS[t].name, 0), 0, GEM_SURE - 1);
        cartRule[t]  = t == EMPTY ? CART_AUTO : (u8)clampLL(getNamed("cartOre", BLOCKS[t].name, CART_AUTO), CART_AUTO, CART_KEEP);
        oreMined[t]  = t == EMPTY ? 0 : (int)clampLL(getNamed("mined", BLOCKS[t].name, 0), 0, 2000000000);
    }
    for (int u = 0; u < NUM_UPGRADES; u++) {
        upgradeLevel[u] = (int)clampLL(getNamed("up", UPGRADES[u].name, 0), 0, upgradeMax(u));
        upEver[u] = getNamed("upEver", UPGRADES[u].name, 0) != 0 || upgradeLevel[u] > 0;
    }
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
        potFrames[k] = (int)clampLL(getNamed("potFrames", KIND_NAMES[k], 0), 0, POTION_MAX_FRAMES * 4);   // room for Long Brew + Brewmaster
    }

    const char* pk = getStr("pickaxe");
    int heldOld = 0;                                   // saves from before the per-world sets: every tier up to the one in hand
    for (int i = 0; i < NUM_PICKS; i++) if (pk && strcmp(pk, PICKS[i].name) == 0) heldOld = i;
    bool anyNamed = false;
    for (int i = 1; i < NUM_PICKS; i++) { pickOwned[i] = getNamed("pick", PICKS[i].name, 0) != 0; anyNamed |= pickOwned[i]; }
    if (!anyNamed) for (int i = 1; i <= heldOld; i++) pickOwned[i] = true;   // old 7 tiers -> the same tools (+ Voidsteel)
    pickRefresh();
    const char* pa = getStr("petActive");
    petActive = -1;
    for (int i = 0; i < NUM_PETS; i++) {
        petOwned[i] = getNamed("pet", PETS[i].name, 0) != 0;
        if (petOwned[i] && pa && strcmp(pa, PETS[i].name) == 0) petActive = i;
    }
    petSlot2 = getInt("petSlot2", 0) != 0;
    petMode = getInt("petMode", PET_MODE_MINING) == PET_MODE_FOLLOWING ? PET_MODE_FOLLOWING : PET_MODE_MINING;
    for (int i = 0; i < NUM_PETS; i++)
        petXp[i] = (int)clampLL(getNamed("petxp", PETS[i].name, 0), 0, petXpFor(PET_MAX_LEVEL));
    const char* pa2 = getStr("petActive2");
    petActive2 = -1;
    for (int i = 0; i < NUM_PETS; i++)
        if (petSlot2 && petOwned[i] && i != petActive && pa2 && strcmp(pa2, PETS[i].name) == 0) petActive2 = i;
    pet2TopX = playerX - 34.0f;
    for (int i = 0; i < NUM_ACH; i++) achShown[i] = achDone[i] = getNamed("ach", ACHS[i].id, 0) != 0;
    achBonusNow = -1;

    statBlocks        = clampLL(getInt("stat.blocks", 0), 0, 1LL << 60);
    statEarned        = clampLL(getInt("stat.earned", 0), 0, 1LL << 60);
    statCrits         = clampLL(getInt("stat.crits", 0), 0, 1LL << 60);
    statPetBlocks     = clampLL(getInt("stat.petBlocks", 0), 0, 1LL << 60);
    statPotions       = (int)clampLL(getInt("stat.potions", 0), 0, 2000000000);
    statGems          = (int)clampLL(getInt("stat.gems", 0), 0, 2000000000);
    statPicks         = (int)clampLL(getInt("stat.picks", 0), 0, 2000000000);
    statBestPick      = (int)clampLL(getInt("stat.bestPick", picksOwnedCount()), picksOwnedCount(), NUM_PICKS - 1);   // tools forged
    statFloors        = (int)clampLL(getInt("stat.floors", 0), 0, 2000000000);
    playFrames        = clampLL(getInt("stat.playFrames", 0), 0, 1LL << 60);
    runFrames         = clampLL(getInt("stat.runFrames", 0), 0, 1LL << 60);
    bestRebirthFrames = clampLL(getInt("stat.bestRebirth", 0), 0, 1LL << 60);
    runTimed          = getInt("stat.runTimed", 1) != 0;
    statBosses        = (int)clampLL(getInt("stat.bosses", 0), 0, 2000000000);
    runMod            = (int)clampLL(getInt("mod.run", -1), -1, NUM_MODS - 1);
    starShards        = (int)clampLL(getInt("mod.shards", 0), 0, 1000000);
    modOfferRb        = (int)clampLL(getInt("mod.offerRb", -1), -1, 2000000000);
    for (int i = 0; i < NUM_MODS; i++) { char k[24]; snprintf(k, sizeof k, "mod.lvl.%d", i); modLevel[i] = (int)clampLL(getInt(k, 1), 1, MOD_MAX_LVL); }
    for (int i = 0; i < MOD_OFFER; i++) { char k[24]; snprintf(k, sizeof k, "mod.offer.%d", i); modOffers[i] = (int)clampLL(getInt(k, i), 0, NUM_MODS - 1); }
    pendingMod = -1;
    for (int i = 0; i < NUM_LOOK_SLOTS; i++) {         // looks you no longer have fall back in looksTick()
        char k[24];
        snprintf(k, sizeof(k), "look.%d", i);
        lookSel[i] = (int)clampLL(getInt(k, 0), 0, LOOK_N[i] - 1);
        wardBrowse[i] = lookSel[i];
        snprintf(k, sizeof(k), "lookSeen.%d", i);
        lookSeen[i] = (u32)clampLL(getInt(k, 0), 0, 0xFFFFFFFFLL);
    }
    // what your pets wear
    for (int i = 0; i < NUM_PETS; i++) accSel[i] = ACC_NONE;
    for (int i = 0; i < NUM_PETS; i++) {
        long long v = getNamed("acc", PETS[i].name, -1);
        accSel[i] = (v >= 0) ? (int)clampLL(v, ACC_NONE, ACC_N - 1) : ACC_NONE;
    }
    accSeen = (u32)clampLL(getInt("accseen", 0), 0, 0xFFFFFFFFLL);
    statGolden        = (int)clampLL(getInt("stat.golden", 0), 0, 2000000000);
    for (int m = 0; m < BM_NUM; m++) { char k[24]; snprintf(k, sizeof k, "stat.mech%d", m); statMech[m] = clampLL(getInt(k, 0), 0, 2000000000); }
    statQuests        = (int)clampLL(getInt("stat.quests", 0), 0, 2000000000);
    statBigJobs       = (int)clampLL(getInt("stat.bigJobs", 0), 0, 2000000000);
    statCoopFloors    = (int)clampLL(getInt("stat.coopFloors", 0), 0, 2000000000);
    statTrades        = (int)clampLL(getInt("stat.trades", 0), 0, 2000000000);
    cartOn            = getInt("cartOn", 1) != 0;
    depthAuto         = getInt("depthAuto", 1) != 0;

    questDay = getInt("quest.day", -1);
    bigWeek  = getInt("quest.week", -1);
    for (int i = 0; i < NUM_QUESTS; i++) {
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
        snprintf(k, sizeof(k), "quest%d.shards", i); q->shards = (int)clampLL(getInt(k, 0), 0, 1000);
        if (q->kind == Q_ORE && q->ore < 0) { if (i == QUEST_BIG) bigWeek = -1; else questDay = -1; }   // broken entry: roll new quests
        questToldDone[i] = q->prog >= q->goal;
    }

    // The current floor, if it's still valid for this version's ore list
    bool ok = getInt("numTypes", -1) == NUM_TYPES && getInt("gridRows", 16) == ROWS;
    for (int y = 0; y < ROWS && ok; y++)
        ok = getRow("grid", y, grid[y], COLS) && getRow("hp", y, hp[y], COLS) && getRow("maxHp", y, maxHp[y], COLS);
    for (int y = 0; y < ROWS && ok; y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] < 0 || grid[y][x] >= NUM_TYPES || (y >= floorRows() && grid[y][x] != EMPTY)) ok = false;
    bool redig = getInt("floor.redig", 0) != 0;        // a boss floor whose boss is beaten already
    if (!ok) { bossRedig = redig; generateFloor(); bossRedig = false; }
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
        if (isBossFloor(floorNum) && anyLeft && !redig) {
            const char* bt = getStr("boss.type");
            bossType = -1;
            for (int t = STONE; t < NUM_TYPES; t++) if (bt && strcmp(bt, BLOCKS[t].name) == 0) bossType = t;
            bossMaxHp = getInt("boss.max", 0);
            bossHp = clampLL(getInt("boss.hp", 0), 0, bossMaxHp);
            bossClock = (int)clampLL(getInt("boss.clock", BOSS_TIME_SECS * 60), 5 * 60, BOSS_TIME_SECS * 60);
            if (bossType >= 0 && bossHp > 0 && grid[BOSS_Y0][BOSS_X0] == bossType) { bossActive = true; bmStart(curCave, floorNum); }
            else generateFloor();
        } else if (!isBossFloor(floorNum) && getInt("boss.max", 0) > 0) {
            generateFloor();
        }
    }
    // the Trophy Walk (no row = empty pedestals; anything not earned in this save stays off them)
    for (int i = 0; i < TROPHY_SLOTS; i++) { trophyKind[i] = TROPHY_NONE; trophyIdx[i] = -1; }
    int shelf[TROPHY_SLOTS * 2];
    if (getRow("shelf", 0, shelf, TROPHY_SLOTS * 2))
        for (int i = 0; i < TROPHY_SLOTS; i++) {
            int k = shelf[i * 2], x = shelf[i * 2 + 1];
            if (trophyEarned(k, x) && trophyAt(k, x) < 0) { trophyKind[i] = k; trophyIdx[i] = x; }
        }

    // A boss knocked you back: the gong waits in front of the floor before it (the clock waits until you walk up)
    bossBackCave = (int)getInt("bossBack.cave", -1);
    bossBackFloor = (int)clampLL(getInt("bossBack.floor", 0), 0, 1000000);
    bossClockOn = false;
    bossTimeUpFx = 0;
    bossKnock3 = false;
}

// Idle money: IDLE_PCT_PER_HOUR % of your money for every hour the game was
// off (whole minutes count), up to IDLE_MAX_HOURS. Shown as a toast on load.
static void grantIdleMoney(long long secsAway) {
    if (secsAway < -7200) { clockBack = true; saveDirty = true; return; }   // the clock was set back (2 h of slack: summer time)...
    if (secsAway < 600 || money <= 0) return;          // under 10 minutes: nothing
    if (clockBack) { clockBack = false; saveDirty = true; return; }         // ...so setting it forward again pays nothing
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

static void loadedGame(bool converted);
static bool loadGame(void) {
    char tmp[160];
    snprintf(tmp, sizeof(tmp), "%s%s", SAVE_PATH, SAVE_TMP_SUFFIX);
    bool converted = false;
    if (!readTextSave(SAVE_PATH) && !readTextSave(tmp)) {
        if (!convertOldSave(SAVE_PATH) && !convertOldSave(tmp)) return false;
        converted = true;
    }
    loadedGame(converted);
    return true;
}
static void loadedGame(bool converted) {     // saveBuf is read and parsed: it becomes the game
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
}

// Stats Board > X > Y: deletes the save file and starts a brand new game.
// Waits for any background save that's mid-write and cancels queued ones,
// so the old save can't be written back afterwards.
static void resetToNewGame(void);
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

    resetToNewGame();
    playSfx(SFX_PORTAL);
    setToast("Save wiped. Fresh start!");
}

// Every saved value back to its new-game default, with a fresh floor.
// Used by wipeSave() and before loading a save slot.
static void resetToNewGame(void) {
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

    petTX = -1;
    buildPool();
    menu = MENU_NONE;
    scene = SCENE_TOWN;
    invOpen = false;
    resetConfirm = false;
    jumpH = jumpV = 0.0f;
    hudClear();
}

static int lookPickCodeOf(int tier) { return -(2 + tier); }
// ---- Saves on the title screen (title.c draws the picker, saveslots.c owns
//      the files). One card per save in that list, most recent first.
static TitleSlot titleSlots[TITLE_MAX_SLOTS];
static int buildTitleSlots(int kind, TitleSlot* out) {
    static int ids[SAVE_LIST_MAX];
    static SlotSummary sums[SAVE_LIST_MAX];
    int n = saveList(kind, ids, sums, TITLE_MAX_SLOTS);
    for (int i = 0; i < n; i++) {
        const SlotSummary* ss = &sums[i];
        TitleSlot* T = &out[i];
        memset(T, 0, sizeof *T);
        T->id = ids[i];
        T->used = ss->used;
        T->damaged = ss->damaged;
        if (!ss->used || ss->damaged) continue;
        T->world = 0;
        for (int c = 0; c < NUM_CAVES; c++)
            if (strcmp(ss->cave, CAVES[c].name) == 0 || strcmp(ss->cave, CAVE_OLD_NAMES[c]) == 0) T->world = c;
        if (T->world > 4) T->world = 4;                 // title.c draws 5 worlds
        for (int k = 0; k < NUM_LOOK_SLOTS; k++)
            T->look[k] = ss->look[k] < LOOK_N[k] ? ss->look[k] : 0;
        int tool = 0;
        for (int k = 0; k < NUM_PICKS; k++) if (strcmp(ss->tool, PICKS[k].name) == 0) tool = k;
        T->look[3] = lookPickCodeOf(tool);
        T->pet = -1;
        for (int k = 0; k < NUM_PETS; k++) if (strcmp(ss->pet, PETS[k].name) == 0) T->pet = k;
        snprintf(T->name, sizeof T->name, "%s", CAVES[T->world].name);
        if (ss->rebirths > 0) snprintf(T->line1, sizeof T->line1, "Floor %d  -  Rebirth %d", ss->floor, ss->rebirths);
        else                  snprintf(T->line1, sizeof T->line1, "Floor %d  -  No rebirths yet", ss->floor);
        long long mins = ss->playFrames / 3600;
        snprintf(T->line2, sizeof T->line2, "$%s  -  %lldh %02lldm played", moneyStr(ss->money), mins / 60, mins % 60);
    }
    return n;
}
// Fills the title's picker with one list (selId: highlight it, 0 = New Game, -1 = keep the row)
static void refreshTitleSlots(int kind, int selId) {
    int n = buildTitleSlots(kind, titleSlots);
    titleSetSlots(titleSlots, n, selId);
}

// Loads the picked save. A new game (or a damaged save) starts fresh and is written right away;
// the damaged file is kept next to it as <id>.sav.bad, so it can still be looked at.
static void loadOrStart(void) {
    if (loadGame()) return;
    static const char* const END[2] = { "", SAVE_TMP_SUFFIX };
    for (int i = 0; i < 2; i++) {
        char from[160], bad[160];
        snprintf(from, sizeof from, "%s%s", SAVE_PATH, END[i]);
        snprintf(bad, sizeof bad, "%s.bad", SAVE_PATH);
        FILE* f = fopen(from, "rb");
        if (!f) continue;
        fclose(f);
        remove(bad);
        rename(from, bad);
        break;
    }
    saveDirty = true;
}

// The player picked a save (0 = a brand new one): load it, or start a new miner there
static void startSlot(int id) {
    saveWorkerWait();
    saveDirty = savePending = false;
    guestGame = false;
    saveSlotSelect(id);
    resetToNewGame();                 // nothing from the last save leaks into this one
    loadOrStart();
}

// Title screen: the player deleted or copied a save; do it and refresh the cards
static void doTitleSlotAction(void) {
    int a, b;
    int act = titleSlotAction(&a, &b);
    if (act == TSA_NONE) return;
    int kind = titlePickerCoop() ? SAVE_COOP : SAVE_SOLO;
    int sel = -1;
    bool ok = true;
    if (act == TSA_DELETE) { ok = saveSlotDelete(kind, a); titleNote(ok ? "Save deleted" : "Couldn't delete: SD card locked?", ok); }
    if (act == TSA_COPY) {
        int to = saveSlotCopy(kind, a);
        if (to > 0) sel = to; else ok = false;
        titleNote(ok ? "Save copied" : "Couldn't copy: SD card full?", ok);
    }
    if (!ok) playSfx(SFX_DENY);
    refreshTitleSlots(kind, sel);
}

// Co-op saves are their own list (coop/<id>.sav, never mixed with single-player):
// the picked one loads before the game opens for others, so the lobby already shows its world and floor
static void startCoopSave(int id) {
    saveWorkerWait();
    saveDirty = savePending = false;
    guestGame = false;
    saveSlotSelectCoop(id);
    resetToNewGame();
    loadOrStart();
}

// ---- Co-op guests' miners in the host's save (coopsave.h) ----
int mhcGuestRead(unsigned long long who, char* buf, int cap) {
    char path[140], from[160];
    if (!saveSlotGuestPath(who, path, sizeof path)) return 0;
    saveWorkerWait();
    for (int i = 0; i < 2; i++) {                 // the save, or the .tmp copy if it isn't whole
        snprintf(from, sizeof from, "%s%s", path, i ? SAVE_TMP_SUFFIX : "");
        FILE* f = fopen(from, "rb");
        if (!f) continue;
        int n = (int)fread(buf, 1, cap - 1, f);
        fclose(f);
        buf[n] = '\0';
        if (saveTextOk(buf, n)) return n;
        char bad[160];                            // damaged: they start fresh, and the file stays for a look
        snprintf(bad, sizeof bad, "%s.bad", path);
        remove(bad);
        rename(from, bad);
    }
    return 0;
}
bool mhcGuestStore(unsigned long long who, const char* text, int len, bool now) {
    char path[140];
    if (!saveSlotGuestPath(who, path, sizeof path)) return true;
    if (now) {
        saveWorkerWait();
        if (!writeSaveFile(path, text, len)) saveFailed = true;
        return true;
    }
    if (saveBusy) return false;
    saveInBackground(path, text, len);
    return true;
}
static bool guestArriving;                        // guest: the host's first floor isn't here yet
void mhcGuestStart(void) {
    saveWorkerWait();
    saveDirty = savePending = false;
    guestGame = guestArriving = true;
    saveSlotSelectNone();
    resetToNewGame();
}
bool mhcGuestApply(const char* text, int len) {
    if (!guestGame || len <= 0 || len >= SAVE_BUF) return false;
    memcpy(saveBuf, text, len);
    if (!parseSave(len)) return false;
    loadedGame(false);
    return true;
}
const char* mhcGuestText(int* len) {
    if (!guestGame || !buildSave()) return NULL;
    savePending = saveDirty = false;
    *len = saveLen;
    return saveBuf;
}

// The title screen (intro, Play / Co-op / Settings / Quit, save slots)
static void title3dStart(const TitleInfo* ti);   // below fill3d
static void openTitle(bool coopLobby) {
    static bool played;                      // the intro opens the game; coming back from a save goes straight to the title
    int n = buildTitleSlots(SAVE_SOLO, titleSlots);
    int last = saveSlotActive(), li = -1;
    for (int i = 0; i < n; i++) if (titleSlots[i].id == last) li = i;
    TitleInfo ti;
    memset(&ti, 0, sizeof ti);
    ti.look[3] = lookPickCodeOf(0);
    ti.pet = n > 0 ? -1 : 1;                 // (nobody has played yet: Haven's bat comes along)
    if (li >= 0 && titleSlots[li].used && !titleSlots[li].damaged) {
        ti.world = titleSlots[li].world;
        memcpy(ti.look, titleSlots[li].look, sizeof ti.look);
        ti.pet = titleSlots[li].pet;
        snprintf(ti.line, sizeof ti.line, "Last played: Save %d - %s", last, titleSlots[li].name);
    } else if (n > 0) {
        snprintf(ti.line, sizeof ti.line, n == 1 ? "1 save" : "%d saves", n);
    } else {
        snprintf(ti.line, sizeof ti.line, "No saves yet - start a new miner");
    }
    ti.version = APP_VERSION_STR;   // set in the Makefile (APP_VERSION)
    title3dStart(&ti);
    titleAllowSkip(gSettings.introSeen);     // the first time it plays to the end
    titleStart(&ti, !played && !coopLobby);
    played = true;
    titleSetSlots(titleSlots, n, li >= 0 ? last : 0);
    titleEnableMenu(true);
    if (coopLobby) titleEnterCoop();
}

// ===================================================================
//  Floors
// ===================================================================
static void nextFloor(void) {
    if (coopBlockNextFloor()) return;           // co-op guest: the host moves both of you down
    if (bossRetryReady()) {                     // knocked back by a boss: dig this floor again until you ring the gong
        generateFloor();
        setToast("Digging floor %d again. Ring the Boss Gong when you're ready", floorNum);
        saveDirty = true;
        return;
    }
    if (floorNum < maxFloor()) floorNum++;
    caveFloor[curCave] = floorNum;
    generateFloor();
    if (bossActive) setToast("BOSS FLOOR %d! Giant %s - %s", floorNum, BLOCKS[bossType].name, bmName(bmMechOf(curCave)));
    else if (goldenFloor) { setToast("GOLDEN FLOOR! Every block is %s", BLOCKS[goldenOre].name); playSfx(SFX_BUY); }
    // (plain floors: no toast here, the "Floor N" banner shows once when you walk into it)
    saveDirty = true;
}

#if DEBUG_CHEATS
// ---- Debug cheat menu (ZL) ----
enum { CH_MONEY, CH_NEXT, CH_PLUS10, CH_FLOOR100, CH_REBIRTH, CH_ALLCAVES, CH_INGRED, CH_CLOCK, CH_CHEST, CH_PETXP, CH_WEATHER, CH_MERCHANT, CH_GOLDEN, CH_LOOKS, CH_BOSS, CH_BOSSCLOCK, CH_KEY, CH_SHARDS, CH_BOSSWORLD, CH_PICKS, CH_GEMS, NUM_CHEATS };
static const char* const CHEAT_NAMES[NUM_CHEATS] = {
    "+$100,000", "Next floor", "+10 floors", "Skip to floor 100",
    "Spawn Rebirth Portals", "Unlock all worlds", "+20 potion ingredients", "Clock +1 minute",
    "Spawn treasure chest", "+1,000 pet XP", "Start a weather event", "Bring the merchant now", "Golden floor",
    "Unlock all looks", "Go to the next boss floor", "Boss clock: 5 seconds left",
    "Get the rebirth key", "+20 Star Shards", "Boss fight: next world's mechanic", "Tool grants ($+ores+gems)",
    "Rough gems: +15 of this world's",
};
// CH_PICKS sub-list: which tool's money+ores to grant (-1 = show the main list)
static int cheatPickSel = -1;

static void cheatJumpFloor(int f) {
    if (f > maxFloor()) f = maxFloor();
    if (f < cave()->minFloor) f = cave()->minFloor;
    floorNum = f;
    caveFloor[curCave] = floorNum;
    generateFloor();
    setToast("Debug: floor %d", floorNum);
    saveDirty = true;
}

// Tool-grant cheat (chase #63 follow-up): the money + ores to forge one specific tool, so any
// world's forge can be tested without grinding its bank first. Grant only - you still craft it.
static void cheatGrantPick(int tier) {
    if (tier < 0 || tier >= NUM_PICKS) return;
    if (PICK_COST[tier] > 0) addMoney(PICK_COST[tier]);
    int n = 0;
    for (int j = 0; j < PICK_ORES; j++)
        if (PICKS[tier].ing[j][1] > 0) { inventory[PICKS[tier].ing[j][0]] += PICKS[tier].ing[j][1]; n += PICKS[tier].ing[j][1]; }
    gemsCut[PICKS[tier].gem[0]] += PICKS[tier].gem[1];
    setToast("Debug: +$%s, %d ores, %d gems: %s", moneyStr(PICK_COST[tier]), n, PICKS[tier].gem[1], PICKS[tier].name);
    saveDirty = true;
}

static void runCheat(int id) {
    switch (id) {
        case CH_MONEY:    addMoney(100000); setToast("Debug: +$100,000"); break;
        case CH_PICKS:    cheatPickSel = 0; break;   // open the tool-grant sub-list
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
        case CH_GEMS:                          // ore to try the Gem Cutter with
            for (int i = pickWorldFirst(curCave); i < pickWorldFirst(curCave) + pickWorldCount(curCave); i++)
                if (PICKS[i].gem[1] > 0) inventory[PICKS[i].gem[0]] += 15;
            setToast("Debug: +15 of each ore this world's gems take");
            break;
        case CH_CLOCK:    sceneryAddTime(60); setToast("Debug: clock +1 minute"); break;
        case CH_CHEST:
            placeChest(true);
            if (chestX >= 0) setToast("Debug: a %s chest appeared", CHEST_RARITY[chestRarity].name);
            else             setToast("No blocks left for a chest");
            break;
        case CH_BOSS: {                       // test the boss fight: the next boss floor of this world
            int f = isBossFloor(floorNum) ? floorNum : (floorNum / BOSS_EVERY + 1) * BOSS_EVERY;
            if (f > maxFloor()) { setToast("No boss floor left in this world"); break; }
            bossBackFloor = 0;
            cheatJumpFloor(f);
            break;
        }
        case CH_BOSSCLOCK:
            if (!bossActive) { setToast("Not on a boss floor"); break; }
            if (coopIsGuest()) { setToast("In co-op the host runs the boss clock"); break; }
            bossClockStart();
            bossClock = 5 * 60;
            coopBossClockSync();
            setToast("Debug: 5 seconds left on the boss clock");
            break;
        case CH_SHARDS:
            starShards += 20;
            setToast("Debug: +20 Star Shards (%d)", starShards);
            saveDirty = true;
            break;
        case CH_BOSSWORLD:                     // try every world's boss mechanic without travelling
            if (!bossActive) { setToast("Go to a boss floor first"); break; }
            debugBossWorld = (debugBossWorld + 1) % BM_NUM;
            bmStart(debugBossWorld, floorNum);
            setToast("Debug: this boss now fights like %s (%s)", CAVES[debugBossWorld].name, bmName(debugBossWorld));
            break;
        case CH_KEY:
            worldKey[rebirthKeyWorld()] = KEY_HELD;
            keyBanner = 360; keyBannerWorld = rebirthKeyWorld();
            setToast("Debug: got the %s", KEY_NAMES[rebirthKeyWorld()]);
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
        case CH_WEATHER: {                     // this world's own event, then Gold Rush, then Meteor Shower
            int now = wxNow();
            startWeather(now == TOWNWX_GOLDRUSH ? TOWNWX_METEORS : now >= TOWNWX_EMBER ? TOWNWX_GOLDRUSH : WX_WORLD[curCave]);
            break;
        }
        case CH_MERCHANT:
            if (!sceneryIsNight()) sceneryAddTime(scenerySecsToSwitch() + 1);   // skip to nightfall
            merchantForced = sceneryDayNumber();
            setToast("Debug: the merchant is at the Riverside tonight");
            break;
    }
    saveDirty = true;
}

#endif

static void worldMoveToPlaza(void);   // co-op world switch: everyone to the plaza (below the fishing code)

static void cartLeaveWorld(int c);
static void switchCaveNow(int c) {
    gemCutStop(true);                            // (co-op: the host may take you along mid-cut; the ore goes back first)
    cartLeaveWorld(c);
    caveFloor[curCave] = floorNum;
    curCave = c;
    floorNum = caveFloor[c];
    generateFloor();
    questRefresh();
    playSfx(SFX_PORTAL);
    setToast("Entered %s", CAVES[c].name);
    saveDirty = true;
}
static void switchCave(int c) {
    if (coopBlockCaveSwitch(c)) return;         // co-op guest: asks the host, who moves everyone
    switchCaveNow(c);
    if (coopActive()) { coopOnCaveSwitched(c, 0); worldMoveToPlaza(); setToast("You took everyone to %s", CAVES[c].name); }
}

// ===================================================================
//  Mining
// ===================================================================
static int luckyPermille(void) {
    return (LUCKY_BASE_PERMILLE + LUCK_UP_PERMILLE * upgradeLevel[UP_LUCK] + (hasPerk(PERK_LUCK) ? LUCK_PERK_PERMILLE : 0)
            + (hasPerk(PERK_BLOOM) ? BLOOM_LUCK_PERMILLE : 0) + TRUFFLE_PERMILLE * worldUp(UP_TRUFFLE)) * potionMultOf(PK_LUCK);   // + Truffle Nose (Fungal)
}

// Pet XP: every following pet learns a little from each block mined
static void petGainXp(int id, int xp) {
    if (id < 0 || id >= NUM_PETS || xp <= 0) return;
    xp = (int)((long long)xp * runModPct(MOD_PETS) / 100);          // Pet Pals (rebirth modifier)
    xp = xp * potionMultOf(PK_SPORE);                              // Spore Tea (V1.7 Hermes): World Brew doubles pet XP
    if (wxNow() == TOWNWX_SPORE) xp *= WX_SPORE_XP_MULT;           // Spore Bloom: double while it lasts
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
        questEvent(Q_PETLVL, -1, after - before);
        saveDirty = true;
    }
}

// Treasure chest loot: cash, a potion, or both (more cash the rarer it is)
static void openChest(int rarity) {
    const ChestRarity* cr = &CHEST_RARITY[rarity];
    questEvent(Q_CHESTS, -1, 1);
    // Treasure Seeker: rolled as you open it, so the chest isn't any tougher and co-op teammates get their own luck
    bool lucky = runMod == MOD_TREASURE && rarity < NUM_CHEST_RARITIES - 1 && rand() % 100 < modValue(MOD_TREASURE, modLevel[MOD_TREASURE]);
    if (lucky) cr = &CHEST_RARITY[++rarity];
    int roll = rand() % 100;
    bool potion = roll < CHEST_POTION_PCT + CHEST_BOTH_PCT || rarity >= CR_ELITE;
    bool cash = roll >= CHEST_POTION_PCT || rarity >= CR_ELITE;
    char msg[64] = "";
    long long amt = 0;
    if (cash) {
        int best = STONE;
        for (int i = 0; i < poolN; i++) if (BLOCKS[pool[i]].value > BLOCKS[best].value) best = pool[i];
        long long v = (long long)baseWorthOf(best, CHEST_CASH_ORES) * cr->cashPct / 100 * (75 + rand() % 51) / 100
                      * teamSharePct() / 100   // co-op: only the breaker gets it
                      * (100 + TREASMAP_PCT * worldUp(UP_TREASMAP)) / 100;   // Treasure Map (Haven)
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
//  (so taps and pets all find it), but damage goes to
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
    bossKeyWorld = -1;
    if (!isBossFloor(floorNum) || poolN <= 0 || bossRedig) return;
    bossType = pool[0];
    for (int i = 1; i < poolN; i++) if (BLOCKS[pool[i]].value > BLOCKS[bossType].value) bossType = pool[i];
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) { grid[y][x] = EMPTY; hp[y][x] = maxHp[y][x] = 0; }
    for (int y = BOSS_Y0; y < BOSS_Y0 + BOSS_CELLS; y++)
        for (int x = BOSS_X0; x < BOSS_X0 + BOSS_CELLS; x++) { grid[y][x] = bossType; hp[y][x] = maxHp[y][x] = 1; }
    targetsLeft = BOSS_CELLS * BOSS_CELLS;
    chestX = chestY = -1;                       // no treasure chest on a boss floor
    bossMaxHp = bossHp = blockHpOf(bossType) * bossHpBlocks();
    if (bossMaxHp > 1000000000000000LL) bossMaxHp = bossHp = 1000000000000000LL;
    bossActive = true;
    bossClock = BOSS_TIME_SECS * 60;            // a full clock that waits for you to walk up to it
    bossClockOn = false;
    bmStart(curCave, floorNum);                 // its signature mechanic (bossmech.c)
}

// Shared by normal floors and bosses
static void questEvent(int kind, int ore, long long amount);
static void onFloorCleared(void) {
    floorCleared = true;
    clearTimer = 0;
    statFloors++;
    coopOnFloorCleared();
    saveDirty = true;
    questEvent(Q_FLOORS, -1, 1);
    if (goldenFloor) { statGolden++; questEvent(Q_GOLDEN, -1, 1); }   // counted once it's dug out, so hopping worlds can't farm them
    if (coopActive() && coopPartnerNearby()) { statCoopFloors++; questEvent(Q_COOP, -1, 1); }
    if (floorNum >= REBIRTH_UNLOCK_FLOOR && !rebirthUnlocked) {
        rebirthUnlocked = true;
        noticeTimer = 600;
    }
}

static void defeatBoss(void) {
    bool timed = bossClockOn;
    int left = (bossClock + 59) / 60;
    bossClockOn = false;
    if (curCave == bossBackCave && floorNum == bossBackFloor) bossBackFloor = 0;   // the boss that beat you is beaten
    bossActive = false;
    bossHp = 0;
    bossPayout = baseWorthOf(bossType, BOSS_PAYOUT_ORES);
    addMoney(bossPayout);
    statEarned += bossPayout;
    statBosses++;
    long long baitBonus = 0;                            // V1.7: Boss Bait - one charge spent per win
    if (bossBait > 0) {
        bossBait--;
        baitBonus = bossPayout / 2;                    // +50% of the purse for this kill
        addMoney(baitBonus);
        statEarned += baitBonus;
    }
    questEvent(Q_BOSS, -1, 1);
    petGainXp(petActive, BOSS_PET_XP);
    petGainXp(petActive2, BOSS_PET_XP);
    for (int y = BOSS_Y0; y < BOSS_Y0 + BOSS_CELLS; y++)
        for (int x = BOSS_X0; x < BOSS_X0 + BOSS_CELLS; x++) { grid[y][x] = EMPTY; hp[y][x] = maxHp[y][x] = 0; }
    targetsLeft = 0;
    playExplosion();
    playSfx(SFX_SELL);
    if (baitBonus > 0)                                 setToast("BOSS DEFEATED! +$%s (Boss Bait +50%%)", moneyStr(bossPayout + baitBonus));
    else if (timed)                                    setToast("BOSS DEFEATED with %ds to spare! +$%s", left, moneyStr(bossPayout));
    else                                               setToast("BOSS DEFEATED! +$%s", moneyStr(bossPayout));
    if (floorNum >= maxFloor()) {               // the world's final boss drops its key (co-op: everyone gets one)
        if (worldKey[curCave] == KEY_NONE || (worldKey[curCave] == KEY_USED && curCave == rebirthKeyWorld())) {   // (a key you've already spent on an older world isn't worth a second one)
            worldKey[curCave] = KEY_HELD;
            starShards += SHARDS_PER_KEY;           // Star Shards for the Star Altar (rebirth modifiers)
            keyBanner = 360;
            keyBannerWorld = curCave;
            bossKeyWorld = curCave;
            playSfx(SFX_POTION);
        }
    }
    onFloorCleared();
}

// Returns true if this hit defeated the boss
static int  bossHitCol = -1;          // the boss column (0..7) the hit landed on, -1 = not a cell hit
static bool bossRawHit;               // spore bites: no mechanic, no modifier
static int  bossShrug;                // frames of the "no damage" shimmer (eclipse)
static bool hitBoss(int dmg, bool canCrit, bool quiet) {
    bool crit = canCrit && critPermille() > 0 && (rand() % 1000) < critPermille();
    long long d = dmg;
    int col = bossHitCol;
    bossHitCol = -1;
    if (!bossRawHit) {                        // the world's mechanic + the Boss Hunter modifier
        int pct = bmHitPct(col, quiet, crit, d);
        if (pct <= 0) {                       // eclipse: it shrugs the hit off (co-op: nothing is sent)
            if (!quiet && bossShrug <= 0) { playSfx(SFX_DENY); bossShrug = 20; }
            return false;
        }
        if (bmLastGood()) { statMech[bmMechOf(curCave)]++; questEvent(Q_MECH, -1, 1); }   // you played it the way it wants
        d = d * pct / 100 * runModPct(MOD_BOSS) / 100;
        d = d * (100 + METEOR_PCT * worldUp(UP_METEOR)) / 100;             // Meteor Hammer (Celestial)
        d = d * (100 + SLAYER_PCT * upgradeLevel[UP_SLAYER]) / 100;        // Giant Slayer
        d = d * potionMultOf(PK_EMBER);                                    // Ember Tonic (V1.7 Hermes): World Brew doubles boss damage
        if (d < 1) d = 1;
    }
    if (crit) { d *= critMult(); statCrits++; questEvent(Q_CRITS, -1, 1); critCount = critFlash > 0 ? critCount + 1 : 1; critFlash = 90; }
    if (coopActive()) coopLocalBossHit(&d, quiet); else bossHp -= d;   // co-op: shared boss health
    if (bossFlash < 6) bossFlash = quiet ? 3 : 6;
    if (bossHp <= 0) { defeatBoss(); return true; }
    if (!quiet) playMineHit();
    if (!quiet && !bossClockOn) bossClockStart();       // your first swing starts the boss clock
    return false;
}

// ===================================================================
//  The boss clock (chase, Dec 7 2026). A boss has to be broken within
//  BOSS_TIME_SECS. The clock starts when you walk up to it (3D: into its
//  floor's chunk) or first hit it. Out of time = knocked back to the floor
//  before it, which you can dig again and again; the Boss Gong in front of
//  that floor starts the fight again whenever you ring it. Co-op: the host
//  runs the clock and both players have to ring the gong (like rebirthing).
// ===================================================================
static void bossClockStart(void) {
    if (!bossActive || bossClockOn) return;
    if (coopIsGuest()) { coopBossClockRequest(); return; }     // co-op: the host starts it for both of you
    bossClockOn = true;
    playSfx(SFX_BOSS_START);
    setToast("FIGHT! %s: %s", bmName(bmMechOf(curCave)), bmHint(bmMechOf(curCave)));
    coopBossClockSync();
}

// Both consoles: the boss beat the clock (the floor before it comes next)
static void bossKnockedBack(int bossFloor) {
    bossBackCave = curCave;
    bossBackFloor = bossFloor;
    bossClockOn = false;
    bossKnock3 = true;
    bossTimeUpFx = 170;
    roomFade = 20;                              // a short black fade hides the step back
    gongRingAge = 999;
    c3Shake(0.35f);
    playSfx(SFX_BOSS_TIMEUP);
    setToast("TIME'S UP! Dig floor %d, then ring the Boss Gong to try again", bossFloor - 1);
    saveDirty = true;
}

// Solo, or the co-op host: out of time
static void bossTimeUp(void) {
    int f = floorNum, back = floorNum - 1;
    if (back < cave()->minFloor) back = cave()->minFloor;
    coopOnBossFail(f);                          // co-op: tell your partner first (the new floor follows it)
    bossKnockedBack(f);
    floorNum = back;
    caveFloor[curCave] = floorNum;
    bossRedig = true;                           // (never a boss on the floor before one, but be sure)
    generateFloor();
    bossRedig = false;
}

// Solo, or the co-op host once you both rang the gong: the boss again, at full health with a full clock
static void bossRetry(void) {
    if (!bossRetryReady()) return;
    floorNum = bossBackFloor;
    caveFloor[curCave] = floorNum;
    generateFloor();                            // co-op: the host's new floor goes to your partner
    if (bossActive) setToast("BOSS FLOOR %d! The Giant %s waits for you", floorNum, BLOCKS[bossType].name);
    playSfx(SFX_PORTAL);
    saveDirty = true;
}

// A at the Boss Gong
static void ringGong(void) {
    if (!bossRetryReady()) return;
    gongRingAge = 0;
    playSfx(SFX_GONG);
    c3Shake(0.08f);
    if (coopBossRetryVote()) return;            // co-op: your vote; the fight starts once you both rang it
    bossRetry();
}

// ===================================================================
//  Quest Board (stands on the Hall of Fame plot): three daily tasks and
//  the Big Job. New quests every real day, a new Big Job every Monday
//  (3DS clock); finished ones are claimed at the board. Dailies pay cash
//  or a potion's worth of ingredients, the Big Job cash and Star Shards.
// ===================================================================

static int deepestAny(void);
static long long todayNum(void) { return (long long)(time(NULL) / 86400); }
static int secsToNewDay(void) { return 86400 - (int)(time(NULL) % 86400); }
static long long weekNum(void) { return (todayNum() + 3) / 7; }      // day 0 was a Thursday: weeks start on Monday
static int daysToNewWeek(void) { return 7 - (int)((todayNum() + 3) % 7); }   // 7 on Monday .. 1 on Sunday
static bool questReady(int i) { return !quests[i].claimed && quests[i].prog >= quests[i].goal; }
static bool anyQuestReady(void) {
    for (int i = 0; i < NUM_QUESTS; i++) if (questReady(i)) return true;
    return false;
}

// Weighted share of each ore on the current floor, and what a whole floor is worth
static long long floorWeightTotal(void) {
    long long tw = 0;
    for (int i = 0; i < poolN; i++) tw += (long long)BLOCKS[pool[i]].weight * orePct(pool[i], floorNum);
    return tw > 0 ? tw : 1;
}
static long long floorWorth(void) {
    long long tw = floorWeightTotal(), v = 0;
    for (int i = 0; i < poolN; i++)
        v += (long long)BLOCKS[pool[i]].weight * orePct(pool[i], floorNum) * orePriceX100(pool[i]);
    v = v * (COLS * STD_ROWS - OPEN_CELLS) / tw / 100;          // (a 4-long floor: floors are 6-8 long now)
    return v * baseValuePermille() / 1000;      // no potion/weather: sets quest goals, rewards and prices
}
static long long niceRound(long long v) {   // 1234 -> 1250, 87 -> 85
    long long step = 5;
    while (v / step >= 40) step *= 10;
    long long r = (v + step / 2) / step * step;
    return r < step ? step : r;
}

// Levels your pets can still gain ("level up your pets" can't ask for more than that)
static int petLevelsLeft(void) {
    int n = 0;
    for (int p = 0; p < NUM_PETS; p++) if (petOwned[p]) n += PET_MAX_LEVEL - petLevel(p);
    return n;
}
// Boss mechanic hits to ask for: about a third of a fight for a daily, three fights for the Big Job
static long long mechGoal(bool big) {
    int day;
    switch (bmMechOf(curCave)) {
        case BM_WEAKSPOT: day = 30; break;
        case BM_MOLTEN:   day = 40; break;
        case BM_FREEZE:   day = critPermille() / 50; if (day < 1) day = 1; if (day > 4) day = 4; break;   // needs crits in a short window
        case BM_SPORES:   day = 40; break;
        default:          day = 15; break;          // starfall lasts 2 s
    }
    return big ? niceRound(day * 8) : day;
}
// An ore of this floor that's still around a few floors deeper (not plain Stone if possible)
static int pickQuestOre(void) {
    int cand[NUM_TYPES], n = 0;
    for (int i = 0; i < poolN; i++) {
        int t = pool[i];
        if (t == STONE && poolN > 1) continue;
        if (orePct(t, floorNum + 3 > maxFloor() ? floorNum : floorNum + 3) <= 0) continue;
        cand[n++] = t;
    }
    return n ? cand[rand() % n] : poolN > 0 ? pool[0] : STONE;
}
// How much a task asks for, sized to the world and floor you're on
static long long questGoal(int kind, int ore, bool big) {
    switch (kind) {
        case Q_ORE: {
            long long per = (long long)BLOCKS[ore].weight * orePct(ore, floorNum) * (COLS * STD_ROWS - OPEN_CELLS) / floorWeightTotal();
            long long g = per * (big ? BIG_ORE_FLOORS : QUEST_ORE_FLOORS), lo = big ? 40 : 10, hi = big ? 3000 : 500;
            return niceRound(g < lo ? lo : g > hi ? hi : g);
        }
        case Q_BLOCKS:  return big ? 8000 : 300 + (rand() % 5) * 50;
        case Q_FLOORS:  return big ? 20 : 2 + rand() % 2;         // (floors are 6-8 long: about 1.75x the old ones)
        case Q_FISH:    return big ? 25 : 3 + rand() % 3;         // a few minutes at the dock
        case Q_CRITS:   return big ? 250 : 20 + (rand() % 4) * 5; // only offered once you can crit (questKindOk)
        case Q_CHESTS:  return big ? 8 : 2 + rand() % 2;          // a chest shows up on about 1 floor in 3
        case Q_POTIONS: return 1 + rand() % 2;
        case Q_BOSS:    return big ? 3 : 1;                       // dailies: only offered with a boss a few floors ahead
        case Q_COOP:    return 2 + rand() % 2;                    // only offered in co-op
        case Q_MECH:    return mechGoal(big);
        case Q_GOLDEN:  return big ? 3 : 1;                       // about 1 floor in 25 is golden
        case Q_DRIP:    return big ? 3 : 1;                       // about 1 bite in 17 is a Drip
        case Q_GEMS:    return 3 + rand() % 3;                    // 9 to 15 ore: any cut counts, Perfect or not
        case Q_PETLVL:  { int left = petLevelsLeft(), g = big ? 6 : 1 + rand() % 2; return g > left && left > 0 ? left : g; }
    }
    long long g = floorWorth() * (big ? 25 : 3);                  // Q_EARN
    return niceRound(g < 100 ? 100 : g);
}
static void rollQuestTask(Quest* q, int kind, bool big) {
    q->kind = kind;
    q->prog = 0;
    q->ore = kind == Q_ORE ? pickQuestOre() : -1;
    q->goal = questGoal(kind, q->ore, big);
}

static void rollQuestReward(Quest* q, bool ingredients) {
    q->cash = 0;
    q->recipe = -1;
    if (curCave != 0) ingredients = false;     // (chase #58: potion ingredients are Haven ores; other worlds pay in their own cash)
    if (ingredients) {
        bool deep = rebirths > 0 || deepestAny() >= 76;           // triple potions use floor 76-100 ores
        q->recipe = deep ? randTriple() : randDouble();           // (World Brews take other worlds' ores: never from Haven's board)
    } else {
        long long c = floorWorth() * QUEST_CASH_FLOORS;
        if (c < 200) c = 200;
        if (c > MONEY_CAP / 4) c = MONEY_CAP / 4;
        q->cash = niceRound(c);
    }
}

// Can this kind be done right now? (no crit quests before you can crit, bosses only when one is near;
// the Big Job has all week for that)
static bool bossSoon(void) {
    int next = (floorNum / BOSS_EVERY + 1) * BOSS_EVERY;
    return bossActive || bossRetryReady() || (next <= maxFloor() && next - floorNum <= 8);
}
// A potion you could brew with ores of this world alone, from the floors you've reached here (chase #58: no off-world tasks)
static bool potionBrewable(void) {
    int to = (deepest[curCave] > floorNum ? deepest[curCave] : floorNum) + 3;
    if (to > maxFloor()) to = maxFloor();
    for (int r = 0; r < NUM_CRAFTABLE; r++) {
        bool ok = true;
        for (int j = 0; j < 4 && ok; j++) {
            if (RECIPES[r].ing[j][1] <= 0) continue;
            ok = false;
            for (int f = CAVES[curCave].minFloor; f <= to && !ok; f++) ok = orePct(RECIPES[r].ing[j][0], f) > 0;
        }
        if (ok) return true;
    }
    return false;
}
static bool gemOreHere(void) {               // an ore you can cut, on the floors you've reached in this world
    int to = deepest[curCave] > floorNum ? deepest[curCave] : floorNum;
    for (int i = 1; i < NUM_PICKS; i++)
        for (int f = CAVES[curCave].minFloor; f <= to; f++) if (orePct(PICKS[i].gem[0], f) > 0) return true;
    return false;
}
static bool questKindOk(int kind, bool big) {
    switch (kind) {
        case Q_CRITS:   return critPermille() >= 20;
        case Q_COOP:    return coopActive();
        case Q_POTIONS: return potionBrewable();
        case Q_PETLVL:  return petLevelsLeft() > 0;
        case Q_GEMS:    return gemOreHere();
        case Q_BOSS:    return big || bossSoon();
        case Q_MECH:    return (big || bossSoon()) && (bmMechOf(curCave) != BM_FREEZE || critPermille() >= 20);
    }
    return true;
}
static int pickQuestKind(const int* kinds, int n, bool big, int not) {   // not = a kind to skip (-1 none)
    int ok[NUM_QKINDS], m = 0;
    for (int i = 0; i < n && m < NUM_QKINDS; i++)
        if (kinds[i] != not && questKindOk(kinds[i], big)) ok[m++] = kinds[i];
    return m ? ok[rand() % m] : kinds[0];
}

static void newDailies(void) {
    // slot 0: mine an ore (ingredients). slot 1: a digging task (cash). slot 2: anything else.
    static const int SLOT1[] = { Q_BLOCKS, Q_FLOORS, Q_CRITS, Q_CHESTS };
    static const int SLOT2[] = { Q_EARN, Q_ORE, Q_FISH, Q_POTIONS, Q_BOSS, Q_COOP, Q_MECH, Q_GOLDEN, Q_DRIP, Q_PETLVL, Q_GEMS };
    rollQuestTask(&quests[0], Q_ORE, false);
    rollQuestTask(&quests[1], pickQuestKind(SLOT1, sizeof SLOT1 / sizeof SLOT1[0], false, -1), false);
    rollQuestTask(&quests[2], pickQuestKind(SLOT2, sizeof SLOT2 / sizeof SLOT2[0], false, -1), false);
    if (quests[2].kind == Q_ORE && quests[2].ore == quests[0].ore) rollQuestTask(&quests[2], Q_EARN, false);
    rollQuestReward(&quests[0], true);
    rollQuestReward(&quests[1], false);
    rollQuestReward(&quests[2], rand() % 2);
    for (int i = 0; i < NUM_DAILY; i++) { quests[i].shards = 0; quests[i].claimed = false; questToldDone[i] = false; }
}

// ---- The Big Job: one large quest a week for cash and Star Shards ----
static long long bigCash(void) {
    long long c = floorWorth() * BIG_CASH_FLOORS;
    return niceRound(c < 1000 ? 1000 : c > MONEY_CAP / 4 ? MONEY_CAP / 4 : c);
}
static void newBigJob(void) {
    static const int KINDS[] = { Q_BLOCKS, Q_FLOORS, Q_EARN, Q_ORE, Q_FISH, Q_CRITS, Q_CHESTS, Q_BOSS, Q_MECH, Q_GOLDEN, Q_DRIP, Q_PETLVL };
    Quest* q = &quests[QUEST_BIG];
    rollQuestTask(q, pickQuestKind(KINDS, sizeof KINDS / sizeof KINDS[0], true, bigWeek >= 0 ? q->kind : -1), true);   // never the same kind twice in a row
    q->cash = bigCash();
    q->shards = 4 + rand() % 3;
    q->recipe = -1;
    q->claimed = false;
    questToldDone[QUEST_BIG] = false;
}
static const char* bigJobTitle(const Quest* q) {
    switch (q->kind) {
        case Q_ORE:    return "The Motherlode";
        case Q_BLOCKS: return "Tunnel Contract";
        case Q_FLOORS: return "Deep Descent";
        case Q_FISH:   return "River Feast";
        case Q_CRITS:  return "Precision Work";
        case Q_CHESTS: return "Lost Treasure";
        case Q_BOSS:   return "Giant Hunt";
        case Q_MECH:   return "Giant's Weakness";
        case Q_GOLDEN: return "Gold Fever";
        case Q_DRIP:   return "Fashion Catch";
        case Q_PETLVL: return "Pet Academy";
    }
    return "Payday";
}

static void payBigJob(char* msg, size_t n) {          // cash + Star Shards into your pocket, and what to say about it
    Quest* q = &quests[QUEST_BIG];
    if (bigCash() > q->cash) q->cash = bigCash();     // (questCash: it pays for the depth you're at)
    long long c = questCash(q);
    q->claimed = true;
    statQuests++;
    statBigJobs++;
    addMoney(c);
    starShards += q->shards;
    snprintf(msg, n, "%s: +$%s and %d Star Shards!", bigJobTitle(q), moneyStr(c), q->shards);
}

static void questCheckDay(bool announce) {
    long long d = todayNum(), w = weekNum();
    bool day = d > questDay, week = w > bigWeek;
    if (d < questDay) { questDay = d; saveDirty = true; }       // the 3DS clock was set back: same quests, new date
    if (w < bigWeek)  { bigWeek = w;  saveDirty = true; }
    if (!day && !week) return;
    char paid[72] = "";
    if (week) {
        if (bigWeek >= 0 && questReady(QUEST_BIG)) payBigJob(paid, sizeof paid);   // finished but never claimed: it isn't lost
        newBigJob();
        bigWeek = w;
    }
    if (day) { newDailies(); questDay = d; }
    if (paid[0])       setToast("%s", paid);
    else if (announce) setToast(week ? "New quests and a new Big Job on the Quest Board!" : "New quests on the Quest Board!");
    saveDirty = true;
}

// Sizes a task again for the world you're in now, keeping the share you've done
static void questResize(Quest* q, bool big) {
    double done = q->goal > 0 ? (double)q->prog / (double)q->goal : 0;
    int kind = q->kind, ore = q->ore;
    if (kind == Q_ORE && orePct(ore, floorNum) <= 0) ore = pickQuestOre();
    q->ore = ore;
    q->goal = questGoal(kind, ore, big);
    q->prog = (long long)(done * q->goal);
    if (q->prog >= q->goal) q->prog = q->goal - 1;
}

// After a rebirth or a cave switch, unfinished quests follow you into the world you're in now
// (chase #58): an ore task picks one of this world's ores, cash goals and cash rewards are
// re-sized to this world, potion tasks stay if this world's ores can brew one, ingredient rewards (Haven ores) only stay in Haven.
// Kinds that work anywhere (blocks, floors, fish, crits, chests...) keep their progress.
static void questRefresh(void) {
    for (int i = 0; i < NUM_QUESTS; i++) {
        Quest* q = &quests[i];
        bool big = i == QUEST_BIG;
        if (q->claimed || q->prog >= q->goal) continue;
        bool noOre = false;
        if (q->kind == Q_ORE) {
            noOre = true;
            for (int f = floorNum; f <= maxFloor() && noOre; f++) if (orePct(q->ore, f) > 0) noOre = false;
        }
        if (q->kind == Q_EARN || q->kind == Q_MECH || noOre) questResize(q, big);
        if (big) {                                                 // a week's work is never thrown away...
            if (q->kind == Q_PETLVL && q->goal - q->prog > petLevelsLeft()) {      // ...unless your pets ran out of levels
                if (petLevelsLeft() <= 0 && q->prog <= 0) newBigJob();
                else q->goal = q->prog + petLevelsLeft();
            }
            q->cash = bigCash();
            continue;
        }
        if ((q->kind == Q_BOSS || q->kind == Q_MECH || q->kind == Q_COOP || q->kind == Q_POTIONS || q->kind == Q_GEMS) && !questKindOk(q->kind, false))
            rollQuestTask(q, Q_EARN, false);
        if (q->cash > 0 || (q->recipe >= 0 && curCave != 0))       // cash rewards in this world's money
            rollQuestReward(q, false);
        else if (q->recipe < 0 && i == 0 && curCave == 0)          // back in Haven: the ore task pays ingredients again
            rollQuestReward(q, true);
    }
}

static void questEvent(int kind, int ore, long long amount) {
    for (int i = 0; i < NUM_QUESTS; i++) {
        Quest* q = &quests[i];
        if (q->claimed || q->kind != kind || q->prog >= q->goal) continue;
        if (kind == Q_ORE && q->ore != ore) continue;
        q->prog += amount;
        if (q->prog >= q->goal) {
            q->prog = q->goal;
            if (!questToldDone[i]) {
                questToldDone[i] = true;
                setToast(i == QUEST_BIG ? "BIG JOB done! Claim it at the Quest Board" : "Quest complete! Claim it at the Quest Board");
                if (i == QUEST_BIG) playSfx(SFX_POTION);
            }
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
        case Q_FISH:   snprintf(out, n, "Catch %s fish at the river", g); break;
        case Q_CRITS:  snprintf(out, n, "Land %s critical hits", g); break;
        case Q_CHESTS: snprintf(out, n, "Open %s treasure chests", g); break;
        case Q_POTIONS: snprintf(out, n, q->goal == 1 ? "Brew a potion" : "Brew %s potions", g); break;
        case Q_BOSS:   snprintf(out, n, q->goal == 1 ? "Defeat a boss" : "Defeat %s bosses", g); break;
        case Q_COOP:   snprintf(out, n, "Clear %s floors with your team", g); break;
        case Q_MECH: {                                             // what "using the mechanic" means in this world
            static const char* const M[BM_NUM] = { "Hit a boss's weak spot %s times", "Land %s hits on a white-hot boss",
                "Land %s crits on a frozen boss", "Hit a spore-covered boss %s times", "Hit a boss %s times in starfall" };
            if (q->goal == 1 && bmMechOf(curCave) == BM_FREEZE) snprintf(out, n, "Crit a boss while it's frozen");
            else snprintf(out, n, M[bmMechOf(curCave)], g);
            break;
        }
        case Q_GOLDEN: snprintf(out, n, q->goal == 1 ? "Clear a golden floor" : "Clear %s golden floors", g); break;
        case Q_DRIP:   snprintf(out, n, q->goal == 1 ? "Catch a Drip fish" : "Catch %s Drip fish", g); break;
        case Q_GEMS:   snprintf(out, n, "Cut %s gems at the Gem Cutter", g); break;
        case Q_PETLVL: snprintf(out, n, q->goal == 1 ? "Raise a pet by a level" : "Raise your pets by %s levels", g); break;
        default:       snprintf(out, n, "Earn $%s at the Marketplace", g); break;
    }
}

static int questRewardOre(const Quest* q) {                         // bag slots the reward takes
    int need = 0;
    if (q->recipe >= 0)
        for (int j = 0; j < 4; j++) if (RECIPES[q->recipe].ing[j][1] > 0) need += RECIPES[q->recipe].ing[j][1];
    return need;
}
static void claimQuest(int i) {
    Quest* q = &quests[i];
    if (q->claimed) { setToast(i == QUEST_BIG ? "Already claimed. The next Big Job comes on Monday!" : "Already claimed. New quests tomorrow!"); playSfx(SFX_DENY); return; }
    if (q->prog < q->goal) { setToast("Not finished yet"); playSfx(SFX_DENY); return; }
    if (i == QUEST_BIG) {
        char msg[72];
        payBigJob(msg, sizeof msg);
        setToast("%s", msg);
        playSfx(SFX_ALCH_OPEN);
        saveDirty = true;
        return;
    }
    if (q->recipe >= 0) {                                          // ore rewards need room in the bag first (chase #59)
        int need = questRewardOre(q), room = backpackCap() - backpackCount();
        if (need > backpackCap()) {                                // (an empty bag wouldn't do either: upgrades reset on a rebirth)
            setToast("Needs %d backpack slots: upgrade it at the Shop", need);
            playSfx(SFX_DENY);
            return;
        }
        if (need > room) {
            setToast("Bag too full! Free %d more slot%s to claim this", need - (room > 0 ? room : 0), need - (room > 0 ? room : 0) == 1 ? "" : "s");
            playSfx(SFX_DENY);
            return;
        }
    }
    q->claimed = true;
    statQuests++;
    if (q->cash > 0) {
        long long c = questCash(q);
        addMoney(c);
        setToast("Quest reward: +$%s", moneyStr(c));
    } else if (q->recipe >= 0) {
        for (int j = 0; j < 4; j++)                                // (room checked above)
            if (RECIPES[q->recipe].ing[j][1] > 0) inventory[RECIPES[q->recipe].ing[j][0]] += RECIPES[q->recipe].ing[j][1];
        setToast("Got ingredients for a %s", RECIPES[q->recipe].name);
    }
    playSfx(SFX_BUY);
    saveDirty = true;
}

// Co-op: true while a block a teammate broke is removed on our side. Only the player who
// breaks a block gets its ore (or chest loot); everyone else just sees it go.
static bool breakForMate;
static bool mateBrokeCell[ROWS][COLS];        // fx3d: no "+ore" pop over a teammate's break

static u8 dropOre[ROWS][COLS], dropN[ROWS][COLS];   // what you got from a block you just broke: the pickup that flies to the Bag (update3dWorld)
static void breakBlock(int cx, int cy) {
    if (inBoss(cx, cy)) return;               // the boss only takes damage through hitBoss()
    coopOnBreak(cx, cy);                      // co-op: tell the partner (no-op when solo)
    int t = grid[cy][cx];
    int drop = t;
    if (breakForMate) {                       // a teammate broke it: the ore is theirs
        if (cx == chestX && cy == chestY) chestX = chestY = -1;
        mateBrokeCell[cy][cx] = true;
        grid[cy][cx] = EMPTY;
        hp[cy][cx] = 0;
        targetsLeft--;
        if (targetsLeft <= 0) onFloorCleared();
        return;
    }
    petGainXp(petActive, PET_XP_BLOCK);
    petGainXp(petActive2, PET_XP_BLOCK);

    if (cx == chestX && cy == chestY) {       // treasure chest: loot instead of ore
        chestX = chestY = -1;
        statBlocks++;
        openChest(chestRarity);
    } else if (coopAssistMode() && backpackCount() >= backpackCap()) {
        statBlocks++;                         // co-op Assist: backpack full, you helped but get no ore
    } else {
        // Lucky drop: sometimes the block turns out to be a pricier ore from this floor
        int lp = luckyPermille();
        if (lp > 0 && (rand() % 1000) < lp) {
            int cand[NUM_TYPES], n = 0;
            for (int i = 0; i < poolN; i++)
                if (BLOCKS[pool[i]].value > BLOCKS[t].value) cand[n++] = pool[i];
            if (n > 0) drop = cand[rand() % n];
        }

        int had = inventory[drop];
        inventory[drop]++;
        oreMined[drop]++;
        statBlocks++;
        questEvent(Q_ORE, drop, 1);
        if ((hasPerk(PERK_DOUBLE) || hasPerk(PERK_SPORE)) && (rand() % 1000) < DOUBLE_HAUL_PERMILLE   // (Spore Spread brings its own Double Haul: #61)
            + (hasPerk(PERK_SPORE) ? SPORE_HAUL_PERMILLE : 0)
            && backpackCount() < backpackCap()) {
            inventory[drop]++;                    // Double Haul perk
            oreMined[drop]++;
        }
        if (gemBonus && backpackCount() < backpackCap()) {
            inventory[drop]++;                    // Crystal Fox: Gem Sense
            oreMined[drop]++;
        }
        if (!gemTipSeen && !gemIntroSeen && gemCuttable(drop)) {   // once: what the Gem Cutter is for
            gemTipSeen = true;
            setToast("%s can be cut at the Gem Cutter in town!", BLOCKS[drop].name);
        }
        dropOre[cy][cx] = (u8)drop;
        dropN[cy][cx] = (u8)(inventory[drop] - had);
        if (gSettings.showPops)
            hudGot(drop, BLOCKS[drop].name, inventory[drop] - had, C2D_Color32((BLOCKS[drop].r + 255) / 2, (BLOCKS[drop].g + 255) / 2, (BLOCKS[drop].b + 255) / 2, 255));
    }
    questEvent(Q_BLOCKS, -1, 1);
    grid[cy][cx] = EMPTY;
    hp[cy][cx] = 0;
    targetsLeft--;
    if (targetsLeft <= 0) onFloorCleared();
}

// A critical hit also breaks up to CRIT_SPLASH random neighbors (as long as the backpack has room).
// Frostbite (Frostite Pickaxe): the shatter takes FROSTBITE_SPLASH more blocks, nearest first.
static bool hitBlockEx(int cx, int cy, int dmg, bool canCrit, bool quiet);
static void critSplash(int cx, int cy) {
    int nx[24], ny[24], n = 0;
    bool frost = hasPerk(PERK_FROSTBITE);
    int r = frost ? 2 : 1, most = CRIT_SPLASH + (frost ? FROSTBITE_SPLASH : 0);
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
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
    if (frost)                                  // the 8 touching blocks first, then the outer ring
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && abs(nx[j] - cx) + abs(ny[j] - cy) < abs(nx[j - 1] - cx) + abs(ny[j - 1] - cy); j--) {
                int tx = nx[j], ty = ny[j]; nx[j] = nx[j - 1]; ny[j] = ny[j - 1]; nx[j - 1] = tx; ny[j - 1] = ty;
            }
    for (int i = 0; i < n && i < most; i++) {
        if (backpackCount() >= backpackCap()) break;
        if (coopActive()) {
            // co-op: health scales with the number of players, so a splash is one
            // player's share of the block (its solo health), not an outright break
            if (inBoss(nx[i], ny[i])) continue;
            long long share = (long long)maxHp[ny[i]][nx[i]] / coopScale();
            if (share < 1) share = 1;
            hitBlockEx(nx[i], ny[i], share > 2000000000LL ? 2000000000 : (int)share, false, true);
        } else breakBlock(nx[i], ny[i]);
    }
}

// dmg is in tenths (10 = one full point of damage). Returns true if the block broke.
// Pets and perks hit quietly (no mining sound) and usually can't crit.
static bool hitBlockEx(int cx, int cy, int dmg, bool canCrit, bool quiet) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return false;
    if (grid[cy][cx] == EMPTY) return false;
    if (inBoss(cx, cy)) { bossHitCol = cx - BOSS_X0; return hitBoss(dmg, canCrit, quiet); }   // boss: no backpack room needed
    if (backpackCount() >= backpackCap() && !coopAssistMode() && !(cx == chestX && cy == chestY)) return false;   // backpack full: sell first (co-op: you can still help; a chest holds no ore, so it always opens)

    bool crit = canCrit && critPermille() > 0 && (rand() % 1000) < critPermille();
    if (crit) { dmg = (int)((long long)dmg * critMult() > 2000000000LL ? 2000000000LL : (long long)dmg * critMult()); statCrits++; questEvent(Q_CRITS, -1, 1); }

    bool broke = false;
    if (coopActive()) coopLocalHit(cx, cy, &dmg, quiet); else hp[cy][cx] -= dmg;   // co-op: shared health
    if (hp[cy][cx] <= 0) { int bt = grid[cy][cx]; breakBlock(cx, cy); playBreak(bt); broke = true; }
    else if (!quiet) playMineHit();

    if (crit) {
        critSplash(cx, cy);
        critCount = critFlash > 0 ? critCount + 1 : 1;
        critFlash = 90;                                  // notice in the BOOSTS panel (bottom Home tab)
    }
    return broke;
}
static void hitBlock(int cx, int cy, int dmg) { hitBlockEx(cx, cy, dmg, true, false); }

// Shockwave perk: each of your taps also chips the 4 blocks around it
// (Cold Snap: harder chips; Gravity Well: the 4 corners too, at half the chip). Perks only stack
// inside a world's set now (#61), so Cold Snap and Gravity Well bring their own Shockwave.
static void shockwave(int cx, int cy, int dmg) {
    if (!(hasPerk(PERK_SHOCK) || hasPerk(PERK_COLDSNAP) || hasPerk(PERK_GRAVITY)) || bossActive) return;     // the boss is one block: no extra chips
    int d = (int)((long long)dmg * (hasPerk(PERK_COLDSNAP) ? COLDSNAP_SHOCK_PCT : SHOCKWAVE_PCT) / 100);
    if (d < 1) d = 1;
    static const int ox[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, oy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    int n = hasPerk(PERK_GRAVITY) ? 8 : 4;
    for (int k = 0; k < n; k++) hitBlockEx(cx + ox[k], cy + oy[k], k < 4 ? d : (d + 1) / 2, false, true);   // Gravity Well: the corners take half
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
    if (!inBoss(cx, cy) && backpackCount() >= backpackCap() && !coopAssistMode() && !(cx == chestX && cy == chestY)) return;   // a full backpack: the tap doesn't land
    int before = comboTier();
    comboMeter += weightPct * (100 + RHYTHM_PCT * worldUp(UP_RHYTHM)) / 10000.0f;   // + Rhythm Gloves (Haven)
    if (comboMeter > COMBO_MAX) comboMeter = COMBO_MAX;
    comboIdle = 0;
    if (comboTier() == NUM_COMBO_TIERS - 1 && before < NUM_COMBO_TIERS - 1) comboFlash = 120;
}
static void comboTick(void) {
    if (floorCleared || fxTimer > 0) return;         // the "Next Floor" screen doesn't break your combo
    int steady = upgradeLevel[UP_STEADY];                                   // Steady Hands: slower drain, longer grace
    int frost = potionMultOf(PK_FROST);                                     // Frost Draught: half the drain, twice the grace
    comboMeter -= comboMeter / COMBO_TAU * (100 - STEADY_PCT * steady) / 100 / frost;
    if (++comboIdle >= (COMBO_RESET_FRAMES + STEADY_WAIT * steady) * frost) comboMeter = 0;
}

// ===================================================================
//  Co-op bridge (owned by the co-op thread: source/coop.c, coop.h).
//  These let coop.c read and change the shared floor and this
//  player's state. Every function here does nothing special solo.
// ===================================================================
#if COOP
static void startRebirth(void);

int mhcCellType(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return -1;
    return grid[cy][cx];
}
long long mhcCellMaxHp(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return 1;
    return maxHp[cy][cx] > 0 ? maxHp[cy][cx] : 1;
}
u32 mhcCellFrac(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || hp[cy][cx] <= 0 || maxHp[cy][cx] <= 0) return 0;
    unsigned long long f = (unsigned long long)hp[cy][cx] * COOP_FRAC_ONE / (unsigned long long)maxHp[cy][cx];
    if (f < 1) f = 1;
    return f > COOP_FRAC_ONE ? COOP_FRAC_ONE : (u32)f;
}
void mhcSetCellHp(int cx, int cy, u32 frac) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    if (frac == 0) { hp[cy][cx] = 0; return; }
    unsigned long long h = ((unsigned long long)frac * (unsigned long long)maxHp[cy][cx] + COOP_FRAC_ONE - 1) / COOP_FRAC_ONE;
    hp[cy][cx] = h < 1 ? 1 : h > 2000000000ULL ? 2000000000 : (int)h;
}
void mhcRemoteBreak(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY || inBoss(cx, cy)) return;
    int bt = grid[cy][cx];
    breakForMate = true;                      // only the teammate who broke it gets the ore
    breakBlock(cx, cy);
    breakForMate = false;
    if (coopPartnerNearby()) playBreak(bt);          // only when you're in the same place
}
void mhcRemoteHitFx(int cx, int cy) {
    if (cx < 0 && bossFlash < 3) bossFlash = 3;   // the boss shakes when your partner hits it
}
void mhcScaleFloorHp(int num, int den) {
    if (num <= 0 || den <= 0) return;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            if (grid[y][x] == EMPTY || inBoss(x, y)) continue;
            long long m = (long long)maxHp[y][x] * num / den, h = (long long)hp[y][x] * num / den;
            if (m < 1) m = 1;
            if (m > 2000000000LL) m = 2000000000LL;
            if (h > m) h = m;
            if (h < 1 && hp[y][x] > 0) h = 1;
            maxHp[y][x] = (int)m;
            hp[y][x] = (int)h;
        }
    if (bossActive) {
        bossMaxHp = bossMaxHp * num / den;
        bossHp = bossHp * num / den;
        if (bossMaxHp < 1) bossMaxHp = 1;
        if (bossHp < 1) bossHp = 1;
    }
}
void mhcFillFloor(CoopFloor* f) {
    f->cave = (u8)curCave;
    f->floor = (u16)floorNum;
    f->golden = goldenFloor;
    f->goldenOre = (u8)goldenOre;
    f->chestX = (s8)chestX;
    f->chestY = (s8)chestY;
    f->chestRarity = (u8)chestRarity;
    f->bossActive = bossActive;
    f->bossType = (u8)bossType;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) f->type[y][x] = (u8)grid[y][x];
    f->nextSeed = nextReady() ? nextSeed : 0;
}
void mhcLoadFloor(const CoopFloor* f) {
    if (guestArriving) {                         // you stood in the cave where the team hasn't dug (yet), or it's your first time
        guestArriving = false;
        if (f->cave != curCave || f->floor < floorNum || (c3p.x == 0.0f && c3p.z == 22.0f)) worldMoveToPlaza();
    }
    int mult = f->hpMult ? f->hpMult : COOP_HP_MULT_DEF;
    curCave = f->cave < NUM_CAVES ? f->cave : 0;
    floorNum = f->floor;
    buildPool();
    goldenFloor = f->golden;
    goldenOre = f->goldenOre;
    chestX = f->chestX;
    chestY = f->chestY;
    chestRarity = f->chestRarity < NUM_CHEST_RARITIES ? f->chestRarity : 0;
    bossActive = f->bossActive;
    bossType = f->bossType;
    bossFlash = 0;
    bossPayout = 0;
    bossKeyWorld = -1;
    targetsLeft = 0;
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int t = f->type[y][x];
            grid[y][x] = (t < NUM_TYPES) ? t : EMPTY;
            if (grid[y][x] == EMPTY) { hp[y][x] = maxHp[y][x] = 0; continue; }
            targetsLeft++;
            if (inBoss(x, y)) { hp[y][x] = maxHp[y][x] = 1; continue; }
            long long m = blockHpAt(t, floorNum, curCave);
            if (x == chestX && y == chestY) m *= CHEST_RARITY[chestRarity].hpMult;
            m *= mult;
            if (m > 2000000000LL) m = 2000000000LL;
            maxHp[y][x] = (int)m;
            hp[y][x] = (int)m;
            mhcSetCellHp(x, y, f->frac[y][x] ? coopFracUnpack(f->frac[y][x]) : 1);
        }
    if (bossActive) {
        bossMaxHp = blockHpAt(bossType, floorNum, curCave) * bossHpBlocks() * mult;
        bmStart(curCave, floorNum);
        if (bossMaxHp > 1000000000000000LL) bossMaxHp = 1000000000000000LL;
        bossHp = bossMaxHp;
        mhcSetBossHp(f->bossFrac ? f->bossFrac : 1);
    }
    floorCleared = targetsLeft <= 0;
    clearTimer = 0;
    holdTimer = 0;
    if (f->nextSeed) { nextSeed = f->nextSeed; rollNext(); }   // the host's next floor (cave face preview)
    else nextFloorN = -1;
}
bool mhcBossActive(void) { return bossActive; }
long long mhcBossMaxHp(void) { return bossMaxHp > 0 ? bossMaxHp : 1; }
u32 mhcBossFrac(void) {
    if (!bossActive || bossHp <= 0 || bossMaxHp <= 0) return 0;
    double f = (double)bossHp / (double)bossMaxHp * COOP_FRAC_ONE;
    if (f < 1) f = 1;
    return f > COOP_FRAC_ONE ? COOP_FRAC_ONE : (u32)f;
}
void mhcSetBossHp(u32 frac) {
    if (!bossActive) return;
    if (frac == 0) { bossHp = 0; return; }
    double h = ceil((double)frac / COOP_FRAC_ONE * (double)bossMaxHp);
    bossHp = h < 1 ? 1 : (long long)h;
}
void mhcDefeatBoss(void) { if (bossActive) defeatBoss(); }
void mhcNextFloor(void) { if (floorNum < maxFloor()) nextFloor(); }
bool mhcFloorCleared(void) { return floorCleared; }
bool mhcRebirthEligible(char* why, int n) {
    if (!rebirthUnlocked) { if (why) snprintf(why, n, "Clear floor %d first to rebirth", REBIRTH_UNLOCK_FLOOR); return false; }
    if (!hasRebirthKey()) {
        if (why) snprintf(why, n, "You need the %s (final boss of %s)", KEY_NAMES[rebirthKeyWorld()], CAVES[rebirthKeyWorld()].name);
        return false;
    }
    if (money < rebirthCost()) { if (why) snprintf(why, n, "You need $%s to rebirth", moneyStr(rebirthCost())); return false; }
    return true;
}
void mhcStartRebirth(void) { startRebirth(); }
// look[3] as the 3D models and co-op read it: -(2 + tier) = the crafted tool you hold
static int lookPickCode(void) { return lookPickCodeOf(pickTier); }
void mhcGetLook(int look[4]) { for (int i = 0; i < NUM_LOOK_SLOTS; i++) look[i] = lookSel[i]; look[3] = lookPickCode(); }
void mhcPack(int* used, int* cap) { *used = backpackOre(); *cap = backpackCap(); }
// trading on the Co-op tab (coop.c)
int  mhcOreTypes(void) { return NUM_TYPES; }
int  mhcInvCount(int ore) { return (ore >= STONE && ore < NUM_TYPES) ? inventory[ore] : 0; }
void mhcInvAdd(int ore, int n) {
    if (ore < STONE || ore >= NUM_TYPES) return;
    if (n > 0) {                                    // a trade never fills the bag past its size
        int room = backpackCap() - backpackOre();
        if (n > room) n = room > 0 ? room : 0;
    }
    inventory[ore] += n;
    if (inventory[ore] < 0) inventory[ore] = 0;
    saveDirty = true;
}
const char* mhcOreName(int ore) { return (ore >= 0 && ore < NUM_TYPES) ? BLOCKS[ore].name : ""; }
long long mhcOreWorth(int ore, int count) { return (ore >= STONE && ore < NUM_TYPES) ? worthOf(ore, count) : 0; }
void mhcDrawOre(int ore, float x, float y) { if (ore >= STONE && ore < NUM_TYPES) drawOreBlock(ore, x, y, 100, 0); }
long long mhcMoney(void) { return money; }
long long mhcBagWorth(void) { return sellTotal(); }
int  mhcPetCount(void) { return NUM_PETS < COOP_PETS ? NUM_PETS : COOP_PETS; }
const char* mhcPetName(int pet) { return (pet >= 0 && pet < NUM_PETS) ? PETS[pet].name : ""; }
bool mhcPetOwned(int pet) { return pet >= 0 && pet < NUM_PETS && petOwned[pet]; }
int  mhcPetLevel(int pet) { return (pet >= 0 && pet < NUM_PETS) ? petLevel(pet) : 0; }
int  mhcPetXp(int pet) { return (pet >= 0 && pet < NUM_PETS) ? petXp[pet] : 0; }
int  mhcPetOut(int which) { return which ? petActive2 : petActive; }
void mhcPetGive(int pet) {                          // traded away
    if (pet < 0 || pet >= NUM_PETS) return;
    petOwned[pet] = false;
    petXp[pet] = 0;
    int stand = trophyAt(TROPHY_PET, pet);          // its golden statue leaves the Trophy Walk with it
    if (stand >= 0) { trophyKind[stand] = TROPHY_NONE; trophyIdx[stand] = -1; }
    if (petActive == pet) petActive = -1;
    if (petActive2 == pet) petActive2 = -1;
    saveDirty = true;
}
void mhcPetTake(int pet, int xp) {                  // traded to you, level and all
    if (pet < 0 || pet >= NUM_PETS) return;
    petOwned[pet] = true;
    petXp[pet] = (int)clampLL(xp, 0, petXpFor(PET_MAX_LEVEL));
    saveDirty = true;
}
void mhcDrawPet(int pet, float cx, float cy) { if (pet >= 0 && pet < NUM_PETS) drawPetSprite(pet, cx, cy, 0, false, false); }
long long mhcTapRefHp(void) {                    // the block a tap fraction is measured against (see mhcTapFrac)
    return poolN > 0 ? blockHpAt(pool[0], floorNum, curCave) * coopScale() : 0;
}
u32 mhcTapFrac(void) {
    long long h = mhcTapRefHp();
    if (h <= 0) return 0;
    unsigned long long f = (unsigned long long)tapDamage() * COOP_FRAC_ONE / (unsigned long long)h;
    return f > COOP_FRAC_ONE ? COOP_FRAC_ONE : (u32)f;
}
// Co-op world switch (coop.c M_WORLD): host = a guest asked for this world; guest = the host moved everyone
void mhcSwitchCaveFor(int c, const char* who) {
    if (c < 0 || c >= NUM_CAVES || fxTimer > 0) return;
    if (c != curCave) switchCaveNow(c);
    worldMoveToPlaza();
    setToast("%s went to %s", who, CAVES[c].name);
}
void mhcWorldMoved(int c, const char* who, bool me) {
    if (c < 0 || c >= NUM_CAVES) return;
    worldMoveToPlaza();
    playSfx(SFX_PORTAL);
    if (me) setToast("You took everyone to %s", CAVES[c].name);
    else    setToast("%s went to %s", who, CAVES[c].name);
}
int mhcCave(void) { return curCave; }
const char* mhcCaveName(int c) { return CAVES[c >= 0 && c < NUM_CAVES ? c : 0].name; }
int mhcFloor(void) { return floorNum; }
int mhcRebirths(void) { return rebirths; }
void mhcToast(const char* text) { setToast("%s", text); }
void mhcChatNote(const char* name, u32 color, const char* text) { hudChat(name, color, text); }
void mhcSfx(int which) {
    static const int MAP[6] = { SFX_CURSOR, SFX_TAB, SFX_BUY, SFX_DENY, SFX_PORTAL, SFX_SELL };
    if (which >= 0 && which < 6) playSfx(MAP[which]);
}
void mhcSaveSoon(void) { saveDirty = true; }
void mhcTradeDone(void) { statTrades++; saveDirty = true; saveCooldown = 0; }      // achievements: Fair Trade / Trading Post
void mhcLeaveWorld(int c) { if (c >= 0 && c < NUM_CAVES) cartLeaveWorld(c); }
u8 mhcCartState(void) {                          // the one shared 3D Mine Cart (cart3d.c): your side of it
    if (upgradeLevel[UP_CART] <= 0) return 0;
    int cap = backpackCap(), fill = cap > 0 ? backpackCount() * 7 / cap : 0;
    if (fill > 7) fill = 7;
    if (fill < 0) fill = 0;
    return (u8)(COOP_CART_OWNED | (cartOn ? COOP_CART_ON : 0) | (fill << 2) | ((cartTrips & 7) << 5));
}
// ---- boss clock + Boss Gong rematch (Dec 7) ----
void mhcBossClockGet(u8* on, u16* left, u16* backFloor) {
    int l = bossClock < 0 ? 0 : bossClock > 65535 ? 65535 : bossClock;
    *on = (u8)(bossActive && bossClockOn);
    *left = (u16)l;
    *backFloor = (u16)(bossBackFloor > 0 && curCave == bossBackCave ? bossBackFloor : 0);
}
void mhcBossSync(bool on, int left, int backFloor) {
    if (backFloor >= 0) { bossBackFloor = backFloor; bossBackCave = curCave; }
    if (!bossActive) { bossClockOn = false; return; }
    if (left < 0) left = 0;
    if (left > BOSS_TIME_SECS * 60) left = BOSS_TIME_SECS * 60;
    bossClock = left;
    if (on && !bossClockOn) {
        playSfx(SFX_BOSS_START);
        setToast("FIGHT! %s: %s", bmName(bmMechOf(curCave)), bmHint(bmMechOf(curCave)));
    }
    bossClockOn = on;
}
void mhcBossClockStart(void) { bossClockStart(); }
void mhcBossFailed(int floor) { bossKnockedBack(floor); }
bool mhcBossRetryReady(void) { return bossRetryReady(); }
void mhcBossRetry(void) { bossRetry(); }
void mhcBossGongRung(void) {
    gongRingAge = 0;
    if (bossRetryReady() && c3InCave()) playSfx(SFX_GONG);     // you hear it from the cave
    else playSfx(SFX_CURSOR);
}
#endif  // COOP bridge

static void singleTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    int d = comboDamage(tapDamage());
    lastDigFrame = frameCount;                      // your pets join in (Pets tab: Mining)
    comboHit(cx, cy, 100);
    hitBlock(cx, cy, d);
    shockwave(cx, cy, d);
}
static void holdTapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS || grid[cy][cx] == EMPTY) return;
    int d = comboDamage(holdDamage());
    lastDigFrame = frameCount;
    comboHit(cx, cy, COMBO_HOLD_WEIGHT);
    hitBlock(cx, cy, d);
    shockwave(cx, cy, d);
}

// ===================================================================
//  Marketplace, Shop, Alchemist, Rebirth
// ===================================================================
#include "gemcutter.h"                 // the Gem Cutter: Perfect gems for the tools

static void sellAll(void) {
    long long total = sellTotal();
    for (int t = STONE; t < NUM_TYPES; t++) inventory[t] -= invFree(t);   // trade-locked ore stays
    if (total > 0) {
        addMoney(total);
        statEarned += total;
        noteSale(total);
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
// price. Every ore has its own switch in the Bag tab. One you never touched
// follows the default: the ores your next tool in this world needs stay, as many
// as it takes, the rest goes. Keep more than that by default (potions, other
// worlds' tools) and the cart hauls off half a bag at a time.
// Select = the whole cart on/off.
static int cartPct(void) { return CART_BASE_PCT + 5 * upgradeLevel[UP_CART]; }
static int cartToolNeed(int t) {                   // how many of an ore your next tool here takes (rough gems too)
    int tier = nextPickIn(curCave), keep = 0;
    if (tier < 0) return 0;
    for (int j = 0; j < PICK_ORES; j++) if (PICKS[tier].ing[j][0] == t && PICKS[tier].ing[j][1] > keep) keep = PICKS[tier].ing[j][1];
    if (PICKS[tier].gem[0] == t && gemShort(tier) > 0) keep += (gemShort(tier) + 1) * GEM_ORE;   // what its gems take + a spare cut
    return keep;
}
static int cartKeep(int t) {                       // what the cart leaves of an ore
    return cartRule[t] == CART_SELL ? 0 : cartRule[t] == CART_KEEP ? inventory[t] : cartToolNeed(t);
}
static bool cartSells(int t) { return cartRule[t] == CART_AUTO ? cartToolNeed(t) == 0 : cartRule[t] == CART_SELL; }   // its switch
static void cartOreToggle(int t) {                 // an ore's own switch (Bag page)
    cartRule[t] = cartSells(t) ? CART_KEEP : CART_SELL;
    cartWarned = false;
    playSfx(SFX_TAB);
    saveDirty = true;
}
// One trip: sells all it doesn't leave you. False: there was nothing to sell
static bool cartSell(void) {
    int n = 0;
    double sum = 0;
    for (int t = STONE; t < NUM_TYPES; t++) {
        int sell = invFree(t) - cartKeep(t);
        if (sell <= 0) continue;
        sum += (double)sell * orePriceX100(t) / 100.0;
        n += sell;
        inventory[t] -= sell;
    }
    if (n == 0) return false;
    double v = sum * (double)valuePermille() / 1000.0 * cartPct() / 100.0;
    long long total = v > (double)MONEY_CAP ? MONEY_CAP : (long long)v;
    addMoney(total);
    statEarned += total;
    noteSale(total);
    questEvent(Q_EARN, -1, total);
    playSfx(SFX_SELL);
    cartTimer = 1;
    cartTrips++;                                  // the 3D cart makes its trip (cart3d.c)
    setToast("Mine cart sold %d ore for $%s", n, moneyStr(total));
    saveDirty = true;
    return true;
}
// Off to world c: the cart sells first if ore pays less there or the bag won't fit (the Fur-Lined
// Pack and Nebula Pouch only work in their world), so what you dug here gets this world's price
static void cartLeaveWorld(int c) {
    if (upgradeLevel[UP_CART] <= 0 || !cartOn || c == curCave) return;
    if (CAVES[c].valuePct < cave()->valuePct || backpackCount() >= backpackCapIn(c)) cartSell();
}
static void cartToggle(void) {                      // the auto-sell switch (Select, Home page)
    if (upgradeLevel[UP_CART] <= 0) { setToast("Buy the Mine Cart upgrade in the Shop to auto-sell"); playSfx(SFX_DENY); return; }
    cartOn = !cartOn;
    setToast(cartOn ? "Mine cart ON: auto-sells a full backpack" : "Mine cart OFF: your ore stays for crafting");
    playSfx(SFX_TAB);
    saveDirty = true;
}
static void cartTick(void) {
    if (cartTimer > 0 && ++cartTimer >= DEPTH_CART_TRIP) cartTimer = 0;
    if (upgradeLevel[UP_CART] <= 0 || !cartOn) return;
    if (backpackCount() < backpackCap()) { cartWarned = false; return; }
    if (!cartSell() && !cartWarned) {  // nothing it may sell: leave it all
        bool yours = false;
        for (int t = STONE; t < NUM_TYPES; t++) if (inventory[t] > 0 && cartRule[t] == CART_KEEP) yours = true;
        if (yours) setToast("Bag full! You told the cart to keep these ores");
        else setToast("Cart kept your %s ores. Sell or craft!", nextPickIn(curCave) >= 0 && PICKS[nextPickIn(curCave)].drill ? "drill" : "pickaxe");
        cartWarned = true;
    }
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
    if (count > invFree(type)) count = invFree(type);
    if (count <= 0) { setToast("That ore is on the trade table"); return; }
    long long total = worthOf(type, count);
    inventory[type] -= count;
    addMoney(total);
    statEarned += total;
    noteSale(total);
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
    upEver[id] = true;
    playSfx(SFX_BUY);
    setToast("%s upgraded!", UPGRADES[id].name);
    if (id == UP_SPEED && upgradeLevel[id] == 1) setToast("Fast Clicks unlocked! Hold the stylus.");
    saveDirty = true;
}

// X in the Shop: as many levels as you can afford, in one go
static void buyUpgradeMax(int id) {
    int before = upgradeLevel[id];
    if (before >= upgradeMax(id)) { setToast("Already maxed"); playSfx(SFX_DENY); return; }
    long long spent = 0;
    while (upgradeLevel[id] < upgradeMax(id) && money >= upgradeCost(id)) {
        long long c = upgradeCost(id);
        money -= c; spent += c;
        upgradeLevel[id]++;
    }
    int got = upgradeLevel[id] - before;
    if (got == 0) { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    upEver[id] = true;
    playSfx(SFX_BUY);
    setToast("%s +%d level%s for $%s", UPGRADES[id].name, got, got == 1 ? "" : "s", moneyStr(spent));
    if (id == UP_SPEED && before == 0) setToast("Fast Clicks unlocked! Hold the stylus.");
    saveDirty = true;
}

static void fmtTenths(char* out, size_t n, int tenths) {
    snprintf(out, n, "%d.%d", tenths / 10, tenths % 10);
}

// ---- The Shop's tabs (to-do 57, chase Dec 17) ----
// Mining / Loot / Extras hold the upgrades every Shop sells, Special holds this world's own,
// Tools is the pickaxe (drill) forge. Every tab fits on one screen: no scrolling.
enum { ST_MINING, ST_LOOT, ST_EXTRAS, ST_SPECIAL, ST_TOOLS, NUM_STABS };
typedef struct { u8 tab; const char* stat; const char* blurb; } UpgradeText;   // blurb: 2 lines of the detail card
static const UpgradeText UP_TEXT[NUM_UPGRADES] = {
    [UP_PACK]      = { ST_LOOT,   "Backpack space",     "Carry more ore before you have to sell." },
    [UP_DAMAGE]    = { ST_MINING, "Tap & hold damage",  "Every tap and held tap hits harder." },
    [UP_SPEED]     = { ST_MINING, "Held taps / second", "Hold the stylus to keep on tapping." },
    [UP_HOLDDMG]   = { ST_MINING, "",                   "" },   // retired, never shown
    [UP_CRIT]      = { ST_MINING, "Crit chance",        "More of your taps land a critical hit." },
    [UP_VALUE]     = { ST_LOOT,   "Ore sell value",     "Every ore you sell is worth more." },
    [UP_CART]      = { ST_LOOT,   "Auto-sell price",    "The cart sells a full backpack for you. Select: on/off" },
    [UP_LUCK]      = { ST_LOOT,   "Lucky drop chance",  "Blocks sometimes drop a pricier ore." },
    [UP_CRITPOW]   = { ST_MINING, "Crit damage",        "Critical hits hit even harder." },
    [UP_PETDMG]    = { ST_EXTRAS, "Pet damage",         "Your pets hit blocks harder." },
    [UP_CHEST]     = { ST_LOOT,   "Chest chance",       "Treasure chests show up on more floors." },
    [UP_WALK]      = { ST_EXTRAS, "Walk speed",         "Walk and sprint faster everywhere." },
    [UP_RHYTHM]    = { ST_SPECIAL, "Combo fill speed",  "Your combo meter fills faster. Haven only." },
    [UP_POLISH]    = { ST_SPECIAL, "Ore sells for",     "Polished ore sells for more. Haven only." },
    [UP_TEMPER]    = { ST_SPECIAL, "Tap damage",        "Cinda's steel hits harder. Crimson only." },
    [UP_MOLTEN]    = { ST_SPECIAL, "Crit power",        "Crits hit harder in the heat. Crimson only." },
    [UP_FURPACK]   = { ST_SPECIAL, "Extra backpack",    "Fur lining makes room for more. Frost only." },
    [UP_WARMERS]   = { ST_SPECIAL, "Held tap speed",    "Warm hands tap faster. Frost only." },
    [UP_SPOREFEED] = { ST_SPECIAL, "Pet damage",        "Well-fed pets hit harder. Fungal only." },
    [UP_TRUFFLE]   = { ST_SPECIAL, "Lucky drops",       "Sniff out pricier ore. Fungal only." },
    [UP_STARCHART] = { ST_SPECIAL, "Crit chance",       "Read the stars for more crits. Celestial only." },
    [UP_METEOR]    = { ST_SPECIAL, "Boss damage",       "Bosses take more damage. Celestial only." },
    [UP_STEADY]    = { ST_MINING, "Combo drain",        "Your combo meter drains slower." },
    [UP_SLAYER]    = { ST_MINING, "Boss damage",        "Hit boss rocks harder and beat the 60 s clock." },
    [UP_HAGGLE]    = { ST_LOOT,   "Merchant prices",    "The traveling merchant gives you a better deal." },
    [UP_BOUNTY]    = { ST_LOOT,   "Quest cash",         "Quest Board cash rewards pay out more." },
    [UP_BREW]      = { ST_EXTRAS, "Potion time",        "Every potion you drink lasts longer." },
    [UP_TACKLE]    = { ST_EXTRAS, "Bite wait",          "Fish bite sooner at the river dock." },
    [UP_TREASMAP]  = { ST_SPECIAL, "Chest cash",        "Haven's chests hold more cash. Haven only." },
    [UP_BELLOWS]   = { ST_SPECIAL, "Held tap damage",   "Held taps hit harder. Crimson only." },
    [UP_SKATES]    = { ST_SPECIAL, "Walk speed",        "Glide over the ice faster. Frost only." },
    [UP_STEW]      = { ST_SPECIAL, "Potion timers",     "Potions tick down slower. Fungal only." },
    [UP_NEBULA]    = { ST_SPECIAL, "Extra backpack",    "A pouch bigger inside than out. Celestial only." },
};
static int upgradeTab(int id) { return UPGRADES[id].onlyIn ? ST_SPECIAL : UP_TEXT[id].tab; }
static bool upgradeIsNew(int id) { return id >= UP_STEADY; }   // the to-do 57 upgrades get a NEW tag until first bought
static int upgradesInTab(int tab, int* ids) {       // the tab's upgrades in Shop order; returns how many
    int n = 0;
    for (int i = 0; i < NUM_UPGRADES; i++)
        if (upgradeVisible(i) && upgradeTab(i) == tab) { if (ids) ids[n] = i; n++; }
    return n;
}
static int shopBuyFlash;                                 // frames the detail card glows after a buy

// What upgrade id does at level lv, short enough for the detail card's now / next boxes
static void upgradeValue(int id, int lv, char* out, size_t n) {
    switch (id) {
        case UP_PACK:      snprintf(out, n, "%d", packCapAt(lv)); break;
        case UP_DAMAGE:    fmtTenths(out, n, scaleDmg(tapDmgAt(lv))); break;
        case UP_SPEED:     if (lv == 0) snprintf(out, n, "off"); else snprintf(out, n, "%d.%d", rateTenthsAt(lv) / 10, rateTenthsAt(lv) % 10); break;
        case UP_CRIT:      snprintf(out, n, "%d.%d%%", critAt(lv) / 10, critAt(lv) % 10); break;
        case UP_VALUE:     snprintf(out, n, "%d%%", valueAt(lv) / 10); break;
        case UP_CART:      if (lv == 0) snprintf(out, n, "off"); else snprintf(out, n, "%d%%", CART_BASE_PCT + 5 * lv); break;
        case UP_LUCK:      snprintf(out, n, "+%d.%d%%", LUCK_UP_PERMILLE * lv / 10, LUCK_UP_PERMILLE * lv % 10); break;
        case UP_CRITPOW:   snprintf(out, n, "x%d", CRIT_MULT + CRIT_POWER_PER * lv); break;
        case UP_PETDMG:    snprintf(out, n, "+%d%%", PET_TRAIN_PCT * lv); break;
        case UP_CHEST:     snprintf(out, n, "%d%%", CHEST_FLOOR_PCT + CHEST_UP_PCT * lv); break;
        case UP_WALK:      fmtTenths(out, n, walkTenthsAt(lv)); break;
        case UP_RHYTHM:    snprintf(out, n, "+%d%%", RHYTHM_PCT * lv); break;
        case UP_POLISH:    snprintf(out, n, "+%d%%", POLISH_PCT * lv); break;
        case UP_TEMPER:    snprintf(out, n, "+%d%%", TEMPER_PCT * lv); break;
        case UP_MOLTEN:    snprintf(out, n, "+x%d", MOLTEN_PER * lv); break;
        case UP_FURPACK:   snprintf(out, n, "+%d", FURPACK_PER * lv); break;
        case UP_WARMERS:   snprintf(out, n, "+%d%%", WARMERS_PCT * lv); break;
        case UP_SPOREFEED: snprintf(out, n, "+%d%%", SPOREFEED_PCT * lv); break;
        case UP_TRUFFLE:   snprintf(out, n, "+%d%%", TRUFFLE_PERMILLE * lv / 10); break;
        case UP_STARCHART: snprintf(out, n, "+%d.%d%%", STARCHART_PERMILLE * lv / 10, STARCHART_PERMILLE * lv % 10); break;
        case UP_METEOR:    snprintf(out, n, "+%d%%", METEOR_PCT * lv); break;
        case UP_STEADY:    snprintf(out, n, "-%d%%", STEADY_PCT * lv); break;
        case UP_SLAYER:    snprintf(out, n, "+%d%%", SLAYER_PCT * lv); break;
        case UP_HAGGLE:    snprintf(out, n, "-%d%%", HAGGLE_PCT * lv); break;
        case UP_BOUNTY:    snprintf(out, n, "+%d%%", BOUNTY_PCT * lv); break;
        case UP_BREW: {    int sec = POTION_FRAMES / 60 * (100 + BREW_PCT * lv) / 100;
                           snprintf(out, n, "%d:%02d", sec / 60, sec % 60); break; }
        case UP_TACKLE:    snprintf(out, n, "-%d%%", TACKLE_PCT * lv); break;
        case UP_TREASMAP:  snprintf(out, n, "+%d%%", TREASMAP_PCT * lv); break;
        case UP_BELLOWS:   snprintf(out, n, "+%d%%", BELLOWS_PCT * lv); break;
        case UP_SKATES:    snprintf(out, n, "+%d.%d", SKATES_TENTHS * lv / 10, SKATES_TENTHS * lv % 10); break;
        case UP_STEW:      snprintf(out, n, "-%d%%", STEW_PCT * lv); break;
        case UP_NEBULA:    snprintf(out, n, "+%d", NEBULA_PER * lv); break;
        default:           out[0] = '\0';
    }
}

static bool canCraft(int id) {
    if (id < 0 || id >= NUM_CRAFTABLE) return false;     // merchant-only potion
    for (int j = 0; j < 4; j++)
        if (RECIPES[id].ing[j][1] > 0 && invFree(RECIPES[id].ing[j][0]) < RECIPES[id].ing[j][1]) return false;
    return true;
}

static void craftPotion(int id) {
    if (!canCraft(id)) { setToast("Missing ingredients"); playSfx(SFX_DENY); return; }
    for (int j = 0; j < 4; j++)
        if (RECIPES[id].ing[j][1] > 0) inventory[RECIPES[id].ing[j][0]] -= RECIPES[id].ing[j][1];
    bool twice = runMod == MOD_BREW && rand() % 100 < modExtra(MOD_BREW, modLevel[MOD_BREW]);   // Brewmaster: a second bottle
    potions[id] += twice ? 2 : 1;
    statPotions++;
    questEvent(Q_POTIONS, -1, 1);
    playSfx(SFX_POTION);
    setToast(twice ? "Double brew! 2x %s" : "Crafted: %s", RECIPES[id].name);
    saveDirty = true;
}

static long long questCash(const Quest* q) {   // Bounty Hunter: quest cash rewards pay more
    long long c = q->cash;
    if (q == &quests[QUEST_BIG] && !q->claimed && bigCash() > c) c = bigCash();   // the Big Job pays for the depth you're at now
    c = c * (100 + BOUNTY_PCT * upgradeLevel[UP_BOUNTY]) / 100;
    return c > MONEY_CAP ? MONEY_CAP : c;
}
static int potionFrames(void) {         // one drink's time: 15 minutes + Long Brew + Brewmaster mod (V1.7.0)
    return POTION_FRAMES * (100 + BREW_PCT * upgradeLevel[UP_BREW]) / 100 * runModPct(MOD_BREW) / 100;
}
static void drinkPotion(int id) {
    if (potions[id] <= 0) { setToast("You don't have that potion"); return; }
    int k = RECIPES[id].kind, m = RECIPES[id].mult;
    if (potFrames[k] > 0 && potMult[k] > m) { setToast("A stronger potion is active"); return; }
    if (potFrames[k] > 0 && potMult[k] == m) {                      // the same potion again: stacks its time, up to 4x
        int one = potionFrames();
        if (potFrames[k] > one * (POTION_STACK - 1)) { setToast("Already stacked %dx (max)", POTION_STACK); playSfx(SFX_DENY); return; }
        potions[id]--;
        potFrames[k] += one;
        int st = (potFrames[k] + one - 1) / one, mins = (potFrames[k] + 3599) / 3600;
        setToast("%s x%d stacked %dx: %d minutes left", KIND_LABELS[k], m, st, mins);
        saveDirty = true;
        return;
    }
    potions[id]--;
    potMult[k] = m;
    potFrames[k] = potionFrames();
    setToast("%s x%d for %d minutes", KIND_LABELS[k], m, (potFrames[k] + 3599) / 3600);
    saveDirty = true;
}

static void doRebirth(void) {
    long long paid = rebirthCost();                // (Head Start gives back a share of it)
    worldKey[rebirthKeyWorld()] = KEY_USED;    // the key opens the way (after the 5th rebirth, a used Celestial Key still counts)
    rebirths++;
    bossBackFloor = 0;                 // a fresh run: no boss is waiting for a rematch
    bossClockOn = false;
    if (runTimed && (bestRebirthFrames == 0 || runFrames < bestRebirthFrames)) bestRebirthFrames = runFrames;
    runFrames = 0;
    runTimed = true;
#if !REBIRTH_KEEPS_PICKAXE
    for (int i = 1; i < NUM_PICKS; i++) pickOwned[i] = false;
    pickRefresh();
#endif
#if !REBIRTH_KEEPS_PETS
    for (int i = 0; i < NUM_PETS; i++) petOwned[i] = false;
#endif
    petActive = -1;                    // pets rest after a rebirth (re-equip in the Shop)
    petActive2 = -1;
    money = 0;
    for (int t = 0; t < NUM_TYPES; t++) inventory[t] = 0;   // (the gem pouch and your tries stay, like the tools)
    gemCutStop(false);
    for (int u = 0; u < NUM_UPGRADES; u++) upgradeLevel[u] = 0;
#if !REBIRTH_KEEPS_POTIONS
    for (int p = 0; p < NUM_POTIONS; p++) potions[p] = 0;
    for (int k = 0; k < NUM_PKINDS; k++) { potFrames[k] = 0; potMult[k] = 0; }
#endif
    for (int c = 0; c < NUM_CAVES; c++) { caveFloor[c] = CAVES[c].minFloor; floorBannered[c] = CAVES[c].minFloor - 1; }
    // straight to the world this rebirth just unlocked (co-op: the host's world, its floor goes to everyone)
    curCave = rebirths < NUM_CAVES ? rebirths : 0;
    floorNum = caveFloor[curCave];
    menu = MENU_NONE;
    invOpen = false;
    scene = SCENE_TOWN;
    playerX = 200.0f;
    townArea = 0;
    jumpH = jumpV = 0.0f;
    cartTimer = 0;
    comboMeter = 0;
    depthScroll = 1.0f;
    int shards = SHARDS_PER_REBIRTH;
    if (runMod == MOD_HARD) shards += modExtra(MOD_HARD, modLevel[MOD_HARD]);   // you made it through a Hardcore run
    starShards += shards;
    runMod = pendingMod;                           // the modifier picked at the guide lasts this whole run (the first floor included)
    pendingMod = -1;
    bossActive = false;
    generateFloor();
    questRefresh();
    if (runMod == MOD_START) money = paid * modValue(MOD_START, modLevel[MOD_START]) / 100;
    if (rebirths < NUM_CAVES) setToast("REBORN! Welcome to %s   +%d Star Shards", CAVES[rebirths].name, shards);
    else setToast("REBORN! Rebirth #%d   +%d Star Shards", rebirths, shards);
    saveDirty = true;
}

static void startRebirth(void) {
    if (coopBlockRebirth()) { roomPrompt = PROMPT_NONE; return; }   // co-op: both players must be ready
    roomPrompt = PROMPT_NONE;
    fxTimer = 1;
    playExplosion();
    if (scene == SCENE_ROOM && gfx3dReady() && c3Room() == ROOM_REBIRTH) {   // 3D: turn round to watch the blast go up
        c3p.yaw = (float)M_PI;                  // from the guide's dais toward the rune circle
        c3p.pitch = 0.22f;
    }
}

// Saying "No" just closes the prompt: you stay in the Rebirth Room and keep
// your floor (chase, item 45; it used to drop you back to floor 76).
static void declineRebirth(void) {
    roomPrompt = PROMPT_NONE;
    playSfx(SFX_TAB);
}

// ===================================================================
//  Pickaxes, pets, achievements (logic)
// ===================================================================
// A tool can be forged once it's the next one of its world's set, the ores are in your backpack,
// its Perfect gems are in the pouch (gemShort)
static bool pickHasOres(int tier) {
    for (int j = 0; j < PICK_ORES; j++)
        if (PICKS[tier].ing[j][1] > 0 && invFree(PICKS[tier].ing[j][0]) < PICKS[tier].ing[j][1]) return false;
    return true;
}
// ...and the money (PICK_COST) is in your pocket
static bool canCraftPick(int tier) {
    if (tier < 1 || tier >= NUM_PICKS || nextPickIn(PICKS[tier].world) != tier) return false;
    return pickHasOres(tier) && gemShort(tier) == 0 && money >= PICK_COST[tier];
}

static void craftPick(int tier) {
    if (tier < 1 || tier >= NUM_PICKS) return;
    const char* kind = PICKS[tier].drill ? "drill" : "pickaxe";
    if (pickOwned[tier]) { setToast("You already have this %s", kind); return; }
    int nx = nextPickIn(PICKS[tier].world);
    if (nx != tier && nx >= 0) { setToast("Forge the %s first", PICKS[nx].name); return; }
    if (!canCraftPick(tier)) {
        bool ores = pickHasOres(tier);
        int gems = gemShort(tier);
        if (gems > 0 && !ores)                setToast("Missing ores and %d Perfect %s gem%s", gems, BLOCKS[PICKS[tier].gem[0]].name, gems == 1 ? "" : "s");
        else if (gems > 0)                    setToast("Cut %d Perfect %s gem%s at the Gem Cutter", gems, BLOCKS[PICKS[tier].gem[0]].name, gems == 1 ? "" : "s");
        else if (!ores && money < PICK_COST[tier]) setToast("Missing ores and $%s", moneyStr(PICK_COST[tier] - money));
        else if (!ores)                       setToast("Missing ores");
        else                                  setToast("You need $%s more", moneyStr(PICK_COST[tier] - money));
        playSfx(SFX_DENY);
        return;
    }
    for (int j = 0; j < PICK_ORES; j++)
        if (PICKS[tier].ing[j][1] > 0) inventory[PICKS[tier].ing[j][0]] -= PICKS[tier].ing[j][1];
    gemsCut[PICKS[tier].gem[0]] -= PICKS[tier].gem[1];
    money -= PICK_COST[tier];
    int held = pickTier;
    pickOwned[tier] = true;
    pickRefresh();
    statPicks++;
    if (picksOwnedCount() > statBestPick) statBestPick = picksOwnedCount();
    playSfx(SFX_POTION);
    if (pickTier != held) setToast("Forged the %s! It's in your hand", PICKS[tier].name);
    else                  setToast("Forged the %s! (perk added)", PICKS[tier].name);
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

// Pets tab (bottom screen): send a following pet to rest
static void petRest(int id) {
    if (id < 0 || id >= NUM_PETS || !petOwned[id]) return;
    if (petActive == id) {
        petActive = petActive2;              // the second pet moves up to slot 1
        petActive2 = -1;
        petCallHold[0] = petCallHold[1]; petCallHold[1] = 0;
        if (petActive >= 0) { petBX = pet2BX; petBY = pet2BY; petTopX = pet2TopX; petTX = pet2TX; petTY = pet2TY; petTimer = pet2Timer; }
    } else if (petActive2 == id) { petActive2 = -1; petCallHold[1] = 0; }
    else return;
    setToast("%s is resting", PETS[id].name);
    saveDirty = true;
}
// Pets tab: Call. A resting pet comes out to follow you; a following one drops its block
// and hurries back to your side (pops over if it's far), then stays a moment
static void petCall(int id) {
    if (id < 0 || id >= NUM_PETS || !petOwned[id]) return;
    int slot = petActive == id ? 0 : petActive2 == id ? 1 : -1;
    if (slot < 0) { petCallOut(id, false); saveDirty = true; return; }
    petCallHold[slot] = PET_CALL_HOLD;
    if (slot == 0) petTX = -1; else pet2TX = -1;
    actors3dPetCall(slot);
    setToast("%s comes running!", PETS[id].name);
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
    if (coopTradePetLocked(id)) { setToast("%s is on the trade table", PETS[id].name); playSfx(SFX_DENY); return; }   // (a trade can't bring one you already have)
    if (money < PETS[id].cost) { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    money -= PETS[id].cost;
    petOwned[id] = true;
    petCallOut(id, true);
    places3dAdoptPet(id);                // 3D: it trots out of Willow's pen to you (gate and all)
    places3dSay(NPC_WILLOW, "Off you go! Say hi to your new friend!");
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
        case ACH_PICK:     return picksOwnedCount() > statBestPick ? picksOwnedCount() : statBestPick;
        case ACH_TOOL:     return ACHS[i].param >= 0 && ACHS[i].param < NUM_PICKS && pickOwned[ACHS[i].param] ? 1 : 0;
        case ACH_PETS:     return petsOwned();
        case ACH_REBIRTHS: return rebirths;
        case ACH_FASTREB:  return bestRebirthFrames > 0 && bestRebirthFrames <= ACHS[i].target * 3600 ? 1 : 0;
        case ACH_BOSSES:   return statBosses;
        case ACH_PETMAX:   { int n = 0; for (int p = 0; p < NUM_PETS; p++) if (petOwned[p] && petLevel(p) >= PET_MAX_LEVEL) n++; return n; }
        case ACH_FISH:     return statFish;
        case ACH_DRIP:     return statDrip;
        case ACH_KEYS:     { int n = 0; for (int c = 0; c < NUM_CAVES; c++) if (worldKey[c] != KEY_NONE) n++; return n; }
        case ACH_CAVEFLOOR: return deepest[ACHS[i].param];   // the deepest display floor reached IN that world
        case ACH_WORLDKEY: return worldKey[ACHS[i].param] != KEY_NONE ? 1 : 0;
        case ACH_MECH:     return statMech[ACHS[i].param];
        case ACH_BIGJOB:   return statBigJobs;
        case ACH_GEMS:     return statGems;
        case ACH_COOP:     return statCoopFloors;
        case ACH_TRADES:   return statTrades;
        case ACH_LOOKS:    return looksCheat ? 0 : looksUnlockedCount();   // the debug "unlock all looks" cheat doesn't count
        case ACH_QUESTS:   return statQuests;
    }
    return 0;
}
static bool achIsCoop(int i) { return ACHS[i].kind == ACH_COOP || ACHS[i].kind == ACH_TRADES; }
static long long achGoal(int i) { return ACHS[i].kind == ACH_FASTREB ? 1 : ACHS[i].target; }

// The achievement that unlocks a look (-1 = none). Worked out once: checkAchievements counts the
// unlocked looks every frame, and comparing every id each time added up.
static int lookAch(int slot, int i) {
    static signed char idx[NUM_LOOK_SLOTS][32];
    static bool built;
    if (!built) {
        for (int s = 0; s < NUM_LOOK_SLOTS; s++) for (int k = 0; k < LOOK_N[s] && k < 32; k++) {
            idx[s][k] = -1;
            if (LOOKS[s][k].kind == UL_ACH)
                for (int a = 0; a < NUM_ACH; a++) if (strcmp(ACHS[a].id, LOOKS[s][k].ach) == 0) { idx[s][k] = (signed char)a; break; }
        }
        built = true;
    }
    return i < 32 ? idx[slot][i] : -1;
}
static int achWorld(int a) {               // the world an achievement belongs to (-1 = any)
    switch (ACHS[a].kind) {
        case ACH_CAVEFLOOR: case ACH_WORLDKEY: case ACH_MECH: return ACHS[a].param;
        case ACH_ORE: { int w = oreHome(ACHS[a].param); return w == 0 && ACHS[a].param >= MITHRIL ? 1 : w; }   // (Haven and Crimson share one ore range)
    }
    return -1;
}

static bool lookUnlocked(int slot, int i) {
    if (slot < 0 || slot >= NUM_LOOK_SLOTS || i < 0 || i >= LOOK_N[slot]) return false;
    const LookInfo* L = &LOOKS[slot][i];
    if (L->kind == UL_FREE || looksCheat) return true;
    switch (L->kind) {
        case UL_ACH:
            return lookAch(slot, i) >= 0 && achDone[lookAch(slot, i)];
        case UL_WORLD:  return L->n < NUM_CAVES && (deepest[L->n] > 0 || curCave == L->n);
        case UL_BOSSES: return statBosses >= L->n;
        case UL_GOLDEN: return statGolden >= L->n;
        case UL_FISH:   return statFish >= L->n;
        case UL_DRIP:   return dripSpecies() >= L->n;
    }
    return false;
}
static int looksUnlockedCount(void) {
    int n = 0;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) for (int i = 0; i < LOOK_N[s]; i++) if (lookUnlocked(s, i)) n++;
    return n;
}
// ===================================================================
//  Pet style (V1.7, idea 9): what your pets wear and the tricks they know (Pets tab > Style;
//  models + tricks in pets3d.c). Only on your own console: teammates see their pets plain.
// ===================================================================
static const struct { const char* name; const char* how; } ACC_INFO[ACC_N] = {
    { "Nothing",         "" },
    { "Bandana",         "Adopt a pet" },
    { "Bow Tie",         "Raise a pet to level 3" },
    { "Party Hat",       "Adopt 4 pets" },
    { "Cool Shades",     "Catch a Drip fish" },
    { "Miner's Helmet",  "Earn the Haven Key" },
    { "Flower Crown",    "Earn the Fungal Key" },
    { "Drip Chain",      "Catch 5 kinds of Drip fish" },
    { "Explorer Hat",    "Adopt a pet in every world" },
    { "Wizard Hat",      "Rebirth for the first time" },
    { "Royal Crown",     "Raise a pet to level 10" },
    { "Halo",            "Raise 5 pets to level 10" },
};
static bool accUnlocked(int k) {
    int best = 0, maxed = 0, worlds = 0;
    for (int p = 0; p < NUM_PETS; p++) if (petOwned[p]) {
        int lv = petLevel(p);
        if (lv > best) best = lv;
        if (lv >= PET_MAX_LEVEL) maxed++;
        worlds |= 1 << PETS[p].world;
    }
    switch (k) {
    case ACC_NONE:     return true;
    case ACC_BANDANA:  return petsOwned() >= 1;
    case ACC_BOWTIE:   return best >= 3;
    case ACC_PARTY:    return petsOwned() >= 4;
    case ACC_SHADES:   return dripSpecies() >= 1;
    case ACC_MINER:    return worldKey[0] != KEY_NONE;
    case ACC_FLOWERS:  return worldKey[3] != KEY_NONE;
    case ACC_CHAIN:    return dripSpecies() >= 5;
    case ACC_EXPLORER: return worlds == (1 << NUM_CAVES) - 1;
    case ACC_WIZARD:   return rebirths >= 1;
    case ACC_CROWN:    return maxed >= 1;
    case ACC_HALO:     return maxed >= 5;
    }
    return false;
}
static const int TRICK_LV[TRICK_N] = { 1, 3, 5, 7, PET_MAX_LEVEL };     // the pet's level that teaches each trick
static const char* trickName(int pet, int trick) {
    static const char* const N[TRICK_STAR] = { "Spin", "Bow", "Wiggle", "Backflip" };
    static const char* const STAR[NUM_PETS] = { "Dig In", "Hang Out", "Ground Pound", "Fire Breath", "Claw Dance", "Ring of Fire", "Tail Chase", "Snowball",
                                                "Head Spin", "Spore Cloud", "Fly Catch", "Loop the Loop", "Moon Jump", "Star Spout", "Rebirth" };
    return trick < TRICK_STAR ? N[trick] : STAR[pet];
}
static int petTricksKnown(int id) {
    int k = 0, lv = petLevel(id);
    for (int t = 0; t < TRICK_N; t++) if (lv >= TRICK_LV[t]) k |= 1 << t;
    return k;
}
static void accsTick(void) {              // announce each new unlock once, one toast at a time like looksTick
    if (frameCount % 30 != 0 || toastTimer > 0) return;
    for (int k = 1; k < ACC_N; k++) {
        if ((accSeen >> k) & 1 || !accUnlocked(k)) continue;
        accSeen |= 1u << k;
        saveDirty = true;
        setToast("New for your pets: %s! (Pets tab > Style)", ACC_INFO[k].name);
        playSfx(SFX_BUY);
        return;
    }
}

static void looksTick(void) {                          // every frame: tell the art what you wear, announce new looks
    bool inWardrobe = menu == MENU_WARDROBE;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) {
        if (!lookUnlocked(s, lookSel[s])) lookSel[s] = 0;
        if (!inWardrobe) wardBrowse[s] = lookSel[s];
    }
    scenerySetLook(lookSel[LOOK_CHAR], lookSel[LOOK_HAT], lookSel[LOOK_OUTFIT]);
    if (frameCount % 30 != 15 || toastTimer > 0) return;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++)
        for (int i = 0; i < LOOK_N[s]; i++) {
            if ((lookSeen[s] >> i) & 1 || !lookUnlocked(s, i)) continue;
            lookSeen[s] |= 1u << i;
            saveDirty = true;
            if (LOOKS[s][i].kind == UL_FREE) continue;
            setToast("New look: %s! Try it on at the Wardrobe", LOOKS[s][i].name);
            playSfx(SFX_BUY);
            return;
        }
}

static void checkAchievements(void) {
    for (int i = 0; i < NUM_ACH; i++)
        if (!achDone[i] && achValue(i) >= achGoal(i)) { achDone[i] = true; achBonusNow = -1; saveDirty = true; }
    // Announce new ones one at a time
    if (toastTimer > 0) return;
    for (int i = 0; i < NUM_ACH; i++)
        if (achDone[i] && !achShown[i]) {
            achShown[i] = true;
            setToast("Achievement: %s! (ore value +%d%% in all)", ACHS[i].name, achBonusPct());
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
                    * (100 + PET_TRAIN_PCT * upgradeLevel[UP_PETDMG] + (hasPerk(PERK_STARPULL) ? STARPULL_PET_PCT : 0)
                       + SPOREFEED_PCT * worldUp(UP_SPOREFEED)) / 100                // + Spore Feed (Fungal)
                    * (potFrames[PK_SPORE] > 0 ? 100 + SPORE_PET_PCT : 100) / 100       // Spore Tea
                    * runModPct(MOD_PETS) / 100;                        // Pet Pals (rebirth modifier)
    bool ab = petAbilityOn(id);
    if (ab && id == PAB_SMASH && ++petHits[id] >= PET_SMASH_EVERY) { petHits[id] = 0; dmg *= PET_SMASH_MULT; }
    if (dmg < 1) dmg = 1;
    if (dmg > DMG_CAP) dmg = DMG_CAP;
    int bt = grid[cy][cx];
    bool broke = petHit(id, cx, cy, (int)dmg, p->canCrit);
    if (!ab) return;
    static const int ox[8] = { 1, -1, 0, 0, 1, 1, -1, -1 }, oy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
    int pct = 0, n = 0;                                  // splash on the blocks around (pct of the hit, n of ox/oy)
    switch (id) {
    case PAB_ECHO:  pct = PET_ECHO_PCT; n = 4; break;
    case PAB_FIRE:  petHit(id, cx - 1, cy, (int)dmg, false); petHit(id, cx + 1, cy, (int)dmg, false); break;
    case PAB_LAVA:  petHit(id, cx, cy - 1, (int)dmg, false); petHit(id, cx, cy + 1, (int)dmg, false); break;
    case PAB_SPORES: if (broke) { pct = PET_SPORE_PCT; n = 4; } break;
    case PAB_NOVA:  pct = PET_NOVA_PCT; n = 8; break;
    case PAB_SNOWBALL:                                   // rolls on into the next block of the row
        if (broke && bt != EMPTY) {
            int dir = (cx < COLS / 2) ? 1 : -1;
            for (int x = cx + dir; x >= 0 && x < COLS; x += dir)
                if (grid[cy][x] != EMPTY) { petHit(id, x, cy, (int)dmg, false); break; }
        }
        break;
    case PAB_EMBER: case PAB_TONGUE: {
        int every = id == PAB_EMBER ? PET_EMBER_EVERY : PET_TONGUE_EVERY;
        if (++petHits[id] < every) break;
        petHits[id] = 0;
        int k = id == PAB_EMBER ? PET_EMBER_N : 1, rx, ry;
        long long d = id == PAB_EMBER ? dmg : dmg * PET_TONGUE_MULT;
        if (d > DMG_CAP) d = DMG_CAP;
        while (k-- > 0) if (randomBlock(&rx, &ry)) petHit(id, rx, ry, (int)d, false);
        break;
    }
    case PAB_HOP: {
        int rx, ry;
        for (int k = 0; k < PET_HOP_N; k++) if (randomBlock(&rx, &ry)) petHit(id, rx, ry, (int)dmg, false);
        break;
    }
    }
    if (pct > 0) {
        int d = (int)(dmg * pct / 100);
        if (d < 1) d = 1;
        for (int k = 0; k < n; k++) petHit(id, cx + ox[k], cy + oy[k], d, false);
    }
}

// Do the pets dig right now? Pets tab on Mining, you're at the floor you're digging and
// swung at it in the last PET_DIG_LINGER frames. Otherwise they just follow you (actors3d.c).
static bool atFloorSpot3(void);
static bool petsDigNow(void) {
    if (petMode == PET_MODE_FOLLOWING) return false;
    if (!gfx3dReady()) return true;                                // (no 3D world: the old 2D pets)
    if (c3Room() != ROOM_NONE || !c3InCave() || !atFloorSpot3()) return false;
    return frameCount - lastDigFrame < PET_DIG_LINGER;
}

// One pet: trails you in town (gap px behind) and mines a block in the cave
static void petTickOne(int id, float gap, float* topX, float* bx, float* by,
                       int* ptx, int* pty, int* timer, bool* faceL) {
    const PetInfo* p = &PETS[id];
    int slot = ptx == &pet2TX;

    // In town it trails behind you
    float want = playerX + (*topX < playerX ? -gap : gap);
    *topX += (want - *topX) * 0.08f;

    // In the cave it flies to a block and chips away at it (only while you dig, see petsDigNow)
    if (floorCleared) return;
    if (!petsDigNow() || petCallHold[slot] > 0) { *ptx = -1; *timer = 0; return; }
    if (*ptx < 0 || grid[*pty][*ptx] == EMPTY) {
        // 3D: a block the pet can reach, near what you're mining (else any block, as in 2D)
        if (!actors3dPetPick(slot, ptx, pty) && !randomBlock(ptx, pty)) { *ptx = -1; return; }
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
    // 3D: the pet only strikes once it is standing at its block (actors3d.c walks / flies it there)
    if (actors3dPetReady(slot, *ptx, *pty, d < 8.0f) && ++*timer >= p->interval) {
        *timer = 0;
        petStrike(id, *ptx, *pty);
        actors3dPetHit(slot);
    }
}

static void petTick(void) {
    for (int k = 0; k < 2; k++) if (petCallHold[k] > 0) petCallHold[k]--;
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
static long long earnHist[INCOME_MINUTES];   // potion-free earnings at the start of each of the last 10 minutes
static long long baseEarned(void) { return statEarned - saleBoostExtra; }   // money earned minus potion/weather sale boosts
static void incomeTick(void) {
    if (frameCount % 3600 != 0) return;      // once a minute
    for (int i = INCOME_MINUTES - 1; i > 0; i--) earnHist[i] = earnHist[i - 1];
    earnHist[0] = baseEarned();
    if (earnHistN < INCOME_MINUTES) earnHistN++;
}
// Sets merchant prices and fish cash, so Money potions and weather are left out of it
static long long incomePerMinute(void) {
    long long rate = 0;
    if (earnHistN >= 2) rate = (baseEarned() - earnHist[earnHistN - 1]) / (earnHistN - 1);
    // never below about two floors' worth of ore per minute (what steady mining earns)
    long long fw = floorWorth() * 2;
    return rate > fw ? rate : fw;
}

// ---- Town weather events ----
static int wxDurSecs(int kind) {              // how long each event lasts (V1.7 Hermes)
    switch (kind) {
    case TOWNWX_GOLDRUSH: return WX_GOLD_SECS;
    case TOWNWX_METEORS:  return WX_METEOR_SECS;
    case TOWNWX_EMBER:    return WX_EMBER_SECS;
    case TOWNWX_AURORA:   return WX_AURORA_SECS;
    case TOWNWX_SPORE:    return WX_SPORE_SECS;
    case TOWNWX_STARFALL: return WX_STARFALL_SECS;
    default:              return WX_MARKET_SECS;
    }
}
static const char* wxEventName(int kind) {    // V1.7 Hermes: every event has a name now
    switch (kind) {
    case TOWNWX_GOLDRUSH: return "Gold Rush";
    case TOWNWX_METEORS:  return "Meteor Shower";
    case TOWNWX_EMBER:    return "Ember Storm";
    case TOWNWX_AURORA:   return "Aurora Night";
    case TOWNWX_SPORE:    return "Spore Bloom";
    case TOWNWX_STARFALL: return "Starfall";
    default:              return "Market Day";
    }
}
// What it does, in a word or two, and its color (HUD, Home page)
static const char* wxTag(int kind, u32* col) {
    switch (kind) {
    case TOWNWX_GOLDRUSH: *col = C2D_Color32(255, 220,  90, 255); return "Ore +50%";
    case TOWNWX_METEORS:  *col = C2D_Color32(255, 170, 120, 255); return "Ore x2";
    case TOWNWX_EMBER:    *col = C2D_Color32(255, 120,  70, 255); return "Crits +20%";
    case TOWNWX_AURORA:   *col = C2D_Color32(130, 240, 190, 255); return "Drip fish up";
    case TOWNWX_SPORE:    *col = C2D_Color32(150, 230, 130, 255); return "Pet XP x2";
    case TOWNWX_STARFALL: *col = C2D_Color32(170, 190, 255, 255); return "More chests";
    default:              *col = C2D_Color32(255, 180, 220, 255); return "25% off";
    }
}
static int wxPickKind(void) {                 // half the time your world's own event, otherwise one that sells ore
    if (rand() % 100 < 50) return WX_WORLD[curCave];
    return rand() % 2 ? TOWNWX_GOLDRUSH : TOWNWX_METEORS;
}
static void startWeather(int kind) {
    wxKind = kind;
    wxTotal = wxFrames = 60 * wxDurSecs(kind);
    switch (kind) {
    case TOWNWX_GOLDRUSH: setToast("GOLD RUSH! Ore sells for +50%% for 3 minutes"); playSfx(SFX_SELL); break;
    case TOWNWX_METEORS:  setToast("METEOR SHOWER! Ore sells for double for 90s"); playSfx(SFX_ALCH_OPEN); break;
    case TOWNWX_EMBER:    setToast("EMBER STORM! +20%% crit chance for 2 minutes"); playSfx(SFX_PORTAL); break;
    case TOWNWX_AURORA:   setToast("AURORA NIGHT! Drip fish are biting"); playSfx(SFX_TAB); break;
    case TOWNWX_SPORE:    setToast("SPORE BLOOM! Pets earn double XP for 2 minutes"); playSfx(SFX_POTION); break;
    case TOWNWX_STARFALL: setToast("STARFALL! New floors hide more treasure chests"); playSfx(SFX_ALCH_OPEN); break;
    default:              setToast("MARKET DAY! The Merchant is here, 25%% off"); playSfx(SFX_SHOP_OPEN); break;
    }
}
static void weatherTick(void) {
    if (wxFrames > 0) {
        int was = wxNow();
        if (--wxFrames == 0) {
            if (was != TOWNWX_NONE) setToast("%s has passed", wxEventName(was));
            wxGap = 60 * (WX_GAP_MIN_SECS + rand() % (WX_GAP_MAX_SECS - WX_GAP_MIN_SECS + 1));
        }
        return;
    }
    if (wxGap <= 0) wxGap = 60 * (WX_GAP_MIN_SECS + rand() % (WX_GAP_MAX_SECS - WX_GAP_MIN_SECS + 1));
    if (--wxGap == 0) startWeather(wxPickKind());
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
enum { FC_ANY, FC_NIGHT, FC_GOLDRUSH, FC_METEORS, FC_HOME };   // when a fish bites (FC_HOME: at night, or during its world's own weather)
enum { FSP_NONE, FSP_RECIPES, FSP_TRIPLE, FSP_CASH, FSP_BREW };        // special catches
typedef struct {
    const char* name;
    u8 r, g, b;
    int weight;         // how often it bites (when it can)
    int zonePct;        // width of the green catch zone (% of the bar): smaller = harder. Steep: 2% less
    int speed;          // or 2 more speed (how fast it darts) costs about 30 catches in 100. Below 26 or past 18
                        // the fish outruns the zone and nobody can land it
    int ore1, min1, max1, ore2, min2, max2;   // ingredients it brings up (ore2 = -1: none)
    u8 cond;            // FC_*: any time, night only, Gold Rush only, Meteor Shower only
    u8 special;         // FSP_*
    bool rare;          // the Golden Lure makes it 3x as likely
    int world;          // home world (CAVES[] index), or -1: bites in every world
} FishInfo;
#define NUM_FISH FISH_SPECIES
#define FISH_CLASSICS 12        // the first 12 bite anywhere; then three per rebirth world: common, rare, signature
#define FISH_PER_WORLD 3
// Same order as fishart.c's models
static const FishInfo FISH[NUM_FISH] = {
    { "Pebble Perch",  150, 150, 165, 30, 34, 10, TIN,       3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false, -1 },
    { "Leadfin Loach", 105, 115, 160, 26, 32, 11, LEAD,      3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false, -1 },
    { "Ruby Minnow",   235,  60,  70, 16, 30, 13, ARDITE,    2, 3, -1,      0, 0, FC_ANY,      FSP_NONE,    false, -1 },
    { "Steel Trout",   170, 185, 210, 12, 29, 13, TITANIUM,  3, 5, -1,      0, 0, FC_ANY,      FSP_NONE,    false, -1 },
    { "Glow Eel",      130, 240, 100,  9, 28, 14, OSMIUM,    2, 4, URANIUM, 1, 3, FC_ANY,      FSP_NONE,    true,  -1 },
    { "Dragon Koi",    230,  70, 180,  5, 28, 16, DRACONIUM, 1, 2, URANIUM, 2, 3, FC_ANY,      FSP_NONE,    true,  -1 },
    { "Golden Carp",   255, 215,  60,  2, 28, 17, -1,        0, 0, -1,      0, 0, FC_ANY,      FSP_RECIPES, true,  -1 },   // a Double + a Triple potion
    { "Moonfin",       175, 195, 255, 10, 29, 13, OSMIUM,    3, 5, URANIUM, 2, 3, FC_NIGHT,    FSP_NONE,    false, -1 },
    { "Lantern Eel",   255, 220, 110,  5, 28, 15, DRACONIUM, 2, 3, OSMIUM,  2, 3, FC_NIGHT,    FSP_NONE,    true,  -1 },
    { "Ghost Pike",    215, 230, 245,  2, 28, 16, -1,        0, 0, -1,      0, 0, FC_NIGHT,    FSP_TRIPLE,  true,  -1 },   // a Triple potion
    { "Gilded Goby",   255, 195,  40, 12, 29, 14, -1,        0, 0, -1,      0, 0, FC_GOLDRUSH, FSP_CASH,    false, -1 },   // coughs up gold coins
    { "Starfall Ray",  255, 140, 100, 10, 28, 16, DRACONIUM, 2, 4, URANIUM, 3, 5, FC_METEORS,  FSP_NONE,    true,  -1 },
    // Crimson
    { "Ember Chub",       214,  82,  45, 34, 32, 12, MITHRIL,   3, 5, -1,         0, 0, FC_ANY,  FSP_NONE, false, 1 },
    { "Magmafin Eel",     235,  75,  60, 11, 29, 14, STARMETAL, 1, 3, VOIDSTONE,  1, 2, FC_ANY,  FSP_NONE, true,  1 },
    { "Cinder Lionfish",  226,  80,  52,  7, 28, 15, -1,        0, 0, -1,         0, 0, FC_HOME, FSP_BREW, true,  1 },   // a bottle of its world's brew
    // Frost
    { "Rimefin Smelt",    195, 230, 250, 34, 31, 12, GLACIUM,   3, 5, -1,         0, 0, FC_ANY,  FSP_NONE, false, 2 },
    { "Aurora Pike",      110, 255, 190, 11, 29, 14, CRYOLITE,  1, 3, RIMESTEEL,  1, 2, FC_ANY,  FSP_NONE, true,  2 },
    { "Crystal Sturgeon", 130, 190, 255,  7, 28, 15, -1,        0, 0, -1,         0, 0, FC_HOME, FSP_BREW, true,  2 },
    // Fungal
    { "Sporecap Carp",    135, 195,  70, 34, 31, 12, SPORITE,   3, 5, -1,         0, 0, FC_ANY,  FSP_NONE, false, 3 },
    { "Venomfin Ray",     160, 215, 100, 11, 29, 14, VENOMITE,  2, 3, LUMINITE,   1, 2, FC_ANY,  FSP_NONE, true,  3 },
    { "Puffcap Blowfish", 222,  60,  56,  7, 28, 15, -1,        0, 0, -1,         0, 0, FC_HOME, FSP_BREW, true,  3 },
    // Celestial
    { "Nebula Guppy",     176, 168, 240, 34, 31, 13, ASTRALITE, 3, 4, -1,         0, 0, FC_ANY,  FSP_NONE, false, 4 },
    { "Stellar Sailfin",  230, 190, 140, 11, 28, 14, SOLARIUM,  1, 3, LUNARITE,   1, 2, FC_ANY,  FSP_NONE, true,  4 },
    { "Comet Angler",     120, 220, 255,  7, 28, 16, -1,        0, 0, -1,         0, 0, FC_HOME, FSP_BREW, true,  4 },
};
static const char* fishName(int i) { return FISH[i].name; }
#define GOBY_CASH_MINUTES 2     // Gilded Goby: cash worth this many minutes of your income
// Fish Log milestones: species caught -> reward (given once)
#define FL_LURE_AT    4         // 4 species: a free Golden Lure
#define FL_POTION_AT  8         // 8 species: a Quintuple Money Potion
enum { FL_LURE = 1, FL_POTION = 2, FL_ANGLER = 4 };   // every species: Master Angler (+5% ore value, golden rod)
// Catching all three of a rebirth world's own fish pays Star Shards, once per world
#define WPOOL_SHARDS     3
static const int FL_WPOOL[5] = { 0, 8, 16, 32, 64 };   // CAVES index -> reward bit (Haven has no fish of its own)

// ---- Drip fish: the rare, flashy version of every species ----
// Shades, a gold chain and shimmering scales. Rarer than the normal fish,
// a little harder to reel in, and it brings up far more.
#define DRIP_PCT            6   // chance a bite is the Drip version (about 1 in 17)
#define DRIP_PCT_LURE      10   // ... with a Golden Lure on
#define DRIP_ORE_MULT       3   // Drip fish bring up 3x the ingredients / cash (Golden Carp and signature fish: 2x)
#define DRIP_BLING_MINUTES  1   // plus its gold chain, worth 1 minute of your income
#define DRIP_ZONE_MINUS     2   // catch zone 2% of the bar narrower
#define DRIP_SPEED_PLUS     1   // and it darts faster
#define DL_LURE_AT          3   // 3 Drip species: 2 Golden Lures (40 casts)
#define DL_CAP_AT           6   // 6 Drip species: the Drip Cap hat (Wardrobe, UL_DRIP)
enum { DL_LURE = 1, DL_CAP = 2, DL_LORD = 4 };         // all species: Drip Lord (another +5% ore value, drip rod)

static int   fishState, fishTimer, fishType;   // fishLure, statFish, fishCaught: with the game state (saved)
static float fishPos, fishVel, fishGoal, zonePos, zoneVel, fishProg, fishBobX;
static char  fishMsg[96];
static bool  fishNew;                           // the fish just landed is new to the log
static int   fishLogSel;
static bool  fishLogFromFishing;                // B in the log goes back to fishing
static bool  fishDrip;                          // the hooked / landed fish is the Drip version
static bool  dripNew;                           // ... and new to the Drip Log
static int   fishLogPage;                       // 0 Fish Log, 1 Drip Log (L/R)
static bool  dripCharmed;                       // the fish on the line came to the Drip Charm
static float fishCastDist = 5, fishCastSide;    // 3D: where the bobber landed (units out / to the right)
static int   fishLanded3D, fishLost3D;          // 3D: counters that start the catch leap / escape splash

static int dripSpecies(void) {
    int n = 0;
    for (int i = 0; i < NUM_FISH; i++) if (dripCaught[i] > 0) n++;
    return n;
}
static const char* dripName(int i) {
    static char b[2][32];
    static int k;
    k ^= 1;
    snprintf(b[k], sizeof(b[k]), "Drip %s", FISH[i].name);
    return b[k];
}
static const char* hookedName(void) { return fishDrip ? dripName(fishType) : FISH[fishType].name; }
static int fishZonePct(int i)  { return FISH[i].zonePct - (fishDrip ? DRIP_ZONE_MINUS : 0); }
static int fishSpeed(int i)    { return FISH[i].speed + (fishDrip ? DRIP_SPEED_PLUS : 0); }

// Hands the fishing state to the 3D view (fish3d.c). Cheap: call it every frame.
void fishSync3D(void) {
    Fish3DState* s = &fish3dState;
    s->active   = townArea == 2 && (menu == MENU_FISH || (menu == MENU_FISHLOG && fishLogFromFishing));
    s->state    = fishState;
    s->timer    = fishTimer;
    s->castDist = fishCastDist;
    s->castSide = fishCastSide;
    s->species  = fishType;
    if (fishType >= 0) { s->r = FISH[fishType].r; s->g = FISH[fishType].g; s->b = FISH[fishType].b; s->rare = FISH[fishType].rare; }
    s->drip     = fishType >= 0 && fishDrip;
    s->fishPos  = fishPos;
    s->fishVel  = fishVel;
    s->zonePos  = zonePos;
    s->zoneW    = fishType >= 0 ? fishZonePct(fishType) / 100.0f : 0.2f;
    s->progress = fishProg;
    s->landed   = fishLanded3D;
    s->lost     = fishLost3D;
    s->goldRod  = (fishRewards & FL_ANGLER) != 0;
    s->dripRod  = (dripRewards & DL_LORD) != 0;
    s->showSp   = menu == MENU_FISHLOG && townArea == 2 ? fishLogSel : -1;      // the Fish Log's showcase on the top screen
    s->showDrip = fishLogPage == 1;
    s->showDark = (fishLogPage == 1 ? dripCaught[fishLogSel] : fishCaught[fishLogSel]) <= 0;
}

// Co-op: hands your fishing game to coop.c, which sends it to the teammates so they see
// your rod, line, bobber, bites and catches from their side of the dock. Every frame.
static void fishSyncCoop(void) {
    const Fish3DState* s = &fish3dState;
    CoopFish f;
    memset(&f, 0, sizeof f);
    f.active = s->active;
    f.state = (u8)s->state;
    f.timer = (u8)(s->timer < 0 ? 0 : s->timer > 255 ? 255 : s->timer);
    f.species = (s8)s->species;
    f.r = s->r; f.g = s->g; f.b = s->b;
    f.drip = s->drip; f.rare = s->species >= 0 && s->rare; f.goldRod = s->goldRod; f.dripRod = s->dripRod;
    f.landed = (u8)s->landed; f.lost = (u8)s->lost;
    f.castDist = s->castDist; f.castSide = s->castSide;
    f.fishPos = s->fishPos; f.fishVel = s->fishVel; f.zonePos = s->zonePos; f.zoneW = s->zoneW; f.progress = s->progress;
    coopSetLocalFish(&f);
}
const char* mhcFishName(int species, bool drip) {
    if (species < 0 || species >= NUM_FISH) return "fish";
    return drip ? dripName(species) : FISH[species].name;
}

static bool fishCanBite(int i) {
    switch (FISH[i].cond) {
    case FC_NIGHT:    return sceneryIsNight() || wxNow() == TOWNWX_AURORA;
    case FC_GOLDRUSH: return wxNow() == TOWNWX_GOLDRUSH;
    case FC_METEORS:  return wxNow() == TOWNWX_METEORS;
    case FC_HOME:     return sceneryIsNight() || wxNow() == WX_WORLD[FISH[i].world];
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
        bool inWorld = FISH[i].world < 0 || FISH[i].world == curCave;
        w[i] = (inWorld && fishCanBite(i)) ? FISH[i].weight * 4 * (fishLure > 0 && FISH[i].rare ? 3 : 1) : 0;
        if (curCave > 0 && FISH[i].world < 0 && !FISH[i].rare && FISH[i].cond == FC_ANY) w[i] /= 4;   // Haven's everyday fish are guests out here: over half the bites are the world's own
        tot += w[i];
    }
    int r = rand() % tot;
    for (int i = 0; i < NUM_FISH; i++) { if (r < w[i]) return i; r -= w[i]; }
    return 0;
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
    // all of a world's own fish caught: Star Shards
    for (int w = 0; w < NUM_CAVES; w++) {
        if (!FL_WPOOL[w] || (fishRewards & FL_WPOOL[w])) continue;      // no fish of its own, or already paid
        int tot = 0, got = 0;
        for (int i = 0; i < NUM_FISH; i++) if (FISH[i].world == w) { tot++; if (fishCaught[i] > 0) got++; }
        if (tot && got >= tot) {
            fishRewards |= FL_WPOOL[w];
            starShards += WPOOL_SHARDS;
            setToast("All %s fish caught! +%d Star Shards", CAVES[w].name, WPOOL_SHARDS);
        }
    }
    if (n >= NUM_FISH && !(fishRewards & FL_ANGLER)) {   // Master Angler gets the last word when everything lands at once
        fishRewards |= FL_ANGLER;
        setToast("MASTER ANGLER! Ore sells for +%d%% forever", ANGLER_VALUE_PCT);
    }
}
static void dripLogMilestones(void) {
    int n = dripSpecies();
    if (n >= DL_LURE_AT && !(dripRewards & DL_LURE)) {
        dripRewards |= DL_LURE;
        fishLure += 2 * FISH_LURE_CASTS;
        setToast("Drip Log %d/%d! Reward: 2 Golden Lures", n, NUM_FISH);
    }
    if (n >= DL_CAP_AT && !(dripRewards & DL_CAP)) {
        dripRewards |= DL_CAP;
        setToast("Drip Log %d/%d! Reward: the Drip Cap (Wardrobe)", n, NUM_FISH);
    }
    if (n >= NUM_FISH && !(dripRewards & DL_LORD)) {
        dripRewards |= DL_LORD;
        setToast("DRIP LORD! Ore sells for another +%d%% forever", DRIP_VALUE_PCT);
    }
}
// Fish bring ore up to the backpack; what doesn't fit is sold on the spot. Returns that cash
static long long fishOre(int ore, int n) {
    int room = backpackCap() - backpackCount(), fit = n < room ? n : room > 0 ? room : 0;
    inventory[ore] += fit;
    if (fit == n) return 0;
    long long c = baseWorthOf(ore, n - fit);
    if (c < 1) c = 1;
    addMoney(c);
    statEarned += c;
    return c;
}
static void landFish(void) {
    const FishInfo* f = &FISH[fishType];
    const char* nm = hookedName();
    int mult = fishDrip ? DRIP_ORE_MULT : 1;
    statFish++;
    questEvent(Q_FISH, -1, 1);
    fishNew = fishCaught[fishType] == 0;
    if (fishCaught[fishType] < 2000000000) fishCaught[fishType]++;   // a Drip fish still counts for its species
    dripNew = false;
    if (fishDrip) {
        statDrip++;
        questEvent(Q_DRIP, -1, 1);   // V1.7 daily: a Drip version landed
        dripNew = dripCaught[fishType] == 0;
        if (dripCaught[fishType] < 2000000000) dripCaught[fishType]++;
    }
    fishLanded3D++;
    if (fishLure > 0) fishLure--;             // lures and charms are used up by the fish you land, not the ones that get away
    if (dripCharmed && dripCharm > 0) dripCharm--;
    playSfx(SFX_BUY);
    if (fishDrip) playSfx(SFX_ALCH_OPEN);
    int two = fishDrip ? 2 : 1;
    if (f->special == FSP_RECIPES) {
        for (int k = 0; k < two; k++) { potions[randDouble()]++; potions[randTriple()]++; }
        snprintf(fishMsg, sizeof(fishMsg), "%s! %d Double + %d Triple potion%s", fishDrip ? "DRIP GOLDEN CARP" : "GOLDEN CARP", two, two, fishDrip ? "s" : "");
    } else if (f->special == FSP_TRIPLE) {
        int t = randTriple();
        for (int k = 0; k < mult; k++) potions[k ? randTriple() : t]++;
        if (fishDrip) snprintf(fishMsg, sizeof(fishMsg), "DRIP GHOST PIKE! %d Triple potions", mult);
        else          snprintf(fishMsg, sizeof(fishMsg), "GHOST PIKE! A %s", RECIPES[t].name);
    } else if (f->special == FSP_BREW) {
        int bp = brewPotionOf(f->world);
        if (bp >= 0) {
            potions[bp] += two;
            snprintf(fishMsg, sizeof(fishMsg), "%s! +%d %s", nm, two, RECIPES[bp].name);
        }
    } else if (f->special == FSP_CASH) {
        long long c = niceRound(incomePerMinute() * GOBY_CASH_MINUTES * mult);
        addMoney(c);
        statEarned += c;
        snprintf(fishMsg, sizeof(fishMsg), "%s! It coughed up $%s", nm, moneyStr(c));
    } else {
        int a = (f->min1 + rand() % (f->max1 - f->min1 + 1)) * mult, b = 0;
        if (f->ore2 >= 0) b = (f->min2 + rand() % (f->max2 - f->min2 + 1)) * mult;
        long long sold = fishOre(f->ore1, a) + (b > 0 ? fishOre(f->ore2, b) : 0);
        int n = b > 0 ? snprintf(fishMsg, sizeof(fishMsg), "%s! +%d %s, +%d %s", nm, a, BLOCKS[f->ore1].name, b, BLOCKS[f->ore2].name)
                      : snprintf(fishMsg, sizeof(fishMsg), "%s! +%d %s", nm, a, BLOCKS[f->ore1].name);
        if (sold > 0 && n < (int)sizeof(fishMsg)) snprintf(fishMsg + n, sizeof(fishMsg) - n, " (bag full: $%s)", moneyStr(sold));
    }
    if (fishDrip) {                           // the gold chain: a little extra cash on every Drip fish
        long long c = niceRound(incomePerMinute() * DRIP_BLING_MINUTES);
        addMoney(c);
        statEarned += c;
    }
    if (fishNew) {
        setToast("NEW FISH! %s added to your Fish Log (%d/%d)", f->name, fishSpecies(), NUM_FISH);
        fishLogMilestones();                  // a milestone toast replaces the "new fish" one
    }
    if (dripNew) {
        setToast("NEW DRIP FISH! %s added to your Drip Log (%d/%d)", nm, dripSpecies(), NUM_FISH);
        dripLogMilestones();
    } else if (fishDrip && !fishNew) {
        setToast("DRIP! %s landed, %dx rewards + its gold chain", nm, f->special == FSP_RECIPES || f->special == FSP_BREW ? two : mult);
    }
    saveDirty = true;
}
static void openFishLog(bool fromFishing) {
    menu = MENU_FISHLOG;
    fishLogFromFishing = fromFishing;
    invOpen = false;
    playSfx(SFX_TAB);
}
#define FL_COLS   6
#define FL_CELL_W 49
#define FL_CELL_H 28
static void fishCell(int i, int* x, int* y) {      // where fish i sits on the Fish Log page
    int c = i % FL_COLS, r = i / FL_COLS;
    *x = 6 + c * 51 + (c >= FISH_PER_WORLD ? 4 : 0);
    *y = 29 + r * 30 + (r >= 2 ? (r - 1) * 12 : 0);
}
static void fishLogTick(u32 kDown) {
    // all 24 on one page: 4 rows of 6 (the last two rows are the four worlds' own fish)
    int s0 = fishLogSel, c = fishLogSel % FL_COLS, r = fishLogSel / FL_COLS, rows = NUM_FISH / FL_COLS;
    if (kDown & KEY_DUP)    r = (r + rows - 1) % rows;
    if (kDown & KEY_DDOWN)  r = (r + 1) % rows;
    if (kDown & KEY_DLEFT)  c = (c + FL_COLS - 1) % FL_COLS;
    if (kDown & KEY_DRIGHT) c = (c + 1) % FL_COLS;
    fishLogSel = r * FL_COLS + c;
    if (kDown & (KEY_L | KEY_R)) { fishLogPage ^= 1; playSfx(SFX_TAB); }   // Fish Log <-> Drip Log
    if (kDown & KEY_TOUCH) {                                               // touch a page tab or a fish
        touchPosition t;
        hidTouchRead(&t);
        if (t.py < 26) { int p = t.px < 160 ? 0 : 1; if (p != fishLogPage) { fishLogPage = p; playSfx(SFX_TAB); } }
        for (int i = 0; i < NUM_FISH; i++) {
            int x, y;
            fishCell(i, &x, &y);
            if (t.px >= x && t.px < x + FL_CELL_W && t.py >= y && t.py < y + FL_CELL_H) fishLogSel = i;
        }
    }
    if (fishLogSel != s0) playSfx(SFX_CURSOR);
    if (kDown & (KEY_B | KEY_Y)) {
        if (fishLogFromFishing) { menu = MENU_FISH; fishState = FS_READY; fishType = -1; }
        else menu = MENU_NONE;
    }
    fishSync3D();
}
static void fishEnd(const char* msg, int state) {
    snprintf(fishMsg, sizeof(fishMsg), "%s", msg);
    fishState = state;
    fishTimer = 110;
}
static void castLine(void) {
    fishState = FS_WAIT;
    fishTimer = (90 + rand() % 240) * (100 - TACKLE_PCT * upgradeLevel[UP_TACKLE]) / 100;   // 1.5 - 5.5 s until a bite, - Bait & Tackle
    fishTimer = fishTimer * 100 / runModPct(MOD_ANGLER);   // Angler (rebirth modifier)
    fishBobX = 292 + rand() % 70;
    fishCastDist = 3.0f + (rand() % 400) / 100.0f;      // 3D: 3 - 7 blocks out over the river
    fishCastSide = ((rand() % 300) - 150) / 100.0f;     // up to 1.5 blocks left or right
    if (coopActive()) fishCastSide *= 0.35f;            // co-op: teammates fish either side of you, keep the lines apart
    playSfx(SFX_CURSOR);
}
static void fishTickInner(u32 kDown, u32 kHeld);
static void fishTick(u32 kDown, u32 kHeld) {
    fishTickInner(kDown, kHeld);
    fishSync3D();
}
// The bottom screen's buttons (drawFishing draws them in the same spots)
static bool inRect(touchPosition t, int x, int y, int w, int h);
#define FB_X      13
#define FB_Y      163
#define FB_W      148
#define FB_H      52
#define FB_LOG_X  165
#define FB_LOG_W  142
#define FB_LOG_H  26
static void fishTickInner(u32 kDown, u32 kHeld) {
    if (kDown & KEY_B) { menu = MENU_NONE; return; }
    if ((kDown & KEY_Y) && (fishState == FS_READY || fishState == FS_DONE)) { openFishLog(true); return; }
    bool a = (kDown & KEY_A) != 0;
    if (kDown & KEY_TOUCH) {
        touchPosition t;
        hidTouchRead(&t);
        if (fishState == FS_BITE) a = true;             // a tap anywhere hooks it (a tap while you wait doesn't count)
        else if (fishState == FS_READY || fishState == FS_DONE) {
            if (inRect(t, FB_X, FB_Y, FB_W, FB_H)) a = true;
            for (int p = 0; p < 2; p++)
                if (inRect(t, FB_LOG_X, FB_Y + p * FB_LOG_H, FB_LOG_W, FB_LOG_H)) { fishLogPage = p; openFishLog(true); return; }
        }
    }
    switch (fishState) {
    case FS_READY:
        if (a) castLine();
        break;
    case FS_WAIT:
        if (a) { fishEnd("Too soon! The fish swam off.", FS_DONE); fishType = -1; fishLost3D++; playSfx(SFX_DENY); break; }
        if (--fishTimer <= 0) { fishState = FS_BITE; fishTimer = 45; playSfx(SFX_TAB); }
        break;
    case FS_BITE:
        if (a) {
            fishType = rollFish();
            dripCharmed = dripCharm > 0;
            fishDrip = dripCharmed || rand() % 100 < (fishLure > 0 ? DRIP_PCT_LURE : DRIP_PCT)
                                      + (wxNow() == TOWNWX_AURORA ? WX_AURORA_DRIP : 0)                          // Aurora Night
                                      + (runMod == MOD_ANGLER ? modExtra(MOD_ANGLER, modLevel[MOD_ANGLER]) : 0);  // Angler
            fishState = FS_REEL;
            fishPos = 0.5f; fishVel = 0; fishGoal = (rand() % 100) / 100.0f;
            zonePos = 0.5f - fishZonePct(fishType) / 200.0f; zoneVel = 0;
            fishProg = 0.3f;
            fishTimer = 0;
            if (fishDrip) { setToast("Something FLASHY is on the line... a DRIP fish!"); playSfx(SFX_ALCH_OPEN); }
        } else if (--fishTimer <= 0) { fishEnd("It got away... Press A right when it bites.", FS_DONE); fishType = -1; fishLost3D++; playSfx(SFX_DENY); }
        break;
    case FS_REEL: {
        const FishInfo* f = &FISH[fishType];
        int spd = fishSpeed(fishType);
        float zw = fishZonePct(fishType) / 100.0f;
        // the green zone: hold A to push it right, let go and it drifts back left
        zoneVel += (kHeld & (KEY_A | KEY_TOUCH)) ? 0.0011f : -0.0009f;   // touch the bottom screen works too
        zoneVel *= 0.94f;
        zonePos += zoneVel;
        if (zonePos < 0)      { zonePos = 0;      zoneVel = 0; }
        if (zonePos > 1 - zw) { zonePos = 1 - zw; zoneVel = 0; }
        // the fish darts between random spots
        if (++fishTimer % (40 - spd) == 0 || fabsf(fishGoal - fishPos) < 0.02f) fishGoal = (rand() % 100) / 100.0f;
        float sp = spd * 0.00045f;
        fishVel += (fishGoal > fishPos ? sp : -sp) * 0.25f;
        if (fishVel >  sp * 2.2f) fishVel =  sp * 2.2f;
        if (fishVel < -sp * 2.2f) fishVel = -sp * 2.2f;
        fishPos += fishVel;
        if (fishPos < 0) { fishPos = 0; fishVel = 0; }
        if (fishPos > 1) { fishPos = 1; fishVel = 0; }
        bool inside = fishPos >= zonePos && fishPos <= zonePos + zw;
        fishProg += inside ? 0.0065f : -0.0036f;
        if (fishProg >= 1) { landFish(); fishState = FS_DONE; fishTimer = 130; }
        else if (fishProg <= 0) {
            char m[72];
            snprintf(m, sizeof(m), "The %s slipped off the hook!", hookedName());
            (void)f;
            fishEnd(m, FS_DONE);
            fishType = -1;
            fishLost3D++;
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
    fishDrip = false;
    fishMsg[0] = 0;
    playSfx(SFX_TAB);
    fishSync3D();
}

// Co-op (chase, Dec 10): when anyone switches worlds, EVERY player goes to that world and lands
// in the middle of the plaza (side by side, by player color), out of any menu, room or fishing.
static bool plazaMoved;                         // you were just put in the plaza: closing the Wardrobe doesn't put you back
static void worldMoveToPlaza(void) {
    if (fxTimer > 0) return;                    // mid-rebirth: the rebirth puts you somewhere anyway
    places3dSetTalking(NPC_BARNABY, false); places3dSetTalking(NPC_WILLOW, false); places3dSetTalking(NPC_OPAL, false);
    menu = MENU_NONE; invOpen = false;
    fishState = FS_READY; fishLogFromFishing = false;
    if (scene == SCENE_ROOM) { roomPrompt = PROMPT_NONE; scene = SCENE_TOWN; }
    c3ForgetRoom();
    c3ResetPlayer();
    plazaMoved = true;
    int spot = coopMyDockSpot();                // player color 0..3: stand side by side, not inside each other
    if (spot >= 0) c3p.x = (spot - 1.5f) * 1.3f;
    townArea = 0;
    saveDirty = true;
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
#define DEAL_BREW_MINUTES   4    // two bottles of this world's brew
#define DEAL_BAIT_MINUTES   2
#define BAIT_MAX            3
enum { DEAL_POTION, DEAL_CRATE, DEAL_TREAT, DEAL_LURE, DEAL_BREW, DEAL_BOSSBAIT, NUM_DEAL_KINDS };
// Slots 0-1: x4 / x5 potions, the same in every world that night. Slots 2-3 belong to the world the
// wagon is in: Haven gets two of crate / treat / lure, a rebirth world always gets its own brew.
typedef struct { int kind, potion; long long price; } Deal;
static Deal deals[MERCHANT_SLOTS];

// The Star Exchange (second tab): paid in Star Shards, each once a night
enum { SX_CACHE, SX_CHARM, SX_TREAT, SX_TRADE, NUM_SX };
static const int SX_COST[NUM_SX] = { 4, 3, 3, 0 };
#define SX_CACHE_BREWS   3       // Star Cache: this many brews of the world (Haven: Triples) + a Quintuple
#define SX_CHARM_CASTS   3       // Drip Charm: the next 3 fish you land are Drip fish
#define SX_TRADE_BOTTLES 3       // ... and this many brews (Haven: Triples) trade in for one Star Shard
// merchantBought bits: slots 0-1, then slots 2-3 per world, then the exchange
static int mbSlot(int i) { return 1 << (i < 2 ? i : i + 2 * curCave); }
static int mbStar(int i) { return 1 << (2 + 2 * NUM_CAVES + i); }

static bool merchantComesOn(int night) {
    return night == merchantForced || (int)(mixHash((u32)night * 2654435761u + 77u) % 100) < MERCHANT_NIGHT_PCT;
}
static bool merchantHere(void) { return (sceneryIsNight() && merchantComesOn(sceneryDayNumber())) || wxNow() == TOWNWX_MARKET; }   // some nights, and every Market Day

static long long dealPrice(int minutes) {
    long long p = incomePerMinute() * minutes;
    if (p < 250) p = 250;
    return niceRound(p);
}
static void merchantRoll(void) {                // tonight's stock here (the same every time you look), at today's prices
    static const int MINUTES[NUM_DEAL_KINDS] = { DEAL_POT4_MINUTES, DEAL_CRATE_MINUTES, DEAL_TREAT_MINUTES, DEAL_LURE_MINUTES,
                                                 DEAL_BREW_MINUTES, DEAL_BAIT_MINUTES };
    int night = sceneryDayNumber();
    if (merchantNight != night) { merchantNight = night; merchantBought = 0; }
    u32 h = mixHash((u32)night * 40503u + 991u), hw = mixHash(h + (u32)curCave * 7919u);
    int k1 = h % 3, k2 = (k1 + 1 + (h >> 4) % 2) % 3;
    bool five = (h >> 8) % 100 < 55;
    deals[0].kind = DEAL_POTION; deals[0].potion = POT_FAST4 + k1;
    deals[1].kind = DEAL_POTION; deals[1].potion = (five ? POT_FAST5 : POT_FAST4) + k2;
    if (curCave > 0) {
        int r = hw % 100;
        deals[2].kind = DEAL_BREW;
        deals[3].kind = r < 40 ? DEAL_BOSSBAIT : r < 65 ? DEAL_CRATE : r < 85 ? DEAL_TREAT : DEAL_LURE;
    } else {
        int d = hw % 3;                           // two different ones out of crate, treat and lure
        deals[2].kind = DEAL_CRATE + d;
        deals[3].kind = DEAL_CRATE + (d + 1 + (hw >> 8) % 2) % 3;
    }
    for (int i = 0; i < MERCHANT_SLOTS; i++) {
        bool x5 = deals[i].kind == DEAL_POTION && RECIPES[deals[i].potion].mult >= 5;
        if (deals[i].kind != DEAL_POTION) deals[i].potion = -1;
        deals[i].price = dealPrice(x5 ? DEAL_POT5_MINUTES : MINUTES[deals[i].kind]);
    }
}
static const char* dealName(int i) {
    switch (deals[i].kind) {
    case DEAL_POTION: return RECIPES[deals[i].potion].name;
    case DEAL_CRATE:  return "Potion Crate";
    case DEAL_TREAT:  return "Pet Treat";
    case DEAL_BREW: {
        static char b[40];
        snprintf(b, sizeof b, "2x %s", curCave > 0 ? RECIPES[brewPotionOf(curCave)].name : "World Brew");
        return b;
    }
    case DEAL_BOSSBAIT: return "Boss Bait";
    default:          return "Golden Lure";
    }
}
static void dealInfo(int i, char* out, size_t n) {
    int mins = (potionFrames() + 3599) / 3600;
    switch (deals[i].kind) {
    case DEAL_POTION: snprintf(out, n, "%s x%d for %d minutes", KIND_LABELS[RECIPES[deals[i].potion].kind], RECIPES[deals[i].potion].mult, mins); break;
    case DEAL_CRATE:  snprintf(out, n, "Two surprise Triple potions, ready to drink"); break;
    case DEAL_TREAT:  snprintf(out, n, "+%d XP for each pet following you", DEAL_TREAT_XP); break;
    case DEAL_BREW:   snprintf(out, n, "%s", curCave > 0 ? BREW_INFO[curCave - 1] : ""); break;
    case DEAL_BOSSBAIT: snprintf(out, n, "Your next boss pays +50%% (you carry %d of %d)", bossBait, BAIT_MAX); break;
    default:          snprintf(out, n, "Next %d fish: rare fish 3x as likely", FISH_LURE_CASTS); break;
    }
}
static long long dealCost(int i) {      // tonight's price - Haggler (- Market Day, V1.7 Hermes)
    long long p = deals[i].price * (100 - HAGGLE_PCT * upgradeLevel[UP_HAGGLE]) / 100;
    if (wxNow() == TOWNWX_MARKET) p = p * (100 - WX_MARKET_PCT) / 100;   // Market Day
    return p < 1 ? 1 : p;
}
static int sxCost(int i) {               // Star Exchange price in Star Shards: Haggler and Market Day count here too (rounded up)
    int pct = 100 - HAGGLE_PCT * upgradeLevel[UP_HAGGLE];
    if (wxNow() == TOWNWX_MARKET) pct = pct * (100 - WX_MARKET_PCT) / 100;
    int c = (SX_COST[i] * pct + 99) / 100;
    return c < 1 ? 1 : c;
}
static bool petCanLevel(int id) { return id >= 0 && petLevel(id) < PET_MAX_LEVEL; }
static bool petsCanLevel(void) {          // for the two treats: says why not
    if (petCanLevel(petActive) || petCanLevel(petActive2)) return true;
    setToast(petActive < 0 ? "Bring a pet along first" : "Your pets are already max level");
    playSfx(SFX_DENY);
    return false;
}
// How many bottles the shard trade can take here: this world's brew, or (Haven) any Triples
static int tradeBottles(void) {
    if (curCave > 0) return potions[brewPotionOf(curCave)];
    int n = 0;
    for (int k = 0; k < NUM_CLASSIC_KINDS; k++) n += potions[POT_FAST3 + k];
    return n;
}
static void sxName(int i, char* out, size_t n) {
    static const char* const NM[NUM_SX] = { "Star Cache", "Drip Charm", "Star Treat", "Trade in for a shard" };
    snprintf(out, n, "%s", NM[i]);
}
static void sxInfo(int i, char* out, size_t n) {
    const char* what = curCave > 0 ? RECIPES[brewPotionOf(curCave)].name : "Triple potion";
    switch (i) {
    case SX_CACHE: snprintf(out, n, "%dx %s and a Quintuple potion", SX_CACHE_BREWS, what); break;
    case SX_CHARM: snprintf(out, n, "The next %d fish you land are Drip fish", SX_CHARM_CASTS); break;
    case SX_TREAT: snprintf(out, n, "Every pet following you gains a level"); break;
    default:       snprintf(out, n, "Give %dx %s (you have %d)", SX_TRADE_BOTTLES, what, tradeBottles()); break;
    }
}
static void buyStar(int i) {
    if (i < 0 || i >= NUM_SX) return;
    if (merchantBought & mbStar(i)) { setToast("Once a night! Come back another night"); playSfx(SFX_DENY); return; }
    if (i == SX_TRADE) {
        if (tradeBottles() < SX_TRADE_BOTTLES) { setToast("You need %d bottles for that", SX_TRADE_BOTTLES); playSfx(SFX_DENY); return; }
        if (curCave > 0) potions[brewPotionOf(curCave)] -= SX_TRADE_BOTTLES;
        else for (int k = 0; k < SX_TRADE_BOTTLES; k++) {                 // from whichever Triple you have most of
            int best = POT_FAST3;
            for (int p = POT_FAST3; p < POT_FAST3 + NUM_CLASSIC_KINDS; p++) if (potions[p] > potions[best]) best = p;
            potions[best]--;
        }
        starShards++;
        setToast("Traded! +1 Star Shard (you have %d)", starShards);
    } else {
        int c = sxCost(i);
        if (starShards < c) { setToast("Not enough Star Shards (%d needed)", c); playSfx(SFX_DENY); return; }
        if (i == SX_CACHE) {
            int five = POT_FAST5 + rand() % NUM_CLASSIC_KINDS, bp = brewPotionOf(curCave);
            for (int k = 0; k < SX_CACHE_BREWS; k++) potions[bp >= 0 ? bp : randTriple()]++;
            potions[five]++;
            setToast("Star Cache! %dx %s + a %s", SX_CACHE_BREWS, bp >= 0 ? RECIPES[bp].name : "Triple potions", RECIPES[five].name);
        } else if (i == SX_CHARM) {
            dripCharm += SX_CHARM_CASTS;
            setToast("Drip Charm on: your next %d fish are Drip fish", dripCharm);
        } else {
            if (!petsCanLevel()) return;
            int who[2] = { petActive, petActive2 };
            for (int k = 0; k < 2; k++) {
                if (!petCanLevel(who[k])) continue;
                int up = petXpFor(petLevel(who[k]) + 1);
                petXp[who[k]] = up - 1;                       // one step short: petGainXp does the level-up (toast, sound, quest)
                petGainXp(who[k], 1);
            }
        }
        starShards -= c;
    }
    merchantBought |= mbStar(i);
    playSfx(SFX_BUY);
    saveDirty = true;
}
static void buyDeal(int i) {
    if (i < 0 || i >= MERCHANT_SLOTS) return;
    if (merchantBought & mbSlot(i)) { setToast("Sold out! Come back another night"); playSfx(SFX_DENY); return; }
    if (money < dealCost(i)) { setToast("Not enough money"); playSfx(SFX_DENY); return; }
    switch (deals[i].kind) {
    case DEAL_POTION:
        potions[deals[i].potion]++;
        setToast("Bought! Drink it at the Alchemist (Merchant tab)");
        break;
    case DEAL_CRATE: {
        int a = randTriple(), b = randTriple();
        potions[a]++; potions[b]++;
        if (a == b) setToast("In the crate: 2x %s", RECIPES[a].name);
        else        setToast("In the crate: Triple %s + Triple %s", KIND_NAMES[RECIPES[a].kind], KIND_NAMES[RECIPES[b].kind]);
        break;
    }
    case DEAL_TREAT:
        if (!petsCanLevel()) return;
        setToast("Your pets loved the treat! +%d XP", DEAL_TREAT_XP);
        petGainXp(petActive, DEAL_TREAT_XP);          // (a level-up toast replaces this one)
        petGainXp(petActive2, DEAL_TREAT_XP);
        break;
    case DEAL_BREW: {
        int bp = brewPotionOf(curCave);
        if (bp < 0) return;
        potions[bp] += 2;
        setToast("Bought 2x %s! Drink them at the Alchemist", RECIPES[bp].name);
        break;
    }
    case DEAL_BOSSBAIT:
        if (bossBait >= BAIT_MAX) { setToast("You can't carry more Boss Bait. Go beat a boss!"); playSfx(SFX_DENY); return; }
        bossBait++;
        setToast("Boss Bait ready (%d): your next boss pays +50%%", bossBait);
        break;
    default:
        fishLure += FISH_LURE_CASTS;
        setToast("Golden Lure: rare fish bite more for %d fish", fishLure);
        break;
    }
    money -= dealCost(i);
    merchantBought |= mbSlot(i);
    playSfx(SFX_BUY);
    saveDirty = true;
}

static void riversideTick(void) {
    incomeTick();
    weatherTick();
    if (menu == MENU_MERCHANT && !merchantHere()) { menu = MENU_NONE; setToast("The merchant has packed up"); }
}

static void bossClockTick(void);
static void extrasTick(void) {
    bossClockTick();                              // the boss clock (with the 3D code, it needs the 3D world)
    for (int c = 0; c < NUM_CAVES; c++)
        if (c == curCave && floorNum > deepest[c]) deepest[c] = floorNum;
    if (scene == SCENE_TOWN) {
        petTick();
    }
    cartTick();                                   // Mine Cart: sells a full backpack
    if (frameCount % 30 == 0 || toastTimer == 0) checkAchievements();
    looksTick();                                  // Wardrobe: what the miner wears + new-look toasts
    accsTick();                                   // new pet outfits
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


// Buttons on the bottom screen
#define BTN_X 60
#define BTN_Y 110
#define BTN_W 200
#define BTN_H 56
#define RETRY_BTN_X 60          // "Fight the Boss!" under it, after a boss knocked you back
#define RETRY_BTN_Y 172
#define RETRY_BTN_W 200
#define RETRY_BTN_H 22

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
    {   // the 3D Rebirth Room (room3d.c): stand just inside the portal, facing the guide
        float rx, rz, ryaw;
        r3StartPos(&rx, &rz, &ryaw);
        c3EnterRoom(ROOM_REBIRTH, rx, rz, ryaw);
    }
    roomX = 160.0f;
    roomY = 222.0f;
    roomPrompt = PROMPT_NONE;
    promptCooldown = false;
    menu = MENU_NONE;
    invOpen = false;
}

// The Alchemist's three tabs: the classics, the World Brews, the merchant's x4 / x5
static const int ALCH_FIRST[3] = { 0, NUM_CLASSICS, NUM_CRAFTABLE }, ALCH_ROWS[3] = { NUM_CLASSICS, NUM_BREWS, NUM_POTIONS - NUM_CRAFTABLE };
static int worldsShown(void);                                                // progress_menus.h
static int menuRowCount(void) {
    if (menu == MENU_CAVES) return worldsShown();
    if (menu == MENU_STATS) return statsTab == 1 ? NUM_ACH : NUM_TYPES - STONE;     // medals / ores
    if (menu == MENU_PETS) return PETS_PER_WORLD + 1;                // this world's pets + the Second Pet Slot row
    if (menu == MENU_SHOP && shopTab == ST_TOOLS) return pickWorldCount(curCave);   // this world's set
    if (menu == MENU_FORGE) return pickWorldCount(curCave);                  // the tool wall: the same set
    if (menu == MENU_QUEST) return NUM_QUESTS;
    if (menu == MENU_GEMS) { int rows[NUM_TYPES]; return gemRows(rows); }
    if (menu == MENU_SHOP) { int n = upgradesInTab(shopTab, NULL); return n > 0 ? n : 1; }
    if (menu == MENU_ALCH) return ALCH_ROWS[alchTab];
    if (menu == MENU_MERCHANT) return merchantTab ? NUM_SX : MERCHANT_SLOTS;
    if (menu == MENU_SELL) { int n = sellRowCount(); return n > 0 ? n : 1; }
    return 1;
}

static int shopUpgradeAt(int row) {        // map a row of the open tab to an upgrade id
    int ids[NUM_UPGRADES], n = upgradesInTab(shopTab, ids);
    return n > 0 ? ids[row < n ? row : n - 1] : 0;
}

// ===================================================================
//  3D world (beta): you walk around a 3D town and into the cave.
//  cave3d.c is the world, gfx3d.c draws it. Every floor's 14 x 15 grid
//  is one 14 x 3 x 5 chunk at the end of the tunnel, so all the mining
//  rules above work unchanged. The "near" checks are now places you
//  stand at in 3D (c3Spot).
// ===================================================================
static C3State  g3;
static C3Camera cam3;
static int   spot3 = SPOT_NONE;            // what A / X / Y would use right now
static int   aim3Cx = -1, aim3Cy = -1;     // block under the crosshair
static float aim3Dist;
static int   prev3Grid[ROWS][COLS], prev3Hp[ROWS][COLS];
static long long prev3Boss, prev3Crits;
static int   prev3Key = -1;                // cave/floor the copies above belong to
static int   floor3Shown = -1;             // floor banner when you walk into a new floor
static int   banner3Timer, banner3Floor;
static bool  fishView3;                    // the fishing camera is on
static bool  mateFish3;                    // co-op: a teammate is fishing in view (fish3d.c draws their rod + line too)
static Fish3DView fishV3;

#define POP3_MAX 12                        // ore that hops out of broken blocks and flies to the Bag meter
typedef struct { float p[3]; int ore, n, age; } Pop3;
static Pop3 pop3[POP3_MAX];

static bool cavesPortalOpen(void) { return rebirths >= 1 || cavesPortalCheat || cavesAllCheat; }
static bool nearBoard(void)      { return spot3 == SPOT_STATS; }
static bool nearQuestBoard(void) { return spot3 == SPOT_QUEST; }
static bool nearTrophies(void)   { return spot3 == SPOT_TROPHY || (spot3 == SPOT_NONE && !c3Room() && trophy3dNear(c3p.x, c3p.z, 1.7f) >= 0); }
static bool nearSeller(void)     { return spot3 == SPOT_MARKET; }
static bool nearShop(void)       { return spot3 == SPOT_SHOP; }
static bool nearAlch(void)       { return spot3 == SPOT_ALCH; }
static bool nearPortal(void)     { return cavesPortalOpen() && spot3 == SPOT_PORTAL; }
static bool nearDoor(void)       { return rebirthUnlocked && spot3 == SPOT_TEMPLE; }
static bool nearFishSpot(void)   { return spot3 == SPOT_FISH; }
static bool nearMerchant(void)   { return spot3 == SPOT_MERCHANT; }

static void caveTint(int* r, int* g, int* b);
// The outside: the same day/night light, sky and weather as the 2D town
static void outside3d(C3State* s, int world) {
    scenerySetWorld(world);
    int r, g, b;
    sceneryAmbient(&r, &g, &b);
    s->outside[0] = r / 256.0f; s->outside[1] = g / 256.0f; s->outside[2] = b / 256.0f;
    scenerySkyColor(1.0f, &r, &g, &b);
    s->sky[0] = r / 255.0f; s->sky[1] = g / 255.0f; s->sky[2] = b / 255.0f;
    s->night = sceneryIsNight();
    SceneryColors sc;
    sceneryWorldColors(&sc);
    s->weatherKind = (float)sc.weather;
    memcpy(s->weatherRgb, sc.fly, 3);
}
// Copies the game state cave3d.c draws from (cheap: pointers + a few numbers)
static void fill3d(void) {
    C3State* s = &g3;
    g3Old = false;
    s->cave = curCave;
    s->floor = floorNum;
    s->minFloor = cave()->minFloor;
    s->maxFloor = maxFloor();
    s->frame = frameCount;
    s->grid = &grid[0][0];
    if (!nextReady() && floorNum < maxFloor() && !coopIsGuest()) { nextSeed = newSeed(); rollNext(); }   // (a loaded save)
    s->nextGrid = nextReady() ? &nextGrid[0][0] : NULL;  // the next floor's first layer shows on the cave face
    s->nextBoss = nextReady() && isBossFloor(nextFloorN);
    s->nextBossType = nextBossType;
    s->hp = &hp[0][0];
    s->maxHp = &maxHp[0][0];
    s->chestX = chestX; s->chestY = chestY; s->chestRarity = chestRarity;
    s->bossActive = bossActive; s->bossType = bossType;
    s->bossX0 = BOSS_X0; s->bossY0 = BOSS_Y0; s->bossCells = BOSS_CELLS; s->bossFlash = bossFlash;
    {   // the world's boss mechanic, for boss3d.c (weak vein, heat, ice, spores, eclipse)
        BossMechVis v;
        bmVisual(&v);
        s->bossMech = v.mech; s->bossWeakCol = v.weakCol; s->bossWeakFresh = v.weakFresh;
        s->bossHeat = v.heat; s->bossIce = v.ice; s->bossSpores = v.spores; s->bossDark = v.dark; s->bossStar = v.star;
        s->bossShrug = bossShrug;
    }
    s->golden = goldenFloor && !floorCleared;
    s->cleared = floorCleared;
    s->portalOpen = cavesPortalOpen();
    s->templeOpen = rebirthUnlocked;
    s->merchantHere = merchantHere();
    s->questReady = anyQuestReady();
    s->gemCutting = gemOnWheel();
    s->bigJobReady = questReady(QUEST_BIG);
    s->hasCart = upgradeLevel[UP_CART] > 0;
    s->cartOn = cartOn;                                // the Mine Cart in 3D (cart3d.c)
    s->cartFill = backpackCap() > 0 ? (float)backpackCount() / (float)backpackCap() : 0.0f;
    s->cartTrips = cartTrips;
    {   // three of this floor's ores for the heap in the cart (all gold on a golden floor)
        static int keyFloor = -1, keyCave = -1, keyGold = -1;
        int gk = goldenFloor ? goldenOre : -1;
        if (keyFloor != floorNum || keyCave != curCave || keyGold != gk) {
            keyFloor = floorNum; keyCave = curCave; keyGold = gk;
            int cand[NUM_TYPES], n = 0;
            for (int t = COAL; t < NUM_TYPES; t++) if (orePct(t, floorNum) > 0) cand[n++] = t;
            for (int i = 0; i < 3; i++) {
                int t = gk >= 0 ? gk : n > 0 ? cand[(i * 2 + floorNum) % n] : STONE;
                int r = BLOCKS[t].r, g = BLOCKS[t].g, b = BLOCKS[t].b;
                caveTint(&r, &g, &b);
                s->cartOre[i][0] = (unsigned char)r; s->cartOre[i][1] = (unsigned char)g; s->cartOre[i][2] = (unsigned char)b;
            }
        }
    }
    s->walkMul = (walkTenthsAt(upgradeLevel[UP_WALK]) + SKATES_TENTHS * worldUp(UP_SKATES)) / (PLAYER_SPEED * 10);   // + Ice Skates (Frost)   // Walk Speed upgrade: 1.0 at 3.0 .. 2.67 at 8.0
    s->pets[0] = petActive;
    s->pets[1] = petSlot2 ? petActive2 : -1;
    for (int k = 0; k < 2; k++) {                      // what they wear, the tricks they know
        int id = s->pets[k];
        s->petAcc[k] = id >= 0 ? accSel[id] : ACC_NONE;
        s->petTricks[k] = id >= 0 ? petTricksKnown(id) : 0;
    }
    s->targetCx = aim3Cx; s->targetCy = aim3Cy;
    s->room = c3Room();                                // inside the Shop (places3d.c)
    if (bossActive) {                                  // the giant boss ore (boss3d.c), in this world's tint
        int br = BLOCKS[bossType].r, bg = BLOCKS[bossType].g, bb = BLOCKS[bossType].b;
        caveTint(&br, &bg, &bb);
        s->bossRgb[0] = (unsigned char)br; s->bossRgb[1] = (unsigned char)bg; s->bossRgb[2] = (unsigned char)bb;
        s->bossHpFrac = bossMaxHp > 0 ? (float)((double)bossHp / (double)bossMaxHp) : 0.0f;
    }
    s->bossGong = bossRetryReady();                    // knocked back by a boss: the Boss Gong is out
    s->bossGongRing = gongRingAge;
    s->bossGongVoted = coopBossVoteLocal();

    outside3d(s, curCave);
    // town weather events: particles in 3D (amb3d.c), props round the plaza (wx3d.c), the sky (scenery.c)
    // and a color cast over the outdoor light and the fog
    s->townEvent = wxNow();
    s->townEventStr = wxStrength();
    scenerySetTownEvent(s->townEvent, s->townEventStr);
    wx3dTint(s->townEvent, s->townEventStr, s->sky, s->outside);

    // co-op teammates (up to 3; each only when they're in the same place as you)
    s->partner = false;
    s->partnerCx = s->partnerCy = -1;
    int rider = -1;
    bool mOwned = false, mOn = false;
    float mFill = 0;
    int mTrips = 0;
    if (coopActive()) coopMatesCart(&mOwned, &mOn, &mFill, &mTrips, &rider);
    int firstHere = -1;
    s->brews = (potFrames[PK_EMBER] > 0) | (potFrames[PK_FROST] > 0) << 1 | (potFrames[PK_SPORE] > 0) << 2 | (potFrames[PK_STAR] > 0) << 3;
    s->fishing = fish3dState.active;                   // you hold the rod (actors3d.c)
    s->bigDock = coopActive();                         // co-op: the wide dock end, a fishing spot per player
    for (int i = 0; i < F3_MAX_OTHERS; i++) fish3dOthers[i].s.active = false;
    for (int i = 0; i < C3_MATES; i++) {
        C3Mate* m = &s->mate[i];
        memset(m, 0, sizeof *m);
        m->cx = m->cy = -1;
        if (!coopActive() || i >= COOP_MATES || !coopMateNearby(i)) continue;
        if (!coopMatePose(i, &m->x, &m->z, &m->yaw, &m->anim, m->look)) continue;
        m->y = coopMateY(i);
        m->on = true;
        m->riding = (i == rider);
        CoopFish cf;
        if (!m->riding && coopMateFish(i, &cf)) {             // fishing off their spot on the dock: rod, line, bobber
            F3Angler* o = &fish3dOthers[i];
            m->fishing = true;
            o->x = m->x; o->z = m->z; o->yaw = m->yaw;
            o->y = c3DeckLift(s, m->x, m->z);
            Fish3DState* fs = &o->s;
            fs->showSp = -1;
            fs->active = true; fs->state = cf.state; fs->timer = cf.timer;
            fs->castDist = cf.castDist; fs->castSide = cf.castSide;
            fs->species = cf.species; fs->r = cf.r; fs->g = cf.g; fs->b = cf.b;
            fs->drip = cf.drip; fs->rare = cf.rare;
            fs->fishPos = cf.fishPos; fs->fishVel = cf.fishVel; fs->zonePos = cf.zonePos; fs->zoneW = cf.zoneW; fs->progress = cf.progress;
            fs->landed = cf.landed; fs->lost = cf.lost;
            fs->goldRod = cf.goldRod; fs->dripRod = cf.dripRod;
        }
        int cx, cy;
        if (coopMateTarget(i, &cx, &cy)) { m->cx = cx; m->cy = cy; }
        if (firstHere < 0) firstHere = i;
    }
    // the summary the one-cart code uses: the rider if any, else the first teammate here
    int pick = (rider >= 0 && rider < C3_MATES && s->mate[rider].on) ? rider : firstHere;
    if (pick >= 0) {
        const C3Mate* m = &s->mate[pick];
        s->partner = true;
        s->partnerX = m->x; s->partnerZ = m->z; s->partnerYaw = m->yaw; s->partnerAnim = m->anim;
        s->partnerCx = s->mate[firstHere].cx; s->partnerCy = s->mate[firstHere].cy;
    }
    // co-op: the teammates' side of the ONE shared Mine Cart (their auto-sells send it up too)
    s->partnerCart = mOwned;
    s->partnerCartOn = mOn;
    s->partnerCartFill = mFill;
    s->partnerCartTrips = mTrips;
    s->partnerRiding = pick >= 0 && pick == rider;
}

// Art that depends on the save: world colors, Wardrobe looks, trophies (rebakes only on change)
static void look3d(void) {
    Gfx3dLook lk;
    memset(&lk, 0, sizeof lk);
    lk.world = curCave;
    const int* worn = g3.dressing ? wardShown : lookSel;   // the Wardrobe: what you're trying on
    lk.look[0] = worn[LOOK_CHAR]; lk.look[1] = worn[LOOK_HAT];
    lk.look[2] = worn[LOOK_OUTFIT]; lk.look[3] = lookPickCode();
    static int partnerLook[4];               // the first teammate's look (the 3D voxel teammates use their own, in C3Mate)
    if (coopActive()) {
        float x, z, yaw; int anim, look[4];
        for (int i = 0; i < COOP_MATES; i++)
            if (coopMatePose(i, &x, &z, &yaw, &anim, look)) { memcpy(partnerLook, look, sizeof partnerLook); break; }
    }
    memcpy(lk.partnerLook, partnerLook, sizeof partnerLook);
    lk.trophies = achDone;
    lk.nTrophies = NUM_ACH;
    for (int i = 0; i < 5 && i < NUM_CHEST_RARITIES; i++) {
        memcpy(lk.chestWood[i], CHEST_RARITY[i].wood, 3);
        memcpy(lk.chestTrim[i], CHEST_RARITY[i].trim, 3);
    }
    gfx3dSetLook(&lk);
    actors3dSetLook(lk.look, lk.partnerLook);           // the 3D voxel miner + partner (actors3d.c)
}

#define AMB_STEREO_KEEP 0.35f
// ---- The opening intro and the title in the 3D world (intro3d.c is what happens there, title.c the clock) ----
static C3State  introG;                    // its own stage and player: a picked save loads while the title still shows
static C3Player introP;
static C3Camera introCam;
static bool     introOn;                   // the world is set up for it
static int      introT, introBuilt = -1;   // the last frame it moved to / built
static void introSwap(void) { C3Player p = c3p; c3p = introP; introP = p; }

// draw(0) = the sky, or ready for a 2D one; draw(1) = the world (title.c calls it, once per eye)
static void title3dDraw(int stage, float eye) {
    float iod = eye / 3.0f * gSettings.depthPct / 100.0f * intro3dDepth(introT);
    if (stage == 0) gfx3dDrawSkyEye(&introCam, introG.frame, iod);
    else gfx3dDrawWorld(&introCam, iod, NULL);
}

// Loads the title's world (a second or two when it isn't the one that's there; the screens are black)
static void blockArtForWorld(void);
static void worldSigns3d(void);
static void title3dStart(const TitleInfo* ti) {
    titleSetWorld3D(gfx3dReady() ? title3dDraw : NULL);
    if (!gfx3dReady()) return;
    int was = curCave;
    curCave = ti->world;                             // (what bakes the art asks for the world you're in)
    blockArtForWorld();
    look3d();
    worldSigns3d();
    gfx3dSetBoardTex(boardsPixels(), BOARDS_TEX_W, BOARDS_TEX_H, 0, BOARDS_TEX_H);   // (nothing has sent the signs to the GPU yet)
    curCave = was;
    memset(&introG, 0, sizeof introG);
    Intro3dWho who = { .world = ti->world, .floor = 9, .maxFloor = CAVES[ti->world].maxFloor, .pet = ti->pet };
    memcpy(who.look, ti->look, sizeof who.look);
    memset(&introP, 0, sizeof introP);
    c3Detail = gSettings.detail;
    introSwap();
    intro3dStart(&who, &introG);
    sceneryUpdate();                                 // what time of day it is
    outside3d(&introG, ti->world);
    intro3dCamera(&introG, I3_OUT, &introCam);
    c3Build(&introG, &introCam, gfx3dFacRects());    // bakes the town now, not when the cart comes out
    introSwap();
    introOn = true;
    introT = 0; introBuilt = -1;
}
static void title3dEnd(void) {
    if (!introOn) return;
    introOn = false;
    intro3dEnd();
}

// Once a frame: moves the world to the title's clock and builds it
static void title3dTick(void) {
    if (!introOn) return;
    int t = titleClock(), look[4], pet;
    bool home = titleShown(look, &pet);
    if (t < introT || t > introT + 30) introT = t - 60;  // skipped (a second's worth of moving: the cart rolls to where it stops)
    introSwap();
    bool night = introG.night;
    outside3d(&introG, introG.cave);
    if (t < I3_DONE) introG.night = night;           // nightfall bakes the town again: not in the middle of the intro
    intro3dLook(look, pet);
    while (introT < t) {
        introT++;
        introG.frame = 4000 + introT;
        intro3dTick(&introG, introT);
        places3dTick(&introG);
        c3Tick(&introG);
    }
    if (introBuilt != t) {
        introBuilt = t;
        c3Detail = gSettings.detail;
        amb3dKeep = osGet3DSliderState() > 0.01f ? AMB_STEREO_KEEP : 1.0f;
        intro3dCamera(&introG, t, &introCam);
        meshSetOriginZ(introCam.eye[2] < -32.0f ? floorf(introCam.eye[2]) : 0.0f);   // (as in update3dWorld)
        blockArtAnimate(introG.cave, introG.floor, introG.frame);
        if (home) {
            c3Build(&introG, &introCam, gfx3dFacRects());
            intro3dBuild(&introG, t, &introCam);
        } else intro3dLogo(t, &introCam);            // another world's save: the logo over its 2D sky
    }
    introSwap();
}

static bool atDigFace3(void) {             // standing in (or right in front of) the current floor
    return c3PlayerFloor(&g3) == floorNum || (floorNum == cave()->minFloor && c3InCave());
}

// Standing at the Boss Gong (and turned toward it): A rings it
static bool nearGong3(void) {
    float gx, gz;
    if (!bossRetryReady() || !c3InCave() || c3Room() != ROOM_NONE || c3p.riding || !boss3dGongPos(&g3, &gx, &gz)) return false;
    float dx = gx - c3p.x, dz = gz - c3p.z, d = sqrtf(dx * dx + dz * dz);
    if (d > 1.9f) return false;
    float fx = -sinf(c3p.yaw), fz = -cosf(c3p.yaw);
    return d < 0.9f || (fx * dx + fz * dz) / d > 0.35f;
}

// The boss clock, every frame (in menus too; the solo pause menu stops it)
static void bossClockTick(void) {
    if (bossTimeUpFx > 0) bossTimeUpFx--;
    if (gongRingAge < 999) gongRingAge++;
    if (bossShrug > 0) bossShrug--;
    if (!bossActive) { bossClockOn = false; return; }
    bmTick(bossClockOn, BOSS_TIME_SECS * 60 - bossClock);       // the world's mechanic (bossmech.c)
    {
        long long sd = bmSporeDamage();                         // Fungal: the spores keep eating it
        if (sd > 0) {
            sd = sd * runModPct(MOD_BOSS) / 100;
            bossRawHit = true;
            hitBoss(sd > 2000000000LL ? 2000000000 : (int)sd, false, true);
            bossRawHit = false;
            if (!bossActive) return;
        }
    }
    if (!bossClockOn) {                                // it starts when you walk up to the boss (or hit it)
        if (scene == SCENE_TOWN && gfx3dReady() && c3InCave() && c3Room() == ROOM_NONE && c3PlayerFloor(&g3) == floorNum)
            bossClockStart();
        return;
    }
    if (bossClock > 0) {
        bossClock--;
        if (bossClock > 0 && bossClock % 60 == 0 && bossClock <= BOSS_WARN_SECS * 60) playSfx(SFX_BOSS_TICK);
    }
    if (coopIsHost() && frameCount % 120 == 0) coopBossClockSync();   // keeps your partner's clock in step
    if (bossClock <= 0 && !coopIsGuest()) bossTimeUp();               // co-op: the host's message knocks you back
}

#define AUTO_NEXT_FRAMES 30                    // a cleared floor waits half a second, then the next one starts
static void goNextFloor(void) {
    if (floorNum < maxFloor()) nextFloor();
    else {
        bossRedig = true; generateFloor(); bossRedig = false;
        if (goldenFloor) { setToast("GOLDEN FLOOR! Every block is %s", BLOCKS[goldenOre].name); playSfx(SFX_BUY); }
        else setToast("Digging floor %d again", floorNum);
    }
}

// Breaks and hits show up in 3D: compare the grid with last frame's copy, so
// taps, held taps, pets, crit splashes and the co-op partner
// all get chips, debris and a floating "+ore" with no hooks in the rules.
static void fx3d(void) {
    int key = curCave * 100000 + floorNum * 8 + (coopFloorLoads() & 7);
    bool crit = statCrits != prev3Crits;
    prev3Crits = statCrits;
    if (key == prev3Key) {
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++) {
                int was = prev3Grid[y][x];
                if (was != EMPTY && grid[y][x] == EMPTY && !(bossActive && inBoss(x, y))) {
                    c3BreakFx(&g3, x, y, was, crit ? 18 : 10);
                    if (dropN[y][x] && !mateBrokeCell[y][x] && c3CellDist(&g3, x, y) < 9.0f) {   // your ore flies to the Bag (not a teammate's break)
                        int slot = 0;
                        for (int i = 1; i < POP3_MAX; i++) if (pop3[i].age > pop3[slot].age) slot = i;
                        c3CellCenter(&g3, x, y, pop3[slot].p);
                        pop3[slot].ore = dropOre[y][x];
                        pop3[slot].n = dropN[y][x];
                        pop3[slot].age = 0;
                    }
                } else if (grid[y][x] != EMPTY && grid[y][x] == was && hp[y][x] < prev3Hp[y][x] && !inBoss(x, y)) {
                    c3HitFx(&g3, x, y, crit);
                }
            }
        if (bossActive && bossHp < prev3Boss) {        // chips fly off where you aim (else the middle of its front)
            bool aimed = aim3Cx >= 0 && inBoss(aim3Cx, aim3Cy);
            c3HitFx(&g3, aimed ? aim3Cx : BOSS_X0 + BOSS_CELLS / 2, aimed ? aim3Cy : BOSS_Y0, crit);
            c3Shake(crit ? 0.2f : 0.06f);
        }
    } else {
        for (int i = 0; i < POP3_MAX; i++) pop3[i].age = 999;
    }
    memcpy(prev3Grid, grid, sizeof grid);
    memcpy(prev3Hp, hp, sizeof hp);
    memset(mateBrokeCell, 0, sizeof mateBrokeCell);
    memset(dropN, 0, sizeof dropN);
    prev3Boss = bossActive ? bossHp : 0;
    prev3Key = key;
    for (int i = 0; i < POP3_MAX; i++) if (pop3[i].age < 999 && ++pop3[i].age == HUD_FLY - 2 && gSettings.showPops) hudBump();
}

// Fishing: the camera moves over your shoulder and fish3d.c draws the scene
static void fishCam3d(void) {
    fishView3 = fish3dState.active || fish3dState.showSp >= 0;
    // the fishing scene: your spot on the dock (co-op: the one for your player color), the light
    c3DockSpot(coopMyDockSpot(), &fishV3.dockX, &fishV3.dockY, &fishV3.dockZ, &fishV3.yaw);
    fishV3.waterY = -0.25f;
    fishV3.world = curCave;
    for (int i = 0; i < 3; i++) fishV3.light[i] = g3.outside[i];
    fishV3.frame = frameCount;
    fishV3.crowded = g3.bigDock;
    // co-op: teammates fishing are drawn too, whenever you're out of the cave and near the river
    mateFish3 = false;
    if (!cam3.inCave && !c3Room())
        for (int i = 0; i < F3_MAX_OTHERS; i++) {
            const F3Angler* o = &fish3dOthers[i];
            float dx = o->x - cam3.eye[0], dz = o->z - cam3.eye[2];
            if (o->s.active && dx * dx + dz * dz < 50.0f * 50.0f) mateFish3 = true;
        }
    if (!fishView3) return;
    float eye[3], target[3];
    fish3dCamera(&fishV3, eye, target);
    float dx = target[0] - eye[0], dy = target[1] - eye[1], dz = target[2] - eye[2];
    memcpy(cam3.eye, eye, sizeof eye);
    cam3.yaw = atan2f(-dx, -dz);                       // forward = (-sin yaw, -cos yaw)
    cam3.pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
}

// ---- The Trophy Walk's menu: the pedestals on the left, everything you can put on them on the right ----
// The camera on the top screen looks at the chosen pedestal; a trophy you're considering is shown on it.
#define TM_MAP_X 6
#define TM_MAP_Y 28
#define TM_MAP_W 104
#define TM_MAP_H 176
#define TM_X     116                    // tabs + grid
#define TM_W     198
#define TM_TAB_Y 22                    // uiTabs: 26 high, joined to the grid's well
#define TM_GRID_Y 49
#define TM_COLS  5
#define TM_CW    39
#define TM_ROWS  (trophyCount(tmTab) > 20 ? 5 : 4)       // the 24 fish take a fifth row
#define TM_CH    (TM_ROWS == 5 ? 25 : 26)
#define TM_BTN_Y 211
#define TM_BTN_H 27
static int  tmSlot, tmTab, tmSel;       // the pedestal, the tab (TROPHY_*), the trophy picked in the grid
static bool tmGrid;                     // the buttons are in the grid (else on the pedestals)
static int  tmSettle;                   // frames since the pick changed (its model is built once you stop scrolling)
static float tmCam;                     // 0 = your own eyes .. 1 = at the pedestal
static float tmEye[3], tmTarget[3];
static void tmSlotXY(int slot, int* x, int* y) {      // facing the hall, pedestals 0-3 are on your right
    *x = TM_MAP_X + (slot < 4 ? 58 : 6); *y = TM_MAP_Y + 34 + (slot & 3) * 35;
}
static void openTrophyMenu(void) {
    menu = MENU_TROPHY; invOpen = false; tmGrid = false; tmSettle = 0;
    tmSlot = trophy3dNear(c3p.x, c3p.z, 1.7f);
    if (tmSlot < 0) { tmSlot = 0; for (int i = 0; i < TROPHY_SLOTS; i++) if (trophyKind[i] < 0) { tmSlot = i; break; } }
    if (trophyKind[tmSlot] >= 0) { tmTab = trophyKind[tmSlot]; tmSel = trophyIdx[tmSlot]; }
    else { tmTab = TROPHY_TOOL; tmSel = pickTier < 0 ? 0 : pickTier; }
    trophy3dCamera(tmSlot, tmEye, tmTarget);
    playSfx(SFX_TAB);
}
static void tmPickSlot(int slot) {
    if (slot == tmSlot) return;
    tmSlot = slot; tmGrid = false;
    if (trophyKind[slot] >= 0) { tmTab = trophyKind[slot]; tmSel = trophyIdx[slot]; }
    playSfx(SFX_CURSOR);
}
static void tmPickTab(int tab) {
    tmTab = (tab + NUM_TROPHY_KINDS) % NUM_TROPHY_KINDS; tmSel = 0; tmSettle = 0; tmGrid = true;
    for (int i = 0; i < trophyCount(tmTab); i++) if (trophyEarned(tmTab, i)) { tmSel = i; break; }
    playSfx(SFX_TAB);
}
static void tmPlace(void) {
    if (!trophyEarned(tmTab, tmSel)) { playSfx(SFX_DENY); return; }
    int was = trophyAt(tmTab, tmSel);
    if (was == tmSlot) { tmGrid = false; playSfx(SFX_CURSOR); return; }
    if (was >= 0) { trophyKind[was] = TROPHY_NONE; trophyIdx[was] = -1; }     // it moves here
    trophyKind[tmSlot] = tmTab; trophyIdx[tmSlot] = tmSel;
    tmGrid = false;
    saveDirty = true;
    playSfx(SFX_BUY);
}
static void tmRemove(void) {
    if (trophyKind[tmSlot] < 0) { playSfx(SFX_DENY); return; }
    trophyKind[tmSlot] = TROPHY_NONE; trophyIdx[tmSlot] = -1;
    tmGrid = false;
    saveDirty = true;
    playSfx(SFX_BREAK);
}
static void trophyTick(u32 kDown, touchPosition t) {
    int n = trophyCount(tmTab), before = tmTab * 64 + tmSel;
    if (kDown & KEY_L) tmPickTab(tmTab - 1);
    else if (kDown & KEY_R) tmPickTab(tmTab + 1);
    else if (kDown & KEY_X) tmRemove();
    else if (tmGrid) {
        int s = tmSel;
        if ((kDown & KEY_DLEFT) && s % TM_COLS == 0) { tmGrid = false; playSfx(SFX_CURSOR); }   // off the left edge: back to the pedestals
        else if (kDown & KEY_DLEFT) s--;
        if ((kDown & KEY_DRIGHT) && s % TM_COLS < TM_COLS - 1 && s + 1 < n) s++;
        if ((kDown & KEY_DUP) && s >= TM_COLS) s -= TM_COLS;
        if ((kDown & KEY_DDOWN) && s + TM_COLS < n) s += TM_COLS;
        if (s != tmSel) { tmSel = s; playSfx(SFX_CURSOR); }
        if (kDown & KEY_A) tmPlace();
        else if (kDown & KEY_B) { tmGrid = false; playSfx(SFX_CURSOR); }
    } else {
        int s = tmSlot;
        if ((kDown & KEY_DRIGHT) && s < 4) { tmGrid = true; playSfx(SFX_CURSOR); }
        else if (kDown & KEY_DRIGHT) s -= 4;
        if ((kDown & KEY_DLEFT) && s < 4) s += 4;
        if ((kDown & KEY_DUP) && (s & 3) > 0) s--;
        if ((kDown & KEY_DDOWN) && (s & 3) < 3) s++;
        tmPickSlot(s);
        if (kDown & KEY_A) { tmGrid = true; playSfx(SFX_TAB); }
        else if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); }
    }
    if (kDown & KEY_TOUCH) {
        for (int i = 0; i < TROPHY_SLOTS; i++) {
            int x, y;
            tmSlotXY(i, &x, &y);
            if (inRect(t, x, y, 40, 32)) { if (i == tmSlot) tmGrid = false; tmPickSlot(i); }
        }
        int tab = uiTabHit(TM_X, TM_TAB_Y, TM_W, NUM_TROPHY_KINDS, t.px, t.py);
        if (tab >= 0) tmPickTab(tab);
        int cx = (t.px - TM_X) / TM_CW, cy = (t.py - TM_GRID_Y) / TM_CH, i = cy * TM_COLS + cx;
        if (tab < 0 && t.px >= TM_X && cx < TM_COLS && t.py >= TM_GRID_Y && cy < TM_ROWS && i < trophyCount(tmTab)) {
            if (tmGrid && i == tmSel) tmPlace();       // a second tap puts it up
            else { tmSel = i; tmGrid = true; playSfx(SFX_CURSOR); }
        }
        if (inRect(t, TM_MAP_X, TM_BTN_Y, TM_MAP_W, TM_BTN_H)) { menu = MENU_NONE; playSfx(SFX_TAB); }
        else if (inRect(t, TM_X, TM_BTN_Y, 68, TM_BTN_H)) tmRemove();
        else if (inRect(t, TM_X + 70, TM_BTN_Y, TM_W - 70, TM_BTN_H)) { if (tmGrid) tmPlace(); else { tmGrid = true; playSfx(SFX_TAB); } }
    }
    if (tmTab * 64 + tmSel != before) tmSettle = 0;
    else if (tmSettle < 100) tmSettle++;
}
// What stands on the pedestals this frame (cheap when nothing changed)
static void trophySync(void) {
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        static Trophy shown;                           // the one being considered stays up while its model waits
        Trophy t;
        memset(&t, 0, sizeof t);
        t.kind = trophyKind[i]; t.idx = trophyIdx[i];
        if (menu == MENU_TROPHY && i == tmSlot && tmGrid && trophyEarned(tmTab, tmSel)) {
            t.kind = tmTab; t.idx = tmSel;
            if (tmSettle < 8 && shown.kind >= 0) t = shown;
        }
        if (i == tmSlot) shown = t;
        trophy3dSet(i, &t);
    }
    trophy3dFocus(menu == MENU_TROPHY ? tmSlot : -1);
}
// The menu's camera: glides from your eyes to the chosen pedestal, and back when you close it
static void trophyCam3d(void) {
    bool on = menu == MENU_TROPHY && !c3Room() && !cam3.inCave;
    if (on) tmCam += (1.0f - tmCam) * 0.14f;
    else tmCam = tmCam > 0.03f && menu == MENU_NONE && !c3Room() && !cam3.inCave && !fishView3 ? tmCam * 0.8f : 0;
    g3.hideYou = tmCam > 0.4f;                         // you'd be standing in the picture
    if (tmCam <= 0) return;
    float e[3], g[3], k = tmCam * tmCam * (3 - 2 * tmCam);
    trophy3dCamera(tmSlot, e, g);
    for (int i = 0; i < 3; i++) { tmEye[i] += (e[i] - tmEye[i]) * 0.16f; tmTarget[i] += (g[i] - tmTarget[i]) * 0.16f; }
    float dx = tmTarget[0] - tmEye[0], dy = tmTarget[1] - tmEye[1], dz = tmTarget[2] - tmEye[2];
    float yaw = atan2f(-dx, -dz), pitch = atan2f(dy, sqrtf(dx * dx + dz * dz)), d = yaw - cam3.yaw;
    while (d > (float)M_PI) d -= 2 * (float)M_PI;
    while (d < -(float)M_PI) d += 2 * (float)M_PI;
    for (int i = 0; i < 3; i++) cam3.eye[i] += (tmEye[i] - cam3.eye[i]) * k;
    cam3.yaw += d * k;
    cam3.pitch += (pitch - cam3.pitch) * k;
}
static void drawTrophyMenu(void);

// ---- The Wardrobe's camera: you step onto the rug and face it, wearing what you're trying on ----
static void wardCam3d(void) {
    static bool was;
    static float fromX, fromZ, fromYaw, fromPitch, k, eye[3], yaw, pitch;
    static C3Camera last;               // last frame's picture: where the camera starts from
    static int settle, before[NUM_LOOK_SLOTS];
    bool on = menu == MENU_WARDROBE && !c3Room() && scene == SCENE_TOWN;
    float x, z, look[3];
    places3dWardrobeStand(&x, &z);
    if (on && !was) {
        fromX = c3p.x; fromZ = c3p.z; fromYaw = c3p.yaw; fromPitch = c3p.pitch;
        memcpy(eye, last.eye, sizeof eye); yaw = last.yaw; pitch = last.pitch;
        memcpy(wardShown, lookSel, sizeof wardShown);
        wardSpin = 0; settle = 0; k = 1;
    }
    if (!on && was && !plazaMoved && menu == MENU_NONE && !c3Room() && scene == SCENE_TOWN) {   // back where you stood
        c3p.x = fromX; c3p.z = fromZ; c3p.yaw = fromYaw; c3p.pitch = fromPitch;
        c3Camera(&g3, &cam3);
    }
    was = on;
    plazaMoved = false;
    g3.dressing = on;
    if (on) {
        settle = memcmp(before, wardBrowse, sizeof before) ? 0 : settle + 1;
        memcpy(before, wardBrowse, sizeof before);
        if (settle == 5) memcpy(wardShown, wardBrowse, sizeof wardShown);
        c3p.x = x; c3p.z = z; c3p.pitch = 0; c3p.yaw = (float)M_PI * 0.5f + wardSpin;
        look[0] = x; look[1] = 0.70f; look[2] = z;
        float e[3] = { x - 2.6f, 1.35f, z + 0.5f }, dx = look[0] - e[0], dy = look[1] - e[1], dz = look[2] - e[2];
        float d = atan2f(-dx, -dz) - yaw;
        while (d > (float)M_PI) d -= 2 * (float)M_PI;
        while (d < -(float)M_PI) d += 2 * (float)M_PI;
        for (int i = 0; i < 3; i++) eye[i] += (e[i] - eye[i]) * 0.16f;
        yaw += d * 0.16f;
        pitch += (atan2f(dy, sqrtf(dx * dx + dz * dz)) - pitch) * 0.16f;
        k = 1;
    } else k = k > 0.03f && menu == MENU_NONE && !c3Room() && !fishView3 ? k * 0.8f : 0;
    if (k > 0) {                        // closing: glide back behind you
        float d = yaw - cam3.yaw;
        while (d > (float)M_PI) d -= 2 * (float)M_PI;
        while (d < -(float)M_PI) d += 2 * (float)M_PI;
        for (int i = 0; i < 3; i++) cam3.eye[i] += (eye[i] - cam3.eye[i]) * k;
        cam3.yaw += d * k;
        cam3.pitch += (pitch - cam3.pitch) * k;
    }
    last = cam3;
}

// Bottom screen pages (drawn with drawBottom): which one, and the tab rail on the right
enum { TAB_HOME, TAB_BAG, TAB_MAP, TAB_QUESTS, TAB_PETS, TAB_COOP, NUM_TABS };   // Co-op only shows in co-op
static int infoTab = TAB_HOME;
static int petStyle = -1;               // Pets page: this pet's tricks + outfits are open (-1 = the list)
static int petStyleSel;                 // the outfit last tapped there (its name / how to get it)
#define RAIL_X 272
#define RAIL_W 48
static int railTabs(void) { return coopActive() ? NUM_TABS : TAB_COOP; }   // the Co-op tab: only while playing together
static int railTabH(void) { return 240 / railTabs(); }                     // 48 solo, 40 in co-op
static int infoBottom(void) { return 238; }

// true if the touch was on the rail (switches the page)
static bool infoRailTouch(touchPosition t) {
    if (t.px < RAIL_X || t.py >= railTabH() * railTabs()) return false;
    int tab = t.py / railTabH();
    petStyle = -1;
    if (tab != infoTab) { infoTab = tab; playSfx(SFX_TAB); }
    return true;
}

static bool petsPageTouch(touchPosition t);
static void openGemMenu(void);                 // gemcut_menu.h
static void gemTick(u32 kDown, touchPosition t);
static void drawGemMenu(void);
static void drawGemTop(void);
static void gemIcon(int ore, float x, float y, float s, float a);
static void gemNeedStr(int tier, char* out, size_t n);
static const char* countStr(int n);
static bool bagTouch(touchPosition t);
// Already at the floor: on it, or just in front of it (atDigFace3 misses that spot because it counts
// as the floor before, e.g. after a boss knock-back)
static bool atFloorSpot3(void) { return atDigFace3() || (c3InCave() && c3p.z < c3FloorFrontZ(&g3) + 3.0f); }

// ---- The Shop is a room you walk into (places3d.c builds it) ----
static const char* const SHOP_INTRO[] = {
    "Well hello there, a new face! Welcome to The Shop. I'm Barnaby, and I've kept this shop since the first miner came to town.",
    "Here's how the Haven works. Walk into the cave past the plaza and swing your pickaxe at the rock. Every block you break drops ore in your backpack.",
    "When your backpack is full, carry it to the Marketplace and sell it. The deeper you dig, the richer the ore. Watch out: every 25th floor a boss block waits.",
    "That's where I come in! Spend your coins here on UPGRADES: harder hits, a bigger backpack, faster clicks and more. Bring me ore and Perfect gems for a better PICKAXE.",
    "Gems, you ask? Opal cuts them at the GEM CUTTER, in the corner past the Alchemist. Bring a few of your rarest ores and a steady hand.",
    "Dig all the way down and the Rebirth Room opens. Rebirth starts you over, but stronger every time, with new worlds to mine.",
    "Oh, and my friend Willow sells pets in her corner behind this shop. Fancy new clothes? The Wardrobe stands by the plaza. Daily quests go up on the Quest Board.",
    "Right, enough of my chatter. Come to the counter any time. Let's see what you'd like!",
};
// Willow's first chat at the Pet Corner: the same npcui.c box as Barnaby (<= 4 lines a page)
static const char* const PET_INTRO[] = {
    "Oh, hello! I'm Willow, and this is my Pet Corner. Every critter in that pen was raised right here behind The Shop.",
    "A pet follows you into the cave and digs right beside you. The more it mines, the more it levels up and the harder it digs.",
    "Pick one you like, and come back any time to swap buddies. Have a look and see which one catches your eye!",
};
// Opal at the Gem Cutter: the same face in every world, dressed for each (shopkeep3d.c)
static const char* const GEM_INTRO[] = {
    "Oh! Careful, the wheel is spinning. I'm Opal, and this is my Gem Cutter. Every good pickaxe and drill starts right here.",
    "Bring me three ore of one kind and we'll cut a gem. A light runs across it: stop the light on the bright line, three times.",
    "Three clean strokes make a PERFECT gem, and those are what the Shop forges tools with. It goes in your gem pouch, safe even through a Rebirth.",
    "A slip is no shame. I'll buy the gem anyway, and your next one gets easier every time. Shall we?",
};
// Every rebirth world's Shop has its own keeper (shopkeep3d.c), who says hello once
static const char* const KEEPER_INTRO[NUM_CAVES][3] = {
    { "", "", "" },
    { "Hah! Mind the sparks, they bite. I'm Cinda, and this is the Ember Forge. Barnaby taught me everything, then I learned to hit harder.",
      "Crimson rock laughs at Haven steel. Bring me Crimson ore, and gems from the Gem Cutter, and I'll forge you picks that can take the heat.",
      "And two things you won't find anywhere else: a Tempered Edge for your swings and Molten Crits. They only burn this hot here in Crimson!" },
    { "Brr, shut the door, quick! Hello there! I'm Sigrid. Welcome to Frostbite Outfitters, the warmest spot in the whole Frost world.",
      "Out here your fingers freeze and your pack fills up fast. My Fur-Lined Pack carries more, and my Hand Warmers keep your taps quick.",
      "They're made for this cold, so they only help while you're in Frost. Now, what can I wrap up for you?" },
    { "Oh my, a visitor! Come in, dearie. I'm Granny Morel, and Spore & Sprout has grown in this grotto longer than I can remember.",
      "Down here we dig with drills, not picks. Bring me glowing Fungal ore and a few Perfect gems and I'll grow you one, good and sharp.",
      "Try my Spore Feed: your pets will dig like little moles. My Truffle Nose sniffs out the rare stuff. Both only work in the Fungal caves, mind." },
    { "Ah. The stars said you would come. I'm Astra, keeper of the Starfall Emporium. Everything here fell from the sky.",
      "The Celestial caves are the last and the hardest. My star-forged drills cut rock the others can't even scratch.",
      "My Star Chart guides your crits and my Meteor Hammer cracks the bosses. Their magic only answers here, under these stars." },
};
static const char* const KEEPER_HELLO[NUM_CAVES][4] = {
    { "Welcome back!", "What'll it be today?", "Fresh stock, just in!", "Ah, my best customer!" },
    { "Forge is hot!", "Back for more steel?", "Strike while it's hot!", "Mind the sparks!" },
    { "Brr, come in!", "Warm up by the stove!", "Snug as a bug!", "Fresh furs today!" },
    { "Hello, dearie!", "Mind the spores!", "Fresh caps today!", "Oh, it's you again!" },
    { "Welcome, stargazer.", "The stars align!", "Fresh from the sky!", "I foresaw this." },
};
static bool keeperIntroSeen(void) { return curCave == 0 ? shopIntroSeen : (shopIntroWorlds >> curCave) & 1; }

static void openShopMenu(void) { menu = MENU_SHOP; menuSel = 0; invOpen = false; playSfx(SFX_SHOP_OPEN); }
// The tool wall (chase #55): walk up to the rack, A opens its touch GUI on the bottom screen,
// starting on the tool you're standing in front of
static int forgeFlash;                  // frames of the "just forged" sparkle (counts down)
static void openToolWall(void) {
    menu = MENU_FORGE; invOpen = false;
    menuSel = places3dRackSlot();
    if (menuSel >= pickWorldCount(curCave)) menuSel = pickWorldCount(curCave) - 1;
    forgeFlash = 0;
    playSfx(SFX_SHOP_OPEN);
}
// Tool wall layout (bottom screen, 320 x 240): the set on the left, the chosen tool on the right,
// Close + Forge buttons along the bottom
#define TW_LIST_X 6
#define TW_LIST_Y 29
#define TW_LIST_W 118
#define TW_LIST_H 176
#define TW_DET_X  130
#define TW_DET_Y  28
#define TW_DET_W  184
#define TW_DET_H  178
#define TW_BTN_Y  212
#define TW_BTN_H  24
static int toolWallPitch(void) {        // row height: 3-5 tools share the list
    int n = pickWorldCount(curCave), p = n > 0 ? TW_LIST_H / n : 44;
    return p > 44 ? 44 : p;
}
static void drawToolWall(void);
static void drawToolWallTop(void);
static void forgeAt(int sel) {
    int tier = pickWorldFirst(curCave) + sel;
    if (tier < 0 || tier >= NUM_PICKS) return;
    if (pickOwned[tier]) { setToast(tier == pickTier ? "It's already in your hand" : "You already have this one"); return; }
    craftPick(tier);
    if (pickOwned[tier]) forgeFlash = 45;            // forged: sparks on the big picture
}
static void forgeTouch(touchPosition t) {
    int n = pickWorldCount(curCave), pitch = toolWallPitch();
    for (int i = 0; i < n; i++)
        if (inRect(t, TW_LIST_X, TW_LIST_Y + i * pitch, TW_LIST_W, pitch - 3)) {
            if (menuSel != i) { menuSel = i; playSfx(SFX_CURSOR); }
            return;
        }
    if (inRect(t, TW_DET_X, TW_BTN_Y, TW_DET_W, TW_BTN_H)) { forgeAt(menuSel); return; }
    if (inRect(t, TW_LIST_X, TW_BTN_Y, TW_LIST_W, TW_BTN_H)) { menu = MENU_NONE; playSfx(SFX_TAB); }
}
static void enterShop3(void) {
    places3dEnterShop();
    roomFade = 17;                                     // black, until the room is ready
    invOpen = false;
    playSfx(SFX_SHOP_OPEN);
    places3dSay(NPC_BARNABY, keeperIntroSeen() ? KEEPER_HELLO[curCave][rand() % 4] : "Come in, come in!");
}
static void leaveShop3(void) {
    places3dLeaveShop();
    roomFade = 16;
    playSfx(SFX_CURSOR);
}
static void talkToBarnaby(void) {
    invOpen = false;
    if (keeperIntroSeen()) { openShopMenu(); return; }   // after the first chat: straight to the shop
    menu = MENU_TALK;
    if (curCave == 0) npcuiOpen(NPC_BARNABY, SHOP_INTRO, (int)(sizeof SHOP_INTRO / sizeof SHOP_INTRO[0]));
    else              npcuiOpen(NPC_BARNABY, KEEPER_INTRO[curCave], 3);   // this world's keeper (places3d asks shopkeep3d)
    playSfx(SFX_TAB);
}

// Everything you do in the 3D world (when no menu is open)
static void update3dInput(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    bool lHeld = (kHeld & KEY_L) != 0;                 // L: sprint (L + D-Pad / X are co-op pings)

    // ---- walk + look ----
    float fwd = cp.dy / 156.0f, strafe = cp.dx / 156.0f;
    if (fabsf(fwd) < 0.15f) fwd = 0;
    if (fabsf(strafe) < 0.15f) strafe = 0;
    circlePosition cs = { 0, 0 };
    hidCstickRead(&cs);                                // New 3DS C-Stick looks around
    float dYaw = 0, dPitch = 0;
    if (abs(cs.dx) > 12) dYaw -= cs.dx / 146.0f * 0.055f;
    if (abs(cs.dy) > 12) dPitch += cs.dy / 146.0f * 0.04f;
    if (!lHeld) {                                      // D-Pad looks too (every 3DS has one)
        if (kHeld & KEY_DLEFT)  dYaw += 0.05f;
        if (kHeld & KEY_DRIGHT) dYaw -= 0.05f;
        if (kHeld & KEY_DUP)    dPitch += 0.035f;
        if (kHeld & KEY_DDOWN)  dPitch -= 0.035f;
    }
    float ls = gSettings.lookSpeed / 3.0f;            // Settings: look speed, invert look
    dYaw *= ls; dPitch *= ls;
    if (gSettings.invertY) dPitch = -dPitch;
    c3p.thirdPerson = gSettings.thirdPerson;         // camera view: Settings (START > Settings)
    c3Look(dYaw, dPitch);
    if (g3Old) fill3d();                             // first frame of a loaded save: you may stand in the cave, against its blocks
    c3Move(&g3, fwd, strafe, (kDown & KEY_B) != 0, lHeld);

    if (kDown & KEY_R) invOpen = !invOpen;
    spot3 = c3Spot(&g3);

    // ---- aim ----
    aim3Cx = aim3Cy = -1;
    int cx, cy;
    if (c3InCave() && !floorCleared && c3Raycast(&g3, &cx, &cy, &aim3Dist)) { aim3Cx = cx; aim3Cy = cy; }

    // ---- A: use what's here, or mine. ZR: always mine (New 3DS) ----
    if ((kDown & KEY_ZR) && !(kDown & KEY_A) && aim3Cx >= 0 && !floorCleared) {
        singleTapBlock(aim3Cx, aim3Cy); c3p.swing = 8; mineTapAge = 0; holdTimer = 0;
    } else if (kDown & KEY_A) {
        if (nearSeller())     sellAll();
        else if (nearShop())  enterShop3();
        else if (spot3 == SPOT_SHOPKEEP) talkToBarnaby();
        else if (spot3 == SPOT_SHOPDOOR) leaveShop3();
        else if (spot3 == SPOT_TOOLWALL) openToolWall();
        else if (spot3 == SPOT_WARDROBE) { menu = MENU_WARDROBE; menuSel = 0; invOpen = false; playSfx(SFX_TAB); }
        else if (spot3 == SPOT_PETS) {
            invOpen = false;
            if (!petIntroSeen) {                       // first visit: Willow talks in Barnaby's dialogue box
                menu = MENU_TALK;
                npcuiOpen(NPC_WILLOW, PET_INTRO, (int)(sizeof PET_INTRO / sizeof PET_INTRO[0]));
                playSfx(SFX_TAB);
            } else {
                menu = MENU_PETS; menuSel = 0; playSfx(SFX_SHOP_OPEN);
                places3dSay(NPC_WILLOW, petActive >= 0 ? "How's your buddy doing?" : "Which one catches your eye?");
            }
        }
        else if (spot3 == SPOT_GEMS) {
            invOpen = false;
            if (!gemIntroSeen) {                       // first visit: Opal explains cutting
                menu = MENU_TALK;
                npcuiOpen(NPC_OPAL, GEM_INTRO, (int)(sizeof GEM_INTRO / sizeof GEM_INTRO[0]));
                playSfx(SFX_TAB);
            } else openGemMenu();
        }
        else if (nearPortal()) { menu = MENU_CAVES; menuSel = curCave; invOpen = false; playSfx(SFX_SHOP_OPEN); }
        else if (nearDoor())  enterRoom();             // the Rebirth Room
        else if (nearAlch())  { menu = MENU_ALCH;  menuSel = 0; invOpen = false; playSfx(SFX_ALCH_OPEN); }
        else if (nearBoard())    { menu = MENU_STATS; statsTab = 0; menuSel = 0; invOpen = false; resetConfirm = false; }
        else if (nearTrophies()) { menu = MENU_STATS; statsTab = 1; menuSel = 0; invOpen = false; }
        else if (nearQuestBoard()) { questCheckDay(false); menu = MENU_QUEST; menuSel = fabsf(c3p.x - BIGJOB_X) < 1.8f ? QUEST_BIG : 0; invOpen = false; playSfx(SFX_TAB); }
        else if (nearFishSpot()) { c3PlaceAtDock(coopMyDockSpot()); townArea = 2; invOpen = false; startFishing(); }   // co-op: your own spot on the wide dock
        else if (nearMerchant()) {
            if (merchantHere()) { merchantRoll(); merchantTab = 0; menu = MENU_MERCHANT; menuSel = 0; invOpen = false; playSfx(SFX_SHOP_OPEN); }
            else setToast("The merchant only visits on some nights");
        }
        else if (nearGong3()) ringGong();              // the Boss Gong: fight the boss that beat you again
        else if (floorCleared && c3InCave()) goNextFloor();
        else if (aim3Cx >= 0) { singleTapBlock(aim3Cx, aim3Cy); c3p.swing = 8; mineTapAge = 0; }
        holdTimer = 0;
    } else if ((kHeld & (KEY_A | KEY_ZR)) && aim3Cx >= 0) {   // hold A or ZR: Fast Clicks, same rate as holding a tap
        int iv = holdInterval();
        holdTimer += 4;                                // quarter-frames
        if (iv > 0 && holdTimer >= iv) {
            holdTapBlock(aim3Cx, aim3Cy);
            if (c3p.swing <= 0) c3p.swing = 8;
            holdTimer -= iv;
            if (holdTimer >= iv) holdTimer = 0;
        } else if (iv <= 0) holdTimer = 0;
    }

    // ---- B by the Shop door: out ----
    if ((kDown & KEY_B) && c3Room() == ROOM_SHOP && spot3 == SPOT_SHOPDOOR) leaveShop3();

    // ---- Y: sell menu / fish log (camera view is in Settings now) ----
    if (kDown & KEY_Y) {
        if (nearFishSpot()) openFishLog(false);
        else if (nearSeller()) {                       // Marketplace: choose what to sell
            if (sellRowCount() == 0) { setToast("Nothing to sell"); playSfx(SFX_DENY); }
            else {
                menu = MENU_SELL; menuSel = 0; sellScroll = 0; invOpen = false;
                sellQty = inventory[sellRowType(0)];
                playSfx(SFX_TAB);
            }
        }
        else if (nearTrophies()) openTrophyMenu();
    }

    // ---- X: the rail cart ----
    if ((kDown & KEY_X) && !lHeld) {
        if (c3CanRide(&g3)) {                     // the Mine Cart: ride the rails
            c3p.riding = true;
            float face = -c3FloorFrontZ(&g3);   // blocks from the mouth to the dig
            c3p.rideDir = c3DistToTown() > face * 0.5f ? 1.0f : -1.0f;               // deep half: up, else down
            setToast(c3p.rideDir > 0 ? "All aboard! Riding up to town" : "All aboard! Riding down to the dig");
            playSfx(SFX_TAB);
        } else if (g3.partnerRiding) {
            setToast("%s is riding the cart right now", coopNames(COOP_NAMES_RIDER));   // one cart in co-op
        } else if (c3InCave()) {
            setToast("Stand by the rails to call the cart");
        }
    }

    // ---- touch: the bottom screen is a map of this floor ----
    if (infoTab >= railTabs()) infoTab = TAB_HOME;               // co-op ended while on the Co-op tab
    if ((kDown & KEY_TOUCH) && infoRailTouch(touch)) return;     // bottom screen page tabs
    if (infoTab == TAB_COOP && (kHeld & KEY_TOUCH) && coopTouchPage(touch)) return;   // Co-op page: trading, menu (held: + / - repeat)
    if (infoTab == TAB_PETS && (kDown & KEY_TOUCH) && petsPageTouch(touch)) return;  // Pets page: Mining / Following, Call, Rest
    if (floorCleared) {
        clearTimer++;
        if ((kDown & KEY_TOUCH) && clearTimer > 20 && inRect(touch, BTN_X, BTN_Y, BTN_W, BTN_H)) goNextFloor();
        else if ((kDown & KEY_TOUCH) && clearTimer > 20 && bossRetryReady() &&
                 inRect(touch, RETRY_BTN_X, RETRY_BTN_Y, RETRY_BTN_W, RETRY_BTN_H)) ringGong();   // = ringing the Boss Gong
        return;
    }
    if (infoTab == TAB_HOME && (kDown & KEY_TOUCH) && inRect(touch, 138, 83, 131, 22)) cartToggle();   // Home: the cart's auto-sell switch
    if (infoTab == TAB_BAG && (kDown & KEY_TOUCH)) bagTouch(touch);     // Bag page: pick an ore, next page, Mine Cart switch
}

// What the town takes from the world you're in: the pets in Willow's pen, the Shop's signs, the sign over the cave
static void worldSigns3d(void) {
    places3dSetPenPets(petWorldFirst(curCave), PETS_PER_WORLD);   // Willow's pen: this world's pets
    places3dSetWorld(curCave);                                     // each world's Shop has its own keeper...
    {   // ...and its own signs (name, motto, labels, the board over the door)
        int y0, y1;
        if (boardsSetShopWorld(curCave, shops3dName(curCave), shops3dMotto(curCave), &y0, &y1))
            gfx3dSetBoardTex(boardsPixels(), BOARDS_TEX_W, BOARDS_TEX_H, y0, y1);
    }
    {   // the sign over the cave mouth names the current world: "FUNGAL" / "CAVE"
        char wn[24]; int k = 0;
        for (const char* c = CAVES[curCave].name; *c && *c != ' ' && k < (int)sizeof wn - 1; c++) wn[k++] = (char)toupper((unsigned char)*c);
        wn[k] = 0;
        int y0, y1;
        if (boardsSetCaveSign(curCave, wn, &y0, &y1)) gfx3dSetBoardTex(boardsPixels(), BOARDS_TEX_W, BOARDS_TEX_H, y0, y1);
    }
}

// The Stats Board and Quest Board show their writing in 3D (boards3d.c paints
// it into one texture). Repainted only when you're near the Hall and only
// when a line changed, at most twice a second.
static void fmtTime(char* out, size_t n, long long frames);
static void boards3dFeed(void) {
    static int pickInfoKey = -1;
    int key = pickTier * 8 + curCave;
    for (int i = 0; i < 8; i++) key = key * 2 + (i < pickWorldCount(curCave) && pickOwned[pickWorldFirst(curCave) + i]);
    if (pickInfoKey != key) {                           // the Shop: your tool on the counter, this world's set on the rack
        unsigned char rgb[8][3];
        int f = pickWorldFirst(curCave), n = pickWorldCount(curCave), mask = 1;
        if (n > 7) n = 7;
        rgb[0][0] = PICKS[pickTier].r; rgb[0][1] = PICKS[pickTier].g; rgb[0][2] = PICKS[pickTier].b;
        for (int i = 0; i < n; i++) {
            const PickInfo* p = &PICKS[f + i];
            rgb[i + 1][0] = p->r; rgb[i + 1][1] = p->g; rgb[i + 1][2] = p->b;
            if (pickOwned[f + i]) mask |= 1 << (i + 1);
        }
        places3dSetShopInfo(n + 1, (const unsigned char (*)[3])rgb, mask, PICKS[f].drill);
        places3dSetShopTools(f, pickTier);
        pickInfoKey = key;
    }
    worldSigns3d();
    static bool first = true;
    if (c3Room() || (!first && frameCount % 30 != 7)) return;
    // The Hall of Fame boards stand around z 40. Their writing is painted on the CPU and
    // re-uploaded, and the play-time clocks change every second: only keep it fresh when
    // you're close enough to read it (it used to repaint from anywhere in town).
    float dx = c3p.x - 0.0f, dz = c3p.z - 40.0f;
    if (!first && dx * dx + dz * dz > 16.0f * 16.0f) return;
    first = false;

    static BoardsInput in;
    memset(&in, 0, sizeof in);
    long long ore = 0;
    for (int t = STONE; t < NUM_TYPES; t++) ore += oreMined[t];
    char m[32];
#define BST(L, ...) do { BoardStat* b_ = &in.stats[in.nStats++]; snprintf(b_->label, sizeof b_->label, "%s", L); snprintf(b_->value, sizeof b_->value, __VA_ARGS__); } while (0)
    // eight big ones: the board is small, so they have to read from a few steps away (all of them: the menu)
    fmtTime(m, sizeof m, playFrames);             BST("Play time", "%s", m);
                                                  BST("Rebirths", "%d", rebirths);
                                                  BST("Max depth", "%d", deepestAny());
    fmtNum(m, sizeof m, statFloors);              BST("Floors cleared", "%s", m);
    fmtNum(m, sizeof m, statBlocks);              BST("Blocks broken", "%s", m);
    fmtNum(m, sizeof m, ore);                     BST("Ore collected", "%s", m);
    fmtNum(m, sizeof m, statEarned);              BST("Money earned", "$%s", m);
    in.stats[in.nStats - 1].gold = true;
                                                  BST("Achievement bonus", "+%d%%", achBonusPct());
    in.stats[in.nStats - 1].gold = true;
#undef BST

    in.nQuests = NUM_DAILY;
    for (int i = 0; i < NUM_QUESTS; i++) {               // the three notes, then the Big Job's poster
        const Quest* q = &quests[i];
        BoardQuest* b = i == QUEST_BIG ? &in.big : &in.quests[i];
        describeQuest(q, b->text, sizeof b->text);
        char a[24], g[24];
        fmtNum(a, sizeof a, q->prog);
        fmtNum(g, sizeof g, q->goal);
        snprintf(b->count, sizeof b->count, "%s / %s", a, g);
        b->frac = q->goal > 0 ? (float)q->prog / (float)q->goal : 0.0f;
        if (b->frac > 1.0f) b->frac = 1.0f;
        if (q->cash > 0) { fmtNum(a, sizeof a, questCash(q)); snprintf(b->reward, sizeof b->reward, "$%s", a); }   // the note already says "Reward"
        else if (q->recipe >= 0) snprintf(b->reward, sizeof b->reward, "%s ingredients", RECIPES[q->recipe].name);
        b->state = q->claimed ? 2 : questReady(i) ? 1 : 0;
        if (q->kind == Q_ORE && q->ore >= 0) {
            b->hasOre = true;
            b->ore[0] = BLOCKS[q->ore].r; b->ore[1] = BLOCKS[q->ore].g; b->ore[2] = BLOCKS[q->ore].b;
        }
    }
    snprintf(in.bigTitle, sizeof in.bigTitle, "%s", bigJobTitle(&quests[QUEST_BIG]));
    snprintf(in.bigShards, sizeof in.bigShards, "+%d Star Shards", quests[QUEST_BIG].shards);
    int left = daysToNewWeek();
    if (left > 1) snprintf(in.bigFoot, sizeof in.bigFoot, "%d days left", left);
    else          snprintf(in.bigFoot, sizeof in.bigFoot, "Last day!");
    int s = secsToNewDay();
    snprintf(in.questFoot, sizeof in.questFoot, "New quests in %dh %02dm", s / 3600, (s / 60) % 60);

    int y0, y1;
    if (boardsUpdate(&in, &y0, &y1)) gfx3dSetBoardTex(boardsPixels(), BOARDS_TEX_W, BOARDS_TEX_H, y0, y1);
}

// Runs every frame in town (menus open or not): the world keeps moving
static void update3dWorld(void) {
    fill3d();
    if (c3p.riding && g3.partnerRiding && !cart3dAboard()) {   // co-op: you both jumped for the one cart at once
        c3p.riding = false;
        setToast("%s got to the cart first", coopNames(COOP_NAMES_RIDER));
    }
    if (bossKnock3 && floorNum == bossBackFloor - 1) { // a boss beat the clock: step back out in front of the floor before it
        c3PlaceBeforeFloor(&g3);
        bossKnock3 = false;
    }
    c3KeepOut(&g3);                                    // the floor can change under you (co-op, new world)
    townArea = c3Room() ? 0 : c3p.x > 18.0f ? 2 : c3p.z > 33.0f ? 1 : 0;   // for the rules that still ask (fishing, merchant)
    if (menu == MENU_FISH || (menu == MENU_FISHLOG && fishLogFromFishing)) townArea = 2;
    fishSync3D();                                      // fishing state for the 3D view (cheap) and the teammates
    fishSyncCoop();

    int pf = c3PlayerFloor(&g3);                       // walked into a brand-new floor: show its name
    // Once and only once per floor: only the floor you're digging (floorNum) can pop it, and only
    // the first time you reach it. Walking back through old floors, leaving town, switching worlds,
    // walking off or redigging after a boss never shows it again.
    if (pf != floor3Shown) {
        if (pf > 0 && pf == floorNum && pf > floorBannered[curCave]) {
            floorBannered[curCave] = pf;
            banner3Floor = pf;
            if (banner3Timer > 30) { if (banner3Timer < 100) banner3Timer = 100; }  // already up: swap the number, don't fade in again
            else banner3Timer = 120;
        }
        floor3Shown = pf;
    }
    if (banner3Timer > 0) banner3Timer--;

    // A cleared floor starts the next one by itself after a short beat (no "Next floor" prompt).
    // A boss knock-back still stops here: dig this floor again or ring the Boss Gong.
    // Co-op: the host moves everyone down (guests would only ask the host).
    static int autoNext3;
    if (floorCleared && scene == SCENE_TOWN && !c3Room() && !bossRetryReady() && (!coopActive() || coopIsHost())) {
        if (++autoNext3 >= AUTO_NEXT_FRAMES) { autoNext3 = 0; goNextFloor(); }
    } else autoNext3 = 0;

    c3ShakeScale = gSettings.shake ? 1.0f : 0.0f;     // Settings: screen shake
    c3HeadBob = gSettings.headBob;                    // Settings: head bobbing
    fx3d();
    c3Tick(&g3);
    c3Camera(&g3, &cam3);
    fishCam3d();
    trophyCam3d();
    wardCam3d();
    trophySync();
    look3d();
    places3dTick(&g3);                                 // Barnaby / Willow look at you, pen pets play
    boards3dFeed();                                    // the Stats + Quest Boards' writing
    if (roomFade > 0 && places3dShopReady()) roomFade--;
    c3Detail = gSettings.detail;        // Settings > Graphics detail (chase #48)
    amb3dKeep = osGet3DSliderState() > 0.01f ? AMB_STEREO_KEEP : 1.0f;   // 3D slider up: everything is drawn twice, so fewer particles in town
    meshSetOriginZ(cam3.eye[2] < -32.0f || cam3.eye[2] > 128.0f ? floorf(cam3.eye[2]) : 0.0f);   // down in the mine, or in the Shop: keep the GPU's numbers small
    c3Build(&g3, &cam3, gfx3dFacRects());

    // co-op: where you are and what you aim at
    coopSetLocalPose(c3p.x, c3p.z, c3p.yaw, (c3p.swing > 0 ? (c3p.swing > 4 ? 2 : 3) : ((int)(c3p.walk * 2.2f) & 1))
                                           | (c3p.riding ? COOP_ANIM_RIDING : 0) | (c3p.thirdPerson ? 0 : COOP_ANIM_FPV));   // riding the shared Mine Cart
    coopSetLocalY(c3p.y);
    coopSetLocalAim(aim3Cx, aim3Cy);
    coopSetLocalScene(scene == SCENE_ROOM ? 2 : c3Room() == ROOM_SHOP ? 3 : 0);   // town and cave are one 3D world; the Shop is its own room
}

static void leaveRoom(void) {
    roomPrompt = PROMPT_NONE;
    scene = SCENE_TOWN;                    // the main loop puts you back in front of the door (c3ExitRoom)
    playSfx(SFX_PORTAL);
}

// Talking to the guide: in co-op everyone has to be in the room (chase's rule)
static void roomTalk(void) {
    if (coopActive() && !coopAllInScene(2)) {
        setToast("Rebirth Room: waiting for %s", coopNames(COOP_NAMES_OUT_OF_ROOM));
        playSfx(SFX_DENY);
        return;
    }
    roomPrompt = (money >= rebirthCost() && hasRebirthKey()) ? PROMPT_ASK : PROMPT_BROKE;
    playSfx(SFX_TAB);
}

// ---- Rebirth modifiers (chase #50): the guide's pick, the Star Altar's shop ----
#define MODCARD_X(i) (8 + (i) * 104)
#define MODCARD_Y    34
#define MODCARD_W    96
#define MODCARD_H    156
#define ALTAR_COLS   5                    // the altar's menu: a grid of emblems, the chosen one's card under it
#define ALTAR_X_(i)  (8 + ((i) % ALTAR_COLS) * 61)
#define ALTAR_Y_(i)  (33 + ((i) / ALTAR_COLS) * 55)
#define ALTAR_CW     60
#define ALTAR_CH     53
static void openModPick(void) {
    if (modOfferRb != rebirths) {                         // one offer per rebirth: walking out doesn't reroll it
        modOffer((unsigned)rand() ^ (unsigned)(rebirths * 2654435761u), modOffers);
        modOfferRb = rebirths;
        saveDirty = true;
    }
    modSel = 0;
    for (int i = 0; i < MOD_OFFER; i++) if (modOffers[i] == runMod) modSel = i;   // start on last run's pick if offered
    roomPrompt = PROMPT_MOD;
    playSfx(SFX_ALCH_OPEN);
}
static void buyModLevel(int m) {
    int c = modCost(modLevel[m]);
    if (c < 0) { setToast("%s is already at its best", modName(m)); playSfx(SFX_DENY); return; }
    if (starShards < c) { setToast("Not enough Star Shards (%d needed)", c); playSfx(SFX_DENY); return; }
    starShards -= c;
    modLevel[m]++;
    char e[48];
    modEffect(m, modLevel[m], e, sizeof e);
    setToast("%s is now level %d: %s", modName(m), modLevel[m], e);
    playSfx(SFX_BUY);
    saveDirty = true;
}
static void updateModPick(u32 kDown, touchPosition touch) {
    if (kDown & (KEY_DLEFT | KEY_CPAD_LEFT))  { modSel = (modSel + MOD_OFFER - 1) % MOD_OFFER; playSfx(SFX_CURSOR); }
    if (kDown & (KEY_DRIGHT | KEY_CPAD_RIGHT)) { modSel = (modSel + 1) % MOD_OFFER; playSfx(SFX_CURSOR); }
    bool pick = (kDown & KEY_A) != 0;
    if (kDown & KEY_TOUCH)
        for (int i = 0; i < MOD_OFFER; i++)
            if (inRect(touch, MODCARD_X(i), MODCARD_Y, MODCARD_W, MODCARD_H)) {
                if (modSel == i) pick = true; else { modSel = i; playSfx(SFX_CURSOR); }   // tap to choose, tap again to take it
            }
    if ((kDown & KEY_TOUCH) && inRect(touch, 100, 196, 120, 34)) pick = true;
    if (kDown & KEY_B) { roomPrompt = PROMPT_NONE; playSfx(SFX_TAB); return; }
    if (!pick) return;
    if (coopActive() && !coopAllInScene(2)) {
        roomPrompt = PROMPT_NONE;
        setToast("Rebirth Room: waiting for %s", coopNames(COOP_NAMES_OUT_OF_ROOM));
        playSfx(SFX_DENY);
        return;
    }
    pendingMod = modOffers[modSel];
    startRebirth();                                       // co-op: records your vote; everyone's vote = all reborn
}
static void updateAltar(u32 kDown, touchPosition touch) {
    int step = 0;
    if (kDown & (KEY_DUP | KEY_CPAD_UP))       step = NUM_MODS - ALTAR_COLS;
    if (kDown & (KEY_DDOWN | KEY_CPAD_DOWN))   step = ALTAR_COLS;
    if (kDown & (KEY_DLEFT | KEY_CPAD_LEFT))   step = NUM_MODS - 1;
    if (kDown & (KEY_DRIGHT | KEY_CPAD_RIGHT)) step = 1;
    if (step) { altarSel = (altarSel + step) % NUM_MODS; playSfx(SFX_CURSOR); }
    if (kDown & KEY_A) buyModLevel(altarSel);
    if (kDown & KEY_TOUCH) {
        for (int i = 0; i < NUM_MODS; i++)
            if (inRect(touch, ALTAR_X_(i), ALTAR_Y_(i), ALTAR_CW, ALTAR_CH) && altarSel != i) { altarSel = i; playSfx(SFX_CURSOR); }
        if (inRect(touch, 8, 204, 170, 30)) buyModLevel(altarSel);
        if (inRect(touch, 250, 204, 62, 30)) { roomPrompt = PROMPT_NONE; playSfx(SFX_TAB); return; }
    }
    if (kDown & KEY_B) { roomPrompt = PROMPT_NONE; playSfx(SFX_TAB); }
}

static int roomTalkState(void) {
    if (roomPrompt == PROMPT_ASK || roomPrompt == PROMPT_MOD) return R3_TALK_ASK;
    if (roomPrompt == PROMPT_BROKE) return R3_TALK_BROKE;
    if (coopActive() && (coopLocalReady() || coopPartnerReady())) return R3_TALK_WAIT;
    return R3_TALK_NONE;
}

// The buttons drive your miner (walk, look, mine), not a menu. Then they go through Settings > Controls
// (controlsMap) and the button hints show your own buttons; in menus A stays select and B stays back.
static bool worldControls(void) {
    return menu == MENU_NONE && fxTimer == 0 && !coopLobbyOpen() && !(scene == SCENE_ROOM && roomPrompt != PROMPT_NONE);
}

static void updateRoom(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    if (roomPrompt == PROMPT_ASK) {
        bool yes = (kDown & KEY_A) || ((kDown & KEY_TOUCH) && inRect(touch, YES_X, PBTN_Y, PBTN_W, PBTN_H));
        bool no  = (kDown & KEY_B) || ((kDown & KEY_TOUCH) && inRect(touch, NO_X, PBTN_Y, PBTN_W, PBTN_H));
        if (yes) {
            if (coopActive() && !coopAllInScene(2)) {          // a teammate walked out while you were deciding
                roomPrompt = PROMPT_NONE;
                setToast("Rebirth Room: waiting for %s", coopNames(COOP_NAMES_OUT_OF_ROOM));
                playSfx(SFX_DENY);
            } else openModPick();                              // pick this run's modifier, then the rebirth (chase #50)
        }
        else if (no) declineRebirth();
        return;
    }
    if (roomPrompt == PROMPT_MOD)   { updateModPick(kDown, touch); return; }
    if (roomPrompt == PROMPT_ALTAR) { updateAltar(kDown, touch); return; }
    if (roomPrompt == PROMPT_BROKE) {
        if ((kDown & (KEY_A | KEY_B)) || ((kDown & KEY_TOUCH) && inRect(touch, OK_X, PBTN_Y, PBTN_W, PBTN_H)))
            roomPrompt = PROMPT_NONE;
        return;
    }
    if (!gfx3dReady()) { if (kDown & KEY_B) leaveRoom(); return; }

    // ---- walk + look: the same controls as the town ----
    bool lHeld = (kHeld & KEY_L) != 0;
    float fwd = cp.dy / 156.0f, strafe = cp.dx / 156.0f;
    if (fabsf(fwd) < 0.15f) fwd = 0;
    if (fabsf(strafe) < 0.15f) strafe = 0;
    circlePosition cs = { 0, 0 };
    hidCstickRead(&cs);
    float dYaw = 0, dPitch = 0;
    if (abs(cs.dx) > 12) dYaw -= cs.dx / 146.0f * 0.055f;
    if (abs(cs.dy) > 12) dPitch += cs.dy / 146.0f * 0.04f;
    if (kHeld & KEY_DLEFT)  dYaw += 0.05f;
    if (kHeld & KEY_DRIGHT) dYaw -= 0.05f;
    if (kHeld & KEY_DUP)    dPitch += 0.035f;
    if (kHeld & KEY_DDOWN)  dPitch -= 0.035f;
    float ls = gSettings.lookSpeed / 3.0f;
    dYaw *= ls; dPitch *= ls;
    if (gSettings.invertY) dPitch = -dPitch;
    c3p.thirdPerson = gSettings.thirdPerson;         // camera view: Settings (START > Settings)
    c3Look(dYaw, dPitch);
    if (g3Old) fill3d();                             // first frame of a loaded save: you may stand in the cave, against its blocks
    c3Move(&g3, fwd, strafe, (kDown & KEY_B) != 0, lHeld);

    int sp = r3Spot(c3p.x, c3p.z);
    if ((kDown & KEY_A) && sp == R3_SPOT_GUIDE) roomTalk();
    if ((kDown & KEY_A) && sp == R3_SPOT_ALTAR) { roomPrompt = PROMPT_ALTAR; playSfx(SFX_ALCH_OPEN); }
    if (((kDown & (KEY_A | KEY_B)) && sp == R3_SPOT_DOOR) || r3InPortal(c3p.x, c3p.z)) leaveRoom();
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
    if ((kDown & (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT | KEY_A | KEY_B | KEY_X | KEY_Y | KEY_L | KEY_R | KEY_ZL | KEY_ZR | KEY_SELECT))   // (any button: players can move them)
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

// Ore textures carry the world's tint, and the atlas holds that world's cave walls:
// bake them again whenever the world changes (also used by the 3D view)
static void blockArtForWorld(void) {
    static int bakedCave = -1;
    if (bakedCave == curCave) return;
    static unsigned char rgb[NUM_TYPES][3];
    for (int i = 0; i < NUM_TYPES; i++) { rgb[i][0] = BLOCKS[i].r; rgb[i][1] = BLOCKS[i].g; rgb[i][2] = BLOCKS[i].b; }
    blockArtBake(curCave, rgb, cave()->tintPct, cave()->tr, cave()->tg, cave()->tb);
    bakedCave = curCave;
}

static void worldsTick(u32 kDown, touchPosition t);            // progress_menus.h
static void statsTick(u32 kDown, touchPosition t);
static void trophyHallTick(u32 kDown, touchPosition t);
static void wardrobeTick(u32 kDown, touchPosition t, circlePosition cp);
static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    frameCount++;
    blockArtForWorld();
    blockArtAnimate(curCave, floorNum, frameCount);   // living back walls: lava flows, crystals twinkle, worms crawl (blockart.c)
    playFrames++;
    runFrames++;
    cameraTick(kDown, kHeld, cp);
    comboTick();
    if (toastTimer > 0) toastTimer--;
    hudTick(money, toastTimer);
    if (critFlash > 0) critFlash--;
    if (comboFlash > 0) comboFlash--;
    if (noticeTimer > 0) noticeTimer--;
    if (keyBanner > 0) keyBanner--;
    {   // potion timers; Mushroom Stew (Fungal) skips STEW_PCT% of the ticks per level
        static int stewAcc;
        bool tick = true;
        if (worldUp(UP_STEW) > 0) { stewAcc += STEW_PCT * worldUp(UP_STEW); if (stewAcc >= 100) { stewAcc -= 100; tick = false; } }
        for (int k = 0; k < NUM_PKINDS && tick; k++)
            if (potFrames[k] > 0 && --potFrames[k] == 0) potMult[k] = 0;
    }

    if (++saveTimer >= 60 * 30) { saveTimer = 0; saveDirty = true; }

    // Rebirth explosion: nothing else happens until it finishes
    if (fxTimer > 0) {
        fxTimer++;
        if (fxTimer < FX_BLACK) {                // the ground heaves, kicks again as the shock comes back off the walls, and never quite settles
            float s = 0.5f * expf(-fxTimer / 22.0f) + 0.045f;
            if (fxTimer >= 25) s += 0.16f * expf(-(fxTimer - 25) / 9.0f);        // (in step with the echoes in its sound)
            if (fxTimer >= 63) s += 0.10f * expf(-(fxTimer - 63) / 9.0f);
            c3Shake(s);
        }
        if (fxTimer == FX_REBIRTH) doRebirth();  // the screen is fully black here
        if (fxTimer >= FX_END) fxTimer = 0;
        return;
    }

    gemWatch();
    extrasTick();                                 // pets, achievements

#if DEBUG_CHEATS
    if (kDown & KEY_ZL) {                         // ZL toggles the cheat menu from anywhere
        if (menu == MENU_CHEAT) menu = MENU_NONE;
        else { menu = MENU_CHEAT; menuSel = 0; invOpen = false; roomPrompt = PROMPT_NONE; }
        cheatPickSel = -1;                        // always start back on the main list
        goto done;
    }
    if (menu == MENU_CHEAT) {
        if (cheatPickSel >= 0) {                  // tool-grant sub-list: pick a tool, A grants it
            if (kDown & KEY_DUP)   cheatPickSel = (cheatPickSel + NUM_PICKS - 1) % NUM_PICKS;
            if (kDown & KEY_DDOWN) cheatPickSel = (cheatPickSel + 1) % NUM_PICKS;
            if (kDown & KEY_B)     cheatPickSel = -1;                    // back to the main list
            else if (kDown & KEY_A) cheatGrantPick(cheatPickSel);
        } else {
            if (kDown & KEY_DUP)   menuSel = (menuSel + NUM_CHEATS - 1) % NUM_CHEATS;
            if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % NUM_CHEATS;
            if (kDown & KEY_B)     menu = MENU_NONE;
            else if (kDown & KEY_A) runCheat(menuSel);
        }
        goto done;
    }
#endif

    if (worldControls()) { kDown = controlsMap(kDown); kHeld = controlsMap(kHeld); }   // Settings > Controls: from here on, KEY_A = "mine / use"...

    if ((kDown & KEY_SELECT) && upgradeLevel[UP_CART] > 0) cartToggle();   // Mine Cart auto-sell on/off, from anywhere

    if (scene == SCENE_ROOM) { updateRoom(kDown, kHeld, touch, cp); goto done; }

    if (menu == MENU_FISH) { fishTick(kDown, kHeld); goto done; }   // fishing uses A (hold) itself
    if (menu == MENU_FISHLOG) { fishLogTick(kDown); goto done; }

    if (coopLobbyOpen()) goto done;               // the co-op lobby uses the buttons itself

    // ---- Menus ----
    if (menu == MENU_TALK) {                      // talking to Barnaby / Willow: A / B turn the pages
        int who = npcuiSpeaker();
        if (npcuiInput(kDown)) {
            if (who == NPC_OPAL) {
                if (!gemIntroSeen) { gemIntroSeen = true; saveDirty = true; }
                openGemMenu();
            } else if (who == NPC_WILLOW) {       // Willow's intro ends at her pet menu
                if (!petIntroSeen) { petIntroSeen = true; saveDirty = true; }
                menu = MENU_PETS; menuSel = 0; playSfx(SFX_SHOP_OPEN);
            } else {
                if (curCave == 0) { if (!shopIntroSeen) { shopIntroSeen = true; saveDirty = true; } }
                else if (!keeperIntroSeen()) { shopIntroWorlds |= 1 << curCave; saveDirty = true; }
                openShopMenu();                   // the intro ends at the counter
            }
        }
        goto done;
    }
    if (menu == MENU_GEMS)   { gemTick(kDown, touch); goto done; }      // the Gem Cutter
    if (menu == MENU_TROPHY) { trophyTick(kDown, touch); goto done; }   // the Trophy Walk
    if (menu == MENU_CAVES)    { worldsTick(kDown, touch); goto done; }       // these four: progress_menus.h
    if (menu == MENU_WARDROBE) { wardrobeTick(kDown, touch, cp); goto done; }
    if (menu == MENU_STATS)    { if (statsTab == 1) trophyHallTick(kDown, touch); else statsTick(kDown, touch); goto done; }
    if (menu != MENU_NONE) {
        int rows = menuRowCount();
        if (menuSel >= rows) menuSel = rows - 1;
        if (kDown & KEY_DUP)   menuSel = (menuSel + rows - 1) % rows;
        if (kDown & KEY_DDOWN) menuSel = (menuSel + 1) % rows;
        if ((kDown & (KEY_DUP | KEY_DDOWN)) && rows > 1) playSfx(SFX_CURSOR);
        if (kDown & KEY_B)     menu = MENU_NONE;

        if (menu == MENU_SHOP) {
            int step = (kDown & (KEY_DRIGHT | KEY_R)) ? 1 : (kDown & (KEY_DLEFT | KEY_L)) ? -1 : 0;
            if (step) {                                      // switch tab (Mining .. Tools, wraps round)
                shopTab = (shopTab + step + NUM_STABS) % NUM_STABS;
                playSfx(SFX_TAB);
                menuSel = 0;
            } else if (kDown & (KEY_A | KEY_X)) {
                if (shopTab == ST_TOOLS) { if (kDown & KEY_A) craftPick(pickWorldFirst(curCave) + menuSel); }
                else {
                    int id = shopUpgradeAt(menuSel), lv = upgradeLevel[id];
                    if (kDown & KEY_A) buyUpgrade(id); else buyUpgradeMax(id);   // X: as many levels as you can afford
                    if (upgradeLevel[id] > lv) shopBuyFlash = 20;
                }
            }
        } else if (menu == MENU_FORGE) {                     // the tool wall: A forges, touch works too
            if (kDown & KEY_A) forgeAt(menuSel);
            if (kDown & KEY_TOUCH) forgeTouch(touch);
        } else if (menu == MENU_PETS) {                      // Willow's Pet Corner
            int pet = menuSel < PETS_PER_WORLD ? petWorldFirst(curCave) + menuSel : -1;
            if (kDown & KEY_X) {                              // its tricks + outfits (Pets tab)
                if (pet >= 0 && petOwned[pet]) { menu = MENU_NONE; infoTab = TAB_PETS; petStyle = pet; petStyleSel = accSel[pet]; playSfx(SFX_TAB); }
                else playSfx(SFX_DENY);
            } else if (kDown & KEY_A) petAction(pet >= 0 ? pet : NUM_PETS);
        } else if (menu == MENU_SELL) {
            int type = sellRowType(menuSel);
            int have = type >= 0 ? invFree(type) : 0;                  // minus ore on a trade table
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
            if (kDown & (KEY_DLEFT | KEY_DRIGHT)) {          // Potions / World Brews / Merchant's
                alchTab = (alchTab + ((kDown & KEY_DRIGHT) ? 1 : 2)) % 3;
                if (menuSel >= ALCH_ROWS[alchTab]) menuSel = ALCH_ROWS[alchTab] - 1;
                playSfx(SFX_TAB);
            } else if (kDown & KEY_A) {
                if (alchTab < 2) craftPotion(ALCH_FIRST[alchTab] + menuSel);
                else { setToast("Only the traveling merchant sells these"); playSfx(SFX_DENY); }
            }
            if (kDown & KEY_X) drinkPotion(ALCH_FIRST[alchTab] + menuSel);
        } else if (menu == MENU_MERCHANT) {
            if (kDown & (KEY_DLEFT | KEY_DRIGHT)) { merchantTab ^= 1; playSfx(SFX_TAB); }      // tonight's goods / Star Exchange
            else if (kDown & KEY_A) { if (merchantTab) buyStar(menuSel); else buyDeal(menuSel); }
        } else if (menu == MENU_QUEST) {
            if (kDown & KEY_A) claimQuest(menuSel);
        }
        goto done;
    }

    // ---- The 3D world: walk, look, use places, mine (update3dInput) ----
    update3dInput(kDown, kHeld, touch, cp);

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
    float w = fontWidthC(buf, scale, color);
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

// A world key (keyart.c), in the middle of a box of 16 x 9 pixels of size s, top-left at (x, y):
// the picture painted for that size is used. dim = a key you don't have (dark)
static void drawWorldKey(float x, float y, float s, int world, bool dim) {
    int w, h, size = s >= 5 ? KEYPIC_HERO : s >= 3 ? KEYPIC_LARGE : s >= 2 ? KEYPIC_MED : s >= 1.5f ? KEYPIC_SMALL : KEYPIC_TINY;
    keyPicSize(size, &w, &h);
    drawKeyPic(world, size, floorf(x + (16 * s - w) / 2), floorf(y + (9 * s - h) / 2), dim);
}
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

// ---- Shop look: a wooden shop counter with brass trim ----
// Each world's Shop menu has its own look (chase, Dec 12): Haven's planks and brass, the Ember
// Forge's riveted iron with glowing seams, Frostbite's frosted wood under snow, Spore & Sprout's
// mossy boards and glowing caps, the Starfall Emporium's midnight marble and gold.
typedef struct {
    u8 border[3], plank[3], seam[3], header[3], trim[3], rivet[3];
    u8 row[3], rowSel[3], rowHi[3], rowHiSel[3], rowShadow[3], outline[3], outlineIn[3], pointer[3];
    u8 tabOff[3], tabOffText[3], title[3], desc[3], special[3];
} ShopTheme;
static const ShopTheme SHOP_THEMES[NUM_CAVES] = {
    { {22,16,12},{46,34,25},{40,29,21},{30,22,16},{205,160,80},{230,190,100},
      {60,45,32},{98,74,48},{78,59,42},{134,104,66},{34,24,17},{230,188,90},{120,90,50},{255,220,110},
      {40,30,22},{160,145,125},{252,214,96},{205,192,170},{255,214,110} },
    { {14,10,10},{40,34,36},{54,44,46},{26,20,22},{255,120,40},{150,140,145},
      {58,48,50},{96,56,44},{80,68,70},{150,90,62},{22,16,18},{255,140,60},{120,50,30},{255,170,70},
      {34,28,30},{176,146,136},{255,172,64},{214,190,180},{255,140,60} },
    { {34,44,62},{66,80,102},{58,72,92},{42,54,74},{200,232,255},{235,245,255},
      {62,78,102},{80,112,152},{82,98,122},{150,190,232},{36,44,60},{214,242,255},{70,100,140},{224,246,255},
      {48,60,80},{176,194,214},{226,244,255},{206,222,240},{176,232,255} },
    { {18,24,16},{44,40,30},{38,52,32},{26,34,22},{130,220,110},{214,130,210},
      {52,56,40},{66,94,58},{72,80,56},{112,164,92},{26,30,20},{150,240,140},{58,108,68},{184,255,170},
      {34,40,28},{160,182,140},{184,255,150},{210,212,180},{170,255,200} },
    { {10,10,30},{26,26,62},{34,34,76},{16,16,44},{236,198,96},{255,236,160},
      {40,40,88},{62,56,126},{54,54,108},{116,104,190},{16,16,40},{240,206,110},{72,62,146},{255,230,140},
      {26,26,62},{164,164,214},{255,222,120},{206,212,246},{255,226,130} },
};
static int uiShopTheme;                 // which world's look the Shop menu wears right now
#define TH (&SHOP_THEMES[uiShopTheme < 0 || uiShopTheme >= NUM_CAVES ? 0 : uiShopTheme])
#define TC(c) (c)[0], (c)[1], (c)[2]

static void shopPanelDeco(void) {     // the world's little touches round the frame
    int w = uiShopTheme, f = frameCount;
    if (w == 1) {                                                   // embers drifting up the footer, a glowing seam
        for (int i = 0; i < 14; i++) {
            int t = (f + i * 37) % 90, x = 24 + (i * 53) % 352 + (int)(3 * sinf((f + i * 20) * 0.05f));
            rect(x, 234 - t * 0.25f, 1, 1, 255, 140 + (i * 7) % 80, 40, 255 - t * 2);
        }
        for (int x = 22; x < 378; x += 30) { rect(x, 19, 2, 2, 120, 110, 116, 255); rect(x, 232, 2, 2, 120, 110, 116, 255); }
        rect(18, 213, 364, 1, 255, 90, 20, 120 + (int)(60 * sinf(f * 0.08f)));
    } else if (w == 2) {                                            // a snow cap, icicles, falling flakes
        for (int x = 16; x < 384; x += 4) {
            int h = 2 + ((x * 7) % 5 == 0) + ((x / 4) % 3 == 0);
            rect(x, 14 - h + 2, 4, h, 244, 248, 255, 255);
        }
        for (int x = 24; x < 380; x += 9) { int l = 2 + (x * 13) % 5; rect(x, 38, 1, l, 200, 230, 250, 230); }
        for (int i = 0; i < 12; i++) {
            int y = (f / 2 + i * 41) % 22, x = 22 + (i * 61) % 356 + (int)(2 * sinf((f + i * 30) * 0.04f));
            rect(x, 214 + y, 1, 1, 255, 255, 255, 200);
        }
    } else if (w == 3) {                                            // moss along the top, glowing caps, spores
        for (int x = 16; x < 384; x += 3) {
            int d = 1 + (x * 5) % 4;
            rect(x, 14, 3, d, 70 + (x * 3) % 30, 130 + (x * 7) % 30, 56, 255);
        }
        static const int CX[4] = { 22, 34, 366, 354 };
        for (int i = 0; i < 4; i++) {
            float g = 0.75f + 0.25f * sinf(f * 0.05f + i);
            int cx = CX[i], cy = 226 + (i & 1) * 3;
            rect(cx + 1, cy, 1, 5, 230, 220, 200, 255);
            rect(cx - 1, cy - 2, 5, 2, (int)(120 * g), (int)(255 * g), (int)(200 * g), 255);
        }
        for (int i = 0; i < 10; i++) {
            int t = (f + i * 53) % 160, x = 30 + (i * 37) % 340 + (int)(6 * sinf((f + i * 25) * 0.03f));
            rect(x, 230 - t * 0.12f, 1, 1, 170, 255, 200, 200 - t);
        }
    } else if (w == 4) {                                            // stars twinkling over the marble, gold corner stars
        for (int i = 0; i < 40; i++) {
            int x = 20 + (i * 97) % 360, y = 18 + (i * 61) % 216;
            int a = 60 + (int)(90 * (0.5f + 0.5f * sinf(f * 0.06f + i * 1.7f)));
            rect(x, y, 1, 1, 230, 232, 255, a);
        }
        static const int SX[2] = { 20, 375 }, SY[2] = { 18, 229 };
        for (int i = 0; i < 2; i++)
            for (int j = 0; j < 2; j++) {
                rect(SX[i] + 2, SY[j], 1, 5, TC(TH->trim), 255);
                rect(SX[i], SY[j] + 2, 5, 1, TC(TH->trim), 255);
            }
    }
}
static void shopPanel(void) {
    const ShopTheme* t = TH;
    rect(16, 14, 368, 224, TC(t->border), 250);
    rect(18, 16, 364, 220, TC(t->plank), 250);
    if (uiShopTheme == 4) {                                          // marble: soft diagonal veins instead of plank seams
        for (int k = 0; k < 9; k++) for (int y = 38; y < 212; y += 2) rect(30 + k * 42 + (y - 38) / 5, y, 1, 1, TC(t->seam), 160);
    } else {
        for (int x = 18; x < 382; x += 26) rect(x, 38, 1, 174, TC(t->seam), 250);
    }
    rect(18, 16, 364, 21, TC(t->header), 255);                      // header bar
    rect(18, 37, 364, 1, TC(t->trim), 255);                          // trim
    rect(18, 212, 364, 1, TC(t->trim), 255);
    static const int rx[2] = { 19, 378 }, ry[2] = { 17, 232 };
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) rect(rx[i], ry[j], 3, 3, TC(t->rivet), 255);   // rivets
    if (uiShopTheme) shopPanelDeco();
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
    case UP_WALK:       // winged boot with speed lines
        rect(x + 5, y + 1, 4, 7, 80, 160, 230, 255);       // shaft
        rect(x + 5, y + 1, 4, 1, 200, 230, 255, 255);      // cuff
        rect(x + 4, y + 7, 8, 3, 80, 160, 230, 255);       // foot
        rect(x + 4, y + 10, 8, 2, 60, 60, 70, 255);        // sole
        rect(x + 9, y + 2, 3, 2, 235, 240, 255, 255);      // little wing
        rect(x + 9, y + 4, 2, 1, 235, 240, 255, 255);
        rect(x, y + 3, 4, 1, 255, 255, 255, 200);          // speed lines
        rect(x + 1, y + 6, 3, 1, 255, 255, 255, 200);
        rect(x, y + 9, 3, 1, 255, 255, 255, 200);
        break;
    case UP_RHYTHM:     // a glove with a beat
        rect(x + 2, y + 4, 7, 7, 200, 120, 70, 255);
        rect(x + 2, y + 1, 2, 4, 200, 120, 70, 255); rect(x + 4, y, 2, 4, 200, 120, 70, 255); rect(x + 6, y + 1, 2, 4, 200, 120, 70, 255);
        rect(x + 9, y + 5, 2, 3, 200, 120, 70, 255);
        rect(x + 2, y + 9, 7, 2, 240, 200, 90, 255);
        break;
    case UP_POLISH:     // a cloth and a shining gem
        rect(x + 4, y + 2, 6, 6, 110, 220, 235, 255); rect(x + 5, y + 3, 2, 2, 230, 255, 255, 255);
        rect(x + 1, y + 7, 7, 4, 230, 210, 170, 255);
        rect(x + 10, y, 1, 3, 255, 255, 255, 220); rect(x + 9, y + 1, 3, 1, 255, 255, 255, 220);
        break;
    case UP_TEMPER:     // a glowing blade on the anvil
        rect(x + 1, y + 8, 10, 2, 90, 90, 100, 255); rect(x + 3, y + 10, 6, 2, 70, 70, 80, 255);
        rect(x + 2, y + 3, 9, 3, 255, 140, 50, 255); rect(x + 2, y + 3, 9, 1, 255, 220, 120, 255);
        rect(x, y + 4, 2, 1, 120, 84, 52, 255);
        break;
    case UP_MOLTEN:     // a burst of molten fire
        rect(x + 4, y + 1, 4, 10, 255, 110, 30, 255); rect(x + 1, y + 4, 10, 4, 255, 110, 30, 255);
        rect(x + 5, y + 4, 2, 4, 255, 230, 120, 255);
        rect(x + 2, y + 2, 2, 2, 255, 170, 60, 255); rect(x + 8, y + 8, 2, 2, 255, 170, 60, 255);
        break;
    case UP_FURPACK:    // a pack with a fur trim
        rect(x + 2, y + 3, 8, 9, 90, 130, 180, 255);
        rect(x + 1, y + 2, 10, 3, 240, 240, 236, 255);
        rect(x + 4, y + 7, 4, 2, 60, 90, 130, 255);
        break;
    case UP_WARMERS:    // two little red mittens
        rect(x + 1, y + 3, 4, 7, 210, 60, 70, 255); rect(x, y + 4, 1, 3, 210, 60, 70, 255);
        rect(x + 7, y + 3, 4, 7, 210, 60, 70, 255); rect(x + 11, y + 4, 1, 3, 210, 60, 70, 255);
        rect(x + 1, y + 9, 4, 2, 240, 240, 236, 255); rect(x + 7, y + 9, 4, 2, 240, 240, 236, 255);
        break;
    case UP_SPOREFEED:  // a bowl of glowing spores
        rect(x + 1, y + 7, 10, 3, 150, 100, 70, 255); rect(x + 2, y + 10, 8, 2, 120, 80, 56, 255);
        rect(x + 3, y + 4, 2, 2, 150, 255, 190, 255); rect(x + 6, y + 2, 2, 2, 200, 150, 255, 255); rect(x + 8, y + 5, 2, 2, 150, 255, 190, 255);
        break;
    case UP_TRUFFLE:    // a sniffing snout over a truffle
        rect(x + 1, y + 2, 6, 5, 230, 170, 170, 255); rect(x + 2, y + 4, 1, 1, 120, 60, 60, 255); rect(x + 4, y + 4, 1, 1, 120, 60, 60, 255);
        rect(x + 6, y + 8, 5, 4, 90, 64, 44, 255); rect(x + 7, y + 8, 1, 1, 140, 110, 80, 255);
        break;
    case UP_STARCHART:  // a scroll with stars on it
        rect(x + 1, y + 2, 10, 8, 230, 216, 170, 255); rect(x, y + 1, 2, 10, 190, 170, 120, 255); rect(x + 10, y + 1, 2, 10, 190, 170, 120, 255);
        rect(x + 3, y + 4, 1, 1, 60, 60, 140, 255); rect(x + 6, y + 3, 1, 1, 60, 60, 140, 255); rect(x + 8, y + 6, 1, 1, 60, 60, 140, 255); rect(x + 4, y + 7, 1, 1, 60, 60, 140, 255);
        break;
    case UP_METEOR:     // a falling meteor with a tail
        rect(x + 6, y + 6, 5, 5, 150, 120, 110, 255); rect(x + 7, y + 7, 2, 2, 255, 200, 120, 255);
        rect(x + 4, y + 4, 2, 2, 255, 170, 80, 255); rect(x + 2, y + 2, 2, 2, 255, 220, 140, 220); rect(x, y, 2, 2, 255, 240, 200, 160);
        break;
    case UP_STEADY:     // a steady hand over a level combo bar
        rect(x + 1, y + 9, 10, 3, 40, 40, 50, 255); rect(x + 2, y + 10, 6, 1, 255, 190, 60, 255);
        rect(x + 3, y + 3, 6, 5, 230, 180, 140, 255); rect(x + 3, y + 1, 1, 3, 230, 180, 140, 255);
        rect(x + 5, y, 1, 3, 230, 180, 140, 255); rect(x + 7, y + 1, 1, 3, 230, 180, 140, 255);
        rect(x + 9, y + 4, 2, 2, 230, 180, 140, 255); rect(x + 3, y + 7, 6, 1, 190, 140, 110, 255);
        break;
    case UP_SLAYER:     // a cracked boss rock with a sword through it
        rect(x + 1, y + 4, 9, 8, 120, 110, 120, 255); rect(x + 2, y + 3, 7, 1, 150, 140, 150, 255);
        rect(x + 4, y + 6, 1, 4, 50, 40, 50, 255); rect(x + 5, y + 8, 2, 1, 50, 40, 50, 255);
        rect(x + 8, y, 2, 7, 220, 226, 240, 255); rect(x + 7, y + 6, 4, 1, 230, 190, 80, 255); rect(x + 8, y + 7, 2, 2, 140, 90, 50, 255);
        break;
    case UP_HAGGLE:     // a price tag with a coin
        rect(x + 1, y + 2, 8, 7, 240, 220, 170, 255); rect(x + 9, y + 3, 1, 5, 240, 220, 170, 255); rect(x + 10, y + 4, 1, 3, 240, 220, 170, 255);
        rect(x + 2, y + 3, 1, 1, 90, 70, 50, 255); rect(x + 4, y + 5, 4, 1, 200, 60, 60, 255);
        rect(x + 6, y + 7, 5, 5, 240, 196, 60, 255); rect(x + 8, y + 8, 1, 3, 190, 140, 30, 255);
        break;
    case UP_BOUNTY:     // a pinned quest note with a coin
        rect(x + 1, y + 1, 9, 10, 236, 222, 186, 255); rect(x + 5, y, 2, 2, 210, 60, 60, 255);
        rect(x + 3, y + 4, 5, 1, 120, 100, 80, 255); rect(x + 3, y + 6, 4, 1, 120, 100, 80, 255);
        rect(x + 7, y + 7, 5, 5, 240, 196, 60, 255); rect(x + 9, y + 8, 1, 3, 190, 140, 30, 255);
        break;
    case UP_BREW:       // a potion with a little clock
        rect(x + 2, y + 5, 7, 7, 160, 90, 230, 255); rect(x + 4, y + 2, 3, 3, 200, 220, 240, 255); rect(x + 4, y + 1, 3, 1, 150, 100, 60, 255);
        rect(x + 3, y + 6, 2, 2, 220, 180, 255, 255);
        rect(x + 8, y, 4, 4, 255, 255, 255, 255); rect(x + 9, y + 1, 1, 2, 40, 40, 60, 255); rect(x + 10, y + 2, 1, 1, 40, 40, 60, 255);
        break;
    case UP_TACKLE:     // a hook and a bobber
        rect(x + 6, y, 1, 7, 200, 200, 210, 255); rect(x + 3, y + 7, 4, 1, 200, 200, 210, 255); rect(x + 3, y + 5, 1, 2, 200, 200, 210, 255);
        rect(x + 7, y + 7, 4, 4, 230, 60, 60, 255); rect(x + 7, y + 9, 4, 2, 245, 245, 245, 255); rect(x + 8, y + 6, 2, 1, 60, 60, 60, 255);
        break;
    case UP_TREASMAP:   // a treasure map with an X
        rect(x, y + 2, 12, 9, 226, 200, 140, 255); rect(x, y + 2, 1, 9, 190, 160, 100, 255); rect(x + 11, y + 2, 1, 9, 190, 160, 100, 255);
        rect(x + 2, y + 8, 1, 1, 150, 110, 70, 255); rect(x + 3, y + 7, 2, 1, 150, 110, 70, 255); rect(x + 5, y + 6, 1, 1, 150, 110, 70, 255);
        rect(x + 7, y + 3, 1, 1, 210, 50, 50, 255); rect(x + 9, y + 3, 1, 1, 210, 50, 50, 255); rect(x + 8, y + 4, 1, 1, 210, 50, 50, 255);
        rect(x + 7, y + 5, 1, 1, 210, 50, 50, 255); rect(x + 9, y + 5, 1, 1, 210, 50, 50, 255);
        break;
    case UP_BELLOWS:    // forge bellows puffing fire
        rect(x, y + 4, 7, 6, 140, 90, 50, 255); rect(x + 1, y + 5, 5, 4, 110, 70, 40, 255); rect(x + 7, y + 6, 2, 2, 120, 120, 130, 255);
        rect(x + 9, y + 5, 2, 4, 255, 140, 40, 255); rect(x + 10, y + 3, 2, 2, 255, 200, 90, 255); rect(x + 11, y + 6, 1, 1, 255, 230, 140, 255);
        rect(x + 1, y + 10, 1, 2, 90, 60, 30, 255); rect(x + 5, y + 10, 1, 2, 90, 60, 30, 255);
        break;
    case UP_SKATES:     // an ice skate
        rect(x + 2, y + 1, 5, 6, 230, 236, 245, 255); rect(x + 2, y + 6, 9, 3, 230, 236, 245, 255);
        rect(x + 3, y + 2, 3, 1, 90, 130, 190, 255); rect(x + 3, y + 4, 3, 1, 90, 130, 190, 255);
        rect(x + 1, y + 10, 11, 1, 180, 220, 255, 255); rect(x + 3, y + 9, 1, 1, 150, 160, 170, 255); rect(x + 9, y + 9, 1, 1, 150, 160, 170, 255);
        break;
    case UP_STEW:       // a bowl of mushroom stew
        rect(x + 1, y + 6, 10, 3, 150, 100, 70, 255); rect(x + 2, y + 9, 8, 2, 120, 80, 56, 255);
        rect(x + 2, y + 5, 8, 1, 200, 140, 90, 255);
        rect(x + 3, y + 2, 4, 2, 210, 70, 70, 255); rect(x + 4, y + 4, 2, 1, 236, 226, 200, 255); rect(x + 4, y + 2, 1, 1, 255, 255, 255, 255);
        rect(x + 8, y + 1, 1, 2, 220, 220, 230, 160); rect(x + 9, y, 1, 2, 220, 220, 230, 120);
        break;
    case UP_NEBULA:     // a starry pouch
        rect(x + 2, y + 4, 8, 8, 90, 60, 160, 255); rect(x + 3, y + 2, 6, 2, 120, 90, 190, 255); rect(x + 4, y + 1, 4, 1, 240, 206, 110, 255);
        rect(x + 4, y + 6, 1, 1, 255, 255, 255, 255); rect(x + 7, y + 8, 1, 1, 255, 240, 180, 255); rect(x + 5, y + 10, 1, 1, 200, 220, 255, 255);
        break;
    default:            // anything else: a gem
        rect(x + 3, y + 2, 6, 8, 120, 200, 255, 255);
        rect(x + 1, y + 4, 10, 4, 120, 200, 255, 255);
        break;
    }
}

// ---- The Upgrades Shop (to-do 57): tabs, a list on the left, a detail card on the right ----
static int shopAffordable(int tab) {                 // upgrades in that tab you could buy right now
    if (tab == ST_TOOLS) return 0;
    int ids[NUM_UPGRADES], n = upgradesInTab(tab, ids), k = 0;
    for (int i = 0; i < n; i++) if (upgradeLevel[ids[i]] < upgradeMax(ids[i]) && money >= upgradeCost(ids[i])) k++;
    return k;
}
static void upgradeIconAt(int id, float x, float y, float sc) {   // an upgrade's 12 x 12 icon, scaled up
    C2D_ViewTranslate(x, y);
    C2D_ViewScale(sc, sc);
    upgradeIcon(id, 0, 0);
    C2D_ViewReset();
}
static void shopTabIcon(int tab, float x, float y) {
    const ShopTheme* t = TH;
    switch (tab) {
    case ST_MINING: upgradeIcon(UP_DAMAGE, x, y); break;
    case ST_LOOT:   upgradeIcon(UP_VALUE, x, y); break;
    case ST_EXTRAS: upgradeIcon(UP_WALK, x, y); break;
    case ST_SPECIAL: {                                   // this world's star, glowing
        float g = 0.75f + 0.25f * sinf(frameCount * 0.08f);
        int r = (int)(t->special[0] * g), gg = (int)(t->special[1] * g), b = (int)(t->special[2] * g);
        rect(x + 5, y, 2, 12, r, gg, b, 255); rect(x, y + 5, 12, 2, r, gg, b, 255);
        rect(x + 3, y + 3, 6, 6, r, gg, b, 255); rect(x + 5, y + 5, 2, 2, 255, 255, 255, 255);
        break; }
    default:                                             // Tools: two little picks on a rack
        rect(x, y + 10, 12, 2, 120, 84, 52, 255);
        rect(x + 1, y + 1, 4, 2, 190, 196, 210, 255); rect(x + 2, y + 3, 2, 7, 150, 100, 56, 255);
        rect(x + 7, y + 1, 4, 2, 110, 200, 235, 255); rect(x + 8, y + 3, 2, 7, 150, 100, 56, 255);
        break;
    }
}
static void drawShopTabs(void) {
    const ShopTheme* t = TH;
    static const char* const NAMES[NUM_STABS] = { "MINING", "LOOT", "EXTRAS", "SPECIAL", "TOOLS" };
    // header: the shop's name and its keeper (your money is drawn by drawShopBody)
    float nw = drawTextf(AL_LEFT, 26, 17, 0.5f, C2D_Color32(TC(t->title), 255), "%s", shops3dName(uiShopTheme));
    drawTextf(AL_LEFT, 26 + nw + 6, 20, 0.36f, C2D_Color32(TC(t->desc), 255), "- %s", places3dNpcName(NPC_BARNABY));
    for (int i = 0; i < NUM_STABS; i++) {
        float x = 22 + i * 72, w = 68;
        bool sel = i == shopTab;
        if (sel) {                                       // the open tab joins the card below it
            rect(x, 40, w, 21, TC(t->trim), 255);
            rect(x + 1, 41, w - 2, 21, TC(t->rowSel), 255);
            rect(x + 1, 41, w - 2, 1, TC(t->rowHiSel), 255);
        } else {
            rect(x + 1, 43, w - 2, 16, TC(t->tabOff), 255);
            rect(x + 1, 58, w - 2, 1, TC(t->rowShadow), 255);
        }
        float tw = fontWidthC(NAMES[i], 0.38f, white());
        float ix = x + (w - tw - 15) / 2, ty = sel ? 44 : 45;
        shopTabIcon(i, ix, ty + 1);
        drawTextf(AL_LEFT, ix + 15, ty, 0.38f, C2D_Color32(TC(sel ? t->title : t->tabOffText), 255), "%s", NAMES[i]);
        int k = shopAffordable(i);
        if (k > 0 && !sel) {                             // green bubble: how many you can buy in there
            float bx = x + w - 8, by = 36;
            rect(bx, by, 10, 10, 30, 80, 30, 255);
            rect(bx + 1, by + 1, 8, 8, 110, 210, 110, 255);
            rect(bx + 1, by + 1, 8, 1, 180, 250, 180, 255);
            drawTextf(AL_CENTER, bx + 5, by, 0.3f, C2D_Color32(16, 40, 16, 255), "%d", k > 9 ? 9 : k);
        }
    }
    rect(20, 61, 360, 1, TC(t->trim), 255);
    rect(22 + shopTab * 72 + 1, 61, 66, 1, TC(t->rowSel), 255);
}

// One row of the upgrade list (special = this world's own: a glowing stripe)
static void shopListRow(float x, float y, float w, float h, bool sel, bool special) {
    const ShopTheme* t = TH;
    if (sel) { rect(x - 2, y - 2, w + 4, h + 4, TC(t->outline), 255); rect(x - 1, y - 1, w + 2, h + 2, TC(t->outlineIn), 255); }
    rect(x, y, w, h, TC(sel ? t->rowSel : t->row), 255);
    rect(x, y, w, 1, TC(sel ? t->rowHiSel : t->rowHi), 255);
    rect(x, y + h - 1, w, 1, TC(t->rowShadow), 255);
    if (special) {
        float g = 0.7f + 0.3f * sinf(frameCount * 0.08f + y);
        rect(x, y, 2, h, (int)(t->special[0] * g), (int)(t->special[1] * g), (int)(t->special[2] * g), 255);
        rect(x, y, w, h, TC(t->special), 18);
    }
    if (sel) {                                           // little pointer
        float b = (frameCount / 15) % 2 ? 1.0f : 0.0f;
        rect(x - 6 - b, y + h / 2 - 4, 2, 8, TC(t->pointer), 255);
        rect(x - 4 - b, y + h / 2 - 3, 2, 6, TC(t->pointer), 255);
    }
}

// Splits s into lines no wider than maxW (whole words); returns how many
static int wrapText(const char* s, float scale, float maxW, char out[][64], int maxLines) {
    int n = 0;
    char line[64] = "", buf[128];
    snprintf(buf, sizeof buf, "%s", s);
    for (char* w = strtok(buf, " "); w; w = strtok(NULL, " ")) {
        char tryl[64];
        snprintf(tryl, sizeof tryl, "%s%s%s", line, line[0] ? " " : "", w);
        if (fontWidthC(tryl, scale, white()) > maxW && line[0]) {
            if (n < maxLines) snprintf(out[n++], 64, "%s", line);
            snprintf(line, sizeof line, "%s", w);
        } else snprintf(line, sizeof line, "%s", tryl);
    }
    if (line[0] && n < maxLines) snprintf(out[n++], 64, "%s", line);
    return n;
}

// The card on the right: the selected upgrade up close
static void drawUpgradeCard(int id) {
    const ShopTheme* t = TH;
    int lv = upgradeLevel[id], mx = upgradeMax(id);
    bool special = UPGRADES[id].onlyIn != 0, maxed = lv >= mx;
    long long cost = upgradeCost(id);
    float X = 230, Y = 66, W = 148, H = 144;
    rect(X - 1, Y - 1, W + 2, H + 2, TC(t->outline), 255);
    rect(X, Y, W, H, TC(t->header), 255);
    rect(X, Y, W, 1, TC(t->rowHi), 255);
    // the icon at 2x in its slot
    rect(X + 5, Y + 5, 32, 32, TC(t->outlineIn), 255);
    rect(X + 6, Y + 6, 30, 30, TC(t->rowShadow), 255);
    rect(X + 6, Y + 6, 30, 1, TC(t->row), 255);
    upgradeIconAt(id, X + 9, Y + 9, 2.0f);
    // name + level
    u32 nameCol = C2D_Color32(TC(special ? t->special : t->title), 255);
    float nameScale = fontWidthC(UPGRADES[id].name, 0.46f, nameCol) > W - 46 ? 0.40f : 0.46f;
    drawTextf(AL_LEFT, X + 42, Y + 4, nameScale, nameCol, "%s", UPGRADES[id].name);
    if (maxed) drawTextf(AL_LEFT, X + 42, Y + 20, 0.36f, C2D_Color32(TC(t->pointer), 255), "MAX LEVEL %d", mx);
    else       drawTextf(AL_LEFT, X + 42, Y + 20, 0.36f, C2D_Color32(TC(t->desc), 255), "Level %d / %d", lv, mx);
    {   // level track, a tick every 5 levels
        float bx = X + 6, by = Y + 42, bw = W - 12, fill = mx > 0 ? bw * lv / mx : 0;
        rect(bx - 1, by - 1, bw + 2, 7, TC(t->border), 255);
        rect(bx, by, bw, 5, TC(t->rowShadow), 255);
        rect(bx, by, fill, 5, TC(t->pointer), 255);
        rect(bx, by, fill, 1, 255, 255, 255, 110);
        if (shopBuyFlash > 0 && mx > 0) rect(bx + fill - bw / mx, by - 1, bw / mx, 7, 255, 255, 255, shopBuyFlash * 10);
        for (int k = 5; k < mx; k += 5) rect(bx + bw * k / mx, by, 1, 5, TC(t->border), 200);
    }
    {   // what it does (two lines)
        char lines[3][64];
        int nl = wrapText(UP_TEXT[id].blurb, 0.36f, W - 12, lines, 2);
        for (int i = 0; i < nl; i++) drawTextf(AL_LEFT, X + 6, Y + 52 + i * 12, 0.36f, C2D_Color32(TC(t->desc), 255), "%s", lines[i]);
    }
    {   // now -> next
        char now[24], nxt[24];
        upgradeValue(id, lv, now, sizeof now);
        upgradeValue(id, maxed ? lv : lv + 1, nxt, sizeof nxt);
        float by = Y + 80, bw = 60, bh = 22, y2 = by + 13;
        drawTextf(AL_LEFT, X + 6, by, 0.34f, C2D_Color32(TC(t->tabOffText), 255), "%s", UP_TEXT[id].stat);
        if (maxed) {                                     // one box: where it ended up, with a gold star
            float mw = W - 12;
            rect(X + 6, y2, mw, bh, TC(t->rowShadow), 255);
            float vw = drawTextf(AL_CENTER, X + 6 + mw / 2 - 6, y2 + 4, 0.44f, white(), "%s", now);
            float sx = X + 6 + mw / 2 - 6 + vw / 2 + 5;
            rect(sx + 2, y2 + 6, 2, 8, TC(t->pointer), 255); rect(sx - 1, y2 + 9, 8, 2, TC(t->pointer), 255);
            rect(sx + 1, y2 + 8, 4, 4, TC(t->pointer), 255);
        } else {
            rect(X + 6, y2, bw, bh, TC(t->rowShadow), 255);
            drawTextf(AL_CENTER, X + 6 + bw / 2, y2 + 4, 0.44f, white(), "%s", now);
            float ax = X + 6 + bw + 4;                   // arrow
            rect(ax, y2 + 10, 8, 2, TC(t->pointer), 255); rect(ax + 6, y2 + 8, 2, 6, TC(t->pointer), 255); rect(ax + 8, y2 + 9, 2, 4, TC(t->pointer), 255);
            float nx = X + W - 6 - bw;
            rect(nx, y2, bw, bh, TC(t->rowSel), 255);
            rect(nx, y2, bw, 1, TC(t->rowHiSel), 255);
            drawTextf(AL_CENTER, nx + bw / 2, y2 + 4, 0.44f, green(), "%s", nxt);
        }
    }
    {   // the buy button
        float by = Y + H - 26, bx = X + 6, bw = W - 12, bh = 21;
        if (maxed) {
            rect(bx, by, bw, bh, TC(t->rowShadow), 255);
            drawTextf(AL_CENTER, bx + bw / 2, by + 4, 0.44f, C2D_Color32(185, 185, 195, 255), "MAXED OUT");
        } else if (money >= cost) {
            rect(bx - 1, by - 1, bw + 2, bh + 2, TC(t->trim), 255);
            rect(bx, by, bw, bh, TC(shopBuyFlash > 0 ? t->rowHiSel : t->rowSel), 255);
            rect(bx, by, bw, 1, TC(t->rowHiSel), 255);
            rect(bx, by + bh - 2, bw, 2, TC(t->rowShadow), 255);
            rect(bx + 5, by + 4, 13, 13, 70, 70, 80, 255); rect(bx + 6, by + 5, 11, 11, 235, 235, 240, 255);   // the A button
            drawTextf(AL_CENTER, bx + 11.5f, by + 4, 0.36f, C2D_Color32(40, 40, 50, 255), "A");
            drawTextf(AL_CENTER, bx + bw / 2 + 8, by + 3, 0.46f, green(), "BUY  $%s", moneyStr(cost));
        } else {
            rect(bx, by, bw, bh, TC(t->tabOff), 255);
            drawTextf(AL_CENTER, bx + bw / 2, by + 1, 0.40f, red(), "$%s", moneyStr(cost));
            drawTextf(AL_CENTER, bx + bw / 2, by + 11, 0.33f, C2D_Color32(TC(t->tabOffText), 255), "need $%s more", moneyStr(cost - money));
        }
    }
}

// Under the world's own upgrades: the keeper's portrait and a word from them
static const char* const KEEPER_SPECIAL_LINE[NUM_CAVES] = {
    "Haven-made gear, friend! You won't find it in any other world.",
    "Forged in this heat. It only holds its edge here in Crimson.",
    "Frost gear for Frost folk. It's no use anywhere warmer.",
    "Grown right here, dearie. It wilts outside the Fungal caves.",
    "Starstuff only shines under these skies. Celestial only.",
};
static void drawKeeperCorner(float y) {
    const ShopTheme* t = TH;
    float px = 30, py = y + 2, s = 4;
    rect(px - 2, py - 2, 8 * s + 4, 8 * s + 4, TC(t->outline), 255);
    rect(px - 1, py - 1, 8 * s + 2, 8 * s + 2, TC(t->rowShadow), 255);
    const char* const* face = places3dFace(NPC_BARNABY);   // this world's keeper (places3dSetWorld)
    for (int r = 0; r < 8; r++)
        for (int c = 0; face[r][c] && c < 8; c++) {
            unsigned char rgb[3];
            if (places3dFaceColor(NPC_BARNABY, face[r][c], rgb)) rect(px + c * s, py + r * s, s, s, rgb[0], rgb[1], rgb[2], 255);
        }
    // a parchment speech bubble in ink letters, like the keeper's dialogue box
    float bx = px + 8 * s + 10, bw = 222 - bx, by = y, bh = 40;
    rect(bx - 1, by - 1, bw + 2, bh + 2, 92, 66, 40, 255);
    rect(bx, by, bw, bh, 236, 222, 186, 255);
    rect(bx, by + bh - 2, bw, 2, 210, 190, 150, 255);
    rect(bx - 5, by + 14, 5, 2, 92, 66, 40, 255); rect(bx - 3, by + 16, 3, 2, 92, 66, 40, 255);   // the tail
    rect(bx - 3, by + 15, 3, 1, 236, 222, 186, 255);
    char lines[3][64];
    int w = uiShopTheme < 0 || uiShopTheme >= NUM_CAVES ? 0 : uiShopTheme;
    int n = wrapText(KEEPER_SPECIAL_LINE[w], 0.36f, bw - 10, lines, 3);
    for (int i = 0; i < n; i++) drawTextf(AL_LEFT, bx + 5, by + 2 + i * 12, 0.36f, C2D_Color32(60, 40, 24, 255), "%s", lines[i]);
}

// Shop tool icons: each tool's own 3D model seen from the side (wardrobe3dToolIcon),
// shrunk 2x with a dark outline, kept as runs of one color (built once)
#define TI_W (W3_ICON_W / 2 + 2)
#define TI_H (W3_ICON_H / 2 + 2)
typedef struct { u8 x, y, w, r, g, b; } IconRun;
static IconRun toolRuns[NUM_PICKS][TI_W * TI_H];
static short toolRunN[NUM_PICKS];
static u8 toolIconW[NUM_PICKS], toolIconH[NUM_PICKS];
static bool toolIconsMade;
static void makeToolIcons(void) {
    static u8 big[W3_ICON_H][W3_ICON_W][4];
    static u8 sm[TI_H][TI_W][4];
    for (int t = 0; t < NUM_PICKS; t++) {
        wardrobe3dToolIcon(t, big);
        memset(sm, 0, sizeof sm);
        for (int y = 1; y < TI_H - 1; y++) for (int x = 1; x < TI_W - 1; x++) {     // 2x2 voxels -> 1 pixel
            int n = 0, r = 0, g = 0, b = 0;
            for (int dy = 0; dy < 2; dy++) for (int dx = 0; dx < 2; dx++) {
                int by = (y - 1) * 2 + dy, bx = (x - 1) * 2 + dx;
                if (by >= W3_ICON_H || bx >= W3_ICON_W || !big[by][bx][3]) continue;
                r += big[by][bx][0]; g += big[by][bx][1]; b += big[by][bx][2]; n++;
            }
            if (n) { sm[y][x][0] = r / n; sm[y][x][1] = g / n; sm[y][x][2] = b / n; sm[y][x][3] = 255; }
        }
        for (int y = 0; y < TI_H; y++) for (int x = 0; x < TI_W; x++) {             // outline
            if (sm[y][x][3] == 255) continue;
            bool edge = false;
            for (int k = 0; k < 4 && !edge; k++) {
                int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
                if (nx >= 0 && ny >= 0 && nx < TI_W && ny < TI_H && sm[ny][nx][3] == 255) edge = true;
            }
            if (edge) { sm[y][x][0] = 34; sm[y][x][1] = 24; sm[y][x][2] = 20; sm[y][x][3] = 254; }
        }
        int x0 = TI_W, y0 = TI_H, x1 = -1, y1 = -1;
        for (int y = 0; y < TI_H; y++) for (int x = 0; x < TI_W; x++) if (sm[y][x][3]) {
            if (x < x0) x0 = x;
            if (x > x1) x1 = x;
            if (y < y0) y0 = y;
            if (y > y1) y1 = y;
        }
        int n = 0;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; ) {
                if (!sm[y][x][3]) { x++; continue; }
                int e = x + 1;
                while (e <= x1 && sm[y][e][3] && !memcmp(sm[y][e], sm[y][x], 3)) e++;
                toolRuns[t][n++] = (IconRun){ (u8)(x - x0), (u8)(y - y0), (u8)(e - x), sm[y][x][0], sm[y][x][1], sm[y][x][2] };
                x = e;
            }
        toolRunN[t] = n;
        toolIconW[t] = x1 >= x0 ? x1 - x0 + 1 : 0;
        toolIconH[t] = y1 >= y0 ? y1 - y0 + 1 : 0;
    }
    toolIconsMade = true;
}
// The tool's icon, centered in an 18 x 18 box at (x, y)
static void drawToolIcon(float x, float y, const PickInfo* pk) {
    if (!toolIconsMade) makeToolIcons();
    int t = (int)(pk - PICKS);
    if (t < 0 || t >= NUM_PICKS) return;
    float ox = x + floorf((18 - toolIconW[t]) / 2.0f), oy = y + floorf((18 - toolIconH[t]) / 2.0f);
    for (int i = 0; i < toolRunN[t]; i++) {
        const IconRun* r = &toolRuns[t][i];
        rect(ox + r->x, oy + r->y, r->w, 1, r->r, r->g, r->b, 255);
    }
}

static void drawPickTab(void);              // the Tools tab, with the other town menus below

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

// Willow's Pet Corner: same wood panel as the Shop

static void drawShopBody(void) {
    const ShopTheme* t = TH;
    shopPanel();
    drawShopTabs();
    drawTextf(AL_RIGHT, 372, 18, 0.55f, green(), "$%s", moneyStr(money));
    if (shopBuyFlash > 0) shopBuyFlash--;
    if (shopTab == ST_TOOLS) { drawPickTab(); return; }

    int ids[NUM_UPGRADES], n = upgradesInTab(shopTab, ids);   // at most 7: every tab fits, no scrolling
    for (int i = 0; i < n && i < 7; i++) {
        int id = ids[i], lv = upgradeLevel[id], mx = upgradeMax(id);
        float y = 67 + i * 20.5f, x = 26, w = 196;
        bool sel = i == menuSel, special = UPGRADES[id].onlyIn != 0;
        shopListRow(x, y, w, 18, sel, special);
        upgradeIcon(id, x + 4, y + 3);
        float tw = drawTextf(AL_LEFT, x + 21, y + 2, 0.42f, special ? C2D_Color32(TC(t->special), 255) : white(), "%s", UPGRADES[id].name);
        if (upgradeIsNew(id) && !upEver[id]) {           // NEW until you buy it the first time
            float nx = x + 21 + tw + 4;
            rect(nx, y + 4, 22, 10, 120, 80, 20, 255);
            rect(nx + 1, y + 5, 20, 8, 255, 214, 90, 255);
            drawTextf(AL_CENTER, nx + 11, y + 3, 0.33f, C2D_Color32(70, 34, 10, 255), "NEW");
        }
        if (lv >= mx) drawTextf(AL_RIGHT, x + w - 4, y + 3, 0.38f, C2D_Color32(TC(t->pointer), 255), "MAX");
        else {
            long long cost = upgradeCost(id);
            drawTextf(AL_RIGHT, x + w - 4, y + 3, 0.38f, money >= cost ? green() : red(), "$%s", moneyStr(cost));
        }
        float px = x + 21, pw = w - 25;                  // level progress along the bottom of the row
        rect(px, y + 15, pw, 1, TC(t->rowShadow), 255);
        if (mx > 0) rect(px, y + 15, pw * lv / mx, 1, TC(t->pointer), 220);
    }
    if (shopTab == ST_SPECIAL) drawKeeperCorner(67 + n * 20.5f + 6);
    if (n > 0) drawUpgradeCard(ids[menuSel < n ? menuSel : n - 1]);
    drawTextf(AL_CENTER, 200, 216, 0.38f, grey(), "L/R: tab    Up/Down: pick    A: buy    X: buy max    B: close");
}

static void drawShop(void) {            // in that world's look
    uiShopTheme = curCave;
    drawShopBody();
    uiShopTheme = 0;
}

static int potionPicOf(int id) { return potionPic(RECIPES[id].kind, RECIPES[id].mult); }
static u32 brewColor(int world) {               // each World Brew's color (menus)
    static const u8 C[4][3] = { { 255, 160, 80 }, { 150, 220, 255 }, { 170, 235, 120 }, { 215, 170, 255 } };
    const u8* c = C[(world - 1) & 3];
    return C2D_Color32(c[0], c[1], c[2], 255);
}

// ===================================================================
//  The town menus (V1.8.1 look): Marketplace, Alchemist, the Shop's Tools tab,
//  Willow's Pet Corner and the traveling merchant. Frames, rows and buttons are
//  the menu kit's (ui.h); the scenes and portraits are townart.c's.
// ===================================================================
static void twBigIcon(int t, float cx, float cy, bool dim);        // the tool wall's big tool pictures, further down
static void twOreIcon(int ore, float x, float y);
static const char* twShort(const char* name);

// The ones that fill the top screen (the Shop leaves its edges open)
static bool townMenuOpen(void) { return menu == MENU_SELL || menu == MENU_ALCH || menu == MENU_PETS || menu == MENU_MERCHANT; }
// Frames since this menu opened (for sliding things in)
static int menuAge(void) {
    static int which = -1, opened, seen;
    int f = uiFrame();
    if (menu != which || f - seen > 2) { which = menu; opened = f; }
    seen = f;
    return f - opened;
}
static u32 inkCol(void) { return C2D_Color32(60, 40, 24, 255); }
static u32 inkBad(void) { return C2D_Color32(150, 30, 24, 255); }
static u32 inkGood(void) { return C2D_Color32(28, 96, 34, 255); }
// "$1.2M" with a coin in front; returns the width
static float moneyTag(int align, float x, float y, float sc, u32 col, long long v) {
    const char* s = moneyStr(v);
    float w = fontWidthC(s, sc, col) + 17;
    x = floorf(align == UI_CENTER ? x - w / 2 : align == UI_RIGHT ? x - w : x);
    uiIcon(UI_IC_COIN, x, y - 1 + (sc - 0.4f) * 8, 1.0f, 1.0f);
    uiText(UI_LEFT, x + 17, y, sc, col, "%s", s);
    return w;
}
static void myMoney(float right, float y) { moneyTag(UI_RIGHT, right, y, 0.46f, uiCol(UIC_GOOD), money); }
// An ore block scaled up or down (15 x 15 at scale 1)
static void oreIconAt(int ore, float x, float y, float sc) {
    C2D_ViewTranslate(floorf(x), floorf(y));
    C2D_ViewScale(sc, sc);
    drawOreBlock(ore, 0, 0, 100, 0);
    C2D_ViewReset();
}
// A soft dark spot under something that stands on the ground
static void footShadow(float cx, float y, float w, int a) {
    for (int i = 0; i < 4; i++) rect(floorf(cx - w / 2 + i * w * 0.08f), y - 2 + i, floorf(w - i * w * 0.16f), 1, 0, 0, 0, a);
    rect(floorf(cx - w * 0.4f), y - 3, floorf(w * 0.8f), 1, 0, 0, 0, a);
}
// A little plate with words on it, over a scene
static void sceneTag(float x, float y, u32 col, const char* s) {
    float w = fontWidthC(s, 0.36f, col) + 10;
    rect(x, y, w, 13, 0, 0, 0, 150);
    rect(x, y, 2, 13, col & 255, col >> 8 & 255, col >> 16 & 255, 255);
    uiText(UI_LEFT, x + 6, y, 0.36f, col, "%s", s);
}

// ---- Marketplace: your ore on the left, the merchant's scale on the right ----
static const u8 FLY_SPREAD[12] = { 3, 9, 1, 7, 11, 4, 0, 8, 2, 10, 5, 6 };
static void drawSellMenu(void) {
    static float tilt;
    static int sold = -999;
    static long long moneyWas;
    int age = menuAge(), f = uiFrame();
    if (age == 0) { moneyWas = money; sold = -999; tilt = 0; }
    if (money > moneyWas) sold = f;                                 // coins fly when a sale lands
    moneyWas = money;

    uiSetTheme(curCave);
    uiScreen(400);
    townAwning(TA_AWN_HAVEN + curCave, 10, 9 + uiSlideIn(age, 14, -22), 380);
    uiSign(200, 0, "Marketplace", UI_IC_SCALES);
    uiText(UI_LEFT, 17, 38, 0.4f, uiCol(UIC_DIM), "Whole bag:");
    moneyTag(UI_LEFT, 80, 37, 0.42f, uiCol(UIC_GOLD), sellTotal());
    myMoney(384, 37);

    int rows = sellRowCount();
    if (menuSel < sellScroll) sellScroll = menuSel;
    if (menuSel >= sellScroll + SELL_ROWS_SHOWN) sellScroll = menuSel - SELL_ROWS_SHOWN + 1;
    if (sellScroll > rows - SELL_ROWS_SHOWN) sellScroll = rows - SELL_ROWS_SHOWN;
    if (sellScroll < 0) sellScroll = 0;

    // the ore list
    const float LX = 14, LY = 54, LW = 196;
    bool scroll = rows > SELL_ROWS_SHOWN;
    float rw = LW - (scroll ? 16 : 8);
    uiWell(LX, LY, LW, 156);
    if (scroll) uiScroll(LX + LW - 10, LY + 5, 146, sellScroll, SELL_ROWS_SHOWN, rows);
    for (int k = 0; k < SELL_ROWS_SHOWN && sellScroll + k < rows; k++) {
        int row = sellScroll + k, t = sellRowType(row);
        float y = LY + 4 + k * 21, x = LX + 4;
        if (t < 0) break;
        uiRow(x, y, rw, 21, row == menuSel);
        drawOreBlock(t, x + 5, y + 3, 100, 0);
    }
    for (int k = 0; k < SELL_ROWS_SHOWN && sellScroll + k < rows; k++) {
        int row = sellScroll + k, t = sellRowType(row);
        float y = LY + 4 + k * 21, x = LX + 4;
        bool sel = row == menuSel;
        if (t < 0) break;
        uiTextFit(UI_LEFT, x + 25, y + 3, 0.42f, 72, uiCol(sel ? UIC_TITLE : UIC_TEXT), "%s", BLOCKS[t].name);
        uiTextFit(UI_RIGHT, x + 128, y + 4, 0.38f, 32, uiCol(UIC_DIM), "x%d", inventory[t]);
        uiTextFit(UI_RIGHT, x + rw - 6, y + 4, 0.38f, rw - 144, uiCol(UIC_GOLD), "$%s", moneyStr(worthOf(t, 1)));
    }

    // the scale
    const float RX = 216, SX = RX + 3, SY = 57;
    int type = rows > 0 ? sellRowType(menuSel < rows ? menuSel : rows - 1) : -1, have = type >= 0 ? invFree(type) : 0;
    uiWell(RX, 54, 170, 92);
    townPic(TA_MARKET, SX, SY, TOWN_WHITE);
    float share = have > 0 ? (float)sellQty / have : 0;
    uiGlide(&tilt, type < 0 ? 0 : 5.0f * (1 - 2 * share));          // more ore on the pan: it sinks
    float sway = tilt + 0.6f * sinf(f * 0.05f), bx = SX + TOWN_BEAM_X, by = SY + TOWN_BEAM_Y;
    for (int pass = 0; pass < 2; pass++)
        for (int i = -45; i < 45; i += 3) {                         // the beam, a step at a time
            float yy = floorf(by + sway * (i + 1.5f) / 44.0f + 0.5f);
            if (!pass) rect(bx + i, yy - 2, 3, 5, 52, 30, 14, 255);
            else { rect(bx + i, yy - 1, 3, 3, 214, 158, 52, 255); rect(bx + i, yy - 1, 3, 1, 255, 226, 130, 255); }
        }
    rect(bx - 3, by - 3, 6, 6, 52, 30, 14, 255); rect(bx - 2, by - 2, 4, 4, 255, 226, 130, 255);
    for (int s = 0; s < 2; s++) {
        float px = bx + (s ? 43 : -43), py = floorf(by + (s ? sway : -sway) + 0.5f);
        townPic(TA_PAN, px - 23, py, TOWN_WHITE);
        if (type < 0) continue;
        if (!s) {                                                   // ore: up to four blocks piled up
            int n = 1 + (int)(share * 3.01f);
            static const signed char OX[4] = { -14, 0, -7, -7 }, OY[4] = { 14, 14, 1, -12 };
            if (n == 1) oreIconAt(type, px - 7, py + 15, 1);
            else for (int i = 0; i < n; i++) oreIconAt(type, px + OX[i], py + OY[i], 0.94f);
        } else {
            int n = share >= 0.999f ? 4 : (int)(share * 4);
            townPic(TA_COINS0 + n, px - 18, py + 29 - TOWN_PIECE[TA_COINS0 + n].h, TOWN_WHITE);
        }
        townPicPart(TA_PAN, 0, 27, 46, 13, px - 23, py + 27);       // the bowl's front, over what's in it
    }
    if (f - sold < 34) for (int i = 0; i < 12; i++) {               // sold: coins hop off the pan to your purse
        float k = (f - sold - i * 0.7f) / 24.0f;
        if (k <= 0 || k >= 1) continue;
        float cx = bx + 43 + (FLY_SPREAD[i] - 5) * 3 + k * 30, cy = by + 24 - 70 * k + 30 * k * k - (i & 1) * 6;
        rect(cx - 1, cy - 1, 6, 6, 92, 52, 12, 255); rect(cx, cy, 4, 4, 255, 208, 72, 255); rect(cx, cy, 2, 2, 255, 248, 190, 255);
    }
    long long boost = sellBoostPct() * teamSharePct() / 100;        // Money potion / weather / co-op: every price here is boosted
    if (boost > 100) {
        char s[32];
        if (boost % 100) snprintf(s, sizeof s, "Prices x%lld.%lld now!", boost / 100, boost % 100 / 10);
        else             snprintf(s, sizeof s, "Prices x%lld now!", boost / 100);
        sceneTag(SX, SY, uiCol(UIC_GOLD), s);
    }

    if (type >= 0) {
        char q[24];
        uiTextFit(UI_LEFT, RX + 3, 147, 0.46f, 90, uiCol(UIC_TITLE), "%s", BLOCKS[type].name);
        uiTextFit(UI_RIGHT, RX + 167, 149, 0.38f, 74, uiCol(UIC_DIM), "$%s each", moneyStr(worthOf(type, 1)));
        snprintf(q, sizeof q, "%d of %d", sellQty, have);
        uiPicker(RX, 163, 170, q, true);
        snprintf(q, sizeof q, "Sell for $%s", moneyStr(worthOf(type, sellQty)));
        uiButton(RX, 183, 170, 28, q, UI_KEY_A, have > 0 ? UIB_ON : UIB_OFF);
    } else {
        uiIcon(UI_IC_BAG, LX + LW / 2 - 16, 106, 2.0f, 0.35f);
        uiText(UI_CENTER, LX + LW / 2, 144, 0.40f, uiCol(UIC_OFF), "Your bag is empty");
        uiText(UI_CENTER, RX + 85, 158, 0.44f, uiCol(UIC_TEXT), "Nothing to sell yet");
        uiText(UI_CENTER, RX + 85, 176, 0.38f, uiCol(UIC_DIM), "Mine some ore and come back!");
    }
    uiHint(200, 212, UI_CENTER, type < 0 ? "{B} Close" : "{LR} 1   {L}{R} 10   {X} All   {A} Sell   {B} Close");
}

// ---- The Alchemist: shelves of bottles on the left, the cauldron on the right ----
static u32 kindCol(int kind) {                                      // a potion family's color
    static const u8 C[NUM_PKINDS][3] = { { 96, 176, 255 }, { 255, 206, 84 }, { 126, 232, 120 },
                                         { 255, 150, 70 }, { 150, 220, 255 }, { 170, 235, 120 }, { 215, 170, 255 } };
    const u8* c = C[kind < 0 || kind >= NUM_PKINDS ? 0 : kind];
    return C2D_Color32(c[0], c[1], c[2], 255);
}
static void potionBig(int pic, float cx, float cy, bool dim) { drawPotionPic(pic, floorf(cx) - 18, floorf(cy) - 20, 2, dim); }
static void drawAlchemy(void) {
    static const char* const TAB[3] = { "Potions", "World Brews", "Merchant's" };
    static const int ICON[3] = { UI_IC_POTION, UI_IC_GLOBE, UI_IC_STAR };
    int age = menuAge(), f = uiFrame(), n = ALCH_ROWS[alchTab], first = ALCH_FIRST[alchTab];
    int id = first + (menuSel < n ? menuSel : n - 1), kind = RECIPES[id].kind;
    uiSetTheme(curCave);
    uiScreen(400);
    uiSign(200, 0, "Alchemist", UI_IC_POTION);
    uiTabs(14, 34, 372, TAB, ICON, 3, alchTab);

    // the shelf
    const float LX = 14, LY = 60, LW = 186, H = 150, RH = floorf((H - 8) / n);
    uiWell(LX, LY, LW, H);
    for (int r = 0; r < n; r++) {
        int i = first + r;
        float y = LY + 4 + r * RH;
        uiRow(LX + 4, y, LW - 8, RH, r == menuSel);
        drawPotionPic(potionPicOf(i), LX + 10, floorf(y + (RH - 20) / 2), 1, potions[i] <= 0 && !(alchTab < 2 && canCraft(i)));
    }
    for (int r = 0; r < n; r++) {
        int i = first + r, k = RECIPES[i].kind;
        float y = LY + 4 + r * RH, x = LX + 32, mid = floorf(y + RH / 2);
        bool sel = r == menuSel, on = potFrames[k] > 0 && potMult[k] == RECIPES[i].mult, can = alchTab < 2 && canCraft(i);
        char nm[40];
        snprintf(nm, sizeof nm, "%s", RECIPES[i].name);
        char* cut = strstr(nm, " Potion");
        if (cut) *cut = 0;
        bool tall = RH > 30;                                        // room for a second line: time left, or what it does
        uiTextFit(UI_LEFT, x, mid - (tall ? 12 : on ? 10 : 7), 0.42f, on && !tall ? 88 : 112, uiCol(sel ? UIC_TITLE : potions[i] > 0 || can ? UIC_TEXT : UIC_DIM), "%s", nm);
        if (on) {
            float k01 = potFrames[k] / (float)(potionFrames() * POTION_STACK);
            float by = mid + 5, bw = tall ? 60 : 90;
            u32 c = kindCol(k);
            rect(x, by, bw, 3, 0, 0, 0, 150);
            rect(x, by, bw * (k01 > 1 ? 1 : k01), 3, c & 255, c >> 8 & 255, c >> 16 & 255, 255);
            uiText(tall ? UI_LEFT : UI_RIGHT, tall ? x + 64 : LX + LW - 32, mid - (tall ? 1 : 6), 0.34f, uiCol(UIC_GOOD), "%d:%02d", potFrames[k] / 3600, potFrames[k] / 60 % 60);
        } else if (tall) uiText(UI_LEFT, x, mid + 1, 0.36f, kindCol(k), "%s x%d", KIND_LABELS[k], RECIPES[i].mult);
        if (can && !(on && !tall)) uiIcon(UI_IC_PLUS, LX + LW - 44, mid - 8, 1.0f, 0.65f + 0.35f * sinf(f * 0.1f));      // you can brew it
        uiText(UI_RIGHT, LX + LW - 12, mid - 8, 0.46f, uiCol(potions[i] > 0 ? UIC_GOLD : UIC_OFF), "%d", potions[i]);
    }

    // the lab
    const float RX = 205, SX = RX + 3, SY = 63;
    u32 col = kindCol(kind);
    bool can = alchTab < 2 && canCraft(id), has = potions[id] > 0;
    uiWell(RX, 60, 180, 62);
    townPic(TA_LAB, SX, SY, TOWN_WHITE);
    float px = SX + TOWN_POT_X, py = SY + TOWN_POT_Y;
    townPic(TA_LIQUID, px - 29, py - 7, col);
    uiGlow(px, py, 34, col, 0.22f + 0.05f * sinf(f * 0.07f));
    for (int i = 0; i < 9; i++) {                                   // bubbles on the brew, then steam
        int life = 50 + i * 7, t = (f + i * 23) % life;
        float k = (float)t / life, bx = px - 21 + (i * 17) % 43;
        if (k < 0.35f) { int s = 2 + (k > 0.15f) + (i & 1); rect(floorf(bx), floorf(py - 2 - (i & 3)), s, s, 255, 255, 255, 120); }
        else if (py - (k - 0.35f) * 34 > SY + 1)
            rect(floorf(bx + 3 * sinf(f * 0.06f + i)), floorf(py - 6 - (k - 0.35f) * 24), 2, 2, col & 255, col >> 8 & 255, col >> 16 & 255, (int)(170 * (1 - k)));
    }
    townFire(px, SY + 54, 0, C2D_Color32(255, 120, 30, 255), C2D_Color32(255, 232, 130, 255));
    float ax = SX + TOWN_ARCH_X, ay = SY + TOWN_ARCH_Y + 1.6f * sinf(f * 0.06f);
    uiGlow(ax, SY + TOWN_ARCH_Y, 30, col, has || can ? 0.5f : 0.2f);
    potionBig(potionPicOf(id), ax, ay + uiSlideIn(age, 16, 12), !has && !can && alchTab < 2);

    int mins = (potionFrames() + 3599) / 3600;
    uiTextFit(UI_LEFT, RX + 2, 121, 0.44f, 178, uiCol(UIC_TITLE), "%s", RECIPES[id].name);
    if (alchTab == 1) uiTextWrap(RX + 2, 134, 178, 0.36f, 11, col, 2, BREW_INFO[menuSel & 3]);
    else {
        uiText(UI_LEFT, RX + 2, 134, 0.36f, col, "%s x%d", KIND_LABELS[kind], RECIPES[id].mult);
        uiText(UI_LEFT, RX + 2, 145, 0.36f, uiCol(UIC_DIM), "%d min, drinks stack %dx", mins, POTION_STACK);
    }

    uiPaper(RX - 2, 157, 184, 34);
    if (alchTab < 2) for (int j = 0; j < 4; j++) {                  // the recipe: what it takes, what you have
        int ore = RECIPES[id].ing[j][0], need = RECIPES[id].ing[j][1], got = invFree(ore);
        float x = RX + 3 + (j & 1) * 83, w = j & 1 ? 90 : 81, y = 160 + (j >> 1) * 13;
        if (need <= 0) continue;
        twOreIcon(ore, x, y + 1);
        float cw = uiText(UI_RIGHT, x + w, y, 0.36f, got >= need ? inkGood() : inkBad(), "%d/%d", got < need ? got : need, need);
        uiTextFit(UI_LEFT, x + 13, y, 0.36f, w - 14 - cw, inkCol(), "%s", BLOCKS[ore].name);
    } else uiTextWrap(RX + 9, 160, 166, 0.36f, 12, inkCol(), 2, "Can't be brewed. Only the traveling merchant sells it.");

    bool full = potFrames[kind] > potionFrames() * (POTION_STACK - 1) && potMult[kind] == RECIPES[id].mult;
    if (alchTab < 2) {
        uiButton(RX, 188, 90, 25, "Brew", UI_KEY_A, can ? UIB_ON : UIB_OFF);
        uiButton(RX + 91, 188, 90, 25, full ? "Stacked" : "Drink", UI_KEY_X, has && !full ? (can ? UIB_IDLE : UIB_ON) : UIB_OFF);
    } else uiButton(RX, 188, 181, 25, full ? "Stacked" : "Drink", UI_KEY_X, has && !full ? UIB_ON : UIB_OFF);
    uiHint(200, 213, UI_CENTER, alchTab < 2 ? "{LR} Tab   {UD} Pick   {A} Brew   {X} Drink   {B} Close" : "{LR} Tab   {UD} Pick   {X} Drink   {B} Close");
}

// ---- The Shop's Tools tab: this world's set on the left, its forge on the right ----
static void drawPickTab(void) {
    static const u8 FIRE[NUM_CAVES][2][3] = { { { 255, 124, 32 }, { 255, 236, 140 } }, { { 255, 66, 18 }, { 255, 204, 80 } },
        { { 66, 150, 255 }, { 216, 246, 255 } }, { { 58, 200, 96 }, { 220, 255, 160 } }, { { 158, 84, 255 }, { 255, 226, 255 } } };
    const ShopTheme* t = TH;
    int w = curCave, first = pickWorldFirst(w), n = pickWorldCount(w), nx = nextPickIn(w), f = uiFrame();
    int sel = menuSel < n ? menuSel : n - 1, id = first + sel;
    uiSetTheme(w);

    // the set
    const float LX = 28, LY = 67, LW = 146, RH = 25;
    int have = 0, all = 0;
    for (int i = 0; i < NUM_PICKS; i++) all += pickOwned[i];
    for (int r = 0; r < n; r++) {
        int i = first + r;
        float y = LY + r * RH;
        bool owned = pickOwned[i], next = i == nx;
        have += owned;
        shopListRow(LX, y, LW, 22, r == sel, false);
        drawToolIcon(LX + 4, y + 2, &PICKS[i]);
        if (!owned && !next) rect(LX, y, LW, 22, TC(t->rowShadow), 130);
        uiTextFit(UI_LEFT, LX + 26, y - 1, 0.42f, 98, C2D_Color32(TC(r == sel ? t->title : owned || next ? t->desc : t->tabOffText), 255), "%s", PICKS[i].name);
        if (i == pickTier)  uiText(UI_LEFT, LX + 26, y + 11, 0.33f, green(), "In your hand");
        else if (owned)     uiText(UI_LEFT, LX + 26, y + 11, 0.33f, C2D_Color32(TC(t->tabOffText), 255), "On your rack");
        else if (next)      uiText(UI_LEFT, LX + 26, y + 11, 0.33f, canCraftPick(i) ? green() : gold(), canCraftPick(i) ? "Ready to forge!" : "Next to forge");
        else                uiText(UI_LEFT, LX + 26, y + 11, 0.33f, C2D_Color32(TC(t->tabOffText), 255), "Locked");
        if (owned)          uiIcon(UI_IC_CHECK, LX + LW - 19, y + 3, 1.0f, 1.0f);
        else if (!next)     uiIcon(UI_IC_LOCK, LX + LW - 19, y + 3, 1.0f, 0.7f);
        else if (canCraftPick(i)) uiBadge(LX + LW - 18, y + 4, -1);
        else                uiIcon(UI_IC_PICK, LX + LW - 19, y + 3, 1.0f, 0.5f + 0.3f * sinf(f * 0.08f));
    }
    float ly = LY + n * RH + 2;
    if (ly < 160) {                                                 // a short set leaves room for the tool in your hand
        rect(LX, ly, LW, 1, TC(t->rowHi), 255);
        uiText(UI_LEFT, LX + 2, ly + 3, 0.36f, C2D_Color32(TC(t->tabOffText), 255), "In your hand");
        drawToolIcon(LX + 4, ly + 17, &PICKS[pickTier]);
        uiTextFit(UI_LEFT, LX + 26, ly + 15, 0.40f, LW - 28, C2D_Color32(TC(t->desc), 255), "%s", PICKS[pickTier].name);
        uiText(UI_LEFT, LX + 26, ly + 27, 0.34f, gold(), "Damage x%d.%02d", PICKS[pickTier].dmgPct / 100, PICKS[pickTier].dmgPct % 100);
    }
    uiText(UI_LEFT, LX + 2, 197, 0.36f, have == n ? green() : C2D_Color32(TC(t->title), 255), "Set %d/%d", have, n);
    uiText(UI_RIGHT, LX + LW - 2, 197, 0.36f, C2D_Color32(TC(t->desc), 255), "All tools %d/%d", all, NUM_PICKS);

    // the forge
    const PickInfo* pk = &PICKS[id];
    bool owned = pickOwned[id], next = id == nx, can = !owned && next && canCraftPick(id);
    const float RX = 182, SX = RX + 3, SY = 69;
    uiWell(RX, 66, 126, 84);
    townPic(TA_FORGE, SX, SY, TOWN_WHITE);
    const u8 *a = FIRE[w][0], *b = FIRE[w][1];
    u32 hot = C2D_Color32(a[0], a[1], a[2], 255);
    float fx = SX + TOWN_FIRE_X;
    uiGlow(fx, SY + 40, 50, hot, 0.42f + 0.06f * sinf(f * 0.11f) + (can ? 0.2f : 0));
    for (int i = -1; i <= 1; i++) townFire(fx + i * 22, SY + TOWN_FIRE_Y, 0, C2D_Color32(a[0], a[1], a[2], 220), C2D_Color32(b[0], b[1], b[2], 235));
    townPicPart(TA_FORGE, 0, 58, 120, 20, SX, SY + 58);             // the anvil stands in front of the fire
    twBigIcon(id, fx, SY + 34 + floorf(1.5f * sinf(f * 0.05f)), !owned && !next);
    for (int i = 0; i < (can ? 16 : 9); i++) {                      // sparks
        int life = 40 + i * 5, tt = (f + i * 19) % life;
        float k = (float)tt / life;
        rect(floorf(fx - 40 + (i * 37) % 80 + 4 * sinf(f * 0.07f + i)), floorf(SY + 58 - k * 52), 1 + (i & 1), 1 + (i & 1), b[0], b[1], b[2], (int)(230 * (1 - k)));
    }
    if (!owned && !next) uiIcon(UI_IC_LOCK, SX + 102, SY + 2, 1.0f, 1.0f);

    // its numbers, beside the fire
    const float NX = RX + 130;
    uiWell(NX, 66, 68, 41);
    uiText(UI_CENTER, NX + 34, 68, 0.35f, uiCol(UIC_DIM), "Damage");
    uiTextFit(UI_CENTER, NX + 34, 79, 0.52f, 60, uiCol(UIC_GOLD), "x%d.%02d", pk->dmgPct / 100, pk->dmgPct % 100);
    int diff = pk->dmgPct * 100 / PICKS[pickTier].dmgPct - 100;       // against the tool in your hand
    if (id != pickTier) uiText(UI_CENTER, NX + 34, 93, 0.34f, uiCol(diff > 0 ? UIC_GOOD : UIC_BAD), "%s%d%%", diff > 0 ? "+" : "", diff);
    else                uiText(UI_CENTER, NX + 34, 93, 0.34f, uiCol(UIC_GOOD), "in hand");
    char perk[64];                                                  // "Prospector: +2% lucky drops" -> its name, what it does
    snprintf(perk, sizeof perk, "%s", pk->perkText);
    char* what = strchr(perk, ':');
    if (what) { *what = 0; what += 2; }
    uiTextFit(UI_CENTER, NX + 34, 107, 0.38f, 68, uiCol(perkActive(id) ? UIC_GOOD : UIC_TITLE), "%s", perk);
    if (what) uiTextWrap(NX + 1, 119, 68, 0.33f, 10, uiCol(UIC_TEXT), 3, what);

    uiHint(200, 218, UI_CENTER, "{L}{R} Tab   {UD} Pick   {A} Forge   {B} Close");

    // what it takes
    if (owned) {
        uiText(UI_CENTER, RX + 99, 157, 0.42f, C2D_Color32(TC(t->title), 255), id == pickTier ? "Your best tool: it's in your hand" : "Yours! You carry your best tool");
        uiText(UI_CENTER, RX + 99, 171, 0.35f, C2D_Color32(TC(t->desc), 255), "Perks stack with the set in your hand.");
        uiButton(RX, 184, 198, 27, "Forged", UI_IC_CHECK, UIB_OFF);
        return;
    }
    int cells = 0;
    for (int j = 0; j <= PICK_ORES; j++) cells += (j < PICK_ORES ? pk->ing[j][1] : pk->gem[1]) > 0;
    float cw = cells ? floorf(198.0f / cells) : 198;
    for (int j = 0, c = 0; j <= PICK_ORES; j++) {                   // the raw ores, then its Perfect gems
        bool gem = j == PICK_ORES;
        int ore = gem ? pk->gem[0] : pk->ing[j][0], need = gem ? pk->gem[1] : pk->ing[j][1];
        if (need <= 0) continue;
        int got = gem ? gemsCut[ore] : invFree(ore);
        float x = RX + c++ * cw;
        bool ok = got >= need;
        uiWell(x, 151, cw - 2, 33);
        uiTextFit(UI_LEFT, x + 5, 151, 0.36f, cw - 10, uiCol(UIC_TEXT), gem && cells < 3 ? "%s gem" : "%s", BLOCKS[ore].name);
        if (gem) gemIcon(ore, x + 4, 162, 1, 1); else twOreIcon(ore, x + 5, 163);
        uiTextFit(UI_LEFT, x + 19, 163, 0.36f, cw - 23, uiCol(ok ? UIC_GOOD : UIC_BAD), "%d/%d", got < need ? got : need, need);
        rect(x + 5, 177, cw - 12, 3, 0, 0, 0, 170);
        rect(x + 5, 177, (cw - 12) * (ok ? 1.0f : (float)got / need), 3, ok ? 110 : 255, ok ? 226 : 170, ok ? 110 : 60, 255);
    }
    char s[48];
    if (can)                          snprintf(s, sizeof s, "Forge  $%s", moneyStr(PICK_COST[id]));
    else if (next && pickHasOres(id) && gemShort(id) > 0) gemNeedStr(id, s, sizeof s);
    else if (next && pickHasOres(id)) snprintf(s, sizeof s, "Need $%s more", moneyStr(PICK_COST[id] - money));
    else if (next)                    snprintf(s, sizeof s, "Costs $%s", moneyStr(PICK_COST[id]));
    else      snprintf(s, sizeof s, "Forge the %s first", twShort(PICKS[nx >= 0 ? nx : first].name));
    uiButton(RX, 184, 198, 27, s, next ? UI_KEY_A : UI_IC_LOCK, can ? UIB_ON : UIB_OFF);
}

// ---- Willow's Pet Corner: every world keeps its pets its own way ----
static const char* const PEN_NAME[NUM_CAVES] = { "The Meadow Pen", "The Ember Den", "The Frost Kennel", "The Mushroom Burrow", "The Star Nursery" };
static const char* const PEN_LINE[NUM_CAVES] = {
    "Fresh grass, warm sun. They love it out here!",
    "Mind the lava, dear. These little ones nap in it!",
    "Bundle up! They only come out to play in the snow.",
    "Hush now... they sleep under the biggest caps.",
    "They fell from the sky one night. Aren't they lovely?",
};
// Weather in front of the pen: butterflies, embers, snow, spores, falling stars
static void penAir(int w, float x, float y, int W, int H) {
    int f = uiFrame();
    for (int i = 0; i < 12; i++) {
        unsigned q = (unsigned)(i + 1) * 2654435761u >> 7;
        int life = 150 + q % 110, t = (f + (int)(q % 991)) % life;
        float k = (float)t / life, px = x + 4 + (q >> 5) % (unsigned)(W - 8), py = y + (q >> 11) % (unsigned)H;
        int a = (int)(230 * sinf(k * 3.1416f));
        if (w == 0) {                                               // two butterflies
            if (i > 1) break;
            px = x + W * 0.55f + (W * 0.36f) * sinf(f * 0.013f + i * 2.4f); py = y + 48 + 16 * sinf(f * 0.031f + i);
            int o = (f / 5 + i) & 1;
            u8 r = i ? 255 : 120, g = i ? 170 : 200, b = i ? 60 : 255;
            rect(floorf(px) - 2 + o, floorf(py) - 1, 2 - o, 3, r, g, b, 255); rect(floorf(px) + 1, floorf(py) - 1, 2 - o, 3, r, g, b, 255);
            rect(floorf(px), floorf(py) - 1, 1, 3, 40, 30, 30, 255);
        } else if (w == 1) { py = y + H - 4 - k * (H - 10); rect(floorf(px + 4 * sinf(f * 0.05f + i)), floorf(py), 1 + (i & 1), 1 + (i & 1), 255, 150 + i * 6, 50, a); }
        else if (w == 2)   { py = y + 2 + k * (H - 6); rect(floorf(px + 5 * sinf(f * 0.03f + i)), floorf(py), 1 + (i % 3 == 0), 1 + (i % 3 == 0), 255, 255, 255, a); }
        else if (w == 3)   { py -= k * 10; if (py > y + 2) rect(floorf(px + 4 * sinf(f * 0.02f + i)), floorf(py), 1 + (i & 1), 1 + (i & 1), 150, 255, 200, a); }
        else if (i < 9)    { py = y + 3 + (q >> 11) % (unsigned)(H / 2); rect(floorf(px), floorf(py), 1, 1, 255, 255, 255, a); }
        else {                                                      // a star falls now and then
            float s = (float)((f + i * 211) % 420) / 40.0f;
            if (s < 1) for (int j = 0; j < 9; j++) rect(floorf(x + 20 + i * 9 + s * 80 - j * 2), floorf(y + 4 + s * 34 - j), 2, 1, 255, 240, 190, 255 - j * 27);
        }
    }
}
// A pet in its pen: breathing, and a hop or an attack now and then. slot = 0..2 within the world
static void penPet(int w, int slot, float cx, float foot, float sc) {
    int pet = petWorldFirst(w) + slot, f = uiFrame() + slot * 77, t = f % 260;
    static const u8 IDLE[4] = { 0, 1, 2, 1 };
    int k = t >= 200 && t < 230 ? 3 : IDLE[f / 14 % 4];
    float hop = t >= 200 && t < 230 ? 6 * sinf((t - 200) / 30.0f * 3.1416f) : 0;
    float fly = PETS[pet].flies ? 9 + 3 * sinf(f * 0.07f) : 0;
    const UiRect* r = &PEN_PIECE[TP_PET0_0 + slot * (TP_PET1_0 - TP_PET0_0) + k];
    footShadow(cx, foot - 1, (fly > 0 ? 34 : 46) * sc, 70);
    townPet(w, TP_PET0_0 + slot * (TP_PET1_0 - TP_PET0_0) + k, cx - r->w * sc / 2, foot - (r->h - 3) * sc - floorf(hop + fly), sc, sc, TOWN_WHITE);
}
static void drawPetMenu(void) {
    int age = menuAge(), w = curCave, first = petWorldFirst(w), f = uiFrame();
    int slot = menuSel < PETS_PER_WORLD ? menuSel : -1, id = slot >= 0 ? first + slot : -1;
    uiSetTheme(w);
    uiScreen(400);
    uiSign(200, 0, "Willow's Pet Corner", UI_IC_PAW);
    uiText(UI_LEFT, 18, 37, 0.44f, uiCol(UIC_TITLE), "%s", PEN_NAME[w]);
    myMoney(384, 37);

    // the pen
    const float PX = 14, PY = 53, SX = PX + 4, SY = PY + 4;
    uiWell(PX, PY, 176, 112);
    townPet(w, TP_PEN, SX, SY, 1, 1, TOWN_WHITE);
    float px = SX + TOWN_PET_X, foot = SY + TOWN_PET_Y;
    if (slot >= 0) penPet(w, slot, px, foot, 1);
    else {                                                          // the Second Pet Slot: a pair of them
        penPet(w, 0, px - 30, foot - 6, 1);
        penPet(w, 1, px + 34, foot, 1);
    }
    penAir(w, SX, SY, 168, 104);
    if (id >= 0 && (petActive == id || petActive2 == id)) sceneTag(SX, SY, uiCol(UIC_GOOD), "With you");
    else if (id >= 0 && !petOwned[id])                    sceneTag(SX, SY, uiCol(UIC_GOLD), "Looking for a home");

    // who it is
    if (id >= 0) {
        const PetInfo* p = &PETS[id];
        int lv = petLevel(id), pct = p->dmgPct * (100 + PET_DMG_PER_LEVEL * (lv - 1)) / 100;
        float nw = uiText(UI_LEFT, 17, 165, 0.46f, uiCol(UIC_TITLE), "%s", p->name) + 6;
        if (petOwned[id]) {
            nw += uiText(UI_LEFT, 17 + nw, 167, 0.4f, uiCol(UIC_GOLD), "Lv %d", lv) + 6;
            if (lv >= PET_MAX_LEVEL) uiText(UI_LEFT, 17 + nw, 167, 0.36f, uiCol(UIC_GOOD), "Max level!");
            else {
                int lo = petXpFor(lv), hi = petXpFor(lv + 1);
                char xp[24];
                snprintf(xp, sizeof xp, "%d/%d", petXp[id], hi);
                float tw = fontWidthC(xp, 0.33f, uiCol(UIC_DIM)), bw = 172 - nw - tw - 4;
                if (bw < 30) { bw = 172 - nw; xp[0] = 0; }          // a long name: the bar says enough
                uiBar(17 + nw, 167, bw, (petXp[id] - lo) / (float)(hi - lo), uiCol(UIC_GLOW));
                uiText(UI_RIGHT, 189, 168, 0.33f, uiCol(UIC_DIM), "%s", xp);
            }
        }
        uiTextFit(UI_LEFT, 17, 178, 0.36f, 174, uiCol(UIC_TEXT), "%d.%ds a hit, %d%% tap damage%s", p->interval / 60, p->interval % 60 / 6, pct, p->canCrit ? ", crits" : "");
        if (PET_ABILITY[id].name) {
            bool on = petOwned[id] && lv >= PET_ABILITY_LEVEL;
            char what[96];
            if (on) snprintf(what, sizeof what, "%s", PET_ABILITY[id].text); else snprintf(what, sizeof what, "Lv %d: %s", PET_ABILITY_LEVEL, PET_ABILITY[id].text);
            what[0] = (char)toupper((unsigned char)what[0]);
            uiIcon(on ? UI_IC_STAR : UI_IC_LOCK, 16, 190, 1.0f, on ? 1.0f : 0.7f);
            uiTextWrap(35, 189, 158, 0.35f, 11, uiCol(on ? UIC_GOOD : UIC_DIM), 2, what);
        }
    } else {
        uiText(UI_LEFT, 17, 165, 0.46f, uiCol(UIC_TITLE), "Second Pet Slot");
        uiText(UI_LEFT, 17, 181, 0.37f, uiCol(UIC_TEXT), "Two pets follow you and mine");
        uiText(UI_LEFT, 17, 194, 0.37f, uiCol(UIC_TEXT), "together. Yours for good.");
    }

    // the pets of this world
    const float RX = 195, RW = 191;
    uiWell(RX, 53, RW, 114);
    for (int r = 0; r <= PETS_PER_WORLD; r++) {
        float y = 57 + r * 26.5f;
        uiRow(RX + 4, y, RW - 8, 26, r == menuSel);
        if (r < PETS_PER_WORLD) townPet(w, TP_ICO0 + r * (TP_ICO1 - TP_ICO0), RX + 8, y, 1, 1, TOWN_WHITE);
        else { uiIcon(UI_IC_PAW, RX + 9, y + 3, 1, 1); uiIcon(UI_IC_PAW, RX + 21, y + 8, 1, 1); }
    }
    for (int r = 0; r <= PETS_PER_WORLD; r++) {
        float y = floorf(57 + r * 26.5f + 0.5f), x = RX + 42, R = RX + RW - 11;
        int i = first + r;
        bool slot2 = r == PETS_PER_WORLD, own = slot2 ? petSlot2 : petOwned[i];
        long long cost = slot2 ? PET_SLOT2_COST : PETS[i].cost;
        float right = 0;
        if (!own)                                              right = moneyTag(UI_RIGHT, R, y + 5, 0.40f, uiCol(money >= cost ? UIC_GOOD : UIC_BAD), cost);
        else if (slot2)                                        { uiIcon(UI_IC_CHECK, R - 16, y + 5, 1, 1); right = 18; }
        else if (petActive == i || petActive2 == i)            { uiIcon(UI_IC_HEART, R - 16, y + 5 + (f / 20 % 2), 1, 1); right = 18; }
        uiTextFit(UI_LEFT, x, y + 1, 0.42f, R - right - x - 3, uiCol(r == menuSel ? UIC_TITLE : UIC_TEXT), "%s", slot2 ? "Second Pet Slot" : PETS[i].name);
        if (slot2)    uiTextFit(UI_LEFT, x, y + 12, 0.34f, R - right - x - 3, uiCol(UIC_DIM), own ? "Two pets with you" : "Room for two");
        else if (own) uiTextFit(UI_LEFT, x, y + 12, 0.34f, R - right - x - 3, uiCol(UIC_DIM), accSel[i] > ACC_NONE ? "Lv %d, %s" : "Lv %d, %s", petLevel(i),
                                accSel[i] > ACC_NONE ? ACC_INFO[accSel[i]].name : petActive == i || petActive2 == i ? "with you" : "resting");
        else          uiText(UI_LEFT, x, y + 12, 0.34f, uiCol(UIC_DIM), "Adopt me!");
    }

    // Willow, and what they think
    float wy = 209 - 44;
    townPicPart(f % 340 < 60 || age < 50 ? TA_WILLOW1 : TA_WILLOW0, 0, 0, 54, 44, RX + 1, wy + 1);
    uiPaper(RX + 57, 169, RW - 57, 41);
    rect(RX + 53, 184, 5, 2, 92, 66, 40, 255); rect(RX + 55, 186, 3, 2, 92, 66, 40, 255);           // the bubble's tail
    const char* say = PEN_LINE[w];
    char buf[96];
    if (slot < 0) say = petSlot2 ? "Two at once! They'll be the best of friends." : "Room for two? Then you'll need a second lead.";
    else if (!petOwned[id] && money >= PETS[id].cost) { snprintf(buf, sizeof buf, "The %s keeps looking at you. Take it home?", PETS[id].name); say = buf; }
    else if (petOwned[id] && petLevel(id) >= PET_MAX_LEVEL) { snprintf(buf, sizeof buf, "Look at your %s! All grown up.", PETS[id].name); say = buf; }
    uiTextWrap(RX + 65, 172, RW - 72, 0.35f, 11.5f, inkCol(), 3, say);

    uiHint(200, 212, UI_CENTER, slot < 0 ? (petSlot2 ? "{UD} Pick   {B} Close" : "{UD} Pick   {A} Buy   {B} Close")
                              : !petOwned[id] ? "{UD} Pick   {A} Adopt   {B} Close"
                              : petActive == id || petActive2 == id ? "{A} Send to rest   {X} Tricks + outfits   {B} Close"
                              : "{A} Take along   {X} Tricks + outfits   {B} Close");
}

// ---- The traveling merchant: their wagon by night ----
static void dealPicAt(int i, float cx, float cy, float sc, bool dim) {
    static const int IT[NUM_DEAL_KINDS] = { 0, IT_CRATE, IT_TREAT, IT_LURE, 0, IT_BAIT };
    float x = floorf(cx - 9 * sc), y = floorf(cy - 10 * sc);
    if (deals[i].kind == DEAL_POTION) drawPotionPic(potionPicOf(deals[i].potion), x, y, sc, dim);
    else if (deals[i].kind == DEAL_BREW && curCave > 0) {
        drawPotionPic(potionPicOf(brewPotionOf(curCave)), x - 4 * sc, y - sc, sc, dim);
        drawPotionPic(potionPicOf(brewPotionOf(curCave)), x + 4 * sc, y + sc, sc, dim);
    } else drawItemPic(IT[deals[i].kind], x, y, sc, dim);
}
static void starPicAt(int i, float cx, float cy, float sc, bool dim) {
    static const int IT[NUM_SX] = { IT_CACHE, IT_CHARM, IT_STARTREAT, IT_SHARD };
    drawItemPic(IT[i], floorf(cx - 9 * sc), floorf(cy - 10 * sc), sc, dim);
}
static float shardTag(float right, float y, float sc, u32 col, int n) {                // "12" and a Star Shard; returns the width
    drawItemPic(IT_SHARD, right - 18, y - 3, 1, false);
    return uiText(UI_RIGHT, right - 20, y, sc, col, "%d", n) + 20;
}
static void drawMerchantMenu(void) {
    static const char* const TAB[2] = { "Tonight's Goods", "Star Exchange" };
    static const int ICON[2] = { UI_IC_CHEST, UI_IC_STAR };
    int age = menuAge(), f = uiFrame();
    bool star = merchantTab == 1;
    int n = star ? NUM_SX : MERCHANT_SLOTS, sel = menuSel < n ? menuSel : n - 1;
    uiSetTheme(curCave);
    uiScreen(400);
    townAwning(TA_AWN_WAGON, 10, 9 + uiSlideIn(age, 14, -22), 380);
    uiSign(200, 0, "Traveling Merchant", UI_IC_STAR);
    uiTabs(14, 36, 250, TAB, ICON, 2, merchantTab);
    if (star) shardTag(385, 38, 0.46f, uiCol(UIC_GOLD), starShards); else myMoney(384, 37);
    int s = scenerySecsToSwitch();
    if (wxNow() == TOWNWX_MARKET && !(sceneryIsNight() && merchantComesOn(sceneryDayNumber()))) s = wxFrames / 60;   // here for Market Day only
    uiText(UI_RIGHT, 384, 50, 0.34f, uiCol(UIC_DIM), "Leaves in %d:%02d", s / 60, s % 60);

    // the goods
    const float LX = 14, LY = 62, LW = 196, RH = 35;
    uiWell(LX, LY, LW, 148);
    for (int i = 0; i < n; i++) {
        float y = LY + 4 + i * RH;
        bool gone = (merchantBought & (star ? mbStar(i) : mbSlot(i))) != 0;
        uiRow(LX + 4, y, LW - 8, RH, i == sel);
        uiSocket(LX + 8, y + 4, 27);
        if (star) starPicAt(i, LX + 21.5f, y + 18, 1, gone); else dealPicAt(i, LX + 21.5f, y + 18, 1, gone);
    }
    for (int i = 0; i < n; i++) {
        float y = LY + 4 + i * RH, x = LX + 40;
        bool gone = (merchantBought & (star ? mbStar(i) : mbSlot(i))) != 0;
        char nm[64];
        if (star) sxName(i, nm, sizeof nm); else snprintf(nm, sizeof nm, "%s", dealName(i));
        uiTextFit(UI_LEFT, x, y + 3, 0.42f, LW - 52, uiCol(gone ? UIC_OFF : i == sel ? UIC_TITLE : UIC_TEXT), "%s", nm);
        if (gone)                       uiText(UI_LEFT, x, y + 17, 0.38f, uiCol(UIC_OFF), star ? "Done for tonight" : "Sold out");
        else if (star && i == SX_TRADE) uiText(UI_LEFT, x, y + 17, 0.38f, uiCol(tradeBottles() >= SX_TRADE_BOTTLES ? UIC_GOOD : UIC_BAD), "%d bottles for 1", SX_TRADE_BOTTLES);
        else if (star)                  uiText(UI_LEFT, x, y + 17, 0.38f, uiCol(starShards >= sxCost(i) ? UIC_GOLD : UIC_BAD), sxCost(i) == 1 ? "%d Star Shard" : "%d Star Shards", sxCost(i));
        else                            uiText(UI_LEFT, x, y + 17, 0.40f, uiCol(money >= dealCost(i) ? UIC_GOOD : UIC_BAD), "$%s", moneyStr(dealCost(i)));
    }

    // the wagon window
    const float RX = 216, SX = RX + 6, SY = 66;
    bool gone = (merchantBought & (star ? mbStar(sel) : mbSlot(sel))) != 0;
    uiWell(RX, 62, 170, 86);
    townPic(TA_WAGON, SX, SY, TOWN_WHITE);
    for (int i = 0; i < 7; i++) {                                   // stars twinkling over the river
        float a = 0.5f + 0.5f * sinf(f * 0.07f + i * 1.9f);
        rect(SX + 70 + (i * 37) % 60, SY + 18 + (i * 23) % 26, 1 + (i % 3 == 0), 1 + (i % 3 == 0), 255, 244, 214, (int)(255 * a));
    }
    townPicPart(f % 300 < 56 || age < 60 ? TA_MERCHANT1 : TA_MERCHANT0, 0, 0, 58, 50, SX + 14 + uiSlideIn(age, 18, -20), SY + 10);
    float gx = SX + TOWN_GOODS_X, gy = SY + TOWN_GOODS_Y - 17 + (gone ? 0 : 1.6f * sinf(f * 0.06f));
    uiGlow(gx, gy, 30, uiCol(UIC_GOLD), gone ? 0.1f : 0.42f);
    if (star) starPicAt(sel, gx, gy, 2, gone); else dealPicAt(sel, gx, gy, 2, gone);
    if (!gone) for (int i = 0; i < 4; i++) {                        // it glints
        int tt = (f + i * 31) % 124;
        if (tt > 16) continue;
        float qx = gx - 18 + (i * 29) % 37, qy = gy - 14 + (i * 17) % 27;
        int l = tt < 8 ? tt / 3 : (16 - tt) / 3;
        rect(qx - l, qy, 2 * l + 1, 1, 255, 255, 230, 255); rect(qx, qy - l, 1, 2 * l + 1, 255, 255, 230, 255);
    }

    char nm[64], d[96];
    if (star) { sxName(sel, nm, sizeof nm); sxInfo(sel, d, sizeof d); } else { snprintf(nm, sizeof nm, "%s", dealName(sel)); dealInfo(sel, d, sizeof d); }
    uiTextFit(UI_LEFT, RX + 3, 147, 0.44f, 166, uiCol(UIC_TITLE), "%s", nm);
    uiTextWrap(RX + 3, 160, 166, 0.36f, 11, uiCol(UIC_TEXT), 2, d);
    char b[48];
    if (gone)                         uiButton(RX, 185, 170, 27, star ? "Done for tonight" : "Sold out", UI_IC_CHECK, UIB_OFF);
    else if (star && sel == SX_TRADE) uiButton(RX, 185, 170, 27, "Trade for 1 shard", UI_KEY_A, tradeBottles() >= SX_TRADE_BOTTLES ? UIB_ON : UIB_OFF);
    else if (star) {
        snprintf(b, sizeof b, sxCost(sel) == 1 ? "Trade %d shard" : "Trade %d shards", sxCost(sel));
        uiButton(RX, 185, 170, 27, b, UI_KEY_A, starShards >= sxCost(sel) ? UIB_ON : UIB_OFF);
    } else {
        snprintf(b, sizeof b, "Buy for $%s", moneyStr(dealCost(sel)));
        uiButton(RX, 185, 170, 27, b, UI_KEY_A, money >= dealCost(sel) ? UIB_ON : UIB_OFF);
    }
    uiHint(200, 212, UI_CENTER, star ? "{LR} Tab   {UD} Pick   {A} Trade   {B} Close" : "{LR} Tab   {UD} Pick   {A} Buy   {B} Close");
}

#if DEBUG_CHEATS
// CH_PICKS sub-list: pick which tool's money+ores to grant (A). Same chrome/rows as the main list.
static void drawToolGrantPanel(void) {
    rect(16, 14, 368, 212, 8, 8, 14, 250);
    rect(16, 14, 368, 24, 60, 20, 28, 255);                       // header bar
    rect(16, 38, 368, 1, 255, 110, 110, 255);
    drawTextf(AL_LEFT, 26, 17, 0.55f, C2D_Color32(255, 140, 140, 255), "TOOL GRANTS");
    drawTextf(AL_RIGHT, 374, 20, 0.42f, white(), "A: grant   B: back");

    const int VIS = 8, ROW_H = 19;
    int first = cheatPickSel - VIS / 2;                            // keep the pick centered while scrolling
    if (first > NUM_PICKS - VIS) first = NUM_PICKS - VIS;
    if (first < 0) first = 0;
    for (int r = 0; r < VIS && first + r < NUM_PICKS; r++) {
        int i = first + r;
        float y = 42 + r * ROW_H;
        bool sel = (i == cheatPickSel);
        if (sel) {
            rect(20, y, 354, ROW_H - 1, 80, 34, 44, 255);
            rect(20, y, 3, ROW_H - 1, 255, 120, 120, 255);
            drawTextf(AL_LEFT, 28, y + 2, 0.46f, C2D_Color32(255, 200, 120, 255), ">");
        } else if (r > 0 && i - 1 != cheatPickSel) {
            rect(36, y - 1, 332, 1, 40, 36, 52, 255);              // divider
        }
        drawTextf(AL_LEFT, 40, y + 2, 0.46f, sel ? white() : grey(), "%2d. %s", i + 1, PICKS[i].name);
        if (PICK_COST[i] > 0)                                       // the price tag this cheat will grant
            drawTextf(AL_RIGHT, 368, y + 3, 0.34f, sel ? C2D_Color32(255, 200, 120, 255) : grey(), "$%s", moneyStr(PICK_COST[i]));
    }
    rect(377, 42, 3, VIS * ROW_H - 1, 40, 36, 52, 255);              // scrollbar track
    { int track = VIS * ROW_H - 1, thumb = track * VIS / NUM_PICKS;
      rect(377, 42 + (track - thumb) * first / (NUM_PICKS - VIS), 3, thumb, 255, 120, 120, 255); }
    rect(16, 204, 368, 1, 255, 110, 110, 255);
    drawTextf(AL_CENTER, 200, 208, 0.4f, grey(), "Up/Down: pick a tool   A: grant money+ores+gems   B: back");
}

static void drawCheatMenu(void) {
    if (cheatPickSel >= 0) { drawToolGrantPanel(); return; }      // CH_PICKS takes over the screen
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

// How long the Big Job still runs: "ends in 4 days" / "ends today"
static void bigJobEnds(char* out, size_t n) {
    int d = daysToNewWeek(), h = secsToNewDay() / 3600;
    if (d > 1) snprintf(out, n, "%d days left", d);
    else       snprintf(out, n, "last day: %dh %02dm", h, (secsToNewDay() / 60) % 60);
}
static void drawShard(float x, float y, float sc, u8 a);

// Quest Board (A at the board in the Hall of Fame): the three dailies, then the Big Job's own card
static void drawQuests(void) {
    rect(16, 14, 368, 224, 30, 22, 14, 247);
    drawTextf(AL_LEFT, 28, 16, 0.58f, gold(), "QUEST BOARD");
    int s = secsToNewDay();
    drawTextf(AL_RIGHT, 372, 19, 0.4f, grey(), "New quests in %dh %02dm", s / 3600, (s / 60) % 60);

    for (int i = 0; i < NUM_QUESTS; i++) {
        const Quest* q = &quests[i];
        bool big = i == QUEST_BIG;
        float y = big ? 164 : 38 + i * 41, h = big ? 55 : 38;
        bool sel = i == menuSel, ready = questReady(i);
        if (big) {                                             // a purple contract with gold trim
            rect(22, y - 3, 356, h + 4, sel ? 255 : 196, sel ? 214 : 150, sel ? 110 : 64, 255);
            rect(24, y - 1, 352, h, sel ? 84 : 54, sel ? 50 : 32, sel ? 118 : 80, 255);
            rect(24, y - 1, 352, 16, sel ? 116 : 84, sel ? 66 : 46, sel ? 160 : 120, 255);
            char t[32];
            bigJobEnds(t, sizeof t);
            drawTextf(AL_LEFT, 32, y - 1, 0.44f, gold(), "BIG JOB: %s", bigJobTitle(q));
            drawTextf(AL_RIGHT, 370, y, 0.38f, C2D_Color32(226, 206, 250, 255), "%s", t);
            y += 15;
        } else {
            rect(24, y - 2, 352, h, sel ? 92 : 56, sel ? 70 : 42, sel ? 40 : 26, 255);
            rect(26, y, 4, h - 4, ready ? 255 : q->claimed ? 90 : 170, ready ? 200 : q->claimed ? 90 : 120, ready ? 70 : q->claimed ? 90 : 60, 255);
        }

        char d[64];
        describeQuest(q, d, sizeof(d));
        drawTextf(AL_LEFT, 36, y - 1, 0.46f, q->claimed ? grey() : white(), "%s", d);
        if (q->kind == Q_ORE && q->ore >= 0) {
            rect(357, y + 1, 13, 13, 16, 12, 10, 255);
            rect(358, y + 2, 11, 11, BLOCKS[q->ore].r, BLOCKS[q->ore].g, BLOCKS[q->ore].b, 255);
        }

        float frac = q->goal > 0 ? (float)q->prog / (float)q->goal : 0;
        bool done = ready || q->claimed;
        rect(36, y + 15, 200, 6, 24, 18, 12, 255);
        rect(36, y + 15, 200 * frac, 6, done ? 120 : big ? 196 : 90, done ? 220 : big ? 130 : 170, done ? 110 : big ? 255 : 230, 255);
        char a[24], b[24];
        fmtNum(a, sizeof(a), q->prog);
        fmtNum(b, sizeof(b), q->goal);
        drawTextf(AL_LEFT, 244, y + 11, 0.38f, grey(), "%s / %s", a, b);

        if (big) {
            fmtNum(a, sizeof(a), questCash(q));
            float w = drawTextf(AL_LEFT, 36, y + 23, 0.38f, q->claimed ? grey() : green(), "Reward: $%s", a);
            drawShard(36 + w + 13, y + 30, 1.0f, q->claimed ? 110 : 255);
            drawTextf(AL_LEFT, 36 + w + 22, y + 23, 0.38f, q->claimed ? grey() : purple(), "%d Star Shards", q->shards);
        } else if (q->cash > 0) { fmtNum(a, sizeof(a), questCash(q)); drawTextf(AL_LEFT, 36, y + 21, 0.38f, green(), "Reward: $%s", a); }
        else if (q->recipe >= 0) drawTextf(AL_LEFT, 36, y + 21, 0.36f, purple(), "Reward: ingredients for a %s (%d ore)", RECIPES[q->recipe].name, questRewardOre(q));

        float cy = y + (big ? 22 : q->recipe >= 0 ? 9 : 20);          // (the ingredients line is long)
        float cx = !big && q->recipe >= 0 && q->ore >= 0 ? 350 : 370;    // (clear of the ore swatch)
        if (q->claimed)   drawTextf(AL_RIGHT, cx, cy, 0.4f, grey(), "CLAIMED");
        else if (ready && q->recipe >= 0 && questRewardOre(q) > backpackCap() - backpackCount())
                          drawTextf(AL_RIGHT, cx, cy, 0.4f, red(), "Bag too full");
        else if (ready)   drawTextf(AL_RIGHT, cx, cy, 0.4f, gold(), "A: Claim!");
    }
    drawTextf(AL_CENTER, 200, 223, 0.36f, grey(), "Up/Down: select   A: claim   B: close");
}

// The Bag (R): every ore you carry, the most valuable first
static int heldOres(int* out, int max);
static void drawInventoryPopup(void) {
    int held[NUM_TYPES], n = heldOres(held, NUM_TYPES), used = backpackCount(), cap = backpackCap();
    bool full = used >= cap;
    uiShade(400, 240, 0.8f);
    uiPanel(10, 6, 380, 230);
    uiSign(200, 1, "Backpack", UI_IC_BAG);
    uiText(UI_LEFT, 28, 38, 0.44f, uiCol(UIC_DIM), "%d kind%s of ore", n, n == 1 ? "" : "s");
    uiBar(136, 40, 128, cap > 0 ? (float)used / cap : 0, full ? C2D_Color32(255, 164, 66, 255) : uiCol(UIC_GLOW));
    uiText(UI_CENTER, 200, 38, 0.44f, uiCol(UIC_TEXT), "%d/%d", used, cap);
    uiText(UI_RIGHT, 372, 38, 0.44f, full ? C2D_Color32(255, 190, 110, 255) : uiCol(UIC_DIM), full ? "Full!" : "Room for %d", cap - used);
    if (n == 0) {
        uiGlow(200, 116, 60, uiCol(UIC_GLOW), 0.35f);
        uiIcon(UI_IC_BAG, 176, 90 + floorf(sinf(frameCount * 0.06f) * 2), 3.0f, 0.75f);
        uiText(UI_CENTER, 200, 148, 0.56f, uiCol(UIC_TEXT), "Nothing in here yet");
        uiText(UI_CENTER, 200, 168, 0.44f, uiCol(UIC_DIM), "Break some ore in the cave and it lands in your Bag");
    }
    for (int i = 0; i < n && i < 15; i++) {
        float x = 26 + (i % 3) * 117, y = 58 + (i / 3) * 29;
        if (i == 14 && n > 15) {
            uiWell(x, y, 114, 27);
            uiText(UI_CENTER, x + 57, y + 5, 0.44f, uiCol(UIC_DIM), "+%d more kinds", n - 14);
            break;
        }
        const BlockInfo* b = &BLOCKS[held[i]];
        uiRow(x, y, 114, 27, i == 0);
        uiWell(x + 3, y + 3, 21, 21);
        uiGlow(x + 13, y + 13, 15, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), 0.45f);
        drawOreBlock(held[i], x + 6, y + 6, 100, 0);
        uiTextFit(UI_LEFT, x + 28, y + 1, 0.40f, 82, uiCol(UIC_TEXT), "%s", b->name);
        uiText(UI_LEFT, x + 28, y + 13, 0.36f, uiCol(UIC_GOOD), "$%s", moneyStr(worthOf(held[i], inventory[held[i]])));
        uiText(UI_RIGHT, x + 109, y + 11, 0.44f, uiCol(UIC_GOLD), "x%d", inventory[held[i]]);
    }
    uiIcon(UI_IC_COIN, 28, 206, 1.0f, 1.0f);
    uiText(UI_LEFT, 48, 204, 0.52f, uiCol(UIC_GOOD), "$%s", moneyStr(sellTotal()));
    uiHint(372, 206, UI_RIGHT, "{R}Close");
}

// ===================================================================
//  Top screen
// ===================================================================
// ---- Riverside: fishing panel + Fish/Drip Log (bottom screen, 320 x 240) ----
// The 3D view on the top screen shows the cast, the bite and the catch leap;
// these panels carry the reel bar and the text.
static u32 rainbow(int k) {
    float h = (frameCount + k) * 0.02f;
    int i = (int)h % 6; float f = h - (int)h;
    float r = 1, g = 1, b = 1;
    switch (i) { case 0: g = f; b = 0; break; case 1: r = 1 - f; b = 0; break; case 2: r = 0; b = f; break;
                 case 3: r = 0; g = 1 - f; break; case 4: r = f; g = 0; break; default: g = 0; b = 1 - f; break; }
    return C2D_Color32(140 + (int)(115 * r), 140 + (int)(115 * g), 140 + (int)(115 * b), 255);
}
// The bottom screen while fishing: a look under the water. TANK = the glass, everything in it is drawn here.
static void outline(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a);
#define TANK_X 14
#define TANK_Y 34
#define TANK_W 292
#define TANK_H 126
static u32 waterCol(const u8 c[3], float k, int a) { return C2D_Color32((u8)(c[0] * k), (u8)(c[1] * k), (u8)(c[2] * k), a); }
static void drawTank(bool calm) {
    u8 deep[3], mid[3], top[3], shine[3];
    riversideWaterColors(curCave, deep, mid, top, shine);
    const float x = TANK_X, y = TANK_Y, w = TANK_W, h = TANK_H, sy = y + 18;     // sy = the surface
    int f = uiFrame();
    bool night = sceneryIsNight();
    u32 s0 = night ? C2D_Color32(14, 18, 44, 255) : C2D_Color32(120, 176, 224, 255), s1 = night ? C2D_Color32(40, 46, 88, 255) : C2D_Color32(206, 226, 236, 255);
    C2D_DrawRectangle(x, y, 0, w, 20, s0, s0, s1, s1);                           // a strip of sky
    u32 a = waterCol(mid, 1, 255), b = waterCol(deep, 0.55f, 255);
    C2D_DrawRectangle(x, sy, 0, w, h - 18, a, a, b, b);
    for (int i = 0; i < 4; i++) {                                                // light falling through the water
        float rx = x + 24 + i * 72 + 10 * sinf(f * 0.008f + i * 2), rw = 16 + 6 * sinf(f * 0.013f + i);
        u32 c0 = waterCol(shine, 1, 46), c1 = waterCol(shine, 1, 0);
        C2D_DrawTriangle(rx, sy, c0, rx + rw, sy, c0, rx - 26, y + h, c1, 0);
        C2D_DrawTriangle(rx + rw, sy, c0, rx + rw + 4, y + h, c1, rx - 26, y + h, c1, 0);
    }
    for (int i = 0; i < 37; i++) {                                               // the surface rolls
        float wx = x + i * 8, wy = floorf(sy + sinf(f * 0.05f + i * 0.55f) * (calm ? 1.5f : 2.5f));
        float ww = wx + 8 > x + w ? x + w - wx : 8;
        rect(wx, wy - 1, ww, 2, shine[0], shine[1], shine[2], 235);
        rect(wx, wy + 1, ww, 3, top[0], top[1], top[2], 170);
    }
    for (int i = 0; i < 9; i++) {                                                // river bed: stones, and weed that sways
        u32 r = mixHash((u32)i * 91u + 7u);
        float px = x + 6 + i * 32 + r % 14, pw = 12 + (r >> 6) % 14, ph = 4 + (r >> 11) % 5;
        C2D_DrawRectSolid(px, y + h - ph, 0, pw, ph, waterCol(deep, 0.95f, 255));
        C2D_DrawRectSolid(px + 2, y + h - ph, 0, pw - 4, 1, waterCol(mid, 1, 255));
        if (i % 2) for (int k = 0; k < 6; k++)
            C2D_DrawRectSolid(floorf(px + 4 + sinf(f * 0.03f + i + k * 0.5f) * k * 0.8f), y + h - ph - 4 - k * 4, 0, 3, 5, waterCol(top, 0.75f - k * 0.04f, 210));
    }
    for (int i = 0; i < 10; i++) {                                               // bubbles
        u32 r = mixHash((u32)i * 53u + 3u);
        float t = fmodf(f * (0.25f + r % 5 * 0.05f) + r % 97, h - 24), bx = floorf(x + 8 + r % 270 + sinf(t * 0.12f + i) * 3), by = floorf(y + h - 6 - t);
        int z = 2 + r % 2;
        rect(bx, by, z, z, shine[0], shine[1], shine[2], 120);
        rect(bx, by, 1, 1, 255, 255, 255, 220);
    }
}
static void tankRim(void) {                                                      // a dark edge + the world's metal, over whatever swims past it
    const float x = TANK_X, y = TANK_Y, w = TANK_W, h = TANK_H;
    u32 m = uiCol(UIC_GLOW), d = C2D_Color32(8, 8, 14, 150), o = C2D_Color32(8, 8, 14, 0);
    C2D_DrawRectangle(x, y, 0, 10, h, d, o, d, o);
    C2D_DrawRectangle(x + w - 10, y, 0, 10, h, o, d, o, d);
    C2D_DrawRectangle(x, y + h - 14, 0, w, 14, o, o, d, d);
    outline(x - 2, y - 2, w + 4, h + 4, 12, 10, 14, 255);
    C2D_DrawRectSolid(x - 1, y - 1, 0, w + 2, 1, uiFade(m, 0.9f)); C2D_DrawRectSolid(x - 1, y + h, 0, w + 2, 1, uiFade(m, 0.5f));
    C2D_DrawRectSolid(x - 1, y, 0, 1, h, uiFade(m, 0.7f)); C2D_DrawRectSolid(x + w, y, 0, 1, h, uiFade(m, 0.7f));
}
// who's out there right now: they swim laps (a shape = not in your log yet)
static void tankFish(bool shy) {
    int n = 0, f = uiFrame();
    for (int i = 0; i < NUM_FISH; i++) {
        if ((FISH[i].world >= 0 && FISH[i].world != curCave) || !fishCanBite(i)) continue;
        u32 r = mixHash((u32)i * 131u + 17u);
        float lap = TANK_W - 30, sp = 0.35f + r % 7 * 0.07f, p = fmodf(f * sp + r % 500, lap * 2);
        bool left = p > lap;
        float x = TANK_X + 4 + (left ? lap * 2 - p : p), y = TANK_Y + 30 + n * 37 % 70 + sinf(f * 0.04f + i) * 3;
        if (shy) y += 12;                                    // they keep low while your hook is in
        if (y > TANK_Y + TANK_H - 18) y = TANK_Y + TANK_H - 18;
        drawFishSmall(i, floorf(x), floorf(y), left, shy || fishCaught[i] <= 0);
        n++;
    }
}
static void drawBobber(float x, float y, bool dip) {
    u32 line = C2D_Color32(240, 240, 250, 190);
    C2D_DrawLine(TANK_X + TANK_W - 8, TANK_Y, line, x + 3, y, line, 1, 0);
    C2D_DrawLine(x + 3, y + 10, uiFade(line, 0.7f), x + 3 + sinf(uiFrame() * 0.04f) * 3, y + 44, uiFade(line, 0.7f), 1, 0);
    rect(x - 1, y - 1, 9, 12, 20, 10, 16, 255);
    rect(x, y, 7, 5, 236, 60, 56, 255); rect(x + 1, y, 2, 4, 255, 150, 140, 255);
    rect(x, y + 5, 7, 5, 250, 246, 240, 255);
    rect(x + 3, y - 4, 1, 3, 250, 246, 240, 255);
    float h = floorf(x - 4 + sinf(uiFrame() * 0.04f) * 3);
    uiIcon(UI_IC_HOOK, h, y + 42, 1.0f, 1.0f);
    for (int i = 0; i < 2; i++) {                            // rings
        float t = fmodf(uiFrame() * (dip ? 0.05f : 0.015f) + i * 0.5f, 1), rw = 8 + t * (dip ? 34 : 20);
        rect(floorf(x + 3 - rw), y + 8, floorf(rw * 2), 1, 255, 255, 255, (u8)((1 - t) * 190));
    }
}
static void drawFishButtons(const char* cast, const char* note) {
    char l[40];
    uiButton2(FB_X, FB_Y, FB_W, FB_H, cast, note, UI_IC_HOOK, UIB_ON);
    snprintf(l, sizeof l, "Fish Log %d/%d", fishSpecies(), NUM_FISH);
    uiButton(FB_LOG_X, FB_Y, FB_LOG_W, FB_LOG_H, l, UI_IC_FISH, UIB_IDLE);
    snprintf(l, sizeof l, "Drip Log %d/%d", dripSpecies(), NUM_FISH);
    uiButton(FB_LOG_X, FB_Y + FB_LOG_H, FB_LOG_W, FB_LOG_H, l, UI_IC_CHAIN, UIB_IDLE);
    uiHint(160, 218, UI_CENTER, "{A} Cast   {Y} Log   {B} Stop fishing");
}
static void drawFishing(void) {
    int f = uiFrame();
    uiSetTheme(curCave);
    uiScreen(320);
    drawTank(fishState != FS_BITE);

    switch (fishState) {
    case FS_READY: {
        char tip[64];
        u32 c = uiCol(UIC_TEXT);
        tankFish(false);
        if (wxNow() == TOWNWX_GOLDRUSH || wxNow() == TOWNWX_METEORS) { snprintf(tip, sizeof tip, "Weather fish are biting right now!"); c = uiCol(UIC_GOLD); }
        else if (curCave > 0 && fishCanBite(FISH_CLASSICS + curCave * FISH_PER_WORLD - 1)) {
            snprintf(tip, sizeof tip, "The %s is out there!", FISH[FISH_CLASSICS + curCave * FISH_PER_WORLD - 1].name); c = brewColor(curCave);
        }
        else if (sceneryIsNight()) { snprintf(tip, sizeof tip, "Night fish are biting!"); c = C2D_Color32(190, 206, 255, 255); }
        else snprintf(tip, sizeof tip, f / 240 % 2 ? "Drip fish are rare and pay 3x!" : "Fish bring up potion ingredients");
        tankRim();
        float w = fontWidthC(tip, 0.42f, c) + 22;
        uiPlate(160 - w / 2, TANK_Y + TANK_H - 24, w, 20, 1);
        uiText(UI_CENTER, 160, TANK_Y + TANK_H - 23, 0.42f, c, "%s", tip);
        drawFishButtons("Cast", "Your line's ready");
        break;
    }
    case FS_WAIT: {
        static const char* const dots[4] = { "", ".", "..", "..." };
        tankFish(true);
        drawBobber(157, floorf(TANK_Y + 12 + sinf(f * 0.06f) * 2), false);
        tankRim();
        uiText(UI_LEFT, TANK_X + 10, TANK_Y + 26, 0.48f, uiCol(UIC_TEXT), "Waiting%s", dots[f / 20 % 4]);
        uiButton2(FB_X + 32, FB_Y, 230, FB_H, "Hook it", "The moment the bobber dips...", UI_IC_HOOK, UIB_OFF);
        uiHint(160, 218, UI_CENTER, "{A} Hook   {B} Stop fishing");
        break;
    }
    case FS_BITE: {
        bool on = f / 4 % 2;
        tankFish(true);
        drawBobber(157 + sinf(f * 1.3f) * 2, floorf(TANK_Y + 22 + fabsf(sinf(f * 0.4f)) * 5), true);
        uiGlow(160, TANK_Y + 66, 120, uiCol(UIC_GOLD), on ? 0.75f : 0.45f);
        tankRim();
        uiTitleCol(UI_CENTER, 160 + sinf(f * 1.7f) * 2, TANK_Y + 48, 1, on ? uiCol(UIC_GOLD) : C2D_Color32(255, 255, 255, 255), "BITE!");
        uiButton2(FB_X + 32, FB_Y + (on ? 1 : 0), 230, FB_H, "Hook it!", "Press A or tap, now!", UI_IC_HOOK, UIB_ON);
        uiHint(160, 218, UI_CENTER, "{A} or {TOUCH} Hook it!");
        break;
    }
    case FS_REEL: {
        const float bx = TANK_X + 10, bw = TANK_W - 20, by = TANK_Y + 58, bh = 30;
        float zw = fishZonePct(fishType) / 100.0f, zx = floorf(bx + zonePos * bw), zwpx = floorf(zw * bw);
        bool inside = fishPos >= zonePos && fishPos <= zonePos + zw;
        float fx = floorf(bx + fishPos * (bw - 19)), fy = by + 9 + floorf(sinf(f * 0.2f) * 2);
        uiPlate(TANK_X + 6, TANK_Y + 6, TANK_W - 12, 40, 1);
        uiTextFit(UI_CENTER, 160, TANK_Y + 7, 0.50f, TANK_W - 40, fishDrip ? rainbow(0) : uiCol(UIC_TITLE), fishDrip ? "Something flashy is on the line!" : "Something's on the line!");
        uiText(UI_CENTER, 160, TANK_Y + 26, 0.40f, inside ? uiCol(UIC_GOOD) : uiCol(UIC_BAD), inside ? "Reeling it in..." : "It's pulling free!");
        // the lane: keep the net over the fish
        rect(bx - 2, by - 2, bw + 4, bh + 4, 6, 8, 16, 200);
        { u8 d[3], m[3], tp[3], sh[3]; riversideWaterColors(curCave, d, m, tp, sh); C2D_DrawRectangle(bx, by, 0, bw, bh, waterCol(tp, 0.95f, 255), waterCol(tp, 0.95f, 255), waterCol(m, 0.9f, 255), waterCol(m, 0.9f, 255)); }
        for (int i = 1; i < 12; i++) rect(floorf(bx + i * bw / 12), by + bh - 4, 1, 4, 255, 255, 255, 60);
        u32 zc = inside ? C2D_Color32(110, 236, 120, 255) : C2D_Color32(80, 170, 96, 255);
        if (inside) uiGlow(zx + zwpx / 2, by + bh / 2, zwpx * 0.75f, zc, 0.5f);
        C2D_DrawRectangle(zx, by, 0, zwpx, bh, uiFade(zc, 0.60f), uiFade(zc, 0.60f), uiFade(zc, 0.30f), uiFade(zc, 0.30f));
        for (float nx = zx + 6; nx < zx + zwpx - 1; nx += 8) rect(nx, by, 1, bh, 255, 255, 255, 40);        // its mesh
        for (float ny = by + 6; ny < by + bh; ny += 8) rect(zx, ny, zwpx, 1, 255, 255, 255, 40);
        outline(zx, by, zwpx, bh, 230, 255, 220, 255);
        outline(zx - 1, by - 1, zwpx + 2, bh + 2, 30, 60, 34, 255);
        C2D_DrawLine(TANK_X + TANK_W - 8, TANK_Y + 46, C2D_Color32(240, 240, 250, 170), fx + (fishVel < 0 ? 1 : 18), fy + 6, C2D_Color32(240, 240, 250, 170), 1, 0);
        if (fishDrip) uiGlow(fx + 9, fy + 6, 20, rainbow(0), 0.7f);
        drawFishSmall(fishType, fx, fy, fishVel < 0, true);                                                 // a shape in the water: what is it?
        if (fishDrip) for (int i = 0; i < 3; i++) {
            u32 r = mixHash((u32)(f / 8) * 7u + i);
            rect(fx + r % 19, fy + (r >> 8) % 13, 2, 2, 255, 240, 160, 255);
        }
        tankRim();
        // how close it is to landing
        uiIcon(UI_IC_FISH, TANK_X + 8, TANK_Y + TANK_H - 26, 1.0f, 1.0f);
        uiBar(TANK_X + 28, TANK_Y + TANK_H - 25, TANK_W - 60, fishProg, fishProg < 0.15f && f / 8 % 2 ? uiCol(UIC_BAD) : uiCol(UIC_GOLD));
        uiIcon(UI_IC_BAG, TANK_X + TANK_W - 26, TANK_Y + TANK_H - 26, 1.0f, fishProg > 0.8f ? 1.0f : 0.6f);
        uiButton2(FB_X + 32, FB_Y, 230, FB_H, "Hold to reel", "Keep the net over the fish", UI_IC_HOOK, inside ? UIB_ON : UIB_IDLE);
        uiHint(160, 218, UI_CENTER, "Hold {A} or {TOUCH} right   Let go: left");
        break;
    }
    case FS_DONE:
        if (fishType >= 0) {
            const FishInfo* fi = &FISH[fishType];
            float mx = TANK_X + 58, my = TANK_Y + 62;
            u32 c = fishDrip ? rainbow(0) : fi->rare ? uiCol(UIC_GOLD) : uiCol(UIC_GLOW);
            uiPlate(TANK_X + 4, TANK_Y + 10, TANK_W - 8, TANK_H - 20, 1);
            for (int i = 0; i < 8; i++) {                                         // sun rays turn behind the catch
                float an = i * 0.785f + f * 0.008f, q = 0.16f;
                C2D_DrawTriangle(mx, my, uiFade(c, 0.45f), mx + cosf(an - q) * 46, my + sinf(an - q) * 46, uiFade(c, 0), mx + cosf(an + q) * 46, my + sinf(an + q) * 46, uiFade(c, 0), 0);
            }
            uiGlow(mx, my, 46, c, 0.6f);
            drawFishPic(fishType, floorf(mx - FISH_W), floorf(my - FISH_H + sinf(f * 0.07f) * 3), 2, false, fishDrip, false);
            const float tx = TANK_X + 116, tw = TANK_W - 128;
            float y = TANK_Y + 18;
            uiTextFit(UI_LEFT, tx, y, 0.56f, tw, fishDrip ? rainbow(0) : fi->rare ? uiCol(UIC_GOLD) : uiCol(UIC_TITLE), "%s", hookedName());
            const char* got = strstr(fishMsg, "! ");                              // what it brought (the name is the headline)
            y += 22 + 14 * uiTextWrap(tx, y + 21, tw, 0.42f, 14, uiCol(UIC_GOOD), 3, got ? got + 2 : fishMsg);
            if (fishDrip) { uiTextFit(UI_LEFT, tx, y, 0.40f, tw, uiCol(UIC_DIM), "%dx rewards + its gold chain", fi->special == FSP_RECIPES || fi->special == FSP_BREW ? 2 : DRIP_ORE_MULT); y += 14; }
            tankRim();
            if (dripNew || fishNew) {
                uiIcon(UI_IC_STAR, tx - 2, y, 1.0f, 1.0f);
                uiTextFit(UI_LEFT, tx + 16, y, 0.42f, tw - 16, uiCol(UIC_GOLD), dripNew ? "New to your Drip Log!" : "New to your Fish Log!");
            }
        } else {
            float w = TANK_W - 40;
            tankFish(false);
            tankRim();
            uiPlate(TANK_X + 20, TANK_Y + 42, w, 42, 1);
            uiIcon(UI_IC_HOOK, TANK_X + 30, TANK_Y + 55, 1.0f, 1.0f);
            int two = fontWidthC(fishMsg, 0.44f, 0xFFFFFFFF) > w - 48;
            uiTextWrap(TANK_X + 52, TANK_Y + (two ? 46 : 54), w - 44, 0.44f, 16, uiCol(UIC_BAD), 2, fishMsg);
        }
        drawFishButtons("Cast again", fishType >= 0 ? "Nice catch!" : "Better luck now");
        break;
    }
    uiSign(160, 0, "Fishing", UI_IC_FISH);
    if (fishState != FS_REEL && !(fishState == FS_DONE && fishType >= 0)) {       // charms at work + the tally, in the corners of the glass
        float y = TANK_Y + 3;
        if (dripCharm > 0) {
            uiPlate(TANK_X + 3, y, 62, 22, 1);
            drawItemPic(IT_CHARM, TANK_X + 8, y + 1, 1, false);
            uiText(UI_LEFT, TANK_X + 30, y + 3, 0.40f, rainbow(0), "x%d", dripCharm);
        }
        if (fishLure > 0) {
            uiPlate(TANK_X + TANK_W - 65, y, 62, 22, 1);
            drawItemPic(IT_LURE, TANK_X + TANK_W - 60, y + 1, 1, false);
            uiText(UI_LEFT, TANK_X + TANK_W - 38, y + 3, 0.40f, uiCol(UIC_GOLD), "x%d", fishLure);
        }
    }
    uiText(UI_LEFT, 18, 11, 0.40f, uiCol(UIC_TEXT), "Caught %d", statFish);
    uiText(UI_RIGHT, 302, 11, 0.40f, uiCol(UIC_GOLD), "Drip %d", statDrip);
}

static void drawFishLog(void) {
    bool drip = fishLogPage == 1;
    uiSetTheme(curCave);
    uiRock(0, 0, 320, 240);
    {   // page tabs (touch them, or L / R)
        static const int IC[2] = { UI_IC_FISH, UI_IC_CHAIN };
        char a[24], b[24];
        const char* names[2] = { a, b };
        snprintf(a, sizeof a, "Fish Log %d/%d", fishSpecies(), NUM_FISH);
        snprintf(b, sizeof b, "Drip Log %d/%d", dripSpecies(), NUM_FISH);
        uiTabs(4, 0, 312, names, IC, 2, fishLogPage);
    }
    for (int w = 1; w < NUM_CAVES; w++) {                    // each world's own three: its name, how far, what's in it
        int x, y, i0 = FISH_CLASSICS + (w - 1) * FISH_PER_WORLD, got = 0;
        fishCell(i0, &x, &y);
        for (int i = i0; i < i0 + FISH_PER_WORLD; i++) if ((drip ? dripCaught : fishCaught)[i] > 0) got++;
        bool here = w == curCave, paid = (fishRewards & FL_WPOOL[w]) != 0;
        float nw = uiText(UI_LEFT, x + 2, y - 12, 0.33f, brewColor(w), "%.*s", (int)strcspn(CAVES[w].name, " "), CAVES[w].name);
        if (here) uiText(UI_LEFT, x + 7 + nw, y - 12, 0.33f, uiCol(UIC_TEXT), "(here)");
        if (drip) uiText(UI_RIGHT, x + 149, y - 12, 0.33f, uiCol(UIC_DIM), "%d/%d", got, FISH_PER_WORLD);
        else {
            float sw = uiText(UI_RIGHT, x + 149, y - 12, 0.33f, paid ? uiCol(UIC_GOOD) : purple(), "+%d", WPOOL_SHARDS);
            drawShard(x + 143 - sw, y - 6, 0.9f, 255);
            uiText(UI_RIGHT, x + 135 - sw, y - 12, 0.33f, paid ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), "%d/%d", got, FISH_PER_WORLD);
        }
    }
    for (int i = 0; i < NUM_FISH; i++) {
        int x, y, n = drip ? dripCaught[i] : fishCaught[i];
        fishCell(i, &x, &y);
        bool sel = i == fishLogSel, now = fishCanBite(i) && (FISH[i].world < 0 || FISH[i].world == curCave);
        if (sel || n > 0) uiRow(x, y, FL_CELL_W, FL_CELL_H, sel);
        else              uiWell(x, y, FL_CELL_W, FL_CELL_H);
        if (sel) uiGlow(x + 24, y + 14, 22, uiCol(UIC_GLOW), 0.5f);
        drawFishPic(i, x + 5, y + 1 + (sel ? floorf(sinf(uiFrame() * 0.1f) * 1.5f) : 0), 1, false, drip, n <= 0);
        if (n > 0) uiText(UI_RIGHT, x + FL_CELL_W - 3, y + FL_CELL_H - 12, 0.33f, FISH[i].rare ? uiCol(UIC_GOLD) : uiCol(UIC_TEXT), "%d", n);
        if (now) { rect(x + 3, y + 3, 5, 5, 16, 40, 20, 255); rect(x + 4, y + 4, 3, 3, 120, 240, 130, 255); }   // green light: it can bite right now
    }

    // the selected fish (its name is on the top screen)
    const FishInfo* f = &FISH[fishLogSel];
    static const char* const when[4] = { "Bites any time", "Only bites at night", "Only bites in a Gold Rush", "Only bites in a Meteor Shower" };
    int got = drip ? dripCaught[fishLogSel] : fishCaught[fishLogSel];
    char d[96], cnd[96];
    if (f->cond == FC_HOME) snprintf(cnd, sizeof cnd, "%s, at night or in %s %s", CAVES[f->world].name, strchr("AEIOU", wxEventName(WX_WORLD[f->world])[0]) ? "an" : "a", wxEventName(WX_WORLD[f->world]));
    else if (f->world >= 0) snprintf(cnd, sizeof cnd, "Only lives in %s", CAVES[f->world].name);
    else                    snprintf(cnd, sizeof cnd, "%s", when[f->cond]);
    if (got <= 0 && drip)               snprintf(d, sizeof d, "Not caught yet: about 1 in %d of its bites", 100 / DRIP_PCT);
    else if (got <= 0)                  snprintf(d, sizeof d, "Not caught yet");
    else if (f->special == FSP_RECIPES) snprintf(d, sizeof d, drip ? "Brings 2 Double + 2 Triple potions" : "Brings a Double + a Triple potion");
    else if (f->special == FSP_TRIPLE)  snprintf(d, sizeof d, drip ? "Brings %d Triple potions" : "Brings a Triple potion", DRIP_ORE_MULT);
    else if (f->special == FSP_BREW)    snprintf(d, sizeof d, "Brings %s%s", drip ? "2x " : "", RECIPES[brewPotionOf(f->world)].name);
    else if (f->special == FSP_CASH)    snprintf(d, sizeof d, drip ? "Coughs up %dx the gold coins" : "Coughs up gold coins", DRIP_ORE_MULT);
    else if (f->ore2 >= 0) snprintf(d, sizeof d, "Brings %s%s + %s", drip ? "3x " : "", BLOCKS[f->ore1].name, BLOCKS[f->ore2].name);
    else                   snprintf(d, sizeof d, "Brings %s%s", drip ? "3x " : "", BLOCKS[f->ore1].name);
    uiWell(4, 174, 312, 42);
    uiTextFit(UI_LEFT, 10, 175, 0.40f, 300, f->rare ? uiCol(UIC_GOLD) : uiCol(UIC_TITLE), "%s%s", cnd, f->rare ? " (rare)" : "");
    uiTextFit(UI_LEFT, 10, 188, 0.40f, 300, got > 0 ? uiCol(UIC_TEXT) : uiCol(UIC_DIM), "%s", d);

    // milestone rewards
    {
        static const u8 BIT[2][3] = { { FL_LURE, FL_POTION, FL_ANGLER }, { DL_LURE, DL_CAP, DL_LORD } };
        char m[3][32];
        int have = drip ? dripRewards : fishRewards;
        if (!drip) {
            snprintf(m[0], sizeof m[0], "%d: Golden Lure", FL_LURE_AT); snprintf(m[1], sizeof m[1], "%d: x5 Money Potion", FL_POTION_AT);
            snprintf(m[2], sizeof m[2], "%d: Master Angler +%d%%", NUM_FISH, ANGLER_VALUE_PCT);
        } else {
            snprintf(m[0], sizeof m[0], "%d: 2 Golden Lures", DL_LURE_AT); snprintf(m[1], sizeof m[1], "%d: Drip Cap", DL_CAP_AT);
            snprintf(m[2], sizeof m[2], "%d: Drip Lord +%d%%", NUM_FISH, DRIP_VALUE_PCT);
        }
        float x = 10;
        for (int k = 0; k < 3; k++) x += uiText(UI_LEFT, x, 202, 0.33f, have & BIT[drip][k] ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), "%s", m[k]) + 9;
    }
    uiHint(160, 220, UI_CENTER, "{DPAD} Pick   {L}{R} Fish or Drip Log   {B} Back");
}
// Top screen, over the 3D showcase: which fish it is
static void drawFishLogTop(void) {
    bool drip = fishLogPage == 1;
    int i = fishLogSel, n = drip ? dripCaught[i] : fishCaught[i];
    char nm[48];
    if (n > 0) snprintf(nm, sizeof nm, "%s", drip ? dripName(i) : FISH[i].name);
    else       snprintf(nm, sizeof nm, "%s", drip && fishCaught[i] > 0 ? dripName(i) : "???");
    uiSetTheme(curCave);
    float w = uiTitleWidth(0, nm) + 40;
    if (w < 170) w = 170;
    uiPlate(200 - w / 2, 184, w, 48, 1);
    uiTitleCol(UI_CENTER, 200, 185, 0, n <= 0 ? uiCol(UIC_OFF) : drip ? rainbow(0) : FISH[i].rare ? uiCol(UIC_GOLD) : uiCol(UIC_TITLE), nm);
    if (n > 0) uiText(UI_CENTER, 200, 212, 0.42f, uiCol(UIC_DIM), "Caught %d", n);
    else       uiText(UI_CENTER, 200, 212, 0.42f, uiCol(UIC_DIM), "Still out there somewhere");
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
    drawTownWeather(wxNow(), frameCount, wxStrength());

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
    else if (nearPortal()) { hint = "A: Choose a world"; hintCol = white(); }
    else if (nearDoor())   { hint = "A: Enter the Rebirth Room"; hintCol = purple(); }
    else if (nearBoard())    { hint = "A: Read the Stats Board"; hintCol = white(); }
    else if (nearTrophies()) { hint = "A: Hall of Fame    Y: Arrange the Trophy Walk"; hintCol = gold(); }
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

// Boss floors on the top screen: the boss's name, its health bar and the clock,
// and the "TIME'S UP!" banner when it beat the clock
static bool bossHudShown(void) { return bossActive && (bossClockOn || c3InCave()) && bossTimeUpFx == 0; }
// Returns the y under it (y = the first free line under the money when there's no boss)
static float drawBossHud3(float y) {
    if (bossTimeUpFx > 0) {                                           // drops in, waits, lifts out
        float in = bossTimeUpFx > 150 ? uiEase(170 - bossTimeUpFx, 20) : bossTimeUpFx < 16 ? uiEase(bossTimeUpFx, 16) : 1.0f, py = floorf(84 - (1 - in) * 180);
        uiGlow(200, py + 38, 170, C2D_Color32(255, 50, 40, 255), 0.4f * in);
        uiPanel(46, py, 308, 78);
        uiIcon(UI_IC_CLOCK, 62, py + 18, 2.0f, 1.0f);
        uiTitleCol(UI_CENTER, 216, py + 7, 1, C2D_Color32(255, 104, 84, 255), "TIME'S UP!");
        uiText(UI_CENTER, 200, py + 51, 0.42f, uiCol(UIC_TEXT), "Back to floor %d. Ring the Boss Gong to try again", bossBackFloor - 1);
        return y;
    }
    if (!bossHudShown()) return y;
    // the world's signature mechanic: what to do right now (bossmech.c)
    char ml[80];
    int mk = bmStatus(ml, sizeof ml);
    if (!bossClockOn) snprintf(ml, sizeof ml, "%s: %s", bmName(bmMechOf(curCave)), bmHint(bmMechOf(curCave)));
    u32 mc = mk == 1 && bossClockOn ? ((frameCount / 8) % 2 ? gold() : white())
           : mk == 2 && bossClockOn ? C2D_Color32(170, 200, 255, 255) : C2D_Color32(255, 214, 186, 255);
    int secs = (bossClock + 59) / 60;
    y = hudDrawBoss(bossType, BLOCKS[bossType].name, bossMaxHp > 0 ? (float)((double)bossHp / (double)bossMaxHp) : 0.0f, secs, bossClockOn, secs <= BOSS_WARN_SECS, ml, mc);
    if (bossBait > 0) {                                               // Boss Bait: this one pays extra
        uiPlate(328, 50, 66, 21, 1);
        drawItemPic(IT_BAIT, 332, 50, 1, false);
        uiText(UI_LEFT, 353, 52, 0.42f, uiCol(UIC_GOLD), "+50%%");
    }
    return y;
}

static void drawTrophyTop(void);
static void drawAltar(void);
static void drawModIcon(int m, float x, float y, float s, u8 a);
static void drawModPips(float x, float y, int lvl, const unsigned char c[3]);
static float drawWrapped(float x, float y, float w, float sc, u32 col, const char* text);
#include "progress_menus.h"            // Worlds, Stats Board, Trophy Hall, Wardrobe, the Rebirth Room's panels
static const signed char WX_ICON[] = {
    [TOWNWX_NONE] = UI_IC_NONE, [TOWNWX_GOLDRUSH] = UI_IC_COIN, [TOWNWX_METEORS] = UI_IC_METEOR, [TOWNWX_EMBER] = UI_IC_FLAME, [TOWNWX_AURORA] = UI_IC_AURORA,
    [TOWNWX_SPORE] = UI_IC_SPORE, [TOWNWX_STARFALL] = UI_IC_STARFALL, [TOWNWX_MARKET] = UI_IC_TENT,
};
// What drifts round a key you just won, by world: glints of gold, embers, snow, spores, stars
static const u8 KEY_GLOW[NUM_CAVES][3] = { { 255, 196, 70 }, { 255, 96, 40 }, { 120, 214, 255 }, { 130, 240, 150 }, { 176, 140, 255 } };
static void drawKeyMotes(int world, float cx, float cy, int age, float a) {
    const u8* q = KEY_GLOW[world];
    for (int i = 0; i < 12; i++) {
        float t = fmodf(age + i * 23.7f, 90) / 90, side = (i * 37 % 100 - 50) * 1.0f, x = cx + side, y;
        switch (world) {
        case 1:  x += sinf(t * 6 + i) * 3; y = cy + 28 - t * 58; break;                    // up
        case 2:  x += sinf(t * 4 + i) * 6; y = cy - 32 + t * 60; break;                    // down
        case 3:  x += sinf(t * 5 + i * 2) * 7; y = cy + 20 - t * 40; break;
        default: y = cy + (i * 53 % 60 - 30); break;                                       // twinkle where they are
        }
        float k = sinf(t * 3.1416f) * a;
        u8 al = (u8)(230 * k);
        x = floorf(x); y = floorf(y);
        if (world == 0 || world == 4) {                                                    // a four-pointed glint
            int r = k > 0.7f ? 2 : k > 0.35f ? 1 : 0;
            rect(x - r, y, 2 * r + 1, 1, q[0], q[1], q[2], al); rect(x, y - r, 1, 2 * r + 1, q[0], q[1], q[2], al);
            rect(x, y, 1, 1, 255, 255, 255, al);
        } else {
            rect(x, y, 2, 2, q[0], q[1], q[2], al);
            rect(x, y, 1, 1, 255, 255, 240, al);
        }
    }
}
static void drawKeyBanner(void) {            // a world key: drops in, bobs, lifts out
    int age = 360 - keyBanner, w = keyBannerWorld;
    if (w < 0 || w >= NUM_CAVES) return;
    float in = age < 20 ? uiEase(age, 20) : keyBanner < 16 ? uiEase(keyBanner, 16) : 1.0f, y = floorf(82 - (1 - in) * 180);
    u32 glow = C2D_Color32(KEY_GLOW[w][0], KEY_GLOW[w][1], KEY_GLOW[w][2], 255);
    uiGlow(200, y + 42, 190, glow, 0.35f * in);
    uiPanel(38, y, 324, 84);
    uiGlow(103, y + 42, 52, glow, 0.6f + 0.12f * sinf(age * 0.07f));
    drawKeyMotes(w, 103, y + 42, age, in);
    drawKeyPic(w, KEYPIC_HERO, 58, y + 15 + floorf(sinf(age * 0.08f) * 2 + 0.5f), false);
    uiTitle(UI_LEFT, 160, y + 12, 0, KEY_NAMES[w]);
    uiText(UI_LEFT, 160, y + 39, 0.42f, uiCol(UIC_TEXT), "Bring it to the Rebirth Room:");
    uiText(UI_LEFT, 160, y + 54, 0.42f, uiCol(UIC_TEXT), "it opens the way to a rebirth.");
}
static void drawTownHud(void) {
    if (drawProgressTop()) return;                     // a whole screen of its own
    uiSetTheme(curCave);                               // plaques in the world's own look (hud.c)
    bool playing = menu == MENU_NONE;
    if (playing && invOpen) drawInventoryPopup();
    else if (menu != MENU_SHOP && menu != MENU_QUEST && !townMenuOpen()) {   // (those fill the screen: no plaques peeking out behind them)
        float left = 4, mid = 31;                      // the next free line on the left, and under the money
        // Floor and world name live on the bottom screen; the top-left corner holds weather events
        if (wxNow() != TOWNWX_NONE) {
            u32 col;
            const char* tag = wxTag(wxNow(), &col);
            hudDrawTimer(4, left, 128, WX_ICON[wxNow()], wxEventName(wxNow()), col, tag, wxFrames / 60, wxTotal > 0 ? (float)wxFrames / wxTotal : 0);
            left += 39;
        }
        for (int k = 0; k < NUM_PKINDS; k++) {         // the potions you drank
            if (potFrames[k] <= 0) continue;
            int secs = potFrames[k] / 60;
            float w = 34 + fontWidth(KIND_LABELS[k], 0.36f);
            uiPlate(4, left, w < 70 ? 70 : w, 25, 1);
            drawPotionPic(potionPic(k, potMult[k]), 7, left + 2, 1, false);
            uiText(UI_LEFT, 27, left, 0.36f, uiCol(UIC_TEXT), "%s", KIND_LABELS[k]);
            float mw = uiText(UI_LEFT, 27, left + 11, 0.40f, uiCol(UIC_GOLD), "x%d", potMult[k]);
            uiText(UI_LEFT, 33 + mw, left + 11, 0.40f, secs < 10 && frameCount / 15 % 2 ? uiCol(UIC_BAD) : uiCol(UIC_DIM), "%d:%02d", secs / 60, secs % 60);
            left += 27;
        }
        hudDrawMoney();
        bool full = backpackCount() >= backpackCap();
        float right = bossActive || full ? 314 : hudNotesRight(200);    // the button hints step aside for whatever reaches over to them
        hudDrawBag(backpackCount(), backpackCap(), playing, upgradeLevel[UP_CART] > 0 ? cartOn : -1, right);
        mid = drawBossHud3(mid);                       // boss floors: name, health bar, the clock
        if (playing && full) mid = hudDrawAlert(mid, UI_IC_BAG, C2D_Color32(255, 190, 110, 255), "Bag full! Sell at the Marketplace");
        if (playing) {
            if (gSettings.showPops) hudDrawGot(396, 50);
            hudDrawNotes(200, mid, 3);
            if (noticeTimer > 0) hudDrawAlert(190, UI_IC_STAR, purple(), "Rebirth is unlocked! Visit the Rebirth portal");
        }
        if (keyBanner > 0) drawKeyBanner();
    }

    if (menu == MENU_SHOP)   drawShop();
    if (menu == MENU_PETS)   drawPetMenu();
    if (menu == MENU_FORGE)  drawToolWallTop();
    if (menu == MENU_GEMS)   drawGemTop();
    if (menu == MENU_TALK)   npcuiDraw();
    if (menu == MENU_ALCH)   drawAlchemy();
    if (menu == MENU_SELL)   drawSellMenu();
    if (menu == MENU_TROPHY) drawTrophyTop();
    if (menu == MENU_QUEST)  drawQuests();
    if (menu == MENU_MERCHANT) drawMerchantMenu();   // (fishing + Fish Log are on the bottom screen: 3D fishing is on top)
    if (menu == MENU_FISHLOG)  drawFishLogTop();

    if (!playing || invOpen) hudDrawNotes(200, 3, 1);  // over a menu: just the newest card
    if ((playing && !invOpen) || menu == MENU_FISH) hudDrawChat(noticeTimer > 0 ? 186 : 212);   // above the button hints
    else hudDrawChatTop(200, 3);
}

static void drawFx(float cx, float cy);
static void drawRoomTop(void) {
    drawRebirthRoomTop(frameCount);         // wall, floor, pillars, star braziers, torches, rune circle (scenery.c)

    int was = uiTheme(), next = moneyPct() * REBIRTH_MONEY_PCT / 100;
    uiSetTheme(UI_CELESTIAL);
    char costText[24];
    snprintf(costText, sizeof costText, "%s", moneyStr(rebirthCost()));
    uiPanel(80, 22, 240, 92);
    uiTextFit(UI_CENTER, 200, 40, 0.46f, 210, uiCol(money >= rebirthCost() ? UIC_GOOD : UIC_BAD), "$%s of $%s", moneyStr(money), costText);
    drawWorldKey(100, 62, 1.5f, rebirthKeyWorld(), !hasRebirthKey());
    uiText(UI_LEFT, 132, 60, 0.42f, uiCol(hasRebirthKey() ? UIC_GOOD : UIC_BAD), "%s %s", KEY_NAMES[rebirthKeyWorld()], hasRebirthKey() ? "(got it)" : "(needed)");
    uiTextFit(UI_CENTER, 200, 80, 0.4f, 210, uiCol(UIC_DIM), "Next: Click damage x%d, Ore value x%d.%02d", damageMult() * REBIRTH_DMG_MULT, next / 100, next % 100);
    uiSign(200, 2, "Rebirth Room", UI_IC_REBORN);
    uiSetTheme(was);
}

// ===================================================================
//  3D top screen: sky, world, then names, the crosshair and the HUD
// ===================================================================
static void fishHook3(int stage, const C3D_Mtx* proj, const C3D_Mtx* view) {
    if (!fishView3 && !mateFish3) return;
    if (stage == 0) fish3dDrawUnder(proj, view, &fishV3);
    else            fish3dDrawOver(proj, view, &fishV3);
}

static void outline(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a) {
    rect(x, y, w, 1, r, g, b, a);
    rect(x, y + h - 1, w, 1, r, g, b, a);
    rect(x, y + 1, 1, h - 2, r, g, b, a);
    rect(x + w - 1, y + 1, 1, h - 2, r, g, b, a);
}

static u32 spotColor3(int sp) {
    if (sp == SPOT_PORTAL) return C2D_Color32(255, 130, 110, 255);
    if (sp == SPOT_TEMPLE || sp == SPOT_MERCHANT) return purple();
    if (sp == SPOT_QUEST && anyQuestReady()) return gold();
    if (sp == SPOT_FISH) return C2D_Color32(140, 200, 255, 255);
    if (sp == SPOT_COOP) return C2D_Color32(140, 230, 255, 255);
    if (sp == SPOT_TROPHY || sp == SPOT_WARDROBE || sp == SPOT_SHOPKEEP || sp == SPOT_TOOLWALL) return gold();
    if (sp == SPOT_GEMS) return C2D_Color32(150, 232, 255, 255);
    if (sp == SPOT_PETS) return C2D_Color32(255, 190, 150, 255);
    return white();
}

// What A / X / Y do right here (the same hints as the 2D town, plus the cave)
static void hint3d(char* out, size_t n) {
    if (nearSeller())      snprintf(out, n, "{A}Sell everything   {Y}Choose what to sell");
    else if (nearShop())   snprintf(out, n, "{A}Go into the Shop");
    else if (spot3 == SPOT_SHOPKEEP) snprintf(out, n, keeperIntroSeen() ? "{A}Shop with %s" : "{A}Talk to %s", places3dNpcName(NPC_BARNABY));
    else if (spot3 == SPOT_SHOPDOOR) snprintf(out, n, "{A}Leave the Shop");
    else if (spot3 == SPOT_TOOLWALL) snprintf(out, n, "{A}Look at the %s", PICKS[pickWorldFirst(curCave)].drill ? "drills" : "pickaxes");
    else if (spot3 == SPOT_WARDROBE) snprintf(out, n, "{A}Change your look");
    else if (spot3 == SPOT_PETS)     snprintf(out, n, petIntroSeen ? "{A}See Willow's pets" : "{A}Talk to Willow");
    else if (nearAlch())   snprintf(out, n, "{A}Alchemist");
    else if (spot3 == SPOT_GEMS) snprintf(out, n, gemIntroSeen ? "{A}Cut gems" : "{A}Talk to Opal");
    else if (nearPortal()) snprintf(out, n, "{A}Choose a world");
    else if (nearDoor())   snprintf(out, n, "{A}Enter the Rebirth Room");
    else if (nearBoard())    snprintf(out, n, "{A}Ore collection + more stats");
    else if (nearTrophies()) snprintf(out, n, "{A}Hall of Fame   {Y}Arrange the Trophy Walk");
    else if (nearQuestBoard()) snprintf(out, n, anyQuestReady() ? "{A}Claim your quest reward!" : "{A}Open the Quest Board");
    else if (nearFishSpot()) snprintf(out, n, "{A}Fish   {Y}Fish Log");
    else if (nearMerchant()) snprintf(out, n, merchantHere() ? "{A}See the merchant's wares" : "A traveling merchant camps here on some nights");
    else if (c3p.riding)     snprintf(out, n, cart3dAboard() ? "Riding the rails..." : "Here comes your cart...");
    else if (c3Room() == ROOM_SHOP) snprintf(out, n, "Walk up to the counter to shop   {B}at the door: leave");
    else if (c3InCave()) {
        int deep = (int)c3DistToTown();
        float face = -c3FloorFrontZ(&g3);
        if (nearGong3()) {                             // the Boss Gong (a boss knocked you back)
            if (coopBossVoteLocal()) snprintf(out, n, "Waiting for %s to ring the gong too", coopNames(COOP_NAMES_NOT_GONG));
            else if (coopBossVotePartner()) snprintf(out, n, "{A}Ring the gong too - %s rang it!", coopNames(COOP_NAMES_GONG));
            else snprintf(out, n, "{A}Ring the Boss Gong - fight the floor %d boss again", bossBackFloor);
           
        }
        else if (floorCleared && bossRetryReady()) snprintf(out, n, "{A}Dig floor %d again    Ready? Ring the Boss Gong", floorNum);
        else if (floorCleared)   snprintf(out, n, "Floor cleared! Digging down...");
        else if (bossActive && !bossClockOn && !atDigFace3()) snprintf(out, n, "BOSS FLOOR! The clock starts when you reach the boss");
        else if (aim3Cx >= 0)    snprintf(out, n, holdInterval() > 0 ? "{A}{ZR}Mine (hold to mine fast)    %d m deep" : "{A}{ZR}Mine    %d m deep", deep);
        else if (!atDigFace3())  snprintf(out, n, "Floor %d is %d m further in%s", floorNum, (int)(face - c3DistToTown()), c3CanRide(&g3) ? "   {X}Ride the cart" : "");
        else                     snprintf(out, n, "Aim at a block to mine it    %d m deep%s", deep, c3CanRide(&g3) ? "   {X}Cart" : "");
    }
    else if (c3CanRide(&g3)) snprintf(out, n, "{X}Ride the Mine Cart down to the dig");   // on its rails by the cave mouth
    else snprintf(out, n, "{STICK}Walk   {DPAD}Look   {B}Jump   {START}Menu");
}

// Fresh save: until Barnaby's one-time intro is seen, the top screen says where to go and an
// arrow points at the Shop (bobbing over it when it's in view, at the screen edge when it's not).
static void arrowDown3(float x, float y, u8 a) {          // tip at (x, y)
    for (int i = 0; i < 9; i++) {
        float w = 2 + i * 2;
        rect(x - w / 2 - 1, y - i * 1.5f - 2.5f, w + 2, 2.5f, 40, 26, 16, a);      // dark rim
        rect(x - w / 2, y - i * 1.5f - 2, w, 1.5f, 255, 210, 90, a);
    }
    rect(x - 4, y - 24, 8, 11, 40, 26, 16, a);
    rect(x - 3, y - 23, 6, 10, 255, 210, 90, a);
}
static void arrowSide3(float x, float y, int dir, u8 a) {  // tip at (x, y), dir -1 = points left
    for (int i = 0; i < 9; i++) {
        float h = 2 + i * 2;
        float cx = x - dir * (i * 1.5f + 2);
        rect(cx - 1.25f, y - h / 2 - 1, 2.5f, h + 2, 40, 26, 16, a);
        rect(cx - 0.75f, y - h / 2, 1.5f, h, 255, 210, 90, a);
    }
    float bx = dir < 0 ? x + 13 : x - 24;
    rect(bx, y - 4, 11, 8, 40, 26, 16, a);
    rect(bx + 1, y - 3, 10, 6, 255, 210, 90, a);
}
static void drawShopGuide3(float iod) {
    if (shopIntroSeen || menu != MENU_NONE || fishView3 || c3InCave() || c3Room() != ROOM_NONE) return;
    float p[3], sx, sy;
    c3SpotLabel(SPOT_SHOP, p);
    float bob = sinf(frameCount * 0.12f) * 4.0f;
    u8 a = 240;
    const char* msg = "New here? Head to the Shop - Barnaby will show you the ropes!";
    float sc = 0.46f;
    while (sc > 0.3f && fontWidthInk(msg, sc) + 16 > 392) sc -= 0.02f;   // always fits the screen
    float w = fontWidthInk(msg, sc) + 16, by = 194;                      // just above the hint line
    rect(200 - w / 2 - 2, by - 2, w + 4, 22, 40, 26, 16, 225);          // same parchment as the NPC bubbles
    rect(200 - w / 2, by, w, 18, 250, 240, 214, 235);
    rect(200 - w / 2, by, w, 1, 205, 160, 80, 235);
    rect(200 - w / 2, by + 17, w, 1, 205, 160, 80, 235);
    fontDrawInk(msg, 200 - fontWidthInk(msg, sc) / 2, by + 1, sc, C2D_Color32(46, 28, 16, 255));
    if (spot3 == SPOT_SHOP) return;                                  // already at the door ("A: Go into the Shop")
    if (gfx3dProjectEye(&cam3, p, iod, &sx, &sy) && sx > 16 && sx < 384 && sy > 60 && sy < 186) {
        arrowDown3(sx, sy - 18 + bob, a);                            // over the Shop's name
        return;
    }
    // off screen or behind you: which side to turn to (camera space x, like gfx3dProjectEye)
    float dx = p[0] - cam3.eye[0], dz = p[2] - cam3.eye[2];
    float x1 = cosf(-cam3.yaw) * dx + sinf(-cam3.yaw) * dz;
    int dir = x1 >= 0 ? 1 : -1;
    float ax = dir > 0 ? 392 + bob * 0.5f : 8 - bob * 0.5f;
    arrowSide3(ax, 120, dir, a);
    drawTextf(dir > 0 ? AL_RIGHT : AL_LEFT, dir > 0 ? 364 : 36, 113, 0.42f, gold(), "SHOP");
}

static void drawWorldOverlay3(float iod) {
    uiSetTheme(curCave);
    bool outside = cam3.caveAmount < 0.9f;
    bool inShop = c3Room() == ROOM_SHOP;

    // names over the buildings near you (in the Shop: Barnaby and the door)
    if ((outside || inShop) && !fishView3 && !g3.hideYou && gSettings.showNames) {
        for (int sp = SPOT_MARKET; sp < NUM_SPOTS_ALL; sp++) {
            if (sp == SPOT_CART) continue;
            if (sp == SPOT_COOP) continue;                         // the Co-op Camp is gone (co-op is on the title menu)
            if ((sp == SPOT_SHOPKEEP || sp == SPOT_SHOPDOOR || sp == SPOT_TOOLWALL) != inShop) continue;
            if (sp == SPOT_TOOLWALL && spot3 != sp) continue;      // (the rack has its own sign: named only up close)
            if (sp == SPOT_PORTAL && !cavesPortalOpen()) continue;
            if (sp == SPOT_TEMPLE && !rebirthUnlocked) continue;
            if (sp == SPOT_MERCHANT && !merchantHere()) continue;
            float p[3];
            c3SpotLabel(sp, p);
            float dx = p[0] - c3p.x, dz = p[2] - c3p.z;
            float d2 = dx * dx + dz * dz;
            if (d2 > 22.0f * 22.0f) continue;
            float sx, sy;
            if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) continue;
            float sc = d2 < 64.0f ? 0.5f : d2 < 196.0f ? 0.42f : 0.36f;
            const char* name = sp == SPOT_QUEST && anyQuestReady() ? "QUEST BOARD!" : c3SpotName(sp);
            if (spot3 == sp) {                                     // the one you're at: on a plaque
                float w = fontWidth(name, sc) + 20;
                uiPlate(sx - w / 2, sy - 11, w, 22, 1);
                drawTextf(AL_CENTER, sx, sy - 9, sc, uiCol(UIC_TITLE), "%s", name);
            } else drawTextf(AL_CENTER, sx, sy - 8, sc, spotColor3(sp), "%s", name);
        }
    }

    // NPC speech bubbles (Barnaby, Willow)
    for (int who = 0; who < NUM_NPCS && !fishView3; who++) {
        float p[3]; const char* text; int age;
        if (menu == MENU_TALK || !places3dBubble(who, p, &text, &age) || age > 180) continue;
        float sx, sy;
        if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) continue;
        int a = age < 150 ? 235 : 235 - (age - 150) * 7;
        // same parchment, wood frame, brass trim and ink letters as the npcui.c dialogue box
        float w = fontWidthInk(text, 0.46f) + 14;
        rect(sx - w / 2 - 2, sy - 26, w + 4, 24, 40, 26, 16, a);
        rect(sx - w / 2, sy - 24, w, 20, 250, 240, 214, a);
        rect(sx - w / 2, sy - 24, w, 1, 205, 160, 80, a);
        rect(sx - w / 2, sy - 5, w, 1, 205, 160, 80, a);
        rect(sx - 3, sy - 4, 6, 3, 250, 240, 214, a);
        rect(sx - 1, sy - 1, 2, 2, 250, 240, 214, a);
        fontDrawInk(text, sx - fontWidthInk(text, 0.46f) / 2, sy - 22, 0.46f, C2D_Color32(46, 28, 16, a));
    }

    // your ore hops out of the broken block and flies to the Bag
    for (int i = 0; i < POP3_MAX && gSettings.showPops && !invOpen; i++) {
        float sx, sy;
        if (pop3[i].age < HUD_FLY && gfx3dProjectEye(&cam3, pop3[i].p, iod, &sx, &sy)) hudDrawFly(pop3[i].ore, pop3[i].n, sx, sy, pop3[i].age);
    }

    // co-op teammates: name (in their tag color), quick-chat bubble
    for (int m = 0; m < C3_MATES; m++) {
        if (!g3.mate[m].on) continue;
        float p[3] = { g3.mate[m].x, 2.25f + g3.mate[m].y + (g3.mate[m].riding ? 0.4f : 0.0f), g3.mate[m].z };
        float sx, sy;
        if (gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) {
            drawTextf(AL_CENTER, sx, sy - 10, 0.38f, coopMateColor(m), "%s", coopMateName(m));
            const char* text; int age;
            if (coopMateEmote(m, &text, &age) && age < 150) {
                float w = fontWidthInk(text, 0.45f) + 12;
                rect(sx - w / 2, sy - 34, w, 20, 250, 248, 235, 235);
                rect(sx - 3, sy - 14, 6, 4, 250, 248, 235, 235);
                drawTextf(AL_CENTER, sx, sy - 32, 0.45f, C2D_Color32(40, 30, 20, 255), "%s", text);
            }
        }
    }
    if (coopActive())
        for (int i = 0; i < COOP_PING_MAX; i++) {
            int cx, cy, kind, age; bool mine;
            if (!coopPingGet(i, &cx, &cy, &kind, &age, &mine) || cx < 0) continue;
            float p[3];
            c3CellCenter(&g3, cx, cy, p);
            p[1] += 0.9f + 0.1f * sinf(frameCount * 0.15f);
            float sx, sy;
            if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) continue;
            u32 col = kind == PING_HELP ? C2D_Color32(255, 120, 100, 255) : C2D_Color32(120, 230, 255, 255);
            drawTextf(AL_CENTER, sx, sy - 10, 0.6f, col, kind == PING_HELP ? "!" : "v");
            drawTextf(AL_CENTER, sx, sy - 24, 0.32f, col, "%s", mine ? "you" : coopPingFrom(i));
        }
    if (coopActive())                                      // Tandem Strike: a gold x2 on the block you both hit
        for (int y = 0; y < floorRows(); y++)
            for (int x = 0; x < COLS; x++) {
                int f = coopTandemFlash(x, y);
                float p[3], sx, sy;
                if (f <= 0) continue;
                c3CellCenter(&g3, x, y, p);
                p[1] += 0.4f + (24 - f) * 0.02f;
                if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) continue;
                drawTextf(AL_CENTER, sx, sy - 10, 0.5f, C2D_Color32(255, 230, 120, f * 16 > 255 ? 255 : f * 16), "x2");
            }

    // the Boss Gong: its name floats over it while it waits to be rung
    if (g3.bossGong && !fishView3 && !g3.hideYou && gSettings.showNames && menu == MENU_NONE) {
        float gx, gz;
        if (boss3dGongPos(&g3, &gx, &gz)) {
            float dx = gx - c3p.x, dz = gz - c3p.z;
            float p[3] = { gx + 0.1f, 2.7f, gz }, sx, sy;
            if (dx * dx + dz * dz < 14.0f * 14.0f && gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) {
                bool here = nearGong3();
                drawTextf(AL_CENTER, sx, sy - 10, here ? 0.5f : 0.42f, C2D_Color32(255, 170, 90, 255), "BOSS GONG");
                if (here && coopBossVoteLocal()) drawTextf(AL_CENTER, sx, sy + 6, 0.38f, white(), "Waiting for %s", coopNames(COOP_NAMES_NOT_GONG));
                else if (here) uiHint(sx, sy + 6, UI_CENTER, "{A}Ring it");
            }
        }
    }

    // crosshair, at the depth of the block you aim at
    if (c3InCave() && !floorCleared && !fishView3 && !c3p.riding && menu == MENU_NONE && gSettings.crosshair) {
        float fx = -sinf(cam3.yaw) * cosf(cam3.pitch), fy = sinf(cam3.pitch), fz = -cosf(cam3.yaw) * cosf(cam3.pitch);
        float d = aim3Cx >= 0 ? aim3Dist : 4.0f;
        float p[3] = { cam3.eye[0] + fx * d, cam3.eye[1] + fy * d, cam3.eye[2] + fz * d };
        float sx = 200, sy = 120;
        gfx3dProjectEye(&cam3, p, iod, &sx, &sy);
        settingsDrawCrosshair(sx, sy, 1, aim3Cx >= 0);
    }

    // a new floor's name as you walk into it
    if (banner3Timer > 0 && menu == MENU_NONE && !invOpen && !(bossActive && banner3Floor == floorNum)) {   // (boss floors: the boss HUD says it)
        float in = uiEase(120 - banner3Timer, 18), a = banner3Timer < 24 ? banner3Timer / 24.0f : in, half = floorf(96 * in);
        char t[24];
        snprintf(t, sizeof t, "FLOOR %d", banner3Floor);
        uiGlow(200, 102, 120, C2D_Color32(0, 0, 0, 255), 0.75f * a);
        uiTitleCol(UI_CENTER, 200, 76 - (1 - in) * 14, 1, uiFade(uiCol(UIC_TITLE), a), t);
        u32 c = uiFade(uiCol(UIC_GLOW), 0.8f * a), c0 = uiFade(c, 0);
        C2D_DrawRectangle(200 - half, 116, 0, half, 1, c0, c, c0, c);
        C2D_DrawRectangle(200, 116, 0, half, 1, c, c0, c, c0);
        uiText(UI_CENTER, 200, 119, 0.48f, uiFade(uiCol(UIC_TEXT), a), "%s", mineSectionName(mineSection(curCave, banner3Floor)));
    }

    // what you can do here
    if (menu == MENU_NONE && !invOpen && !fishView3 && gSettings.showControls) {   // Settings: Show controls
        char h[96];
        hint3d(h, sizeof h);
        hudDrawHint(216, h);
    }
}

// The 3D Rebirth Room, one eye: the room, the names over the guide and the portal, the guide's words
static void drawRoomHud3(float iod) {
    int sp = r3Spot(c3p.x, c3p.z);
    if (gSettings.showNames)
        for (int k = R3_SPOT_GUIDE; k <= R3_SPOT_ALTAR; k++) {
            float p[3], sx, sy;
            r3SpotLabel(k, p);
            if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) continue;
            bool here = sp == k && roomPrompt == PROMPT_NONE;
            const char* name = k == R3_SPOT_GUIDE ? "THE GUIDE" : k == R3_SPOT_ALTAR ? "STAR ALTAR" : "EXIT";
            drawTextf(AL_CENTER, sx, sy - 8, here ? 0.5f : 0.42f, here ? gold() : purple(), "%s", name);
            if (here) uiHint(sx, sy + 8, UI_CENTER, k == R3_SPOT_GUIDE ? "{A}Speak" : k == R3_SPOT_ALTAR ? "{A}Upgrade modifiers" : "{A}Leave");
        }
    if (roomPrompt == PROMPT_ALTAR) {                       // the Star Altar
        drawTextf(AL_CENTER, 200, 4, 0.55f, purple(), "REBIRTH ROOM");
        rect(24, 150, 352, 64, 10, 4, 20, 225);
        rect(24, 150, 352, 2, 200, 160, 80, 255);
        rect(24, 212, 352, 2, 200, 160, 80, 255);
        char e[48];
        modEffect(altarSel, modLevel[altarSel], e, sizeof e);
        drawTextf(AL_LEFT, 34, 154, 0.42f, purple(), "THE STAR ALTAR");
        drawTextf(AL_LEFT, 34, 172, 0.45f, white(), "%s, level %d: %s", modName(altarSel), modLevel[altarSel], e);
        int c = modCost(modLevel[altarSel]);
        if (c < 0) drawTextf(AL_LEFT, 34, 192, 0.4f, gold(), "At its best. Star Shards: %d       B: Close", starShards);
        else drawTextf(AL_LEFT, 34, 192, 0.4f, gold(), "Next level: %d shards (you have %d)    A: Buy   B: Close", c, starShards);
        hudDrawNotes(200, 26, 1);
        hudDrawChatTop(200, 26);
        return;
    }
    int wasTheme = uiTheme();
    uiSetTheme(UI_CELESTIAL);                               // the hall's own look, whatever world you're in
    uiSign(200, 2, "Rebirth Room", UI_IC_REBORN);
    if (roomPrompt != PROMPT_NONE || roomTalkState() == R3_TALK_WAIT) {
        drawGuideTalk();                                    // (the choice itself is on the touch screen)
    } else if (gSettings.showControls) {
        const char* h = sp == R3_SPOT_GUIDE ? "{A} Speak to the guide" : sp == R3_SPOT_DOOR ? "{A} Leave the Rebirth Room"
                      : sp == R3_SPOT_ALTAR ? "{A} The Star Altar (gift upgrades)"
                                            : "Walk up the carpet to the guide";
        uiHint(200, 218, UI_CENTER, h);
    }
    hudDrawNotes(200, 36, 3);
    if (roomPrompt != PROMPT_NONE || roomTalkState() == R3_TALK_WAIT) hudDrawChatTop(200, 36);   // (the guide's words are at the bottom)
    else hudDrawChat(212);
    uiSetTheme(wasTheme);
}

static void drawRoom3DEye(C3D_RenderTarget* t, float iod) {
    C2D_TargetClear(t, C2D_Color32(6, 3, 12, 255));
    C2D_SceneBegin(t);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);      // (citro2d would write depth and hide the 3D world)
    gfx3dDrawWorld(&cam3, iod, room3dGpuHook);
    if (fxTimer == 0) drawRoomHud3(iod);
#if DEBUG_CHEATS
    if (menu == MENU_CHEAT) drawCheatMenu();
#endif
    drawFx(200, 120);
    titleDrawFadeIn(400);
}

static void drawTop3DEye(C3D_RenderTarget* t, float iod) {
    C2D_TargetClear(t, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(t);
    if (!progressCoversTop() && !townMenuOpen()) {      // (a menu that fills the screen: nothing to see behind it)
        int was = lagPart(LAG_SKY);
        gfx3dDrawSkyEye(&cam3, frameCount, iod);
        lagPart(LAG_DRAW);
        gfx3dDrawWorld(&cam3, iod, (fishView3 || mateFish3) ? fishHook3 : NULL);
        lagPart(was);
        if (menu != MENU_WARDROBE) drawWorldOverlay3(iod);
        if (menu != MENU_WARDROBE) drawShopGuide3(iod); // fresh save: arrow to the Shop
    }
    if (roomFade > 0) rect(0, 0, 400, 240, 0, 0, 0, roomFade * 15);   // walking in / out of the Shop
    drawTownHud();
    if (coopLobbyOpen()) coopDrawLobbyTop();
#if DEBUG_CHEATS
    if (menu == MENU_CHEAT) drawCheatMenu();
#endif
    drawFx(200, 120);
    titleDrawFadeIn(400);
}

// Top screen. In town the 3D world (both eyes when the 3D slider is up);
// the Rebirth Room stays the original 2D room.
static void drawTop(C3D_RenderTarget* top, C3D_RenderTarget* topR, bool stereo) {
    if (scene == SCENE_TOWN && gfx3dReady()) {
        float iod = stereo ? osGet3DSliderState() / 3.0f * gSettings.depthPct / 100.0f : 0.0f;   // Settings: 3D depth
        drawTop3DEye(top, -iod);
        if (stereo) drawTop3DEye(topR, iod);
        return;
    }
    if (scene == SCENE_ROOM && gfx3dReady()) {             // the 3D Rebirth Room
        float iod = stereo ? osGet3DSliderState() / 3.0f * gSettings.depthPct / 100.0f : 0.0f;
        drawRoom3DEye(top, -iod);
        if (stereo) drawRoom3DEye(topR, iod);
        return;
    }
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
    drawFx(200, 120);
    titleDrawFadeIn(400);           // the game fades in after the title
}

// ===================================================================
//  Bottom screen
// ===================================================================
static void drawShard(float x, float y, float sc, u8 a);
static void drawRoomBottom(void) {
    if (!gfx3dReady()) {                    // no 3D: the original 2D room
        drawRebirthRoomBottom(frameCount);  // floor, walls, torches, dais, carpet, the guide (scenery.c)
        drawRoomPlayer(roomX, roomY, frameCount);
        if (roomPrompt == PROMPT_NONE) drawTextf(AL_CENTER, 160, 222, 0.42f, grey(), "Walk up to the guide     B: leave");
        return;
    }
    // a top-down map of the 3D room (pillars, rune circle, carpet, dais): you and your
    // teammates where you stand, each teammate in their own Wardrobe look
    drawRebirthRoomMap3d(frameCount);
    for (int m = 0; coopActive() && m < COOP_MATES; m++) {
        float px, pz, pyaw; int anim, look[4];
        if (!coopMateNearby(m) || !coopMatePose(m, &px, &pz, &pyaw, &anim, look)) continue;
        float qx = RMAP_CX + (px - R3_ORIGIN_X) * RMAP_S, qy = RMAP_DOOR_Y + (pz - R3_ORIGIN_Z) * RMAP_S;
        drawRoomMate(m, qx, qy - 4, pyaw, frameCount, look);
        drawTextf(AL_CENTER, qx, qy - 26, 0.32f, coopMateColor(m), "%s", coopMateName(m));
    }
    drawRoomPlayer(RMAP_CX + (c3p.x - R3_ORIGIN_X) * RMAP_S, RMAP_DOOR_Y + (c3p.z - R3_ORIGIN_Z) * RMAP_S - 4, frameCount);
    if (roomPrompt == PROMPT_NONE) drawRoomSides();    // what a rebirth costs and gives, either side of the hall (progress_menus.h)
}

// A small four-point star (Star Shards)
static void drawShard(float x, float y, float sc, u8 a) {
    rect(x - 1 * sc, y - 4 * sc, 2 * sc, 8 * sc, 190, 150, 255, a);
    rect(x - 4 * sc, y - 1 * sc, 8 * sc, 2 * sc, 190, 150, 255, a);
    rect(x - 1 * sc, y - 1 * sc, 2 * sc, 2 * sc, 255, 245, 255, a);
}
// Level pips: filled up to lvl
static void drawModPips(float x, float y, int lvl, const unsigned char c[3]) {
    for (int i = 0; i < MOD_MAX_LVL; i++) {
        rect(x + i * 9, y, 7, 5, 20, 12, 34, 255);
        if (i < lvl) rect(x + i * 9 + 1, y + 1, 5, 3, c[0], c[1], c[2], 255);
    }
}
// Each modifier's emblem (rebmods.c), centered on x, y at s pixels per dot. Cut into runs of one color once.
static void drawModIcon(int m, float x, float y, float s, u8 a) {
    enum { MAXR = 170 };
    static struct { u8 x, y, w, rgb[3]; } run[NUM_MODS][MAXR];
    static int n[NUM_MODS];
    if (m < 0 || m >= NUM_MODS) return;
    if (n[m] == 0)
        for (int py = 0; py < MOD_EMBLEM; py++)
            for (int px = 0; px < MOD_EMBLEM; px++) {
                unsigned char c[3];
                if (!modEmblemPixel(m, px, py, c)) continue;
                int k = n[m] - 1;
                if (px > 0 && k >= 0 && run[m][k].y == py && run[m][k].x + run[m][k].w == px && memcmp(run[m][k].rgb, c, 3) == 0) { run[m][k].w++; continue; }
                if (n[m] >= MAXR) continue;
                k = n[m]++;
                run[m][k].x = (u8)px; run[m][k].y = (u8)py; run[m][k].w = 1;
                memcpy(run[m][k].rgb, c, 3);
            }
    x = floorf(x - s * MOD_EMBLEM / 2 + 0.5f);
    y = floorf(y - s * MOD_EMBLEM / 2 + 0.5f);
    for (int i = 0; i < n[m]; i++)
        rect(x + run[m][i].x * s, y + run[m][i].y * s, run[m][i].w * s, s, run[m][i].rgb[0], run[m][i].rgb[1], run[m][i].rgb[2], a);
}
// Word-wrapped text in a box (very small helper for the modifier cards); returns the y below it
static float drawWrapped(float x, float y, float w, float sc, u32 col, const char* text) {
    char line[64]; int n = 0; const char* p = text;
    while (*p) {
        const char* e = p; while (*e && *e != ' ') e++;
        char test[64];
        snprintf(test, sizeof test, "%.*s%s%.*s", n, line, n ? " " : "", (int)(e - p), p);
        if (n && fontWidth(test, sc) > w) { line[n] = 0; drawTextf(AL_CENTER, x + w / 2, y, sc, col, "%s", line); y += 11; n = 0; continue; }
        snprintf(line, sizeof line, "%s", test); n = (int)strlen(line);
        p = *e ? e + 1 : e;
    }
    if (n) { line[n] = 0; drawTextf(AL_CENTER, x + w / 2, y, sc, col, "%s", line); y += 11; }
    return y;
}

// ===================================================================
//  The tool wall (chase #55, #56): walk up to the Shop's rack and its touch GUI opens on the
//  bottom screen, in that world's Shop look (SHOP_THEMES). Left: the world's set as cards.
//  Right: the chosen tool big, its damage, perk and what it costs (money + ores). Tap a card
//  to look, tap FORGE to buy it. D-Pad / A / B work too.
// ===================================================================
static void twPanel(void) {
    const ShopTheme* t = TH;
    int w = uiShopTheme, f = frameCount;
    rect(0, 0, 320, 240, TC(t->border), 255);
    rect(2, 2, 316, 236, TC(t->plank), 255);
    if (w == 4) {                                                    // marble veins
        for (int k = 0; k < 8; k++) for (int y = 24; y < 238; y += 2) rect(8 + k * 42 + (y - 24) / 5, y, 1, 1, TC(t->seam), 160);
    } else {
        for (int x = 2; x < 318; x += 26) rect(x, 23, 1, 215, TC(t->seam), 255);   // plank seams
    }
    rect(2, 2, 316, 20, TC(t->header), 255);                         // header
    rect(2, 22, 316, 1, TC(t->trim), 255);
    rect(2, 208, 316, 1, TC(t->trim), 255);                          // above the buttons
    static const int RX[2] = { 3, 314 }, RY[2] = { 3, 234 };
    for (int i = 0; i < 2; i++) for (int j = 0; j < 2; j++) rect(RX[i], RY[j], 3, 3, TC(t->rivet), 255);
    // the world's touches, as on the Shop counter's menu
    if (w == 1) {                                                    // embers rising, a glowing seam, rivets
        for (int i = 0; i < 10; i++) {
            int a = (f + i * 37) % 90, x = 10 + (i * 53) % 300 + (int)(3 * sinf((f + i * 20) * 0.05f));
            rect(x, 236 - a * 0.25f, 1, 1, 255, 140 + (i * 7) % 80, 40, 255 - a * 2);
        }
        for (int x = 14; x < 310; x += 30) rect(x, 5, 2, 2, 120, 110, 116, 255);
        rect(2, 207, 316, 1, 255, 90, 20, 120 + (int)(60 * sinf(f * 0.08f)));
    } else if (w == 2) {                                             // snow on the header, icicles, flakes
        for (int x = 2; x < 318; x += 4) { int h = 2 + ((x * 7) % 5 == 0) + ((x / 4) % 3 == 0); rect(x, 0, 4, h, 244, 248, 255, 255); }
        for (int x = 8; x < 314; x += 9) { int l = 2 + (x * 13) % 5; rect(x, 23, 1, l, 200, 230, 250, 230); }
        for (int i = 0; i < 10; i++) {
            int y = (f / 2 + i * 41) % 28, x = 8 + (i * 61) % 304 + (int)(2 * sinf((f + i * 30) * 0.04f));
            rect(x, 209 + y, 1, 1, 255, 255, 255, 200);
        }
    } else if (w == 3) {                                             // moss, glowing caps, spores
        for (int x = 2; x < 318; x += 3) rect(x, 23, 3, 1 + (x * 5) % 4, 70 + (x * 3) % 30, 130 + (x * 7) % 30, 56, 255);
        static const int CX[2] = { 8, 308 };
        for (int i = 0; i < 2; i++) {
            float g = 0.75f + 0.25f * sinf(f * 0.05f + i);
            rect(CX[i] + 1, 229, 1, 5, 230, 220, 200, 255);
            rect(CX[i] - 1, 227, 5, 2, (int)(120 * g), (int)(255 * g), (int)(200 * g), 255);
        }
        for (int i = 0; i < 8; i++) {
            int a = (f + i * 53) % 160, x = 14 + (i * 37) % 292 + (int)(6 * sinf((f + i * 25) * 0.03f));
            rect(x, 236 - a * 0.12f, 1, 1, 170, 255, 200, 200 - a);
        }
    } else if (w == 4) {                                             // twinkling stars, gold corner stars
        for (int i = 0; i < 32; i++) {
            int x = 4 + (i * 97) % 312, y = 24 + (i * 61) % 212;
            rect(x, y, 1, 1, 230, 232, 255, 60 + (int)(90 * (0.5f + 0.5f * sinf(f * 0.06f + i * 1.7f))));
        }
    }
}
// a card in the Shop's row style (outlined when chosen)
static void twCard(float x, float y, float w, float h, bool sel) {
    const ShopTheme* t = TH;
    if (sel) { rect(x - 2, y - 2, w + 4, h + 4, TC(t->outline), 255); rect(x - 1, y - 1, w + 2, h + 2, TC(t->outlineIn), 255); }
    rect(x, y, w, h, TC(sel ? t->rowSel : t->row), 255);
    rect(x, y, w, 1, TC(sel ? t->rowHiSel : t->rowHi), 255);
    rect(x, y + h - 1, w, 1, TC(t->rowShadow), 255);
}
static void twButton(float x, float y, float w, float h, bool live, const char* label) {
    const ShopTheme* t = TH;
    float g = live ? 0.75f + 0.25f * sinf(frameCount * 0.1f) : 1.0f;
    rect(x, y, w, h, TC(t->rowShadow), 255);
    if (live) {                                                      // ready: a glowing trim, the row's bright face
        rect(x, y, w, h, (u8)(t->trim[0] * g), (u8)(t->trim[1] * g), (u8)(t->trim[2] * g), 255);
        rect(x + 2, y + 2, w - 4, h - 4, TC(t->rowHiSel), 255);
        rect(x + 2, y + 2, w - 4, 1, 255, 255, 255, 70);
    } else {
        rect(x + 1, y + 1, w - 2, h - 2, TC(t->tabOff), 255);
    }
    float sc = 0.48f;
    while (sc > 0.32f && fontWidth(label, sc) > w - 10) sc -= 0.02f;
    drawTextf(AL_CENTER, x + w / 2, y + h / 2 - 8 * sc / 0.48f - 1, sc,
              live ? C2D_Color32(TC(t->title), 255) : C2D_Color32(TC(t->tabOffText), 255), "%s", label);
}
// The tool's own model from the side at full detail (wardrobe3dToolIcon), drawn 2x: built when you pick it
static IconRun twRuns[(W3_ICON_W + 2) * (W3_ICON_H + 2)];
static int twRunN, twIconTool = -1, twIconW, twIconH;
static void twMakeIcon(int t) {
    static u8 big[W3_ICON_H][W3_ICON_W][4];
    static u8 px[W3_ICON_H + 2][W3_ICON_W + 2][4];
    twIconTool = t; twRunN = 0; twIconW = twIconH = 0;
    if (!wardrobe3dToolIcon(t, big)) return;
    memset(px, 0, sizeof px);
    for (int y = 0; y < W3_ICON_H; y++) for (int x = 0; x < W3_ICON_W; x++)
        if (big[y][x][3]) { memcpy(px[y + 1][x + 1], big[y][x], 3); px[y + 1][x + 1][3] = 255; }
    for (int y = 0; y < W3_ICON_H + 2; y++) for (int x = 0; x < W3_ICON_W + 2; x++) {   // dark outline
        if (px[y][x][3] == 255) continue;
        bool edge = false;
        for (int k = 0; k < 4 && !edge; k++) {
            int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
            if (nx >= 0 && ny >= 0 && nx < W3_ICON_W + 2 && ny < W3_ICON_H + 2 && px[ny][nx][3] == 255) edge = true;
        }
        if (edge) { px[y][x][0] = 34; px[y][x][1] = 24; px[y][x][2] = 20; px[y][x][3] = 254; }
    }
    int x0 = 99, y0 = 99, x1 = -1, y1 = -1;
    for (int y = 0; y < W3_ICON_H + 2; y++) for (int x = 0; x < W3_ICON_W + 2; x++) if (px[y][x][3]) {
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    if (x1 < 0) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; ) {
            if (!px[y][x][3]) { x++; continue; }
            int e = x + 1;
            while (e <= x1 && px[y][e][3] && !memcmp(px[y][e], px[y][x], 3)) e++;
            twRuns[twRunN++] = (IconRun){ (u8)(x - x0), (u8)(y - y0), (u8)(e - x), px[y][x][0], px[y][x][1], px[y][x][2] };
            x = e;
        }
    twIconW = x1 - x0 + 1; twIconH = y1 - y0 + 1;
}
// dim = not forgeable yet: a dark silhouette, as on the rack
static void twBigIcon(int t, float cx, float cy, bool dim) {
    if (twIconTool != t) twMakeIcon(t);
    float ox = floorf(cx - twIconW), oy = floorf(cy - twIconH);
    for (int i = 0; i < twRunN; i++) {
        const IconRun* r = &twRuns[i];
        u8 R = r->r, G = r->g, B = r->b;
        if (dim) { R = R / 4 + 26; G = G / 4 + 24; B = B / 4 + 28; }
        rect(ox + r->x * 2, oy + r->y * 2, r->w * 2, 2, R, G, B, 255);
    }
}
static void twOreIcon(int ore, float x, float y) {         // a 12 x 12 ore block
    C2D_ViewTranslate(x, y);
    C2D_ViewScale(0.75f, 0.75f);
    drawOreBlock(ore, 0, 0, 100, 0);
    C2D_ViewReset();
}
static void twLock(float x, float y, u8 a) {               // a little padlock
    rect(x + 1, y, 5, 1, 150, 150, 165, a); rect(x, y + 1, 1, 3, 150, 150, 165, a); rect(x + 6, y + 1, 1, 3, 150, 150, 165, a);
    rect(x - 1, y + 4, 9, 6, 120, 120, 135, a); rect(x + 3, y + 6, 1, 2, 40, 40, 50, a);
}
// "Draconium" from "Draconium Pickaxe" (the cards are narrow)
static const char* twShort(const char* name) {
    static char b[24];
    int k = 0;
    while (name[k] && name[k] != ' ' && k < (int)sizeof b - 1) { b[k] = name[k]; k++; }
    b[k] = 0;
    return b;
}
static void drawToolWall(void) {
    uiShopTheme = curCave;
    const ShopTheme* t = TH;
    int w = curCave, f = pickWorldFirst(w), n = pickWorldCount(w), pitch = toolWallPitch();
    if (menuSel >= n) menuSel = n - 1;
    if (menuSel < 0) menuSel = 0;
    twPanel();
    drawTextf(AL_LEFT, 9, 4, 0.42f, C2D_Color32(TC(t->title), 255), "%s", shops3dName(w));
    drawTextf(AL_RIGHT, 311, 3, 0.48f, green(), "$%s", moneyStr(money));

    // ---- the set ----
    int nx = nextPickIn(w);
    for (int i = 0; i < n; i++) {
        int id = f + i;
        float y = TW_LIST_Y + i * pitch, h = pitch - 3;
        bool sel = i == menuSel, owned = pickOwned[id], next = id == nx;
        twCard(TW_LIST_X, y, TW_LIST_W, h, sel);
        float iy = y + (h - 18) / 2;
        rect(TW_LIST_X + 3, iy - 1, 20, 20, TC(t->rowShadow), 255);  // a little plate behind the icon
        drawToolIcon(TW_LIST_X + 4, iy, &PICKS[id]);
        if (!owned && !next) { rect(TW_LIST_X + 3, iy - 1, 20, 20, TC(t->rowShadow), 170); twLock(TW_LIST_X + 10, iy + 5, 255); }
        float ty = y + h / 2 - 12;
        drawTextf(AL_LEFT, TW_LIST_X + 27, ty, 0.42f, owned || next ? white() : grey(), "%s", twShort(PICKS[id].name));
        u32 sc; const char* st;
        if (id == pickTier)  { st = "IN HAND"; sc = green(); }
        else if (owned)      { st = "OWNED";   sc = C2D_Color32(185, 185, 195, 255); }
        else if (next)       { st = canCraftPick(id) ? "READY TO FORGE" : "NEXT UP"; sc = canCraftPick(id) ? green() : gold(); }
        else                 { st = "LOCKED";  sc = C2D_Color32(145, 145, 165, 255); }
        drawTextf(AL_LEFT, TW_LIST_X + 27, ty + 12, 0.3f, sc, "%s", st);
        if (id == pickTier) rect(TW_LIST_X + TW_LIST_W - 7, y + h / 2 - 2, 4, 4, 130, 238, 130, 255);   // a green dot
    }

    // ---- the chosen tool ----
    int id = f + menuSel;
    const PickInfo* pk = &PICKS[id];
    bool owned = pickOwned[id], next = id == nx;
    twCard(TW_DET_X, TW_DET_Y, TW_DET_W, TW_DET_H, false);
    {   // the picture: a dark plate with a soft glow in the tool's color
        float bx = TW_DET_X + 5, by = TW_DET_Y + 5, bw = 90, bh = 78;
        rect(bx, by, bw, bh, TC(t->rowShadow), 255);
        rect(bx + 1, by + 1, bw - 2, bh - 2, TC(t->header), 255);
        if (owned || next)
            for (int k = 0; k < 3; k++) {
                float in = 8 + k * 9;
                rect(bx + in, by + in * 0.8f, bw - in * 2, bh - in * 1.6f, pk->r, pk->g, pk->b, 14);
            }
        rect(bx + 1, by + 1, bw - 2, 1, TC(t->rowHi), 255);
        twBigIcon(id, bx + bw / 2, by + bh / 2, !owned && !next);
        if (!owned && !next) twLock(bx + bw - 13, by + 5, 255);
        if (forgeFlash > 0) {                                        // just forged: a flash and sparks flying out
            float k = forgeFlash / 45.0f;
            rect(bx + 1, by + 1, bw - 2, bh - 2, 255, 250, 220, (u8)(150 * k * k));
            for (int s = 0; s < 14; s++) {
                float a = s * 0.4488f + 0.3f, d = (1.0f - k) * 46.0f + 6.0f;
                float sx = bx + bw / 2 + cosf(a) * d * (1.0f + (s % 3) * 0.15f), sy = by + bh / 2 + sinf(a) * d * 0.8f;
                rect(sx - 1, sy - 1, 2, 2, TC(t->pointer), (u8)(255 * k));
            }
            forgeFlash--;
        }
    }
    {   // damage, place in the set, state
        float x = TW_DET_X + 102, y = TW_DET_Y + 6;
        drawTextf(AL_LEFT, x, y, 0.3f, C2D_Color32(TC(t->desc), 255), "DAMAGE");
        drawTextf(AL_LEFT, x, y + 9, 0.58f, gold(), "x%d.%02d", pk->dmgPct / 100, pk->dmgPct % 100);
        drawTextf(AL_LEFT, x, y + 30, 0.3f, C2D_Color32(TC(t->desc), 255), "TIER");
        drawTextf(AL_LEFT, x, y + 39, 0.42f, white(), "%d of %d", menuSel + 1, n);
        const char* st; u8 cr, cg, cb;
        if (id == pickTier)  { st = "IN HAND"; cr = 60;  cg = 130; cb = 60; }
        else if (owned)      { st = "OWNED";   cr = 90;  cg = 90;  cb = 100; }
        else if (next)       { st = "NEXT UP"; cr = 150; cg = 110; cb = 30; }
        else                 { st = "LOCKED";  cr = 60;  cg = 60;  cb = 72; }
        float cw = fontWidth(st, 0.34f) + 10;
        rect(x, y + 57, cw, 14, TC(t->rowShadow), 255);
        rect(x + 1, y + 58, cw - 2, 12, cr, cg, cb, 255);
        drawTextf(AL_LEFT, x + 5, y + 58, 0.34f, white(), "%s", st);
    }
    float name = 0.5f;
    while (name > 0.36f && fontWidth(pk->name, name) > TW_DET_W - 10) name -= 0.02f;
    drawTextf(AL_CENTER, TW_DET_X + TW_DET_W / 2, TW_DET_Y + 84, name, C2D_Color32(TC(t->title), 255), "%s", pk->name);
    drawWrapped(TW_DET_X + 6, TW_DET_Y + 100, TW_DET_W - 12, 0.34f,
                pk->perk == PERK_NONE ? grey() : perkActive(id) ? green() : C2D_Color32(TC(t->desc), 255), pk->perkText);

    // ---- what it costs ----
    float cy = TW_DET_Y + 122;
    rect(TW_DET_X + 6, cy, TW_DET_W - 12, 1, TC(t->trim), 140);
    if (owned) {
        drawTextf(AL_CENTER, TW_DET_X + TW_DET_W / 2, cy + 10, 0.4f, id == pickTier ? green() : white(), "%s",
                  id == 0 ? "Your trusty starting pickaxe" : id == pickTier ? "Forged - it's in your hand" : "Forged - it's yours");
        if (PICKS[pickTier].world == w && id != pickTier)
            drawTextf(AL_CENTER, TW_DET_X + TW_DET_W / 2, cy + 26, 0.32f, grey(), "Its perk stacks with the one in hand");
        else if (PICKS[pickTier].world != w)
            drawTextf(AL_CENTER, TW_DET_X + TW_DET_W / 2, cy + 26, 0.32f, grey(), "You hold the best tool you own");
    } else {
        long long cost = PICK_COST[id];
        u32 off = C2D_Color32(145, 145, 165, 255);
        drawTextf(AL_LEFT, TW_DET_X + 8, cy + 3, 0.34f, C2D_Color32(TC(t->desc), 255), "COST");
        drawTextf(AL_RIGHT, TW_DET_X + TW_DET_W - 8, cy + 2, 0.46f, !next ? off : money >= cost ? green() : red(), "$%s", moneyStr(cost));
        int row = 0;
        for (int j = 0; j <= PICK_ORES; j++) {                      // the raw ores, then its Perfect gems
            bool gem = j == PICK_ORES;
            int ore = gem ? pk->gem[0] : pk->ing[j][0], need = gem ? pk->gem[1] : pk->ing[j][1];
            if (need <= 0) continue;
            float ry = cy + 15 + row * 12;
            int have = gem ? gemsCut[ore] : invFree(ore);
            if (gem) gemIcon(ore, TW_DET_X + 7, ry - 2, 1, next ? 1 : 0.6f); else twOreIcon(ore, TW_DET_X + 8, ry - 1);
            drawTextf(AL_LEFT, TW_DET_X + 24, ry - 2, 0.34f, next ? white() : off, gem ? "Perfect %s" : "%s", BLOCKS[ore].name);
            drawTextf(AL_RIGHT, TW_DET_X + TW_DET_W - 8, ry - 2, 0.34f, !next ? off : have >= need ? green() : red(), "%d/%d", have > 9999 ? 9999 : have, need);
            float bw = TW_DET_W - 32, fr = have >= need ? 1.0f : (float)have / need;
            rect(TW_DET_X + 24, ry + 10, bw, 1, TC(t->rowShadow), 255);
            if (have >= need) rect(TW_DET_X + 24, ry + 10, bw, 1, 110, 220, 110, next ? 255 : 110);
            else              rect(TW_DET_X + 24, ry + 10, bw * fr, 1, TC(t->pointer), next ? 255 : 110);
            row++;
        }
    }

    // ---- buttons ----
    twButton(TW_LIST_X, TW_BTN_Y, TW_LIST_W, TW_BTN_H, false, "CLOSE");
    char lab[40];
    bool live = false;
    if (id == pickTier)       snprintf(lab, sizeof lab, "IN HAND");
    else if (owned)           snprintf(lab, sizeof lab, "OWNED");
    else if (!next)           snprintf(lab, sizeof lab, "FORGE THE %s FIRST", twShort(PICKS[nx >= 0 ? nx : id].name));
    else if (!pickHasOres(id)) snprintf(lab, sizeof lab, "NEED MORE ORE");
    else if (gemShort(id) > 0) gemNeedStr(id, lab, sizeof lab);
    else if (money < PICK_COST[id]) snprintf(lab, sizeof lab, "NEED $%s MORE", moneyStr(PICK_COST[id] - money));
    else { snprintf(lab, sizeof lab, "FORGE  $%s", moneyStr(PICK_COST[id])); live = true; }
    for (char* c = lab; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;
    twButton(TW_DET_X, TW_BTN_Y, TW_DET_W, TW_BTN_H, live, lab);
    uiShopTheme = 0;
}
// ===================================================================
//  The Trophy Walk's menu (bottom screen): tap a pedestal, tap a trophy, PLACE
// ===================================================================
static void trophyLabel(char* out, size_t n, int kind, int idx) {
    switch (kind) {
    case TROPHY_BOSS: snprintf(out, n, "%s Boss Statue", twShort(CAVES[idx].name)); break;
    case TROPHY_KEY:  snprintf(out, n, "%s", KEY_NAMES[idx]); break;
    case TROPHY_DRIP: snprintf(out, n, "%s", dripName(idx)); break;
    case TROPHY_TOOL: snprintf(out, n, "%s", PICKS[idx].name); break;
    case TROPHY_PET:  snprintf(out, n, "Golden %s", PETS[idx].name); break;
    default:          snprintf(out, n, "Empty pedestal"); break;
    }
}
static void trophyHow(char* out, size_t n, int kind, int idx) {      // how to earn it
    switch (kind) {
    case TROPHY_BOSS: snprintf(out, n, "Beat the %s final boss", twShort(CAVES[idx].name)); break;
    case TROPHY_KEY:  snprintf(out, n, "The %s final boss drops it", twShort(CAVES[idx].name)); break;
    case TROPHY_DRIP: snprintf(out, n, "Catch the rare Drip version"); break;
    case TROPHY_TOOL: snprintf(out, n, "Forge it in the %s Shop", twShort(CAVES[PICKS[idx].world].name)); break;
    default:          snprintf(out, n, petOwned[idx] ? "Raise it to level %d" : "Adopt it, raise it to level %d", PET_MAX_LEVEL); break;
    }
}
static void drawBossIcon(float x, float y, float s, int world) {     // 12 x 9 pixels of size s: the statue's face
    static const char* const ART[9] = { "...hhhhhh...", ".hhhhhhhhhh.", ".XXXXXXXXXX.", "XXEEXXXXEEXX", "XXEEXXXXEEXX", "XXXXXXXXXXXX", "XXMhMMhMMhXX", ".XMMMMMMMMX.", ".dd..dd..dd." };
    static const u8 C[NUM_CAVES][5][3] = {                           // X, h, d, E, M
        { { 134, 126, 122 }, { 244, 192, 56 }, { 92, 86, 88 }, { 255, 214, 80 }, { 44, 38, 44 } },
        { { 92, 54, 58 }, { 255, 120, 34 }, { 58, 34, 40 }, { 255, 208, 84 }, { 255, 104, 28 } },
        { { 122, 184, 232 }, { 246, 250, 255 }, { 82, 134, 196 }, { 210, 250, 255 }, { 48, 86, 146 } },
        { { 92, 112, 82 }, { 196, 82, 182 }, { 62, 74, 62 }, { 150, 255, 190 }, { 34, 42, 36 } },
        { { 84, 64, 150 }, { 255, 234, 160 }, { 52, 38, 104 }, { 196, 206, 255 }, { 255, 240, 170 } } };
    for (int r = 0; r < 9; r++)
        for (int c = 0; c < 12; ) {
            char k = ART[r][c];
            int e = c + 1;
            while (e < 12 && ART[r][e] == k) e++;
            const u8* q = C[world][k == 'h' ? 1 : k == 'd' ? 2 : k == 'E' ? 3 : k == 'M' ? 4 : 0];
            if (k != '.') rect(x + c * s, y + r * s, (e - c) * s, s, q[0], q[1], q[2], 255);
            c = e;
        }
}
static void drawTrophyIcon(float cx, float cy, int kind, int idx) {  // about 32 x 20, centered
    switch (kind) {
    case TROPHY_BOSS: drawBossIcon(cx - 12, cy - 9, 2, idx); break;
    case TROPHY_KEY:  drawWorldKey(cx - 16, cy - 9, 2, idx, false); break;
    case TROPHY_DRIP: drawFishPic(idx, cx - FISH_W / 2, cy - FISH_H / 2, 1, false, true, false); break;
    case TROPHY_TOOL: drawToolIcon(cx - 9, cy - 9, &PICKS[idx]); break;
    case TROPHY_PET:  drawPetEx(cx, cy, idx, false, false, false); break;
    }
}
static void drawTrophyMenu(void) {
    char nm[48], how[64];
    int filled = 0;
    u32 white_ = C2D_Color32(255, 255, 255, 255);
    for (int i = 0; i < TROPHY_SLOTS; i++) filled += trophyKind[i] >= 0;
    uiSetTheme(curCave);
    uiRock(0, 0, 320, 240);
    uiTitle(UI_LEFT, 8, -2, 0, "Trophy Walk");
    uiText(UI_RIGHT, 312, 4, 0.42f, uiCol(filled == TROPHY_SLOTS ? UIC_GOOD : UIC_DIM), "%d of %d on show", filled, TROPHY_SLOTS);

    // ---- the walk, seen from above: the hall at the end, four pedestals on each side ----
    uiWell(TM_MAP_X - 2, TM_MAP_Y - 2, TM_MAP_W + 4, TM_MAP_H + 5);
    {
        float hx = TM_MAP_X + 16, hy = TM_MAP_Y + 4, hw = TM_MAP_W - 32;
        rect(TM_MAP_X + 48, TM_MAP_Y + 28, 8, TM_MAP_H - 30, 150, 140, 132, 90);                       // the path
        for (int k = 0; k < 9; k++) rect(TM_MAP_X + 48 + (k & 1) * 4, TM_MAP_Y + 34 + k * 16, 4, 6, 200, 190, 180, 60);
        uiGlow(hx + hw / 2, hy + 16, 34, uiCol(UIC_GLOW), 0.4f);
        for (int k = 0; k < 6; k++) rect(hx + 12 + k * 4, hy + 5 - k, hw - 24 - k * 8, 1, 236, 232, 224, 255);   // roof
        rect(hx + 4, hy + 6, hw - 8, 4, 214, 208, 200, 255); rect(hx + 4, hy + 10, hw - 8, 12, 70, 78, 104, 255);
        for (int k = 0; k < 6; k++) rect(hx + 5 + k * 11.4f, hy + 10, 4, 12, 236, 232, 224, 255);      // columns
        rect(hx, hy + 22, hw, 3, 236, 232, 224, 255);
        rect(hx + hw / 2 - 2, hy + 12, 4, 5, 246, 196, 64, 255);                                       // a cup inside
    }
    for (int i = 0; i < TROPHY_SLOTS; i++) {
        int x, y;
        tmSlotXY(i, &x, &y);
        bool sel = i == tmSlot;
        if (sel) uiGlow(x + 20, y + 16, 30, uiCol(UIC_GLOW), tmGrid ? 0.5f : 0.8f);
        uiRow(x, y, 40, 32, sel);
        rect(x + 6, y + 23, 28, 3, 176, 40, 58, 255); rect(x + 6, y + 23, 28, 1, 214, 76, 88, 255);    // cushion on marble
        rect(x + 4, y + 26, 32, 4, 226, 222, 214, 255); rect(x + 4, y + 29, 32, 1, 160, 154, 150, 255);
        if (trophyKind[i] >= 0) drawTrophyIcon(x + 20, y + 13, trophyKind[i], trophyIdx[i]);
        else uiIcon(UI_IC_PLUS, x + 12, y + 5, 1, sel ? 0.9f : 0.4f);
        if (sel && !tmGrid) uiPointer(x + 2, y + 16);
    }

    // ---- the five kinds ----
    static const char* const TAB[NUM_TROPHY_KINDS] = { "Bosses", "Keys", "Fish", "Tools", "Pets" };
    static const char* const BLANK[NUM_TROPHY_KINDS] = { "", "", "", "", "" };
    static const int ICON[NUM_TROPHY_KINDS] = { UI_IC_SKULL, UI_IC_KEY, UI_IC_FISH, UI_IC_PICK, UI_IC_PAW };
    int n = trophyCount(tmTab), have = 0;
    uiWell(TM_X - 2, TM_TAB_Y + 24, TM_W + 2, TM_ROWS * TM_CH + 5);
    uiTabs(TM_X, TM_TAB_Y, TM_W, BLANK, ICON, NUM_TROPHY_KINDS, tmTab);
    for (int i = 0; i < n; i++) {
        float x = TM_X + (i % TM_COLS) * TM_CW + 1, y = TM_GRID_Y + (i / TM_COLS) * TM_CH;
        bool sel = tmGrid && i == tmSel, got = trophyEarned(tmTab, i);
        have += got;
        if (sel) uiGlow(x + 18, y + 12, 26, uiCol(UIC_GLOW), 0.7f);
        uiRow(x, y, TM_CW - 3, TM_CH - 2, sel);
        drawTrophyIcon(x + 18, y + 12, tmTab, i);
        if (!got) { rect(x + 2, y + 2, TM_CW - 7, TM_CH - 6, 10, 8, 14, 185); uiIcon(UI_IC_LOCK, x + 10, y + 4, 1, sel ? 1.0f : 0.55f); }
        else if (trophyAt(tmTab, i) >= 0) {                          // on show already: a little gold star
            rect(x + TM_CW - 10, y + 3, 3, 5, 255, 220, 96, 255); rect(x + TM_CW - 11, y + 4, 5, 3, 255, 220, 96, 255);
        }
    }

    // ---- what the pick is ----
    float iy = TM_GRID_Y + TM_ROWS * TM_CH + 4;
    bool tight = TM_ROWS == 5;
    int k = tmGrid ? tmTab : trophyKind[tmSlot], x = tmGrid ? tmSel : trophyIdx[tmSlot];
    bool got = !tmGrid || trophyEarned(k, x);
    trophyLabel(nm, sizeof nm, k, x);
    uiWell(TM_X - 2, iy, TM_W + 2, tight ? 32 : 52);
    uiTextFit(UI_CENTER, TM_X + TM_W / 2, iy + (tight ? 2 : 5), 0.46f, TM_W - 14, k < 0 || !got ? uiCol(UIC_DIM) : uiCol(UIC_TITLE), "%s", nm);
    if (!got) trophyHow(how, sizeof how, k, x);
    else if (k < 0) snprintf(how, sizeof how, "Pick something to put on it");
    else if (tmGrid) {
        int at = trophyAt(k, x);
        if (at == tmSlot)  snprintf(how, sizeof how, "It stands right here");
        else if (at >= 0)  snprintf(how, sizeof how, "Moves here from its old pedestal");
        else               snprintf(how, sizeof how, "Yours to show off");
    } else snprintf(how, sizeof how, "On this pedestal");
    uiTextFit(UI_CENTER, TM_X + TM_W / 2, iy + (tight ? 17 : 21), 0.38f, TM_W - 14, got ? white_ : uiCol(UIC_BAD), "%s", how);
    if (!tight) uiText(UI_CENTER, TM_X + TM_W / 2, iy + 36, 0.36f, uiCol(UIC_DIM), "%s: %d of %d earned", TAB[tmTab], have, n);

    bool here = tmGrid && got && trophyAt(k, x) == tmSlot;
    uiButton(TM_MAP_X - 2, TM_BTN_Y, TM_MAP_W + 4, TM_BTN_H, "Close", UI_KEY_B, UIB_IDLE);
    uiButton(TM_X, TM_BTN_Y, 68, TM_BTN_H, "Clear", UI_KEY_X, trophyKind[tmSlot] >= 0 ? UIB_IDLE : UIB_OFF);
    uiButton(TM_X + 70, TM_BTN_Y, TM_W - 70, TM_BTN_H, !tmGrid ? "Choose" : !got ? "Not earned" : here ? "On show" : "Place it", UI_KEY_A,
             !tmGrid || (got && !here) ? UIB_ON : UIB_OFF);
}
static void twTopNote(const char* msg);
static void drawTrophyTop(void) {
    uiSetTheme(curCave);
    const char* h = tmGrid ? "{A} Put it up   {L}{R} Kind   {B} Back" : "{A} Choose a trophy   {X} Clear   {B} Close";
    float w = floorf(uiHintWidth(h)) + 32;
    uiRow(200 - w / 2, 204, w, 26, false);
    uiHint(200, 210, UI_CENTER, h);
}
// The top screen while the tool wall is open: a small note in the Shop's look
#include "gemcut_menu.h"               // the Gem Cutter's menu, the cutting game, pictures of gems
static void drawToolWallTop(void) { twTopNote("Tap a tool on the touch screen    A: forge    B: back"); }
static void twTopNote(const char* msg) {
    uiShopTheme = curCave;
    const ShopTheme* t = TH;
    float w = fontWidth(msg, 0.4f) + 20;
    rect(200 - w / 2 - 2, 196, w + 4, 22, TC(t->border), 235);
    rect(200 - w / 2, 198, w, 18, TC(t->header), 235);
    rect(200 - w / 2, 198, w, 1, TC(t->trim), 255);
    rect(200 - w / 2, 215, w, 1, TC(t->trim), 255);
    drawTextf(AL_CENTER, 200, 199, 0.4f, C2D_Color32(TC(t->title), 255), "%s", msg);
    uiShopTheme = 0;
}
static void drawAltar(void) {
    rect(0, 0, 320, 240, 8, 4, 16, 240);
    drawTextf(AL_LEFT, 10, 6, 0.52f, purple(), "The Star Altar");
    float w = drawTextf(AL_RIGHT, 310, 9, 0.4f, white(), "%d Star Shard%s", starShards, starShards == 1 ? "" : "s");
    drawShard(310 - w - 10, 17, 1.2f, 255);
    for (int i = 0; i < NUM_MODS; i++) {
        unsigned char c[3]; modColor(i, c);
        float x = ALTAR_X_(i), y = ALTAR_Y_(i);
        bool sel = i == altarSel;
        if (sel) rect(x - 2, y - 2, ALTAR_CW + 4, ALTAR_CH + 4, 255, 240, 200, 255);
        rect(x, y, ALTAR_CW, ALTAR_CH, sel ? 62 : 28, sel ? 40 : 18, sel ? 98 : 48, 255);
        rect(x, y, ALTAR_CW, 3, c[0], c[1], c[2], 255);
        drawModIcon(i, x + ALTAR_CW / 2, y + 22, 2, 255);
        drawModPips(x + ALTAR_CW / 2 - 22, y + ALTAR_CH - 11, modLevel[i], c);
        if (i == runMod) { rect(x, y + 3, 9, 9, 40, 140, 70, 255); rect(x + 3, y + 5, 3, 5, 200, 255, 200, 255); }   // green tab: this run's
    }
    // the chosen one: what it does now, what the next level does and costs
    int m = altarSel, cost = modCost(modLevel[m]);
    unsigned char c[3]; modColor(m, c);
    rect(8, 146, 304, 53, 26, 16, 44, 255);
    rect(8, 146, 3, 53, c[0], c[1], c[2], 255);
    float nw = drawTextf(AL_LEFT, 18, 147, 0.46f, C2D_Color32(c[0], c[1], c[2], 255), "%s", modName(m));
    drawTextf(AL_LEFT, 24 + nw, 150, 0.34f, grey(), "level %d", modLevel[m]);
    if (m == runMod) drawTextf(AL_RIGHT, 306, 150, 0.32f, green(), "ON THIS RUN");
    char e[48]; modEffect(m, modLevel[m], e, sizeof e);
    drawTextf(AL_LEFT, 18, 165, 0.36f, white(), "%s", e);
    if (cost < 0) drawTextf(AL_LEFT, 18, 181, 0.34f, gold(), "At its best");
    else {
        modEffect(m, modLevel[m] + 1, e, sizeof e);
        drawTextf(AL_LEFT, 18, 181, 0.34f, grey(), "Next: %s", e);
    }
    bool can = cost >= 0 && starShards >= cost;
    rect(8, 204, 170, 30, can ? 40 : 52, can ? 140 : 46, can ? 70 : 66, 255);
    if (cost < 0) drawTextf(AL_CENTER, 93, 211, 0.45f, gold(), "MAX LEVEL");
    else {
        float bw = drawTextf(AL_LEFT, 18, 211, 0.45f, can ? white() : grey(), "Level up (A)");
        drawShard(18 + bw + 14, 220, 1.2f, can ? 255 : 130);
        drawTextf(AL_LEFT, 18 + bw + 23, 211, 0.45f, can ? white() : red(), "%d", cost);
    }
    rect(250, 204, 62, 30, 70, 80, 130, 255);
    drawTextf(AL_CENTER, 281, 211, 0.45f, white(), "Close");
}


// ===================================================================
//  Bottom screen in the 3D beta: info pages with a tab rail on the right.
//  Home = the dashboard, then Bag, the Cave Map, Quests and Pets.
// ===================================================================
static void infoBar(float x, float y, float w, float frac, u32 color) {   // a slim tube, 6 high (uiBar is 14)
    if (frac < 0) frac = 0;
    if (frac > 1) frac = 1;
    rect(x, y, w, 6, 8, 6, 12, 255);
    float n = floorf((w - 2) * frac + 0.5f);
    if (frac > 0 && n < 1) n = 1;
    C2D_DrawRectSolid(x + 1, y + 1, 0, n, 4, color);
    rect(x + 1, y + 1, n, 1, 255, 255, 255, 110);
    rect(x + 1, y + 4, n, 1, 0, 0, 0, 70);
}
static void infoHead(const char* title, int icon) { uiRock(0, 0, RAIL_X, 240); uiHead(RAIL_X, title, icon); }
static int questIcon(const Quest* q) {
    static const signed char IC[NUM_QKINDS] = { [Q_ORE] = UI_IC_PICK, [Q_BLOCKS] = UI_IC_CUBE, [Q_FLOORS] = UI_IC_STAIRS, [Q_EARN] = UI_IC_COIN,
        [Q_FISH] = UI_IC_FISH, [Q_CRITS] = UI_IC_AIM, [Q_CHESTS] = UI_IC_CHEST, [Q_POTIONS] = UI_IC_POTION, [Q_BOSS] = UI_IC_SKULL,
        [Q_COOP] = UI_IC_COOP, [Q_MECH] = UI_IC_BOLT, [Q_GOLDEN] = UI_IC_STAR, [Q_DRIP] = UI_IC_CHAIN, [Q_PETLVL] = UI_IC_PAW, [Q_GEMS] = UI_IC_GEM };
    return q->kind >= 0 && q->kind < NUM_QKINDS ? IC[q->kind] : UI_IC_SCROLL;
}
static void drawPet2x(float cx, float cy, int id, bool moving) {          // a pet at double size, its middle at (cx, cy)
    C2D_ViewTranslate(cx, cy);
    C2D_ViewScale(2, 2);
    drawPetEx(0, 0, id, moving, false, false);
    C2D_ViewReset();
}


static void drawInfoRail(void) {
    static const char* const NAMES[NUM_TABS] = { "Home", "Bag", "Map", "Quests", "Pets", "Co-op" };
    static const signed char ICONS[NUM_TABS] = { UI_IC_HOUSE, UI_IC_BAG, UI_IC_STAIRS, UI_IC_SCROLL, UI_IC_PAW, UI_IC_COOP };
    int th = railTabH();
    uiRock(RAIL_X, 0, RAIL_W, 240);
    for (int i = 0; i < railTabs(); i++) {
        float y = i * th + 2, h = th - 4, cx = RAIL_X + 28;
        bool on = i == infoTab;
        bool alert = (i == TAB_QUESTS && anyQuestReady()) || (i == TAB_BAG && backpackCount() >= backpackCap()) ||
                     (i == TAB_COOP && coopPageAlert());
        uiRow(on ? RAIL_X + 4 : RAIL_X + 9, y, on ? RAIL_W - 5 : RAIL_W - 10, h, on);
        if (on) uiGlow(cx, y + h / 2 - 4, 20, uiCol(UIC_GLOW), 0.45f);
        float iy = floorf(y + (h - 28) / 2);
        if (alert && !on) iy -= floorf(fabsf(sinf(uiFrame() * 0.12f)) * 3);
        uiIcon(ICONS[i], cx - 8, iy, 1.0f, on || alert ? 1.0f : 0.75f);
        uiText(UI_CENTER, cx, floorf(y + (h - 28) / 2) + 16, 0.33f, on ? uiCol(UIC_TITLE) : alert ? uiCol(UIC_GOLD) : uiCol(UIC_DIM), "%s", NAMES[i]);
        if (alert) uiBadge(RAIL_X + 35, y + 1, -1);
    }
    uiRail(RAIL_X - 1, 0, 240);
}

// Ores you carry, most valuable first
static int heldOres(int* out, int max) {
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) if (inventory[t] > 0 && n < max) out[n++] = t;
    for (int i = 1; i < n; i++)                         // insertion sort by what the stack is worth
        for (int j = i; j > 0 && worthOf(out[j], inventory[out[j]]) > worthOf(out[j - 1], inventory[out[j - 1]]); j--) {
            int k = out[j]; out[j] = out[j - 1]; out[j - 1] = k;
        }
    return n;
}

// The Mine Cart's spot in words (Home and Map pages)
static void cartWhere(char* out, size_t n) {
    int f = (int)c3FloorAt(&g3, cart3dZ());
    if (c3p.riding)             snprintf(out, n, "You're riding");
    else if (g3.partnerRiding)  snprintf(out, n, "%s rides", coopNames(COOP_NAMES_RIDER));
    else if (f > 0)             snprintf(out, n, "At floor %d", f >= floorNum - 1 ? floorNum : f);   // (it waits just in front of the floor you dig)
    else                        snprintf(out, n, floorNum == cave()->minFloor ? "At floor %d" : "In town", floorNum);
}

static void drawHomePage(void) {
    bool full = backpackCount() >= backpackCap();
    infoHead(NULL, -1);
    uiEmblem(curCave, 3, 1, 0.625f);
    uiText(UI_LEFT, 27, 2, 0.46f, uiCol(UIC_TEXT), "%s", cave()->name);
    {   // where you are right now: the floor you stand in, or the place in town
        int room = c3Room(), pf = atFloorSpot3() ? floorNum : c3PlayerFloor(&g3);
        char w[40];
        if (room == ROOM_SHOP)         snprintf(w, sizeof w, "The Shop");
        else if (room == ROOM_REBIRTH) snprintf(w, sizeof w, "Rebirth Room");
        else if (pf > 0)               snprintf(w, sizeof w, "Floor %d  -  %d m deep", pf, (int)c3DistToTown());
        else if (c3InCave())           snprintf(w, sizeof w, "Cave entrance");
        else                           snprintf(w, sizeof w, "%s", townArea == 2 ? "Riverside" : "Plaza");
        uiText(UI_RIGHT, RAIL_X - 7, 3, 0.42f, uiCol(UIC_GOLD), "%s", w);
    }

    // backpack
    uiCard(3, 25, 131, 104, full ? "Bag is full" : "Bag", UI_IC_BAG, full);
    uiText(UI_RIGHT, 129, 26, 0.36f, full ? uiCol(UIC_BAD) : uiCol(UIC_TEXT), "%d/%d", backpackCount(), backpackCap());
    uiBar(8, 44, 121, backpackCap() > 0 ? (float)backpackCount() / backpackCap() : 0, full ? C2D_Color32(255, 150, 60, 255) : uiCol(UIC_GLOW));
    int held[NUM_TYPES];
    int n = heldOres(held, NUM_TYPES);
    for (int i = 0; i < n && i < 9; i++) {
        float x = 8 + (i % 3) * 41, y = 60 + (i / 3) * 18;
        if (i == 8 && n > 9) { uiText(UI_LEFT, x + 2, y + 2, 0.36f, uiCol(UIC_DIM), "+%d", n - 8); break; }
        rect(x - 1, y, 18, 17, 0, 0, 0, 150);
        drawOreBlock(held[i], x, y, 100, 0);
        uiText(UI_LEFT, x + 19, y + 2, 0.36f, uiCol(UIC_TEXT), "%d", inventory[held[i]]);
    }
    if (n == 0) { uiIcon(UI_IC_PICK, 60, 66, 1.0f, 0.6f); uiText(UI_CENTER, 68, 86, 0.40f, uiCol(UIC_DIM), "Empty. Go dig!"); }
    if (n) uiText(UI_LEFT, 8, 113, 0.36f, uiCol(UIC_GOOD), "Worth $%s", moneyStr(sellTotal()));

    // the Mine Cart: where it is on its rails, how long the ride takes, auto-sell
    uiCard(138, 25, 131, 104, "Mine Cart", UI_IC_CART, false);
    char at[40];
    cartWhere(at, sizeof at);
    float sw = uiText(UI_RIGHT, 263, 46, 0.36f, uiCol(UIC_GOLD), "%d s ride", cart3dRideSecs(&g3));
    uiTextFit(UI_LEFT, 145, 45, 0.40f, 114 - sw, uiCol(UIC_TEXT), "%s", at);
    uiWell(143, 60, 121, 22);
    rect(166, 74, 74, 2, 130, 120, 110, 255);
    for (int i = 0; i < 10; i++) rect(168 + i * 7, 76, 3, 2, 90, 64, 40, 255);
    uiIcon(UI_IC_HOUSE, 146, 63, 1.0f, 1.0f);
    uiIcon(UI_IC_PICK, 246, 63, 1.0f, 1.0f);
    float along = (cart3dZ() - CART3D_TOWN_Z) / (cart3dHomeZ(&g3) - CART3D_TOWN_Z);
    along = along < 0 ? 0 : along > 1 ? 1 : along;
    uiIcon(UI_IC_CART, floorf(165 + 60 * along), 60, 1.0f, 1.0f);
    if (upgradeLevel[UP_CART] > 0) {
        uiText(UI_LEFT, 145, 87, 0.38f, uiCol(UIC_TEXT), "Auto-sell");
        uiSwitch(229, 85, cartOn);
    } else uiTextFit(UI_LEFT, 145, 87, 0.36f, 118, uiCol(UIC_DIM), "Auto-sell: in the Shop");
    // one line about this floor under it
    float lx = 144;
    if (bossActive) {
        int secs = (bossClock + 59) / 60;
        lx += uiText(UI_LEFT, lx, 107, 0.36f, uiCol(UIC_GLOW), "Boss %d%%", (int)((bossHp * 100 + bossMaxHp - 1) / (bossMaxHp > 0 ? bossMaxHp : 1))) + 8;
        if (bossClockOn) uiText(UI_LEFT, lx, 107, 0.36f, secs <= BOSS_WARN_SECS ? uiCol(UIC_BAD) : uiCol(UIC_TEXT), "%d:%02d", secs / 60, secs % 60);
    } else if (goldenFloor && !floorCleared) uiText(UI_LEFT, lx, 107, 0.36f, uiCol(UIC_GOLD), "Golden! %d left", targetsLeft);
    else if (chestX >= 0)                    uiText(UI_LEFT, lx, 107, 0.36f, uiCol(UIC_GOLD), "Chest! %d left", targetsLeft);
    else if ((floorNum / 25 + 1) * 25 <= maxFloor()) uiTextFit(UI_LEFT, lx, 107, 0.36f, 84, uiCol(UIC_DIM), "Faster at floor %d", (floorNum / 25 + 1) * 25);
    else                                     uiText(UI_LEFT, lx, 107, 0.36f, uiCol(UIC_DIM), "At top speed");
    if (rebirths > 0) {
        float w = uiText(UI_RIGHT, 264, 107, 0.36f, purple(), "%d", rebirths);
        uiIcon(UI_IC_RESET, 246 - w, 105, 1.0f, 1.0f);
    }

    // pet, potions + combo, quest
    const float Y = 132, H = 105;
    uiCard(3, Y, 86, H, petActive >= 0 ? PETS[petActive].name : "Pet", UI_IC_PAW, false);
    if (petActive >= 0) {
        bool digs = petTX >= 0;
        uiWell(8, Y + 20, 76, 42);
        uiGlow(46, Y + 44, 30, uiCol(UIC_GLOW), 0.30f);
        drawPet2x(46, Y + 41, petActive, digs);
        int lv = petLevel(petActive);
        uiText(UI_LEFT, 8, Y + 63, 0.36f, uiCol(UIC_GOLD), "Lv %d", lv);
        uiText(UI_RIGHT, 84, Y + 63, 0.33f, digs ? C2D_Color32(255, 190, 90, 255) : uiCol(UIC_DIM), digs ? "Digging" : "With you");
        float frac = lv >= PET_MAX_LEVEL ? 1.0f : (float)(petXp[petActive] - petXpFor(lv)) / (float)(petXpFor(lv + 1) - petXpFor(lv));
        infoBar(8, Y + 77, 76, frac, C2D_Color32(255, 176, 80, 255));
        if (petSlot2 && petActive2 >= 0) uiTextFit(UI_LEFT, 8, Y + 88, 0.33f, 76, uiCol(UIC_TEXT), "+ %s", PETS[petActive2].name);
    } else {
        uiIcon(UI_IC_PAW, 30, Y + 30, 2.0f, 0.35f);
        uiTextWrap(12, Y + 68, 70, 0.36f, 12, uiCol(UIC_DIM), 2, "No pet out");
    }

    uiCard(92, Y, 86, H, "Boosts", UI_IC_POTION, critFlash > 0 || comboFlash > 0);
    float ly = Y + 20;
    int act = 0;
    if (critFlash > 0) {                                // crit notice lives here now (was a top-screen toast)
        float a = critFlash > 20 ? 1.0f : critFlash / 20.0f;
        uiGlow(135, ly + 7, 44, C2D_Color32(255, 120, 60, 255), 0.6f * a);
        uiText(UI_CENTER, 135, ly - 1, 0.44f, uiFade((critFlash / 6) % 2 ? uiCol(UIC_GOLD) : C2D_Color32(255, 250, 200, 255), a), critCount > 1 ? "Crit x%d!" : "Crit!", critCount);
        ly += 16;
        act++;
    }
    for (int k = 0; k < NUM_PKINDS; k++) act += potFrames[k] > 0;
    act += wxNow() != TOWNWX_NONE;
    float step = act <= 2 ? 24 : 13;                    // two fit with their pictures' names over the time, more go one per line
    for (int k = 0; k < NUM_PKINDS && ly + step <= Y + 73; k++) {
        if (potFrames[k] <= 0) continue;
        int secs = potFrames[k] / 60;
        if (step > 13) {
            uiTextFit(UI_LEFT, 97, ly, 0.36f, 76, uiCol(UIC_TEXT), "%s", KIND_LABELS[k]);
            uiText(UI_LEFT, 97, ly + 11, 0.36f, uiCol(UIC_GOLD), "x%d", potMult[k]);
            uiText(UI_RIGHT, 173, ly + 11, 0.36f, uiCol(UIC_DIM), "%d:%02d", secs / 60, secs % 60);
        } else {
            uiText(UI_RIGHT, 173, ly, 0.33f, uiCol(UIC_DIM), secs >= 60 ? "%dm" : "%ds", secs >= 60 ? secs / 60 : secs);
            uiTextFit(UI_LEFT, 97, ly, 0.33f, 58, uiCol(UIC_TEXT), "%s", KIND_LABELS[k]);
        }
        ly += step;
    }
    if (wxNow() != TOWNWX_NONE && ly + 13 <= Y + 75) {
        u32 wc;
        wxTag(wxNow(), &wc);
        uiTextFit(UI_LEFT, 97, ly, 0.36f, 76, wc, "%s", wxEventName(wxNow()));
        ly += 13;
    }
    if (act == 0) uiText(UI_LEFT, 97, Y + 21, 0.36f, uiCol(UIC_DIM), "No potions");
    int tier = comboTier();
    if (comboFlash > 0) {                               // just filled up: said here, not on the top screen
        float a = comboFlash > 20 ? 1.0f : comboFlash / 20.0f;
        uiGlow(135, Y + 84, 46, C2D_Color32(255, 150, 60, 255), 0.6f * a);
        uiTextFit(UI_CENTER, 135, Y + 72, 0.44f, 78, (comboFlash / 6) % 2 ? uiCol(UIC_GOLD) : C2D_Color32(255, 250, 200, 255), "Max combo!");
    } else {
        uiText(UI_LEFT, 97, Y + 74, 0.36f, uiCol(UIC_DIM), "Combo");
        uiText(UI_RIGHT, 173, Y + 73, 0.40f, tier ? uiCol(UIC_GOLD) : uiCol(UIC_DIM), "x%d.%d", COMBO_PCT[tier] / 100, COMBO_PCT[tier] % 100 / 10);
    }
    uiBar(97, Y + 87, 76, comboMeter / COMBO_MAX, tier == NUM_COMBO_TIERS - 1 ? C2D_Color32(255, 120, 60, 255) : C2D_Color32(255, 215, 80, 255));

    int qi = -1;                                        // one to claim, else the first open daily, else the Big Job
    for (int i = NUM_QUESTS - 1; i >= 0; i--) if (!quests[i].claimed) qi = i;
    for (int i = NUM_QUESTS - 1; i >= 0; i--) if (questReady(i)) qi = i;
    bool ready = qi >= 0 && questReady(qi);
    uiCard(181, Y, 88, H, ready ? "Quest done" : qi == QUEST_BIG ? "Big Job" : "Quest", qi >= 0 ? questIcon(&quests[qi]) : UI_IC_SCROLL, ready);
    if (qi >= 0) {
        const Quest* q = &quests[qi];
        char d[64];
        describeQuest(q, d, sizeof d);
        uiTextWrap(187, Y + 20, 78, 0.36f, 13, uiCol(UIC_TEXT), 4, d);
        if (ready) uiHint(225, Y + 73, UI_CENTER, "Claim it");
        else       uiTextFit(UI_CENTER, 225, Y + 73, 0.36f, 76, uiCol(UIC_DIM), "%s / %s", moneyStr(q->prog), moneyStr(q->goal));
        uiBar(187, Y + 87, 76, q->goal > 0 ? (float)q->prog / (float)q->goal : 0, ready ? uiCol(UIC_GOLD) : qi == QUEST_BIG ? purple() : uiCol(UIC_GOOD));
    } else {
        uiIcon(UI_IC_CHECK, 209, Y + 32, 2.0f, 1.0f);
        uiTextWrap(190, Y + 70, 72, 0.36f, 13, uiCol(UIC_DIM), 2, "All done today");
    }
}

// The cave from top to bottom: you, your teammates, the cart, the bosses. On the right this
// floor's ores, the next boss and the cart.
#define MAP_X 40
#define MAP_Y 28
#define MAP_W 64
#define MAP_H 206
static float mapY(float f) {                            // floor (0 = in town) -> y on the map
    float k = (f - cave()->minFloor) / (maxFloor() - cave()->minFloor);
    return floorf(MAP_Y + 8 + (MAP_H - 16) * (k < 0 ? 0 : k > 1 ? 1 : k));     // (room for half an icon at both ends)
}
static void drawMapPage(void) {
    char t[40];
    infoHead("Cave Map", UI_IC_STAIRS);
    uiText(UI_RIGHT, RAIL_X - 7, 3, 0.42f, uiCol(UIC_GOLD), "%s", cave()->name);

    // ---- the shaft, in the walls of the caves it goes through ----
    int first = cave()->minFloor, last = maxFloor();
    rect(MAP_X - 3, MAP_Y - 2, MAP_W + 6, MAP_H + 4, 10, 8, 14, 255);
    for (int r = 0; r * 16 < MAP_H; r++) {
        int f = first + r * 16 * (last - first) / (MAP_H - 16);
        if (f > last) f = last;
        float y = r * 16 + 16 > MAP_H ? MAP_Y + MAP_H - 16 : MAP_Y + r * 16;
        for (int c = 0; c < 4; c++) drawBackWall(curCave, f, MAP_X + c * 16, y, c, r, 7);
    }
    float dig = mapY(floorNum);
    rect(MAP_X, dig, MAP_W, MAP_Y + MAP_H - dig, 0, 0, 0, 130);                 // not dug yet
    rect(MAP_X + 22, MAP_Y, 20, dig - MAP_Y, 14, 10, 16, 235);
    for (float y = MAP_Y + 3; y + 2 <= dig; y += 6) rect(MAP_X + 24, y, 16, 2, 100, 72, 46, 255);
    rect(MAP_X + 26, MAP_Y, 2, dig - MAP_Y, 140, 140, 150, 255);
    rect(MAP_X + 36, MAP_Y, 2, dig - MAP_Y, 140, 140, 150, 255);
    uiGlow(MAP_X + 32, dig, 22, uiCol(UIC_GOLD), 0.5f + 0.2f * sinf(uiFrame() * 0.08f));
    rect(MAP_X, dig - 1, MAP_W, 2, 255, 215, 90, 255);
    uiText(UI_RIGHT, MAP_X - 6, MAP_Y - 3, 0.36f, uiCol(UIC_DIM), "Top");
    for (int f = BOSS_EVERY; f <= last; f += BOSS_EVERY) {
        bool beaten = f < floorNum || (f == floorNum && !bossActive);
        float y = mapY(f) - 8;
        uiText(UI_RIGHT, MAP_X - 6, y + 1, 0.36f, beaten ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), "%d", f);
        uiIcon(beaten ? UI_IC_CHECK : UI_IC_SKULL, MAP_X + 46, y, 1.0f, 1.0f);
    }
    uiIcon(UI_IC_CART, MAP_X + 24, mapY(c3FloorAt(&g3, cart3dZ())) - 8, 1.0f, 1.0f);
    for (int i = 0; i < C3_MATES; i++) {                 // teammates: a pointer in their color
        if (!g3.mate[i].on) continue;
        float y = mapY(c3FloorAt(&g3, g3.mate[i].z)), x = MAP_X + MAP_W + 1 + i * 6;
        u32 c = coopMateColor(i);
        for (int k = 0; k < 5; k++) C2D_DrawRectSolid(x + k, y - k, 0, 1, k * 2 + 1, c);
    }
    uiIcon(UI_IC_MINER, MAP_X + 4, mapY(c3FloorAt(&g3, c3p.z)) - 8 + (uiFrame() / 20) % 2, 1.0f, 1.0f);   // you

    // ---- the floor you're digging: the blocks left of each ore, priciest first ----
    int left[NUM_TYPES] = { 0 }, ore[NUM_TYPES], n = 0;
    snprintf(t, sizeof t, goldenFloor ? "Golden floor %d" : "Floor %d", floorNum);
    uiCard(124, 26, 145, 92, t, UI_IC_PICK, goldenFloor && !floorCleared);
    for (int y = 0; y < floorRows(); y++)
        for (int x = 0; x < COLS; x++)
            if (grid[y][x] != EMPTY && !inBoss(x, y) && !(x == chestX && y == chestY)) left[grid[y][x]]++;
    for (int k = 0; k < NUM_TYPES; k++) if (left[k] > 0) ore[n++] = k;
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && BLOCKS[ore[j]].value > BLOCKS[ore[j - 1]].value; j--) { int k = ore[j]; ore[j] = ore[j - 1]; ore[j - 1] = k; }
    int slot = 0;
    if (chestX >= 0) { uiIcon(UI_IC_CHEST, 129, 47, 1.0f, 1.0f); uiTextFit(UI_LEFT, 147, 50, 0.36f, 27, uiCol(UIC_GOLD), "Chest"); slot = 1; }
    for (int i = 0; i < n && slot < 6; i++, slot++) {
        float x = 130 + (slot % 3) * 46, y = 48 + (slot / 3) * 21;
        if (slot == 5 && i < n - 1) { uiText(UI_LEFT, x + 2, y + 2, 0.36f, uiCol(UIC_DIM), "+%d", n - i); break; }
        rect(x - 1, y - 1, 17, 17, 0, 0, 0, 150);
        drawOreBlock(ore[i], x, y, 100, 0);
        uiText(UI_LEFT, x + 18, y + 2, 0.36f, uiCol(UIC_TEXT), "%d", left[ore[i]]);
    }
    if (n == 0 && chestX < 0) uiText(UI_CENTER, 196, 58, 0.40f, uiCol(UIC_DIM), bossActive ? "Only the boss" : "Floor cleared");
    int tier = comboTier();
    if (comboFlash > 0) uiText(UI_LEFT, 130, 92, 0.36f, (comboFlash / 6) % 2 ? uiCol(UIC_GOLD) : C2D_Color32(255, 250, 200, 255), "Max combo!");
    else {
        float cw = uiText(UI_LEFT, 130, 92, 0.36f, uiCol(UIC_DIM), "Combo");
        uiText(UI_LEFT, 134 + cw, 92, 0.36f, tier ? uiCol(UIC_GOLD) : uiCol(UIC_DIM), "x%d.%d", COMBO_PCT[tier] / 100, COMBO_PCT[tier] % 100 / 10);
    }
    uiText(UI_RIGHT, 263, 92, 0.36f, uiCol(UIC_DIM), "%d left", targetsLeft);
    infoBar(130, 107, 133, comboMeter / COMBO_MAX, tier == NUM_COMBO_TIERS - 1 ? C2D_Color32(255, 120, 60, 255) : C2D_Color32(255, 215, 80, 255));

    // ---- the boss: the fight, the rematch, or the next one ----
    int next = (floorNum / BOSS_EVERY + 1) * BOSS_EVERY;
    if (bossActive) {
        int secs = (bossClock + 59) / 60;
        uiCard(124, 121, 145, 54, "Boss fight", UI_IC_SKULL, true);
        if (bossClockOn) uiText(UI_RIGHT, 264, 122, 0.36f, secs <= BOSS_WARN_SECS ? uiCol(UIC_BAD) : uiCol(UIC_TEXT), "%d:%02d", secs / 60, secs % 60);
        float bw = uiText(UI_RIGHT, 263, 141, 0.36f, uiCol(UIC_GLOW), "%d%%", (int)((bossHp * 100 + bossMaxHp - 1) / (bossMaxHp > 0 ? bossMaxHp : 1)));
        uiTextFit(UI_LEFT, 130, 141, 0.40f, 128 - bw, uiCol(UIC_TEXT), "Giant %s", BLOCKS[bossType].name);
        infoBar(130, 160, 133, bossMaxHp > 0 ? (float)bossHp / (float)bossMaxHp : 0, uiCol(UIC_BAD));
    } else if (bossRetryReady()) {
        uiCard(124, 121, 145, 54, "Rematch", UI_IC_SKULL, true);
        uiText(UI_LEFT, 130, 141, 0.40f, uiCol(UIC_TEXT), "Floor %d boss", bossBackFloor);
        uiTextFit(UI_LEFT, 130, 157, 0.36f, 133, uiCol(UIC_GOLD), "Ring the Boss Gong");
    } else if (next > last) {
        uiCard(124, 121, 145, 54, "Bosses", UI_IC_SKULL, false);
        uiTextFit(UI_LEFT, 130, 147, 0.40f, 133, uiCol(UIC_GOOD), "All beaten here!");
    } else {
        uiCard(124, 121, 145, 54, "Next boss", UI_IC_SKULL, false);
        uiText(UI_LEFT, 130, 141, 0.40f, uiCol(UIC_TEXT), "Floor %d", next);
        uiText(UI_RIGHT, 263, 141, 0.36f, uiCol(UIC_DIM), "%d to go", next - floorNum);
        infoBar(130, 160, 133, (float)(floorNum % BOSS_EVERY) / BOSS_EVERY, uiCol(UIC_BAD));
    }

    uiCard(124, 178, 145, 58, "Mine Cart", UI_IC_CART, false);
    cartWhere(t, sizeof t);
    uiTextFit(UI_LEFT, 130, 198, 0.40f, 133, uiCol(UIC_TEXT), "%s", t);
    uiTextFit(UI_LEFT, 130, 215, 0.36f, 133, uiCol(UIC_DIM), "Town to floor %d: %d s", floorNum, cart3dRideSecs(&g3));
}

// Bag page layout: the fill bar, a grid of ore slots (icon + how many), a card about the picked ore, the Mine Cart switch.
// Names and prices only show on the card, where there's room for them: a slot is too small.
#define BAG_COLS     6
#define BAG_SLOTS    18              // 3 rows; more kinds go on a next page
#define BAG_X        4
#define BAG_Y        42
#define BAG_DX       44
#define BAG_DY       41
#define BAG_W        43
#define BAG_H        40
#define BAG_PAGE_X   222             // the page button, next to the bar (only with more than BAG_SLOTS kinds)
#define BAG_PAGE_W   46
#define BAG_CARD_Y   166
#define BAG_SELL_Y   199             // the picked ore's own cart switch, at the bottom of its card
#define BAG_CART_Y   221
static int bagSel;                   // the picked ore (an ore type; when it's gone: your most valuable stack)
static int bagPage;
static int bagPages(int n) { return n > BAG_SLOTS ? (n + BAG_SLOTS - 1) / BAG_SLOTS : 1; }
static const char* countStr(int n) { // how many, never more than 4 characters
    static char b[16];
    if (n < 10000)        snprintf(b, sizeof b, "%d", n);
    else if (n < 1000000) snprintf(b, sizeof b, "%dK", n / 1000);
    else                  snprintf(b, sizeof b, "%dM", n / 1000000);
    return b;
}
static void drawOre2x(int ore, float x, float y) {                       // an ore at double size (30 x 30)
    C2D_ViewScale(2, 2);
    drawOreBlock(ore, x / 2, y / 2, 100, 0);
    C2D_ViewReset();
}
static int bagPicked(const int* held, int n) {                           // the slot the card is about, -1: empty bag
    for (int i = 0; i < n; i++) if (held[i] == bagSel) return i;
    return n > 0 ? (bagPage < bagPages(n) ? bagPage : bagPages(n) - 1) * BAG_SLOTS : -1;
}
// The gem pouch: the button next to the title swaps the ore for your Perfect gems (they take no Bag space)
#define BAG_GEM_X    58
#define BAG_GEM_W    56
static bool bagGems;                 // showing the pouch
static int  bagGemSel;               // the picked gem (an ore type)
static bool bagGemsKnown(void) { return gemTipSeen || gemIntroSeen || statGems > 0; }     // no button before you've heard of gems
static int bagGemList(int* out) {    // the gems of the worlds you've opened, in tool order, and any you hold
    int n = 0;
    for (int i = 1; i < NUM_PICKS; i++) {
        int o = PICKS[i].gem[0];
        bool in = false;
        for (int k = 0; k < n; k++) in |= out[k] == o;
        if (!in && PICKS[i].gem[1] > 0 && (gemsCut[o] > 0 || rebirths >= gemWorld(o) || cavesAllCheat)) out[n++] = o;
    }
    return n < BAG_SLOTS ? n : BAG_SLOTS;
}
static int bagGemPicked(const int* gems, int n) {
    for (int i = 0; i < n; i++) if (gems[i] == bagGemSel) return i;
    int nx = nextPickIn(curCave);                         // nothing picked: what your next tool needs
    for (int i = 0; i < n; i++) if (nx >= 0 && gems[i] == PICKS[nx].gem[0]) return i;
    return 0;
}
static bool bagTouch(touchPosition t) {
    int held[NUM_TYPES], n = heldOres(held, NUM_TYPES);
    if (bagGemsKnown() && inRect(t, BAG_GEM_X - 6, 0, BAG_GEM_W + 12, 22)) { bagGems = !bagGems; playSfx(SFX_TAB); return true; }
    if (bagGems && bagGemsKnown()) {
        int gems[NUM_TYPES], g = bagGemList(gems), cx = (t.px - BAG_X) / BAG_DX, cy = (t.py - BAG_Y) / BAG_DY;
        if (t.px < BAG_X || t.py < BAG_Y || cx >= BAG_COLS || cy >= BAG_SLOTS / BAG_COLS || cy * BAG_COLS + cx >= g) return false;
        bagGemSel = gems[cy * BAG_COLS + cx];
        playSfx(SFX_CURSOR);
        return true;
    }
    if (upgradeLevel[UP_CART] > 0 && inRect(t, 0, BAG_CART_Y - 2, RAIL_X, 240 - BAG_CART_Y + 2)) { cartToggle(); return true; }
    if (upgradeLevel[UP_CART] > 0 && n > 0 && inRect(t, 0, BAG_SELL_Y - 4, RAIL_X, BAG_CART_Y - 2 - BAG_SELL_Y + 4)) {
        bagSel = held[bagPicked(held, n)];               // it stays the picked one, whatever the cart sells next
        cartOreToggle(bagSel);
        return true;
    }
    if (bagPages(n) > 1 && inRect(t, BAG_PAGE_X - 4, 22, BAG_PAGE_W + 8, BAG_Y - 22)) {
        bagPage = (bagPage + 1) % bagPages(n);
        bagSel = held[bagPage * BAG_SLOTS];              // the card follows to the new page
        playSfx(SFX_TAB);
        return true;
    }
    if (t.px < BAG_X || t.py < BAG_Y) return false;
    int cx = (t.px - BAG_X) / BAG_DX, cy = (t.py - BAG_Y) / BAG_DY, i = bagPage * BAG_SLOTS + cy * BAG_COLS + cx;
    if (cx >= BAG_COLS || cy >= BAG_SLOTS / BAG_COLS || i >= n) return false;
    if (held[i] != bagSel) { bagSel = held[i]; playSfx(SFX_CURSOR); }
    return true;
}

static void drawBagGems(void) {
    int gems[NUM_TYPES], n = bagGemList(gems), sel = bagGemPicked(gems, n), total = 0;
    for (int t = 0; t < NUM_TYPES; t++) total += gemsCut[t];
    uiText(UI_RIGHT, RAIL_X - 7, 3, 0.44f, uiCol(UIC_GOLD), "%d Perfect", total);
    uiTextFit(UI_CENTER, RAIL_X / 2, 24, 0.40f, RAIL_X - 16, uiCol(UIC_DIM), "Your gem pouch takes no Bag space");
    for (int i = 0; i < BAG_SLOTS; i++) {
        float x = BAG_X + (i % BAG_COLS) * BAG_DX, y = BAG_Y + (i / BAG_COLS) * BAG_DY;
        if (i >= n) { uiWell(x, y, BAG_W, BAG_H); continue; }
        const BlockInfo* b = &BLOCKS[gems[i]];
        bool have = gemsCut[gems[i]] > 0;
        uiRow(x, y, BAG_W, BAG_H, i == sel);
        if (have) uiGlow(x + 21, y + 16, 22, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), 0.55f);
        drawGem(gems[i], x + 21, y + 15, 11.5f, 7, 0, have ? 1.0f : 0.28f);
    }
    for (int i = 0; i < n; i++) {                         // you have / your tools still take, or a tick
        float x = BAG_X + (i % BAG_COLS) * BAG_DX, y = BAG_Y + (i / BAG_COLS) * BAG_DY;
        int want = gemWant(gems[i]), have = gemsCut[gems[i]];
        if (want + have > 0) uiText(UI_CENTER, x + 21, y + 26, 0.36f, want ? uiCol(UIC_TEXT) : uiCol(UIC_GOOD), "%d/%d", have, want + have);
        else uiIcon(UI_IC_CHECK, x + 13, y + 24, 1.0f, 1.0f);
    }
    uiRow(3, BAG_CARD_Y, RAIL_X - 7, 53, false);
    if (sel < n) {
        int t = gems[sel], tool = gemToolFor(t), want = gemWant(t);
        float y = BAG_CARD_Y + 2, r = RAIL_X - 11;
        uiSocket(7, BAG_CARD_Y + 5, 43);
        drawGem(t, 28, BAG_CARD_Y + 26, 16, 7, 0, 1);
        float w = uiText(UI_RIGHT, r, y, 0.50f, uiCol(UIC_GOLD), "x%d", gemsCut[t]);
        uiTextFit(UI_LEFT, 56, y, 0.50f, r - w - 62, uiCol(UIC_TITLE), "Perfect %s", BLOCKS[t].name);
        if (tool >= 0) uiTextFit(UI_LEFT, 56, y + 17, 0.40f, r - 56, uiCol(UIC_TEXT), "%s takes %d", PICKS[tool].name, PICKS[tool].gem[1]);
        else uiTextFit(UI_LEFT, 56, y + 17, 0.40f, r - 56, uiCol(UIC_GOOD), "You have every tool that takes it");
        uiTextFit(UI_LEFT, 56, y + 33, 0.36f, r - 56, uiCol(UIC_DIM), want ? "Opal cuts it from %d %s ore" : "Opal pays double for a Perfect one", GEM_ORE, BLOCKS[t].name);
    }
    uiTextFit(UI_CENTER, RAIL_X / 2, BAG_CART_Y + 1, 0.40f, RAIL_X - 16, uiCol(UIC_DIM), "Cut gems at the Gem Cutter in town");
}
static void drawBagPage(void) {
    int used = backpackCount(), cap = backpackCap();
    bool full = used >= cap;
    int held[NUM_TYPES], n = heldOres(held, NUM_TYPES), pages = bagPages(n);
    if (bagPage >= pages) bagPage = pages - 1;
    const bool cart = upgradeLevel[UP_CART] > 0;
    int sel = bagPicked(held, n);
    double sum = 0;
    for (int i = 0; i < n; i++) sum += (double)worthOf(held[i], inventory[held[i]]);

    // what the bag is worth, how full it is
    infoHead("Bag", UI_IC_BAG);
    if (bagGemsKnown()) {
        uiMini(BAG_GEM_X, 3, BAG_GEM_W, 16, "Gems", UI_IC_GEM, bagGems ? UIB_ON : UIB_IDLE);
        if (bagGems) { drawBagGems(); return; }
    }
    float w = uiTextFit(UI_RIGHT, RAIL_X - 7, 3, 0.44f, 130, uiCol(UIC_GOOD), "$%s", moneyStr(sellTotal()));
    uiIcon(UI_IC_COIN, floorf(RAIL_X - 7 - w - 19), 2, 1.0f, 1.0f);
    float bw = pages > 1 ? BAG_PAGE_X - 8 : RAIL_X - 8;
    uiBar(4, 25, bw, cap > 0 ? (float)used / cap : 0, full ? C2D_Color32(255, 150, 60, 255) : uiCol(UIC_GLOW));
    uiTextFit(UI_CENTER, 4 + bw / 2, 24, 0.40f, bw - 16, uiCol(UIC_TEXT), full ? "%d / %d  -  Full! Time to sell" : "%d / %d", used, cap);
    if (pages > 1) {
        char l[16];
        snprintf(l, sizeof l, "%d/%d >", bagPage + 1, pages);
        uiMini(BAG_PAGE_X, 24, BAG_PAGE_W, 16, l, -1, UIB_IDLE);
    }

    // the ore, your most valuable stack first: all the slots, then the ore, then the numbers (fewer texture switches)
    const int first = bagPage * BAG_SLOTS;
    for (int i = 0; i < BAG_SLOTS; i++) {
        float x = BAG_X + (i % BAG_COLS) * BAG_DX, y = BAG_Y + (i / BAG_COLS) * BAG_DY;
        if (first + i >= n) { uiWell(x, y, BAG_W, BAG_H); continue; }
        const BlockInfo* b = &BLOCKS[held[first + i]];
        bool on = first + i == sel;
        uiRow(x, y, BAG_W, BAG_H, on);
        uiGlow(x + 21, y + 18, 22, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), on ? 0.75f : 0.35f);
    }
    for (int i = 0; i < BAG_SLOTS && first + i < n; i++) {
        float x = BAG_X + (i % BAG_COLS) * BAG_DX, y = BAG_Y + (i / BAG_COLS) * BAG_DY;
        rect(x + 5, y + 2, 32, 32, 0, 0, 0, 170);
        drawOre2x(held[first + i], x + 6, y + 3);
    }
    for (int i = 0; i < BAG_SLOTS && first + i < n; i++) {
        float x = BAG_X + (i % BAG_COLS) * BAG_DX, y = BAG_Y + (i / BAG_COLS) * BAG_DY;
        const char* c = countStr(inventory[held[first + i]]);
        float cw = fontWidthC(c, 0.44f, uiCol(UIC_TEXT));
        rect(floorf(x + BAG_W - 6 - cw), y + 23, cw + 4, 14, 8, 6, 12, 190);
        uiText(UI_RIGHT, x + BAG_W - 4, y + 21, 0.44f, uiCol(UIC_TEXT), "%s", c);
        if (coopTradeLocked(held[first + i]) > 0) uiIcon(UI_IC_LOCK, x + 1, y, 1.0f, 1.0f);
        if (cart && !cartSells(held[first + i])) {        // the cart leaves this one in your bag
            rect(x + BAG_W - 18, y + 2, 16, 16, 8, 6, 12, 190);
            uiIcon(UI_IC_BAG, x + BAG_W - 18, y + 2, 1.0f, cartOn ? 1.0f : 0.5f);
        }
    }

    // the picked ore
    uiRow(3, BAG_CARD_Y, RAIL_X - 7, 53, false);
    if (sel >= 0) {
        int t = held[sel], locked = coopTradeLocked(t);
        long long worth = worthOf(t, inventory[t]);
        const BlockInfo* b = &BLOCKS[t];
        uiSocket(7, BAG_CARD_Y + 5, 43);
        uiGlow(28, BAG_CARD_Y + 26, 26, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), 0.55f + 0.1f * sinf(uiFrame() * 0.06f));
        drawOre2x(t, 14, BAG_CARD_Y + 11);
        float r = RAIL_X - 11, y = BAG_CARD_Y + 2;
        w = uiText(UI_RIGHT, r, y, 0.50f, uiCol(UIC_GOLD), "x%s", countStr(inventory[t]));
        uiTextFit(UI_LEFT, 56, y, 0.50f, r - w - 62, uiCol(UIC_TITLE), "%s", b->name);
        float y2 = y + (cart ? 15 : 18);
        w = uiText(UI_RIGHT, r, y2, 0.44f, uiCol(UIC_GOOD), "$%s", moneyStr(worth));
        if (cart && locked > 0) uiTextFit(UI_LEFT, 56, y2, 0.40f, r - w - 62, uiCol(UIC_GOLD), "%s held for trade", countStr(locked));
        else uiTextFit(UI_LEFT, 56, y2, 0.40f, r - w - 62, uiCol(UIC_DIM), "$%s each", moneyStr(worthOf(t, 1)));
        if (gemCuttable(t) && bagGemsKnown()) gemIcon(t, 36, BAG_CARD_Y + 34, 1.0f, 1.0f);           // Opal can cut this one
        float share = sum > 0 ? (float)((double)worth / sum) : 0;
        if (cart) {                                       // does the cart sell this one? Tap to change it
            bool sells = cartSells(t);
            float a = cartOn ? 1.0f : 0.5f, tw = RAIL_X - 39 - 6 - 74;
            uiIcon(sells ? UI_IC_CART : UI_IC_BAG, 55, BAG_SELL_Y + 1, 1.0f, a);
            u32 c = !cartOn ? uiCol(UIC_DIM) : sells ? uiCol(UIC_GOOD) : uiCol(UIC_GOLD);
            if (!sells && cartRule[t] == CART_AUTO && PICKS[nextPickIn(curCave)].gem[0] == t)
                uiTextFit(UI_LEFT, 74, BAG_SELL_Y + 1, 0.40f, tw, c, "Cart keeps %d to cut gems", cartToolNeed(t));
            else if (!sells && cartRule[t] == CART_AUTO)
                uiTextFit(UI_LEFT, 74, BAG_SELL_Y + 1, 0.40f, tw, c, "Cart keeps %d for your %s", cartToolNeed(t), PICKS[nextPickIn(curCave)].drill ? "drill" : "pickaxe");
            else uiTextFit(UI_LEFT, 74, BAG_SELL_Y + 1, 0.40f, tw, c, sells ? "Cart sells this ore" : "Cart keeps this ore");
            uiSwitch(RAIL_X - 39, BAG_SELL_Y, sells);
        }
        else if (locked > 0) uiTextFit(UI_LEFT, 56, y + 34, 0.36f, r - 56, uiCol(UIC_GOLD), "%s held for your trade", countStr(locked));
        else {
            w = uiText(UI_RIGHT, r, y + 34, 0.36f, uiCol(UIC_DIM), share < 0.01f ? "under 1%% of the value" : "%d%% of the value", (int)(share * 100 + 0.5f));
            infoBar(56, y + 39, floorf(r - w - 62), share, uiCol(UIC_GOOD));
        }
    } else {
        uiIcon(UI_IC_PICK, 14, BAG_CARD_Y + 10 + floorf(sinf(uiFrame() * 0.06f) * 2), 2.0f, 1.0f);
        uiText(UI_LEFT, 56, BAG_CARD_Y + 8, 0.50f, uiCol(UIC_TITLE), "Nothing in here yet");
        uiText(UI_LEFT, 56, BAG_CARD_Y + 27, 0.40f, uiCol(UIC_DIM), "Go dig up some ore!");
    }

    // the Mine Cart: tap or SELECT
    if (upgradeLevel[UP_CART] > 0) {
        uiIcon(UI_IC_CART, 6, BAG_CART_Y + 1, 1.0f, cartOn ? 1.0f : 0.5f);
        uiTextFit(UI_LEFT, 26, BAG_CART_Y + 1, 0.40f, 150, cartOn ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), cartOn ? "Cart sells when full" : "Mine Cart is off");
        uiHint(RAIL_X - 42, BAG_CART_Y + 2, UI_RIGHT, "{SELECT}");
        uiSwitch(RAIL_X - 39, BAG_CART_Y, cartOn);
    } else uiHint(RAIL_X / 2, BAG_CART_Y + 1, UI_CENTER, "{R}Look inside on the top screen");
}

static void drawQuestsPage(void) {
    infoHead("Quests", UI_IC_SCROLL);
    int s = secsToNewDay();
    float w = uiText(UI_RIGHT, RAIL_X - 7, 4, 0.40f, uiCol(UIC_DIM), "New in %dh %02dm", s / 3600, (s / 60) % 60);
    uiIcon(UI_IC_CLOCK, floorf(RAIL_X - 7 - w - 18), 2, 1.0f, 1.0f);
    for (int i = 0; i < NUM_QUESTS; i++) {
        const Quest* q = &quests[i];
        bool big = i == QUEST_BIG, ready = questReady(i);
        float y = 25 + i * 49, h = big ? 63 : 47, ty = y + 2;
        if (big) {                                            // the week's contract
            char t[32], title[48];
            bigJobEnds(t, sizeof t);
            snprintf(title, sizeof title, "Big Job: %s", bigJobTitle(q));
            uiCard(3, y, RAIL_X - 6, h, NULL, UI_IC_STAR, !q->claimed);
            uiText(UI_LEFT, 23, y + 1, 0.40f, uiCol(UIC_GOLD), "%s", title);
            uiText(UI_RIGHT, RAIL_X - 9, y + 1, 0.36f, uiCol(UIC_DIM), "%s", t);
            ty = y + 17;
        } else uiRow(3, y, RAIL_X - 6, h, ready);
        uiSocket(7, floorf(ty + (big ? 5 : 5)), 34);
        if (ready) uiGlow(24, ty + 22, 24, uiCol(UIC_GOLD), 0.55f + 0.2f * sinf(uiFrame() * 0.1f));
        uiIcon(questIcon(q), 16, ty + 14, 1.0f, q->claimed ? 0.35f : 1.0f);
        if (q->claimed || ready) uiIcon(UI_IC_CHECK, 28, ty + 25, 1.0f, 1.0f);
        char d[64], a[24], b[24];
        describeQuest(q, d, sizeof d);
        uiTextFit(UI_LEFT, 47, ty, 0.42f, 214, q->claimed ? uiCol(UIC_OFF) : uiCol(UIC_TEXT), "%s", d);
        fmtNum(a, sizeof a, q->prog); fmtNum(b, sizeof b, q->goal);
        uiBar(46, ty + 15, 138, q->goal > 0 ? (float)q->prog / (float)q->goal : 0, q->claimed ? uiCol(UIC_OFF) : ready ? uiCol(UIC_GOLD) : big ? purple() : uiCol(UIC_GOOD));
        uiTextFit(UI_LEFT, 189, ty + 15, 0.36f, 74, uiCol(UIC_DIM), "%s / %s", a, b);
        if (q->claimed) uiText(UI_LEFT, 47, ty + 30, 0.36f, uiCol(UIC_OFF), big ? "Claimed. The next one comes on Monday" : "Claimed");
        else if (ready) uiText(UI_LEFT, 47, ty + 30, 0.36f, uiCol(UIC_GOLD), "Done! Claim it at the Quest Board");
        else if (q->cash > 0) {
            fmtNum(a, sizeof a, questCash(q));
            float x = 47;
            uiIcon(UI_IC_COIN, x - 2, ty + 28, 1.0f, 1.0f);
            x += 16 + uiText(UI_LEFT, x + 16, ty + 30, 0.36f, uiCol(UIC_GOOD), "$%s", a);
            if (big) {
                drawShard(x + 13, ty + 36, 1.0f, 255);
                uiText(UI_LEFT, x + 21, ty + 30, 0.36f, purple(), "%d Star Shards", q->shards);
            }
        }
        else if (q->recipe >= 0) { uiIcon(UI_IC_POTION, 45, ty + 28, 1.0f, 1.0f); uiText(UI_LEFT, 63, ty + 30, 0.36f, purple(), "Potion ingredients"); }
    }
}

// Pets page layout: the Mining / Following switch, then one row per adopted pet with Call / Rest
#define PM_Y        25
#define PM_H        20
#define PM_MINE_X   48
#define PM_FOLLOW_X 158
#define PM_W        108
#define PET_ROW_Y   58
#define PET_ROW_H   35
#define PET_CALL_X  184
#define PET_REST_X  227
#define PET_BTN_W   40
#define PET_BTN_H   21
#define PET_STYLE_X 137          // Style: its tricks + outfits
#define PET_STYLE_W 42
#define PET_SCROLL_X 62          // the page's up / down arrows (next to the title) when the rows don't fit
#define PET_SCROLL_W 30
static int petScroll;           // adopted pets scrolled past at the top of the list
static bool petOut(int i) { return i == petActive || (petSlot2 && i == petActive2); }
static int petRowsFit(void) { return (infoBottom() - PET_ROW_Y + 2) / PET_ROW_H; }
static int petScrollMax(void) {
    int n = 0;
    for (int k = 0; k < NUM_PETS; k++) if (petOwned[k]) n++;
    return n > petRowsFit() ? n - petRowsFit() : 0;
}
// the y of pet i's row (-1 = not shown: not adopted, scrolled away, or no room)
static float petRowY(int i) {
    if (petScroll > petScrollMax()) petScroll = petScrollMax();
    if (petScroll < 0) petScroll = 0;
    float y = PET_ROW_Y;
    int skip = petScroll;
    for (int k = 0; k < NUM_PETS; k++) {
        if (!petOwned[k]) continue;
        if (skip > 0) { if (k == i) return -1; skip--; continue; }
        if (y + PET_ROW_H - 2 > infoBottom()) return -1;
        if (k == i) return y;
        y += PET_ROW_H;
    }
    return -1;
}


// ---- Style: one pet's tricks (left) and outfits (right) ----
#define PS_TRICK_Y(i) (42 + (i) * 39)
#define PS_CELL_X(i)  (114 + ((i) % 3) * 51)
#define PS_CELL_Y(i)  (41 + ((i) / 3) * 37)
static void drawAccIcon(float x, float y, int k) {       // 12 pixels of 2 wide, up to 10 high, bottom-aligned in 24 x 20
    static const char* const ART[ACC_N][10] = {
        { "..aa....aa..", "...aa..aa...", "....aaaa....", ".....aa.....", "....aaaa....", "...aa..aa...", "..aa....aa..", 0 },
        { "....RRRR....", "..RRWRRWRR..", ".RWRRRWRRRR.", ".RRRWRRRWRR.", "rrrrrrrrrrrr", "..........rR", ".........RR.", "..........R.", 0 },
        { "BB........BB", "BBBB....BBBB", "BWBBBbbBBBWB", "BBBBBbbBBBBB", "BBWB....BWBB", "BB........BB", 0 },
        { ".....YY.....", "....YWWY....", ".....PP.....", "....WPPC....", "....PPCC....", "...PPCWW....", "...PCWWPP...", "..CCWWPPC...", "..CWWPPCCW..", ".YYYYYYYYYY." },
        { "KKKKKKKKKKKK", "KWKKK..KWKKK", "KKWKK..KKWKK", ".KKK....KKK.", 0 },
        { "....GYYG....", "..GGYYGGGG..", ".GGSSSGGGGG.", ".GSYYYSGGGG.", ".GSYYYSGGGG.", "gggggggggggg", 0 },
        { "..P..W..V...", ".PYPWYWVYV..", "..P..W..V...", ".NNNNNNNNNN.", "N.N.NN.N.NN.", 0 },
        { "G..........Y", "Y..........G", ".G........Y.", ".Y........G.", "..GY....YG..", "....GYGY....", "....GGGG....", "....GCCG....", "....GWCG....", "....GGGG...." },
        { "....LLLL..R.", "...LLLLLL.R.", "...LLLLLLR..", "...llllllR..", "LLLLLLLLLLLL", ".llllllllll.", 0 },
        { "........VV..", ".....VVVV...", "....VVVV....", "....VYVV....", "...VYYYVV...", "...VVYVVV...", "..VVVVVYVV..", "..GGGGGGGG..", "vvvvvvvvvvvv", 0 },
        { "Y....YY....Y", "GG..GYYG..GG", "GYG.GYYG.GYG", "GGGGGGGGGGGG", "GRGGCGGRGGCG", "gggggggggggg", 0 },
        { "...YYYYYY...", ".YYWWWWWWYY.", "YYW......WYY", ".YYWWWWWWYY.", "...YYYYYY...", 0 },
    };
    static const struct { char c; u8 r, g, b; } PAL[] = {
        { 'a', 120, 112, 120 }, { 'R', 214, 50, 58 }, { 'r', 150, 26, 38 }, { 'W', 252, 250, 246 }, { 'B', 64, 122, 232 }, { 'b', 34, 70, 160 },
        { 'P', 250, 96, 156 }, { 'C', 100, 214, 255 }, { 'Y', 255, 232, 136 }, { 'G', 246, 194, 60 }, { 'g', 184, 128, 30 }, { 'K', 14, 12, 20 },
        { 'S', 96, 98, 112 }, { 'N', 92, 172, 78 }, { 'V', 116, 84, 214 }, { 'v', 70, 50, 150 }, { 'L', 158, 110, 64 }, { 'l', 96, 62, 38 } };
    int rows = 0;
    while (rows < 10 && ART[k][rows]) rows++;
    y += (20 - rows * 2) / 2;
    for (int r = 0; r < rows; r++)
        for (int c = 0; c < 12; ) {
            char ch = ART[k][r][c];
            int e = c + 1;
            while (e < 12 && ART[k][r][e] == ch) e++;
            for (unsigned q = 0; ch != '.' && q < sizeof PAL / sizeof PAL[0]; q++)
                if (PAL[q].c == ch) { rect(x + c * 2, y + r * 2, (e - c) * 2, 2, PAL[q].r, PAL[q].g, PAL[q].b, 255); break; }
            c = e;
        }
}
static void drawPetStyle(void) {
    int id = petStyle, lv = petLevel(id), slot = !petOut(id) ? -1 : id == petActive ? 0 : 1, now = slot >= 0 ? actors3dPetTrickNow(slot) : -1;
    infoHead(NULL, -1);
    uiMini(3, 2, 50, 17, "Back", UI_IC_TURN, UIB_IDLE);
    drawPetEx(68, 11, id, false, false, false);
    uiText(UI_LEFT, 84, 2, 0.46f, uiCol(UIC_TEXT), "%s", PETS[id].name);
    uiText(UI_RIGHT, RAIL_X - 7, 3, 0.42f, uiCol(UIC_GOLD), "Lv %d", lv);

    uiCard(3, 25, 104, 212, "Tricks", UI_IC_STAR, false);
    for (int i = 0; i < TRICK_N; i++) {
        float y = PS_TRICK_Y(i) + 1;
        bool know = lv >= TRICK_LV[i], star = i == TRICK_STAR, on = now == i;
        if (know) uiRow(7, y, 96, 35, on);
        else      uiWell(7, y, 96, 35);
        if (know && star) uiGlow(55, y + 17, 38, uiCol(UIC_GOLD), 0.30f);
        uiTextFit(UI_CENTER, 55, y + 4, 0.44f, 88, !know ? uiCol(UIC_OFF) : star ? uiCol(UIC_GOLD) : uiCol(UIC_TEXT), "%s", trickName(id, i));
        if (on)         uiText(UI_CENTER, 55, y + 19, 0.36f, uiCol(UIC_GOLD), "Watch!");
        else if (know)  uiText(UI_CENTER, 55, y + 19, 0.36f, uiCol(UIC_DIM), star ? "Its own trick" : "Tap to see it");
        else            uiText(UI_CENTER, 55, y + 19, 0.36f, uiCol(UIC_BAD), "At level %d", TRICK_LV[i]);
    }

    uiCard(110, 25, 159, 212, "Outfits", UI_IC_SHIRT, false);
    int have = 0;
    for (int i = 0; i < ACC_N; i++) {
        float x = PS_CELL_X(i), y = PS_CELL_Y(i) + 1;
        bool got = accUnlocked(i), worn = accSel[id] == i;
        have += got && i > 0;
        if (got || i == petStyleSel) uiRow(x, y, 48, 34, i == petStyleSel);
        else                         uiWell(x, y, 48, 34);
        drawAccIcon(x + 12, y + 7, i);
        if (!got) { rect(x + 3, y + 3, 42, 28, 14, 10, 16, 190); uiIcon(UI_IC_LOCK, x + 16, y + 9, 1.0f, 0.9f); }
        if (worn) uiIcon(UI_IC_CHECK, x + 33, y - 1, 1.0f, 1.0f);
    }
    uiText(UI_RIGHT, 263, 26, 0.36f, uiCol(UIC_DIM), "%d of %d", have, ACC_N - 1);
    int k = petStyleSel < 0 || petStyleSel >= ACC_N ? 0 : petStyleSel;
    bool got = accUnlocked(k);
    uiTextFit(UI_CENTER, 189, 191, 0.46f, 148, got ? uiCol(UIC_TITLE) : uiCol(UIC_OFF), "%s", k ? ACC_INFO[k].name : "No outfit");
    uiTextFit(UI_CENTER, 189, 207, 0.36f, 150, got ? uiCol(UIC_GOOD) : uiCol(UIC_BAD), "%s",
              !got ? ACC_INFO[k].how : accSel[id] == k ? (k ? "Tap again to take it off" : "Just as nature made it") : "Tap to put it on");
    if (slot < 0) uiTextFit(UI_CENTER, 189, 220, 0.36f, 150, uiCol(UIC_DIM), "It's resting: Call it to see it");
}
static void petStyleTouch(touchPosition t) {
    int id = petStyle;
    if (inRect(t, 0, 0, 54, 22)) { petStyle = -1; playSfx(SFX_CURSOR); return; }
    for (int i = 0; i < TRICK_N; i++) if (inRect(t, 7, PS_TRICK_Y(i), 96, 35)) {
        if (petLevel(id) < TRICK_LV[i]) { setToast("%s learns %s at level %d", PETS[id].name, trickName(id, i), TRICK_LV[i]); playSfx(SFX_DENY); }
        else if (!petOut(id) || !actors3dPetTrick(id == petActive ? 0 : 1, i)) { setToast("Call %s out first", PETS[id].name); playSfx(SFX_DENY); }
        else playSfx(SFX_TAB);
        return;
    }
    for (int i = 0; i < ACC_N; i++) if (inRect(t, PS_CELL_X(i), PS_CELL_Y(i), 48, 34)) {
        petStyleSel = i;
        if (!accUnlocked(i)) { playSfx(SFX_DENY); return; }
        accSel[id] = accSel[id] == i ? ACC_NONE : i;     // tap what it wears: off again
        petStyleSel = i;
        saveDirty = true;
        playSfx(SFX_BUY);
        return;
    }
}

static void drawPetsPage(void) {
    if (petStyle >= 0 && petOwned[petStyle]) { drawPetStyle(); return; }
    infoHead("Pets", UI_IC_PAW);
    int owned = 0;
    for (int i = 0; i < NUM_PETS; i++) if (petOwned[i]) owned++;
    uiText(UI_RIGHT, RAIL_X - 7, 4, 0.40f, uiCol(UIC_DIM), "%d of %d adopted", owned, NUM_PETS);
    if (petScrollMax() > 0) {                           // more pets than rows: scroll arrows by the title
        petRowY(0);                                     // (clamps petScroll)
        for (int d = 0; d < 2; d++) {
            bool on = d ? petScroll < petScrollMax() : petScroll > 0;
            float x = PET_SCROLL_X + d * (PET_SCROLL_W + 4), cx = x + PET_SCROLL_W / 2;
            uiMini(x, 2, PET_SCROLL_W, 17, "", -1, on ? UIB_IDLE : UIB_OFF);
            for (int k = 0; k < 4; k++)                 // the arrow
                C2D_DrawRectSolid(cx - 1 - k, d ? 13 - k : 8 + k, 0, 2 + k * 2, 1, on ? uiCol(UIC_TITLE) : uiCol(UIC_OFF));
        }
    }
    // Mining / Following
    uiText(UI_LEFT, 7, PM_Y + 4, 0.40f, uiCol(UIC_TITLE), "Mode");
    for (int m = 0; m < 2; m++)
        uiMini(m ? PM_FOLLOW_X : PM_MINE_X, PM_Y, PM_W, PM_H, m ? "Following" : "Mining", m ? UI_IC_PAW : UI_IC_PICK, petMode == m ? UIB_ON : UIB_IDLE);
    uiTextFit(UI_CENTER, RAIL_X / 2, PM_Y + PM_H + 1, 0.33f, RAIL_X - 12, uiCol(UIC_DIM), petMode == PET_MODE_MINING
              ? "They dig with you once you start mining" : "They stay by your side and don't dig");
    for (int i = 0; i < NUM_PETS; i++) {
        float y = petRowY(i);
        if (y < 0) continue;
        bool out = petOut(i);
        int slot = i == petActive ? 0 : 1;
        bool digging = out && petsDigNow() && petCallHold[slot] == 0 && (slot ? pet2TX : petTX) >= 0;
        uiRow(3, y, RAIL_X - 6, PET_ROW_H - 2, out);
        if (out) uiGlow(20, y + 18, 18, uiCol(UIC_GLOW), 0.45f);
        drawPetEx(19, y + 16, i, digging, false, false);
        int lv = petLevel(i);
        uiTextFit(UI_LEFT, 35, y + 1, 0.40f, 96, out ? uiCol(UIC_TITLE) : uiCol(UIC_TEXT), "%s", PETS[i].name);
        uiText(UI_LEFT, 35, y + 12, 0.33f, uiCol(UIC_GOLD), "Lv %d", lv);
        float frac = lv >= PET_MAX_LEVEL ? 1.0f : (float)(petXp[i] - petXpFor(lv)) / (float)(petXpFor(lv + 1) - petXpFor(lv));
        infoBar(68, y + 14, 62, frac, C2D_Color32(255, 176, 80, 255));
        if (PET_ABILITY[i].name)
            uiTextFit(UI_LEFT, 35, y + 21, 0.33f, 101, petAbilityOn(i) ? uiCol(UIC_GOOD) : uiCol(UIC_OFF),
                      petAbilityOn(i) ? "%s" : "%s, Lv 5", PET_ABILITY[i].name);
        uiTextFit(UI_CENTER, PET_STYLE_X + PET_STYLE_W / 2, y + 2, 0.33f, 46, !out ? uiCol(UIC_OFF) : digging ? C2D_Color32(255, 190, 90, 255) : uiCol(UIC_GOOD),
                  !out ? "Resting" : digging ? "Digging" : "With you");
        uiMini(PET_STYLE_X, y + 14, PET_STYLE_W, 16, "Style", -1, UIB_IDLE);
        uiMini(PET_CALL_X, y + 6, PET_BTN_W, PET_BTN_H, "Call", -1, UIB_IDLE);
        if (out) uiMini(PET_REST_X, y + 6, PET_BTN_W, PET_BTN_H, "Rest", -1, UIB_IDLE);
    }
    if (owned == 0) {
        uiPlate(26, 100, 220, 58, 1);
        uiIcon(UI_IC_PAW, 38, 113, 2.0f, 1.0f);
        uiText(UI_LEFT, 80, 110, 0.48f, uiCol(UIC_TITLE), "No pets yet");
        uiText(UI_LEFT, 80, 129, 0.40f, uiCol(UIC_DIM), "Visit Willow's Pet Corner");
    }
}

// Pets page touches: the mode switch, Call and Rest. True if a button was hit.
static bool petsPageTouch(touchPosition t) {
    if (petStyle >= 0 && petOwned[petStyle]) {
        if (t.px >= RAIL_X) return false;
        petStyleTouch(t);
        return true;
    }
    if (petScrollMax() > 0)
        for (int d = 0; d < 2; d++)
            if (inRect(t, PET_SCROLL_X + d * (PET_SCROLL_W + 4), 2, PET_SCROLL_W, 16)) {
                petScroll += d ? 1 : -1;
                petRowY(0);
                playSfx(SFX_CURSOR);
                return true;
            }
    for (int m = 0; m < 2; m++)
        if (inRect(t, m ? PM_FOLLOW_X : PM_MINE_X, PM_Y, PM_W, PM_H)) {
            if (petMode != m) {
                petMode = m;
                saveDirty = true;
                setToast(m ? "Pets will just follow you" : "Pets will dig with you");
            }
            playSfx(SFX_CURSOR);
            return true;
        }
    for (int i = 0; i < NUM_PETS; i++) {
        float y = petRowY(i);
        if (y < 0) continue;
        if (inRect(t, PET_STYLE_X - 2, (int)y + 12, PET_STYLE_W + 4, 20)) { petStyle = i; petStyleSel = accSel[i]; playSfx(SFX_TAB); return true; }
        if (inRect(t, PET_CALL_X, (int)y + 6, PET_BTN_W, PET_BTN_H)) { petCall(i); playSfx(SFX_CURSOR); return true; }
        if (petOut(i) && inRect(t, PET_REST_X, (int)y + 6, PET_BTN_W, PET_BTN_H)) { petRest(i); playSfx(SFX_CURSOR); return true; }
    }
    return false;
}

// "Floor cleared" box with the Next Floor / Dig Again button (every page)
static void drawClearedOverlay(void) {
    bool last = floorNum >= maxFloor(), boss = isBossFloor(floorNum) && bossPayout > 0;
    bool farm = bossRetryReady();                      // knocked back by a boss: dig again, or fight it now
    char t[40];
    uiShade(320, 240, 0.72f);
    uiPanel(30, 18, 260, farm ? 190 : 164);
    snprintf(t, sizeof t, boss ? "Boss defeated!" : "Floor %d cleared!", floorNum);
    uiSign(160, 4, t, boss ? UI_IC_SKULL : UI_IC_PICK);
    if (boss) {
        char pay[24];
        fmtNum(pay, sizeof(pay), bossPayout);
        uiGlow(160, 52, 60, uiCol(UIC_GOLD), 0.4f);
        uiText(UI_CENTER, 160, 41, 0.60f, uiCol(UIC_GOOD), "+$%s", pay);
    }
    if (bossKeyWorld >= 0 && bossPayout > 0) {         // the final boss dropped its world's key
        float w = fontWidth(KEY_NAMES[bossKeyWorld], 0.45f) + 12;
        float kx = 160 - (32 + 6 + w) / 2;
        drawWorldKey(kx, 70, 2, bossKeyWorld, false);
        uiText(UI_LEFT, kx + 38, 74, 0.46f, uiCol(UIC_GOLD), "+ %s", KEY_NAMES[bossKeyWorld]);
    } else if (farm) {
        uiIcon(UI_IC_SKULL, 144, 44, 2.0f, 1.0f);
        uiTextFit(UI_CENTER, 160, 82, 0.44f, 226, uiCol(UIC_TEXT), "The floor %d boss wants a rematch", bossBackFloor);
    } else if (last) uiTextFit(UI_CENTER, 160, 74, 0.44f, 226, uiCol(UIC_TEXT), "Last floor of this world. Dig again to farm.");
    uiButton(BTN_X, BTN_Y, BTN_W, BTN_H - 4, (last || farm) ? "Dig Again" : "Next Floor", UI_IC_PICK, UIB_IDLE);
    if (farm) {
        if (coopBossVoteLocal()) { snprintf(t, sizeof t, "Waiting for %s", coopNames(COOP_NAMES_NOT_GONG)); uiButton(RETRY_BTN_X, RETRY_BTN_Y - 4, RETRY_BTN_W, RETRY_BTN_H + 6, t, UI_IC_CLOCK, UIB_OFF); }
        else uiButton(RETRY_BTN_X, RETRY_BTN_Y - 4, RETRY_BTN_W, RETRY_BTN_H + 6, "Fight the Boss", UI_IC_SKULL, UIB_ON);
    }
}

static void drawInfoPage(void) {
    if (infoTab >= railTabs()) infoTab = TAB_HOME;        // co-op ended while on the Co-op tab
    if (infoTab == TAB_HOME)        drawHomePage();
    else if (infoTab == TAB_BAG)    drawBagPage();
    else if (infoTab == TAB_MAP)    drawMapPage();
    else if (infoTab == TAB_QUESTS) drawQuestsPage();
    else if (infoTab == TAB_PETS)   drawPetsPage();
    else if (infoTab == TAB_COOP)   coopDrawPage();
}

static void drawBottom(C3D_RenderTarget* bot) {
    C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(bot);

    uiSetTheme(curCave);
    blockArtForWorld();                                    // the world's ores + cave walls in the block atlas
    if (coopLobbyOpen()) { coopDrawLobby(); return; }   // co-op lobby: the whole bottom screen
    if (scene == SCENE_ROOM) {
        drawRoomBottom();
        if (roomPrompt != PROMPT_NONE) drawRoomPrompt();
        return;
    }
    if (menu == MENU_FISH)    { drawFishing(); return; }   // the fish are in 3D on the top screen
    if (menu == MENU_FISHLOG) { drawFishLog(); return; }
    if (menu == MENU_GEMS)    { drawGemMenu(); return; }    // the Gem Cutter's list and cutting game
    if (menu == MENU_FORGE)   { drawToolWall(); return; }   // the Shop's tool wall: its own touch GUI
    if (menu == MENU_TROPHY)  { drawTrophyMenu(); return; } // the Trophy Walk: pedestals, trophies
    if (drawProgressBottom()) return;                      // Worlds, Stats Board, Trophy Hall, Wardrobe

    drawInfoPage();                                        // Home, Bag, Map, Quests, Pets, Co-op
    if (floorCleared && bossRetryReady()) drawClearedOverlay();   // only the boss-retry choice: other floors start by themselves
    drawInfoRail();                                        // page tabs on the right (in co-op: + the Co-op tab)
}

// ===================================================================
//  Rebirth explosion + fade (drawn on both screens)
// ===================================================================
static void drawFx(float cx, float cy) {
    (void)cx; (void)cy;
    if (fxTimer <= 0) return;
    int t = fxTimer;
    // Screen overlay: a blinding flash, the blast itself (3D, room3d.c), then white, black, back in
    int r = 255, g = 255, b = 255, a = 0;
    if (t < 12)              { a = 235 - t * 18; g = 250; b = 230; }                 // the flash
    else if (t < FX_WHITE)   { a = 0; }
    else if (t < FX_BLACK)   { a = 255 * (t - FX_WHITE) / (FX_BLACK - FX_WHITE); g = 240; b = 215; }
    else if (t < FX_REBIRTH) { r = g = b = 255 * (FX_REBIRTH - t) / (FX_REBIRTH - FX_BLACK); a = 255; }
    else if (t < FX_FADEIN)  { r = g = b = 0; a = 255; }
    else if (t < FX_END)     { r = g = b = 0; a = 255 * (FX_END - t) / (FX_END - FX_FADEIN); }
    if (a > 0) rect(0, 0, 400, 240, r, g, b, a);
}

// ===================================================================
//  START: pause menu (Resume / Settings / Quit to title / Quit game).
//  Solo the world stops. In co-op it's a soft pause: your partner keeps
//  playing and your side of the world keeps running, you just can't act.
// ===================================================================
static bool paused;
bool mhcWorldControls(void) { return worldControls() && !paused; }   // for coop.c
static int  pauseSel;
static int  pauseAsk;                    // PA_TITLE / PA_QUIT while "Are you sure?" is up, else PA_NONE
static bool pauseYes;                    // the highlighted answer (starts on No)
enum { PA_NONE, PA_RESUME, PA_SETTINGS, PA_TITLE, PA_QUIT, NUM_PAUSE };
static const char* pauseLabel(int item) {
    switch (item) {
    case PA_RESUME:   return "Resume";
    case PA_SETTINGS: return "Settings";
    case PA_TITLE:    return coopActive() ? "Leave co-op" : "Save & quit to title";
    default:          return "Save & quit game";
    }
}
// Bottom screen: Resume across the top, the other three as tiles under it.
// "Are you sure?": No sits over the tiles and Yes below them, so a double tap can't quit
static const struct { s16 x, y, w, h; } PAUSE_BTN[NUM_PAUSE - 1] = { { 22, 40, 276, 54 }, { 22, 102, 88, 86 }, { 116, 102, 88, 86 }, { 210, 102, 88, 86 } };
#define ASK_X     40
#define ASK_W    240
#define ASK_H     36
#define ASK_NO_Y 128
#define ASK_YES_Y 189
static int pauseT;                       // frames since the menu opened (it slides in)
// Returns PA_TITLE / PA_QUIT when main() has to act (after "Are you sure?"), else PA_NONE
static int pauseInput(u32 kDown, u32 kHeld, touchPosition touch) {
    pauseT++;
    if (settingsActive()) { settingsInput(kDown, kHeld, touch, playSfx); return PA_NONE; }
    const u32 up = KEY_DUP | KEY_CPAD_UP, down = KEY_DDOWN | KEY_CPAD_DOWN, left = KEY_DLEFT | KEY_CPAD_LEFT, right = KEY_DRIGHT | KEY_CPAD_RIGHT;
    if (pauseAsk) {
        int ans = -1;                                            // 1 yes, 0 no
        if (kDown & (KEY_START | KEY_B)) ans = 0;
        else if (kDown & KEY_A) ans = pauseYes;
        else if (kDown & KEY_TOUCH) {
            if (inRect(touch, ASK_X, ASK_NO_Y, ASK_W, ASK_H)) ans = 0;
            else if (inRect(touch, ASK_X, ASK_YES_Y, ASK_W, ASK_H)) ans = 1;
        } else if (kDown & (up | down)) { pauseYes = !pauseYes; playSfx(SFX_CURSOR); }
        if (ans < 0) return PA_NONE;
        int act = ans ? pauseAsk : PA_NONE;
        pauseAsk = PA_NONE;
        playSfx(ans ? SFX_TAB : SFX_CURSOR);
        return act;
    }
    int pick = PA_NONE, was = pauseSel;
    if (kDown & (KEY_START | KEY_B)) { paused = false; playSfx(SFX_CURSOR); return PA_NONE; }
    if (kDown & (up | down)) pauseSel = pauseSel ? 0 : 2;        // Resume <-> the tiles
    else if (kDown & left)   pauseSel = pauseSel <= 1 ? NUM_PAUSE - 2 : pauseSel - 1;
    else if (kDown & right)  pauseSel = pauseSel >= NUM_PAUSE - 2 ? 1 : pauseSel + 1;
    if (pauseSel != was) playSfx(SFX_CURSOR);
    if (kDown & KEY_A) pick = PA_RESUME + pauseSel;
    if (kDown & KEY_TOUCH)
        for (int i = 0; i < NUM_PAUSE - 1; i++)
            if (inRect(touch, PAUSE_BTN[i].x, PAUSE_BTN[i].y, PAUSE_BTN[i].w, PAUSE_BTN[i].h)) { pauseSel = i; pick = PA_RESUME + i; }
    if (pick == PA_RESUME)   { paused = false; playSfx(SFX_CURSOR); }
    if (pick == PA_SETTINGS) { settingsOpen(); playSfx(SFX_TAB); }
    if (pick == PA_TITLE || pick == PA_QUIT) { pauseAsk = pick; pauseYes = false; playSfx(SFX_TAB); }   // asks first
    return PA_NONE;
}
static void drawPauseTop(void) {
    uiSetTheme(curCave);
    if (settingsActive()) { settingsDrawTop(); return; }
    uiShade(400, 240, 1.0f);
    batteryDraw(394, 6);
    float y = 58 - uiSlideIn(pauseT, 14, 190);
    char t[24];
    uiPanel(76, y, 248, 128);
    uiTitle(UI_CENTER, 200, y + 9, 1, "PAUSED");
    uiDivider(200, y + 53, 196);
    uiEmblem(curCave, 98, y + 72, 1.0f);
    uiText(UI_LEFT, 142, y + 67, 0.52f, uiCol(UIC_TEXT), "%s", CAVES[curCave].name);
    uiText(UI_LEFT, 142, y + 84, 0.42f, uiCol(UIC_DIM), "Floor %d of %d", floorNum, maxFloor());
    fmtTime(t, sizeof t, playFrames);
    uiText(UI_LEFT, 142, y + 98, 0.42f, uiCol(UIC_DIM), "Played %s", t);
    if (coopActive()) uiText(UI_CENTER, 200, 196, 0.42f, white(), "Your team keeps playing while you're paused");
}
static void drawPauseBottom(void) {
    uiSetTheme(curCave);
    if (settingsActive()) { settingsDrawBottom(); return; }
    uiScreen(320);
    if (pauseAsk) {
        uiSign(160, 0, "Are you sure?", UI_IC_NONE);
        uiIcon(pauseAsk == PA_QUIT ? UI_IC_DOOR : coopActive() ? UI_IC_COOP : UI_IC_HOUSE, 144, 40, 2.0f, 1.0f);
        uiText(UI_CENTER, 160, 78, 0.48f, uiCol(UIC_TEXT), "%s", pauseAsk == PA_QUIT ? "This closes the game." : coopActive() ? "You'll leave your team." : "You'll go back to the title screen.");
        uiText(UI_CENTER, 160, 97, 0.44f, uiCol(UIC_GOOD), coopIsGuest() ? "Your progress is saved on the host's 3DS." : "Your progress gets saved first.");
        uiButton(ASK_X, ASK_NO_Y, ASK_W, ASK_H, "No, keep playing", UI_IC_PICK, pauseYes ? UIB_IDLE : UIB_ON);
        uiButton(ASK_X, ASK_YES_Y, ASK_W, ASK_H, pauseLabel(pauseAsk), UI_IC_NONE, pauseYes ? UIB_ON : UIB_IDLE);
        uiHint(160, 169, UI_CENTER, "{UD} Choose   {A} Select   {B} Go back");
        return;
    }
    char note[48];
    if (c3InCave()) snprintf(note, sizeof note, "Back to digging on floor %d", floorNum);
    else            snprintf(note, sizeof note, "Back to %s", CAVES[curCave].name);
    uiSign(160, 0, "Paused", UI_IC_NONE);
    float d = uiSlideIn(pauseT, 12, 330), d2 = uiSlideIn(pauseT - 3, 14, 150);
#define PST(i) (pauseSel == (i) ? UIB_ON : UIB_IDLE)
    uiButton2(PAUSE_BTN[0].x + d, PAUSE_BTN[0].y, PAUSE_BTN[0].w, PAUSE_BTN[0].h, "Resume", note, UI_IC_PICK, PST(0));
    for (int i = 1; i < NUM_PAUSE - 1; i++) {
        bool co = coopActive() && i == PA_TITLE - PA_RESUME;
        const char* a = i == 1 ? "Settings" : co ? "Leave" : "Save & quit";
        const char* b = i == 1 ? NULL : co ? "co-op" : i == 2 ? "to title" : "game";
        uiTile(PAUSE_BTN[i].x, PAUSE_BTN[i].y + d2, PAUSE_BTN[i].w, PAUSE_BTN[i].h, a, b, i == 1 ? UI_IC_GEAR : co ? UI_IC_COOP : i == 2 ? UI_IC_HOUSE : UI_IC_DOOR, PST(i));
    }
#undef PST
    uiHint(160, 202, UI_CENTER, "{DPAD} Choose   {A} Select   {B} Resume");
}

// ===================================================================
//  Performance meter (Settings > Show FPS, debug builds only): frames per second, and how long
//  the last frames took on the CPU (game logic + building the draw lists)
//  and on the GPU. 60 fps = 16.7 ms a frame; the bigger of CPU/GPU decides.
// ===================================================================
#if DEBUG_CHEATS
static u64   perfLoopTick, perfDrawTick;   // start of this frame / of its drawing
static float perfUpdMs, perfCpuMs, perfGpuMs, perfFps = 60.0f;
static float perfWorstMs;                  // slowest CPU frame in the last second
static int   perfFrames;
static u64   perfSecStart;
static float perfWorstRun;
static void perfFrameStart(void) { perfLoopTick = svcGetSystemTick(); }
static void perfUpdateEnd(void) { perfUpdMs = (svcGetSystemTick() - perfLoopTick) / CPU_TICKS_PER_MSEC; }
static void perfDrawStart(void) { perfDrawTick = svcGetSystemTick(); }   // after C3D_FrameBegin's wait for the screen
static void perfDrawEnd(void) {
    float drawMs = (svcGetSystemTick() - perfDrawTick) / CPU_TICKS_PER_MSEC;
    float cpu = perfUpdMs + drawMs;
    perfCpuMs += (cpu - perfCpuMs) * 0.1f;            // smoothed so it can be read
    perfGpuMs += (C3D_GetDrawingTime() - perfGpuMs) * 0.1f;
    if (cpu > perfWorstRun) perfWorstRun = cpu;
    u64 now = osGetTime();
    if (perfSecStart == 0) perfSecStart = now;
    perfFrames++;
    if (now - perfSecStart >= 1000) {
        perfFps = perfFrames * 1000.0f / (float)(now - perfSecStart);
        perfWorstMs = perfWorstRun;
        perfWorstRun = 0;
        perfFrames = 0;
        perfSecStart = now;
    }
}
static void drawPerfMeter(void) {
    if (!gSettings.showFps) return;
    u32 c = perfFps >= 57.0f ? C2D_Color32(140, 238, 140, 255) : perfFps >= 45.0f ? C2D_Color32(255, 215, 110, 255) : C2D_Color32(255, 125, 120, 255);
    rect(272, 182, 124, 30, 0, 0, 0, 150);
    drawTextf(AL_RIGHT, 392, 183, 0.38f, c, "%d fps", (int)(perfFps + 0.5f));
    drawTextf(AL_RIGHT, 392, 197, 0.32f, white(), "CPU %.1f (max %.0f)  GPU %.1f ms", perfCpuMs, perfWorstMs, perfGpuMs);
}
#endif

// Debug builds (DEBUG_CHEATS 1): a small reminder in the top screen's bottom-left corner
static void drawDebugBadge(void) {
#if DEBUG_CHEATS
    float w = fontWidth("DEBUG MODE", 0.34f);
    rect(2, 225, w + 9, 13, 0, 0, 0, 160);
    rect(2, 225, 2, 13, 255, 110, 110, 255);              // red edge
    drawTextf(AL_LEFT, 7, 226, 0.34f, C2D_Color32(255, 150, 150, 255), "DEBUG MODE");
#endif
}

#if DEBUG_CHEATS
// The lag log (laglog.h) keeps where you were with every frame, and tells you when a log is ready
static void lagLogFrame(bool stereo) {
    LagInfo in = { .world = CAVES[curCave].name, .event = wxNow() ? wxEventName(wxNow()) : NULL, .x = c3p.x, .z = c3p.z, .yaw = c3p.yaw,
                   .floor = floorNum, .menu = menu, .tab = infoTab, .detail = gSettings.detail, .bright = gSettings.bright, .color = gSettings.color,
                   .inCave = c3InCave(), .room = c3Room() != 0, .night = sceneryIsNight(), .stereo = stereo, .coop = coopActive(), .thirdPerson = c3p.thirdPerson };
    lagFrameEnd(paused ? NULL : &in);
    char news[48];
    if (!paused && lagNews(news, sizeof news)) setToast("%s", news);
}
#endif

// How many frames the opening intro moves on: 1, or more when a slow frame made it fall behind the clock (the ride's
// sound and the song play in real time, and the pictures have to land on them)
static int titleSteps(void) {
    static u64 from;                                 // when the intro's frame 0 was
    static int last = -1;
    int t = titleClock();
    if (titleIntroDone()) return 1;
    u64 now = osGetTime();
    int due = (int)((double)(now - from) * 0.0598261);   // the screen draws 59.83 times a second
    if (last < 0 || t < last || due - t > 30) { from = now - (u64)(t / 0.0598261); due = t; }   // it starts, or the HOME Menu was open
    last = t;
    return due - t > 1 ? due - t : 1;
}

// The end of every frame: Settings > Brightness and Color over everything that was drawn (gfx3d.c; does nothing at 100%)
static void frameEnd(C3D_RenderTarget* top, C3D_RenderTarget* topR, C3D_RenderTarget* bot) {
    gfx3dGrade(top, gSettings.bright, gSettings.color);
    if (topR && gfxIs3D()) gfx3dGrade(topR, gSettings.bright, gSettings.color);
    gfx3dGrade(bot, gSettings.bright, gSettings.color);
    C3D_FrameEnd(0);
}

// ===================================================================
//  Main
// ===================================================================
// libctru shares the memory out at launch: 16 MB for malloc (peak about 11), all the rest for the graphics. Its own
// split (24 MB) leaves an Old 3DS about 26 MB for the graphics, and changing worlds needs about 29 for a moment
u32 __ctru_heap_size = 16 * 1024 * 1024;
int main(void) {
    gfxInitDefault();
    osSetSpeedupEnable(true);           // New 3DS: 804 MHz + extra cache (does nothing on old models)
    cfguInit();                         // needed by citro2d's system font
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 8);  // 2 MB GPU command list: outlined text in busy menus (Pickaxes tab) switches font sheets thousands of times a frame and overflowed the 256 KB default
    C2D_Init(16384);                    // pixel-art scenery is many small rects, and outlined text draws each glyph 5x
    C2D_Prepare();
    fontInit();                         // smooth game font (font.c)
    uiInit();                           // the menu kit's art (ui.c)
    hudInit(moneyStr);                  // the top screen while you play (hud.c)
    blockArtInit();                     // ore textures + mine back walls (blockart.c)
    itemArtInit();                      // fish, potion and goods pictures (itemart.c)
    keyArtInit();                       // the world keys (keyart.c)
    gfx3dInit();                        // 3D world: shader, textures, vertex buffers (gfx3d.c)
    places3dInit();                     // the Shop room, NPCs, board writing (places3d.c, boards3d.c)
    fish3dInit();                       // 3D fishing scene (fish3d.c)
    c3Init();                           // the player stands in the plaza until a save says otherwise
    room3dGpuInit();                    // the 3D Rebirth Room: its art atlas + vertex buffers (room3d_gpu.c)
    r3Register();                       // ...and its walls, light and collision (room3d.c)

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    C3D_RenderTarget* topR = C2D_CreateScreenTarget(GFX_TOP, GFX_RIGHT);   // right eye (3D slider up)
    textBuf = C2D_TextBufNew(4096);

    srand(time(NULL));
    audioInit();
    saveSlotsInit();                    // save slots: the game is loaded once you pick one on the title
    batteryInit();                      // battery % on the title and pause screens (battery.c)
#if DEBUG_CHEATS
    lagInit();                          // the lag log (laglog.c)
#endif
    settingsInit();                     // settings.cfg (look speed, volumes, hide controls...)
    resetToNewGame();
    bool slotLoaded = false, introUnsaved = false;
    updateInit(saveAny());   // patch notes after an update (update.c)
    openTitle(false);                   // title screen + intro (title.c): shows your last slot's world sky and miner
    saveWorkerStart();

    while (aptMainLoop()) {
#if DEBUG_CHEATS
        perfFrameStart();
#endif
        hidScanInput();
        uiTick();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        touchPosition touch = {0};
        circlePosition cp;
        if (kHeld & KEY_TOUCH) hidTouchRead(&touch);
        hidCircleRead(&cp);

        if (titleActive()) {            // title screen: START starts the game here instead of quitting
            gfxSet3D(false);
            uiSetTheme(titleWorld());      // the menus wear the world the title shows
            sceneryUpdate();               // (title.c sets the miner's look itself)
            coopTick();                    // the co-op lobby runs on the title screen
#ifdef HAVE_SETTINGS
            if (settingsActive()) {        // Settings (from the title menu)
                settingsInput(kDown, kHeld, touch, playSfx);
                titleUpdate(false, false, playSfx);
                audioUpdate(titleMusic());
                C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
                C2D_TextBufClear(textBuf);
                C2D_TargetClear(top, C2D_Color32(0, 0, 0, 255));
                C2D_SceneBegin(top);
                settingsDrawTop();
                drawDebugBadge();
                C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
                C2D_SceneBegin(bot);
                settingsDrawBottom();
                frameEnd(top, NULL, bot);
                continue;
            }
#endif
            updateTick(titleSpot());       // is there a newer version? (update.c, in the background)
            bool updating = updateActive();
            if (updateBannerInput(titleSpot(), kDown, touch, playSfx)) updating = true;
            if (updating) {                // the update screen has the buttons
                updateInput(kDown, touch, playSfx);
                if (updateRestart()) break;            // installed: close, and the new version starts
            } else if (titleInCoop()) {    // co-op lobby: it reads the buttons itself
                if (coopTakeStart()) {     // everyone in: the host's save is loaded, and the guests have their miners
                    slotLoaded = true;
                    coopBegin();
                    titleLeave(playSfx);
                } else if (coopTakeHostPick()) {   // hosting: which co-op save?
                    refreshTitleSlots(SAVE_COOP, saveSlotActiveCoop() > 0 ? saveSlotActiveCoop() : 0);
                    titleToCoopPicker();
                } else if (!coopLobbyOpen()) titleBackToMenu();
            } else {   // title menu + save slot picker
                unsigned tk = 0;
                if (kDown & (KEY_UP | KEY_CPAD_UP))     tk |= TK_UP;
                if (kDown & (KEY_DOWN | KEY_CPAD_DOWN)) tk |= TK_DOWN;
                if (kDown & (KEY_A | KEY_START))        tk |= TK_A;
                if (kDown & (KEY_LEFT | KEY_CPAD_LEFT))   tk |= TK_LEFT;
                if (kDown & (KEY_RIGHT | KEY_CPAD_RIGHT)) tk |= TK_RIGHT;
                if (kDown & KEY_B) tk |= TK_B;
                if (kDown & KEY_X) tk |= TK_X;
                if (kDown & KEY_Y) tk |= TK_Y;
                if (kDown & KEY_TOUCH) { hidTouchRead(&touch); tk |= TK_TOUCH; }
                titleMenuInput(tk, touch.px, touch.py, playSfx);
                titleSlotInput(tk, touch.px, touch.py, playSfx);
                doTitleSlotAction();
            }
            {   // Play / Co-op / Settings / Quit
                int pick = titleMenuChoice();
                if (pick == TM_COOP) { updateNetPause(); coopOpenLobby(); }   // Host / Join (co-op will want the wireless)
                else if (pick == TM_PLAY) refreshTitleSlots(SAVE_SOLO, saveSlotActive() > 0 ? saveSlotActive() : -1);
#ifdef HAVE_SETTINGS
                else if (pick == TM_SETTINGS) settingsOpen();
#endif
                else if (pick == TM_QUIT) break;
            }
            bool lobby = updating || titleInCoop() || coopLobbyOpen();
            for (int n = titleSteps(); n > 1; n--) titleUpdate(false, false, playTitleSfx);
            bool intro = !titleIntroDone();
            titleUpdate(!lobby && (kDown & (KEY_A | KEY_B | KEY_X | KEY_Y | KEY_START | KEY_TOUCH)),
                        !lobby && (kDown & (KEY_A | KEY_START | KEY_TOUCH)), playTitleSfx);
            if (intro && titleIntroDone() && !gSettings.introSeen) {   // seen it once: from the next launch on a button skips it
                gSettings.introSeen = introUnsaved = true;
            }
            if (introUnsaved && (kDown & (KEY_A | KEY_START | KEY_TOUCH))) { settingsSave(); introUnsaved = false; }   // (the SD card is slow: not while the logo shines)
            if (!slotLoaded && titleChosenSlot() >= 0) { startSlot(titleChosenSlot()); slotLoaded = true; }
            {   // a co-op save was picked: load it, then host it
                int cs = titleChosenCoop();
                if (cs >= 0) { startCoopSave(cs); coopHostGame(); }
                else if (cs == TITLE_COOP_BACK) coopOpenLobby();
            }
            audioUpdate(titleMusic());
            title3dTick();
            C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
            C2D_TextBufClear(textBuf);
            gfx3dUpload();
            {   // stereo 3D: one picture per eye (titleDrawTopEye)
                float sl = osGet3DSliderState();
                bool st3 = sl > 0.01f;
                gfxSet3D(st3);
                C2D_TargetClear(top, C2D_Color32(0, 0, 0, 255));
                C2D_SceneBegin(top);
                if (!updateDrawTop()) { titleDrawTopEye(st3 ? -sl : 0.0f); if (titleIntroDone()) batteryDraw(394, 6); }
                drawDebugBadge();
                if (st3) {
                    C2D_TargetClear(topR, C2D_Color32(0, 0, 0, 255));
                    C2D_SceneBegin(topR);
                    if (!updateDrawTop()) { titleDrawTopEye(sl); if (titleIntroDone()) batteryDraw(394, 6); }
                    drawDebugBadge();
                }
            }
            C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(bot);
            if (coopLobbyOpen()) coopDrawLobby();   // co-op lobby (title menu > Co-op)
            else if (updateActive()) updateDrawBottom();
            else { titleDrawBottom(); updateDrawBanner(titleSpot()); }
            frameEnd(top, topR, bot);
            continue;
        }

        title3dEnd();
        if (!slotLoaded) { startSlot(saveSlotActive()); slotLoaded = true; }
        updateGameStarted();
#if DEBUG_CHEATS
        lagFrameStart();
#endif

        // START: pause menu. Paused, your buttons only drive the menu.
        if (!paused && (kDown & KEY_START) && fxTimer == 0) { paused = true; pauseSel = 0; pauseT = 0; pauseAsk = PA_NONE; playSfx(SFX_CURSOR); kDown = 0; }
        else if (paused) {
            int act = pauseInput(kDown, kHeld, touch);
            kDown = kHeld = 0;
            memset(&touch, 0, sizeof touch);
            cp.dx = cp.dy = 0;
            if (act == PA_QUIT) break;
            if (act == PA_TITLE) {
                paused = false;
                if (coopActive()) coopLeave();          // ends the session; back to the title next frame
                else {
                    saveGame();
                    saveWorkerWait();
                    slotLoaded = false;
                    gfxSet3D(false);
                    openTitle(false);
                    continue;
                }
            }
        }
        bool frozen = paused && !coopActive();          // solo: the world stops; co-op: soft pause

        coopTick();                     // co-op link (does nothing when solo)
        if (coopTakeEnded()) {          // co-op game over (you or your partner left): the host saves, back to the title
            saveGame();
            saveWorkerWait();
            paused = false;             // (the session can end while you're in the pause menu)
            slotLoaded = false;
            openTitle(true);
            continue;
        }
        sceneryUpdate();
        if (!frozen) {
            lagPart(LAG_GAME);
            update(kDown, kHeld, touch, cp);
            lagPart(LAG_WORLD);
            if (scene == SCENE_TOWN && gfx3dReady()) update3dWorld();   // camera, effects, this frame's 3D meshes
            else if (scene == SCENE_ROOM && gfx3dReady()) {                // the 3D Rebirth Room (room3d.c)
                r3SetState(roomTalkState(), fxTimer);
                r3SetAltarEmblem(roomPrompt == PROMPT_ALTAR ? altarSel : runMod);   // browsing the altar shows what you look at
                update3dWorld();                                            // camera, player, partner, the room's meshes
            }
            else if (scene == SCENE_ROOM) coopSetLocalScene(2);          // co-op: you're in the Rebirth Room
            if (scene != SCENE_ROOM && c3Room() == ROOM_REBIRTH) {         // left the room (walked out, said no, reborn)
                c3ExitRoom();
                c3p.yaw += c3p.yaw > 0 ? -(float)M_PI : (float)M_PI;     // turn around: face away from the door
            }
        }

        // Music: silent during the rebirth explosion, then by location
        int track = MUS_HAVEN;
        if (fxTimer > 0)               track = MUS_NONE;
        else if (scene == SCENE_ROOM)  track = MUS_ROOM;
        else if (curCave >= 1)         track = MUS_CAVE1 + (curCave - 1);   // each rebirth cave has its own 6-song rotation
        lagPart(LAG_MUSIC);
        audioUpdate(track);
        lagPart(LAG_OTHER);

        // Stereo 3D only in the 3D world with no menu open (menus stay flat and cheap)
        bool stereo = (scene == SCENE_TOWN || scene == SCENE_ROOM) && gfx3dReady() && osGet3DSliderState() > 0.01f
                      && menu == MENU_NONE && !coopLobbyOpen() && !paused;
        gfxSet3D(stereo);

#if DEBUG_CHEATS
        perfUpdateEnd();
#endif
        lagPart(LAG_WAIT);
        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
        lagPart(LAG_UPLOAD);
#if DEBUG_CHEATS
        lagGpu(C3D_GetDrawingTime());
        perfDrawStart();
#endif
        C2D_TextBufClear(textBuf);
        if (scene == SCENE_TOWN || (scene == SCENE_ROOM && gfx3dReady())) gfx3dUpload();
        if (scene == SCENE_ROOM) room3dGpuUpload();
        uiHintMap(worldControls() ? controlsHintIcons : NULL);   // hints in the world show the buttons you picked
        lagPart(LAG_HUD);
        drawTop(top, topR, stereo);
        lagPart(LAG_BOTTOM);
        if (paused) {
            uiHintMap(NULL);                   // pause menu (or Settings) over the world
            C2D_SceneBegin(top);
            drawPauseTop();
            C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
            C2D_SceneBegin(bot);
            drawPauseBottom();
        } else drawBottom(bot);
        uiHintMap(NULL);
        C2D_SceneBegin(bot);
        drawFx(160, 120);
        titleDrawFadeIn(320);
        lagPart(LAG_OTHER);
#if DEBUG_CHEATS
        if (gSettings.showFps) {        // Settings > Show FPS
            C2D_SceneBegin(top);
            drawPerfMeter();
            if (stereo) { C2D_SceneBegin(topR); drawPerfMeter(); }
        }
#endif
        C2D_SceneBegin(top);            // Debug mode reminder (bottom-left, both eyes)
        drawDebugBadge();
        if (stereo) { C2D_SceneBegin(topR); drawDebugBadge(); }
#if DEBUG_CHEATS
        perfDrawEnd();
#endif
        lagPart(LAG_FINISH);
        frameEnd(top, topR, bot);
#if DEBUG_CHEATS
        lagLogFrame(stereo);
#endif
    }

    updateExit();
    if (settingsActive() || introUnsaved) settingsSave();   // closed from the HOME Menu with Settings still open
    coopExit();                          // (first: it brings in the guests' last progress, or sends yours)
    if (slotLoaded) saveGame();          // resume exactly where you left off (never over a slot that wasn't opened)
    saveWorkerStop();
#if DEBUG_CHEATS
    lagExit();
#endif
    audioExit();
    batteryExit();
    C2D_TextBufDelete(textBuf);
    fish3dExit();
    room3dGpuExit();
    gfx3dExit();
    itemArtExit();
    keyArtExit();
    blockArtExit();
    uiExit();
    townArtExit();
    fontExit();
    C2D_Fini();
    C3D_Fini();
    cfguExit();
    gfxExit();
    return 0;
}