// Miner's Haven 3D - the pictures of the Shop's upgrades: a big one for the card, a small one for
// the list, and the Shop's tabs. Painted by tools/upgrade_icons.py (one function per upgrade),
// baked by tools/make_upgrade_icons.py into upicon_data.c.
//
// A new upgrade: paint it there under its UP_* name and bake again. main.c finds it by that name.
#ifndef UPICON_H
#define UPICON_H
#include <3ds.h>
#include <stdbool.h>
#include "upicon_data.h"            // UPI_* pictures, UPGRADE_PICS

void upIconExit(void);              // the sheet loads by itself the first time the Shop needs it

void upIcon(int pic, float x, float y);                 // UPI_* for the list, 16 x 16
void upIconTab(int pic, float x, float y, float a);     // UPI_TAB_*, 14 x 14 (a = strength)
// The big one, 36 x 36, floating a little in its own light (which reaches 1 px further out).
// flash 1..0: just bought
void upIconCard(int pic, float x, float y, float flash);

#endif
