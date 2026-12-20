// The 3D beta's pets as detailed voxel models (1 voxel = 1/28 block, the
// same detail as the Wardrobe miners in wardrobe3d.c): real faces, fur /
// stone / scale shading, wings with finger bones, crystal tails. Each pet
// is built once into a high-detail mesh plus a half-resolution copy that is
// drawn when the pet is far from the camera (keeps the frame rate up when
// several pets are on screen, e.g. Willow's pen).
//
// Pets are rows of a table (PetDef in pets3d.c): a builder, an animator and a
// few numbers. Adding a pet (e.g. the planned per-world pets) = one builder,
// one animator and one row, in the same order as main.c PETS[].
// Plain C (vox3d.h), no 3DS headers.
#pragma once
#include <stdbool.h>

#define PETS3D_N 15         // = main.c NUM_PETS, 3 per world: Haven Mole/Bat/Rock Golem, Crimson Baby Dragon/
                            // Magma Crab/Cinder Imp, Frost Crystal Fox/Yeti Cub/Snow Owl, Fungal Shroomling/
                            // Spore Toad/Glow Moth, Celestial Moon Rabbit/Star Whale/Astral Phoenix

bool  pets3dFlies(int pet);        // hovers instead of walking
float pets3dHover(int pet);        // flying pets: how high above your feet they follow
float pets3dSpeed(int pet);        // walk / fly speed, blocks per frame
float pets3dHalf(int pet);         // body half-width for collisions, blocks
float pets3dReach(int pet);        // how far the model reaches in front of its middle while it works (snout,
                                   // claws, half its lunge), blocks: it stands this far from the block's face
// walk = distance moved (0 = idle), strike = frames left of an attack (0 = none, starts at 14).
// Call voxFrame(camEye) first. Far from camEye the low-detail mesh is drawn.
// V1.7 Hermes idea 9: acc = worn accessory (ACC_* below, ACC_NONE draws nothing); trick >= 0 plays a
// one-shot idle trick for trickT frames left of TRICK_LEN (see actors3d.c). Generic transforms only —
// every pet's anim() is untouched. Co-op: partner pets always draw with ACC_NONE/TRICK_-1.
enum { ACC_NONE = 0, ACC_BANDANA, ACC_CROWN, ACC_PARTY, ACC_WORLDHAT, ACC_N };
enum { TRICK_HOPSPIN = 0, TRICK_BOW, TRICK_HEADSHAKE, TRICK_BACKFLIP, TRICK_N };
#define TRICK_LEN 45            // frames a trick takes; actors3d.c counts down from here

void  pets3dDraw(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                int acc, int trick, int trickT, const float light[3], const float camEye[3]);
int   pets3dQuads(int pet, bool lowDetail);   // quads built (previews / budgets)
