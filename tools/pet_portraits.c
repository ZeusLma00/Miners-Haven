// Renders the town menus' portraits from the game's real 3D models, for tools/make_town_ui.py: the pets
// (pets3d.c), Willow and the traveling merchant (places3d.c). Reuses world3d_preview.c's rasterizer.
// make_town_ui.py builds and runs this by itself.
//   ./pet_portraits outdir        writes PET_FRAME.rgba, willow_FRAME.rgba and merchant_FRAME.rgba:
//                                 400 x 240 RGBA, clear where there is no model
#include "places3d.c"                       // first: its Willow and merchant are private to it
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "pets3d.h"
#include "vox3d.h"
#define SS 3                                 // each picture is SS x SS renders, a third of a pixel apart
static float acc[W * H * 4];
typedef struct { float x, z, yaw, turn, dist, mid, up; } Shot;     // where it stands, which way it faces; the camera around it
static void picture(const char* dir, const char* name, int k, const Shot* v, void (*draw)(int who, int k, const float eye[3]), int who) {
    float a = v->yaw + v->turn, fx = -sinf(a), fz = -cosf(a);     // yaw 0 faces -z
    C3Camera cam;
    memset(&cam, 0, sizeof cam);
    cam.eye[0] = v->x + fx * v->dist; cam.eye[1] = v->mid + v->up; cam.eye[2] = v->z + fz * v->dist;
    cam.yaw = atan2f(fx, fz); cam.pitch = atan2f(-v->up, v->dist);
    memset(acc, 0, sizeof acc);
    for (int s = 0; s < SS * SS; s++) {
        for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
        memset(fb, 0, sizeof fb);
        meshReset(); meshNoView(); voxFrame(cam.eye);
        draw(who, k, cam.eye);
        setCamera(&cam);
        P[2] += ((s % SS) + 0.5f - SS / 2.0f) / SS * 2 / W;      // sub-pixel shift, in clip space
        P[6] += ((s / SS) + 0.5f - SS / 2.0f) / SS * 2 / H;
        fogOn = false;
        for (int t = 0; t < NUM_TEX3; t++) if (t != TEX_SKYLINE && t != TEX_WATER) drawBatch(t, false);
        for (int i = 0; i < W * H; i++) if (zbuf[i] < 1e29f) {
            for (int c = 0; c < 3; c++) acc[i * 4 + c] += fb[i * 3 + c];
            acc[i * 4 + 3] += 1;
        }
    }
    static unsigned char out[W * H * 4];
    for (int i = 0; i < W * H; i++) {
        float n = acc[i * 4 + 3];
        for (int c = 0; c < 3; c++) out[i * 4 + c] = n > 0 ? (unsigned char)(acc[i * 4 + c] / n + 0.5f) : 0;
        out[i * 4 + 3] = (unsigned char)(n * 255 / (SS * SS) + 0.5f);
    }
    char path[512];
    snprintf(path, sizeof path, "%s/%s_%d.rgba", dir, name, k);
    FILE* f = fopen(path, "wb");
    if (!f) exit(1);
    fwrite(out, 1, sizeof out, f);
    fclose(f);
}
// k 0-2: standing / hovering, three moments apart. k 3: its attack pose
static void petPic(int pet, int k, const float eye[3]) {
    float L[3] = { 1.06f, 1.04f, 1.0f };
    pets3dDraw(pet, 0, 0, 0, 3.14159f, 0, k == 3 ? 7 : 0, k == 3 ? 47 : 40 + k * 9, ACC_NONE, -1, 0, L, eye);
}
// k 0: listening, 1: waving
static void npcPic(int who, int k, const float eye[3]) {
    (void)eye;
    static C3State s;
    frameNow = 60;
    npc[NPC_WILLOW].wave = merchWave = k ? 20 : 0;
    if (who) drawMerchant(&s); else drawWillow(0, 0, 3.14159f);
}
int main(int argc, char** argv) {
    static const float DIST[PETS3D_N] = { 1.55f, 1.75f, 1.95f, 1.70f, 1.65f, 1.75f, 1.75f, 1.75f, 1.65f, 1.55f, 1.40f, 2.10f, 1.80f, 1.75f, 1.95f };
    static const float MID[PETS3D_N]  = { 0.24f, 0.36f, 0.56f, 0.40f, 0.26f, 0.44f, 0.46f, 0.50f, 0.42f, 0.36f, 0.24f, 0.40f, 0.50f, 0.34f, 0.44f };
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit(); places3dInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s);
    for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC];
    {   // one frame of the town by day, so the people have light to stand in
        C3Camera cam;
        c3Camera(&s, &cam);
        c3Build(&s, &cam, rects);
    }
    for (int p = 0; p < PETS3D_N; p++) for (int k = 0; k < 4; k++) {
        Shot v = { 0, 0, 3.14159f, 0.5f, DIST[p], MID[p], 0.34f };
        char nm[8];
        snprintf(nm, sizeof nm, "%d", p);
        picture(dir, nm, k, &v, petPic, p);
    }
    for (int k = 0; k < 2; k++) {
        Shot w = { 0, 0, 3.14159f, -0.35f, 2.2f, 1.05f, 0.15f }, m = { MERCH_X, MERCH_Z, 1.5708f, -0.35f, 2.5f, 1.05f, 0.15f };
        picture(dir, "willow", k, &w, npcPic, 0);
        picture(dir, "merchant", k, &m, npcPic, 1);
    }
    return 0;
}
