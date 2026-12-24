// The plaza floors: how the pieces of the sheet are laid out (see plaza3d.h). The art is in plaza3d_tex.c.
#include "plaza3d.h"
#include "c3parts.h"
#include <math.h>
#include <string.h>

#define PXU  (64.0f / 3.0f)       // pixels a unit
#define Y0   0.025f               // over the grass
#define Y1   0.037f               // over the paving
#define X1   9.0f                 // the plaza: x -9 .. 9, z 3 .. 33
#define Z0   3.0f
#define Z1   33.0f
#define MZ   18.0f                // its middle
#define PROM_Z 34.5f              // the promenade in front of the boards
#define BORDER 1.5f

// Which blocks of 16 x 16 pixels have something that glows
static unsigned char glows[PLAZA_H / 16][PLAZA_W / 16];

void plaza3dBake(int world, const uint8_t grass[3], const uint8_t grassLit[3], uint32_t* pix) {
    plaza3dPaint(world, grass, grassLit, pix);
    plaza3dRimBake(world, grass, grassLit);
    memset(glows, 0, sizeof glows);
    for (int y = 0; y < PLAZA_H; y++) for (int x = 0; x < PLAZA_W; x++)
        if ((pix[y * PLAZA_W + x] & 255) == PZ_GLOW) glows[y >> 4][x >> 4] = 1;
}
float plaza3dGlow(int frame) { return 1.04f + 0.10f * sinf(frame * 0.035f) + 0.04f * sinf(frame * 0.081f); }

static bool NIGHT;
// The piece's pixels [px0, px1) x [py0, py1), its (px0, py0) at x, z; ux, uz = the way its rows run (its columns run
// to the right of that, seen from above). Never mirrored, so the lamps see its top side.
static void lay(int k, float px0, float py0, float px1, float py1, float x, float z, float ux, float uz, float y) {
    const PzRect* r = &PZ[k];
    const float w = (px1 - px0) / PXU, h = (py1 - py0) / PXU, in = 0.02f;
    if (w < 0.01f || h < 0.01f) return;
    const float o[3] = { x, y, z }, U[3] = { ux * w, 0, uz * w }, V[3] = { -uz * h, 0, ux * h };
    const float u0 = (r->x + px0 + in) / PLAZA_W, u1 = (r->x + px1 - in) / PLAZA_W, v0 = 1.0f - (r->y + py0 + in) / PLAZA_H, v1 = 1.0f - (r->y + py1 - in) / PLAZA_H;
    c3pFace(TEX_PLAZA, o, U, V, u0, v0, u1, v1, 1.0f, 0);
    if (!NIGHT) return;                               // by day the sun outshines it
    for (int by = (r->y + (int)py0) >> 4; by <= (r->y + (int)ceilf(py1) - 1) >> 4; by++) for (int bx = (r->x + (int)px0) >> 4; bx <= (r->x + (int)ceilf(px1) - 1) >> 4; bx++)
        if (glows[by][bx]) { c3pFace(TEX_PLAZA, o, U, V, u0, v0, u1, v1, 1.0f, 1.0f); return; }       // again, only what glows (gfx3d.c)
}
// A piece that repeats along its rows (the border, the band inside it): len units of it from x, z on
static void strip(int k, float x, float z, float ux, float uz, float len, float from) {
    float p = from * PXU, end = p + len * PXU;
    while (p < end - 0.01f) {
        float lap = floorf(p / 128 + 0.0001f) * 128, half = p - lap < 63.99f ? 64 : 128, stop = lap + half < end ? lap + half : end;
        lay(k, p - lap, 0, stop - lap, 32, x, z, ux, uz, Y0);
        x += ux * (stop - p) / PXU; z += uz * (stop - p) / PXU;
        p = stop;
    }
}
// ... along its columns (the lane, the paths): w units wide with its middle at x, z, running the way dx, dz. A narrow one leaves out the middle
static void run(int k, float x, float z, float dx, float dz, float len, float w, float from, float y) {
    const float ux = dz, uz = -dx, hw = w * 0.5f;             // its rows run to the left of the way it goes
    float p = from * PXU, end = p + len * PXU;
    while (p < end - 0.01f) {
        float lap = floorf(p / 128 + 0.0001f) * 128, half = p - lap < 63.99f ? 64 : 128, stop = lap + half < end ? lap + half : end;
        if (w > 2.99f) lay(k, 0, p - lap, 64, stop - lap, x - ux * hw, z - uz * hw, ux, uz, y);
        else {
            lay(k, 0, p - lap, hw * PXU, stop - lap, x - ux * hw, z - uz * hw, ux, uz, y);
            lay(k, 64 - hw * PXU, p - lap, 64, stop - lap, x, z, ux, uz, y);
        }
        x += dx * (stop - p) / PXU; z += dz * (stop - p) / PXU;
        p = stop;
    }
}
static void paving(float x0, float z0, float x1, float z1) {      // the pattern goes by where it is, so pieces of it always match
    for (float z = z0; z < z1 - 0.01f;) {
        float zn = floorf(z / 3 + 1.001f) * 3; if (zn > z1) zn = z1;
        for (float x = x0; x < x1 - 0.01f;) {
            float xn = floorf(x / 3 + 1.001f) * 3; if (xn > x1) xn = x1;
            float px = (x - floorf(x / 6 + 0.001f) * 6) * PXU, pz = (z - floorf(z / 6 + 0.001f) * 6) * PXU;
            lay(PZ_FIELD, px, pz, px + (xn - x) * PXU, pz + (zn - z) * PXU, x, z, 1, 0, Y0);
            x = xn;
        }
        z = zn;
    }
}

