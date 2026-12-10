// Renders the save slot picker (3D beta)
// Based on title_preview.c. Renders the title screen intro to PPM screenshots on a PC (both screens
// stacked like a 3DS), and counts rectangles per frame (GPU load check).
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/slots_preview.c source/title.c source/scenery.c source/font_data.c -lm -o slots_preview
//   ./slots_preview outdir
#include "title.h"
#include "font_data.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define FW 400
#define FH 480                       // top screen, then the bottom screen centered under it
static u8 fb[FW * FH * 3];
static int offX, offY, clipW;        // where the screen being drawn sits in fb
static int rects, maxTop, maxBot;
static u64 fakeMs;
u64 osGetTime(void) { return fakeMs; }

static void blend(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= clipW || y >= 240) return;
    u8* p = &fb[((y + offY) * FW + x + offX) * 3];
    p[0] = (p[0] * (255 - a) + r * a) / 255; p[1] = (p[1] * (255 - a) + g * a) / 255; p[2] = (p[2] * (255 - a) + b * a) / 255;
}
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z; rects++;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24;
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) blend(xx, yy, r, g, b, a);
    return true;
}
// Same as source/font.c, but blits the baked atlas in software (tint = multiply)
static int fontPick(float scale) {
    float want = scale * 27.0f; int best = 0;
    for (int s = 1; s < FONT_NUM_SIZES; s++) if (fabsf(FONT_PX[s] - want) < fabsf(FONT_PX[best] - want)) best = s;
    return best;
}
float fontWidth(const char* s, float scale) {
    int sz = fontPick(scale); float w = 0;
    for (; *s; s++) { int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR; w += FONT_GLYPHS[sz][c].adv; }
    return w;
}
float fontWidthC(const char* s, float scale, u32 color) { (void)color; return fontWidth(s, scale); }   // title colors are all light
float fontDraw(const char* s, float x, float y, float scale, u32 color) {
    int sz = fontPick(scale); int px = (int)floorf(x + 0.5f), py = (int)floorf(y + 0.5f), start = px;
    int cr = color & 255, cg = (color >> 8) & 255, cb = (color >> 16) & 255;
    for (; *s; s++) {
        int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
        const FontGlyph* g = &FONT_GLYPHS[sz][c]; rects++;
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) {
            const unsigned char* p = &FONT_ATLAS[((g->y + j) * FONT_ATLAS_W + g->x + i) * 2];
            blend(px + g->xoff + i, py + g->yoff + j, p[0] * cr / 255, p[0] * cg / 255, p[0] * cb / 255, p[1]);
        }
        px += g->adv;
    }
    return px - start;
}
static void frame(void) {
    memset(fb, 0, sizeof fb);
    offX = 0; offY = 0; clipW = 400; rects = 0;
    titleDrawTop();
    if (rects > maxTop) maxTop = rects;
    offX = 40; offY = 240; clipW = 320; rects = 0;
    titleDrawBottom();
    if (rects > maxBot) maxBot = rects;
}
static void save(const char* dir, const char* name) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", FW, FH); fwrite(fb, 3, FW * FH, f); fclose(f);
}
static void noSfx(int id) { (void)id; }

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    TitleInfo in = { 2, { 2, 4, 2, 2 }, "Last played: Slot 2 - Frost World - Floor 160", "v.6 3D beta" };
    TitleSlot sl[3] = {
        { true, false, 0, { 0, 0, 0, 0 }, "Haven World",  "Floor 37  -  No rebirths yet", "$48.2K  -  1h 12m played" },
        { true, false, 2, { 2, 4, 2, 2 }, "Frost World",  "Floor 160  -  Rebirth 3",      "$1.20B  -  9h 41m played" },
        { false, false, 0, { 0 }, "", "", "" },
    };
    fakeMs = 300 * 1000; sceneryUpdate();
    titleStart(&in);
    titleSetSlots(sl, 3, 1);
    for (int f = 0; f < 10; f++) titleUpdate(true, false, noSfx);
    for (int f = 0; f < 60; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_0_title");
    titleUpdate(false, true, noSfx);                       // A: open the picker
    for (int f = 0; f < 6; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_1_slide_in");
    for (int f = 0; f < 40; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_2_pick_frost");
    titleSlotInput(TK_UP, 0, 0, noSfx);
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_3_pick_haven");
    titleSlotInput(TK_DOWN, 0, 0, noSfx); titleSlotInput(TK_DOWN, 0, 0, noSfx);
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_4_pick_empty");
    titleSlotInput(TK_UP, 0, 0, noSfx);                    // Frost
    titleSlotInput(TK_Y, 0, 0, noSfx);                     // copy -> picks the empty slot
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_5_copy_to");
    titleSlotInput(TK_B, 0, 0, noSfx);
    titleSlotInput(TK_X, 0, 0, noSfx);                     // delete Frost? (ask)
    for (int f = 0; f < 10; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_6_delete_ask");
    titleSlotInput(TK_B, 0, 0, noSfx);
    titleSlotInput(TK_A, 0, 0, noSfx);                     // play Frost
    printf("chosen slot %d\n", titleChosenSlot());
    for (int f = 0; f < 8; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_7_chosen");
    printf("max rects per frame: top %d, bottom %d\n", maxTop, maxBot);
    return 0;
}
