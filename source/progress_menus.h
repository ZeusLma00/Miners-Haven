// Miner's Haven 3D - the progress menus, in the menu kit's look (ui.h): Worlds, the
// Stats Board with the ore collection, the Trophy Hall, the Wardrobe and the Rebirth
// Room's panels. Part of main.c (it #includes this once, after its drawing helpers):
// it reads the game's own state directly, so it isn't a header for anyone else.
//
// Each menu has a Top (400 x 240), a Bottom (320 x 240, touch) and a Tick (buttons + touch).
// Lists and grids are always on the touch screen; the top screen shows what you picked, big.

#define PM_KEYS_UP    (KEY_DUP | KEY_CPAD_UP)
#define PM_KEYS_DOWN  (KEY_DDOWN | KEY_CPAD_DOWN)
#define PM_KEYS_LEFT  (KEY_DLEFT | KEY_CPAD_LEFT)
#define PM_KEYS_RIGHT (KEY_DRIGHT | KEY_CPAD_RIGHT)

// ---- shared bits ----
static int pmClamp(int v, int n) { return v < 0 ? 0 : v >= n ? n - 1 : v; }
static void pmOre(int ore, float x, float y, float scale, int shade) {       // an ore block, 16 px at scale 1
    C2D_ViewTranslate(x, y);
    C2D_ViewScale(scale, scale);
    drawOreBlock(ore, 0, 0, shade, 0);
    C2D_ViewReset();
}
static void pmCenterIcon(int icon, float cx, float cy, float s, float a) { uiIcon(icon, floorf(cx - 8 * s), floorf(cy - 8 * s), s, a); }
// Moves a grid cursor with the D-Pad or Circle Pad; true if it moved
static bool pmGridMove(int* sel, int n, int cols, u32 kDown) {
    int s = *sel;
    if (kDown & PM_KEYS_LEFT)  s = s > 0 ? s - 1 : n - 1;
    if (kDown & PM_KEYS_RIGHT) s = s + 1 < n ? s + 1 : 0;
    if (kDown & PM_KEYS_UP)    s = s >= cols ? s - cols : s + (n - 1 - s) / cols * cols;
    if (kDown & PM_KEYS_DOWN)  s = s + cols < n ? s + cols : s / cols < (n - 1) / cols ? n - 1 : s % cols;
    if (s == *sel) return false;
    *sel = s;
    return true;
}

// ===================================================================
//  Worlds: one card per world on the touch screen, each in its own world's materials.
//  The top screen is a window into the one you picked.
// ===================================================================
#define WC_X 14
#define WC_Y 34
#define WC_W 292
#define WC_H 35
#define WC_PITCH 37
static int worldsOpen(void) {                       // how many worlds you can go to
    int unlocked = (rebirths < 1 && cavesPortalCheat) ? 1 : rebirths;        // cheat opens Crimson World
    if (cavesAllCheat) unlocked = NUM_CAVES - 1;
    return unlocked + 1 < NUM_CAVES ? unlocked + 1 : NUM_CAVES;
}
static int worldsShown(void) { int n = worldsOpen(); return n < NUM_CAVES ? n + 1 : n; }     // + the next one, to look at
static void worldsHow(char* out, size_t n, int w) { snprintf(out, n, w == 1 ? "Rebirth once to open it" : "Rebirth %d times to open it", w); }

static void worldsGo(void) {
    if (menuSel >= worldsOpen()) {
        if (menuSel == 1) setToast("Rebirth once to open this world");
        else setToast("Rebirth %d times to open this world", menuSel);
        playSfx(SFX_DENY);
    } else if (menuSel == curCave) { setToast("You're already here"); playSfx(SFX_DENY); }
    else if (backpackCount() > 0)  { setToast("Sell your ore before switching worlds"); playSfx(SFX_DENY); }
    else { switchCave(menuSel); menu = MENU_NONE; }
}
static void worldsTick(u32 kDown, touchPosition t) {
    int n = menuRowCount(), was = menuSel;
    if (menuSel >= n) menuSel = n - 1;
    if (kDown & PM_KEYS_UP)   menuSel = (menuSel + n - 1) % n;
    if (kDown & PM_KEYS_DOWN) menuSel = (menuSel + 1) % n;
    if (menuSel != was) playSfx(SFX_CURSOR);
    if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); return; }
    if (kDown & KEY_A) { worldsGo(); return; }
    if (kDown & KEY_TOUCH)
        for (int i = 0; i < n; i++)
            if (uiHit(WC_X, WC_Y + i * WC_PITCH, WC_W, WC_H, t.px, t.py)) {
                if (i == menuSel) worldsGo();       // tap to look, tap again to go
                else { menuSel = i; playSfx(SFX_CURSOR); }
                return;
            }
}

// The ores of a world, worked out once each: t is found on some floor of it
static int worldOres(int w, const u8** list) {
    static u8 ids[NUM_CAVES][NUM_TYPES];
    static signed char n[NUM_CAVES] = { -1, -1, -1, -1, -1 };
    if (n[w] < 0) {
        n[w] = 0;
        for (int t = STONE; t < NUM_TYPES; t++)
            for (int f = CAVES[w].minFloor; f <= CAVES[w].maxFloor; f += 3)
                if (orePctAt(t, w, f) > 0) { ids[w][(int)n[w]++] = (u8)t; break; }
    }
    *list = ids[w];
    return n[w];
}

