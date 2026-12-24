// Lag log (debug builds only; Settings > Debug). Remembers what every frame of the last
// seconds was spent on, all the time, so a log saved after the lag began still shows the
// lag and what came before it. Logs are text files in sdmc:/3ds/MinersHaven3D/lag-logs/.
//
// In the drawing code:
//   int was = lagPart(LAG_SKY); ...work...; lagPart(was);     time goes to one part at a time (main thread only)
//   lagMark(LAG_M_TOWN);        something that happens now and then and can make a frame long
//   lagQuads(LAG_Q_LIVE, n);    shapes sent to the GPU, in one draw call
// Without DEBUG_CHEATS (the .cia, the PC previews) all of it compiles to nothing.
#pragma once
#include <stdbool.h>

#ifndef DEBUG_CHEATS
#define DEBUG_CHEATS 0
#endif

enum {                      // what a frame's time goes to. Names: PART in laglog.c
    LAG_OTHER, LAG_GAME, LAG_MUSIC, LAG_WORLD,
    LAG_TOWNBAKE, LAG_PORTALS, LAG_BLDG, LAG_PLACES, LAG_DECO, LAG_GATE, LAG_EVENT, LAG_TROPHY,
    LAG_CAVE, LAG_MOTES, LAG_YOU, LAG_PETS, LAG_CART,
    LAG_UPLOAD, LAG_SKY, LAG_DRAW, LAG_HUD, LAG_BOTTOM, LAG_FINISH,
    LAG_WAIT,               // waiting for the screen / the GPU: not work
    LAG_PARTS
};
enum { LAG_M_WORLD = 1, LAG_M_TOWN = 2, LAG_M_MODELS = 4, LAG_M_BOARD = 8, LAG_M_SAVE = 16, LAG_M_FLOOR = 32, LAG_M_SHOP = 64, LAG_M_ORES = 128 };
enum { LAG_Q_LIVE, LAG_Q_BAKED, LAG_Q_MODELS, LAG_Q_ROOM, LAG_QS };

typedef struct {            // where you are: the end of every frame
    const char *world, *event;       // names that stay put (event NULL = none)
    float x, z, yaw;
    int   floor, menu, tab, detail, bright, color;
    bool  inCave, room, night, stereo, coop, thirdPerson;
} LagInfo;

#if DEBUG_CHEATS
extern bool lagAuto;                      // save a log by itself when the game stays slow (Settings, kept in settings.cfg)
void lagInit(void);
void lagExit(void);                       // waits for a log that's being written
void lagFrameStart(void);
void lagGpu(float ms);                    // right after C3D_FrameBegin: how long the GPU took for the frame before
void lagFrameEnd(const LagInfo* in);      // NULL: don't keep this frame (paused)
int  lagPart(int part);                   // returns the part that was running
void lagMark(int what);
void lagQuads(int kind, int quads);
bool lagSave(void);                       // write a log now. false: nothing recorded yet, or one is being written
const char* lagStatus(void);              // for Settings: "Save now", "Saving...", "lag-03.txt"
bool lagNews(char* out, int n);           // a log was finished since the last call: the message for the player
#else
static inline int  lagPart(int part) { (void)part; return 0; }
static inline void lagMark(int what) { (void)what; }
static inline void lagQuads(int kind, int quads) { (void)kind; (void)quads; }
#endif
