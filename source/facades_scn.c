// Second copy of scenery.c that draws into the CPU facade buffer (see facades.h).
// Every public name gets a bk_ prefix so it doesn't clash with the real scenery.c,
// and the static helpers (drawMountains, drawTree, drawMinerLook...) are reachable.
#define SCENERY_PREVIEW 1
#define FAC_BAKE_COPY 1         // leaves out drawSky3D (the real scenery.c has it)
#define C2D_DrawRectSolid   facRect
#define osGetTime           facTime
#define sceneryAddTime      bk_sceneryAddTime
#define sceneryUpdate       bk_sceneryUpdate
#define sceneryDaylight     bk_sceneryDaylight
#define sceneryIsNight      bk_sceneryIsNight
#define sceneryAmbient      bk_sceneryAmbient
#define sceneryDayNumber    bk_sceneryDayNumber
#define scenerySecsToSwitch bk_scenerySecsToSwitch
#define scenerySetWorld     bk_scenerySetWorld
#define scenerySkyColor     bk_scenerySkyColor
#define sceneryCelestial    bk_sceneryCelestial
#define sceneryWorldColors  bk_sceneryWorldColors
#define drawOutsideBack     bk_drawOutsideBack
#define drawOutsideFront    bk_drawOutsideFront
#define drawOutsideParticles bk_drawOutsideParticles
#define drawSellerStall     bk_drawSellerStall
#define drawShopHouse       bk_drawShopHouse
#define drawAlchemistHut    bk_drawAlchemistHut
#define drawCavePortal      bk_drawCavePortal
#define drawRebirthTemple   bk_drawRebirthTemple
#define scenerySetLook      bk_scenerySetLook
#define drawPlayerSprite    bk_drawPlayerSprite
#define drawMinerPreview    bk_drawMinerPreview
#define drawPickSkinIcon    bk_drawPickSkinIcon
#define mineTheme           bk_mineTheme
#define mineEmptyColor      bk_mineEmptyColor
#define drawMineFrame       bk_drawMineFrame
#define drawMineSides       bk_drawMineSides
#define drawRebirthRoomBackdrop bk_drawRebirthRoomBackdrop
#define drawHallBack        bk_drawHallBack
#define drawHallFront       bk_drawHallFront
#define drawEmptyPlot       bk_drawEmptyPlot
#define drawStatsBoard      bk_drawStatsBoard
#define drawTrophyHall      bk_drawTrophyHall
#define drawPetSprite       bk_drawPetSprite
#define drawRebirthRoomTop  bk_drawRebirthRoomTop
#define drawRebirthRoomBottom bk_drawRebirthRoomBottom
#define drawRoomPlayer      bk_drawRoomPlayer
#define drawRebirthRoomMap3d bk_drawRebirthRoomMap3d
#define drawRoomMate        bk_drawRoomMate
#define drawQuestBoard      bk_drawQuestBoard
#define depthFloorScreenY   bk_depthFloorScreenY
#define drawDepthView       bk_drawDepthView
#define depthLayerName      bk_depthLayerName
#include "scenery.c"
#include "facades.h"

static const bool* facTrophies;
static int facNTrophies;
static int facLook[4], facPartner[4];

void facSetup(int world, const int look[4], const int partnerLook[4], const bool* trophies, int nTrophies) {
    for (int i = 0; i < 4; i++) { facLook[i] = look[i]; facPartner[i] = partnerLook[i]; }
    bk_sceneryUpdate();                 // facTime() is always noon: full daylight, no warm tint
    bk_scenerySetWorld(world);
    bk_scenerySetLook(look[0], look[1], look[2], look[3]);
    facTrophies = trophies;
    facNTrophies = nTrophies;
}

int facAnchorX(int id) {
    if (id >= FAC_PET0 && id < FAC_PET0 + 10) return 200;
    if (id >= FAC_MINER && id < FAC_PARTNER + 4) return 200;
    if (id == FAC_PANORAMA) return 0;
    return 140;
}

void facBakeScenery(int id, int frame) {
    float x0 = (float)facAnchorX(id);
    switch (id) {
    case FAC_MARKET:      bk_drawSellerStall(x0); break;
    case FAC_SHOP:        bk_drawShopHouse(x0); break;
    case FAC_ALCH:        bk_drawAlchemistHut(x0, frame); break;
    case FAC_PORTAL:      bk_drawCavePortal(x0, frame); break;
    case FAC_TEMPLE:      bk_drawRebirthTemple(x0, frame); break;
    case FAC_QUEST:       bk_drawQuestBoard(x0, frame, false); break;
    case FAC_QUEST_READY: bk_drawQuestBoard(x0, frame, true); break;
    case FAC_STATS:       bk_drawStatsBoard(x0, frame); break;
    case FAC_TROPHY:      bk_drawTrophyHall(x0, frame, facTrophies, facNTrophies); break;
    case FAC_LAMP:        drawLamp(x0); break;
    case FAC_LAMP_LIT: {  // the lamp as it looks at night (glowing bulb)
        float keep = gLight; gLight = 0.0f; drawLamp(x0); gLight = keep; break;
    }
    case FAC_TREE_BIG:
        switch (WL->tree) {
        case TREE_DEAD:    drawBigDeadTree(x0, 190, 76, 1); break;
        case TREE_SHROOM:  drawBigShroom(x0, 190, 70, 2); break;
        case TREE_CRYSTAL: drawBigSpire(x0, 190, 76, 3); break;
        default:           drawPine(x0, 190, 74); break;
        }
        break;
    case FAC_TREE:        drawTree(x0, 190, 34, 4); break;
    case FAC_TREE_SMALL:  drawTree(x0, 190, 24, 6); break;
    case FAC_BUSH:        drawBush(x0, 182, 22); break;
    case FAC_PANORAMA: {
        drawMountains();
        for (int i = 0; i < 26; i++) {                 // the distant treeline from drawGround()
            u32 h = hash32(i + 40);
            drawTree(i * 16 + h % 10, 184 - h % 6, 20 + h % 14, i);
        }
        for (int i = 0; i < 18; i++) drawBush(i * 24 - 6 + hash32(i) % 8, 181, 18 + hash32(i + 7) % 8);
        R(0, 188, 400, 4, C3(WL->grass));
        break;
    }
    default:
        if (id >= FAC_PET0 && id < FAC_PET0 + 10)
            bk_drawPetSprite((id - FAC_PET0) / 2, x0, 183, (id - FAC_PET0) & 1, false, false);
        else if (id >= FAC_MINER && id < FAC_PARTNER + 4) {
            int k = (id - FAC_MINER) % 4;
            const int* lk = id >= FAC_PARTNER ? facPartner : facLook;
            bk_scenerySetLook(lk[0], lk[1], lk[2], lk[3]);
            int legs = k == FAC_MINER_WALK ? 1 : 0;
            int pose = k == FAC_MINER_UP ? 1 : k == FAC_MINER_DOWN ? 2 : 0;
            sprUnlit = true;
            drawMinerLook(x0 - 6, 190 - 21, 1, legs, false, pose, frame, lookChar, lookHat, lookOutfit, lookPick);
            sprUnlit = false;
        }
        break;
    }
}