static void drawWorldsTop(void) {
    int w = pmClamp(menuSel, NUM_CAVES), was = uiTheme();
    bool open = w < worldsOpen();
    uiSetTheme(w);
    scenerySetWorld(w);                             // the view: that world's own sky, hills and trees
    drawOutsideBack(frameCount);
    scenerySetWorld(curCave);
    if (!open) rect(0, 0, 400, 240, 6, 6, 14, 150);
    uiShade(400, 240, 0.35f);
    uiSign(200, 4, CAVES[w].name, UI_IC_NONE);

    uiPanel(8, 104, 384, 134);
    uiGlow(62, 158, 46, uiCol(UIC_GLOW), open ? 0.55f : 0.2f);
    uiWell(24, 120, 76, 76);
    uiEmblem(w, 30, 126 + (open ? floorf(sinf(frameCount * 0.05f) * 1.5f) : 0), 2.0f);
    if (!open) {
        char how[48];
        worldsHow(how, sizeof how, w);
        rect(26, 122, 72, 72, 8, 8, 14, 150);
        pmCenterIcon(UI_IC_LOCK, 62, 158, 2, 1);
        uiTitleCol(UI_LEFT, 112, 122, 0, uiCol(UIC_DIM), "Not open yet");
        uiText(UI_LEFT, 112, 148, 0.5f, uiCol(UIC_GOLD), "%s", how);
        uiText(UI_LEFT, 112, 168, 0.42f, uiCol(UIC_DIM), "You have been reborn %d time%s.", rebirths, rebirths == 1 ? "" : "s");
        uiText(UI_LEFT, 112, 184, 0.42f, uiCol(UIC_DIM), "The guide in the Rebirth Room can help.");
        uiDivider(200, 200, 300);
        uiText(UI_CENTER, 200, 211, 0.42f, uiCol(UIC_TEXT), "%d floors, ores worth x%d.%02d", CAVES[w].maxFloor, CAVES[w].valuePct / 100, CAVES[w].valuePct % 100);
        uiSetTheme(was);
        return;
    }
    int fl = w == curCave ? floorNum : caveFloor[w], mx = CAVES[w].maxFloor;
    uiText(UI_LEFT, 112, 123, 0.5f, uiCol(UIC_TITLE), "Floor %d", fl);
    uiText(UI_RIGHT, 266, 126, 0.4f, uiCol(UIC_DIM), "of %d", mx);
    uiBar(112, 140, 154, (float)fl / mx, uiCol(UIC_GLOW));
    uiIcon(UI_IC_COIN, 112, 156, 1, 1);
    uiText(UI_LEFT, 132, 157, 0.42f, uiCol(UIC_TEXT), "Ore value");
    uiText(UI_RIGHT, 266, 157, 0.42f, uiCol(UIC_GOOD), "x%d.%02d", CAVES[w].valuePct / 100, CAVES[w].valuePct % 100);
    uiIcon(UI_IC_SHIELD, 112, 175, 1, 1);
    uiText(UI_LEFT, 132, 176, 0.42f, uiCol(UIC_TEXT), "Block health");
    uiText(UI_RIGHT, 266, 176, 0.42f, uiCol(UIC_BAD), "x%d.%02d", CAVES[w].hpPct / 100, CAVES[w].hpPct % 100);
    // its key: the final boss drops it
    uiWell(278, 120, 98, 76);
    bool won = worldKey[w] != KEY_NONE;
    if (won) uiGlow(327, 143, 36, uiCol(UIC_GLOW), 0.4f);
    drawWorldKey(303, 129, 3, w, !won);
    uiText(UI_CENTER, 327, 164, 0.4f, uiCol(won ? UIC_GOOD : UIC_TEXT), "%s", worldKey[w] == KEY_USED ? "Key used" : won ? "Key won" : "No key yet");
    uiTextFit(UI_CENTER, 327, 179, 0.36f, 88, uiCol(UIC_DIM), won ? "Final boss beaten" : "Boss on floor %d", mx);
    // what you can dig up there; ores you never mined stay in the dark
    const u8* ore;
    int n = worldOres(w, &ore);
    float pitch = n > 1 ? 336.0f / (n - 1) : 0, x0 = 24;
    if (pitch > 19) { pitch = 19; x0 = floorf(200 - ((n - 1) * 19 + 16) / 2.0f); }
    for (int i = 0; i < n; i++) {
        float x = floorf(x0 + i * pitch);
        rect(x - 1, 203, 18, 18, 0, 0, 0, 150);
        pmOre(ore[i], x, 204, 1, oreMined[ore[i]] > 0 ? 100 : 16);
    }
    uiSetTheme(was);
}

static void drawWorldsBottom(void) {
    int was = uiTheme(), open = worldsOpen(), shown = worldsShown();
    uiSetTheme(curCave);
    uiScreen(320);
    uiSign(160, 0, "Worlds", UI_IC_GLOBE);
    for (int i = 0; i < NUM_CAVES; i++) {
        float x = WC_X, y = WC_Y + i * WC_PITCH;
        bool sel = i == menuSel, locked = i >= open;
        uiSetTheme(i < shown ? i : curCave);                           // each card is made of its own world
        if (sel) uiGlow(x + WC_W / 2, y + WC_H / 2, WC_W * 0.5f, uiCol(UIC_GLOW), 0.2f);
        uiRow(x, y, WC_W, WC_H, sel);
        if (i >= shown) {                                              // further away: you don't even know its name
            pmCenterIcon(UI_IC_LOCK, x + 24, y + 17, 1, 0.45f);
            uiText(UI_LEFT, x + 48, y + 9, 0.46f, uiCol(UIC_OFF), "? ? ?");
            continue;
        }
        uiEmblem(i, x + 8, y + 1, 1);
        if (locked) {
            char how[48];
            worldsHow(how, sizeof how, i);
            rect(x + 8, y + 2, 32, 31, 10, 8, 14, 150);
            pmCenterIcon(UI_IC_LOCK, x + 24, y + 17, 1, 1);
            uiText(UI_LEFT, x + 48, y + 2, 0.5f, uiCol(UIC_DIM), "%s", CAVES[i].name);
            uiText(UI_LEFT, x + 48, y + 18, 0.4f, uiCol(UIC_OFF), "%s", how);
        } else {
            int fl = i == curCave ? floorNum : caveFloor[i];
            uiTitle(UI_LEFT, x + 46, y - 4, 0, CAVES[i].name);
            if (i == curCave) uiText(UI_LEFT, x + 48, y + 20, 0.38f, uiCol(UIC_GOOD), "You are here");
            else uiText(UI_LEFT, x + 48, y + 20, 0.38f, uiCol(UIC_DIM), "Ores worth x%d.%02d", CAVES[i].valuePct / 100, CAVES[i].valuePct % 100);
            uiTextFit(UI_CENTER, x + 245, y + 2, 0.4f, 82, uiCol(UIC_TEXT), "Floor %d / %d", fl, CAVES[i].maxFloor);
            uiBar(x + 206, y + 17, 78, (float)fl / CAVES[i].maxFloor, uiCol(UIC_GLOW));
        }
        if (sel) uiPointer(x - 1, y + WC_H / 2);
    }
    uiSetTheme(curCave);
    if (menuSel < open && menuSel != curCave && backpackCount() > 0) uiText(UI_CENTER, 160, 220, 0.42f, uiCol(UIC_BAD), "Sell your ore first, then you can travel");
    else uiHint(160, 220, UI_CENTER, menuSel >= open || menuSel == curCave ? "{UD} Look   {B} Back" : "{A} Travel   {UD} Look   {B} Back");
    uiSetTheme(was);
}

// ===================================================================
//  Stats Board: every number on the top screen, the ore collection on the touch screen
// ===================================================================
#define ORES_N    (NUM_TYPES - STONE)
#define OC_COLS   10
#define OC_X      15
#define OC_Y      36
#define OC_PW     29                                // from one block to the next
#define OC_PH     31
#define ASK_WIPE_X 34                               // "wipe your save?" buttons
#define ASK_KEEP_X 164
#define ASK_BTN_Y  152
#define ASK_BTN_W  122
#define ASK_BTN_H  34

static void statCard(float x, float y, float w, float h, int icon, const char* title) {
    uiWell(x, y, w, h);
    uiIcon(icon, x + 6, y + 4, 1, 1);
    uiText(UI_LEFT, x + 26, y + 4, 0.46f, uiCol(UIC_TITLE), "%s", title);
    u32 c = uiFade(uiCol(UIC_GLOW), 0.45f), c0 = uiFade(c, 0);
    C2D_DrawRectangle(x + 6, y + 21, 0, w - 12, 1, c, c0, c, c0);
}
static void statRow(float x, float y, float w, const char* label, u32 col, const char* fmt, ...) __attribute__((format(printf, 6, 7)));
static void statRow(float x, float y, float w, const char* label, u32 col, const char* fmt, ...) {
    char v[40];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(v, sizeof v, fmt, ap);
    va_end(ap);
    float lw = uiText(UI_LEFT, x + 8, y, 0.4f, uiCol(UIC_DIM), "%s", label);
    uiTextFit(UI_RIGHT, x + w - 8, y - 1, 0.44f, w - 22 - lw, col, "%s", v);
}

