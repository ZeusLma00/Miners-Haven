// The inside of every world's Shop (shops3d.h has the layout they share):
//   0 Haven     THE SHOP               Barnaby's general store: mine cart, barrels, checkers by the window
//   1 Crimson   THE EMBER FORGE        a smithy: basalt, iron, a roaring forge
//   2 Frost     FROSTBITE OUTFITTERS   a log cabin trading post: furs, a stove, ice
//   3 Fungal    SPORE & SPROUT         a mushroom grotto: a giant cap, a cauldron, jars
//   4 Celestial STARFALL EMPORIUM      an observatory: marble, stars, an orrery
// What stands still is built once with shopkit3d.h into a mesh3d MeshLayer (GPU memory); only
// flames, glows and drifting things are built each frame. Plain C, no 3DS headers.
#pragma once
#include "cave3d.h"

void shopRoomsInit(void);                 // while the game starts
void shopRoomEnter(void);                 // you walk in: the room is built over the next frames, if it isn't there yet...
bool shopRoomReady(void);                 // ...and now it's done (keep the screen black until then)
void shopRoomBuild(int world, const C3State* s);
void shopRoomLight(int world, const C3State* s, float x, float y, float z, float shade, float out[3]);
