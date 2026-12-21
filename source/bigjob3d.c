// The Big Job's post: see bigjob3d.h. Voxel models (vox3d.h) at 1/20 of a block.
#include "bigjob3d.h"
#include "vox3d.h"
#include "mesh3d.h"
#include "boards3d.h"
#include "c3parts.h"
#include "tex3d.h"
#include <math.h>

#define VS 0.05f

enum { C_NONE, C_STONE, C_STONELT, C_STONEDK, C_WOOD, C_WOODLT, C_WOODDK, C_PANEL, C_PANELDK, C_GOLD, C_GOLDLT, C_GOLDDK,
       C_TILE, C_TILELT, C_TILEDK, C_IRON, C_GLASS, C_BARREL, C_BARRELDK, C_PAPER, C_PAPERDK, C_RIBBON,
       C_SHARD, C_SHARDLT, C_SHARDDK, NUM_COLS };
static const VoxCol DAY[NUM_COLS] = {
    { 0, 0, 0, 0 },
    { 142, 138, 146, 0 }, { 172, 168, 174, 0 }, { 108, 104, 114, 0 },         // plinth
    { 124, 82, 48, 0 }, { 154, 106, 64, 0 }, { 90, 58, 34, 0 },               // carved posts
    { 84, 52, 92, 0 }, { 64, 38, 74, 0 },                                     // the panel behind the contract
    { 222, 172, 66, 0 }, { 250, 216, 120, 0 }, { 176, 126, 42, 0 },           // gold trim
    { 108, 58, 150, 0 }, { 138, 82, 184, 0 }, { 80, 40, 116, 0 },             // purple shingles
    { 66, 62, 72, 0 }, { 255, 224, 150, 0 },                                  // lanterns
    { 138, 92, 52, 0 }, { 108, 70, 40, 0 }, { 240, 226, 190, 0 }, { 208, 190, 150, 0 }, { 188, 48, 58, 0 },   // the barrel of rolled contracts
    { 190, 150, 240, 0 }, { 236, 216, 255, 0 }, { 142, 96, 206, 0 },          // the Star Shard
};
static VoxCol night[NUM_COLS], lit[NUM_COLS];     // lanterns on / the crystal glowing
#define MAX_Q 2600
static VoxQuad quads[MAX_Q];
static VoxMesh mesh = { quads, 0, MAX_Q };
static int  qPost, qRoof, qStar, qEnd;
static bool built;

static unsigned h3(int x, int y, int z) { unsigned n = (unsigned)(x * 73856093) ^ (unsigned)(y * 19349663) ^ (unsigned)(z * 83492791); n ^= n >> 13; n *= 0x5bd1e995u; return n ^ (n >> 15); }

static void lantern(int x, int z) {                  // 5 wide, hangs under an iron arm at y 40
    voxBox(x + 2, 38, z + 2, x + 3, 40, z + 3, C_IRON);
    voxBox(x + 1, 37, z + 1, x + 4, 38, z + 4, C_IRON);
    voxBox(x, 36, z, x + 5, 37, z + 5, C_IRON);
    voxBox(x + 1, 31, z + 1, x + 4, 36, z + 4, C_GLASS);
    for (int i = 0; i < 4; i++) voxBox(x + (i & 1) * 4, 31, z + (i >> 1) * 4, x + (i & 1) * 4 + 1, 36, z + (i >> 1) * 4 + 1, C_IRON);
    voxBox(x, 30, z, x + 5, 31, z + 5, C_IRON);
}

