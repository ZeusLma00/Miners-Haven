// Miner's Haven - 3DS homebrew
// Top screen: town (Seller + Shop) and HUD. Bottom screen: the cave you mine with the stylus.

#include <3ds.h>
#include <citro2d.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

// Set to 0 before you release. X = +$100, Y = skip to the next floor.
#define DEBUG_CHEATS 1

// ===================================================================
//  TUNING - change these numbers to rebalance the game
// ===================================================================
#define START_BACKPACK   5     // ore slots at the start
#define CRIT_MULT        25    // critical click = this many times click damage
#define CRIT_SPLASH      5     // extra neighboring blocks a crit breaks
#define MIN_ORES         4     // every floor from floor 2 has at least this many ores
#define PLAYER_SPEED     3.0f  // walking speed in the town (pixels per frame)

// ===================================================================
//  Grid
// ===================================================================
#define BLOCK 16
#define COLS  20   // 320 / 16
#define ROWS  15   // 240 / 16

// ===================================================================
//  Block / ore types. To add a new ore: add it to the enum (before
//  NUM_TYPES) and add one row to BLOCKS[] below. That's it.
// ===================================================================
enum { EMPTY, STONE, COAL, IRON, COPPER, NUM_TYPES };

typedef struct {
    const char* name;
    u8 r, g, b;
    int baseHp;       // taps worth of health on floor 1
    int value;        // sell price
    int unlockFloor;  // first floor it can appear on
    int chance;       // per-mille chance per solid block (rarest ores are rolled first)
} BlockInfo;

static const BlockInfo BLOCKS[NUM_TYPES] = {
    //  name       r    g    b   hp  value  unlock  chance
    { "Dirt",     60,  40,  25,   0,    0,     0,      0 },
    { "Stone",   120, 120, 120,   1,    1,     1,      0 },
    { "Coal",     35,  35,  40,   2,    4,     2,    220 },
    { "Iron",    205, 165, 140,   3,   10,     3,    120 },
    { "Copper",  215, 120,  50,   4,   22,     5,     90 },
};

// ===================================================================
//  Upgrades
// ===================================================================
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_CRIT, NUM_UPGRADES };

typedef struct {
    const char* name;
    int baseCost;
    double growth;   // cost is multiplied by this for each level bought
    int maxLevel;
} UpgradeInfo;

static const UpgradeInfo UPGRADES[NUM_UPGRADES] = {
    { "Backpack",     15, 1.45, 20 },
    { "Click Damage", 25, 1.60, 25 },
    { "Fast Clicks",  40, 1.50, 10 },
    { "Crit Chance",  60, 1.55, 20 },
};

