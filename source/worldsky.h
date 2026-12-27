// The sky, the horizon and the air of every world (V1.8.3), each in its own style: Haven's sunny clouds over green
// hills, Crimson's ash and volcanoes, Frost's ice peaks and northern lights, Fungal's glowing mushroom forest and the
// Celestial World's galaxy. The art is painted by tools/skyart*.py (skyart_*.c). This file is where everything stands
// and how it's lit; skythings.c is what moves up there and drifts through the air. All in plain C, so the PC previews
// show the same sky (tools/worldsky_sw.h). worldsky_gpu.c hands it to the 3DS graphics chip.
//
// Nearly all of it is uploaded once (on entering a world) and then moved by the graphics chip: only the clouds,
// flyers, comets and a few numbers are worked out each frame.
#pragma once
#include <stdbool.h>
#include "skyart.h"

#define SKY_WORLDS 5
enum { SKY_HAVEN, SKY_CRIMSON, SKY_FROST, SKY_FUNGAL, SKY_CELESTIAL };

// 24 bytes, all of them read by the shaders (a gap would freeze a real 3DS)
typedef struct { float p[3], uv[2]; unsigned char c[4]; } SkyVtx;

// ---- what never changes in a world (four corners a quad) ----
// SKY: round the camera, c[0] = where in the light that drifts over it, c[1] = how high (0 = the horizon, 255 = straight
// up), c[3] = how clear it is (0 = only the horizon's haze).
// STARS: round the camera, c = color, c[3] = where in its twinkling. Two halves, each with its own pace.
// SKY (after its first quads), each half of the STARS and RIDGE go round eastwards from the north, so what's behind you
// can be left out (worldSkyArc).
// RIDGE: in world coordinates, c[0] = where in its pulse (lava, lights), c[3] = how clear.
// DUST: p = where in its box (0..1), c = corner x, corner y (128 = the middle), a random number, color mix.
#define WSKY_AROUND  32
#define WSKY_ROWS    9
#define WSKY_Q_UNDER WSKY_AROUND          // under the horizon, all haze: the first SKY quads
#define WSKY_Q_SKY   (WSKY_Q_UNDER + WSKY_AROUND * WSKY_ROWS)
#define WSKY_Q_STARS 560
#define WSKY_Q_RIDGE SKYART_RIDGE_COLS
#define WSKY_Q_DUST  250
#define WSKY_Q_STILL (WSKY_Q_SKY + WSKY_Q_STARS + WSKY_Q_RIDGE + WSKY_Q_DUST)       // in this order
void worldSkyStill(int world, SkyVtx* out);          // room for WSKY_Q_STILL * 4
int  worldSkyStars(int world);                       // how many of the STARS quads it has (an even number)
int  worldSkyStarsTo(int half, int sector);          // how many of a half's stars come before this 1/WSKY_AROUND of the way round

// ---- every frame ----
#define WSKY_Q_MOVING 160               // planets, clouds, flyers, weather events: round the camera, colors already x the picture's

typedef struct {
    float turn;                         // the sky and stars have turned this far (radians, eastwards)
    float haze[3];                      // the horizon's color
    float cast[4];                      // the light of a weather event over all of it: r, g, b, how much
    float drift, driftBy;               // light drifting over the painting: where it is now (0..1), and how much it dims in between
    float star, twinkle, clock[2];      // brightness, how much of it comes and goes, and when (0..1), one per half
    float ridge[3];                     // the light on the mountains
    float pulse, pulseBy;               // their own lights (lava, windows, glowing mushrooms) come and go, like drift
    // the Celestial World's painting is the sky itself
    float sky[3];                       // its brightness
    float veil;                         // the haze over the whole of it (0..1)
    // the others' has clouds and night lights (SkyPic: see skyart.h), in front of this:
    float mid[3], top[3];               // the open sky, from the haze up
    float sun[3], glow[3];              // where the sun is, and its glow round there
    float lit[3], shade[3];             // clouds: light on their bright side, and how much of the open sky's color they have everywhere
    float light1[3], light2[3];         // the night lights (the northern lights, the Milky Way...)
    bool  sway;                         // light2 is brightest where light1 is weakest
} WorldSkyLook;
void worldSkyLook(int world, WorldSkyLook* out, int frame);
void worldSkyHaze(int world, float haze[3]);         // just the horizon's color: clear the screen to it

// Which of `cols` equal pieces of the round can be on screen: how many, the first one in *first (they go on past the end
// from 0). turn: as WorldSkyLook's. from: NULL = it's round the camera, else the eye (the RIDGE, round the town)
int  worldSkyArc(int cols, float yaw, float pitch, float turn, const float* from, int* first);

// What's in the air: three kinds, each a run of the DUST quads. The graphics chip wraps them round the camera, so a
// mote stays where it is in the world while you walk past it.
typedef struct {
    int   first, count;                 // quads of the DUST part
    float off[3], clock;                // where the box is on them now (0..1), and the time for their wobble
    float box[3], org[3];               // its size, and its corner from the camera
    float c1[3], c2[3];
    float size, wobble, floorZ;         // floorZ: none beyond this z from the camera (the cliff)
    float far2, near2;                  // 1 / distance^2 where they've faded out / where they're clear up close
    float blink;                        // how much of their light comes and goes
} SkyDust;
#define WSKY_DUSTS 3
int  worldSkyDust(int world, SkyDust out[WSKY_DUSTS], const float eye[3], float yaw, int frame, float keep);     // keep: how many of them (0..1)

// The art: calls row() for every row, top first, w pixels 0xRRGGBBAA. false = it couldn't be unpacked
bool worldSkyUnpack(int world, int pic, void (*row)(int y, const uint32_t* px, void* ctx), void* ctx);
const SkyArt* worldSkyArt(int world);

// Clouds, planets, flyers: -> quads, only those that can be in view
int  worldSkyMoving(int world, SkyVtx* out, const WorldSkyLook* look, const float eye[3], float yaw, int frame);

// ---- for skythings.c ----
#define SKY_FAR 150.0f                  // round the camera, far enough that both eyes see it in the same place
#define SKY_DEG (3.14159265f / 180.0f)
void     skyDir(float az, float el, float d[3]);                // az: 0 = north (the cave), 90 = east; el: up from the horizon
unsigned skyHash(unsigned n);
void     skyThingsDust(int world, SkyVtx* q);                   // the DUST part
float    worldSkyNight(void);                                   // 0 = day .. 1 = night up there
bool     worldSkyOrb(int which, float* az, float* el);          // where the sun (0) or the moon (1) is; false = it's down
// A picture out of the sprite sheet, facing you, its middle at d. (ax, ay) and (bx, by): how far half its width
// and half its height reach, in degrees sideways and up
void     skySprite(SkyVtx* q, const short rect[4], const float d[3], float ax, float ay, float bx, float by, const unsigned char c[4]);
static inline float sky01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static inline float skyEase(float a, float b, float v) { v = sky01((v - a) / (b - a)); return v * v * (3 - 2 * v); }
static inline float skyLoop(int frame, int frames) { return (float)(frame % frames) / frames; }
