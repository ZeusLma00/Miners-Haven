// Miner's Haven 3D beta - save slots.
// Three separate games, each its own file in sdmc:/3ds/MinersHaven3D/:
//   slot1.sav slot2.sav slot3.sav   (+ .tmp while writing, like before)
//   slots.cfg                       which slot you played last
// main.c's save code writes to saveSlotPath(), so everything it does
// (background saves, the .tmp safety copy, wiping) only ever touches the
// active slot. The stable game's sdmc:/3ds/MinersHaven.sav is never used.
#pragma once
#include <stdbool.h>

#define SAVE_SLOTS 3
#ifndef SAVE_DIR
#define SAVE_DIR   "sdmc:/3ds/MinersHaven3D"
#endif

// What the slot picker shows, read straight from a slot's file
typedef struct {
    bool      used;          // a save file is there
    bool      damaged;       // ...but it failed its checksum (loading it starts fresh)
    char      cave[32];      // curCave= as saved (main.c turns it into a world)
    int       floor;
    long long money;
    int       rebirths;
    long long playFrames;    // stat.playFrames (60 per second)
    long long savedAt;       // time() of the last save
    int       look[4];       // look.0..3: character, hat, outfit, pickaxe skin
} SlotSummary;

void        saveSlotsInit(void);          // call once at launch: makes the folder, reads the last slot
int         saveSlotActive(void);         // 0..SAVE_SLOTS-1
void        saveSlotSelect(int slot);     // play this slot (and remember it for next launch)
const char* saveSlotPath(void);           // the active slot's file
void        saveSlotSelectCoop(void);     // play the co-op game: sdmc:/3ds/MinersHaven3D/coop.sav
bool        saveSlotIsCoop(void);
void        saveSlotScan(int slot, SlotSummary* out);
bool        saveSlotDelete(int slot);
bool        saveSlotCopy(int from, int to);   // overwrites "to"
