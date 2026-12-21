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
#include "vox3d.h"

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
// acc = what it wears (ACC_*); trick >= 0: a trick with trickT frames left of pets3dTrickLen(trick).
enum { ACC_NONE, ACC_BANDANA, ACC_BOWTIE, ACC_PARTY, ACC_SHADES, ACC_MINER, ACC_FLOWERS, ACC_CHAIN, ACC_EXPLORER, ACC_WIZARD, ACC_CROWN, ACC_HALO, ACC_N };   // saved: keep the order
enum { TRICK_SPIN, TRICK_BOW, TRICK_WIGGLE, TRICK_FLIP, TRICK_STAR, TRICK_N };   // STAR = the pet's own trick, each one different
int   pets3dTrickLen(int trick);   // frames
void  pets3dDraw(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                int acc, int trick, int trickT, const float light[3], const float camEye[3]);
// A gold statue of the pet, holding still (the Trophy Walk, trophy3d.c): its quads placed in the
// world (at most pets3dQuads(pet, lo) of them; returns how many) and its palette
int   pets3dStatueBake(int pet, bool lo, float x, float y, float z, float yaw, VoxWQ* out);
void  pets3dStatuePal(int pet, VoxCol* pal, int n);
int   pets3dQuads(int pet, bool lowDetail);   // quads built (previews / budgets)
