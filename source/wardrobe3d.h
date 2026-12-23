// The 3D beta's Wardrobe art: the miner's voxel model in every character,
// hat, outfit and crafted tool. Builds one look into a
// VoxMesh split into body parts; actors3d.c caches the result and animates
// the parts. Plain C (vox3d.h), no 3DS headers.
//
// Scale: 1 voxel = 1/28 of a block (W3_PX). Model space: feet at y = 0,
// x = the model's right, -z = the way it faces.
#pragma once
#include <stdbool.h>
#include "vox3d.h"

#define W3_PX (1.0f / 28.0f)

// look[0..2] are the Wardrobe's character / hat / outfit indexes (main.c
// LOOK_CHARS, LOOK_HATS, LOOK_OUTFITS). look[3] is the pickaxe CODE that
// main.c and co-op send: -1 = empty hands (NPCs), -(2 + tier) = the crafted
// tool of that index (main.c PICKS: 0 Wooden .. 10 Everfrost pickaxes, 11 .. 17 the
// Fungal + Celestial drills), anything else = Wooden.
// Inside, every tool is a MODEL: 0..17, the same order.
#define W3_NUM_CHARS   7
#define W3_NUM_HATS   18    // = scenery.h NUM_HATS (14-17: the rebirth-world hats)
#define W3_NUM_OUTFITS 17    // = scenery.h NUM_OUTFITS (13-16: the rebirth-world outfits)
#define W3_PICK_TIERS  18                     // = main.c NUM_PICKS
#define W3_FIRST_DRILL 11                     // models 11..17 are drills (spinning bit, thrust animation)

enum { MP_TORSO, MP_HEAD, MP_HAT, MP_ARM_L, MP_ARM_R, MP_PICK, MP_LEG_L, MP_LEG_R, MP_BACK, MP_BIT, MP_ROTOR, MP_HFX0, MP_HFX1, NUM_MP };
// MP_BIT: a drill's bit (spins); MP_ROTOR: a drill's ring round the chuck (orbit ring, halo, gear, petals: turns),
// or the Eternium Pickaxe's floating ring (orbits the head)
// MP_HFX0 / 1: the hat's moving pieces (hats3d.h), W3Model.hatFx says how each one moves
typedef struct { int q0, q1; float pv[3]; } W3Part;     // quads [q0, q1) of the mesh, pivot in model voxels

enum { W3_BACK_NONE, W3_BACK_CAPE, W3_BACK_TAIL, W3_BACK_SCARF };

enum { W3_HFX_NONE,
       W3_HFX_SWAY,                 // a feather, bandana tails: streams back as you walk
       W3_HFX_WOBBLE,               // a pom-pom on its stalk
       W3_HFX_SWING,                // hangs from a line
       W3_HFX_EAR_L, W3_HFX_EAR_R,  // a twitch now and then
       W3_HFX_ORBIT,                // circles the hat
       W3_HFX_HALO,                 // turns slowly, floating up and down
       W3_HFX_FLAME,                // flickers
       W3_HFX_DRIP };               // falls, and falls again
typedef struct { unsigned char kind; } W3HatFx;

#define W3_PAL 72
typedef struct {
    W3Part part[NUM_MP];
    VoxCol pal[W3_PAL];
    float  hipY;            // the hips (legs' pivot height, upper body bends here)
    float  height;          // top of the head
    int    back;            // W3_BACK_*: how MP_BACK moves
    W3HatFx hatFx[2];       // the hat's moving pieces (MP_HFX0 / 1)
    bool   drill;           // the tool is a drill: MP_PICK = grip + motor, MP_BIT = the bit
    int    tool;            // the tool's model (wardrobe3dPickModel: 0..17; -1 = none)
    float  handY;           // the grip, relative to the MP_PICK / MP_BIT pivot (model voxels, y)
    float  headA[3], headB[3];  // pickaxes: the head's two tips, same space (swing trail, impact sparks)
    unsigned char trailRgb[3];  // the color of the tool's swing trail and impact sparks
    float  bitAxisY;        // drills: the bit's spin axis (runs along z), same space
    int    drillStyle;      // drills: W3_DS_* (which trimmings / particles), -1 = not a drill
    float  rotorZ;          // drills: where the rotor ring sits on the axis (z, same space)
    float  tip[3];          // drills: the bit's tip, same space (drilling sparks)
    float  emit[3];         // drills: where the style's particles come from (stacks, mushrooms, flower...)
    int    glowKey;         // drills: the palette key that pulses (KP(7)), 0 = none
    unsigned char glowRgb[3];   // its color at rest
} W3Model;
enum { W3_DS_MYCELITE, W3_DS_VENOM, W3_DS_BLOOM, W3_DS_ASTRAL, W3_DS_NEBULA, W3_DS_CELESTIUM, W3_DS_STARFORGE };

// Builds look into m (appends quads; m->cap must be big enough, see W3_MAX_QUADS).
// Returns false when it ran out of room.
#define W3_MAX_QUADS 6200    // heaviest look (Spore, Wizard Hat, Mycelium Mantle, Starforge Drill): 4677, 5808 with its far copy
bool wardrobe3dBuild(VoxMesh* m, W3Model* out, const int look[4]);
// The same figure at half the resolution for far away (about a fifth of the faces; its tool is left
// out: draw the full one), appended to m. The parts turn round the same points.
bool wardrobe3dBuildFar(VoxMesh* m, W3Part far[NUM_MP], const int look[4]);
int  wardrobe3dPickModel(int pickCode);      // look[3] -> pickaxe model (-1 = none)

// Shop icon of crafted tool t (0..17, PICKS order): its model seen from the side
// (head / bit pointing left), one pixel per voxel, RGBA (a = 0 empty).
// Rows = y from W3_ICON_Y1 down, columns = z from W3_ICON_Z0.
#define W3_ICON_W  40
#define W3_ICON_H  34
#define W3_ICON_Z0 (-30)
#define W3_ICON_Y1 19
bool wardrobe3dToolIcon(int tool, unsigned char out[W3_ICON_H][W3_ICON_W][4]);

// Tool model t on its own (0..17), exactly as it's held: appended to m
// in model voxels (1 unit = 1 voxel, the hand at 0,0,0, the head / bit toward -z), its palette
// in pal. Drills come whole (body + rotor + bit, not spinning). For the Shop's wall racks.
#define W3_TOOL_MAX_QUADS 1400
bool wardrobe3dToolMesh(int tool, VoxMesh* m, VoxCol pal[W3_PAL]);
