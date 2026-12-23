// PC preview of the cave entrances (entrance3d.c): every world by day and by night, from the front,
// both sides, up close and from the middle of the plaza.
//
//   gcc -O2 -w -DSCENERY_PREVIEW -Itools -Isource tools/entrance3d_preview.c (continued)
//     (every pure C game file world3d_preview.c needs, with entrance3d.c) -lm -o entrance3d_preview
//   ./entrance3d_preview outdir [worlds, e.g. 03] [views, e.g. fL]     (capital letter = night)
#include "cave3d.h"
static float EYE[5];                                  // where the picture is taken from: x, y, z, yaw, pitch
static void previewCamera(const C3State* s, C3Camera* cam) {
    c3Camera(s, cam);
    cam->eye[0] = EYE[0]; cam->eye[1] = EYE[1]; cam->eye[2] = EYE[2]; cam->yaw = EYE[3]; cam->pitch = EYE[4];
}
#define c3Camera previewCamera
#define main world3d_main
#include "world3d_preview.c"
#undef main
#include "boards3d.h"

int main(int argc, char** argv) {
    static const char* const NAME[5] = { "HAVEN", "CRIMSON", "FROST", "FUNGAL", "CELESTIAL" };
    static const struct { char key; float eye[5]; } VIEW[] = {
        { 'f', { 0, 2.6f, 13.0f, 0, 0.17f } },        { 'l', { -8.0f, 2.2f, 8.5f, -0.72f, 0.2f } }, { 'r', { 8.0f, 2.2f, 8.5f, 0.72f, 0.2f } },
        { 'n', { 0, 1.7f, 5.6f, 0, 0.18f } },         { 'u', { 0, 1.7f, 9.0f, 0, 0.5f } },           { 'p', { 0, 3.0f, 25.0f, 0, 0.06f } },
    };
    const char* dir = argc > 1 ? argv[1] : "."; const char* worlds = argc > 2 ? argv[2] : "01234"; const char* views = argc > 3 ? argv[3] : "fFlR";
    C3State s;
    c3Init(); blockArtInit(); boardsInit();
    tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
    for (const char* w = worlds; *w; w++) for (const char* v = views; *v; v++) {
        bool night = *v < 'a';
        int world = *w - '0', y0, y1;
        fakeMs = (night ? 900ull : 300ull) * 1000;
        setupWorld(world, &s);
        s.floor = 3; fillFloor(3, 1, 40); s.frame = 130; s.hasCart = s.cartOn = true; s.pets[0] = -1;
        boardsSetCaveSign(world, NAME[world], &y0, &y1);
        c3ResetPlayer(); c3p.z = 38;                   // out of the picture
        for (unsigned i = 0; i < sizeof VIEW / sizeof VIEW[0]; i++) if (VIEW[i].key == (night ? *v + 32 : *v)) memcpy(EYE, VIEW[i].eye, sizeof EYE);
        char name[32];
        snprintf(name, sizeof name, "entrance_%d%c", world, *v);
        render(&s, dir, name);
    }
    return 0;
}
