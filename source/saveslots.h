// Miner's Haven 3D - save files (chase #38, V1.2.0: as many saves as you like).
// Two separate lists in sdmc:/3ds/MinersHaven3D/, never mixed:
//   saves/<id>.sav     single-player games (+ .tmp while writing, like before)
//   coop/<id>.sav      co-op games you host: your own miner + the shared floor
//   coop/<id>.guest-<who>.sav   the miner of a player who joined that game. A co-op game
//                      lives on the host's 3DS: joining writes nothing on your own.
//   slots.cfg          which save (and which co-op save) you played last
// Ids are 1, 2, 3... (a new save takes the next free one). main.c's save code
// writes to saveSlotPath(), so everything it does (background saves, the .tmp
// safety copy, wiping) only ever touches the active save.
// Older layouts move in by themselves at launch: slot1-3.sav -> saves/1-3.sav,
// coop.sav -> coop/1.sav, the very first MinersHaven3D.sav -> saves/1.sav.
#pragma once
#include <stdbool.h>

#ifndef SAVE_DIR
#define SAVE_DIR   "sdmc:/3ds/MinersHaven3D"
#endif
#define SAVE_LIST_MAX 200            // most saves a list shows (per kind)

enum { SAVE_SOLO, SAVE_COOP };       // the two lists

// What the save picker shows, read straight from a save's file
typedef struct {
    bool      used;          // a save file is there
    bool      damaged;       // ...but it failed its checksum (loading it starts fresh)
    char      cave[32];      // curCave= as saved (main.c turns it into a world)
    int       floor;
    long long money;
    int       rebirths;
    long long playFrames;    // stat.playFrames (60 per second)
    long long savedAt;       // time() of the last save
    int       look[3];       // look.0..2: character, hat, outfit
    char      tool[32], pet[32];   // pickaxe= and petActive= as saved (main.c knows the names)
} SlotSummary;

void        saveSlotsInit(void);                 // once at launch: makes the folders, moves old saves in, reads slots.cfg
// The ids in one list, most recently saved first (summaries too, if sums isn't NULL). Returns how many.
int         saveList(int kind, int* ids, SlotSummary* sums, int max);
bool        saveAny(void);                       // is there any save at all? (doesn't read them)
void        saveSlotScanId(int kind, int id, SlotSummary* out);
int         saveSlotNewId(int kind);             // the next free id (no file yet: the game writes it on start)
void        saveSlotSelect(int id);              // play this single-player save (remembered for next launch)
void        saveSlotSelectCoop(int id);          // play this co-op save
int         saveSlotActive(void);                // the last single-player save's id (0 = none yet)
int         saveSlotActiveCoop(void);            // the last co-op save's id (0 = none yet)
bool        saveSlotIsCoop(void);
void        saveSlotSelectNone(void);            // a guest in someone's co-op game: no save here, saveSlotPath() is ""
bool        saveSlotGuestPath(unsigned long long who, char* out, int n);   // that guest's file in the active co-op save (false = not in one)
bool        saveTextOk(const char* text, int len);     // a whole save: its first line and checksum fit (text ends with a 0)
const char* saveSlotPath(void);                  // the active save's file
bool        saveSlotDelete(int kind, int id);
int         saveSlotCopy(int kind, int from);    // copies into a new save: its id, or 0 if it failed
