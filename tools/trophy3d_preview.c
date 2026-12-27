// PC preview of the Trophy Walk (trophy3d.c): the pedestals by the Hall of Fame and every trophy
// that can stand on them. Build like amb3d_preview.c (and source/trophy3d.c, keyart.c, pets3d.c, fishart.c, shops3d.c, shopkeep3d.c, toolmat3d.c, wx3d.c, bigjob3d.c, blockart_hd.c, blockart_cracks.c):
//   ./trophy3d_preview outdir              every trophy, from the menu's own camera
//   ./trophy3d_preview outdir walk [world] a mixed collection seen from the town
//   ./trophy3d_preview outdir film [world] [d|n] [step]  one whole turn, a picture every step frames: the two rows, then two trophies up close (the menu's view)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "trophy3d.h"
#include "fishart.h"

static C3State s;
static void put(int slot, int kind, int idx) {
    Trophy t;
    memset(&t, 0, sizeof t);
    t.kind = kind; t.idx = idx;
    trophy3dSet(slot, &t);
}
static void warmUp(const char* dir) {                     // one trophy is meshed a frame
    c3p.x = 10.5f; c3p.z = 26; c3p.yaw = 3.14159f; c3p.pitch = -0.05f;
    for (int f = 0; f < TROPHY_SLOTS + 2; f++) { render(&s, dir, "warmup"); s.frame++; }
}
int main(int argc, char** argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s outdir [walk [world]]\n", argv[0]); return 1; }
    const char* dir = argv[1];
    bool walk = argc > 2 && !strcmp(argv[2], "walk");
    char n[64];
    c3Init(); blockArtInit();
    bool film = argc > 2 && !strcmp(argv[2], "film");
    fakeMs = (film && argc > 4 && argv[4][0] == 'n' ? 900 : 300) * 1000ull;
    setupWorld(argc > 3 ? atoi(argv[3]) : 0, &s);
    s.floor = 1; fillFloor(1, 7, 20); s.frame = 1200; s.pets[0] = -1;
    c3ResetPlayer();
    if (walk) {
        static const int MIX[TROPHY_SLOTS][2] = { { TROPHY_BOSS, 1 }, { TROPHY_KEY, 2 }, { TROPHY_DRIP, 6 }, { TROPHY_PET, 3 }, { TROPHY_BOSS, 4 }, { TROPHY_KEY, 0 }, { TROPHY_DRIP, 11 }, { TROPHY_TOOL, 2 } };
        static const float AT[4][4] = { { 10.5f, 25, 3.14159f, 0 }, { 10.5f, 30.5f, 3.14159f, -0.05f }, { 8.8f, 33, 1.2f, -0.1f }, { 0, 20, 3.9f, 0 } };
        for (int i = 0; i < TROPHY_SLOTS; i++) put(i, MIX[i][0], MIX[i][1]);
        warmUp(dir);
        for (int q = 0; q < 4; q++) {
            c3p.x = AT[q][0]; c3p.z = AT[q][1]; c3p.yaw = AT[q][2]; c3p.pitch = AT[q][3]; c3p.thirdPerson = q == 1;
            snprintf(n, sizeof n, "walk%d", q); render(&s, dir, n);
        }
        return 0;
    }
    if (film) {
        static const int MIX[TROPHY_SLOTS][2] = { { TROPHY_BOSS, 4 }, { TROPHY_DRIP, 2 }, { TROPHY_KEY, 2 }, { TROPHY_PET, 0 }, { TROPHY_BOSS, 1 }, { TROPHY_KEY, 0 }, { TROPHY_TOOL, 9 }, { TROPHY_TOOL, 2 } };
        int step = argc > 5 ? atoi(argv[5]) : 6;
        for (int i = 0; i < TROPHY_SLOTS; i++) put(i, MIX[i][0], MIX[i][1]);
        warmUp(dir);
        noCrosshair = true;
        s.hideYou = true;
        for (int v = 0; v < 3; v++) for (int f = 0; f < 720; f += step) {
            float e[3] = { 10.5f, 1.9f, 29.4f }, t[3] = { 10.5f, 1.0f, 35.0f };
            if (v) { trophy3dCamera(v == 1 ? 1 : 5, e, t); for (int i = 0; i < 3; i += 2) e[i] += (e[i] - t[i]) * 0.25f; }
            c3p.x = e[0]; c3p.y = 0; c3p.z = e[2];
            C3Camera cam;
            c3Camera(&s, &cam);
            for (int i = 0; i < 3; i++) cam.eye[i] = e[i];
            cam.yaw = atan2f(e[0] - t[0], e[2] - t[2]); cam.pitch = atan2f(t[1] - e[1], hypotf(t[0] - e[0], t[2] - e[2]));
            fixedCam = &cam;
            s.frame = 1440 + f;
            snprintf(n, sizeof n, "film%d_%03d", v, f / step); render(&s, dir, n);
        }
        return 0;
    }
    static const int COUNT[NUM_TROPHY_KINDS] = { 5, 5, FISHART_COUNT, 18, 15 };
    s.hideYou = true;
    for (int k = 0; k < NUM_TROPHY_KINDS; k++)
        for (int first = 0; first < COUNT[k]; first += TROPHY_SLOTS) {
            for (int i = 0; i < TROPHY_SLOTS; i++) put(i, first + i < COUNT[k] ? k : TROPHY_NONE, first + i < COUNT[k] ? first + i : -1);
            warmUp(dir);
            for (int i = 0; i < TROPHY_SLOTS && first + i < COUNT[k]; i++) {
                float e[3], t[3];
                trophy3dCamera(i, e, t);
                c3p.x = e[0]; c3p.y = 0; c3p.z = e[2]; c3p.yaw = atan2f(e[0] - t[0], e[2] - t[2]); c3p.pitch = -0.27f;
                snprintf(n, sizeof n, "trophy%d_%02d", k, first + i); render(&s, dir, n);
            }
        }
    return 0;
}
