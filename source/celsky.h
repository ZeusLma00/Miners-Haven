// The Celestial World's sky (V1.8.3): a deep purple galaxy all the way round you, crystal mountains on
// the horizon, planets, a black hole, comets, and stardust in the air. The art is painted by
// tools/celsky_gen.py (celsky_data.c). This file is what stands where and how it moves, in plain C, so
// the PC previews show the same sky (tools/celsky_sw.h). celsky_gpu.c hands it to the 3DS graphics chip.
//
// Nearly all of it is uploaded once and then moved by the graphics chip: only the planets, asteroids,
// comets and a few numbers are worked out each frame.
#pragma once
#include <stdbool.h>
#include "celsky_data.h"

#define CSKY_WORLD 4                    // the Celestial World

// 24 bytes, all of them read by the shaders (a gap would freeze a real 3DS)
typedef struct { float p[3], uv[2]; unsigned char c[4]; } CelVtx;

// ---- what never changes (four corners a quad) ----
// SKY: round the camera, c[0] = where in the light that drifts over it, c[3] = how clear it is (0 = only the
// horizon's haze).
// STARS: round the camera, c = color, c[3] = where in its twinkling. Two halves, each with its own pace.
// RIDGE: in world coordinates, c[3] = how clear.
// DUST: p = where in its box (0..1), c = corner x, corner y (128 = the middle), a random number, color mix.
#define CSKY_AROUND  32
#define CSKY_ROWS    9
#define CSKY_Q_SKY   (CSKY_AROUND * (CSKY_ROWS + 1))
#define CSKY_Q_STARS 560
#define CSKY_Q_RIDGE CSKY_RIDGE_COLS
#define CSKY_Q_DUST  420
#define CSKY_Q_STILL (CSKY_Q_SKY + CSKY_Q_STARS + CSKY_Q_RIDGE + CSKY_Q_DUST)       // in this order
void celSkyStill(CelVtx* out);          // room for CSKY_Q_STILL * 4

// ---- every frame ----
#define CSKY_Q_MOVING 160               // planets, asteroids, comets, weather events: round the camera, colors already x the picture's
int  celSkyMoving(CelVtx* out, float yaw, int frame);      // -> quads, only those that can be in view

typedef struct {
    float turn;                         // the sky and stars have turned this far (radians, eastwards)
    float sky[3];                       // the galaxy's brightness
    float haze[3];                      // the horizon's color
    float veil;                         // that color over the whole sky (0..1)
    float cast[4];                      // the light of a weather event over all of it: r, g, b, how much
    float drift, driftBy;               // light drifting through the clouds: where it is now (0..1), and how much it dims in between
    float star, twinkle, clock[2];      // brightness, how much of it comes and goes, and when (0..1), one per half
    float ridge[3];                     // the light on the mountains
} CelSkyLook;
void celSkyLook(CelSkyLook* out, int frame);

// Stardust: three kinds, each a run of the DUST quads. The graphics chip wraps them round the camera, so a
// mote stays where it is in the world while you walk past it.
typedef struct {
    int   first, count;                 // quads of the DUST part
    float off[3], clock;                // where the box is on them now (0..1), and the time for their wobble
    float box[3], org[3];               // its size, and its corner from the camera
    float c1[3], c2[3];
    float size, wobble, floorZ;         // floorZ: none beyond this z from the camera (the cliff)
    float far2, near2;                  // 1 / distance^2 where they've faded out / where they're clear up close
} CelDust;
#define CSKY_DUSTS 3
int  celSkyDust(CelDust out[CSKY_DUSTS], const float eye[3], int frame, float keep);     // keep: how many of them (0..1)

// The art: calls row() for every row, top first, w pixels 0xRRGGBBAA
void celSkyUnpack(int pic, void (*row)(int y, const uint32_t* px, void* ctx), void* ctx);
