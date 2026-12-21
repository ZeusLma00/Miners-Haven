// Boss signature mechanics. See bossmech.h.
#include "bossmech.h"
#include <stdio.h>

#define WEAK_FRAMES     240     // Haven: the weak spot moves every 4 s
#define WEAK_PCT        300
#define HEAT_PER_HIT    0.055f  // Crimson: ~18 swings from cold to white-hot
#define HEAT_GOOD       0.85f   // white-hot from here
#define HEAT_COOL_AFTER 40      // frames without a swing before it cools
#define HEAT_COOL       0.012f
#define HEAT_MIN_PCT    70
#define HEAT_MAX_PCT    180
#define FREEZE_CYCLE    600     // Frost: every 10 s...
#define FREEZE_WARN     420     // ...frost creeps over it for 0.5 s...
#define FREEZE_ON       450     // ...then it's frozen solid for 2.5 s
#define FREEZE_PCT      25
#define FREEZE_CRIT_PCT 400
#define SPORE_MAX       12      // Fungal
#define SPORE_EVERY     30      // spores bite twice a second
#define SPORE_PCT_EACH  4       // each spore: 4% of your average swing per bite
#define SPORE_FADE      90      // a spore dies off every 1.5 s once you stop swinging
#define SPORE_HIT_PCT   80
#define ECL_CYCLE       720     // Celestial: every 12 s...
#define ECL_WARN        360     // ...the light fades for 1 s...
#define ECL_DARK        420     // ...3 s of eclipse (no damage)...
#define ECL_STAR        600     // ...then 2 s of starfall
#define ECL_STAR_PCT    250

static int   world, mech, bossFloor;
static bool  on;
static int   el;                 // frames since the clock started
static int   weakCol = -1, weakSince;
static float heat;
static int   sinceSwing = 999;
static int   spores, sporeTick, sporeFade;
static bool  lastGood;           // the last hit used the mechanic (bmLastGood)
static long long avgSwing;       // Fungal: running average of your swing damage (tenths)

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }

int bmMechOf(int w) { return w < 0 ? 0 : w % BM_NUM; }
int bmHpPct(int w) {
    // tuned so a steady player breaks each boss in about the same time as V1.3.0
    static const int PCT[BM_NUM] = { 140, 140, 85, 100, 100 };
    return PCT[bmMechOf(w)];
}
const char* bmName(int m) {
    static const char* const N[BM_NUM] = { "WEAK SPOT", "MOLTEN CORE", "DEEP FREEZE", "SPORE ROT", "ECLIPSE" };
    return N[m >= 0 && m < BM_NUM ? m : 0];
}
const char* bmHint(int m) {
    static const char* const H[BM_NUM] = {
        "Hit the glowing vein for x3. It moves every 4 s",
        "Keep swinging! It heats up to x1.8 damage",
        "When it freezes, only crits break through (x4)",
        "Every swing plants spores that keep eating it",
        "Hold off in the dark. Starfall after: x2.5",
    };
    return H[m >= 0 && m < BM_NUM ? m : 0];
}

static int weakAt(int e) { return (int)(hsh((unsigned)(bossFloor * 7919 + world * 131 + e / WEAK_FRAMES)) % BM_COLS); }

void bmStart(int w, int floor) {
    world = w; mech = bmMechOf(w); bossFloor = floor;
    on = false; el = 0;
    weakCol = weakAt(0); weakSince = 0;
    heat = 0; sinceSwing = 999;
    lastGood = false;
    spores = 0; sporeTick = 0; sporeFade = 0; avgSwing = 0;
}

static int freezePhase(void) {   // 0 none, 1 frosting over, 2 frozen
    if (!on) return 0;
    int t = el % FREEZE_CYCLE;
    return t >= FREEZE_ON ? 2 : t >= FREEZE_WARN ? 1 : 0;
}
static int eclipsePhase(void) {  // 0 normal, 1 dimming, 2 dark, 3 starfall
    if (!on) return 0;
    int t = el % ECL_CYCLE;
    return t >= ECL_STAR ? 3 : t >= ECL_DARK ? 2 : t >= ECL_WARN ? 1 : 0;
}

void bmTick(bool clockOn, int elapsed) {
    on = clockOn;
    el = clockOn && elapsed > 0 ? elapsed : 0;
    int wc = weakAt(el);
    if (wc != weakCol) { weakCol = wc; weakSince = 0; } else if (weakSince < 1000) weakSince++;
    if (sinceSwing < 1000) sinceSwing++;
    if (sinceSwing > HEAT_COOL_AFTER) { heat -= HEAT_COOL; if (heat < 0) heat = 0; }
    if (spores > 0 && sinceSwing > SPORE_FADE && ++sporeFade >= SPORE_FADE) { sporeFade = 0; spores--; }
}

bool bmLastGood(void) { return lastGood; }

