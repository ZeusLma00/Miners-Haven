// Second copy of riverside.c for the CPU facade buffer (see facades.h / facades_scn.c).
#define SCENERY_PREVIEW 1
#define C2D_DrawRectSolid   facRect
#define osGetTime           facTime
#define sceneryDaylight     bk_sceneryDaylight
#define sceneryAmbient      bk_sceneryAmbient
#define sceneryIsNight      bk_sceneryIsNight
#define sceneryDayNumber    bk_sceneryDayNumber
#define drawOutsideBack     bk_drawOutsideBack
#define drawOutsideParticles bk_drawOutsideParticles
#define drawRiversideBack   bk_drawRiversideBack
#define drawRiversideFront  bk_drawRiversideFront
#define drawMerchantWagon   bk_drawMerchantWagon
#define drawFishingRod      bk_drawFishingRod
#define drawFishIcon        bk_drawFishIcon
#define drawTownWeather     bk_drawTownWeather
#define riversideWaterColors bk_riversideWaterColors
#include "riverside.c"
#include "facades.h"

void facBakeRiver(int id, int frame) {
    float x0 = (float)facAnchorX(id);
    if (id == FAC_WAGON) bk_drawMerchantWagon(x0, frame, true);
    else if (id == FAC_CAMP) bk_drawMerchantWagon(x0, frame, false);
}
