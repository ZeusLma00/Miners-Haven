// The Fungal World's background mushrooms come in these cap colors (chase, V1.8.2),
// shared by the voxel ones round town (deco3d.c) and the painted ones on the
// skyline and in the sky (scenery.c). To add a color, add a row and raise SHROOM_CAPS.
#pragma once

#define SHROOM_CAPS 5
typedef struct {
    unsigned char cap[3], lit[3], gill[3];   // the cap, its sunny side, the shade under it
    unsigned char spotNight[3];              // how its spots glow at night
} ShroomCap;

static const ShroomCap SHROOM_CAP[SHROOM_CAPS] = {
    { { 196,  66, 150 }, { 236, 112, 192 }, { 110,  36,  84 }, { 255, 236, 250 } },   // magenta (the original)
    { {  44, 158, 178 }, {  96, 214, 222 }, {  22,  84, 104 }, { 190, 255, 250 } },   // teal
    { { 226, 128,  48 }, { 252, 178,  88 }, { 134,  66,  28 }, { 255, 232, 180 } },   // orange
    { { 116,  86, 208 }, { 164, 138, 246 }, {  58,  42, 122 }, { 222, 212, 255 } },   // violet
    { { 206,  54,  58 }, { 244, 104,  92 }, { 112,  26,  36 }, { 255, 220, 206 } },   // red
};
