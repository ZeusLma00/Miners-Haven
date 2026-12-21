// 3D fishing (3D beta): the types shared by the GPU side (fish3d.c), the
// geometry builder (fish3d_geom.c) and the PC preview tool. No 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Where the fishing spot is, filled by the 3D engine.
// World units: 1 = one block. +y up. forward = (-sin yaw, 0, -cos yaw).
typedef struct {
    float dockX, dockY, dockZ;  // where the miner stands (end of the dock, on the deck)
    float yaw;                  // facing out over the water
    float waterY;               // water surface height
    int   world;                // 0 Haven .. 4 Celestial (= curCave)
    float light[3];             // outdoor light 0..1 (day/night tint)
    int   frame;                // frame counter (animations step once per new frame)
    bool  crowded;              // co-op dock: teammates fish beside you (the camera stays higher, closer behind you)
} Fish3DView;

// What the fishing game is doing (main.c fills it: fishSync3D()).
enum { F3_READY, F3_WAIT, F3_BITE, F3_REEL, F3_DONE };   // same order as FS_* in main.c
typedef struct {
    bool    active;             // fishing (or the Fish Log opened from fishing)
    int     state;              // F3_*
    int     timer;              // frames left in WAIT / BITE
    float   castDist, castSide; // where the bobber landed: blocks out over the water, blocks to the right
    int     species;            // FISH[] index, -1 = nothing on the line
    uint8_t r, g, b;            // that fish's color (the same as its 2D icon)
    bool    drip, rare;         // a Drip fish (shades, gold chain, shimmering scales)
    float   fishPos, fishVel;   // reel bar: where the fish is (0..1) and which way it darts
    float   zonePos, zoneW;     // reel bar: the green zone
    float   progress;           // reel bar: catch progress 0..1
    int     landed, lost;       // go up by one each time a fish is landed / gets away
    bool    goldRod, dripRod;   // Master Angler gold rod / Drip Lord rainbow rod
    int     showSp;             // Fish Log: the species it's showing off over the river, -1 = none
    bool    showDrip, showDark; // ... its Drip version / still a silhouette (not caught yet)
} Fish3DState;

// Co-op: a teammate fishing from their own spot on the dock. Kept by teammate
// slot (0..F3_MAX_OTHERS-1, the same player for the whole game) so each one's
// bobber, splashes and catch leap animate on their own. s.active = false: not fishing.
#define F3_MAX_OTHERS 3
typedef struct {
    float x, y, z, yaw;         // where they stand (feet) and which way they face, like Fish3DView's dock
    Fish3DState s;              // their fishing game (synced over local wireless)
} F3Angler;

// Where the miner's hands hold the rod, in blocks from the feet: up, to the
// right and forward of the way they face. actors3d.c points both arms here
// (the fishing pose), fish3d_geom.c starts the rod here.
#define F3_HAND_UP     0.60f
#define F3_HAND_RIGHT  0.10f
#define F3_HAND_FWD    0.26f

typedef struct { float x, y, z, r, g, b, a; } F3Vtx;
typedef struct { int start, count; } F3Range;
typedef struct {
    F3Range underOpaque;        // under the water surface, solid (the hooked fish)
    F3Range underAlpha;         // under the water, see-through (fish shadows)
    F3Range overOpaque;         // above the water, solid (rod, line, bobber, the leaping fish)
    F3Range overAlpha;          // above the water, see-through (ripples, splashes, sparkles)
    int     total;
} F3Lists;

// Steps the animations (once per new v->frame) and writes all the fishing
// geometry into buf, in world space. camRight / camUp: the camera's axes
// (for the sparkles that face the camera). s = you (at v's dock spot);
// others = co-op teammates [F3_MAX_OTHERS] by slot, or NULL.
void f3Build(F3Vtx* buf, int cap, const Fish3DView* v, const Fish3DState* s, const F3Angler* others,
             const float camRight[3], const float camUp[3], F3Lists* out);

// Suggested camera while fishing: over the shoulder, follows the bobber,
// the hooked fish and the catch leap. Smoothed, steps once per new frame.
void f3Camera(const Fish3DView* v, const Fish3DState* s, float eye[3], float target[3]);