static void drawStatsTop(void) {
    char v[40];
    long long ore = 0;
    for (int t = STONE; t < NUM_TYPES; t++) ore += oreMined[t];
    u32 val = C2D_Color32(255, 255, 255, 255), gld = uiCol(UIC_GOLD);
    uiScreen(400);
    uiSign(200, 0, "Stats Board", UI_IC_CHART);
    const float L = 14, R = 203, W = 183, T = 36, B = 114, D = 13.5f;

    statCard(L, T, W, 75, UI_IC_CLOCK, "Time");
    fmtTime(v, sizeof v, playFrames);  statRow(L, T + 25, W, "Play time", val, "%s", v);
    fmtTime(v, sizeof v, runFrames);   statRow(L, T + 40, W, "This run", val, "%s", v);
    if (bestRebirthFrames > 0) fmtTime(v, sizeof v, bestRebirthFrames); else snprintf(v, sizeof v, "--");
    statRow(L, T + 55, W, "Fastest rebirth", val, "%s", v);

    statCard(R, T, W, 75, UI_IC_COIN, "Riches");
    fmtNum(v, sizeof v, statEarned);   statRow(R, T + 25, W, "Money earned", gld, "$%s", v);
    fmtNum(v, sizeof v, ore);          statRow(R, T + 40, W, "Ore collected", val, "%s", v);
    statRow(R, T + 55, W, "Achievement bonus", gld, "+%d%%", achBonusPct());

    statCard(L, B, W, 78, UI_IC_PICK, "Digging");
    statRow(L, B + 24, W, "Max depth", val, "%d", deepestAny());
    fmtNum(v, sizeof v, statFloors);   statRow(L, B + 24 + D, W, "Floors cleared", val, "%s", v);
    fmtNum(v, sizeof v, statBlocks);   statRow(L, B + 24 + 2 * D, W, "Blocks broken", val, "%s", v);
    fmtNum(v, sizeof v, statCrits);    statRow(L, B + 24 + 3 * D, W, "Critical hits", val, "%s", v);

    const float D5 = 11.0f;                                            // five rows here, a little closer together
    statCard(R, B, W, 78, UI_IC_STAR, "Life");
    statRow(R, B + 21, W, "Rebirths", val, "%d", rebirths);
    fmtNum(v, sizeof v, statPicks);    statRow(R, B + 21 + D5, W, "Tools crafted", val, "%s", v);
    fmtNum(v, sizeof v, statGems);     statRow(R, B + 21 + 2 * D5, W, "Perfect gems cut", val, "%s", v);
    fmtNum(v, sizeof v, statPotions);  statRow(R, B + 21 + 3 * D5, W, "Potions crafted", val, "%s", v);
    fmtNum(v, sizeof v, statPetBlocks); statRow(R, B + 21 + 4 * D5, W, "Mined by pets", val, "%s", v);

    // what you carry: the tool in hand, the pets at your side
    const PickInfo* pk = &PICKS[pickTier];
    uiWell(L, 195, 372, 29);
    drawToolIcon(L + 7, 200, pk);
    uiTextFit(UI_LEFT, L + 30, 202, 0.42f, 150, uiCol(UIC_TEXT), "%s  x%d.%02d", pk->name, pk->dmgPct / 100, pk->dmgPct % 100);
    if (petActive >= 0) {
        float x = R + 4;
        drawPetAt(x + 10, 213, petActive, 0.9f);
        if (petActive2 >= 0) {
            drawPetAt(x + 36, 213, petActive2, 0.9f);
            uiTextFit(UI_LEFT, x + 56, 197, 0.36f, 120, uiCol(UIC_TEXT), "%s  Lv %d", PETS[petActive].name, petLevel(petActive));
            uiTextFit(UI_LEFT, x + 56, 209, 0.36f, 120, uiCol(UIC_TEXT), "%s  Lv %d", PETS[petActive2].name, petLevel(petActive2));
        } else uiTextFit(UI_LEFT, x + 28, 202, 0.42f, 148, uiCol(UIC_TEXT), "%s  Lv %d", PETS[petActive].name, petLevel(petActive));
    } else {
        uiIcon(UI_IC_PAW, R + 6, 201, 1, 0.5f);
        uiText(UI_LEFT, R + 28, 202, 0.42f, uiCol(UIC_OFF), "No pet yet: visit Willow");
    }
    if (resetConfirm) uiShade(400, 240, 0.8f);
}

static void drawStatsBottom(void) {
    int found = 0, sel = pmClamp(menuSel, ORES_N), was = uiTheme();
    char v[40];
    for (int k = 0; k < ORES_N; k++) found += oreMined[STONE + k] > 0;
    uiScreen(320);
    uiSign(160, 0, "Ore Collection", UI_IC_PICK);
    for (int k = 0; k < ORES_N; k++) {
        int t = STONE + k;
        float x = OC_X + k % OC_COLS * OC_PW, y = OC_Y + k / OC_COLS * OC_PH;
        bool seen = oreMined[t] > 0;
        if (k == sel) uiGlow(x + 14, y + 14, 24, uiCol(UIC_GLOW), 0.7f);
        uiSocket(x + 1, y + 1, 27);
        pmOre(t, x + 5, y + 5, 1.1875f, seen ? 100 : 12);
        if (!seen) uiText(UI_CENTER, x + 15, y + 7, 0.42f, uiCol(UIC_OFF), "?");
        if (k == sel) {                                                // a bright frame that breathes
            u32 c = uiFade(C2D_Color32(255, 255, 255, 255), 0.75f + 0.25f * sinf(frameCount * 0.12f));
            C2D_DrawRectSolid(x, y, 0, 29, 2, c); C2D_DrawRectSolid(x, y + 27, 0, 29, 2, c);
            C2D_DrawRectSolid(x, y + 2, 0, 2, 25, c); C2D_DrawRectSolid(x + 27, y + 2, 0, 2, 25, c);
        }
    }
    int t = STONE + sel, rows = (ORES_N + OC_COLS - 1) / OC_COLS;
    float y = OC_Y + rows * OC_PH + 3;
    bool seen = oreMined[t] > 0;
    uiWell(16, y, 288, 45);
    uiSocket(22, y + 6, 34);
    pmOre(t, 27, y + 11, 1.5f, seen ? 100 : 12);
    int from = 0, to = 0, w = 0;                                       // where it starts to show up
    for (w = oreHome(t); w < NUM_CAVES && !from; w++)
        for (int f = CAVES[w].minFloor; f <= CAVES[w].maxFloor; f++)
            if (orePctAt(t, w, f) > 0) { if (!from) from = f; to = f; }
    w--;
    if (seen) {
        uiText(UI_LEFT, 64, y + 5, 0.52f, uiCol(UIC_TITLE), "%s", BLOCKS[t].name);
        fmtNum(v, sizeof v, oreMined[t]);
        uiText(UI_RIGHT, 296, y + 7, 0.44f, uiCol(UIC_TEXT), "%s mined", v);
        uiText(UI_RIGHT, 296, y + 25, 0.4f, uiCol(UIC_GOLD), "$%s each", moneyStr(BLOCKS[t].value));
    } else {
        uiText(UI_LEFT, 64, y + 5, 0.52f, uiCol(UIC_DIM), "Not found yet");
        uiText(UI_RIGHT, 296, y + 7, 0.44f, uiCol(UIC_DIM), "%d / %d", found, ORES_N);
    }
    if (from) uiTextFit(UI_LEFT, 64, y + 25, 0.4f, seen ? 146 : 228, uiCol(UIC_DIM), "%s, floor %d to %d", CAVES[w].name, from, to);
    uiHint(160, 221, UI_CENTER, "{DPAD} Look   {X} Reset save   {B} Back");
    uiSetTheme(was);

    if (!resetConfirm) return;
    uiShade(320, 240, 1.0f);
    uiPanel(20, 34, 280, 166);
    uiTitleCol(UI_CENTER, 160, 48, 0, uiCol(UIC_BAD), "Reset your save?");
    uiText(UI_CENTER, 160, 78, 0.46f, uiCol(UIC_TEXT), "This deletes everything: money,");
    uiText(UI_CENTER, 160, 94, 0.46f, uiCol(UIC_TEXT), "ores, upgrades, rebirths, pets,");
    uiText(UI_CENTER, 160, 110, 0.46f, uiCol(UIC_TEXT), "achievements and stats.");
    uiText(UI_CENTER, 160, 130, 0.42f, uiCol(UIC_BAD), "It can't be undone.");
    uiButton(ASK_WIPE_X, ASK_BTN_Y, ASK_BTN_W, ASK_BTN_H, "Wipe it", UI_KEY_Y, UIB_IDLE);
    uiButton(ASK_KEEP_X, ASK_BTN_Y, ASK_BTN_W, ASK_BTN_H, "Keep it", UI_KEY_B, UIB_ON);
}

