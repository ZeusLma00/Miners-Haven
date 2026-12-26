// The Mine Cart in the 3D world. It's how everyone travels between town and the
// dig (there are no teleports), so it's always there to ride, and it rolls
// faster every 25 floors. The Shop's Mine Cart upgrade makes it auto-sell.
// One little voxel cart on a
// rail track down the right-hand side of the tunnel, like the 2D depth view.
// It stays where the last ride ended (chase, Dec 26): in town just outside the
// cave mouth, or on the rails at the floor you're digging, where it fills up as
// your backpack does. Every time a backpack is auto-sold it rolls up to town
// loaded (from town it fetches the load first), tips the ore out just outside
// the cave mouth (coins sparkle) and goes back to where it was parked
// (the sale itself is main.c cartTick, as in 2D).
// X on the rails rides it (it rolls over to you first).
//
// Co-op: there is still only ONE cart (chase's rule). It makes the
// trip whenever ANY player with the upgrade has their
// backpack gets auto-sold. Only one player rides it at a time.
// Plain C, no 3DS headers (vox3d.c draws it into TEX_MISC).
#pragma once
#include <stdbool.h>
#include "cave3d.h"

#define CART3D_X        1.25f     // middle of the rails (the right-hand side of the tunnel)
#define CART3D_TOWN_Z   3.0f      // where the cart stops in town, just outside the cave mouth
#define CART3D_RAIL_END 4.0f      // the rails end here in town (buffer stop)

float cart3dTopSpeed(const C3State* s);                      // blocks a frame: faster every 25 floors
float cart3dHomeZ(const C3State* s);                         // its spot at the dig: on the rails in front of the face
float cart3dParkZ(const C3State* s);                         // where it stands now when nobody uses it: at the dig or in town
bool  cart3dInTown(void);                                    // ... in town? (saved)
void  cart3dPark(bool inTown);                               // a save was loaded: put it there
unsigned char cart3dSpot(bool host);                         // co-op status message: where it's parked + how new that is
void  cart3dHeard(unsigned char spot);                       // a teammate's: taken over when it's newer
void  cart3dTick(const C3State* s);                          // once a frame (c3Tick)
void  cart3dBuild(const C3State* s, const C3Camera* cam);   // per frame (c3Build): the cart + coin sparkles
int   cart3dRideSecs(const C3State* s);                      // town <-> the dig, in seconds
bool  cart3dAboard(void);                                    // your ride: the cart has reached you
bool  cart3dHit(const C3State* s, float x, float z, float r);  // the cart's box (solid to walk into), r = walker half size
float cart3dZ(void);                                         // where the cart is on its rails now
float cart3dLift(int who);                                   // how high a rider stands in it (0 = you, 1 = partner)
void  cart3dSwap(void);                                      // the opening intro has a cart of its own: put it in the real one's place, or back
void  cart3dReset(void);                                     // waiting empty at the dig again (before and after the opening intro)
extern float cart3dIntroLoad;                               // the opening intro: it's ridden with this much ore in it (0..1)
