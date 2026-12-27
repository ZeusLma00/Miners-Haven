// The Rebirth Room in 3D (chase: "turn the Rebirth Room into a separate room
// and strictly follow the current 2D design"). A long purple stone hall:
// fluted pillars with star braziers and glowing rune bands, wall torches,
// purple banners, light shafts falling through an opening in the ceiling onto
// the rune circle with its three floating crystals, and the red carpet with
// gold diamonds running up the dais to the guide: a hooded, starlight-woven
// robe, glowing eyes, gold trim, a star orb hovering above. Plain C (no 3DS
// headers): the 3DS draws the batches with room3d_gpu.c, the PC preview with
// tools/room3d_preview.c.
//
// Room coordinates: x = across (-R3_HALF_W..R3_HALF_W), y = up, z = 0 at the
// door wall, the hall runs toward -z (R3_LEN long). The room sits at its own
// place in the 3D world (R3_ORIGIN_X/Z) so it never overlaps the town; every
// function here takes and returns WORLD coordinates.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "mesh3d.h"
#include "cave3d.h"

#define R3_ORIGIN_X  0.0f
#define R3_ORIGIN_Z  400.0f          // shop room is at z 300 (room plumbing in cave3d.c)
#define R3_HALF_W    6.0f
#define R3_LEN       26.0f
#define R3_HEIGHT    7.0f
#define R3_CIRCLE_Z  (-16.0f)        // the rune circle (room coordinates): where the rebirth blast goes up

enum { R3_SPOT_NONE, R3_SPOT_GUIDE, R3_SPOT_DOOR, R3_SPOT_ALTAR };   // ALTAR = the Star Altar (rebirth modifier shop, chase #50)
enum { R3_TALK_NONE, R3_TALK_ASK, R3_TALK_BROKE, R3_TALK_WAIT };

// main.c: what the guide is doing (R3_TALK_*) and the rebirth explosion timer (0 = none)
void  r3SetState(int talk, int rebirthFx);
void r3SetAltarEmblem(int mod);          // the modifier emblem (rebmods.c) floating over the Star Altar, -1 none
// Registers the room with cave3d.c (c3RegisterRoom(ROOM_REBIRTH, ...)); call once after c3Init
void  r3Register(void);

// Where you appear when you walk in: just inside the portal, facing the guide
void  r3StartPos(float* x, float* z, float* yaw);
// Collision (world coords): can the player's feet be here? (point test; add your own radius)
bool  r3Solid(float x, float z);
// Can the third-person camera be here?
bool  r3CamSolid(float x, float y, float z);
// Walked into the exit portal
bool  r3InPortal(float x, float z);
// The place you can use from here (R3_SPOT_*), and where to float its label
int   r3Spot(float x, float z);
void  r3SpotLabel(int spot, float out[3]);
// Per-vertex light in the room (torches, star braziers, the rune circle, the guide)
void  r3Light(float x, float y, float z, float shade, float out[3]);
void  r3Fog(float col[3], float* fogNear, float* fogFar);

// Builds this frame's geometry into the room's own batches (called by cave3d.c's c3Build
// through the registered room). The walls, floor, pillars and dais are built once and kept
// (r3StaticVersion changes when they're rebuilt).

// ---- the room's own art and batches ----
#define R3_ATLAS 256
void  r3TexBake(uint32_t* pix);      // R3_ATLAS x R3_ATLAS, 0xRRGGBBAA, row 0 = top
void  r3TileUV(int x, int y, int w, int h, float* u0, float* v0, float* u1, float* v1);
// STATIC + DYNAMIC: alpha-tested. SMOKE: see-through, back to front. GLOW: added on top. (Those two don't write depth.)
enum { R3B_STATIC, R3B_DYNAMIC, R3B_SMOKE, R3B_GLOW, R3B_NUM };
#define R3_CAP_STATIC  3800
#define R3_CAP_DYNAMIC 1700
#define R3_CAP_SMOKE   320
#define R3_CAP_GLOW    1180
Batch3* r3Batch(int which);          // positions in ROOM coordinates (world - R3_ORIGIN): out at z 400 the 3DS GPU's numbers are too coarse
// The rebirth blast lighting up the hall: the room's faces the fireball can reach, brightness in the
// vertex colors (pillars throw shadows), drawn once more on top, added, times the tint. NULL = no blast.
#define R3_CAP_LIGHT   2800
Batch3* r3BlastLight(void);
void  r3BlastTint(float out[3]);        // the fire's color right now (0..1; the GPU draws it 4 times as bright)
float r3BlastDim(void);                 // the room's own light meanwhile: the torches are out, your eyes are dazzled (1 = normal)
int   r3StaticVersion(void);

// Atlas tiles (pixels)
#define R3T_WALL_X     0
#define R3T_WALL_Y     0
#define R3T_FLOOR_X    64
#define R3T_FLOOR_Y    0
#define R3T_CARPET_X   128
#define R3T_CARPET_Y   0
#define R3T_FLUTE_X    160
#define R3T_FLUTE_Y    0
#define R3T_STONE_X    192
#define R3T_STONE_Y    0
#define R3T_DAIS_X     224
#define R3T_DAIS_Y     0
#define R3T_RUNES_X    192
#define R3T_RUNES_Y    32
#define R3T_SKY_X      224
#define R3T_SKY_Y      32
#define R3T_WHITE_X    192
#define R3T_WHITE_Y    48
#define R3T_STAR_X     208
#define R3T_STAR_Y     48
#define R3T_BANNER_X   0
#define R3T_BANNER_Y   64
#define R3T_DIAMOND_X  32
#define R3T_DIAMOND_Y  64
#define R3T_SHAFT_X    48
#define R3T_SHAFT_Y    64
#define R3T_PUFF_S     48                                    // the blast's fire and smoke puffs, 7 of them:
#define R3T_PUFF_X(i)  ((i) == 6 ? 64 : 96 + (i) % 3 * 48)   // 0-3 fire cooling down, 4-5 smoke, 6 thin haze
#define R3T_PUFF_Y(i)  ((i) == 6 ? 64 : 160 + (i) / 3 * 48)
#define R3T_SPARK_X    240
#define R3T_SPARK_Y    160
#define R3T_CIRCLE_X   128
#define R3T_CIRCLE_Y   64
#define R3T_CGLOW_X    192
#define R3T_CGLOW_Y    64
#define R3T_ROBE_X     128
#define R3T_ROBE_Y     128
#define R3T_HEM_X      160
#define R3T_HEM_Y      128
#define R3T_GLOW_X     192
#define R3T_GLOW_Y     128
#define R3T_MIST_X     0
#define R3T_MIST_Y     192
#define R3T_FLAMEO_X   0
#define R3T_FLAMEO_Y   160
#define R3T_FLAMEP_X   48
void r3Build(const C3State* s, const C3Camera* cam);