// The ways out of the plaza: to the buildings and portals (cave3d.c PLACED), the dock and the merchant's wagon
typedef struct { float z, w, to; } Way;
static const Way WEST[] = { { 8, 3, 12.5f }, { 17, 3, 12.5f }, { 26, 3, 12.5f } };
static const Way EAST[] = { { 8, 3, 12.5f }, { 14, 2, 21.0f }, { 17, 3, 12.5f }, { 25.5f, 3, 12.5f }, { 29, 2, 16.0f } };

static void side(int s, const Way* w, int n) {                   // s: -1 west, 1 east
    const float C = X1 * s, in = C - s * BORDER, in2 = in - s * BORDER;
    float z = Z0 + 3;
    for (int i = 0; i <= n; i++) {
        float stop = i < n ? w[i].z - w[i].w * 0.5f : Z1 - 3;
        if (s < 0) { strip(PZ_EDGE, C, stop, 0, -1, stop - z, 60 - stop); strip(PZ_RILL, in, stop, 0, -1, stop - z, 60 - stop); }
        else       { strip(PZ_EDGE, C, z, 0, 1, stop - z, z);             strip(PZ_RILL, in, z, 0, 1, stop - z, z); }
        if (i == n) break;
        run(PZ_GATE, in2, w[i].z, (float)s, 0, BORDER, w[i].w, 0, Y0);       // over the band and through the border
        run(PZ_GATE, in, w[i].z, (float)s, 0, BORDER, w[i].w, 0, Y0);
        run(PZ_PATH, C, w[i].z, (float)s, 0, w[i].to - X1, w[i].w, 1.5f, Y0);
        z = w[i].z + w[i].w * 0.5f;
    }
}
void plaza3dBuildStatic(const C3State* s) {
    NIGHT = s->night;
    const float M = X1 - BORDER * 2;                              // the paving: x -6 .. 6
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)       // the picture in the middle
        lay(PZ_MEDAL, i * 64, j * 64, i * 64 + 64, j * 64 + 64, -6 + i * 3, MZ - 6 + j * 3, 1, 0, Y0);
    paving(-M, Z0 + BORDER, -1.5f, MZ - 6); paving(1.5f, Z0 + BORDER, M, MZ - 6);
    paving(-M, MZ + 6, -1.5f, Z1 - BORDER); paving(1.5f, MZ + 6, M, Z1 - BORDER);
    paving(-2, 0, -1.5f, Z0 + BORDER); paving(1.5f, 0, 2, Z0 + BORDER);
    run(PZ_LANE, 0, 0, 0, 1, MZ - 6, 3, 0, Y0);                   // from the cave, and on to the Stats Board
    run(PZ_LANE, 0, MZ + 6, 0, 1, Z1 + 3 - MZ - 6, 3, 0, Y1);
    // the border, its corners and the ways through it
    strip(PZ_EDGE, -6, Z0, 1, 0, 4, 0); strip(PZ_EDGE, 2, Z0, 1, 0, 4, 2);
    strip(PZ_EDGE, 6, Z1, -1, 0, 4.5f, 0); strip(PZ_EDGE, -1.5f, Z1, -1, 0, 4.5f, 1.5f);
    lay(PZ_CORNER, 0, 0, 64, 64, -X1, Z0, 1, 0, Y0); lay(PZ_CORNER, 0, 0, 64, 64, X1, Z0, 0, 1, Y0);
    lay(PZ_CORNER, 0, 0, 64, 64, X1, Z1, -1, 0, Y0); lay(PZ_CORNER, 0, 0, 64, 64, -X1, Z1, 0, -1, Y0);
    side(-1, WEST, 3); side(1, EAST, 5);
    run(PZ_PATH, -10.5f, PROM_Z, 1, 0, 21, 3, 1.5f, Y0);          // the promenade, with a kerb at each end
    strip(PZ_EDGE, -12, 36, 0, -1, 3, 0); strip(PZ_EDGE, 12, 33, 0, 1, 3, 0);
    // four pictures in the paving
    static const float AT[4][2] = { { -3.75f, 8.25f }, { 3.75f, 8.25f }, { -3.75f, 27.75f }, { 3.75f, 27.75f } };
    for (int i = 0; i < 4; i++) lay(PZ_PLATE0 + i, 0, 0, 64, 64, AT[i][0] - 1.5f, AT[i][1] - 1.5f, 1, 0, Y1);
    plaza3dRimBuild();
}
void plaza3dPath(float x0, float z0, float x1, float z1, float y) {
    if (x1 - x0 > z1 - z0) run(PZ_PATH, x0, (z0 + z1) * 0.5f, 1, 0, x1 - x0, z1 - z0, 0, y);
    else                   run(PZ_PATH, (x0 + x1) * 0.5f, z0, 0, 1, z1 - z0, x1 - x0, 0, y);
}
