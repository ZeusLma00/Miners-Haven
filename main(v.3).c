// Miner's Haven - 3DS homebrew
// Top screen: town (Seller, Shop, Rebirth Altar) and HUD.
// Bottom screen: the cave you mine with the stylus.

#include <3ds.h>
#include <citro2d.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// Set to 0 before you release.  X = +$10,000   Y = skip to the next floor
#define DEBUG_CHEATS 1

// How the player checks their ore (pick one, we'll delete the other later):
//   1 = press R to open/close an inventory popup on the top screen
//   2 = ore list in the left side panel of the bottom screen
#define INVENTORY_STYLE 1

// ===================================================================
//  TUNING - change these numbers to rebalance the game
// ===================================================================
#define START_BACKPACK        20      // ore slots at the start
#define CRIT_MULT             25     // critical click = this many times click damage
#define CRIT_SPLASH           5      // extra neighboring blocks a crit breaks
#define OPEN_CELLS            8      // empty "cave pockets" per floor (0 = completely full floors)
#define PLAYER_SPEED          3.0f   // walking speed in town (pixels per frame)

#define FIRST_MAX_FLOOR       100    // floors available before the first rebirth
#define FLOORS_PER_REBIRTH    50     // each rebirth unlocks this many more floors
#define REBIRTH_BASE_COST     100000
#define REBIRTH_COST_GROWTH   5.0    // each rebirth costs this many times more than the last
#define REBIRTH_DMG_MULT      2      // permanent click damage multiplier per rebirth
#define REBIRTH_MONEY_PCT     150    // permanent sell value multiplier per rebirth (150 = 1.5x)

#define HP_PER_FLOOR_PCT      2      // block health grows this many % per floor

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
//  An ore spawns on every floor from firstFloor to lastFloor.
// ===================================================================
enum {
    EMPTY, STONE, COAL, IRON, COPPER,                       // floors 1-25
    TIN, LEAD, ARDITE,                                      // floors 26-50
    GOLD, DIAMOND, COBALT, OBSIDIAN, QUARTZ,                // floors 51-75
    TITANIUM, OSMIUM, URANIUM, DRACONIUM,                   // floors 76-100
    MITHRIL, ADAMANTITE, ORICHALCUM,                        // floors 101-125 (after 1st rebirth)
    STARMETAL, VOIDSTONE, ETERNIUM,                         // floors 126+    (after 2nd rebirth)
    NUM_TYPES
};

typedef struct {
    const char* name;
    u8 r, g, b;
    int baseHp;        // taps worth of health on floor 1
    int value;         // sell price
    int firstFloor;    // first floor it can appear on
    int lastFloor;     // last floor it can appear on
    int weight;        // how common it is compared to the other ores on the floor
} BlockInfo;

static const BlockInfo BLOCKS[NUM_TYPES] = {
    //  name          r    g    b    hp  value  first last  weight
    { "Dirt",        60,  40,  25,    0,     0,    0,    0,   0 },
    { "Stone",      120, 120, 120,    1,     1,    1,   25,  50 },
    { "Coal",        35,  35,  40,    2,     3,    2,   50,  30 },
    { "Iron",       205, 165, 140,    3,     6,    3,   75,  22 },
    { "Copper",     215, 120,  50,    4,    10,    5,   25,  12 },

    { "Tin",        190, 200, 210,    5,    18,   26,   50,  22 },
    { "Lead",        95, 100, 135,    6,    26,   26,   50,  18 },
    { "Ardite",     210,  20,  20,    8,    45,   26,   50,   8 },   // redstone red

    { "Gold",       235, 195,  40,    9,    60,   51,   75,  10 },
    { "Diamond",     90, 225, 235,   12,   120,   51,   75,   6 },
    { "Cobalt",      30,  80, 200,   10,    80,   51,   75,  14 },
    { "Obsidian",    55,  25,  85,   14,    70,   51,  100,  22 },
    { "Quartz",     235, 230, 220,    9,    55,   51,   75,  18 },

    { "Titanium",   140, 150, 175,   16,   200,   76,  125,  20 },
    { "Osmium",      60, 150, 170,   18,   260,   76,  125,  14 },
    { "Uranium",    110, 220,  60,   20,   340,   76,  125,  10 },
    { "Draconium",  200,  40, 160,   24,   500,   76, 9999,   6 },

    { "Mithril",    110, 170, 255,   28,   700,  101,  150,  12 },
    { "Adamantite",  40, 160,  90,   32,   900,  101, 9999,  10 },
    { "Orichalcum", 240, 150, 120,   30,   800,  101,  125,  12 },

    { "Starmetal",  250, 250, 140,   36,  1200,  126, 9999,  12 },
    { "Voidstone",   25,  10,  60,   40,  1500,  126, 9999,   8 },
    { "Eternium",   240, 240, 255,   46,  2200,  126, 9999,   5 },
};

