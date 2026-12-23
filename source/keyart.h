// The five world keys, one voxel model each, used for everything that shows a key:
// the trophy on the Trophy Walk is the model itself (trophy3d.c), and the pictures in
// the menus are the same model lying on its side, painted once into a small texture.
//   Haven      a gold miner's key: rope-edged ring, crossed pickaxes over a lump of amber
//   Crimson    black iron with lava running round the shaft: a horned skull holding a ruby
//   Frost      one piece of ice: a feathered snowflake, a crystal collar, icicle teeth
//   Fungal     a living root under a glowing cap, a spore light in the bow, shelf mushroom teeth
//   Celestial  night-blue enamel and gold: a star in a crescent moon, a planet circling it
// Plain C, no 3DS headers in the model part.
#pragma once
#include <stdbool.h>
#include "vox3d.h"

#define NUM_KEYART 5
#define KA_W 26                 // model grid: x across (teeth toward 25), y the tip .. the top of the bow, z 0 = the front
#define KA_H 48
#define KA_D 14
#define KA_Y0 4                 // the tip's height: below it there's room for a stand
#define KA_PAL 24               // palette entries (index 0 = empty)

// Paints the model into vox3d's scratch grid (then voxMesh it) and returns its palette. in3D: to stand in
// the world, where the light does part of the shading
const VoxCol* keyArtBuild(int world, bool in3D);

// The pictures, bow to the left, with a dark outline. Each size is painted for itself, so draw them 1:1.
enum { KEYPIC_HERO, KEYPIC_LARGE, KEYPIC_MED, KEYPIC_SMALL, KEYPIC_TINY, NUM_KEYPICS };
#define KEYPIC_HERO_W 90
#define KEYPIC_HERO_H 54
#define KEYPIC_LARGE_W 68
#define KEYPIC_LARGE_H 41
void keyArtInit(void);                     // once, after C2D_Prepare()
void keyArtExit(void);
void drawKeyPic(int world, int size, float x, float y, bool dim);      // x, y = top left. dim = not yours (yet)
void keyPicSize(int size, int* w, int* h);
// PC preview + keyart.c: the whole sheet, RGBA, row 0 = top
#define KEYART_TEX 256
const unsigned char* keyArtPixels(void);
