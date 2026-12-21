// Rebirth modifiers (chase #50). When you agree to be reborn, the guide offers
// three modifiers and you pick one: it lasts the whole next run. The Star Altar
// in the Rebirth Room sells upgrades for each modifier with Star Shards (5 per
// rebirth, 2 per world key won). Plain C tables, no 3DS headers; the state
// (levels, shards, the run's modifier) lives in main.c and its save.
#pragma once
#include <stdbool.h>

enum { MOD_GOLD, MOD_ARMS, MOD_BOSS, MOD_PETS, MOD_LUCK, MOD_START,
       // V1.7: four that change how you play (new ones go at the end, the save stores the number)
       MOD_ANGLER, MOD_TREASURE, MOD_BREW, MOD_HARD, NUM_MODS };
#define MOD_MAX_LVL         5
#define MOD_OFFER           3          // the guide offers this many to pick from
#define SHARDS_PER_REBIRTH  5
#define SHARDS_PER_KEY      2

const char* modName(int m);            // "Gold Rush"
const char* modBlurb(int m);           // one short line on what it is about
// Strength at a level (1..MOD_MAX_LVL): GOLD/ARMS/BOSS/PETS = percent (115 = +15%),
// LUCK = extra crit chance in permille, START = start money in % of the rebirth you just paid,
// ANGLER = bite speed %, TREASURE = % chance a chest you open is one rarity better,
// BREW = potion time %, HARD = ore value % (blocks and bosses are MOD_HARD_HP % as tough)
int  modValue(int m, int lvl);
// The second half of the V1.7 ones: ANGLER = + Drip chance %, BREW = double brew chance %,
// HARD = Star Shards paid when that run ends in a rebirth. 0 for the others.
int  modExtra(int m, int lvl);
#define MOD_HARD_HP 140
void modEffect(int m, int lvl, char* out, int n);   // "+15% ore value"
int  modCost(int lvl);                 // Star Shards to go from lvl to lvl+1 (-1 at max)
void modColor(int m, unsigned char rgb[3]);
// Three different modifiers from a seed
void modOffer(unsigned seed, int out[MOD_OFFER]);
// Each modifier's emblem, one pixel at a time (false = see-through)
#define MOD_EMBLEM 16
bool modEmblemPixel(int m, int x, int y, unsigned char rgb[3]);