// ===================================================================
//  Upgrades
// ===================================================================
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_CRIT, UP_VALUE, NUM_UPGRADES };

typedef struct {
    const char* name;
    int baseCost;
    double growth;   // cost is multiplied by this for each level bought
    int maxLevel;
} UpgradeInfo;

static const UpgradeInfo UPGRADES[NUM_UPGRADES] = {
    { "Backpack",      8, 1.30, 30 },
    { "Click Damage", 20, 1.45, 40 },
    { "Fast Clicks",  60, 1.55, 10 },
    { "Crit Chance",  80, 1.50, 20 },
    { "Ore Value",   400, 4.20,  5 },   // costs ~400, 1.7k, 7k, 30k, 124k
};

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 5 * lv; }
static int damageAt(int lv)   { return 1 + lv; }
static int critAt(int lv)     { return 5 * lv; }              // per-mille: level 1 = 0.5%
static int valueAt(int lv)    { return 1000 + 200 * lv; }     // per-mille: +20% per level
static int intervalAt(int lv) {                               // frames between held taps; 0 = off
    if (lv <= 0) return 0;
    int v = 45 - 4 * lv;
    return v < 5 ? 5 : v;
}
static int rateTenthsAt(int lv) {                             // taps/sec * 10
    int iv = intervalAt(lv);
    return iv ? 600 / iv : 0;
}

// ===================================================================
//  Game state
// ===================================================================
static int grid[ROWS][COLS];
static int hp[ROWS][COLS];
static int maxHp[ROWS][COLS];

static int  floorNum = 1;
static int  money = 0;
static int  inventory[NUM_TYPES];
static int  upgradeLevel[NUM_UPGRADES];
static int  rebirths = 0;

static int  targetsLeft;
static bool floorCleared;
static int  clearTimer;

enum { MENU_NONE, MENU_SHOP, MENU_REBIRTH };
static int   menu = MENU_NONE;
static int   shopSel;
static bool  invOpen;
static float playerX = 200.0f;

static int  holdTimer;
static char toastText[64];
static int  toastTimer;

static C2D_TextBuf textBuf;

// ===================================================================
//  Helpers
// ===================================================================
#define MONEY_CAP 1500000000

static int maxFloor(void)      { return FIRST_MAX_FLOOR + FLOORS_PER_REBIRTH * rebirths; }
static int backpackCap(void)   { return packCapAt(upgradeLevel[UP_PACK]); }
static int critPermille(void)  { return critAt(upgradeLevel[UP_CRIT]); }
static int holdInterval(void)  { return intervalAt(upgradeLevel[UP_SPEED]); }

static int damageMult(void) {
    long long m = 1;
    for (int i = 0; i < rebirths; i++) { m *= REBIRTH_DMG_MULT; if (m > 1000000) break; }
    return (int)m;
}
static int clickDamage(void) { return damageAt(upgradeLevel[UP_DAMAGE]) * damageMult(); }

