// The Gem Cutter's rules. Part of main.c (included there, like progress_menus.h); its menu is gemcut_menu.h.
//
// Every tool after the Wooden Pickaxe takes a few Perfect gems of its rarest ore (PICKS[].gem). One cut
// takes GEM_ORE ore of one kind and three strokes: a light sweeps over the gem, stop it on the bright line.
//   three clean strokes  Perfect: into the gem pouch if a tool you don't have still needs it, else sold for x2
//   one or two           Fine:    sold for x1.25
//   none                 Flawed:  sold for what the ore is worth
// Every cut that isn't Perfect widens the bright line for that gem; the GEM_SURE-th try in a row can't miss.
// The pouch (gemsCut) isn't in the Bag: nothing sells it, it can't be traded, it survives a rebirth.
#define GEM_ORE       3
                                      // (GEM_SURE, 6, is in main.c: the save needs it)
#define GEM_WIDEN_PCT 30              // each miss: the bright line gets this much wider
#define GEM_PERFECT_PCT 200           // what a cut sells for, % of its ore's price
#define GEM_FINE_PCT    125
#define GEM_STRIKE_T  26              // frames a stroke is shown before the next one

enum { GC_PICK, GC_SWEEP, GC_STRIKE, GC_RESULT };
enum { GRADE_FLAWED, GRADE_FINE, GRADE_PERFECT };
static struct {
    int   phase, t;                   // GC_*, frames in it
    int   ore;                        // on the wheel (GC_SWEEP..), or the last one cut
    int   stroke, hits;               // which of the three, how many were clean
    bool  hit[3];
    float at[3];                      // where each stroke landed (0..1 across the gem)
    float mid[3], half;               // the bright lines
    float ph;                         // the sweep's place in its swing (0..2)
    bool  sure;                       // this try can't miss
    int   grade; bool kept; long long paid;
} gc;

static bool gemCuttable(int t) {
    for (int i = 1; i < NUM_PICKS; i++) if (PICKS[i].gem[0] == t) return true;
    return false;
}
static int gemWant(int t) {                        // Perfect gems the tools you don't have still need
    int n = -gemsCut[t];
    for (int i = 1; i < NUM_PICKS; i++) if (!pickOwned[i] && PICKS[i].gem[0] == t) n += PICKS[i].gem[1];
    return n > 0 ? n : 0;
}
static int gemShort(int tier) {                    // Perfect gems you're still missing for a tool
    int n = PICKS[tier].gem[1] - gemsCut[PICKS[tier].gem[0]];
    return n > 0 ? n : 0;
}
static bool gemOnWheel(void) { return gc.phase == GC_SWEEP || gc.phase == GC_STRIKE; }
static int  gemHeldOre(int t) { return gemOnWheel() && gc.ore == t ? GEM_ORE : 0; }   // out of the bag for now (the save counts it)

// The menu's list: what your next tool here needs, the rest of this world's set, then any other gem you
// could cut or a tool still wants and you have the ore for
static int gemRows(int* out) {
    int n = 0, nx = nextPickIn(curCave), first = pickWorldFirst(curCave), cnt = pickWorldCount(curCave);
    bool in[NUM_TYPES] = { false };
#define GEM_ROW(ore) do { int o_ = (ore); if (o_ != EMPTY && !in[o_]) { in[o_] = true; out[n++] = o_; } } while (0)
    if (nx >= 0) GEM_ROW(PICKS[nx].gem[0]);
    for (int k = 0; k < 2; k++)                    // tools still to forge first
        for (int i = first; i < first + cnt; i++) if (PICKS[i].gem[1] > 0 && pickOwned[i] == (k == 1)) GEM_ROW(PICKS[i].gem[0]);
    for (int i = 1; i < NUM_PICKS; i++) if (invFree(PICKS[i].gem[0]) >= GEM_ORE) GEM_ROW(PICKS[i].gem[0]);
#undef GEM_ROW
    return n;
}

