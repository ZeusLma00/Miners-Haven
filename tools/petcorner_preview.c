// PC preview of Willow's Pet Corner in every world (petcorner3d.c), by day and by night,
// using world3d_preview.c's software rasterizer.
//
//   S=source; gcc -O2 -w -DSCENERY_PREVIEW -Itools -I$S tools/petcorner_preview.c $(ls $S/*.c | grep -v -E \
//     '/(main|gfx3d|fish3d|room3d|room3d_tex|room3d_gpu|title|saveslots|settings|npcui|update|updcore|cacerts|patchnotes|ui|ui_data|hud|sound|net|coop|battery|townart|townart_data|rebmods|itemart|font)\.c$') \
//     -lm -o petcorner_preview
//   ./petcorner_preview outdir [world] [views]     (writes .ppm files; views = letters, default all)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
#include "boards3d.h"
#include "shops3d.h"

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int only = argc > 2 ? atoi(argv[2]) : -1;
    const char* want = argc > 3 ? argv[3] : "abcdefghijk";
    c3Init();
    blockArtInit();
    places3dInit();
    static const char* const WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    static const struct { char id; float x, z, yaw, pitch; bool night, third; } VIEW[] = {
        { 'a', -13.6f, 12.45f, 1.5708f, -0.02f, false, false },     // coming down the alley
        { 'b', -17.4f, 17.7f, 0.80f, -0.12f, false, false },        // the pen from the south
        { 'c', -17.3f, 8.2f, 2.15f, -0.10f, false, false },         // the pen from the north
        { 'd', -16.0f, 12.45f, 1.5708f, 0.0f, false, true },        // at the counter (third person)
        { 'e', -13.6f, 12.45f, 1.5708f, -0.02f, true, false },      // the alley at night
        { 'f', -17.4f, 17.7f, 0.80f, -0.12f, true, false },         // the pen at night
        { 'g', -19.6f, 18.6f, 0.45f, -0.25f, false, false },        // over the gate, looking in
        { 'h', -19.3f, 16.9f, 0.62f, -0.55f, false, false },        // the same from higher up
        { 'j', -20.6f, 15.2f, 1.25f, -0.62f, false, false },        // inside: the pool
        { 'k', -20.7f, 12.6f, 0.95f, -0.10f, false, false },        // inside: the pets' house
        { 'i', -17.0f, 13.2f, 1.4708f, -0.35f, false, false },      // Willow's counter from close by
    };
    for (int w = 0; w < 5; w++) {
        if (only >= 0 && w != only) continue;
        C3State s;
        for (int n = 0; n < 2; n++) {
            fakeMs = (n ? 900ull : 300ull) * 1000;
            setupWorld(w, &s);
            places3dSetWorld(w);
            boardsSetShopWorld(w, shops3dName(w), shops3dMotto(w), NULL, NULL);
            tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
            places3dSetPenPets(w * 3, 3);
            s.floor = 3; fillFloor(3, 1, 40);
            s.pets[0] = -1;
            c3ResetPlayer();
            c3p.x = -17; c3p.z = 12.45f;
            for (int f = 0; f < 420; f++) { s.frame = 100 + f; places3dTick(&s); }
            for (unsigned i = 0; i < sizeof VIEW / sizeof VIEW[0]; i++) {
                if (VIEW[i].night != (n == 1) || !strchr(want, VIEW[i].id)) continue;
                c3p.thirdPerson = VIEW[i].third; s.hideYou = !VIEW[i].third;
                c3p.x = VIEW[i].x; c3p.z = VIEW[i].z; c3p.y = VIEW[i].id == 'h' ? 1.7f : 0; c3p.yaw = VIEW[i].yaw; c3p.pitch = VIEW[i].pitch;
                char nm[64];
                snprintf(nm, sizeof nm, "pc%d_%s_%c", w, WN[w], VIEW[i].id);
                render(&s, dir, nm);
            }
        }
    }
    return 0;
}