static int moneyPct(void) {            // permanent rebirth bonus, 100 = no bonus
    long long p = 100;
    for (int i = 0; i < rebirths; i++) { p = p * REBIRTH_MONEY_PCT / 100; if (p > 1000000) break; }
    return (int)p;
}
static int valuePermille(void) {       // Ore Value upgrade + rebirth bonus combined
    return (int)((long long)valueAt(upgradeLevel[UP_VALUE]) * moneyPct() / 100);
}
#if INVENTORY_STYLE == 1
static int worthOf(int type, int count) {
    long long v = (long long)count * BLOCKS[type].value * valuePermille() / 1000;
    return v > MONEY_CAP ? MONEY_CAP : (int)v;
}
#endif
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

static void setToast(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastTimer = 120;
}

// ===================================================================
//  Floor generation: every cell is filled with an ore that belongs to
//  this floor's section, then a few small cave pockets are carved out.
// ===================================================================
static void generateFloor(void) {
    // Which ores can spawn on this floor?
    int pool[NUM_TYPES], n = 0, totalW = 0;
    for (int t = STONE; t < NUM_TYPES; t++) {
        if (floorNum >= BLOCKS[t].firstFloor && floorNum <= BLOCKS[t].lastFloor) {
            pool[n++] = t;
            totalW += BLOCKS[t].weight;
        }
    }

    // Fill the whole field
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int roll = rand() % totalW;
            int pick = pool[0];
            for (int i = 0; i < n; i++) {
                roll -= BLOCKS[pool[i]].weight;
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
            int h = BLOCKS[t].baseHp * (100 + HP_PER_FLOOR_PCT * (floorNum - 1)) / 100;
            if (h < 1) h = 1;
            maxHp[cy][cx] = hp[cy][cx] = h;
            targetsLeft++;
        }

    floorCleared = false;
    clearTimer = 0;
    holdTimer = 0;
}

static void nextFloor(void) {
    if (floorNum < maxFloor()) floorNum++;
    generateFloor();
    setToast("Floor %d", floorNum);
}

