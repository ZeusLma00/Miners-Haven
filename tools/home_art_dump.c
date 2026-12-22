// Dumps the game's own voxel models for the HOME Menu icon and banner picture:
// the miner (Max, Miner Helmet, Classic Overalls, Diamond Pickaxe) with the
// real pickaxe swing, the Mine Cart, and the HD ore block pictures.
// assets/tools/icon_art.py reads the result.
//
// Built and run by assets/tools/make_home_art.sh. vox3d.c is compiled with
// -DvoxDraw=voxDrawGame and actors3d.c with -DmeshBoxView=bannerSeesAll
// (cart3d.c also with -Dc3pLight=bannerLight).
//
// How it works: every body part of a figure is one voxDraw() call (a range of
// quads and a transform). This file has its own voxDraw() that writes those
// calls down, so the banner gets the same parts and the same animation as the game.
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "cart3d.h"
#include "wardrobe3d.h"
#include "vox3d.h"

static FILE* out;
static int curFrame;
static struct { const VoxMesh* m; int q0, q1; } seen[64];
static int nSeen;
static bool grabbing;

static int partOf(const VoxMesh* m, int q0, int q1, const VoxCol* pal) {
    for (int i = 0; i < nSeen; i++) if (seen[i].m == m && seen[i].q0 == q0 && seen[i].q1 == q1) return i;
    seen[nSeen].m = m; seen[nSeen].q0 = q0; seen[nSeen].q1 = q1;
    fprintf(out, "part %d %d\n", nSeen, q1 - q0);
    for (int q = q0; q < q1; q++) {
        float p[4][3];
        const VoxCol* c = &pal[m->q[q].col];
        voxCorners(&m->q[q], p);
        fprintf(out, "q %d %d %d %d %d", c->r, c->g, c->b, c->glow, m->q[q].dir);
        for (int k = 0; k < 4; k++) fprintf(out, " %g %g %g", p[k][0], p[k][1], p[k][2]);
        fprintf(out, "\n");
    }
    return nSeen++;
}
void voxDraw(const VoxMesh* m, int q0, int q1, const VoxXf* xf, const VoxCol* pal, const float light[3]) {
    (void)light;
    if (!grabbing || q1 <= q0) return;
    int id = partOf(m, q0, q1, pal);
    fprintf(out, "x %d %d", curFrame, id);
    for (int i = 0; i < 9; i++) fprintf(out, " %.6g", xf->m[i]);
    for (int i = 0; i < 3; i++) fprintf(out, " %.6g", xf->t[i]);
    fprintf(out, "\n");
}

bool bannerSeesAll(float a, float b, float c, float d, float e, float f) { (void)a; (void)b; (void)c; (void)d; (void)e; (void)f; return true; }   // actors3d.c's meshBoxView
void bannerLight(float x, float y, float z, float k, float L[3]) { (void)x; (void)y; (void)z; (void)k; L[0] = L[1] = L[2] = 1; }   // cart3d.c's c3pLight

static float ramp(float t, float a, float b) { t = (t - a) / (b - a); t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }

// The banner's loop, 60 frames a second. icon_art.py picks a frame from it.
#define LOOP      240
#define SWING_LEN  28
static const int HITS[3] = { 30, 62, 94 };       // the third one breaks the block (same beat as the title intro)

static void minerPose(Miner3dPose* p, int f) {
    memset(p, 0, sizeof *p);
    p->yaw = -2.12f;                             // facing the block on the right, turned a little to the camera
    p->look[3] = -(2 + 3);                       // Diamond Pickaxe
    p->light[0] = p->light[1] = p->light[2] = 1;
    p->busy = f < 120 ? ramp(f, -14, 12) : 1.0f - ramp(f, 116, 134);
    if (f > 210) p->busy = ramp(f, LOOP - 14, LOOP + 12);
    for (int k = 0; k < 3; k++) {
        float sw = (f - HITS[k]) / (float)SWING_LEN + 0.36f;
        if (sw > 0 && sw < 1) p->swing = sw;
    }
    p->headPitch = -0.12f * p->busy + 0.22f * (ramp(f, 118, 134) - ramp(f, 196, 222));
    for (int k = 0; k < 2; k++) {                // two happy hops when the gem pops out
        float t = (f - (132 + k * 26)) / 24.0f;
        if (t > 0 && t < 1) { p->y = 0.30f * 4 * t * (1 - t); p->air = true; }
    }
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    char path[512];
    c3Init(); blockArtInit();
    C3State s; fakeMs = 300ull * 1000;
    setupWorld(0, &s); fillFloor(3, 1, 40);
    const float eye[3] = { 0, 1, 5 };
    snprintf(path, sizeof path, "%s/miner.txt", dir);
    out = fopen(path, "w");
    grabbing = true;
    for (curFrame = 0; curFrame < LOOP; curFrame++) {
        Miner3dPose p;
        minerPose(&p, curFrame);
        actors3dDrawMiner(&p, eye);
    }
    fclose(out);

    // the Mine Cart, full, wheels level
    snprintf(path, sizeof path, "%s/cart.txt", dir);
    out = fopen(path, "w");
    nSeen = 0; curFrame = 0;
    s.hasCart = s.cartOn = true; s.cartFill = 1.0f; s.room = ROOM_NONE;
    static const unsigned char LUMP[3][3] = { { 255, 0, 0 }, { 0, 255, 0 }, { 0, 0, 255 } };   // markers: icon_art.py picks the colors
    memcpy(s.cartOre, LUMP, sizeof LUMP);
    C3Camera cam;
    memset(&cam, 0, sizeof cam);
    grabbing = false;
    for (int i = 0; i < 400; i++) cart3dTick(&s);
    cam.eye[0] = CART3D_X; cam.eye[1] = 1; cam.eye[2] = cart3dZ() + 4; cam.fogFar = 100;
    fprintf(out, "origin %g 0 %g\n", CART3D_X, cart3dZ());
    grabbing = true;
    cart3dBuild(&s, &cam);
    fclose(out);

    // ore blocks: the HD tiles of the atlas (Haven's tint), 8 per row, cracks after the ores
    snprintf(path, sizeof path, "%s/ores.rgba", dir);
    out = fopen(path, "wb");
    const unsigned* px = blockArtPixels();
    for (int y = 0; y < 192; y++)
        for (int x = 0; x < 256; x++) {
            unsigned c = px[y * BLOCKART_W + BLOCKART_HD_X0 + x];
            unsigned char b[4] = { c >> 24, c >> 16, c >> 8, c };
            fwrite(b, 1, 4, out);
        }
    fclose(out);
    return 0;
}