static void statsTick(u32 kDown, touchPosition t) {
    if (resetConfirm) {                              // only Y or its button wipes; A, B and X back out
        bool tap = (kDown & KEY_TOUCH) != 0;
        if ((kDown & KEY_Y) || (tap && uiHit(ASK_WIPE_X, ASK_BTN_Y, ASK_BTN_W, ASK_BTN_H, t.px, t.py))) wipeSave();
        else if ((kDown & (KEY_A | KEY_B | KEY_X)) || (tap && uiHit(ASK_KEEP_X, ASK_BTN_Y, ASK_BTN_W, ASK_BTN_H, t.px, t.py))) { resetConfirm = false; playSfx(SFX_CURSOR); }
        return;
    }
    menuSel = pmClamp(menuSel, ORES_N);
    if (pmGridMove(&menuSel, ORES_N, OC_COLS, kDown)) playSfx(SFX_CURSOR);
    if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); }
    else if ((kDown & KEY_X) && coopActive()) { setToast(guestGame ? "Only the host can start this save over" : "Co-op saves: delete them on the title screen"); playSfx(SFX_DENY); }
    else if (kDown & KEY_X) { resetConfirm = true; playSfx(SFX_CURSOR); }    // asks first
    else if ((kDown & KEY_TOUCH) && t.px >= OC_X && t.py >= OC_Y) {
        int c = (t.px - OC_X) / OC_PW, k = (t.py - OC_Y) / OC_PH * OC_COLS + c;
        if (c < OC_COLS && k < ORES_N && k != menuSel) { menuSel = k; playSfx(SFX_CURSOR); }
    }
}

// ===================================================================
//  Trophy Hall: the medals on the shelves of a cabinet, the picked one big on the top screen
// ===================================================================
#define TC_COLS   8
#define TC_ROWS   4                                 // shelves on the screen
#define TC_X      17
#define TC_Y      35
#define TC_PITCH  35
#define TC_SHELF  46
static float tcScroll;                              // the top shelf shown, glides
static int tcTop;

static int achIcon(int i) {
    static const signed char IC[] = {
        [ACH_BLOCKS] = UI_IC_PICK, [ACH_FLOOR] = UI_IC_STAIRS, [ACH_EARNED] = UI_IC_COIN, [ACH_ORE] = UI_IC_NONE,
        [ACH_CRITS] = UI_IC_BOLT, [ACH_POTIONS] = UI_IC_POTION, [ACH_PICK] = UI_IC_PICK, [ACH_PETS] = UI_IC_PAW,
        [ACH_REBIRTHS] = UI_IC_REBORN, [ACH_FASTREB] = UI_IC_CLOCK, [ACH_BOSSES] = UI_IC_SKULL, [ACH_PETMAX] = UI_IC_HEART,
        [ACH_FISH] = UI_IC_FISH, [ACH_DRIP] = UI_IC_FISH, [ACH_KEYS] = UI_IC_KEY, [ACH_COOP] = UI_IC_COOP,
        [ACH_TRADES] = UI_IC_SCALES, [ACH_LOOKS] = UI_IC_SHIRT, [ACH_QUESTS] = UI_IC_SCROLL, [ACH_TOOL] = UI_IC_PICK,
        [ACH_CAVEFLOOR] = UI_IC_STAIRS, [ACH_WORLDKEY] = UI_IC_KEY, [ACH_MECH] = UI_IC_AIM, [ACH_BIGJOB] = UI_IC_SIGN,
        [ACH_GEMS] = UI_IC_GEM,
    };
    return IC[ACHS[i].kind];
}
static void drawMedal(int i, float x, float y, float s) {              // 30 x 34 at scale 1
    bool won = achDone[i];
    uiIcon(won ? UI_MEDAL : UI_MEDAL_OFF, x, y, s, 1);
    if (ACHS[i].kind == ACH_ORE) pmOre(ACHS[i].param, x + 9 * s, y + 13 * s, 0.75f * s, won ? 100 : 42);
    else uiIcon(achIcon(i), x + 7 * s, y + 11 * s, s, won ? 1.0f : 0.38f);
}
static float achShare(int i) {                      // how far along, 0..1
    long long g = achGoal(i), v = achValue(i);
    return achDone[i] ? 1.0f : g <= 0 || v <= 0 ? 0.0f : v >= g ? 1.0f : (float)((double)v / (double)g);
}

static void drawTrophyHallBottom(void) {
    int rows = (NUM_ACH + TC_COLS - 1) / TC_COLS, sel = pmClamp(menuSel, NUM_ACH);
    int row = sel / TC_COLS;
    if (row < tcTop) tcTop = row;
    if (row >= tcTop + TC_ROWS) tcTop = row - TC_ROWS + 1;
    uiGlide(&tcScroll, tcTop);
    uiScreen(320);
    uiWell(14, 30, 292, TC_ROWS * TC_SHELF + 4);
    int first = (int)tcScroll;
    float off = floorf((tcScroll - first) * TC_SHELF);
    for (int r = first; r < rows; r++) {
        float y = TC_Y + (r - first) * TC_SHELF - off;
        if (y < TC_Y - 6 || y + 42 > 30 + TC_ROWS * TC_SHELF + 6) continue;     // only whole shelves
        uiShelf(17, y + 33, 280);
        for (int c = 0; c < TC_COLS && r * TC_COLS + c < NUM_ACH; c++) {
            int i = r * TC_COLS + c;
            float x = TC_X + c * TC_PITCH + 2;
            bool on = i == sel;
            if (on) uiGlow(x + 15, y + 18, 27, uiCol(UIC_GLOW), 0.85f);
            drawMedal(i, x, y - 1 - (on ? floorf(1.5f + sinf(frameCount * 0.12f) * 1.4f) : 0), 1);
            float k = achShare(i);
            if (!achDone[i] && k > 0) {                                 // the shelf label fills up on the way there
                rect(x + 4, y + 36, 22, 3, 0, 0, 0, 200);
                C2D_DrawRectSolid(x + 4, y + 36, 0, k * 22 < 1 ? 1 : floorf(k * 22), 3, uiCol(UIC_GOOD));
            }
        }
    }
    uiSign(160, 0, "Trophy Hall", UI_IC_TROPHY);
    uiScroll(298, 36, TC_ROWS * TC_SHELF - 8, tcTop, TC_ROWS, rows);
    uiHint(160, 221, UI_CENTER, "{DPAD} Look   {L}{R} Page   {B} Back");
}

