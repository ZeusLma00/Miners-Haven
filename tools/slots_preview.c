// Renders the save picker (3D beta; unlimited saves + the co-op list since V1.2.0)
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
void previewViewShift(float dx) { (void)dx; }   // title.c stereo layers (flat here)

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
    TitleInfo in = { 2, { 2, 4, 2, 2 }, "Last played: Save 7 - Frost World", "V1.2.0" };
    static const char* WN[5] = { "Haven World", "Crimson World", "Frost World", "Fungal World", "Celestial World" };
    TitleSlot sl[7];
    memset(sl, 0, sizeof sl);
    for (int i = 0; i < 7; i++) {
        TitleSlot* T = &sl[i];
        T->id = 7 - i + (i == 6 ? 120 : 0);
        T->used = true;
        T->damaged = i == 5;
        T->world = (i * 3 + 2) % 5;
        T->look[0] = i % 7; T->look[1] = (i * 2) % 11; T->look[2] = i % 10;
        snprintf(T->name, sizeof T->name, "%s", WN[T->world]);
        snprintf(T->line1, sizeof T->line1, "Floor %d  -  Rebirth %d", 20 + i * 31, i);
        snprintf(T->line2, sizeof T->line2, "$%d.%dM  -  %dh %02dm played", i + 1, i * 3 % 10, i * 2, i * 7 % 60);
    }
    fakeMs = 300 * 1000; sceneryUpdate();
    titleStart(&in);
    titleSetSlots(sl, 7, 7);
    for (int f = 0; f < 10; f++) titleUpdate(true, false, noSfx);
    for (int f = 0; f < 60; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_0_title");
    titleUpdate(false, true, noSfx);                       // A: open the picker
    for (int f = 0; f < 6; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_1_slide_in");
    for (int f = 0; f < 40; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_2_last_played");
    titleSlotInput(TK_UP, 0, 0, noSfx);
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_3_new_game");
    for (int k = 0; k < 6; k++) titleSlotInput(TK_DOWN, 0, 0, noSfx);
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_4_scrolled");
    titleSlotInput(TK_DOWN, 0, 0, noSfx);
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_5_last_row");
    titleSlotInput(TK_Y, 0, 0, noSfx);                     // copy? (ask)
    for (int f = 0; f < 20; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_6_copy_ask");
    titleSlotInput(TK_B, 0, 0, noSfx);
    titleSlotInput(TK_X, 0, 0, noSfx);                     // delete? (ask)
    for (int f = 0; f < 10; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_7_delete_ask");
    titleSlotInput(TK_B, 0, 0, noSfx);
    titleSlotInput(TK_A, 0, 0, noSfx);                     // play it
    printf("chosen save %d\n", titleChosenSlot());
    for (int f = 0; f < 8; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_8_chosen");
    // co-op list: Co-op on the title menu shows its own saves
    titleStart(&in);
    titleEnableMenu(true);
    titleSetSlots(sl, 2, 0);
    for (int f = 0; f < 10; f++) titleUpdate(true, false, noSfx);
    for (int f = 0; f < 30; f++) titleUpdate(false, false, noSfx);
    titleUpdate(false, true, noSfx);                       // menu
    titleMenuInput(TK_DOWN, 0, 0, noSfx); titleMenuInput(TK_A, 0, 0, noSfx);   // Co-op
    titleSetSlots(sl, 2, 0);
    for (int f = 0; f < 40; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "slots_9_coop_saves");
    titleSlotInput(TK_A, 0, 0, noSfx);
    printf("coop picked %d (in lobby phase %d)\n", titleChosenCoop(), titleInCoop());
    printf("max rects per frame: top %d, bottom %d\n", maxTop, maxBot);
    return 0;
}
