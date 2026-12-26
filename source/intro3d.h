// The opening intro and the title's top screen, in the game's own 3D world (title.c keeps the clock
// and plays the sounds, main.c's title3d* load the world and draw it).
//
//   strike, strike, strike: the miner breaks into a pocket of gold
//   the ride: out of the mine on the loaded Mine Cart, daylight ahead
//   daylight: the cart stops dead at the rails' end, the miner flies off it and
//             lands on the plaza, and the solid gold logo comes down over the town
//
// Everything is the world the game draws anyway (cave3d.c builds it from the
// C3State this fills in): the save's own world, miner, tool and pet.
#pragma once
#include "cave3d.h"

// Frames at 60 fps. From I3_OUT on the title song plays (104 bpm: a beat is 34.615 frames),
// and what lands lands on it.
#define I3_BEAT    34.615f
enum {
    I3_HIT1 = 64, I3_CUT1 = 84, I3_HIT2 = 104, I3_CUT2 = 122, I3_HIT3 = 146,
    I3_RIDE = 206, I3_CHASE = 268, I3_OUT = 346,
    I3_STOP = 366, I3_LAND = 415,                    // beat 2 of the song
    I3_LETTERS = 450, I3_LETTER_GAP = 9,             // the first letter lands on beat 3
    I3_HAVEN = 519,                                  // beat 5: the second bar
    I3_3D = 554,                                     // beat 6
    I3_SHINE = 588, I3_DONE = 623                    // beat 7, beat 8: "Press A"
};
typedef struct { int world, floor, maxFloor, look[4], pet; bool night; } Intro3dWho;

void intro3dStart(const Intro3dWho* w, C3State* s);  // sets the stage; the caller fills in the outdoors (light, sky, weather)
void intro3dTick(C3State* s, int t);                 // once a frame, before the camera. It moves c3p: keep your own copy
void intro3dLook(const int look[4], int pet);        // whose miner (and pet, -1 = none) stands on the title
void intro3dCamera(const C3State* s, int t, C3Camera* cam);
void intro3dBuild(const C3State* s, int t, const C3Camera* cam);   // right after c3Build
void intro3dLogo(int t, const C3Camera* cam);        // instead of c3Build + intro3dBuild: just the logo, over another picture
void intro3dEnd(void);                               // the game takes the world over
float intro3dWhite(int t);                           // a flash over the whole screen, 0..1
float intro3dBlack(int t);                           // and black
float intro3dDepth(int t);                           // how much of the 3D slider to use: less for the close-ups in the mine
const char* intro3dGlyph(char c, int* cols);         // the logo's letters: 7 rows of cols, '1' = filled