static void drawTrophyHallTop(void) {
    int i = pmClamp(menuSel, NUM_ACH), w = achWorld(i), n = achCount();
    bool won = achDone[i];
    char a[24], b[24];
    uiScreen(400);
    // the medal itself, lit when it's yours
    uiWell(16, 40, 122, 138);
    if (won) uiGlow(77, 106, 74, uiCol(UIC_GOLD), 0.45f + 0.08f * sinf(frameCount * 0.06f));
    drawMedal(i, 32, 50 + (won ? floorf(sinf(frameCount * 0.05f) * 2) : 0), 3);
    uiText(UI_CENTER, 77, 160, 0.42f, won ? uiCol(UIC_GOOD) : uiCol(UIC_DIM), won ? "Yours!" : "Not yet");

    uiTitle(UI_LEFT, 150, 35, 0, ACHS[i].name);
    if (w >= 0) uiEmblem(w, 352, 38, 1);
    uiTextWrap(152, 64, 232, 0.46f, 15, uiCol(UIC_TEXT), 2, ACHS[i].desc);
    long long have = achValue(i), goal = achGoal(i);
    uiBar(150, 98, 236, achShare(i), uiCol(won ? UIC_GOOD : UIC_GLOW));
    if (ACHS[i].kind == ACH_FASTREB) {
        if (bestRebirthFrames > 0) { fmtTime(a, sizeof a, bestRebirthFrames); uiText(UI_LEFT, 152, 114, 0.42f, uiCol(UIC_DIM), "Your best: %s", a); }
        else uiText(UI_LEFT, 152, 114, 0.42f, uiCol(UIC_DIM), "No rebirth timed yet");
    } else {
        fmtNum(a, sizeof a, won || have > goal ? goal : have);
        fmtNum(b, sizeof b, goal);
        uiText(UI_LEFT, 152, 114, 0.42f, uiCol(UIC_DIM), "%s / %s", a, b);
        if (!won) uiText(UI_RIGHT, 384, 114, 0.42f, uiCol(UIC_DIM), "%d%%", (int)(achShare(i) * 100));
    }
    // what it unlocks at the Wardrobe, worn by you
    int slot = -1, look = -1;
    for (int s = 0; s < NUM_LOOK_SLOTS && slot < 0; s++) for (int k = 0; k < LOOK_N[s]; k++) if (lookAch(s, k) == i) { slot = s; look = k; break; }
    uiWell(150, 131, 236, 47);
    if (slot >= 0) {
        int wear[3] = { lookSel[LOOK_CHAR], lookSel[LOOK_HAT], lookSel[LOOK_OUTFIT] };
        wear[slot] = look;
        drawMinerPreview(174, 176, 2, 0, wear[0], wear[1], wear[2]);
        uiText(UI_LEFT, 206, 137, 0.4f, uiCol(won ? UIC_GOOD : UIC_DIM), won ? "New at the Wardrobe" : "Unlocks for the Wardrobe");
        uiTextFit(UI_LEFT, 206, 154, 0.5f, 174, uiCol(UIC_GOLD), "%s", LOOKS[slot][look].name);
    } else {
        pmCenterIcon(UI_IC_COIN, 174, 154, 2, 1);
        uiText(UI_LEFT, 206, 137, 0.4f, uiCol(UIC_DIM), achIsCoop(i) ? "A co-op medal" : "Every medal counts");
        uiText(UI_LEFT, 206, 154, 0.46f, uiCol(UIC_GOLD), "More ore value");
    }
    // the whole cabinet
    uiIcon(UI_IC_TROPHY, 18, 187, 1, 1);
    uiText(UI_LEFT, 40, 187, 0.46f, uiCol(UIC_TEXT), "%d of %d medals", n, NUM_ACH);
    uiText(UI_RIGHT, 384, 187, 0.46f, uiCol(UIC_GOLD), "All ore value +%d%%", achBonusPct());
    uiBar(16, 206, 370, (float)n / NUM_ACH, uiCol(UIC_GOLD));
    uiSign(200, 0, "Trophy Hall", UI_IC_TROPHY);
}

static void trophyHallTick(u32 kDown, touchPosition t) {
    menuSel = pmClamp(menuSel, NUM_ACH);
    int was = menuSel;
    pmGridMove(&menuSel, NUM_ACH, TC_COLS, kDown);
    int page = (kDown & KEY_R) ? 1 : (kDown & KEY_L) ? -1 : 0;
    if (page) {                                      // a cabinet's worth of shelves at a time
        int to = menuSel + page * TC_COLS * TC_ROWS;
        menuSel = to < 0 ? 0 : to >= NUM_ACH ? NUM_ACH - 1 : to;
    }
    if ((kDown & KEY_TOUCH) && t.px >= TC_X && t.py >= TC_Y && t.py < TC_Y + TC_ROWS * TC_SHELF) {
        int c = (t.px - TC_X) / TC_PITCH, i = (tcTop + (t.py - TC_Y) / TC_SHELF) * TC_COLS + c;
        if (c < TC_COLS && i < NUM_ACH) menuSel = i;
    }
    if (menuSel != was) playSfx(SFX_CURSOR);
    if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); }
}

// ===================================================================
//  Wardrobe: a rail of every look on the touch screen. The top screen is your own 3D miner in
//  front of the wardrobe, wearing what you're trying on (wardCam3d); a painted one without 3D.
// ===================================================================
#define WD_TAB_X  10
#define WD_TAB_Y  4
#define WD_TAB_W  300
#define WD_X      16
#define WD_Y      34
// the few miners stand big (4 in a row), the hats and outfits small (6 in a row)
#define WD_BIG    (wardSlot == LOOK_CHAR)
#define WD_COLS   (WD_BIG ? 4 : 6)
#define WD_ROWS   (WD_BIG ? 2 : 3)
#define WD_PW     (WD_BIG ? 72 : 48)
#define WD_PH     (WD_BIG ? 75 : 50)
static int wardSlot;                                // the open tab: LOOK_CHAR / HAT / OUTFIT

