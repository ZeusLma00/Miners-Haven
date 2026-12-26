// A fresh save's tour of the town. Part of main.c, like gemcutter.h.
//
//   Welcome (take the tour or not) > Barnaby in the Shop > some ore > the Marketplace > Fizzwick the
//   Alchemist > Opal at the Gem Cutter > a quick look at the Quest Board, Stats Board, Trophy Hall,
//   Wardrobe and fishing dock, with the camera flying from one to the next.
//
// Nothing is locked: a step only says where to go (the parchment line and its arrow) and ends by itself
// when it's done, in any order. The talks at each stop are the NPCs' own first chats (SHOP_INTRO,
// ALCH_INTRO, GEM_INTRO in main.c), so they also happen when the tour is skipped.
// Co-op: everyone has their own tour, a guest's step is saved with their miner on the host's 3DS.
// A new step: TUT_* in main.c, when it ends in tutStepDone(), what it says in tutGuide().

#define TUT_ORE   10                      // the first dig: this much ore in the Bag
#define TUT_STEPS 5                       // Shop .. Gem Cutter (the look around isn't a walk)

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

// ===================================================================
//  The look around: Opal (or whoever you met last) talks, the camera shows it
// ===================================================================
typedef struct { int spot; float eye[3], look[3]; } TutShot;       // spot -1 = no name over it, -2 = stay with the miner
#define TOUR_PAGES 7
static const TutShot TOUR_SHOT[TOUR_PAGES] = {
    { -2, { 0 }, { 0 } },
    { SPOT_QUEST,    {  -3.6f, 3.3f, 28.0f }, {  -8.4f, 1.9f, 37.0f } },
    { SPOT_STATS,    {   1.4f, 3.2f, 27.6f }, {   0.0f, 2.0f, 37.5f } },
    { SPOT_TROPHY,   {   4.6f, 3.6f, 28.4f }, {  10.5f, 2.0f, 37.0f } },
    { SPOT_WARDROBE, {   5.2f, 2.8f, 22.0f }, {  13.0f, 2.1f, 25.6f } },
    { SPOT_FISH,     {  16.4f, 3.6f, 19.6f }, {  25.4f, 0.4f, 14.0f } },
    { -1,            {   0.0f, 3.4f, 15.5f }, {   0.0f, 2.4f,  0.0f } },      // the cave
};
static const char* const TOUR_TEXT[TOUR_PAGES] = {
    "Now you've met us all! Before you run off, let me point out the rest of town. It won't take a minute.",
    "The QUEST BOARD has new jobs every day, and a Big Job every week. Finish one, then come back here for your reward.",
    "The STATS BOARD keeps count of everything you do: blocks, money, bosses, and every ore you've found.",
    "Your achievements hang in the TROPHY HALL, and the pedestals out front are for showing off your best finds.",
    "Tired of the same old hat? Change your look at the WARDROBE. The more you do, the more hats and outfits you unlock.",
    "And when your arms need a rest, go FISHING on the dock at Riverside. Fish bring you ore and potions, and some are very rare.",
    "That's the whole town! Now off you go. The deeper you dig, the better it gets. Good luck down there!",
};
static bool  tourOn;
static float tourCam;                     // 0 = your own view .. 1 = the shot
static float tourEye[3], tourYaw, tourPitch;
static int   tourWait;                    // frames since the last menu closed
static int   tourVoice = NPC_OPAL;        // who you talked to last

static void tutReset(void) { tourOn = false; tutSold = false; tourCam = 0; tourWait = 0; tourVoice = NPC_OPAL; }   // another save
static bool tutHere(void) { return tutStep > TUT_ASK && tutStep < TUT_DONE; }
static float tutAngle(float a) { while (a > (float)M_PI) a -= 2 * (float)M_PI; while (a < -(float)M_PI) a += 2 * (float)M_PI; return a; }

