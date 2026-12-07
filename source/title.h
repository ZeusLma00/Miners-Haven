// Miner's Haven - title screen shown at launch.
// An animated intro (a pickaxe cracks a rock wall, it shatters, the gold logo
// drops in), then the title: the logo over your world's sky, the miner in a
// cave chamber on the bottom screen and a "Press A / START" prompt.
// Drawn with plain rectangles + the game font, like scenery.c.
#pragma once
#include "scenery.h"          // citro2d (or the PC preview shim)
#include <stdbool.h>

typedef struct {
    int world;                // 0..4 = curCave: whose sky the title shows
    int look[4];              // character, hat, outfit, pickaxe skin (Wardrobe)
    char line[64];            // under the prompt, e.g. "Continue - Haven World - Floor 12"
    const char* version;      // small text in the corner, e.g. "v1.0.2"
} TitleInfo;

void titleStart(const TitleInfo* info);
bool titleActive(void);       // true until the player pressed A / START and the fade-out ended

// Call once per frame while titleActive() (and for a few frames after, so the
// game fades in). skip = any button or touch (skips the intro),
// confirm = A, START or touch (leaves the title). play() plays an SFX_* id.
void titleUpdate(bool skip, bool confirm, void (*play)(int sfx));
int  titleMusic(void);        // MUS_* the title wants right now

void titleDrawTop(void);      // whole top screen (400x240)
void titleDrawBottom(void);   // whole bottom screen (320x240)
// After the title: draw on top of the game screens (w = 400 or 320) for a
// short fade in from black. Draws nothing once the fade is over.
void titleDrawFadeIn(int w);