// ===================================================================
//  Mining
// ===================================================================
static void breakBlock(int cx, int cy) {
    int t = grid[cy][cx];
    inventory[t]++;
    grid[cy][cx] = EMPTY;
    hp[cy][cx] = 0;
    targetsLeft--;
    if (targetsLeft <= 0) {
        floorCleared = true;
        clearTimer = 0;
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

static void tapBlock(int cx, int cy) {
    if (cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return;
    if (grid[cy][cx] == EMPTY) return;
    if (backpackCount() >= backpackCap()) return;     // backpack full: sell first

    int dmg = clickDamage();
    bool crit = critPermille() > 0 && (rand() % 1000) < critPermille();
    if (crit) dmg *= CRIT_MULT;

    hp[cy][cx] -= dmg;
    if (hp[cy][cx] <= 0) breakBlock(cx, cy);

    if (crit) {
        critSplash(cx, cy);
        setToast("CRITICAL HIT!");
    }
}

// Convert a touch on the bottom screen into a tap on the playfield
static void tapAtTouch(touchPosition t) {
    if (t.px < FIELD_X) return;
    tapBlock((t.px - FIELD_X) / BLOCK, t.py / BLOCK);
}

// ===================================================================
//  Seller, Shop, Rebirth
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
}

static void buyUpgrade(int id) {
    if (upgradeLevel[id] >= UPGRADES[id].maxLevel) { setToast("Already maxed"); return; }
    int cost = upgradeCost(id);
    if (money < cost) { setToast("Not enough money"); return; }
    money -= cost;
    upgradeLevel[id]++;
    setToast("%s upgraded!", UPGRADES[id].name);
}

static void describeUpgrade(int id, char* out, size_t n) {
    int lv = upgradeLevel[id];
    bool maxed = lv >= UPGRADES[id].maxLevel;
    int nx = maxed ? lv : lv + 1;
    switch (id) {
        case UP_PACK:
            snprintf(out, n, "Backpack size: %d -> %d", packCapAt(lv), packCapAt(nx));
            break;
        case UP_DAMAGE:
            snprintf(out, n, "Click damage: %d -> %d", damageAt(lv) * damageMult(), damageAt(nx) * damageMult());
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
        default:
            out[0] = '\0';
    }
}

// The altar only appears on the last floor of your current range, and only works once it is cleared
static bool altarVisible(void) { return floorNum >= maxFloor(); }

static void doRebirth(void) {
    int cost = rebirthCost();
    if (money < cost) { setToast("You need $%d", cost); return; }

    rebirths++;
    money = 0;
    for (int t = 0; t < NUM_TYPES; t++) inventory[t] = 0;
    for (int u = 0; u < NUM_UPGRADES; u++) upgradeLevel[u] = 0;
    floorNum = 1;
    menu = MENU_NONE;
    invOpen = false;
    playerX = 200.0f;
    generateFloor();
    setToast("REBORN! Rebirth #%d", rebirths);
}

// ===================================================================
//  Town layout (top screen)
// ===================================================================
#define SELLER_X0 30
#define SELLER_X1 120
#define ALTAR_X0  165
#define ALTAR_X1  235
#define SHOP_X0   280
#define SHOP_X1   370

static bool nearSeller(void) { return playerX >= SELLER_X0 && playerX <= SELLER_X1; }
static bool nearShop(void)   { return playerX >= SHOP_X0   && playerX <= SHOP_X1; }
static bool nearAltar(void)  { return altarVisible() && playerX >= ALTAR_X0 && playerX <= ALTAR_X1; }

// Button on the bottom screen shown when a floor is cleared
#define BTN_X 60
#define BTN_Y 110
#define BTN_W 200
#define BTN_H 56

// ===================================================================
//  Update
// ===================================================================
static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    if (toastTimer > 0) toastTimer--;

#if DEBUG_CHEATS
    if (kDown & KEY_X) addMoney(10000);
    if (kDown & KEY_Y) nextFloor();
#endif

    if (menu == MENU_SHOP) {
        if (kDown & KEY_DUP)   shopSel = (shopSel + NUM_UPGRADES - 1) % NUM_UPGRADES;
        if (kDown & KEY_DDOWN) shopSel = (shopSel + 1) % NUM_UPGRADES;
        if (kDown & KEY_A)     buyUpgrade(shopSel);
        if (kDown & KEY_B)     menu = MENU_NONE;
        return;   // mining is paused while a menu is open
    }
    if (menu == MENU_REBIRTH) {
        if (kDown & KEY_A) doRebirth();
        if (kDown & KEY_B) menu = MENU_NONE;
        return;
    }

#if INVENTORY_STYLE == 1
    if (kDown & KEY_R) invOpen = !invOpen;
#endif

    // Walk around town
    float move = 0.0f;
    if ((kHeld & KEY_DLEFT)  || cp.dx < -30) move -= PLAYER_SPEED;
    if ((kHeld & KEY_DRIGHT) || cp.dx >  30) move += PLAYER_SPEED;
    playerX += move;
    if (playerX < 8.0f)   playerX = 8.0f;
    if (playerX > 392.0f) playerX = 392.0f;

    if (kDown & KEY_A) {
        if (nearSeller())     sellAll();
        else if (nearShop())  { menu = MENU_SHOP; shopSel = 0; invOpen = false; }
        else if (nearAltar()) {
            if (floorCleared) { menu = MENU_REBIRTH; invOpen = false; }
            else setToast("Clear this floor first");
        }
    }

    // Mining on the bottom screen
    if (floorCleared) {
        clearTimer++;
        if ((kDown & KEY_TOUCH) && clearTimer > 20 &&
            touch.px >= BTN_X && touch.px < BTN_X + BTN_W &&
            touch.py >= BTN_Y && touch.py < BTN_Y + BTN_H) {
            if (floorNum < maxFloor()) nextFloor();
            else { generateFloor(); setToast("Digging floor %d again", floorNum); }
        }
        return;
    }

    if (kDown & KEY_TOUCH) {
        tapAtTouch(touch);                               // a fresh tap
        holdTimer = 0;
    } else if (kHeld & KEY_TOUCH) {
        int iv = holdInterval();                         // holding only works with Fast Clicks
        if (iv > 0 && ++holdTimer >= iv) {
            tapAtTouch(touch);
            holdTimer = 0;
        }
    }
}

// ===================================================================
//  Drawing
// ===================================================================
enum { AL_LEFT, AL_CENTER, AL_RIGHT };

static void drawTextf(int align, float x, float y, float scale, u32 color, const char* fmt, ...) {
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
}

static void rect(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r, g, b, a));
}

