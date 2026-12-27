// Miner's Haven 3D - the Shop's upgrade pictures (see upicon.h). Art: upicon_data.c, painted by tools/upgrade_icons.py.
#include "upicon.h"
#include <citro2d.h>
#include <math.h>
#include "ui.h"

static C3D_Tex tex;
static signed char ready;                   // 0 not loaded yet, 1 loaded, -1 no memory (tried again after a second)
static int failedAt;

static bool load(void) {
    if (ready > 0) return true;
    if (ready < 0 && uiFrame() - failedAt < 60) return false;
    ready = uiSheetTex(&tex, &UPICON_SHEET, UPICON_TEX, UPICON_TEX) ? 1 : -1;
    failedAt = uiFrame();
    return ready > 0;
}
void upIconExit(void) {
    if (ready > 0) C3D_TexDelete(&tex);
    ready = 0;
}

static void blit(int piece, float x, float y, u32 color) {
    if (piece < 0 || piece >= NUM_UPICON_PIECES || !load()) return;
    const UiRect* r = &UPICON_PIECE[piece];
    const float T = UPICON_TEX;
    Tex3DS_SubTexture s = { r->w, r->h, r->x / T, 1.0f - r->y / T, (r->x + r->w) / T, 1.0f - (r->y + r->h) / T };
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    C2D_DrawImageAt((C2D_Image){ &tex, &s }, floorf(x + 0.5f), floorf(y + 0.5f), 0.0f, &tint, 1.0f, 1.0f);
}

void upIcon(int pic, float x, float y) {
    if (pic >= 0 && pic < NUM_UPI) blit(NUM_UPI + pic, x, y, 0xFFFFFFFFu);
}
void upIconTab(int pic, float x, float y, float a) { blit(pic, x, y, uiFade(0xFFFFFFFFu, a)); }

void upIconCard(int pic, float x, float y, float flash) {
    if (pic < 0 || pic >= NUM_UPI) return;
    int f = uiFrame();
    const unsigned char* c = UPICON_GLOW[pic];
    uiGlow(x + 18, y + 18, 19, C2D_Color32(c[0], c[1], c[2], 255), 0.42f + 0.10f * sinf(f * 0.05f) + 0.4f * flash);
    blit(pic, x, y + (sinf(f * 0.045f) > 0.3f ? -1 : 0), 0xFFFFFFFFu);
    if (flash > 0) uiGlow(x + 18, y + 18, 19, 0xFFFFFFFFu, 0.7f * flash);
}
