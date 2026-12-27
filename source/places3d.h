// Physical places in the 3D town (chase's Dec 6 playtest, points 3, 7, 9):
//  - the Stats Board and Quest Board show their writing on the boards (boards3d.c paints it)
//  - the Shop is a room you walk into (ROOM_SHOP) with Barnaby the shopkeeper behind the counter
//  - the Wardrobe: a dressing corner with a coat stand, cabinet and mirror (where the Co-op Camp was)
//  - the Pet Corner behind the Shop: Willow sits on a crate selling pets, the pets play in a pen
// Plain C, no 3DS headers (the PC preview builds it too).
#pragma once
#include <stdbool.h>
#include "cave3d.h"

enum { NPC_BARNABY, NPC_WILLOW, NPC_OPAL, NPC_ALCH, NUM_NPCS };       // Opal runs the Gem Cutter, Fizzwick the Alchemist (bldg3d.c)

// ---- hooks called by cave3d.c ----
bool  places3dTownSolid(const C3State* s, float x, float z);   // Wardrobe + Pet Corner collision
bool  places3dCamSolid(float x, float y, float z);             // the third-person camera stays out of the Wardrobe's curtain and roof
void places3dWardrobeStand(float* x, float* z);       // where you stand to try on looks (feet)
int   places3dTownSpot(const C3State* s, int best, float bestD2);  // a nearer SPOT_WARDROBE / SPOT_PETS wins
int   places3dRoomSpot(const C3State* s);                       // in the Shop: SPOT_SHOPKEEP / SPOT_SHOPDOOR
void  places3dSpotLabel(int spot, float out[3]);
const char* places3dSpotName(int spot);
void  places3dBuildTown(const C3State* s);                      // board writing, Wardrobe, Pet Corner
bool  places3dKeepClear(float x, float z);                      // no bushes here
bool  places3dWagonSolid(bool merchantHere, float x, float z);   // the merchant's wagon (or the empty camp)

// ---- called by main.c ----
void  places3dInit(void);                     // registers the Shop room
void  places3dEnterShop(void);                // inside, just past the door, facing the counter
bool places3dShopReady(void);          // the Shop you walked into has been built (keep the screen black until then)
void  places3dLeaveShop(void);                // back in the plaza, in front of the Shop door
void  places3dTick(const C3State* s);         // NPCs turn to you, wave, pets play (every frame)
void  places3dSetTalking(int npc, bool talking);
// Shop: pickRgb[0] = the tool you hold (on the counter), pickRgb[1..numPicks-1] = this world's set on
// the wall rack; bit i of ownedMask = pickRgb[i] is forged (in color). drills: the set is drills.
void  places3dSetShopInfo(int numPicks, const unsigned char (*pickRgb)[3], int ownedMask, bool drills);
// ...and which tools those are (main.c PICKS ids): the rack shows firstTool.. as their real 3D models,
// heldTool lies on the counter (-1 = none)
void  places3dSetShopTools(int firstTool, int heldTool);
// Standing at the tool rack (SPOT_TOOLWALL): which of its tools (0 = the set's first) you're in front of
int   places3dRackSlot(void);
// A speech bubble over an NPC's head: false if they're quiet. pos = world point above the head.
bool  places3dBubble(int npc, float pos[3], const char** text, int* age);
void  places3dSay(int npc, const char* text);  // pop a bubble now
// A pet bought at the Pet Corner walks out of the pen (gate opens) and over to you (chase #26).
// actors3d.c: state 1 = still walking (don't show it as a follower yet), 2 = it reached you:
// take it over from (x, y, z, yaw) and call places3dAdoptDone(). 0 = nothing going on for that pet.
void  places3dAdoptPet(int pet);
void  places3dSetWorld(int world);               // 0..4: whose Shop (keeper, name) the town shows
void  places3dSetPenPets(int firstPet, int n);   // the pen holds this world's pets (main.c PETS[] ids first..first+n-1)
int   places3dAdoptState(int pet, float* x, float* y, float* z, float* yaw);
void  places3dAdoptDone(void);
// The NPC's 8 x 8 face (dialogue portrait): rows of palette letters, palette lookup
const char* const* places3dFace(int npc);
bool  places3dFaceColor(int npc, char c, unsigned char rgb[3]);
const char* places3dNpcName(int npc);

void places3dBuildTownPart(const C3State* s, int part);   // 1 = static (Wardrobe), 2 = moving/dynamic part, 0 = all