static void drawShop(void) {
    rect(16, 18, 368, 218, 12, 12, 22, 245);
    drawTextf(AL_LEFT,  28,  22, 0.6f, C2D_Color32(255, 220, 120, 255), "SHOP");
    drawTextf(AL_RIGHT, 372, 22, 0.6f, C2D_Color32(120, 230, 120, 255), "$%d", money);

    for (int i = 0; i < NUM_UPGRADES; i++) {
        float y = 50 + i * 31;
        bool sel = (i == shopSel);
        if (sel) rect(24, y - 2, 352, 29, 55, 65, 110, 255);
        else     rect(24, y - 2, 352, 29, 30, 32, 52, 255);

        drawTextf(AL_LEFT, 32, y - 1, 0.5f, C2D_Color32(255, 255, 255, 255),
                  "%s   Lv %d/%d", UPGRADES[i].name, upgradeLevel[i], UPGRADES[i].maxLevel);

        char desc[64];
        describeUpgrade(i, desc, sizeof(desc));
        drawTextf(AL_LEFT, 32, y + 14, 0.4f, C2D_Color32(190, 190, 215, 255), "%s", desc);

        if (upgradeLevel[i] >= UPGRADES[i].maxLevel) {
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, C2D_Color32(160, 160, 160, 255), "MAX");
        } else {
            int cost = upgradeCost(i);
            u32 col = (money >= cost) ? C2D_Color32(120, 230, 120, 255) : C2D_Color32(230, 110, 110, 255);
            drawTextf(AL_RIGHT, 368, y + 3, 0.5f, col, "$%d", cost);
        }
    }
    drawTextf(AL_CENTER, 200, 213, 0.42f, C2D_Color32(200, 200, 220, 255),
              "Up/Down: select    A: buy    B: close");
}

static void drawRebirthMenu(void) {
    int cost = rebirthCost();
    int newMax = maxFloor() + FLOORS_PER_REBIRTH;
    u32 white = C2D_Color32(255, 255, 255, 255);
    u32 grey  = C2D_Color32(190, 190, 215, 255);

    rect(30, 18, 340, 218, 20, 10, 32, 248);
    drawTextf(AL_CENTER, 200, 24, 0.65f, C2D_Color32(220, 140, 255, 255), "REBIRTH #%d", rebirths + 1);

    drawTextf(AL_CENTER, 200, 60,  0.5f, C2D_Color32(255, 220, 120, 255), "Cost: $%d", cost);
    drawTextf(AL_CENTER, 200, 80,  0.45f, money >= cost ? C2D_Color32(120, 230, 120, 255) : C2D_Color32(230, 110, 110, 255),
              "You have: $%d", money);

    drawTextf(AL_CENTER, 200, 110, 0.45f, white, "You KEEP (permanently):");
    drawTextf(AL_CENTER, 200, 128, 0.42f, grey,  "Click damage x%d  (total x%d)", REBIRTH_DMG_MULT, damageMult() * REBIRTH_DMG_MULT);
    drawTextf(AL_CENTER, 200, 144, 0.42f, grey,  "Ore sell value x%d.%d  (total x%d.%02d)",
              REBIRTH_MONEY_PCT / 100, (REBIRTH_MONEY_PCT % 100) / 10,
              (moneyPct() * REBIRTH_MONEY_PCT / 100) / 100, (moneyPct() * REBIRTH_MONEY_PCT / 100) % 100);
    drawTextf(AL_CENTER, 200, 160, 0.42f, grey,  "Floors up to %d unlocked", newMax);

    drawTextf(AL_CENTER, 200, 182, 0.42f, C2D_Color32(255, 150, 120, 255),
              "You RESET: floor, money, backpack, upgrades");

    drawTextf(AL_CENTER, 200, 212, 0.45f, white, "A: Rebirth        B: cancel");
}

