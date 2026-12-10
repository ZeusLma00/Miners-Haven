// Renders the title screen intro to PPM screenshots on a PC (both screens
// stacked like a 3DS), and counts rectangles per frame (GPU load check).
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/title_preview.c source/title.c source/scenery.c source/font_data.c -lm -o title_preview
//   ./title_preview outdir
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
static float shiftX;                 // title.c's stereo layers (previewViewShift)
void previewViewShift(float dx) { shiftX = dx; }
static u64 fakeMs;
u64 osGetTime(void) { return fakeMs; }

static void blend(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= clipW || y >= 240) return;
    u8* p = &fb[((y + offY) * FW + x + offX) * 3];
    p[0] = (p[0] * (255 - a) + r * a) / 255; p[1] = (p[1] * (255 - a) + g * a) / 255; p[2] = (p[2] * (255 - a) + b * a) / 255;
}
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z; rects++;
    x += shiftX;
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
    int sz = fontPick(scale); int px = (int)floorf(x + shiftX + 0.5f), py = (int)floorf(y + 0.5f), start = px;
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
    static const int worldSecs[5] = { 300, 900, 300, 900, 600 };
    // the full intro in Haven World by day, saving key frames
    struct { int f; const char* n; } shots[] = {
        { 40, "title_1_first_strike" }, { 100, "title_2_cracks" }, { 128, "title_3_shatter" },
        { 140, "title_3b_burst" }, { 172, "title_4_letters" }, { 207, "title_5_haven_slam" },
        { 221, "title_5b_3d_flies_out" }, { 231, "title_5c_3d_lands" }, { 248, "title_6_shine" }, { 0, 0 } };
    TitleInfo in = { 0, { 0, 0, 0, 0 }, "Continue - Haven World - Floor 12", "v.6" };
    fakeMs = 300 * 1000; sceneryUpdate();
    titleStart(&in);
    int s = 0;
    for (int f = 1; f < 600; f++) {
        titleUpdate(false, false, noSfx);
        frame();
        if (shots[s].n && f == shots[s].f) { save(dir, shots[s].n); s++; }
        if (f == 420) save(dir, "title_7_idle_haven_day");
    }
    // the idle title in every world (and at night)
    static const char* wn[5] = { "haven_night", "crimson", "frost", "fungal", "celestial" };
    static const char* cn[5] = { "Haven World", "Crimson World", "Frost World", "Fungal World", "Celestial World" };
    for (int w = 0; w < 5; w++) {
        TitleInfo i2 = in;
        i2.world = w; i2.look[0] = w; i2.look[1] = w * 2; i2.look[2] = w; i2.look[3] = w;
        snprintf(i2.line, sizeof i2.line, "Continue - %s - Floor %d", cn[w], 20 + w * 17);
        fakeMs = (u64)(w == 0 ? 900 : worldSecs[w]) * 1000; sceneryUpdate();
        titleStart(&i2);
        titleUpdate(true, false, noSfx);          // skip the intro
        titleUpdate(false, false, noSfx);         // (t > 4 needed to skip)
        for (int f = 0; f < 8; f++) titleUpdate(true, false, noSfx);
        for (int f = 0; f < 140 + w * 9; f++) { titleUpdate(false, false, noSfx); frame(); }
        char n[64]; snprintf(n, sizeof n, "title_idle_%s", wn[w]); save(dir, n);
    }
    // the title menu (Play / Co-op / Settings / Quit)
    {
        TitleInfo i4 = in;
        fakeMs = 300 * 1000; sceneryUpdate();
        titleStart(&i4);
        titleEnableMenu(true);
        for (int f = 0; f < 300; f++) titleUpdate(false, false, noSfx);
        titleUpdate(false, true, noSfx);
        titleMenuInput(TK_DOWN, 0, 0, noSfx);
        for (int f = 0; f < 40; f++) { titleUpdate(false, false, noSfx); frame(); }
        save(dir, "title_9_menu");
        titleEnableMenu(false);
    }
    // stereo: red/cyan anaglyph of the idle title (left eye red, right eye cyan), and the stereo rect count
    {
        static u8 left[FW * 240 * 3];
        TitleInfo i3 = in;
        fakeMs = 300 * 1000; sceneryUpdate();
        titleStart(&i3);
        for (int f = 0; f < 300; f++) titleUpdate(false, false, noSfx);
        memset(fb, 0, sizeof fb); offX = 0; offY = 0; clipW = 400; rects = 0;
        titleDrawTopEye(-1.0f);
        memcpy(left, fb, sizeof left);
        memset(fb, 0, sizeof fb);
        titleDrawTopEye(1.0f);
        int stereoRects = rects;
        for (int i = 0; i < FW * 240; i++) fb[i * 3] = (u8)((left[i * 3] * 30 + left[i * 3 + 1] * 59 + left[i * 3 + 2] * 11) / 100);
        offX = 40; offY = 240; clipW = 320; rects = 0;
        titleDrawBottom();
        save(dir, "title_stereo_anaglyph");
        printf("stereo top (both eyes) %d rects + bottom %d\n", stereoRects, rects);
        previewViewShift(0);
    }
    // pressing A
    titleUpdate(false, true, noSfx);
    for (int f = 0; f < 6; f++) { titleUpdate(false, false, noSfx); frame(); }
    save(dir, "title_8_press_a");
    printf("max rects per frame: top %d, bottom %d\n", maxTop, maxBot);
    return 0;
}
