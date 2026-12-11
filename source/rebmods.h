// Rebirth modifiers (chase #50). When you agree to be reborn, the guide offers
// three modifiers and you pick one: it lasts the whole next run. The Star Altar
// in the Rebirth Room sells upgrades for each modifier with Star Shards (5 per
// rebirth, 2 per world key won). Plain C tables, no 3DS headers; the state
// (levels, shards, the run's modifier) lives in main.c and its save.
#pragma once

enum { MOD_GOLD, MOD_ARMS, MOD_BOSS, MOD_PETS, MOD_LUCK, MOD_START, NUM_MODS };
#define MOD_MAX_LVL         5
#define MOD_OFFER           3          // the guide offers this many to pick from
#define SHARDS_PER_REBIRTH  5
#define SHARDS_PER_KEY      2

const char* modName(int m);            // "Gold Rush"
const char* modBlurb(int m);           // one short line on what it is about
// Strength at a level (1..MOD_MAX_LVL): GOLD/ARMS/BOSS/PETS = percent (115 = +15%),
// LUCK = extra crit chance in permille, START = start money in % of the rebirth you just paid
int  modValue(int m, int lvl);
void modEffect(int m, int lvl, char* out, int n);   // "+15% ore value"
int  modCost(int lvl);                 // Star Shards to go from lvl to lvl+1 (-1 at max)
void modColor(int m, unsigned char rgb[3]);
// Three different modifiers from a seed
void modOffer(unsigned seed, int out[MOD_OFFER]);
