// Miner's Haven 3D - in-game updates. On the title screen the game quietly asks
// GitHub for a newer release; if there is one the player can download and install
// it right there. Playing never waits for it, and nothing installs unasked.
//
//   title screen, every frame:  updateTick(titleAtMenu())
//   updateActive()              the update screen is open: it takes the buttons
//   updateBannerInput / updateDrawBanner   the "X: Update to V1.8.1" button on the title
//   updateRestart()             installed: leave the main loop, the new version starts by itself
//   updateNetPause / updateNetStop   co-op needs the wireless: drop the check / and wait until it's gone
#ifndef UPDATE_H
#define UPDATE_H
#include <3ds.h>
#include <stdbool.h>

enum { UPT_ELSEWHERE, UPT_FRONT, UPT_MENU };    // where the title screen is (titleSpot in title.h)

void updateTick(int spot);
bool updateActive(void);
void updateInput(u32 kDown, touchPosition t, void (*sfx)(int));
void updateDrawBottom(void);                    // whole bottom screen (320x240)
bool updateBannerInput(int spot, u32 kDown, touchPosition t, void (*sfx)(int));   // true: it used the press
void updateDrawBanner(int spot);
bool updateRestart(void);
void updateNetPause(void);
void updateNetStop(void);
void updateExit(void);                          // before the game closes

#endif