static void tutEnd(void) {
    tutStep = TUT_DONE;
    tourOn = false;
    saveDirty = true;
}
static void tutSkip(void) {               // from the Welcome question or the pause menu
    if (tourOn) { places3dSetTalking(npcuiSpeaker(), false); if (menu == MENU_TALK) menu = MENU_NONE; }
    tutEnd();
    setToast("Tour skipped. Happy digging!");
    playSfx(SFX_TAB);
}
// The end of a talk: was it the look around?
static bool tutTalked(int who) {
    if (!tourOn) { tourVoice = who; return false; }
    tutEnd();
    setToast("Tour complete! Happy digging!");
    playSfx(SFX_GEM_PERFECT);
    return true;
}

static bool tutStepDone(int step) {
    int want = backpackCap() < TUT_ORE ? backpackCap() : TUT_ORE;
    switch (step) {
    case TUT_SHOP: return keeperIntroSeen();
    case TUT_MINE: return tutSold || backpackCount() >= want;
    case TUT_SELL: return tutSold;
    case TUT_ALCH: return alchIntroSeen;
    case TUT_GEMS: return gemIntroSeen;
    }
    return false;
}

#define WEL_X    34
#define WEL_W   252
#define WEL_H    56
#define WEL_YES  58
#define WEL_NO  126
static int welAge;
static void tutTick(u32 kDown, touchPosition t) {
    if (tutStep >= TUT_DONE) return;
    bool free3 = menu == MENU_NONE && scene == SCENE_TOWN && fxTimer == 0 && !invOpen;
    if (tutStep == TUT_ASK) {
        if (menu != MENU_WELCOME) {
            if (free3 && !c3Room()) { menu = MENU_WELCOME; menuSel = 0; welAge = 0; }
            return;
        }
        welAge++;
        int pick = -1;
        if (kDown & (KEY_UP | KEY_DOWN)) { menuSel ^= 1; playSfx(SFX_CURSOR); }
        if (welAge < 20) return;                       // (the A that started the game)
        if (kDown & KEY_A) pick = menuSel;
        if (kDown & KEY_TOUCH) {
            if (inRect(t, WEL_X, WEL_YES, WEL_W, WEL_H)) pick = 0;
            if (inRect(t, WEL_X, WEL_NO, WEL_W, WEL_H)) pick = 1;
        }
        if (pick < 0) return;
        menu = MENU_NONE;
        if (pick) { tutSkip(); return; }
        tutStep = TUT_SHOP;
        playSfx(SFX_SHOP_OPEN);
        saveDirty = true;
        return;
    }
    if (tutStep < TUT_TOUR && free3) {                 // (a menu or a talk finishes first)
        int was = tutStep;
        while (tutStep < TUT_TOUR && tutStepDone(tutStep)) tutStep++;
        if (tutStep != was) { saveDirty = true; tourWait = 0; if (tutStep < TUT_TOUR && was > TUT_SHOP) playSfx(SFX_GEM_CUT2); }
    }
    if (tutStep != TUT_TOUR) return;
    if (tourOn) {
        if (menu != MENU_TALK) { tourOn = false; tourWait = 0; }   // co-op: someone took everyone to another world. Once more, then
        return;
    }
    if (!free3 || c3Room() || c3InCave() || c3p.riding || fishView3) { tourWait = 0; return; }
    if (++tourWait < 25) return;
    tourOn = true;
    menu = MENU_TALK;
    npcuiOpen(tourVoice, TOUR_TEXT, TOUR_PAGES);
    playSfx(SFX_TAB);
}

