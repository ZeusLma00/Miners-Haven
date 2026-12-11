// PC preview of the 3D miner, pets and portals (actors3d.c, portals3d.c).
// Reuses world3d_preview.c's software rasterizer. Build like world3d_preview
// (same file list, plus vox3d.c actors3d.c pets3d.c portals3d.c wardrobe3d.c
// places3d.c deco3d.c wall3d.c boards3d.c font_data.c), with this file
// instead of tools/world3d_preview.c:
//   ./actors3d_preview outdir      (writes .ppm files)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }   // batches this preview has no texture for

static void shot(C3State* s, const char* dir, const char* name, float x, float z, float yaw, float pitch) {
    c3p.x = x; c3p.z = z; c3p.yaw = yaw; c3p.pitch = pitch;
    render(s, dir, name);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    s.floor = 3; fillFloor(3, 1, 40);
    s.pets[0] = 3; s.pets[1] = 4;
    int look[4] = { 0, 0, 0, 0 }, mate[4] = { 2, 4, 5, 4 };
    actors3dSetLook(look, mate);
    c3ResetPlayer();
    c3p.thirdPerson = true;
    // town: you from behind, then turned to face the camera
    s.frame = 10;
    for (int i = 0; i < 30; i++) { s.frame++; c3p.z -= 0.05f; c3p.walk += 0.05f; C3Camera c; c3Camera(&s, &c); c3Build(&s, &c, rects); }
    render(&s, dir, "a3d_1_walk_back");
    // the portals
    shot(&s, dir, "a3d_2_portals", 4, 12, -1.35f, 0.05f);
    shot(&s, dir, "a3d_3_worlds_portal", 7.0f, 8.0f, -1.5708f, 0.05f);
    shot(&s, dir, "a3d_4_rebirth_portal", 7.0f, 17.0f, -1.5708f, 0.1f);
    s.frame += 37;
    shot(&s, dir, "a3d_5_rebirth_portal_b", 7.0f, 17.0f, -1.5708f, 0.1f);
    // in the cave at the dig face: swinging, pets at their blocks
    float zf = -ENTRY_LEN - 5 * 2 + 1.6f;
    c3p.x = 0.5f; c3p.z = zf; c3p.yaw = 0; c3p.pitch = -0.1f;
    s.targetCx = 6; s.targetCy = c3Row(1, 0);
    for (int i = 0; i < 400; i++) {
        s.frame++;
        int cx, cy;
        for (int k = 0; k < 2; k++) {
            static int tx[2] = { -1, -1 }, ty[2];
            if (tx[k] < 0) { if (actors3dPetPick(k, &cx, &cy)) { tx[k] = cx; ty[k] = cy; } }
            if (tx[k] >= 0 && actors3dPetReady(k, tx[k], ty[k], false) && i % 30 == k * 15) actors3dPetHit(k);
        }
        if (i == 395) c3p.swing = 8;
        C3Camera c; c3Camera(&s, &c);
        if (i < 399) { c3Tick(&s); c3Build(&s, &c, rects); }
    }
    render(&s, dir, "a3d_6_dig_swing");
    c3p.swing = 3; c3Tick(&s); render(&s, dir, "a3d_7_dig_hit");
    // look back at the miner and the pets from in front
    c3p.yaw = 3.14159f; c3p.pitch = -0.25f; c3p.swing = 0;
    for (int i = 0; i < 50; i++) { s.frame++; C3Camera c; c3Camera(&s, &c); c3Build(&s, &c, rects); }
    c3p.yaw = 0.0f; c3p.z = zf + 4.0f; c3p.pitch = -0.15f;
    render(&s, dir, "a3d_8_pets_at_face");
    c3p.thirdPerson = false; c3p.z = zf; c3p.swing = 5; c3Tick(&s);
    render(&s, dir, "a3d_9_first_person");
    c3p.thirdPerson = true;
    // every character / hat close up in town
    setupWorld(0, &s); s.floor = 3; s.pets[0] = 0; s.pets[1] = 2;
    for (int ch = 0; ch < 7; ch++) {
        int lk[4] = { ch, (ch * 3 + 2) % 11, ch % 10, ch % 9 };
        actors3dSetLook(lk, mate);
        c3p.x = 0; c3p.z = 20; c3p.yaw = 0;
        for (int i = 0; i < 10; i++) { s.frame++; C3Camera c; c3Camera(&s, &c); c3Build(&s, &c, rects); }
        c3p.yaw = 3.14159f; c3p.pitch = -0.2f;
        char nm[64]; snprintf(nm, sizeof nm, "a3d_char_%d", ch);
        render(&s, dir, nm);
    }
    return 0;
}
