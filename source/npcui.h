// Talking to NPCs (3D beta): a dialogue box on the top screen with the
// speaker's portrait and name, typewriter text, A for the next page.
// Used for Barnaby's one-time shop intro (main.c saves "shopIntro").
#pragma once
#include <3ds.h>
#include <stdbool.h>

void npcuiOpen(int npc, const char* const* pages, int nPages);
bool npcuiActive(void);
int  npcuiSpeaker(void);
// A / B: show the whole page, or go to the next one. True on the frame the last page closes.
bool npcuiInput(u32 kDown);
void npcuiDraw(void);