static void build(void) {
    mesh.n = 0;
    // ---- the post: 48 wide, 48 tall, 18 deep; the front is z = 18 ----
    qPost = 0;
    voxBegin(48, 48, 18);
    for (int x = 7; x < 41; x++)                                       // two courses of fitted stones, a lighter cap
        for (int z = 3; z < 15; z++)
            for (int y = 0; y < 5; y++) {
                int row = y < 2 ? 0 : 1, k = (x + row * 4) % 8;
                bool joint = (y == 2 && (x == 7 || x == 40 || z == 3 || z == 14)) || (k == 0 && (z == 3 || z == 14));
                voxSet(x, y, z, y == 4 ? C_STONELT : joint ? C_STONEDK : C_STONE);
            }
    for (int x = 7; x < 41; x += 1) { voxSet(x, 4, 3, C_NONE); voxSet(x, 4, 14, C_NONE); }      // bevel
    for (int s = 0; s < 2; s++) {                                      // carved posts with fluting and gold bands
        int x0 = s ? 34 : 9;
        voxBox(x0, 5, 6, x0 + 5, 47, 11, C_WOOD);
        for (int y = 5; y < 47; y++) {
            voxSet(x0 + 2, y, 10, C_WOODDK); voxSet(x0, y, 10, C_WOODLT);
        }
        for (int b = 0; b < 3; b++) {
            int y = b == 0 ? 6 : b == 1 ? 24 : 43;
            voxBox(x0 - 1, y, 5, x0 + 6, y + 2, 12, C_GOLD);
            voxBox(x0 - 1, y + 1, 11, x0 + 6, y + 2, 12, C_GOLDLT);
            voxSet(x0 + 2, y, 12, C_RIBBON); voxSet(x0 + 2, y + 1, 12, C_RIBBON);            // a red stone in each band
        }
        voxBox(x0 - 1, 5, 5, x0 + 6, 6, 12, C_WOODDK);                                      // foot
    }
    voxBox(14, 6, 7, 34, 47, 10, C_PANEL);                             // panel, planked
    for (int y = 6; y < 47; y += 5) voxBox(14, y, 9, 34, y + 1, 10, C_PANELDK);
    voxBox(14, 6, 7, 34, 47, 8, C_WOODDK);                             // its back
    for (int y = 10; y < 47; y += 7) voxBox(14, y, 6, 34, y + 2, 7, C_WOOD);
    voxBox(12, 6, 10, 36, 7, 12, C_GOLDDK);                            // the frame round the contract (opening x 13..35, y 7..44)
    voxBox(12, 44, 10, 36, 46, 12, C_GOLD);
    voxBox(12, 45, 11, 36, 46, 12, C_GOLDLT);
    voxBox(12, 6, 10, 13, 46, 12, C_GOLD); voxBox(35, 6, 10, 36, 46, 12, C_GOLDDK);
    for (int s = 0; s < 2; s++) {                                      // scrolled corners
        int x = s ? 32 : 13, d = s ? 1 : -1;
        voxBox(x, 41, 11, x + 3, 44, 12, C_GOLD); voxSet(x + (s ? 0 : 2), 41, 11, C_NONE); voxSet(x + 1, 42, 12, C_GOLDLT);
        voxBox(x, 7, 11, x + 3, 9, 12, C_GOLDDK); voxSet(x + (s ? 0 : 2), 8, 11, C_NONE);
        (void)d;
    }
    // iron arms with lanterns, left and right
    voxBox(3, 40, 8, 9, 41, 9, C_IRON);   voxSet(8, 39, 8, C_IRON);  voxSet(7, 39, 8, C_IRON);  voxSet(8, 38, 8, C_IRON);
    voxBox(39, 40, 8, 45, 41, 9, C_IRON); voxSet(39, 39, 8, C_IRON); voxSet(40, 39, 8, C_IRON); voxSet(39, 38, 8, C_IRON);
    lantern(1, 6); lantern(42, 6);
    // a barrel of rolled-up contracts at its foot
    for (int y = 0; y < 11; y++) {
        float r = 4.0f + 0.9f * sinf((y + 0.5f) / 11.0f * 3.14159f);
        for (int x = 36; x < 48; x++)
            for (int z = 6; z < 18; z++) {
                float dx = x + 0.5f - 42, dz = z + 0.5f - 13, d = sqrtf(dx * dx + dz * dz);
                if (d > r || (y > 8 && d < r - 1.4f)) continue;
                voxSet(x, y, z, y == 2 || y == 8 ? C_IRON : (x + z) % 4 ? C_BARREL : C_BARRELDK);
            }
    }
    static const signed char ROLL[5][4] = { { 40, 12, 17, 0 }, { 43, 14, 16, 1 }, { 41, 15, 14, 0 }, { 44, 11, 18, 1 }, { 39, 14, 15, 1 } };
    for (int i = 0; i < 5; i++) {
        int x = ROLL[i][0], z = ROLL[i][1], h = ROLL[i][2];
        voxBox(x, 8, z, x + 2, h, z + 2, C_PAPER);
        voxBox(x, 8, z, x + 1, h, z + 1, C_PAPERDK);
        voxSet(x + (h & 1), h - 1, z + 1, C_PAPERDK);
        voxBox(x, h - 4, z, x + 2, h - 3, z + 2, ROLL[i][3] ? C_RIBBON : C_TILE);                // tied with a ribbon
    }
    voxMesh(&mesh, -24, 0, -9, 1.0f);

    // ---- the roof: two shingled slopes, gold ridge, a carved gable ----
    qRoof = mesh.n;
    voxBegin(48, 24, 20);
    for (int y = 0; y < 14; y++) {
        int in = (y * 3) / 2;                                          // the slope, seen from the front
        for (int x = 3 + in; x < 45 - in; x++)
            for (int z = 1; z < 19; z++) {
                bool shell = x < 3 + in + 3 || x >= 45 - in - 3;
                if (!shell && z >= 4 && z < 16) { voxSet(x, y, z, C_WOODDK); continue; }      // solid inside: fewer faces
                if (!shell && (z < 4 || z >= 16)) {                      // the gable, set back a little
                    if (z == 3 || z == 16) voxSet(x, y, z, y == 0 ? C_GOLDDK : y % 4 == 3 ? C_WOODDK : C_WOOD);
                    continue;
                }
                if (!shell) continue;
                int c = y % 3 == 0 ? C_TILEDK : h3(z / 6, y / 3, x > 24) % 3 == 0 ? C_TILELT : C_TILE;      // courses of shingles
                voxSet(x, y, z, z == 1 || z == 18 ? C_GOLD : c);         // gold barge boards
            }
    }
    voxBox(21, 14, 1, 27, 15, 19, C_GOLD);                             // ridge
    voxBox(22, 15, 3, 26, 16, 17, C_GOLDLT);
    for (int s = 0; s < 2; s++) voxBox(22, 14, s ? 18 : 1, 26, 17, s ? 19 : 2, C_GOLDLT);
    for (int dy = -4; dy <= 4; dy++)                                   // a gold star on the gable
        for (int dx = -4; dx <= 4; dx++) {
            int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax;
            if (hi + lo * 2 <= 4) voxSet(24 + dx, 5 + dy, 17, lo == 0 ? C_GOLDLT : C_GOLD);
        }
    voxBox(21, 16, 7, 27, 17, 13, C_GOLDDK);                           // the crystal's stand: a cup of four claws
    voxBox(22, 17, 8, 26, 18, 12, C_GOLD);
    for (int i = 0; i < 4; i++) {
        int x = i & 1 ? 26 : 21, z = i & 2 ? 12 : 7;
        voxBox(x, 17, z, x + 1, 20, z + 1, C_GOLD);
        voxSet(x, 20, z, C_GOLDLT);
    }
    voxMesh(&mesh, -24, 0, -10, 1.0f);

    // ---- the Star Shard: a faceted four-pointed star ----
    qStar = mesh.n;
    voxBegin(21, 25, 9);
    for (int y = 0; y < 25; y++)
        for (int x = 0; x < 21; x++)
            for (int z = 0; z < 9; z++) {
                float ax = fabsf(x - 10.0f), ay = fabsf(y - 12.0f) * 0.84f, az = fabsf(z - 4.0f);
                float lo = ax < ay ? ax : ay, hi = ax < ay ? ay : ax, f = hi + lo * 2.4f + az * 2.2f;
                if (f > 10.4f) continue;
                bool ridge = lo < 0.6f || az < 0.5f;
                voxSet(x, y, z, ridge ? C_SHARDLT : (x > 10) == (y > 12) ? C_SHARD : C_SHARDDK);
            }
    voxMesh(&mesh, -10.5f, -12.5f, -4.5f, 1.0f);
    qEnd = mesh.n;

    for (int i = 0; i < NUM_COLS; i++) { night[i] = DAY[i]; lit[i] = DAY[i]; }
    night[C_GLASS].glow = 1;
    lit[C_SHARD].glow = lit[C_SHARDLT].glow = lit[C_SHARDDK].glow = 1;
    built = true;
}

