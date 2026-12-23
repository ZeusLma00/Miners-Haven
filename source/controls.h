// Miner's Haven 3D - your own buttons (Settings > Controls).
//
// The game code never looks at which button you picked: while you play in the
// world, main.c runs the pressed buttons through controlsMap() once, and what
// comes out is the action's usual button (KEY_A = mine / use, KEY_B = jump...).
// So write new world controls against the usual buttons, as always.
// Menus skip the map: there A is always select and B always back.
//
// Button hints ("{A}Mine") work the same way: write the usual button, and while
// you're in the world ui.c shows the one you picked (uiHintMap).
#ifndef CONTROLS_H
#define CONTROLS_H
#include <3ds.h>
#include <stdbool.h>

enum { CTL_USE, CTL_JUMP, CTL_MORE, CTL_RIDE, CTL_SPRINT, CTL_BAG, CTL_CART, CTL_UP, CTL_DOWN, CTL_LEFT, CTL_RIGHT, CTL_MINE, NUM_CTL };

void        controlsDefaults(void);
int         controlsCount(void);            // actions to show: the last one (Mine only) needs a New 3DS's ZR
const char* controlsName(int ctl);          // "Mine / Use"
const char* controlsHelp(int ctl);
int         controlsIcon(int ctl);          // UI_KEY_*: the button it's on
u32         controlsCanBind(void);          // every button an action may go on
int         controlsBind(int ctl, u32 key); // put it on this button; the action that was there takes the old one:
                                            // returns that action, -1 = the button was free, -2 = not a button you can use
u32         controlsMap(u32 keys);          // pressed buttons -> the usual buttons of their actions
int         controlsHintIcons(int key, int out[4]);   // UI_KEY_* in a hint -> the caps to show instead (returns how many)

// settings.cfg: one number per action ("ctl0=3")
int         controlsGet(int ctl);
void        controlsSet(int ctl, int button);
void        controlsCheck(void);            // after loading: anything doubled or impossible = back to the defaults
#endif