static void wardWear(void) {
    int s = wardSlot, i = wardBrowse[s];
    if (!lookUnlocked(s, i)) { setToast("Locked: %s", LOOKS[s][i].how); playSfx(SFX_DENY); return; }
    if (lookSel[s] == i) { playSfx(SFX_CURSOR); return; }
    lookSel[s] = i;
    saveDirty = true;
    c3p.swing = 12;                                  // you try it out with a swing
    playSfx(SFX_BUY);
}
static void wardrobeTick(u32 kDown, touchPosition t, circlePosition cp) {
    if (abs(cp.dx) > 25) wardSpin += cp.dx / 156.0f * 0.07f;
    int tab = (kDown & KEY_R) ? wardSlot + 1 : (kDown & KEY_L) ? wardSlot + NUM_LOOK_SLOTS - 1 : wardSlot;
    if (kDown & KEY_TOUCH) { int h = uiTabHit(WD_TAB_X, WD_TAB_Y, WD_TAB_W, NUM_LOOK_SLOTS, t.px, t.py); if (h >= 0) tab = h; }
    tab %= NUM_LOOK_SLOTS;
    if (tab != wardSlot) { wardSlot = tab; playSfx(SFX_TAB); return; }
    int* sel = &wardBrowse[wardSlot];
    if (pmGridMove(sel, LOOK_N[wardSlot], WD_COLS, kDown & ~(KEY_CPAD_UP | KEY_CPAD_DOWN | KEY_CPAD_LEFT | KEY_CPAD_RIGHT))) playSfx(SFX_CURSOR);   // (the Circle Pad turns you)
    if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); return; }
    if (kDown & KEY_A) { wardWear(); return; }
    if ((kDown & KEY_TOUCH) && t.px >= WD_X && t.py >= WD_Y) {
        int c = (t.px - WD_X) / WD_PW, i = (t.py - WD_Y) / WD_PH * WD_COLS + c;
        if (c >= WD_COLS || i >= LOOK_N[wardSlot]) return;
        if (i == *sel) wardWear();                   // tap to try on, tap again to wear
        else { *sel = i; playSfx(SFX_CURSOR); }
    }
}

static void drawWardrobeBottom(void) {
    static const char* const TABS[NUM_LOOK_SLOTS] = { "Miners", "Hats", "Outfits" };
    static const int ICONS[NUM_LOOK_SLOTS] = { UI_IC_MINER, UI_IC_HAT, UI_IC_SHIRT };
    int s = wardSlot, sel = wardBrowse[s];
    uiScreen(320);
    uiWell(12, 28, 296, 160);
    uiTabs(WD_TAB_X, WD_TAB_Y, WD_TAB_W, TABS, ICONS, NUM_LOOK_SLOTS, s);
    int cols = WD_COLS, pw = WD_PW, ph = WD_PH, sc = WD_BIG ? 3 : 2;
    for (int r = 0; r < WD_ROWS; r++) {                                 // the floor of each row
        float y = WD_Y + (r + 1) * ph - 5;
        C2D_DrawRectSolid(18, y, 0, 284, 1, uiFade(uiCol(UIC_GLOW), 0.30f));
        C2D_DrawRectSolid(18, y + 1, 0, 284, 2, C2D_Color32(0, 0, 0, 120));
    }
    for (int i = 0; i < LOOK_N[s] && i < WD_ROWS * cols; i++) {
        float x = WD_X + i % cols * pw, y = WD_Y + i / cols * ph, cx = x + pw / 2, feet = y + ph - 4;
        bool open = lookUnlocked(s, i), on = i == sel;
        int look[NUM_LOOK_SLOTS];
        for (int k = 0; k < NUM_LOOK_SLOTS; k++) look[k] = lookSel[k];
        look[s] = i;
        if (on) uiGlow(cx, y + ph / 2, ph * 0.7f, uiCol(UIC_GLOW), 0.9f);
        drawMinerPreview(cx - sc, feet, sc, on ? frameCount : 0, look[0], look[1], look[2]);
        if (!open) {
            rect(x + 3, y, pw - 6, ph - 5, 10, 8, 16, on ? 110 : 170);
            pmCenterIcon(UI_IC_LOCK, x + pw - 11, y + 10, 1, on ? 1.0f : 0.75f);
        } else if (lookSel[s] == i) uiIcon(UI_IC_CHECK, x + pw - 18, y + 1, 1, 1);
        if (on) uiPointer(x + 6, y + ph / 2);
    }
    // the one you're looking at
    const LookInfo* L = &LOOKS[s][sel];
    bool open = lookUnlocked(s, sel), worn = lookSel[s] == sel;
    uiRow(12, 191, 296, 27, true);
    float w = uiText(UI_LEFT, 22, 196, 0.5f, uiCol(UIC_TITLE), "%s", L->name);
    uiTextFit(UI_RIGHT, 298, 198, 0.42f, 266 - w, uiCol(worn ? UIC_GOOD : open ? UIC_TEXT : UIC_BAD), "%s", worn ? "Wearing it" : open ? "Yours to wear" : L->how);
    uiHint(160, 221, UI_CENTER, open && !worn ? "{A} Wear   {L}{R} Tab   {STICK} Turn   {B} Back" : "{L}{R} Tab   {STICK} Turn   {B} Back");
}

static void drawWardrobeTop(void) {
    bool tryOn = false;
    int n = looksUnlockedCount(), total = NUM_CHARACTERS + NUM_HATS + NUM_OUTFITS;
    for (int s = 0; s < NUM_LOOK_SLOTS; s++) if (!lookUnlocked(s, wardBrowse[s])) tryOn = true;
    if (!gfx3dReady()) {                             // no 3D: the painted miner on the lit rug
        uiScreen(400);
        uiGlow(200, 120, 110, uiCol(UIC_GLOW), 0.5f);
        drawMinerPreview(200, 196, 6, frameCount, wardBrowse[0], wardBrowse[1], wardBrowse[2]);
    }
    uiSign(200, 2, "Wardrobe", UI_IC_SHIRT);
    if (tryOn) {
        uiRow(12, 44, 104, 24, false);
        uiIcon(UI_IC_LOCK, 18, 48, 1, 1);
        uiText(UI_LEFT, 38, 48, 0.42f, uiCol(UIC_BAD), "Trying on");
    }
    // the name plate: who, under what, in what
    uiPanel(56, 178, 288, 60);
    uiTitle(UI_CENTER, 200, 181, 0, LOOKS[LOOK_CHAR][wardBrowse[LOOK_CHAR]].name);
    uiTextFit(UI_CENTER, 200, 208, 0.42f, 250, uiCol(UIC_TEXT), "%s  +  %s", LOOKS[LOOK_HAT][wardBrowse[LOOK_HAT]].name, LOOKS[LOOK_OUTFIT][wardBrowse[LOOK_OUTFIT]].name);
    uiRow(284, 44, 104, 24, false);
    uiIcon(UI_IC_SHIRT, 290, 48, 1, 1);
    uiText(UI_LEFT, 310, 48, 0.42f, uiCol(UIC_GOLD), "%d / %d", n, total);
}

// ===================================================================
//  Rebirth Room: what a rebirth costs and gives, the guide's question, the gift cards.
//  Always in the Celestial look (the hall is starlight and marble), whatever world you're in.
//  The Star Altar (drawAltar) keeps its own look.
// ===================================================================
static void roomMoneyLine(float x, float y, float w) {                 // have / need, as a filling tube
    long long cost = rebirthCost();
    bool ok = money >= cost;
    char have[24];
    snprintf(have, sizeof have, "%s", moneyStr(money));
    uiBar(x, y, w, cost > 0 ? (float)((double)money / (double)cost) : 1.0f, uiCol(ok ? UIC_GOOD : UIC_GOLD));
    uiTextFit(UI_LEFT, x + 2, y + 16, 0.4f, w * 0.52f, uiCol(ok ? UIC_GOOD : UIC_BAD), "$%s", have);
    uiTextFit(UI_RIGHT, x + w - 2, y + 16, 0.4f, w * 0.46f, uiCol(UIC_DIM), "of $%s", moneyStr(cost));
}
static void rebirthGains(int* dmg, int* pct) { *dmg = damageMult() * REBIRTH_DMG_MULT; *pct = moneyPct() * REBIRTH_MONEY_PCT / 100; }