// Stats as a function of upgrade level
static int packCapAt(int lv)  { return START_BACKPACK + 5 * lv; }
static int damageAt(int lv)   { return 1 + lv; }
static int critAt(int lv)     { return 5 * lv; }             // per-mille: level 1 = 0.5%
static int intervalAt(int lv) {                              // frames between held taps; 0 = off
    if (lv <= 0) return 0;
    int v = 45 - 4 * lv;
    return v < 5 ? 5 : v;
}
static int rateTenthsAt(int lv) {                            // taps/sec * 10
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

static int  targetsLeft;
static bool stoneIsTarget;   // true on floors that have no ores (floor 1)
static bool floorCleared;
static int  clearTimer;

static bool shopOpen;
static int  shopSel;
static float playerX = 200.0f;

static int  holdTimer;
static char toastText[64];
static int  toastTimer;

static C2D_TextBuf textBuf;

// ===================================================================
//  Helpers
// ===================================================================
static int backpackCap(void)   { return packCapAt(upgradeLevel[UP_PACK]); }
static int clickDamage(void)   { return damageAt(upgradeLevel[UP_DAMAGE]); }
static int critPermille(void)  { return critAt(upgradeLevel[UP_CRIT]); }
static int holdInterval(void)  { return intervalAt(upgradeLevel[UP_SPEED]); }

static int backpackCount(void) {
    int n = 0;
    for (int t = STONE; t < NUM_TYPES; t++) n += inventory[t];
    return n;
}

static int upgradeCost(int id) {
    double c = UPGRADES[id].baseCost;
    for (int i = 0; i < upgradeLevel[id]; i++) c *= UPGRADES[id].growth;
    return (int)c;
}

static bool isTarget(int type) {
    return stoneIsTarget ? (type == STONE) : (type >= COAL);
}

static void setToast(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(toastText, sizeof(toastText), fmt, ap);
    va_end(ap);
    toastTimer = 120;
}

// ===================================================================
//  Floor generation: carve a cave out of solid rock with a random
//  walk, then sprinkle ores in what's left.
// ===================================================================
static void generateFloor(void) {
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++) {
            grid[y][x] = STONE;
            hp[y][x] = maxHp[y][x] = 0;
        }

    int solidTarget = 20 + floorNum * 5;       // deeper floors have more rock
    if (solidTarget > 210) solidTarget = 210;
    int solid = ROWS * COLS;

    // Random-walk "digger"
    int x = rand() % COLS, y = rand() % ROWS;
    for (int steps = 0; solid > solidTarget && steps < 50000; steps++) {
        if (grid[y][x] != EMPTY) { grid[y][x] = EMPTY; solid--; }
        if (rand() % 30 == 0) {                 // occasionally jump to start a new branch
            x = rand() % COLS;
            y = rand() % ROWS;
        } else {
            switch (rand() % 4) {
                case 0:  if (x > 0)        x--; break;
                case 1:  if (x < COLS - 1) x++; break;
                case 2:  if (y > 0)        y--; break;
                default: if (y < ROWS - 1) y++; break;
            }
        }
    }
    while (solid > solidTarget) {               // safety net, should never run
        int rx = rand() % COLS, ry = rand() % ROWS;
        if (grid[ry][rx] != EMPTY) { grid[ry][rx] = EMPTY; solid--; }
    }

    // Place ores (rarest first so rare ores aren't crowded out)
    int ores = 0;
    for (int cy = 0; cy < ROWS; cy++)
        for (int cx = 0; cx < COLS; cx++) {
            if (grid[cy][cx] == EMPTY) continue;
            for (int t = NUM_TYPES - 1; t >= COAL; t--) {
                if (floorNum >= BLOCKS[t].unlockFloor && (rand() % 1000) < BLOCKS[t].chance) {
                    grid[cy][cx] = t;
                    ores++;
                    break;
                }
            }
        }

    // Guarantee a minimum number of ores from floor 2 on
    if (floorNum >= BLOCKS[COAL].unlockFloor) {
        for (int tries = 0; ores < MIN_ORES && tries < 2000; tries++) {
            int cx = rand() % COLS, cy = rand() % ROWS;
            if (grid[cy][cx] != STONE) continue;
            int t = COAL + rand() % (NUM_TYPES - COAL);
            if (floorNum < BLOCKS[t].unlockFloor) t = COAL;
            grid[cy][cx] = t;
            ores++;
        }
    }

    // Health + objective
    stoneIsTarget = (ores == 0);
    targetsLeft = 0;
    for (int cy = 0; cy < ROWS; cy++)
        for (int cx = 0; cx < COLS; cx++) {
            int t = grid[cy][cx];
            if (t == EMPTY) continue;
            maxHp[cy][cx] = BLOCKS[t].baseHp + (floorNum - 1) / 8;   // gets tougher over time
            hp[cy][cx] = maxHp[cy][cx];
            if (isTarget(t)) targetsLeft++;
        }

    floorCleared = false;
    clearTimer = 0;
    holdTimer = 0;
}

