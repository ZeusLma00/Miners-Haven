// The Gem Cutter's menu and the cutting game (touch screen), and every picture of a gem: the forge's,
// the Bag's. Part of main.c, like progress_menus.h. The rules are in gemcutter.h.

// ===================================================================
//  Gems: facets drawn as plain triangles, so any size works
// ===================================================================
#define GEM_SIDES 12
static u32 gemCol(const BlockInfo* b, float k, float white, float grey, float a) {      // shade k, then toward white / toward dull rock
    float c[3] = { b->r * k, b->g * k, b->b * k };
    for (int i = 0; i < 3; i++) {
        c[i] += (96 * k - c[i]) * grey;
        if (c[i] > 255) c[i] = 255;
        c[i] += (255 - c[i]) * white;
    }
    return C2D_Color32((u8)c[0], (u8)c[1], (u8)c[2], (u8)(255 * a));
}
static float gemHash(int n) { u32 k = (u32)n * 2654435761u + 77; k ^= k >> 15; k *= 2246822519u; k ^= k >> 13; return (k % 1000) / 1000.0f; }
static float gemRadius(int ore, float an) {        // the cut: round, long octagon, drop, cushion
    float c = fabsf(cosf(an)), s = sinf(an), q;
    switch (ore & 3) {
        case 1:  q = c * 1.25f; if (fabsf(s) > q) q = fabsf(s); if ((c + fabsf(s)) * 0.80f > q) q = (c + fabsf(s)) * 0.80f; return 0.98f / q;
        case 2:  return s < 0 ? 0.84f + 0.24f * s * s * s * s : 0.86f;                     // (y goes down: the tip is on top)
        case 3:  return 0.92f / powf(c * c * c + fabsf(s * s * s), 0.3333f);
    }
    return 0.97f;
}
// ore at (cx, cy), r high and wide. cutMask: which thirds are polished (7 = all), crackMask: which are cracked
static void drawGem(int ore, float cx, float cy, float r, int cutMask, int crackMask, float a) {
    const BlockInfo* b = &BLOCKS[ore];
    const int n = r < 20 ? 8 : GEM_SIDES;
    float ox[GEM_SIDES], oy[GEM_SIDES], tx[GEM_SIDES], ty[GEM_SIDES];
    int f = uiFrame();
    for (int i = 0; i < n; i++) {
        float an = (i + 0.5f) * 2 * (float)M_PI / n, am = an + (float)M_PI / n;
        bool cut = cutMask >> (i * 3 / n) & 1;
        float k = gemRadius(ore, an) * (cut ? 1.0f : 0.86f + 0.22f * gemHash(ore * 31 + i));
        ox[i] = cx + cosf(an) * r * k; oy[i] = cy + sinf(an) * r * k;
        k = gemRadius(ore, am) * (cut ? 0.58f : 0.40f + 0.34f * gemHash(ore * 17 + i + 50));
        tx[i] = cx + cosf(am) * r * k; ty[i] = cy + sinf(am) * r * k;
    }
    float rim = r < 20 ? 1.4f : 2.5f;
    u32 dark = C2D_Color32(14, 10, 20, (u8)(235 * a));
    for (int i = 0; i < n; i++) {                                    // the dark edge
        int j = (i + 1) % n;
        float s = 1 + rim / r;
        C2D_DrawTriangle(cx, cy, dark, cx + (ox[i] - cx) * s, cy + (oy[i] - cy) * s, dark, cx + (ox[j] - cx) * s, cy + (oy[j] - cy) * s, dark, 0);
    }
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        bool cut = cutMask >> (i * 3 / n) & 1;
        float an = (i + 1) * 2 * (float)M_PI / n, lit = cosf(an + 2.2f);                    // light from the top left
        float glint = cut ? 0.5f + 0.5f * sinf(f * 0.045f + i * 2.4f) : 0;
        glint = glint > 0.86f ? (glint - 0.86f) * 4 : 0;
        float grey = cut ? 0 : 0.50f, amp = cut ? 0.38f : 0.20f, base = cut ? 0.84f : 0.66f;
        float jit = cut ? 0 : 0.18f * gemHash(ore + i * 7) - 0.09f;
        u32 c1 = gemCol(b, base + amp * lit + jit, (cut && lit > 0.5f ? 0.28f : 0) + glint, grey, a);           // crown: outer facet
        u32 c2 = gemCol(b, base + amp * (lit * 0.6f - 0.35f) + jit, glint * 0.5f, grey, a);                     // the one between
        u32 c3 = gemCol(b, cut ? 1.12f : 0.80f + jit, cut ? 0.34f + 0.16f * lit + glint * 0.4f : 0, grey, a);   // table
        u32 c4 = gemCol(b, cut ? 1.05f : 0.74f + jit, cut ? 0.18f : 0, grey, a);
        C2D_DrawTriangle(ox[i], oy[i], c1, ox[j], oy[j], c1, tx[i], ty[i], c1, 0);
        C2D_DrawTriangle(tx[i], ty[i], c2, ox[j], oy[j], c2, tx[j], ty[j], c2, 0);
        C2D_DrawTriangle(cx, cy, c4, tx[i], ty[i], c3, tx[j], ty[j], c3, 0);
    }
    for (int s = 0; s < 3; s++) {                                    // a slip leaves a crack in its third
        if (!(crackMask >> s & 1)) continue;
        float an = (s + 0.5f) * 2 * (float)M_PI / 3, x = cx, y = cy, w = r * 0.035f + 0.4f;
        for (int k = 0; k < 4; k++) {
            float am = an + (gemHash(ore + s * 9 + k) - 0.5f) * 1.5f, nx = x + cosf(am) * r * 0.21f, ny = y + sinf(am) * r * 0.21f;
            float px = -sinf(am) * w, py = cosf(am) * w;
            C2D_DrawTriangle(x - px, y - py, dark, x + px, y + py, dark, nx, ny, dark, 0);
            x = nx; y = ny;
        }
    }
}
static void drawSparkle(float x, float y, float r, u32 c) {          // a four-pointed glint
    float t = r * 0.16f;
    C2D_DrawTriangle(x - t, y, c, x + t, y, c, x, y - r, c, 0); C2D_DrawTriangle(x - t, y, c, x + t, y, c, x, y + r, c, 0);
    C2D_DrawTriangle(x, y - t, c, x, y + t, c, x - r, y, c, 0); C2D_DrawTriangle(x, y - t, c, x, y + t, c, x + r, y, c, 0);
}
// A small Perfect gem (about 14 x 14), for rows and labels
static void gemIcon(int ore, float x, float y, float s, float a) { drawGem(ore, x + 7 * s, y + 7 * s, 6.4f * s, 7, 0, a); }