// Either side of the map while you walk around
static void drawRoomSides(void) {
    int was = uiTheme(), dmg, pct, kw = rebirthKeyWorld();
    bool cash = money >= rebirthCost(), key = hasRebirthKey();
    rebirthGains(&dmg, &pct);
    uiSetTheme(UI_CELESTIAL);
    // the price
    uiRow(3, 62, 92, 126, false);
    uiText(UI_CENTER, 49, 67, 0.44f, uiCol(UIC_TITLE), "The price");
    uiDivider(49, 81, 70);
    uiIcon(UI_IC_COIN, 10, 94, 1, 1);
    uiTextFit(UI_LEFT, 29, 92, 0.42f, 60, uiCol(UIC_GOLD), "$%s", moneyStr(rebirthCost()));
    uiTextFit(UI_LEFT, 29, 106, 0.34f, 60, uiCol(cash ? UIC_GOOD : UIC_BAD), "You: $%s", moneyStr(money));
    uiWell(9, 124, 80, 40);
    if (key) uiGlow(49, 144, 26, uiCol(UIC_GLOW), 0.5f);
    drawWorldKey(33, 135, 2, kw, !key);
    uiText(UI_CENTER, 49, 168, 0.38f, uiCol(key ? UIC_GOOD : UIC_BAD), key ? "Key: got it" : "Key: needed");
    // the next life
    uiRow(225, 62, 92, 90, false);
    uiText(UI_CENTER, 271, 67, 0.44f, uiCol(UIC_TITLE), "Next life");
    uiDivider(271, 81, 70);
    uiIcon(UI_IC_PICK, 232, 92, 1, 1);
    uiTextFit(UI_LEFT, 251, 93, 0.4f, 60, uiCol(UIC_TEXT), "x%d", dmg);
    uiIcon(UI_IC_COIN, 232, 110, 1, 1);
    uiTextFit(UI_LEFT, 251, 111, 0.4f, 60, uiCol(UIC_TEXT), "x%d.%02d", pct / 100, pct % 100);
    uiIcon(UI_IC_GIFT, 232, 128, 1, 1);
    uiText(UI_LEFT, 251, 129, 0.4f, uiCol(UIC_TEXT), "A gift");
    // this life
    uiRow(225, 156, 92, 58, false);
    uiText(UI_CENTER, 271, 160, 0.36f, uiCol(UIC_DIM), "This life");
    if (runMod >= 0) drawModIcon(runMod, 240, 182, 1, 255);
    uiTextFit(UI_LEFT, runMod >= 0 ? 252 : 234, 176, 0.38f, runMod >= 0 ? 60 : 78, uiCol(UIC_TEXT), "%s", runMod >= 0 ? modName(runMod) : "No gift yet");
    uiIcon(UI_IC_SHARD, 232, 193, 1, 1);
    uiText(UI_LEFT, 252, 194, 0.42f, uiCol(UIC_GOLD), "%d", starShards);
    if (coopActive() && (coopLocalReady() || coopPartnerReady())) {     // co-op: the votes so far
        uiRow(3, 216, 314, 22, true);
        if (coopLocalReady()) uiTextFit(UI_CENTER, 160, 220, 0.4f, 296, uiCol(UIC_TITLE), "Rebirth: waiting for %s", coopNames(COOP_NAMES_NOT_READY));
        else uiTextFit(UI_CENTER, 160, 220, 0.4f, 296, uiCol(UIC_TITLE), "Ready to rebirth: %s", coopNames(COOP_NAMES_READY));
    }
    uiSetTheme(was);
}

