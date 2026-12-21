// PC preview of the pickaxe / drill animations (actors3d.c): a miner mining with crafted tool
// `tool` (0..17, or 18..28 a Wardrobe skin), frame by frame, holding the button down (a tap every 9 frames, like main.c's
// held mining), then letting go. Modes:
//   fp    first person, at the face of a cave floor, through the real c3Build pipeline
//   tp    third person, the same
//   side  the miner alone on a checker floor, from the right
//   q     the same from behind, three-quarters
//   front the same from the front, three-quarters
// Compiles against older sources too (no materials there), for before / after pictures.
// Build like toolmat3d_preview.c (same file list), then:
//   ./toolanim3d_preview outdir mode tool [frames]     (writes <mode><tool>_<frame>.ppm)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "vox3d.h"

// look[3] for tool model t: crafted tools 0..17 = -(2 + t), skins 18..28 = skin 1..11
#define LOOK_TOOL(t) ((t) < 18 ? -(2 + (t)) : (t) - 17)

static int TAPS[] = { 4, 13, 22, 31 };
#define NTAPS 4

// ---- fp / tp: the real game frame ----
static C3State S;
static void cave(int world, int floor) {
    fakeMs = 300ull * 1000;
    setupWorld(world, &S); S.floor = floor; fillFloor(floor, 1, 40);
    S.frame = 100;
    S.pets[0] = -1;
    c3ResetPlayer();
    c3p.z = -ENTRY_LEN - 5 * 2 + 1.5f; c3p.x = 0.5f; c3p.pitch = -0.1f; c3p.yaw = 0;
    S.targetCx = 6; S.targetCy = c3Row(1, 0);
}
static void caveSeq(const char* dir, const char* tag, int tool, bool fp, int n) {
    int look[4] = { 0, 1, 0, LOOK_TOOL(tool) };
    actors3dSetLook(look, NULL);
    c3p.thirdPerson = !fp;
    c3p.camDist = 1.6f;
    for (int f = 0; f < n; f++) {
        for (int i = 0; i < NTAPS; i++) if (TAPS[i] == f && c3p.swing <= 0) c3p.swing = 8;
        char nm[128]; snprintf(nm, sizeof nm, "%s_%02d", tag, f);
        render(&S, dir, nm);
        c3Tick(&S);
        S.frame++;
    }
}

// ---- side / q: the miner alone, posed by a copy of actors3d.c's walkerStep ----
typedef struct { float swing, from, busy, spin; int since; } Sim;
static float sm01(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * (3 - 2 * t); }
static void simStep(Sim* w, bool tap, bool drill) {
#ifdef VOX_MATS
    if (tap) { if (w->swing <= 0) { w->swing = 0.001f; w->from = 0; } else if (w->swing >= (drill ? 0.55f : 0.36f)) { w->from = w->swing; w->swing = 0.001f; } }
    if (w->swing > 0) { w->swing += 1.0f / 11.0f; if (w->swing >= 1.0f) { w->swing = 0; w->from = 0; } }
#else
    (void)drill;
    if (tap && (w->swing <= 0 || w->swing >= 0.55f)) w->swing = 0.001f;
    if (w->swing > 0) { w->swing += 1.0f / 11.0f; if (w->swing >= 1.0f) w->swing = 0; }
#endif
    if (tap) w->since = 0; else if (w->since < 999) w->since++;
    w->busy += ((w->since < 30 ? 1.0f : 0.0f) - w->busy) * (w->since < 30 ? 0.3f : 0.08f);
    w->spin += 0.05f + 0.75f * sm01(w->busy);
}
static void floorQuads(float cx, float cz, float r) {
    for (int i = -6; i < 6; i++) for (int k = -6; k < 6; k++) {
        float x0 = cx + i * r / 6, z0 = cz + k * r / 6, s = r / 6;
        float p[4][3] = { { x0, 0, z0 }, { x0 + s, 0, z0 }, { x0 + s, 0, z0 + s }, { x0, 0, z0 + s } };
        float c = ((i + k) & 1) ? 0.80f : 0.72f, rgb[3] = { c * 0.86f, c * 0.84f, c * 0.92f };
        voxGlowQuad(p, rgb);
    }
}
static void studioFrame(const char* dir, const char* name, const Miner3dPose* p, float d, float a, float h, float ty) {
    float tx = p->x, tz = p->z;
    float ex = tx - sinf(a) * d, ez = tz - cosf(a) * d, ey = ty + h;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3]; float t = y / (float)H;
        o[0] = (unsigned char)(58 + 40 * t); o[1] = (unsigned char)(66 + 38 * t); o[2] = (unsigned char)(92 + 30 * t);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    float eye[3] = { ex, ey, ez };
    meshReset(); meshNoView(); voxFrame(eye);
    floorQuads(0, 0, 4.0f);
    actors3dDrawMiner(p, eye);
    actors3dTickSparks();
    C3Camera cam; memset(&cam, 0, sizeof cam);
    cam.eye[0] = ex; cam.eye[1] = ey; cam.eye[2] = ez;
    cam.yaw = atan2f(-(tx - ex), -(tz - ez));
    cam.pitch = atan2f(ty - ey, sqrtf((tx - ex) * (tx - ex) + (tz - ez) * (tz - ez)));
    setCamera(&cam); fogOn = false; drawBatch(TEX_MISC, false);
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* fo = fopen(path, "wb"); fprintf(fo, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, fo); fclose(fo);
}
static void studioSeq(const char* dir, const char* tag, int tool, int n, float d, float a, float h) {
    Sim w; memset(&w, 0, sizeof w);
    w.since = 999;
    bool drill = tool >= 11 && tool < 18;
    for (int f = 0; f < n; f++) {
        bool tap = false;
        for (int i = 0; i < NTAPS; i++) if (TAPS[i] == f) tap = true;
        simStep(&w, tap, drill);
        Miner3dPose p; memset(&p, 0, sizeof p);
        p.swing = w.swing; p.busy = w.busy;
#ifdef VOX_MATS
        p.swingFrom = w.from; p.spin = w.spin;
#endif
        p.look[0] = 0; p.look[1] = 1; p.look[2] = 0; p.look[3] = LOOK_TOOL(tool);
        p.light[0] = p.light[1] = p.light[2] = 1.0f; p.frame = 100 + f;
        char nm[128]; snprintf(nm, sizeof nm, "%s_%02d", tag, f);
        studioFrame(dir, nm, &p, d, a, h, 0.9f);
    }
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    const char* mode = argc > 2 ? argv[2] : "fp";
    int tool = argc > 3 ? atoi(argv[3]) : 3, n = argc > 4 ? atoi(argv[4]) : 48;
    c3Init(); blockArtInit();
    cave(0, 3);
    char tag[64]; snprintf(tag, sizeof tag, "%s%02d", mode, tool);
    if (!strcmp(mode, "side")) studioSeq(dir, tag, tool, n, 2.0f, -1.5708f, 0.1f);
    else if (!strcmp(mode, "q")) studioSeq(dir, tag, tool, n, 2.0f, -2.5f, 0.45f);
    else if (!strcmp(mode, "front")) studioSeq(dir, tag, tool, n, 2.0f, -0.75f, 0.35f);
    else caveSeq(dir, tag, tool, !strcmp(mode, "fp"), n);
    return 0;
}
