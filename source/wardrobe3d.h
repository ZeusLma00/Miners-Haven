// The 3D beta's Wardrobe art: the miner's voxel model in every character,
// hat, outfit and pickaxe (crafted tiers + skins). Builds one look into a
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
// pickaxe of that tier (main.c PICKS: 0 Wooden .. 6 Eternium), 1..8 = a
// Wardrobe pickaxe skin (LOOK_PICKS: Golden .. Prism, Fishbone, Skeleton Key, Couture), 0 = Wooden.
// Inside, every pickaxe is a MODEL: 0..6 the crafted tiers, W3_SKIN0 + n skin n.
#define W3_NUM_CHARS   7
#define W3_NUM_HATS   14
#define W3_NUM_OUTFITS 13
#define W3_PICK_TIERS  7
#define W3_SKIN0       (W3_PICK_TIERS - 1)    // skin n (1..11) = model W3_SKIN0 + n
#define W3_NUM_PICKS   (W3_PICK_TIERS + 11)
#define W3_PICK_PRISM  (W3_SKIN0 + 8)          // skins 9..11 (V1.4.0) come after it

enum { MP_TORSO, MP_HEAD, MP_HAT, MP_ARM_L, MP_ARM_R, MP_PICK, MP_LEG_L, MP_LEG_R, MP_BACK, NUM_MP };
typedef struct { int q0, q1; float pv[3]; } W3Part;     // quads [q0, q1) of the mesh, pivot in model voxels

enum { W3_BACK_NONE, W3_BACK_CAPE, W3_BACK_TAIL, W3_BACK_SCARF };

#define W3_PAL 72
typedef struct {
    W3Part part[NUM_MP];
    VoxCol pal[W3_PAL];
    float  hipY;            // the hips (legs' pivot height, upper body bends here)
    float  height;          // top of the head
    int    back;            // W3_BACK_*: how MP_BACK moves
    bool   hatFloats;       // the Halo bobs over the head
    int    prismKeys[3];    // palette keys the Prism pick cycles through (0 = unused)
} W3Model;

// Builds look into m (appends quads; m->cap must be big enough, see W3_MAX_QUADS).
// Returns false when it ran out of room.
#define W3_MAX_QUADS 2600
bool wardrobe3dBuild(VoxMesh* m, W3Model* out, const int look[4]);
int  wardrobe3dPickModel(int pickCode);      // look[3] -> pickaxe model (-1 = none)
