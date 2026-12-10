// The Mine Cart (Shop upgrade) in the 3D world: one little voxel cart on a
// rail track down the right-hand side of the tunnel, like the 2D depth view.
// It waits on the rails at the floor you're digging and fills up as your
// backpack does. Every time a backpack is auto-sold it rolls up to town
// loaded, tips the ore out just outside the cave mouth (coins sparkle) and
// rolls back down empty (the sale itself is main.c cartTick, as in 2D).
// X on the rails rides it (it rolls over to you first).
//
// Co-op: there is still only ONE cart (chase's rule). It's there when either
// player owns the Mine Cart, and it makes the trip whenever EITHER player's
// backpack gets auto-sold. Only one player rides it at a time.
// Plain C, no 3DS headers (vox3d.c draws it into TEX_MISC).
#pragma once
#include <stdbool.h>
#include "cave3d.h"

#define CART3D_X        1.25f     // middle of the rails (the right-hand side of the tunnel)
#define CART3D_TOWN_Z   3.0f      // where the cart stops in town, just outside the cave mouth
#define CART3D_RAIL_END 4.0f      // the rails end here in town (buffer stop)

bool  cart3dShown(const C3State* s);                         // you or your co-op partner own the Mine Cart
float cart3dHomeZ(const C3State* s);                         // where it waits: on the rails at the dig face
void  cart3dTick(const C3State* s);                          // once a frame (c3Tick)
void  cart3dBuild(const C3State* s, const C3Camera* cam);   // per frame (c3Build): the cart + coin sparkles
bool  cart3dAboard(void);
bool  cart3dHit(const C3State* s, float x, float z, float r);  // the cart's box (solid to walk into), r = walker half size
float cart3dZ(void);                                         // where the cart is on its rails now                                    // your ride: the cart has reached you
float cart3dLift(int who);                                   // how high a rider stands in it (0 = you, 1 = partner)