static void nextFloor(void) {
    floorNum++;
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
    if (isTarget(t)) {
        targetsLeft--;
        if (targetsLeft <= 0) {
            floorCleared = true;
            clearTimer = 0;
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

// ===================================================================
//  Seller and Shop
// ===================================================================
static void sellAll(void) {
    int total = 0;
    for (int t = STONE; t < NUM_TYPES; t++) {
        total += inventory[t] * BLOCKS[t].value;
        inventory[t] = 0;
    }
    if (total > 0) {
        money += total;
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
            snprintf(out, n, "Click damage: %d -> %d", damageAt(lv), damageAt(nx));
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
        default:
            out[0] = '\0';
    }
}

// ===================================================================
//  Town layout (top screen)
// ===================================================================
#define SELLER_X0 30
#define SELLER_X1 120
#define SHOP_X0   280
#define SHOP_X1   370

static bool nearSeller(void) { return playerX >= SELLER_X0 && playerX <= SELLER_X1; }
static bool nearShop(void)   { return playerX >= SHOP_X0   && playerX <= SHOP_X1; }

// "Next floor" button on the bottom screen
#define BTN_X 60
#define BTN_Y 100
#define BTN_W 200
#define BTN_H 56

// ===================================================================
//  Update
// ===================================================================
static void update(u32 kDown, u32 kHeld, touchPosition touch, circlePosition cp) {
    if (toastTimer > 0) toastTimer--;

#if DEBUG_CHEATS
    if (kDown & KEY_X) money += 100;
    if (kDown & KEY_Y) nextFloor();
#endif

    if (shopOpen) {
        if (kDown & KEY_DUP)   shopSel = (shopSel + NUM_UPGRADES - 1) % NUM_UPGRADES;
        if (kDown & KEY_DDOWN) shopSel = (shopSel + 1) % NUM_UPGRADES;
        if (kDown & KEY_A)     buyUpgrade(shopSel);
        if (kDown & KEY_B)     shopOpen = false;
        return;   // mining is paused while the shop is open
    }

    // Walk around town
    float move = 0.0f;
    if ((kHeld & KEY_DLEFT)  || cp.dx < -30) move -= PLAYER_SPEED;
    if ((kHeld & KEY_DRIGHT) || cp.dx >  30) move += PLAYER_SPEED;
    playerX += move;
    if (playerX < 8.0f)   playerX = 8.0f;
    if (playerX > 392.0f) playerX = 392.0f;

    if (kDown & KEY_A) {
        if (nearSeller())    sellAll();
        else if (nearShop()) { shopOpen = true; shopSel = 0; }
    }

    // Mining on the bottom screen
    if (floorCleared) {
        clearTimer++;
        if ((kDown & KEY_TOUCH) && clearTimer > 20 &&
            touch.px >= BTN_X && touch.px < BTN_X + BTN_W &&
            touch.py >= BTN_Y && touch.py < BTN_Y + BTN_H) {
            nextFloor();
        }
        return;
    }

    if (kDown & KEY_TOUCH) {
        tapBlock(touch.px / BLOCK, touch.py / BLOCK);   // a fresh tap
        holdTimer = 0;
    } else if (kHeld & KEY_TOUCH) {
        int iv = holdInterval();                         // holding only works with Fast Clicks
        if (iv > 0 && ++holdTimer >= iv) {
            tapBlock(touch.px / BLOCK, touch.py / BLOCK);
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
    rect(16, 24, 368, 204, 12, 12, 22, 245);
    drawTextf(AL_LEFT,  28,  30, 0.65f, C2D_Color32(255, 220, 120, 255), "SHOP");
    drawTextf(AL_RIGHT, 372, 30, 0.65f, C2D_Color32(120, 230, 120, 255), "$%d", money);

    for (int i = 0; i < NUM_UPGRADES; i++) {
        float y = 62 + i * 36;
        bool sel = (i == shopSel);
        if (sel) rect(24, y - 2, 352, 34, 55, 65, 110, 255);
        else     rect(24, y - 2, 352, 34, 30, 32, 52, 255);

        drawTextf(AL_LEFT, 32, y, 0.55f, C2D_Color32(255, 255, 255, 255),
                  "%s   Lv %d/%d", UPGRADES[i].name, upgradeLevel[i], UPGRADES[i].maxLevel);

        char desc[64];
        describeUpgrade(i, desc, sizeof(desc));
        drawTextf(AL_LEFT, 32, y + 17, 0.42f, C2D_Color32(190, 190, 215, 255), "%s", desc);

        if (upgradeLevel[i] >= UPGRADES[i].maxLevel) {
            drawTextf(AL_RIGHT, 368, y + 4, 0.55f, C2D_Color32(160, 160, 160, 255), "MAX");
        } else {
            int cost = upgradeCost(i);
            u32 col = (money >= cost) ? C2D_Color32(120, 230, 120, 255) : C2D_Color32(230, 110, 110, 255);
            drawTextf(AL_RIGHT, 368, y + 4, 0.55f, col, "$%d", cost);
        }
    }
    drawTextf(AL_CENTER, 200, 208, 0.45f, C2D_Color32(200, 200, 220, 255),
              "Up/Down: select    A: buy    B: close");
}

static void drawTop(C3D_RenderTarget* top) {
    C2D_TargetClear(top, C2D_Color32(24, 26, 44, 255));
    C2D_SceneBegin(top);

    u32 white  = C2D_Color32(255, 255, 255, 255);
    u32 yellow = C2D_Color32(255, 225, 110, 255);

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

    rect(playerX - 6, 166, 12, 24, 240, 210, 120, 255);                         // player

    if (nearSeller())    drawTextf(AL_CENTER, 200, 200, 0.5f, white, "A: Sell everything");
    else if (nearShop()) drawTextf(AL_CENTER, 200, 200, 0.5f, white, "A: Open shop");
    else                 drawTextf(AL_CENTER, 200, 200, 0.5f, C2D_Color32(170, 190, 170, 255),
                                   "D-Pad / Circle Pad: walk");

    // --- HUD ---
    drawTextf(AL_LEFT,   8,   4, 0.6f, white,  "Floor %d", floorNum);
    drawTextf(AL_CENTER, 200, 4, 0.6f, C2D_Color32(120, 230, 120, 255), "$%d", money);
    drawTextf(AL_RIGHT,  392, 4, 0.6f, white,  "Pack %d/%d", backpackCount(), backpackCap());

    for (int t = STONE; t < NUM_TYPES; t++) {
        float x = 8 + (t - 1) * 98;
        rect(x, 28, 12, 12, BLOCKS[t].r, BLOCKS[t].g, BLOCKS[t].b, 255);
        drawTextf(AL_LEFT, x + 16, 25, 0.5f, white, "%s %d", BLOCKS[t].name, inventory[t]);
    }

    drawTextf(AL_LEFT, 8, 47, 0.5f, C2D_Color32(200, 200, 230, 255),
              "%s left on this floor: %d", stoneIsTarget ? "Stone" : "Ore", targetsLeft);

    if (backpackCount() >= backpackCap())
        drawTextf(AL_CENTER, 200, 68, 0.5f, C2D_Color32(255, 160, 60, 255),
                  "Backpack full! Visit the Seller.");

    if (shopOpen) drawShop();

    if (toastTimer > 0)
        drawTextf(AL_CENTER, 200, shopOpen ? 30 : 84, 0.55f, yellow, "%s", toastText);
}

static void drawBottom(C3D_RenderTarget* bot) {
    C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
    C2D_SceneBegin(bot);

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
            rect(x * BLOCK, y * BLOCK, BLOCK - 1, BLOCK - 1, r, g, b, 255);
        }

    if (floorCleared) {
        rect(0, 0, 320, 240, 0, 0, 0, 170);
        drawTextf(AL_CENTER, 160, 55, 0.8f, C2D_Color32(255, 255, 255, 255), "FLOOR CLEARED!");
        rect(BTN_X, BTN_Y, BTN_W, BTN_H, 40, 140, 70, 255);
        drawTextf(AL_CENTER, 160, BTN_Y + 12, 0.8f, C2D_Color32(255, 255, 255, 255), "Next Floor");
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