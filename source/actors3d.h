// The people and pets of the 3D beta, as real 3D voxel models built from
// the 2D art's palettes: the miner in your Wardrobe look (head, body, arms,
// legs, hat, a pickaxe held in the right hand), the co-op partner in theirs,
// and the five pets. Walk cycles, pickaxe swings, wing flaps, tail sways.
// Pets go to the block they are mining and work it there; with nothing to
// mine they trot / fly after you. Plain C (vox3d.c draws into TEX_MISC).
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// ---- from cave3d.c / main.c ----
void actors3dSetLook(const int look[4], const int partnerLook[4]);   // Wardrobe looks (cheap: rebuilds on change)
void actors3dBuild(const C3State* s, const C3Camera* cam);           // per frame, from c3Build: you, the partner, the pets
void actors3dTickSparks(void);                                       // moves + draws the sparks (done by actors3dBuild; previews)

// Pets (main.c petTickOne). slot 0 = first pet, 1 = second.
// Pick: a block the pet can reach in 3D (false when the 3D world isn't running: use randomBlock).
bool actors3dPetPick(int slot, int* cx, int* cy);
// Ready: tells the 3D pet its block; true once it is standing at it (fallback2d when the 3D world isn't running).
bool actors3dPetReady(int slot, int cx, int cy, bool fallback2d);
void actors3dPetHit(int slot);                                       // the pet just struck its block (attack animation)
// Call: the pet drops what it's doing and hurries back to you (pops over if it's far)
void actors3dPetCall(int slot);
// "Do a trick!": pet slot does TRICK_* (pets3d.h) as soon as it stands still. False = it isn't out.
bool actors3dPetTrick(int slot, int trick);
int  actors3dPetTrickNow(int slot);            // the trick it's doing or about to do, -1 = none
bool actors3dPetFlies(int pet);                                      // Bat, Baby Dragon: hover instead of walking

// ---- for other 3D code (rooms, NPCs) ----
typedef struct {
    float x, y, z, yaw;        // feet, world units; yaw 0 faces -z (same as c3p.yaw)
    float walk;                // distance walked (drives the leg cycle; keep adding while moving)
    float stride;              // 0 = standing still .. 1 = full walk cycle (ease it, so legs settle when stopping)
    bool  air;                 // jumping / falling pose
    float swing;               // 0 = idle, 0..1 = swing progress (pickaxes land at 0.36, drill pushes peak at 0.55)
    float swingFrom;           // the swing that this one cut short (its progress then; 0 = none): eases out of it
    float busy;                // 0..1: mining right now (eased). Drills hold up, thrust and spin their bit with it
    int   look[4];             // character, hat, outfit, pickaxe code (wardrobe3d.h: -1 = empty hands, e.g. NPCs; -(2+tier) = crafted)
    float light[3];            // lighting multiplier (c3LightAt, or 1,1,1 for full light)
    float headPitch;           // radians, + looks up
    int   frame;               // for idle breathing / prism colors
    bool  fishing;             // holding a fishing rod: no pickaxe, both hands reach to the rod's grip
                               // (fish3d_types.h F3_HAND_*; fish3d.c draws the rod itself)
    float flip;                // a somersault: radians round the middle (the opening intro)
    float spin;                // drills: the bit's angle (radians; actors3d keeps it turning for you and teammates)
} Miner3dPose;
void actors3dDrawMiner(const Miner3dPose* p, const float camEye[3]);
// First-person view: just the right arm + pickaxe of p->look, held in the corner of a camera at eye/yaw/pitch
void actors3dDrawArm(const Miner3dPose* p, const float eye[3], float yaw, float pitch, float bob);
// pet = PETS[] index (0 Mole, 1 Bat, 2 Rock Golem, 3 Baby Dragon, 4 Crystal Fox).
// walk = distance moved (0 = idle), strike = frames left of an attack animation (0 = none, start at 14).
void actors3dDrawPet(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                     int acc, int trick, int trickT, const float light[3], const float camEye[3]);
