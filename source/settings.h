// Miner's Haven 3D beta - Settings screen (from the title menu and the START
// pause menu; the same screen in both places). Saved for every slot in
// sdmc:/3ds/MinersHaven3D/settings.cfg.
//
// Use:
//   settingsInit()                      once at startup (loads the file)
//   settingsOpen()                      show the screen
//   settingsActive()                    true while it's showing
//   settingsInput(kDown, kHeld, touch, sfx)   every frame while active (B closes + saves)
//   settingsDrawTop() / settingsDrawBottom()  400x240 / 320x240, after C2D_SceneBegin
#ifndef SETTINGS_H
#define SETTINGS_H
#include <3ds.h>
#include <stdbool.h>

typedef struct {
    bool showControls;      // the "A: Mine ..." hint line at the bottom of the top screen
    bool showNames;         // building names floating over the town
    bool showPops;          // "+1 Coal" when a block breaks
    bool crosshair;
    int  crossColor;        // which crosshair color: 0 .. NUM_CROSS_COLORS - 1 (0 = Classic, white that turns gold on a block)
    bool shake;             // screen shake on crits and boss hits
    bool invertY;           // look up/down reversed
    int  lookSpeed;         // 1 .. 5 (3 = normal)
    int  depthPct;          // 3D slider strength: 50 .. 150 %
    int  musicVol;          // 0 .. 10
    int  sfxVol;            // 0 .. 10
    bool showFps;           // debug builds only: performance meter on the top screen (FPS, CPU + GPU time per frame)
    bool thirdPerson;       // camera view: true = 3rd person (behind you), false = 1st person
    int  detail;            // graphics detail: 0 Low (Old 3DS), 1 Medium, 2 High (cave3d.h C3_DETAIL_*);
                            // a new settings file starts on High on a New 3DS, Low on an Old 3DS
    bool headBob;           // 1st person: the view and your tool sway as you walk
    int  bright;            // brightness of both screens: 50 .. 150 % (100 = as drawn)
    bool introSeen;         // the opening intro played to its end once: from now on a button skips it (not a setting: Defaults leaves it)
    int  color;             // color saturation: 0 (black and white) .. 200 % (100 = as drawn)
} Settings;                 // (your own buttons are in controls.h, saved in the same file)

extern Settings gSettings;
#define NUM_CROSS_COLORS 10

void settingsInit(void);
void settingsSave(void);
void settingsOpen(void);
bool settingsActive(void);
void settingsInput(u32 kDown, u32 kHeld, touchPosition t, void (*sfx)(int));
void settingsDrawTop(void);
void settingsDrawBottom(void);
void settingsDrawCrosshair(float x, float y, float scale, bool onBlock);   // in the player's color; the cave uses scale 1

#endif