static void place(VoxXf* xf, float y) {                  // model front (+z) turned to face the plaza
    voxXfIdent(xf);
    voxXfTrans(xf, BIGJOB_X, y, BIGJOB_Z);
    voxXfRotY(xf, (float)M_PI);
    voxXfScale(xf, VS);
}

void bigJob3dBuildStatic(const C3State* s) {
    if (!built) build();
    VoxXf xf;
    voxSetBatch(TEX_VOXW);
    place(&xf, 0.0f);
    voxDraw(&mesh, qPost, qRoof, &xf, s->night ? night : DAY, s->outside);
    place(&xf, 47 * VS);
    voxDraw(&mesh, qRoof, qStar, &xf, DAY, s->outside);
    voxSetBatch(TEX_MISC);
}

void bigJob3dBuildDynamic(const C3State* s) {
    if (!built) build();
    float eye[3];
    c3pCamera(eye, 0, 0);
    float dx = eye[0] - BIGJOB_X, dz = eye[2] - BIGJOB_Z, d2 = dx * dx + dz * dz;
    if (d2 > 55.0f * 55.0f || !meshBoxView(BIGJOB_X - 1.6f, 0, BIGJOB_Z - 1.0f, BIGJOB_X + 1.6f, 4.8f, BIGJOB_Z + 1.0f)) return;
    // the contract in its frame (seen from the plaza: left is +x)
    {
        float u0, v0, u1, v1;
        boardsUV(BOARD_BIGJOB, &u0, &v0, &u1, &v1);
        float x0 = BIGJOB_X + 11 * VS, x1 = BIGJOB_X - 11 * VS, y0 = 44 * VS, y1 = 7 * VS, z = BIGJOB_Z - 1.3f * VS;
        float p[4][3] = { { x0, y0, z }, { x1, y0, z }, { x1, y1, z }, { x0, y1, z } }, c[4][3];
        float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
        for (int k = 0; k < 4; k++) for (int i = 0; i < 3; i++) c[k][i] = s->outside[i] < 0.62f ? 0.62f : s->outside[i];
        meshQuadC(TEX_BOARD, p, uv, c);
    }
    // the crystal turns over the roof; ready to claim: it rises, glows and throws sparks
    float t = (float)s->frame, y = (47 + 31) * VS + (s->bigJobReady ? 0.10f : 0.02f) * sinf(t * 0.045f) + (s->bigJobReady ? 0.15f : 0.0f);
    VoxXf xf;
    voxXfIdent(&xf);
    voxXfTrans(&xf, BIGJOB_X, y, BIGJOB_Z);
    voxXfRotY(&xf, t * (s->bigJobReady ? 0.045f : 0.015f));
    voxXfScale(&xf, VS * 0.9f);
    voxSetBatch(TEX_VOXW);
    voxDraw(&mesh, qStar, qEnd, &xf, s->bigJobReady ? lit : DAY, s->outside);
    voxSetBatch(TEX_MISC);
    if (s->bigJobReady) {
        float k = 0.75f + 0.25f * sinf(t * 0.08f), gc[3] = { 0.62f * k, 0.42f * k, 0.95f * k };
        if (s->night) c3pSprite(MT_GLOW, BIGJOB_X, y, BIGJOB_Z, 1.9f, gc);     // (it would only darken a bright sky)
        for (int i = 0; i < 5; i++) {
            float ph = fmodf(t * 0.011f + i * 0.2f, 1.0f), a = i * 2.51f + t * 0.02f, f = ph < 0.5f ? ph * 2 : 2 - ph * 2;
            float sc[3] = { 0.95f * f, 0.8f * f, 1.0f * f };
            c3pSprite(MT_SPARK, BIGJOB_X + cosf(a) * (0.35f + 0.5f * ph), y - 0.4f + ph * 1.1f, BIGJOB_Z + sinf(a) * (0.35f + 0.5f * ph), 0.24f, sc);
        }
    }
    if (s->night) {
        float gc[3] = { 0.55f, 0.42f, 0.2f };
        for (int i = -1; i <= 1; i += 2) c3pSprite(MT_GLOW, BIGJOB_X + i * 20.5f * VS, 33.5f * VS, BIGJOB_Z - 0.05f, 0.95f, gc);
    }
}

bool bigJob3dSolid(float x, float z) {
    return x > BIGJOB_X - 1.15f && x < BIGJOB_X + 0.95f && z > BIGJOB_Z - 0.55f && z < BIGJOB_Z + 0.5f;
}
bool bigJob3dKeepClear(float x, float z) {
    return x > BIGJOB_X - 1.6f && x < BIGJOB_X + 1.5f && z > BIGJOB_Z - 1.3f && z < BIGJOB_Z + 1.2f;
}
#ifdef DECO_STATS
#include <stdio.h>
void bigJob3dStats(void) { if (!built) build(); printf("  Big Job post: %d + %d roof + %d crystal quads\n", qRoof, qStar - qRoof, qEnd - qStar); }
#endif
