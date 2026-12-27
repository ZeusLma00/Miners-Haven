// Miner's Haven 3D - the top screen while you play (V1.8.1): money, Bag meter, notification
// cards, ore pickups, boss bar, timers. All of it wears the world's look (ui.h) and is drawn
// by main.c's drawTownHud / drawWorldOverlay3. The hudDraw* functions change nothing, so
// drawing twice (stereo 3D, one time per eye) is fine; hudTick runs the motion.
#ifndef HUD_H
#define HUD_H
#include <3ds.h>
#include <stdbool.h>

void hudInit(const char* (*money)(long long));     // main.c's "$" number format
void hudClear(void);                               // a save starts: no old cards, the money doesn't count up
void hudTick(long long money, int noteLeft);       // once a frame; noteLeft = frames the newest card stays (toastTimer)

// ---- notifications: cards that slide in under the money, newest on top, up to 3 ----
// The words pick the icon, and whether it's a big moment (cast letters, gold glow) or a "can't do that":
// see NOTES in hud.c. "Head! Body" and "Head: Body" become two lines.
void hudNote(const char* text);
void hudDrawNotes(float cx, float y, int most);    // most = 1 over menus

float hudNotesRight(float cx);                      // how far right the cards reach (0 = none)

// ---- co-op chat: a small card per message (who in their player color, how it starts), gone after a few seconds ----
void hudChat(const char* name, u32 color, const char* text);
void hudDrawChat(float bottom);                     // while you play: bottom left, the newest lowest
void hudDrawChatTop(float cx, float y);             // over a menu: just the newest, under the note card at y

// ---- ore pickups ----
void hudGot(int ore, const char* name, int n, u32 color);   // a line in the list under the Bag meter (the same ore adds up)
void hudDrawGot(float right, float y);
#define HUD_FLY 34                                  // frames a broken block's ore takes to reach the Bag
void hudDrawFly(int ore, int n, float x, float y, int age);  // x, y = where the block was on the screen
void hudBump(void);                                // it arrived: the Bag hops

// ---- plaques ----
void hudDrawMoney(void);
void hudDrawBag(int used, int cap, bool hints, int cart, float clear);    // cart: -1 = no Mine Cart, 0 off, 1 on; button hints left of x = clear are left out
void hudDrawTimer(float x, float y, float w, int icon, const char* title, u32 color, const char* what, int secs, float left);  // weather
float hudDrawBoss(int ore, const char* name, float health, int secs, bool running, bool warn, const char* tip, u32 tipColor);  // returns the y below it
float hudDrawAlert(float y, int icon, u32 color, const char* text);      // one line on a plaque in the middle; returns the y below it
void hudDrawHint(float y, const char* text);       // button hints ("{A} Mine") on a plaque, centered
#endif