// The camera glides from your eyes to each place, and back to you at the end
static void tutCam3d(void) {
    const TutShot* s = tourOn && menu == MENU_TALK ? &TOUR_SHOT[npcuiPage() < TOUR_PAGES ? npcuiPage() : 0] : NULL;
    if (s && s->spot != -2) {
        float dx = s->look[0] - s->eye[0], dy = s->look[1] - s->eye[1], dz = s->look[2] - s->eye[2];
        float yaw = atan2f(-dx, -dz), pitch = atan2f(dy, sqrtf(dx * dx + dz * dz)) - 0.22f;      // the place sits above the dialogue box
        if (tourCam <= 0) { memcpy(tourEye, cam3.eye, sizeof tourEye); tourYaw = cam3.yaw; tourPitch = cam3.pitch; }
        for (int i = 0; i < 3; i++) tourEye[i] += (s->eye[i] - tourEye[i]) * 0.07f;
        tourYaw = tutAngle(tourYaw + tutAngle(yaw - tourYaw) * 0.07f);
        tourPitch += (pitch - tourPitch) * 0.07f;
        tourCam = 1;
    } else if (tourCam > 0) tourCam = tourCam > 0.02f && (menu == MENU_NONE || menu == MENU_TALK) && !c3Room() && !cam3.inCave && !fishView3 ? tourCam * 0.88f : 0;
    if (tourCam <= 0) return;
    g3.hideYou = tourCam > 0.4f;
    float k = tourCam * tourCam * (3 - 2 * tourCam);
    for (int i = 0; i < 3; i++) cam3.eye[i] += (tourEye[i] - cam3.eye[i]) * k;
    cam3.yaw += tutAngle(tourYaw - cam3.yaw) * k;
    cam3.pitch += (tourPitch - cam3.pitch) * k;
}

// ===================================================================
//  What it looks like
// ===================================================================
// Where to go now: the line to show, the place its arrow points at (false = no arrow) and the place's name
static bool tutGuide(char* msg, size_t n, float p[3], const char** place) {
    int spot = SPOT_NONE;
    switch (tutStep) {
    case TUT_SHOP: snprintf(msg, n, "New here? Head to the Shop - %s will show you the ropes!", places3dNpcName(NPC_BARNABY)); spot = SPOT_SHOP; break;
    case TUT_MINE:
        *place = "CAVE";
        p[0] = 0; p[1] = 3.6f; p[2] = 0.5f;
        if (c3InCave()) { snprintf(msg, n, "Break some blocks! Ore in your Bag: %d of %d", backpackCount(), TUT_ORE); return false; }
        snprintf(msg, n, "Time to dig! Walk into the cave and mine %d ore", TUT_ORE);
        return true;
    case TUT_SELL: snprintf(msg, n, c3InCave() ? "Nice haul! Walk back up to town and sell it" : "Nice haul! Sell your ore at the Marketplace"); spot = SPOT_MARKET; break;
    case TUT_ALCH: snprintf(msg, n, "Your first money! Now go and meet %s, the Alchemist", places3dNpcName(NPC_ALCH)); spot = SPOT_ALCH; break;
    case TUT_GEMS: snprintf(msg, n, "Last stop: %s at the Gem Cutter, in the corner past the Alchemist", places3dNpcName(NPC_OPAL)); spot = SPOT_GEMS; break;
    default: return false;
    }
    c3SpotLabel(spot, p);
    *place = c3SpotName(spot);
    return spot3 != spot;                                  // at the door: the button hint says the rest
}
static bool tutGuideUp(void) {
    return tutStep >= TUT_SHOP && tutStep <= TUT_GEMS && menu == MENU_NONE && !invOpen && !fishView3 && c3Room() == ROOM_NONE && fxTimer == 0;
}
static void drawTutGuide(float iod) {
    if (tourOn && menu == MENU_TALK && tourCam > 0.9f) {   // the look around: the place's name over it
        const TutShot* s = &TOUR_SHOT[npcuiPage() < TOUR_PAGES ? npcuiPage() : 0];
        float p[3], sx, sy;
        if (s->spot <= 0) return;
        c3SpotLabel(s->spot, p);
        if (!gfx3dProjectEye(&cam3, p, iod, &sx, &sy)) return;
        float w = fontWidth(c3SpotName(s->spot), 0.5f) + 20;
        if (sy < 46) sy = 46;                          // (the money is up there)
        if (sy > 110 || sx < w / 2 || sx > 400 - w / 2) return;
        uiPlate(sx - w / 2, sy - 11, w, 22, 1);
        drawTextf(AL_CENTER, sx, sy - 9, 0.5f, uiCol(UIC_TITLE), "%s", c3SpotName(s->spot));
        return;
    }
    if (!tutGuideUp()) return;
    char msg[96], step[16];
    const char* place = "";
    float p[3] = { 0, 0, 0 }, sx, sy;
    bool arrow = tutGuide(msg, sizeof msg, p, &place);
    float bob = sinf(frameCount * 0.12f) * 4.0f, sc = 0.46f;
    u8 a = 240;
    while (sc > 0.3f && fontWidthInk(msg, sc) + 16 > 392) sc -= 0.02f;   // always fits the screen
    float w = fontWidthInk(msg, sc) + 16, by = 194;                      // just above the hint line
    rect(200 - w / 2 - 2, by - 2, w + 4, 22, 40, 26, 16, 225);          // same parchment as the NPC bubbles
    rect(200 - w / 2, by, w, 18, 250, 240, 214, 235);
    rect(200 - w / 2, by, w, 1, 205, 160, 80, 235);
    rect(200 - w / 2, by + 17, w, 1, 205, 160, 80, 235);
    fontDrawInk(msg, 200 - fontWidthInk(msg, sc) / 2, by + 1, sc, C2D_Color32(46, 28, 16, 255));
    snprintf(step, sizeof step, "%d / %d", tutStep - TUT_SHOP + 1, TUT_STEPS);      // how far along, on a tab like the NPCs' name
    float tw = fontWidth(step, 0.38f) + 12, tx = floorf(200 - w / 2) + 6;
    rect(tx, by - 14, tw, 13, 40, 26, 16, 235);
    rect(tx + 1, by - 13, tw - 2, 12, 120, 84, 50, 255);
    fontDraw(step, tx + 6, by - 14, 0.38f, C2D_Color32(255, 214, 110, 255));
    if (!arrow) return;
    if (gfx3dProjectEye(&cam3, p, iod, &sx, &sy) && sx > 16 && sx < 384 && sy < 176) {
        float tip = sy > 72 ? sy - 18 : sy > 20 ? sy + 34 : 54;      // over the place's name; up close, where the name is high up, under it
        arrowDown3(sx, tip + bob, a);
        return;
    }
    // off screen or behind you: which side to turn to (camera space x, like gfx3dProjectEye)
    float dx = p[0] - cam3.eye[0], dz = p[2] - cam3.eye[2];
    float x1 = cosf(-cam3.yaw) * dx + sinf(-cam3.yaw) * dz;
    int dir = x1 >= 0 ? 1 : -1;
    float ax = dir > 0 ? 392 + bob * 0.5f : 8 - bob * 0.5f;
    arrowSide3(ax, 120, dir, a);
    drawTextf(dir > 0 ? AL_RIGHT : AL_LEFT, dir > 0 ? 364 : 36, 113, 0.42f, gold(), "%s", place);
}

