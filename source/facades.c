// Facade baking: a tiny CPU rasterizer for the second copies of scenery.c /
// riverside.c, plus a shelf packer that puts each piece of art in the atlas.
#include "facades.h"
#include <string.h>
#include <math.h>
#include <stdint.h>

// ---- what facades_scn.c / facades_riv.c draw into ----
#define SCR_W 400
#define SCR_H 240
static uint32_t scr[SCR_W * SCR_H];        // 0xRRGGBBAA, see-through background

uint64_t facTime(void) { return 300ull * 1000ull; }   // 5 minutes after sunrise = full daylight

// C2D_Color32 in the preview shim packs r | g << 8 | b << 16 | a << 24
bool facRect(float x, float y, float z, float w, float h, uint32_t c) {
    (void)z;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > SCR_W) x1 = SCR_W;
    if (y1 > SCR_H) y1 = SCR_H;
    int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = (int)(c >> 24);
    if (a <= 0) return true;
    for (int yy = y0; yy < y1; yy++)
        for (int xx = x0; xx < x1; xx++) {
            uint32_t* p = &scr[yy * SCR_W + xx];
            int da = (int)(*p & 255);
            if (a >= 255 || da == 0) {                  // opaque, or nothing under it yet
                *p = ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | (uint32_t)a;
                continue;
            }
            int dr = (int)(*p >> 24), dg = (int)((*p >> 16) & 255), db = (int)((*p >> 8) & 255);
            int oa = a + da * (255 - a) / 255;          // "over"
            int orr = (r * a + dr * da * (255 - a) / 255) / (oa ? oa : 1);
            int og  = (g * a + dg * da * (255 - a) / 255) / (oa ? oa : 1);
            int ob  = (b * a + db * da * (255 - a) / 255) / (oa ? oa : 1);
            *p = ((uint32_t)orr << 24) | ((uint32_t)og << 16) | ((uint32_t)ob << 8) | (uint32_t)oa;
        }
    return true;
}

// ---- packing ----
static int shelfX, shelfY, shelfH;

// into != NULL: paint over the piece's old place in the atlas (false if its size changed)
static bool bakeOne(int id, int frame, uint32_t* pix, FacRect* out, const FacRect* into) {
    memset(scr, 0, sizeof scr);
    if (id == FAC_WAGON || id == FAC_CAMP) facBakeRiver(id, frame);
    else facBakeScenery(id, frame);

    // Bounding box of the opaque-ish pixels (faint glows and shadows don't count)
    int bx0 = SCR_W, by0 = SCR_H, bx1 = -1, by1 = -1;
    for (int y = 0; y < SCR_H; y++)
        for (int x = 0; x < SCR_W; x++)
            if ((scr[y * SCR_W + x] & 255) >= 128) {
                if (x < bx0) bx0 = x;
                if (x > bx1) bx1 = x;
                if (y < by0) by0 = y;
                if (y > by1) by1 = y;
            }
    FacRect* r = &out[id];
    if (into && bx1 < 0) return false;
    if (!into) memset(r, 0, sizeof *r);
    if (bx1 < 0) return false;
    if (id != FAC_PANORAMA && by1 > 191) by1 = 191;      // nothing below the grass line
    int w = bx1 - bx0 + 1, h = by1 - by0 + 1;
    if (into) {
        if (w != into->w || h != into->h) return false;
        shelfX = into->x; shelfY = into->y;
    } else if (shelfX + w > FACADE_ATLAS_W) { shelfX = 0; shelfY += shelfH + 1; shelfH = 0; }
    if (shelfY + h > FACADE_ATLAS_H) return false;             // atlas full (shouldn't happen)
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint32_t p = scr[(by0 + y) * SCR_W + bx0 + x];
            if ((p & 255) < 128) p = 0;                  // the 3D view keeps or drops each pixel (alpha test)
            else p |= 255;
            pix[(shelfY + y) * FACADE_ATLAS_W + shelfX + x] = p;
        }
    r->x = (int16_t)shelfX; r->y = (int16_t)shelfY; r->w = (int16_t)w; r->h = (int16_t)h;
    r->foot = (int16_t)(190 - by0);
    r->cx = (int16_t)(facAnchorX(id) - bx0);
    shelfX += w + 1;
    if (h > shelfH) shelfH = h;
    return true;
}

void facadesBake(const FacadeInput* in, uint32_t* pix, FacRect* out) {
    memset(pix, 0, sizeof(uint32_t) * FACADE_ATLAS_W * FACADE_ATLAS_H);
    shelfX = shelfY = shelfH = 0;
    facSetup(in->world, in->look, in->partnerLook, in->trophies, in->nTrophies);
    bakeOne(FAC_PANORAMA, 0, pix, out, NULL);                  // widest first
    for (int id = 0; id < NUM_FACADES; id++)
        if (id != FAC_PANORAMA) bakeOne(id, 40, pix, out, NULL);
}
bool facadesRebake(int id, const FacadeInput* in, uint32_t* pix, FacRect* rects) {
    facSetup(in->world, in->look, in->partnerLook, in->trophies, in->nTrophies);
    FacRect old = rects[id];
    return old.w > 0 && bakeOne(id, 40, pix, rects, &old);
}
