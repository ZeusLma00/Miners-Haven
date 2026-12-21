// Boss signature mechanics (chase #49): every world's bosses fight in their own
// way, not just with more health.
//
//   Haven      WEAK SPOT  a glowing vein runs down one column of the boss and moves
//                         every 4 s: your swings there do x3.
//   Crimson    MOLTEN     keep swinging and the boss heats up: damage climbs from
//                         x0.7 to x1.8. Stop for a moment and it cools off.
//   Frost      FREEZE     every 10 s it freezes solid for 2.5 s: swings do x0.25,
//                         but a CRIT shatters the ice for x4.
//   Fungal     SPORES     each swing plants a spore (up to 12); spores keep eating
//                         the boss twice a second, even while you step away.
//   Celestial  ECLIPSE    every 12 s the boss goes dark for 3 s and takes no damage,
//                         then a 2 s STARFALL makes every hit x2.5.
//
// Everything is a damage multiplier worked out on the console that swings, and
// the timing comes from the boss clock (the host keeps it in step in co-op), so
// co-op's shared boss health stays a one-way countdown. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

enum { BM_WEAKSPOT, BM_MOLTEN, BM_FREEZE, BM_SPORES, BM_ECLIPSE, BM_NUM };
#define BM_COLS 8                // the boss is 8 columns wide

typedef struct {
    int   mech;                  // BM_*
    int   weakCol;               // Haven: the weak column (0..7 from the boss's left), -1 none
    float weakFresh;             // 1 just moved .. 0
    float heat;                  // Crimson 0..1
    float ice;                   // Frost 0..1 (rises during the warning, 1 = frozen solid)
    float spores;                // Fungal 0..1 (stacks / max)
    float dark;                  // Celestial 0..1 (eclipse)
    float star;                  // Celestial 0..1 (starfall)
    bool  warn;                  // a phase is about to start
} BossMechVis;

int         bmMechOf(int world);
int         bmHpPct(int world);      // boss health tuning per mechanic (100 = the V1.3.0 boss)
const char* bmName(int mech);        // "WEAK SPOT"
const char* bmHint(int mech);        // one line on how to beat it

void bmStart(int world, int floor);  // a fresh boss (or a retry)
// Every frame while the boss stands. clockOn + elapsed (frames since the clock started)
void bmTick(bool clockOn, int elapsed);
// A swing / pet hit on the boss. col = 0..7 across the boss (-1 unknown).
// Returns the damage in percent (100 = normal, 0 = it shrugs it off)
int  bmHitPct(int col, bool quiet, bool crit, long long baseDmg);
// Was that last hit your own swing making the most of the mechanic? (weak spot, white-hot, a crit
// on the ice, full of spores, starfall) - Quest Board and achievements count these
bool bmLastGood(void);
// Fungal: damage (tenths) the spores deal this frame (0 on most frames)
long long bmSporeDamage(void);
void bmVisual(BossMechVis* v);
// One HUD line about what to do right now. Returns 0 plain, 1 good (hit now!), 2 bad (wait)
int  bmStatus(char* out, int n);