// ===================================================================
//  The menu
// ===================================================================
#define GM_X     14
#define GM_Y     40
#define GM_W     138
#define GM_ROW   29
#define GM_SHOWN 6
#define GM_DX    160                              // the right half
#define GM_DW    146
#define GM_BTN_Y 184
#define GM_CX    160                              // the cutting game's gem
#define GM_CY    112
#define GM_R     66
static int gemMenuScroll;
static int gemSel(int* rows, int* n) {            // the picked gem
    *n = gemRows(rows);
    if (menuSel >= *n) menuSel = *n - 1;
    if (menuSel < 0) menuSel = 0;
    if (menuSel < gemMenuScroll) gemMenuScroll = menuSel;
    if (menuSel >= gemMenuScroll + GM_SHOWN) gemMenuScroll = menuSel - GM_SHOWN + 1;
    if (gemMenuScroll > *n - GM_SHOWN) gemMenuScroll = *n > GM_SHOWN ? *n - GM_SHOWN : 0;
    return rows[menuSel];
}
static void openGemMenu(void) { menu = MENU_GEMS; menuSel = 0; gemMenuScroll = 0; invOpen = false; gemCutStop(true); playSfx(SFX_SHOP_OPEN); }
static void gemPickOre(int ore) {                 // back to the list, on the gem you just cut
    int rows[NUM_TYPES], n = gemRows(rows);
    for (int i = 0; i < n; i++) if (rows[i] == ore) menuSel = i;
}