// ---- Welcome: a fresh save asks once ----
static void drawWelcomeTop(void) {
    uiSetTheme(curCave);
    uiShade(400, 240, 0.8f);
    float y = 46 - uiSlideIn(welAge, 16, 200);
    uiPanel(56, y, 288, 146);
    uiTitle(UI_CENTER, 200, y + 11, 1, "WELCOME");
    uiDivider(200, y + 54, 220);
    uiText(UI_CENTER, 200, y + 69, 0.50f, uiCol(UIC_TEXT), "New to the mines?");
    uiText(UI_CENTER, 200, y + 91, 0.42f, uiCol(UIC_DIM), "Take the tour: meet the Shop, the Alchemist");
    uiText(UI_CENTER, 200, y + 105, 0.42f, uiCol(UIC_DIM), "and the Gem Cutter, and sell your first ore.");
}
static void drawWelcomeBottom(void) {
    uiSetTheme(curCave);
    uiScreen(320);
    uiSign(160, 0, "Welcome!", UI_IC_PICK);
    float d = uiSlideIn(welAge, 14, 330), d2 = uiSlideIn(welAge - 4, 14, 330);
    uiButton2(WEL_X + d, WEL_YES, WEL_W, WEL_H, "Show me around", "A short tour, one stop at a time", UI_IC_GLOBE, menuSel == 0 ? UIB_ON : UIB_IDLE);
    uiButton2(WEL_X + d2, WEL_NO, WEL_W, WEL_H, "I know my way", "Skip the tour and start digging", UI_IC_PICK, menuSel == 1 ? UIB_ON : UIB_IDLE);
    uiHint(160, 198, UI_CENTER, "{UD} Choose   {A} Select");
}
