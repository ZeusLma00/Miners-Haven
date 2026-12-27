// Talking to NPCs (3D beta): a dialogue box on the top screen with the
// speaker's portrait and name, typewriter text, A for the next page.
// Used for every NPC's one-time first chat (main.c saves "shopIntro", ...) and the tour's look around town (tutorial.h).
#pragma once
#include <3ds.h>
#include <stdbool.h>

void npcuiOpen(int npc, const char* const* pages, int nPages);
bool npcuiActive(void);
int  npcuiSpeaker(void);
int  npcuiPage(void);          // the page that's up, 0 = the first
// A / B: show the whole page, or go to the next one. True on the frame the last page closes.
bool npcuiInput(u32 kDown);
void npcuiDraw(void);