static void gemTick(u32 kDown, touchPosition t) {
    bool tap = (kDown & KEY_TOUCH) != 0;
    gc.t++;
    if (gc.phase == GC_SWEEP) {
        gc.ph += 1.0f / gemSweepFrames();
        if (gc.ph >= 2) gc.ph -= 2;
        if (kDown & KEY_B) {
            if (gc.stroke == 0) { int ore = gc.ore; gemCutStop(true); gemPickOre(ore); playSfx(SFX_TAB); }
            else setToast("Finish this cut first");
        } else if (gc.t > 6 && ((kDown & KEY_A) || tap)) gemStrike();
        return;
    }
    if (gc.phase == GC_STRIKE) {
        if (gc.t < GEM_STRIKE_T) return;
        if (gc.stroke == 2) { gemFinish(); return; }
        gc.stroke++; gc.phase = GC_SWEEP; gc.t = 0; gc.ph = 0;
        return;
    }
    if (gc.phase == GC_RESULT) {
        int ore = gc.ore;
        if (gc.t < 20) return;                    // (a late tap mustn't skip it)
        bool again = (kDown & KEY_A) || (tap && inRect(t, 164, 196, 142, 30)), done = (kDown & KEY_B) || (tap && inRect(t, 14, 196, 142, 30));
        if (again && invFree(ore) >= GEM_ORE) gemCutStart(ore);
        else if (again || done) { gemCutStop(false); gemPickOre(ore); playSfx(SFX_TAB); }
        return;
    }
    int rows[NUM_TYPES], n, ore = gemSel(rows, &n);
    if (kDown & KEY_DUP)   { menuSel = (menuSel + n - 1) % n; playSfx(SFX_CURSOR); return; }
    if (kDown & KEY_DDOWN) { menuSel = (menuSel + 1) % n; playSfx(SFX_CURSOR); return; }
    if (kDown & KEY_B) { menu = MENU_NONE; playSfx(SFX_TAB); return; }
    if (tap)
        for (int i = 0; i < GM_SHOWN && gemMenuScroll + i < n; i++)
            if (inRect(t, GM_X, GM_Y + i * GM_ROW, GM_W, GM_ROW - 2)) {
                if (menuSel != gemMenuScroll + i) { menuSel = gemMenuScroll + i; playSfx(SFX_CURSOR); }
                return;
            }
    if ((kDown & KEY_A) || (tap && inRect(t, GM_DX, GM_BTN_Y, GM_DW, 30))) gemCutStart(ore);
}

static int gemToolFor(int ore) {                  // the next tool that takes this gem (-1: you have them all)
    int nx = nextPickIn(curCave);
    if (nx >= 0 && PICKS[nx].gem[0] == ore) return nx;
    for (int i = 1; i < NUM_PICKS; i++) if (!pickOwned[i] && PICKS[i].gem[0] == ore) return i;
    return -1;
}

static void drawGemPick(void) {
    int rows[NUM_TYPES], n, ore = gemSel(rows, &n), nx = nextPickIn(curCave);
    uiWell(GM_X - 4, GM_Y - 4, GM_W + 8, GM_SHOWN * GM_ROW + 6);
    for (int i = 0; i < GM_SHOWN && gemMenuScroll + i < n; i++) {
        int o = rows[gemMenuScroll + i], tool = gemToolFor(o), have = invFree(o);
        float y = GM_Y + i * GM_ROW;
        bool on = gemMenuScroll + i == menuSel;
        uiRow(GM_X, y, GM_W, GM_ROW - 2, on);
        drawGem(o, GM_X + 15, y + 13, 10, gemsCut[o] > 0 ? 7 : 0, 0, 1);
        uiTextFit(UI_LEFT, GM_X + 30, y, 0.42f, 76, uiCol(on ? UIC_TITLE : UIC_TEXT), "%s", BLOCKS[o].name);
        if (tool >= 0) {
            int need = PICKS[tool].gem[1], got = gemsCut[o] < need ? gemsCut[o] : need;
            uiTextFit(UI_LEFT, GM_X + 30, y + 12, 0.34f, 76, uiCol(got >= need ? UIC_GOOD : UIC_GOLD), tool == nx ? "Next tool %d/%d" : "Perfect %d/%d", got, need);
        } else uiTextFit(UI_LEFT, GM_X + 30, y + 12, 0.34f, 76, uiCol(UIC_DIM), "To sell");
        oreIconAt(o, GM_X + GM_W - 19, y + 2, 0.75f);
        uiText(UI_RIGHT, GM_X + GM_W - 6, y + 13, 0.34f, uiCol(have >= GEM_ORE ? UIC_GOOD : UIC_BAD), "x%s", countStr(have));
    }
    if (n > GM_SHOWN) uiScroll(GM_X + GM_W + 1, GM_Y, GM_SHOWN * GM_ROW - 2, gemMenuScroll, GM_SHOWN, n);

    // the picked one
    const BlockInfo* b = &BLOCKS[ore];
    int have = invFree(ore), tool = gemToolFor(ore), tries = gemTry[ore];
    float cx = GM_DX + GM_DW / 2;
    uiWell(GM_DX, GM_Y - 4, GM_DW, 82);
    uiGlow(cx, GM_Y + 37, 52, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), 0.40f);
    drawGem(ore, cx, GM_Y + 37 + floorf(1.5f * sinf(uiFrame() * 0.05f)), 32, 0, 0, 1);
    float y = GM_Y + 80;
    uiTextFit(UI_CENTER, cx, y, 0.50f, GM_DW, uiCol(UIC_TITLE), "Rough %s", b->name);
    if (tool >= 0) {
        int need = PICKS[tool].gem[1], miss = need - gemsCut[ore];
        if (miss > 0) uiTextFit(UI_CENTER, cx, y + 17, 0.38f, GM_DW, uiCol(UIC_GOLD), "%d more for the %s", miss, PICKS[tool].name);
        else          uiTextFit(UI_CENTER, cx, y + 17, 0.38f, GM_DW, uiCol(UIC_GOOD), "%s: gems ready!", PICKS[tool].name);
    } else uiTextFit(UI_CENTER, cx, y + 17, 0.38f, GM_DW, uiCol(UIC_DIM), "No tool needs it: Perfect sells x2");
    if (tries >= GEM_SURE - 1) uiTextFit(UI_CENTER, cx, y + 31, 0.38f, GM_DW, uiCol(UIC_GOLD), "This one will be Perfect!");
    else if (tries > 0)        uiTextFit(UI_CENTER, cx, y + 31, 0.36f, GM_DW, uiCol(UIC_GOOD), "Bright line +%d%% wider", tries * GEM_WIDEN_PCT);
    else                       uiTextFit(UI_CENTER, cx, y + 31, 0.36f, GM_DW, uiCol(UIC_DIM), "%d ore a cut, you have %s", GEM_ORE, countStr(have));
    char s[32];
    if (have >= GEM_ORE) snprintf(s, sizeof s, "Cut it");
    else snprintf(s, sizeof s, "Need %d more ore", GEM_ORE - have);
    uiButton(GM_DX, GM_BTN_Y, GM_DW, 30, s, UI_KEY_A, have >= GEM_ORE ? UIB_ON : UIB_OFF);
    uiHint(160, 220, UI_CENTER, "{UD} Pick   {A} Cut   {B} Close");
}