static void rebirthLine(float x, float y, int icon, u32 col, const char* text) {
    uiIcon(icon, x, y, 1, 1);
    uiTextFit(UI_LEFT, x + 21, y + 1, 0.42f, 108, col, "%s", text);
}
// "Will you be reborn?": both sides of the deal
static void drawRebirthAsk(void) {
    int dmg, pct, kw = rebirthKeyWorld(), to = rebirths + 1 < NUM_CAVES ? rebirths + 1 : 0;
    char b[64];
    rebirthGains(&dmg, &pct);
    uiScreen(320);
    uiWell(13, 36, 145, 126);
    uiWell(162, 36, 145, 126);
    uiText(UI_CENTER, 85, 40, 0.48f, uiCol(UIC_BAD), "You give");
    uiDivider(85, 55, 116);
    snprintf(b, sizeof b, "$%s", moneyStr(rebirthCost()));
    rebirthLine(20, 68, UI_IC_COIN, uiCol(UIC_GOLD), b);
    drawWorldKey(20, 91, 1, kw, false);
    uiTextFit(UI_LEFT, 41, 88, 0.42f, 108, uiCol(UIC_TEXT), "%s", KEY_NAMES[kw]);
    rebirthLine(20, 105, UI_IC_BAG, uiCol(UIC_TEXT), "All money and ores");
    rebirthLine(20, 123, UI_IC_RESET, uiCol(UIC_TEXT), "Upgrades and floors");
    uiText(UI_LEFT, 41, 143, 0.36f, uiCol(UIC_GOOD), REBIRTH_KEEPS_PICKAXE ? "Tools and pets stay" : "Your pets stay");
    uiText(UI_CENTER, 234, 40, 0.48f, uiCol(UIC_GOOD), "You get");
    uiDivider(234, 55, 116);
    snprintf(b, sizeof b, "Click damage x%d", dmg);
    rebirthLine(169, 68, UI_IC_PICK, uiCol(UIC_TEXT), b);
    snprintf(b, sizeof b, "Ore value x%d.%02d", pct / 100, pct % 100);
    rebirthLine(169, 86, UI_IC_COIN, uiCol(UIC_TEXT), b);
    rebirthLine(169, 104, UI_IC_GIFT, uiCol(UIC_TEXT), "A gift you choose");
    snprintf(b, sizeof b, "%d Star Shards", SHARDS_PER_REBIRTH + (runMod == MOD_HARD ? modExtra(MOD_HARD, modLevel[MOD_HARD]) : 0));
    rebirthLine(169, 122, UI_IC_SHARD, uiCol(UIC_TEXT), b);
    snprintf(b, sizeof b, to ? "%s" : "Back to %s", CAVES[to].name);
    rebirthLine(169, 140, UI_IC_GLOBE, uiCol(UIC_GOLD), b);
    uiSign(160, 0, "Be Reborn?", UI_IC_REBORN);
    uiButton(YES_X, PBTN_Y, PBTN_W, PBTN_H, "Yes", UI_KEY_A, UIB_ON);
    uiButton(NO_X, PBTN_Y, PBTN_W, PBTN_H, "Not yet", UI_KEY_B, UIB_IDLE);
}
// "Not yet": what's still missing, ticked off
static void drawRebirthBroke(void) {
    int kw = rebirthKeyWorld();
    bool cash = money >= rebirthCost(), key = hasRebirthKey();
    uiScreen(320);
    uiWell(16, 40, 288, 54);
    uiIcon(UI_IC_COIN, 26, 51, 2, 1);
    roomMoneyLine(68, 50, 196);
    uiIcon(cash ? UI_IC_CHECK : UI_IC_CROSS, 276, 59, 1, 1);
    uiWell(16, 100, 288, 54);
    drawWorldKey(34, 113, 3, kw, !key);
    uiText(UI_LEFT, 100, 109, 0.48f, uiCol(key ? UIC_GOOD : UIC_GOLD), "%s", KEY_NAMES[kw]);
    if (key) uiText(UI_LEFT, 100, 128, 0.4f, uiCol(UIC_DIM), "Safe in your pocket");
    else uiTextFit(UI_LEFT, 100, 128, 0.4f, 170, uiCol(UIC_DIM), "%s, floor %d boss", CAVES[kw].name, CAVES[kw].maxFloor);
    uiIcon(key ? UI_IC_CHECK : UI_IC_CROSS, 276, 119, 1, 1);
    uiSign(160, 0, "Not Yet...", UI_IC_REBORN);
    uiButton(OK_X, PBTN_Y, PBTN_W, PBTN_H, "OK", UI_KEY_A, UIB_ON);
}
// The gift for the next life: three cards
static void drawModPick(void) {
    uiScreen(320);
    for (int i = 0; i < MOD_OFFER; i++) {
        int m = modOffers[i];
        unsigned char c[3];
        modColor(m, c);
        u32 col = C2D_Color32(c[0], c[1], c[2], 255);
        bool sel = i == modSel;
        float x = MODCARD_X(i), y = MODCARD_Y + (sel ? floorf(-1.5f + sinf(frameCount * 0.1f) * 1.5f) : 2), cx = x + MODCARD_W / 2;
        if (sel) uiGlow(cx, y + 74, 96, col, 0.55f);
        uiRow(x, y, MODCARD_W, MODCARD_H, sel);
        C2D_DrawRectangle(x + 4, y + 4, 0, MODCARD_W - 8, 54, uiFade(col, 0.42f), uiFade(col, 0.42f), uiFade(col, 0), uiFade(col, 0));
        uiGlow(cx, y + 32, 30, col, sel ? 0.8f : 0.35f);
        uiSocket(cx - 23, y + 8, 46);
        drawModIcon(m, cx, y + 31, 2, 255);
        uiTextFit(UI_CENTER, cx, y + 57, 0.46f, MODCARD_W - 10, col, "%s", modName(m));
        char e[48];
        modEffect(m, modLevel[m], e, sizeof e);
        float ty = drawWrapped(x + 4, y + 73, MODCARD_W - 8, 0.36f, uiCol(UIC_TEXT), e);
        drawWrapped(x + 4, ty + 2, MODCARD_W - 8, 0.32f, uiCol(UIC_DIM), modBlurb(m));
        if (m == runMod) uiIcon(UI_IC_CHECK, x + MODCARD_W - 21, y + 5, 1, 1);         // the one you carry now
        drawModPips(cx - 17, y + MODCARD_H - 12, modUps(m), c);
    }
    uiSign(160, 0, "Choose a Gift", UI_IC_GIFT);
    uiButton(100, 196, 120, 34, "Take it", UI_KEY_A, UIB_ON);
    uiHint(20, 206, UI_LEFT, "{B} Not yet");
    uiIcon(UI_IC_SHARD, 254, 204, 1, 1);
    uiText(UI_LEFT, 274, 205, 0.44f, uiCol(UIC_GOLD), "%d", starShards);
}

static void drawRoomPrompt(void) {
    if (roomPrompt == PROMPT_ALTAR) { drawAltar(); return; }
    int was = uiTheme();
    uiSetTheme(UI_CELESTIAL);
    if (roomPrompt == PROMPT_MOD)      drawModPick();
    else if (roomPrompt == PROMPT_ASK) drawRebirthAsk();
    else                               drawRebirthBroke();
    uiSetTheme(was);
}

// The guide speaks (top screen)
static void drawGuideTalk(void) {
    char line[96], note[96];
    const char* say = line;
    note[0] = 0;
    if (roomPrompt == PROMPT_MOD) {
        say = "Choose a gift to carry into your next life.";
        int m = modOffers[modSel];
        snprintf(note, sizeof note, m == runMod ? "%s: the gift you carry now" : "%s: yours until you are reborn again", modName(m));
    } else if (roomPrompt == PROMPT_ASK) {
        say = "You have dug deep, miner. Will you be reborn?";
        snprintf(note, sizeof note, "Cost $%s and the %s", moneyStr(rebirthCost()), KEY_NAMES[rebirthKeyWorld()]);
    } else if (roomPrompt == PROMPT_BROKE && !hasRebirthKey()) {
        int kw = rebirthKeyWorld();
        snprintf(line, sizeof line, "Not yet... bring me the %s.", KEY_NAMES[kw]);
        snprintf(note, sizeof note, "Beat the boss on floor %d of %s", CAVES[kw].maxFloor, CAVES[kw].name);
    } else if (roomPrompt == PROMPT_BROKE) {
        say = "Not yet... the earth asks more of you.";
        snprintf(note, sizeof note, "Come back with $%s", moneyStr(rebirthCost()));
    } else if (coopLocalReady()) {
        snprintf(line, sizeof line, "I will wait for %s to answer too.", coopNames(COOP_NAMES_NOT_READY));
        snprintf(note, sizeof note, "Everyone must agree. Leaving the room takes back your answer.");
    } else {
        snprintf(line, sizeof line, "Chose rebirth: %s. Speak to me to join.", coopNames(COOP_NAMES_READY));
        snprintf(note, sizeof note, "You will all be reborn together.");
    }
    uiPanel(14, 152, 372, 78);
    uiTextFit(UI_CENTER, 200, 176, 0.52f, 340, uiCol(UIC_TEXT), "%s", say);
    uiTextFit(UI_CENTER, 200, 199, 0.42f, 340, uiCol(UIC_GOLD), "%s", note);
    uiSign(200, 137, "The Guide", UI_IC_STAR);
}

// ---- which one is open ----
static bool progressCoversTop(void) { return menu == MENU_CAVES || menu == MENU_STATS; }      // nothing of the 3D world shows
static bool drawProgressTop(void) {
    uiSetTheme(curCave);
    if (menu == MENU_CAVES) drawWorldsTop();
    else if (menu == MENU_WARDROBE) drawWardrobeTop();
    else if (menu == MENU_STATS && statsTab == 1) drawTrophyHallTop();
    else if (menu == MENU_STATS) drawStatsTop();
    else return false;
    hudDrawNotes(200, 36, 1);                       // (under the sign)
    hudDrawChatTop(200, 36);
    return true;
}
static bool drawProgressBottom(void) {
    uiSetTheme(curCave);
    if (menu == MENU_CAVES) drawWorldsBottom();
    else if (menu == MENU_WARDROBE) drawWardrobeBottom();
    else if (menu == MENU_STATS && statsTab == 1) drawTrophyHallBottom();
    else if (menu == MENU_STATS) drawStatsBottom();
    else return false;
    return true;
}
