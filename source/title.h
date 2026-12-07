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
// Stereo 3D: draw the top screen once per eye, eye = -slider (left eye) or
// +slider (right eye), 0 = flat. The world stays on the screen plane and the
// logo floats out of it. titleDrawTop() = titleDrawTopEye(0).
void titleDrawTopEye(float eye);
void titleDrawBottom(void);   // whole bottom screen (320x240)
// After the title: draw on top of the game screens (w = 400 or 320) for a
// short fade in from black. Draws nothing once the fade is over.
void titleDrawFadeIn(int w);

// ---- Save slots (3D beta). After "Press A" the bottom screen shows one card
// per slot; the top screen's sky switches to the highlighted slot's world.
// Call titleSetSlots() after titleStart() (and again after a delete/copy).
// Without it, A goes straight into the game like before.
typedef struct {
    bool used, damaged;
    int  world;               // 0..4, sky + ore color on the card
    int  look[4];             // that save's miner
    char name[32];            // "Haven World" (or "Empty")
    char line1[48];           // "Floor 37  -  Rebirth 2"
    char line2[48];           // "$1.2M  -  3h 12m played"
} TitleSlot;

#define TITLE_MAX_SLOTS 3
void titleSetSlots(const TitleSlot* slots, int n, int sel);

// Buttons for the slot picker (main.c maps 3DS keys to these)
enum { TK_UP = 1, TK_DOWN = 2, TK_A = 4, TK_B = 8, TK_X = 16, TK_Y = 32, TK_TOUCH = 64 };
// Call every frame before titleUpdate(); tx/ty = touch point when TK_TOUCH
void titleSlotInput(unsigned keys, int tx, int ty, void (*play)(int sfx));

// Things the player asked for that main.c does on the SD card, then calls
// titleSetSlots() again. Returns TSA_NONE when nothing is waiting.
enum { TSA_NONE, TSA_DELETE, TSA_COPY };
int  titleSlotAction(int* slotA, int* slotB);   // DELETE: a; COPY: a -> b
int  titleChosenSlot(void);   // -1 until a slot is picked (then main loads it)

// ---- Title menu (between "Press A" and the slot picker) ----
// Play -> slot picker, Co-op -> main.c shows the co-op lobby (titleInCoop()),
// Settings / Quit -> main.c acts on titleMenuChoice().
enum { TM_NONE = -1, TM_PLAY = 0, TM_COOP, TM_SETTINGS, TM_QUIT, TM_COUNT };
void titleEnableMenu(bool on);    // call after titleStart(); off = old behavior
void titleMenuInput(unsigned keys, int tx, int ty, void (*play)(int sfx));
int  titleMenuChoice(void);       // TM_* once after a pick, else TM_NONE
bool titleInCoop(void);           // Co-op picked: main.c draws the co-op lobby on the bottom screen
void titleBackToMenu(void);       // co-op lobby closed without starting
void titleEnterCoop(void);        // after titleStart(): skip the intro, show the co-op lobby
void titleLeave(void (*play)(int sfx));   // fade out into the game (co-op start)
void titleDrawMenu(void);