int bmHitPct(int col, bool quiet, bool crit, long long baseDmg) {
    lastGood = false;
    switch (mech) {
        case BM_WEAKSPOT:
            lastGood = !quiet && col >= 0 && col == weakCol;
            return lastGood ? WEAK_PCT : 100;
        case BM_MOLTEN: {
            if (quiet) return 100;
            int pct = HEAT_MIN_PCT + (int)(heat * (HEAT_MAX_PCT - HEAT_MIN_PCT));
            lastGood = heat > HEAT_GOOD;
            heat += HEAT_PER_HIT; if (heat > 1) heat = 1;
            sinceSwing = 0;
            return pct;
        }
        case BM_FREEZE:
            if (freezePhase() != 2) return 100;
            lastGood = !quiet && crit;
            return crit ? FREEZE_CRIT_PCT : FREEZE_PCT;
        case BM_SPORES:
            if (quiet) return 100;
            sinceSwing = 0; sporeFade = 0;
            lastGood = spores >= SPORE_MAX;
            if (spores < SPORE_MAX) spores++;
            avgSwing = avgSwing <= 0 ? baseDmg : (avgSwing * 7 + baseDmg) / 8;
            return SPORE_HIT_PCT;
        case BM_ECLIPSE: {
            int p = eclipsePhase();
            lastGood = !quiet && p == 3;
            return p == 2 ? 0 : p == 3 ? ECL_STAR_PCT : 100;
        }
    }
    return 100;
}

long long bmSporeDamage(void) {
    if (mech != BM_SPORES || spores <= 0 || avgSwing <= 0) return 0;
    if (++sporeTick < SPORE_EVERY) return 0;
    sporeTick = 0;
    long long d = avgSwing * spores * SPORE_PCT_EACH / 100;
    return d < 1 ? 1 : d;
}

void bmVisual(BossMechVis* v) {
    v->mech = mech;
    v->weakCol = mech == BM_WEAKSPOT ? weakCol : -1;
    v->weakFresh = weakSince < 20 ? 1.0f - weakSince / 20.0f : 0.0f;
    v->heat = mech == BM_MOLTEN ? heat : 0.0f;
    v->ice = 0; v->dark = 0; v->star = 0; v->spores = 0; v->warn = false;
    if (mech == BM_FREEZE && on) {
        int t = el % FREEZE_CYCLE;
        if (t >= FREEZE_ON) v->ice = (FREEZE_CYCLE - t) < 12 ? (FREEZE_CYCLE - t) / 12.0f : 1.0f;   // thaws at the end
        else if (t >= FREEZE_WARN) { v->ice = (t - FREEZE_WARN) / (float)(FREEZE_ON - FREEZE_WARN) * 0.6f; v->warn = true; }
    }
    if (mech == BM_SPORES) v->spores = spores / (float)SPORE_MAX;
    if (mech == BM_ECLIPSE && on) {
        int t = el % ECL_CYCLE;
        if (t >= ECL_STAR) { v->star = (ECL_CYCLE - t) < 20 ? (ECL_CYCLE - t) / 20.0f : 1.0f; }
        else if (t >= ECL_DARK) v->dark = 1.0f;
        else if (t >= ECL_WARN) { v->dark = (t - ECL_WARN) / (float)(ECL_DARK - ECL_WARN); v->warn = true; }
    }
}

int bmStatus(char* out, int n) {
    switch (mech) {
        case BM_WEAKSPOT:
            snprintf(out, n, "WEAK SPOT: hit the glowing vein for x3");
            return 0;
        case BM_MOLTEN: {
            int pct = HEAT_MIN_PCT + (int)(heat * (HEAT_MAX_PCT - HEAT_MIN_PCT));
            snprintf(out, n, "MOLTEN CORE: x%d.%d damage  -  keep swinging!", pct / 100, pct % 100 / 10);
            return heat > HEAT_GOOD ? 1 : 0;
        }
        case BM_FREEZE: {
            int p = freezePhase();
            if (p == 2) { snprintf(out, n, "FROZEN! Only crits break through (x4)"); return 2; }
            if (p == 1) { snprintf(out, n, "It's freezing over..."); return 2; }
            snprintf(out, n, "DEEP FREEZE: it freezes every 10 s");
            return 0;
        }
        case BM_SPORES:
            snprintf(out, n, "SPORE ROT: %d/%d spores eating it", spores, SPORE_MAX);
            return spores >= SPORE_MAX ? 1 : 0;
        case BM_ECLIPSE: {
            int p = eclipsePhase();
            if (p == 3) { snprintf(out, n, "STARFALL! Every hit x2.5 - now!"); return 1; }
            if (p == 2) { snprintf(out, n, "ECLIPSE! It takes no damage - wait"); return 2; }
            if (p == 1) { snprintf(out, n, "The light is fading..."); return 2; }
            snprintf(out, n, "ECLIPSE: it goes dark every 12 s");
            return 0;
        }
    }
    out[0] = 0;
    return 0;
}
