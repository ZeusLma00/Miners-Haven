// Scenery: pixel-art backgrounds, buildings, the player sprite and the
// day/night cycle. Everything is drawn with plain citro2d rectangles, so
// no image files or extra build steps are needed.
#pragma once

#ifdef SCENERY_PREVIEW
#include "preview_shim.h"      // tools/scenery_preview.c renders this on a PC
#else
#include <3ds.h>
#include <citro2d.h>
#endif
#include <stdbool.h>

// ---- Day / night ----
// One full day is DAY_CYCLE_SECS long: half day, half night, with a
// gradual sunset and sunrise around each switch. It runs on the 3DS clock,
// so it keeps going while the game is closed.
#define DAY_CYCLE_SECS   1200     // 20 minutes: 10 min day, then 10 min night
#define DAY_FADE_SECS    150      // sunset/sunrise lasts this long on each side of the switch

void  sceneryUpdate(void);             // call once per frame
void  sceneryAddTime(int secs);        // debug: fast-forward the clock
float sceneryDaylight(void);           // 1.0 = full day, 0.0 = full night
float sceneryWarmth(void);             // 0..1, strongest right at sunset / sunrise
bool  sceneryIsNight(void);
int   scenerySecsToSwitch(void);       // seconds until the next sunset/sunrise
int   sceneryDayNumber(void);          // counts up by 1 every full day/night cycle (night N belongs to day N)
void  sceneryAmbient(int* r, int* g, int* b);   // current outdoor light, 256 = full (for art in other files)

// ---- Outside (top screen town) ----
void scenerySetWorld(int world);
// For the 3D view: the same sky / sun / palette the 2D town uses
void scenerySkyColor(float v, int* r, int* g, int* b);           // v: 0 = top of the sky, 1 = horizon
void sceneryCelestial(float* sunP, float* moonP, int* world);    // sun / moon path 0..1 (outside = below the horizon)
typedef struct {
    u8 grass[3], grassTop[3], tuft[3], soil1[3], soil2[3], soil3[3], pebble[3];
    u8 mtn[3], mtnShade[3], cap[3], hill[3], hillLit[3], leaf[3], trunk[3], cloud[3], fly[3];
    u8 flower[4][3];
    int weather;            // 0 none, 1 embers, 2 snow, 3 spores, 4 stardust
    bool stars;             // Celestial: stars even by day
} SceneryColors;
void sceneryWorldColors(SceneryColors* c);                        // the current world's (scenerySetWorld)                  // 0 Haven, 1 Crimson, 2 Frost, 3 Fungal, 4 Celestial (= curCave)
void drawOutsideBack(int frame);                   // sky, sun/moon, stars, mountains, trees, ground
void drawOutsideFront(int frame);                  // lamps, fireflies (in front of the buildings)
void drawOutsideParticles(int frame);              // just the world weather + fireflies (no lamps)
void drawSellerStall(float x0);
void drawShopHouse(float x0);
void drawAlchemistHut(float x0, int frame);
void drawCavePortal(float x0, int frame);
void drawRebirthTemple(float x0, int frame);
void drawPlayerSprite(float x, float feetY, int frame);

// ---- Miner looks (Wardrobe) ----
// Art lives in scenery.c; names and unlocks are in main.c (same order).
#define NUM_CHARACTERS  7       // Max, Ruby, Brokk, Yuki, Spore, Bolt, Nova
#define NUM_HATS       18       // Miner Helmet, No Hat, Cowboy, Beanie, Viking, Wizard, Fox Ears, Top Hat, Crown, Halo, Drip Cap,
                                // Bucket Hat, Pith Helmet, Team Bandana (V1.4.0), Ember Visor, Frost Crown, Spore Cap,
                                // Star Diadem (V1.7.0 rebirth worlds)
#define NUM_OUTFITS    17       // Classic, Ranger, Fisher, Diamond, Ninja, Dragon, Speedrunner, Golden, Royal, Starweave,
                                // Drip Tracksuit, Keybearer Armor, Trader's Vest (V1.4.0), Emberforge Plate, Glacier Parka,
                                // Mycelium Mantle, Star Voyager Suit (V1.7.0 rebirth worlds)
void scenerySetLook(int character, int hat, int outfit);   // what the miner wears everywhere
void drawMinerPreview(float x, float feetY, int scale, int frame, int character, int hat, int outfit);

// ---- Mine (bottom screen) ----
// Theme changes with the cave and how deep you are.
enum { THEME_TOPSOIL, THEME_STONE, THEME_CRYSTAL, THEME_MAGMA, THEME_CRIMSON, THEME_VOID,
       THEME_FROST, THEME_FUNGAL, THEME_CELESTIAL, NUM_THEMES };   // last 3: Rebirth Caves 2-4
int  mineTheme(int cave, int floor);
void drawMineSides(int theme, int fieldX, int fieldW, int frame);
u32  mineEmptyColor(int theme);                     // back wall behind mined-out cells
void drawMineFrame(int theme, int fieldX, int fieldW);