// A straight band across the gem: at (0..1 along the sweep), hw / hl = half its width / length in pixels
static void gemBand(float ang, float at, float hl, float hw, u32 mid, u32 edge) {
    float dx = cosf(ang), dy = sinf(ang), o = (at - 0.5f) * 2 * GM_R * 1.04f;
    float x = GM_CX + dx * o, y = GM_CY + dy * o, lx = -dy * hl, ly = dx * hl;
    for (int s = -1; s <= 1; s += 2) {
        float ex = dx * hw * s, ey = dy * hw * s;
        C2D_DrawTriangle(x - lx, y - ly, mid, x + lx, y + ly, mid, x + lx + ex, y + ly + ey, edge, 0);
        C2D_DrawTriangle(x - lx, y - ly, mid, x + lx + ex, y + ly + ey, edge, x - lx + ex, y - ly + ey, edge, 0);
    }
}
static float gemChord(float at) { float k = (at - 0.5f) * 2; k = 1 - k * k; return GM_R * (0.35f + 0.82f * sqrtf(k > 0 ? k : 0)); }
static void drawGemCut(void) {
    static const float ANG[3] = { 0.0f, 1.0472f, 2.0944f };          // each stroke comes from another side
    int f = uiFrame(), st = gc.stroke;
    int cut = 0, crack = 0;
    for (int i = 0; i < st + (gc.phase == GC_STRIKE && gc.t > 3); i++) { if (gc.hit[i]) cut |= 1 << i; else crack |= 1 << i; }
    const BlockInfo* b = &BLOCKS[gc.ore];
    uiWell(24, 36, 272, 153);
    uiGlow(GM_CX, GM_CY, 104, C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), 0.35f);
    float kick = gc.phase == GC_STRIKE && gc.t < 8 ? (8 - gc.t) * (gc.hit[st] ? 0.25f : 0.7f) * (gc.t & 1 ? 1 : -1) : 0;
    drawGem(gc.ore, GM_CX + kick, GM_CY, GM_R, cut, crack, 1);
    float an = ANG[st], pulse = 0.75f + 0.25f * sinf(f * 0.15f);
    if (gc.phase == GC_SWEEP) {
        if (gc.sure) gemBand(an, 0.5f, GM_R * 1.05f, GM_R, C2D_Color32(255, 232, 130, (u8)(130 * pulse)), C2D_Color32(255, 214, 90, 40));
        else {
            float m = gc.mid[st], hw = gc.half * 2 * GM_R * 1.04f, hl = gemChord(m) + 6;
            gemBand(an, m, hl, hw, C2D_Color32(255, 236, 120, (u8)(190 * pulse)), C2D_Color32(255, 214, 90, (u8)(120 * pulse)));
            for (int s = -1; s <= 1; s += 2) gemBand(an, m + s * gc.half, hl, 1.2f, C2D_Color32(255, 250, 210, 255), C2D_Color32(255, 250, 210, 255));   // where it ends
        }
        float at = gemLight();
        gemBand(an, at, gemChord(at) + 12, 9, C2D_Color32(150, 230, 255, 150), C2D_Color32(150, 230, 255, 0));
        gemBand(an, at, gemChord(at) + 12, 1.6f, C2D_Color32(255, 255, 255, 255), C2D_Color32(220, 248, 255, 255));
    } else {                                                         // the stroke: a flash along the cut, chips flying
        float k = 1 - gc.t / (float)GEM_STRIKE_T, at = gc.at[st];
        bool ok = gc.hit[st];
        gemBand(an, at, gemChord(at) + 14, 2 + 12 * k, ok ? C2D_Color32(255, 255, 230, (u8)(255 * k)) : C2D_Color32(255, 120, 100, (u8)(230 * k)), C2D_Color32(255, 220, 140, 0));
        float ox = GM_CX + cosf(an) * (at - 0.5f) * 2 * GM_R, oy = GM_CY + sinf(an) * (at - 0.5f) * 2 * GM_R;
        for (int i = 0; i < 14; i++) {
            float a = i * 0.449f + st, d = (1 - k) * (30 + 34 * gemHash(i + st * 20)), x = ox + cosf(a) * d, y = oy + sinf(a) * d + (1 - k) * (1 - k) * 18;
            if (ok) drawSparkle(x, y, 5 * k + 1, C2D_Color32(255, 250, 200, (u8)(255 * k)));
            else rect(floorf(x), floorf(y), 3, 3, b->r * 2 / 3, b->g * 2 / 3, b->b * 2 / 3, (u8)(255 * k));
        }
        uiText(UI_CENTER, GM_CX, 170, 0.52f, uiFade(uiCol(ok ? UIC_GOOD : UIC_BAD), k * 2 > 1 ? 1 : k * 2), ok ? "Clean cut!" : "It slipped...");
    }
    for (int i = 0; i < 3; i++) {                                    // the three strokes
        float x = 262, y = 52 + i * 26;
        bool past = i < st || (i == st && gc.phase == GC_STRIKE);
        uiSocket(x, y, 24);
        if (past) { if (gc.hit[i]) uiIcon(UI_IC_CHECK, x + 4, y + 4, 1, 1); else uiText(UI_CENTER, x + 12, y + 3, 0.48f, uiCol(UIC_BAD), "x"); }
        else uiText(UI_CENTER, x + 12, y + 3, 0.44f, uiCol(i == st ? UIC_TITLE : UIC_OFF), "%d", i + 1);
    }
    uiText(UI_CENTER, 160, 192, 0.42f, uiCol(gc.sure ? UIC_GOLD : UIC_TEXT), gc.sure ? "A sure hand: this one can't miss!" : "Stop the light on the bright line!");
    uiHint(160, 211, UI_CENTER, st == 0 && gc.phase == GC_SWEEP ? "{A} or tap: Cut   {B} Stop" : "{A} or tap: Cut");
}