// Stops a cut: the ore goes back in your bag (refund false: after a rebirth there's no bag to put it in)
static void gemCutStop(bool refund) {
    if (gemOnWheel() && refund) inventory[gc.ore] += GEM_ORE;
    memset(&gc, 0, sizeof gc);
}
static bool gemCutStart(int ore) {
    if (invFree(ore) < GEM_ORE) {
        if (inventory[ore] >= GEM_ORE) setToast("That ore is on the trade table");
        else setToast("Bring %d %s ore to cut one", GEM_ORE, BLOCKS[ore].name);
        playSfx(SFX_DENY);
        return false;
    }
    static const float HALF[NUM_CAVES] = { 0.085f, 0.080f, 0.076f, 0.073f, 0.070f };
    memset(&gc, 0, sizeof gc);
    inventory[ore] -= GEM_ORE;
    int rows[NUM_TYPES], n = gemRows(rows);          // (that can take the last of it off the list)
    if (menuSel >= n) menuSel = n - 1;
    gc.phase = GC_SWEEP;
    gc.ore = ore;
    gc.sure = gemTry[ore] >= GEM_SURE - 1;
    gc.half = ore == COPPER ? 0.12f : HALF[gemWorld(ore)];
    gc.half *= 1.0f + gemTry[ore] * GEM_WIDEN_PCT / 100.0f;
    for (int i = 0; i < 3; i++) gc.mid[i] = 0.34f + (rand() % 1000) * 0.00044f;    // never right where the light starts
    playSfx(SFX_GEM_START);
    saveDirty = true;
    return true;
}
static float gemLight(void) { return gc.ph < 1 ? gc.ph : 2 - gc.ph; }              // where the light is (0..1)
static int gemSweepFrames(void) {                                                    // once across, in frames
    static const u8 T[NUM_CAVES] = { 104, 94, 86, 79, 72 };
    int f = gc.ore == COPPER ? 124 : T[gemWorld(gc.ore)];
    return f * (100 - 8 * gc.stroke) / 100;                                          // each stroke a little quicker
}
static void gemStrike(void) {
    float at = gemLight(), off = fabsf(at - gc.mid[gc.stroke]);
    bool ok = gc.sure || off <= gc.half;
    gc.hit[gc.stroke] = ok;
    gc.at[gc.stroke] = at;
    gc.hits += ok;
    gc.phase = GC_STRIKE; gc.t = 0;
    playSfx(ok ? SFX_GEM_CUT1 + gc.hits - 1 : SFX_GEM_CRACK);
}
static void gemFinish(void) {
    int t = gc.ore;
    gc.phase = GC_RESULT; gc.t = 0;                // (off the wheel from here on)
    gc.grade = gc.hits == 3 ? GRADE_PERFECT : gc.hits > 0 ? GRADE_FINE : GRADE_FLAWED;
    gc.kept = false; gc.paid = 0;
    if (gc.grade == GRADE_PERFECT) {
        gemTry[t] = 0;
        statGems++;
        gc.kept = gemWant(t) > 0;
        if (gc.kept) gemsCut[t]++;
    } else if (gemTry[t] < GEM_SURE - 1) gemTry[t]++;
    if (!gc.kept) {
        long long v = worthOf(t, GEM_ORE);
        v = gc.grade == GRADE_PERFECT ? v * GEM_PERFECT_PCT / 100 : gc.grade == GRADE_FINE ? v * GEM_FINE_PCT / 100 : v;
        gc.paid = v;
        addMoney(v);
        statEarned += v;
        noteSale(v);
        questEvent(Q_EARN, -1, v);
    }
    questEvent(Q_GEMS, -1, 1);
    playSfx(gc.grade == GRADE_PERFECT ? SFX_GEM_PERFECT : SFX_SELL);
    saveDirty = true;
}
// Every frame, from anywhere: a cut only goes on while its menu is open (a co-op world switch, the pause
// menu's way out or a cheat may close it), and never loses you the ore
static void gemWatch(void) {
    if (menu != MENU_GEMS && gc.phase != GC_PICK) gemCutStop(true);
}