// ---- Rebirth Room ----
void drawRebirthRoomBackdrop(int frame);            // banners, light shafts, carpet, mist (part of drawRebirthRoomTop)
void drawRebirthRoomTop(int frame);                 // whole top screen room: wall, floor, pillars, torches, rune circle
void drawRebirthRoomBottom(int frame);              // bottom screen: floor, walls, torches, dais, carpet, the guide
void drawRoomPlayer(float x, float y, int frame);   // the miner on the room's bottom screen (x, y = center)
// The 3D Rebirth Room as a top-down map (bottom screen, 3D beta). Room coords
// (x across, z = 0 at the door, -26 at the back) map to the screen as
// x = RMAP_CX + x * RMAP_S, y = RMAP_DOOR_Y + z * RMAP_S.
#define RMAP_S      9.0f
#define RMAP_CX     160.0f
#define RMAP_DOOR_Y 236.0f
void drawRebirthRoomMap3d(int frame);
void drawRoomMate(int slot, float x, float y, float yaw, int frame, const int look[4]);   // a teammate's Wardrobe sprite (x, y = center)

// ---- Pets ----
// 16 x 14 pixel sprites; pet ids match PETS[] in main.c
#define PET_SPRITE_W     16
#define PET_SPRITE_H     14
#define NUM_PET_SPRITES  15
// anim: 0/1 animation frame. lit: true = shaded by day/night (town)
void drawPetSprite(int pet, float cx, float cy, int anim, bool faceLeft, bool lit);

// ---- Hall of Fame (walk off the left edge of town) ----
// x ranges of what stands there (ground at y = 190)
#define HALL_PLOT_X0     14     // empty plot saved for a future building
#define HALL_PLOT_X1    124
#define HALL_BOARD_X0   140     // Stats Board
#define HALL_BOARD_X1   240
#define HALL_TROPHY_X0  256     // Trophy Hall
#define HALL_TROPHY_X1  376
void drawHallBack(int frame);                      // sky, mountains, garden wall, plaza
void drawHallFront(int frame);                     // lamps, fireflies
void drawEmptyPlot(float x0);
void drawQuestBoard(float x0, int frame, bool ready);   // stands on the plot (HALL_PLOT_X0)
void drawStatsBoard(float x0, int frame);
void drawTrophyHall(float x0, int frame, const bool* done, int n);

// ---- Depth view: the top screen follows you down while you mine ----
// A cross-section of the world: sky and headframe near the surface, then
// rock layers that change with each floor's theme. Your chamber is at
// the bottom of a shaft dug from the surface (16 px per floor).
#define DEPTH_FLOOR_PX    16
#define DEPTH_CART_TRIP   150     // frames: the mine cart rides up, unloads, comes back
#define DEPTH_BOSS_EVERY  25      // tick marks on the depth gauge (= BOSS_EVERY in main.c)
typedef struct {
    int   cave, floor;            // = curCave, floorNum
    int   minFloor, maxFloor;     // the world's floor range (depth gauge)
    float scroll;                 // floor the camera centers on (eases toward floor)
    bool  golden;                 // golden floor: the chamber glitters
    u8    goldRgb[3];             // ...in this ore's color
    bool  boss;                   // boss floor: a giant ore glows in the chamber
    u8    bossRgb[3];
    bool  mining;                 // pickaxe swings
    bool  hasCart, cartOn;        // Mine Cart upgrade: rails + cart (stop sign when off)
    int   cartTimer;              // frames into a cart trip (0 = parked)
    bool  (*oreColorAt)(int floor, unsigned pick, u8 rgb[3]);   // an ore found on that floor (false = none)
} DepthView;
void        drawDepthView(const DepthView* v, int frame);
float       depthFloorScreenY(const DepthView* v, int floor);   // screen y of that floor's ground
const char* depthLayerName(int cave, int floor);                // "Crystal Caverns", ...

// ---- 3D beta: the town's animated sky wrapped around the 3D camera ----
// yaw/pitch = camera angles (radians, yaw 0 looks toward -z), eyeDX = stereo
// shift for this eye in pixels (things at infinity), frame = animation clock.
void drawSky3D(float yaw, float pitch, float eyeDX, int frame);
// The Celestial World's galaxy (celsky.h) is drawn by the graphics chip: drawSky3D then only adds the town's
// events, and cave3d.c leaves out the old mountains. false = no room for it, or a preview without it: the old sky
extern bool celSkyOn;
u32  skyClearColor(void);      // clear the screen to this right before drawSky3D: it then leaves out all it can
void scenerySetTownEvent(int kind, float strength);   // 3D sky: 1 Gold Rush, 2 Meteor Shower (TOWNWX_*), fade 0..1
int  sceneryTownEvent(float* strength);               // -> that kind, 0 = none