static const char* gemGradeName(void) { return gc.grade == GRADE_PERFECT ? "Perfect!" : gc.grade == GRADE_FINE ? "Fine cut" : "Flawed"; }
static u32 gemGradeCol(void) { return gc.grade == GRADE_PERFECT ? uiCol(UIC_GOLD) : gc.grade == GRADE_FINE ? uiCol(UIC_GOOD) : uiCol(UIC_DIM); }
static void drawGemResult(void) {
    const BlockInfo* b = &BLOCKS[gc.ore];
    bool perf = gc.grade == GRADE_PERFECT;
    int cut = 0, f = uiFrame();
    for (int i = 0; i < 3; i++) if (gc.hit[i]) cut |= 1 << i;
    uiWell(24, 36, 272, 153);
    uiGlow(GM_CX, 94, perf ? 110 : 80, perf ? C2D_Color32(255, 236, 160, 255) : C2D_Color32((b->r + 255) / 2, (b->g + 255) / 2, (b->b + 255) / 2, 255), perf ? 0.6f + 0.1f * sinf(f * 0.08f) : 0.3f);
    float in = uiEase(gc.t, 16);
    drawGem(gc.ore, GM_CX, 94, 50 * (0.7f + 0.3f * in), cut, 7 & ~cut, 1);
    if (perf) for (int i = 0; i < 9; i++) {
        float a = i * 0.698f + f * 0.006f, tw = sinf(f * 0.09f + i * 1.9f);
        if (tw > 0) drawSparkle(GM_CX + cosf(a) * (64 + 9 * (i % 3)), 94 + sinf(a) * (44 + 5 * (i % 2)), 3 + 6 * tw, C2D_Color32(255, 250, 210, (u8)(255 * tw)));
    }
    uiTitleCol(UI_CENTER, GM_CX, 146, 0, gemGradeCol(), gemGradeName());
    int tool = gemToolFor(gc.ore);
    if (gc.kept && tool >= 0) {
        int need = PICKS[tool].gem[1], got = gemsCut[gc.ore] < need ? gemsCut[gc.ore] : need;
        uiTextFit(UI_CENTER, GM_CX, 169, 0.42f, 256, uiCol(got >= need ? UIC_GOOD : UIC_TEXT), got >= need ? "%d/%d: every gem for the %s!" : "%d/%d for the %s", got, need, PICKS[tool].name);
    } else if (perf) uiTextFit(UI_CENTER, GM_CX, 169, 0.42f, 256, uiCol(UIC_GOOD), "No tool needs it: sold for $%s (x2)", moneyStr(gc.paid));
    else uiTextFit(UI_CENTER, GM_CX, 169, 0.42f, 256, uiCol(UIC_GOOD), gemTry[gc.ore] >= GEM_SURE - 1 ? "Sold for $%s. The next one will be Perfect!" : "Sold for $%s. The next one is easier!", moneyStr(gc.paid));
    bool more = invFree(gc.ore) >= GEM_ORE;
    uiButton(14, 196, 142, 30, "Done", UI_KEY_B, UIB_IDLE);
    uiButton(164, 196, 142, 30, more ? "Cut another" : "Out of ore", UI_KEY_A, more ? UIB_ON : UIB_OFF);
}
static void drawGemMenu(void) {                   // bottom screen
    uiScreen(320);
    if (gc.phase == GC_PICK) drawGemPick();
    else if (gc.phase == GC_RESULT) drawGemResult();
    else drawGemCut();
    uiSign(160, 0, gc.phase == GC_PICK ? "Gem Cutter" : BLOCKS[gc.ore].name, UI_IC_GEM);
}
static void drawGemTop(void) {                    // top screen: the wheel stays in view, one line under it
    char s[96];
    float a = 1;
    u32 col = uiCol(UIC_TEXT);
    if (gc.phase == GC_RESULT) {
        snprintf(s, sizeof s, gc.kept ? "%s  %s gem for the pouch" : "%s  %s sold for $%s", gemGradeName(), BLOCKS[gc.ore].name, moneyStr(gc.paid));
        col = gemGradeCol();
    } else if (gc.phase == GC_PICK) snprintf(s, sizeof s, "Pick a gem on the touch screen. Three clean strokes make it Perfect.");
    else snprintf(s, sizeof s, "%s: stroke %d of 3", BLOCKS[gc.ore].name, gc.stroke + 1);
    float w = fontWidth(s, 0.42f) + 24 + (gc.phase == GC_PICK ? 0 : 18);
    if (w > 390) w = 390;
    uiPlate(200 - w / 2, 196, w, 24, a);
    if (gc.phase != GC_PICK) { drawGem(gc.ore, 200 - w / 2 + 15, 208, 8, gc.phase == GC_RESULT ? gc.grade == GRADE_PERFECT ? 7 : gc.hits ? 3 : 0 : 0, 0, 1); }
    uiTextFit(UI_CENTER, 200 + (gc.phase == GC_PICK ? 0 : 9), 200, 0.42f, w - 20, col, "%s", s);
}

// "Copper  1/3": a tool's Perfect gems, in the Shop's forge and on the tool wall
static void gemNeedStr(int tier, char* out, size_t n) { snprintf(out, n, "Cut %d more gem%s", gemShort(tier), gemShort(tier) == 1 ? "" : "s"); }