#if INVENTORY_STYLE == 1
static void drawInventoryPopup(void) {
    rect(40, 24, 320, 176, 12, 12, 22, 240);
    drawTextf(AL_LEFT,  52,  28, 0.55f, C2D_Color32(255, 220, 120, 255), "BACKPACK  %d/%d", backpackCount(), backpackCap());
    drawTextf(AL_RIGHT, 348, 28, 0.42f, C2D_Color32(190, 190, 215, 255), "R: close");

    int row = 0;
    for (int t = STONE; t < NUM_TYPES; t++) {
        if (inventory[t] <= 0) continue;
        int col = row / 6, r = row % 6;
        if (col > 1) break;
        float x = 52 + col * 150, y = 56 + r * 22;
        rect(x, y + 2, 12, 12, BLOCKS[t].r, BLOCKS[t].g, BLOCKS[t].b, 255);
        drawTextf(AL_LEFT, x + 18, y - 1, 0.45f, C2D_Color32(255, 255, 255, 255), "%s x%d", BLOCKS[t].name, inventory[t]);
        drawTextf(AL_LEFT, x + 18, y + 11, 0.32f, C2D_Color32(120, 230, 120, 255), "worth $%d", worthOf(t, inventory[t]));
        row++;
    }
    if (row == 0)
        drawTextf(AL_CENTER, 200, 100, 0.5f, C2D_Color32(170, 170, 190, 255), "Your backpack is empty");
    else
        drawTextf(AL_CENTER, 200, 182, 0.45f, C2D_Color32(120, 230, 120, 255), "Total value: $%d", sellTotal());
}
#endif

static void drawTop(C3D_RenderTarget* top) {
    C2D_TargetClear(top, C2D_Color32(24, 26, 44, 255));
    C2D_SceneBegin(top);

    u32 white  = C2D_Color32(255, 255, 255, 255);
    u32 yellow = C2D_Color32(255, 225, 110, 255);
    bool full  = backpackCount() >= backpackCap();

    // --- Town ---
    rect(0, 190, 400, 50, 50, 90, 50, 255);                                     // ground

    rect(SELLER_X0, 130, 90, 60, 150, 100, 60, 255);                            // seller building
    rect(SELLER_X0 - 6, 120, 102, 12, 110, 50, 40, 255);
    rect(65, 160, 20, 30, 60, 35, 20, 255);
    drawTextf(AL_CENTER, 75, 98, 0.55f, white, "SELLER");

    rect(SHOP_X0, 130, 90, 60, 70, 100, 160, 255);                              // shop building
    rect(SHOP_X0 - 6, 120, 102, 12, 40, 50, 100, 255);
    rect(315, 160, 20, 30, 30, 40, 80, 255);
    drawTextf(AL_CENTER, 325, 98, 0.55f, white, "SHOP");

    if (altarVisible()) {                                                       // rebirth altar
        rect(ALTAR_X0, 150, 70, 40, 90, 50, 130, 255);
        rect(ALTAR_X0 - 5, 142, 80, 10, 60, 30, 100, 255);
        rect(ALTAR_X0 + 25, 120, 20, 22, floorCleared ? 220 : 90, floorCleared ? 140 : 60, floorCleared ? 255 : 120, 255);
        drawTextf(AL_CENTER, 200, 98, 0.55f, C2D_Color32(220, 140, 255, 255), "ALTAR");
    }

    rect(playerX - 6, 166, 12, 24, 240, 210, 120, 255);                         // player

    if (nearSeller())     drawTextf(AL_CENTER, 200, 200, 0.5f, white, "A: Sell everything");
    else if (nearShop())  drawTextf(AL_CENTER, 200, 200, 0.5f, white, "A: Open shop");
    else if (nearAltar()) drawTextf(AL_CENTER, 200, 200, 0.5f, white, floorCleared ? "A: Rebirth" : "Clear the floor to rebirth");
    else                  drawTextf(AL_CENTER, 200, 200, 0.5f, C2D_Color32(170, 190, 170, 255),
                                    "D-Pad / Circle Pad: walk");

    // --- HUD ---
    drawTextf(AL_LEFT,   8,   4, 0.6f, white,  "Floor %d/%d", floorNum, maxFloor());
    drawTextf(AL_CENTER, 200, 4, 0.6f, C2D_Color32(120, 230, 120, 255), "$%d", money);
    drawTextf(AL_RIGHT,  392, 4, 0.6f, full ? C2D_Color32(255, 160, 60, 255) : white,
              "Pack %d/%d", backpackCount(), backpackCap());

    // backpack fill bar
    rect(300, 26, 92, 6, 50, 52, 76, 255);
    rect(300, 26, 92.0f * backpackCount() / backpackCap(), 6,
         full ? 255 : 120, full ? 160 : 200, full ? 60 : 255, 255);

    drawTextf(AL_LEFT, 8, 24, 0.45f, C2D_Color32(200, 200, 230, 255), "Blocks left: %d", targetsLeft);
    if (rebirths > 0)
        drawTextf(AL_LEFT, 8, 40, 0.42f, C2D_Color32(220, 140, 255, 255), "Rebirths: %d", rebirths);

    if (full)
        drawTextf(AL_CENTER, 200, 56, 0.5f, C2D_Color32(255, 160, 60, 255), "Backpack full! Visit the Seller.");

#if INVENTORY_STYLE == 1
    if (invOpen && menu == MENU_NONE) drawInventoryPopup();
    else if (menu == MENU_NONE)
        drawTextf(AL_RIGHT, 392, 40, 0.38f, C2D_Color32(150, 150, 180, 255), "R: backpack");
#endif

    if (menu == MENU_SHOP)    drawShop();
    if (menu == MENU_REBIRTH) drawRebirthMenu();

    if (toastTimer > 0)
        drawTextf(AL_CENTER, 200, (menu != MENU_NONE) ? 4 : 76, 0.55f, yellow, "%s", toastText);
}

static void drawBottom(C3D_RenderTarget* bot) {
    C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(bot);

    // Side decoration areas (placeholders for now) and a frame around the field
    rect(0, 0, FIELD_X, 240, 28, 26, 36, 255);
    rect(FIELD_X + COLS * BLOCK, 0, 320 - FIELD_X - COLS * BLOCK, 240, 28, 26, 36, 255);
    rect(FIELD_X - 3, 0, COLS * BLOCK + 6, 240, 80, 66, 50, 255);

    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            int t = grid[y][x];
            int r = BLOCKS[t].r, g = BLOCKS[t].g, b = BLOCKS[t].b;
            if (t != EMPTY && maxHp[y][x] > 1) {            // damaged blocks get darker
                int f = 45 + 55 * hp[y][x] / maxHp[y][x];
                r = r * f / 100;
                g = g * f / 100;
                b = b * f / 100;
            }
            rect(FIELD_X + x * BLOCK, y * BLOCK, BLOCK - 1, BLOCK - 1, r, g, b, 255);
        }



    if (floorCleared) {
        rect(0, 0, 320, 240, 0, 0, 0, 170);
        bool last = floorNum >= maxFloor();
        drawTextf(AL_CENTER, 160, 40, 0.8f, C2D_Color32(255, 255, 255, 255), "FLOOR %d CLEARED!", floorNum);
        if (last) {
            drawTextf(AL_CENTER, 160, 74, 0.5f, C2D_Color32(220, 140, 255, 255), "Final floor! Rebirth at the Altar");
            drawTextf(AL_CENTER, 160, 90, 0.45f, C2D_Color32(190, 190, 215, 255), "(costs $%d), or farm more money", rebirthCost());
        }
        rect(BTN_X, BTN_Y, BTN_W, BTN_H, 40, 140, 70, 255);
        drawTextf(AL_CENTER, 160, BTN_Y + 12, 0.8f, C2D_Color32(255, 255, 255, 255), last ? "Dig Again" : "Next Floor");
    }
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
    generateFloor();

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
        drawBottom(bot);
        C3D_FrameEnd(0);
    }

    C2D_TextBufDelete(textBuf);
    C2D_Fini();
    C3D_Fini();
    cfguExit();
    gfxExit();
    return 0;
}
