// PC preview of the 3D Mine Cart (source/cart3d.c). Reuses world3d_preview.c's
// software rasterizer. Build (from the "3D MinersHaven" folder):
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/cart3d_preview.c \
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/vox3d.c $S/actors3d.c \
//     $S/portals3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/deco3d.c $S/celdeco3d.c $S/boards3d.c $S/font_data.c -lm -lz -o cart3d_preview
//   ./cart3d_preview outdir      (writes .ppm files)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "cart3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }

static void tick(C3State* s, int frames) {
    for (int i = 0; i < frames; i++) {
        s->frame++;
        c3Tick(s);
        if (c3p.riding) c3Move(s, 0, 0, false, false);
        C3Camera c; c3Camera(s, &c); c3Build(s, &c, rects);
    }
}
static void at(float x, float z, float yaw, float pitch) { c3p.x = x; c3p.z = z; c3p.yaw = yaw; c3p.pitch = pitch; }

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    s.floor = 3; fillFloor(3, 1, 40);
    s.pets[0] = -1; s.pets[1] = -1;
    s.hasCart = true; s.cartOn = true; s.cartFill = 0.55f;
    static const int ORES[3] = { 4, 8, 2 };                 // copper-ish, gold-ish, coal-ish from the 2D palette
    for (int i = 0; i < 3; i++) memcpy(s.cartOre[i], ORE_RGB[ORES[i]], 3);
    int look[4] = { 0, 0, 0, 0 }, mate[4] = { 2, 4, 5, 4 };
    actors3dSetLook(look, mate);
    c3ResetPlayer();
    c3p.thirdPerson = true;
    float home = cart3dHomeZ(&s);

    // the rails coming out of the cave mouth, the buffer stop
    at(-1.0f, 9.0f, 0.12f, -0.12f); tick(&s, 40);
    render(&s, dir, "cart3d_0_rails_from_town");

    // waiting at the dig face, half full (it fills as your backpack does)
    at(-0.6f, home + 0.6f, -0.35f, -0.28f); tick(&s, 60);
    render(&s, dir, "cart3d_1_waiting_at_dig");
    s.cartFill = 1.0f; at(-1.6f, home + 2.2f, -0.75f, -0.35f); tick(&s, 60);
    render(&s, dir, "cart3d_2_backpack_full");

    // auto-sell: it rolls up the tunnel to town...
    s.cartTrips++; tick(&s, 12);
    s.cartFill = 0.0f;
    at(0.0f, home + 0.8f, 3.1416f, -0.12f); tick(&s, 10);
    render(&s, dir, "cart3d_3_rolls_up_to_town");
    // ...tips the ore out by the cave mouth (coins sparkle)...
    at(-3.5f, 9.0f, -0.62f, -0.2f);
    tick(&s, 52 - 22 + 26);
    render(&s, dir, "cart3d_4_unloads_in_town");
    tick(&s, 12);
    render(&s, dir, "cart3d_4b_unloads_in_town");
    // ...and comes back down empty
    tick(&s, 200);

    // riding up to town
    at(1.0f, home + 1.4f, 3.1416f, -0.18f);
    c3p.riding = true; c3p.rideDir = 1.0f;
    tick(&s, 34);
    render(&s, dir, "cart3d_5_riding_up");
    c3p.thirdPerson = false; c3p.pitch = -0.35f;
    render(&s, dir, "cart3d_6_riding_first_person");
    c3p.thirdPerson = true;
    tick(&s, 200);                                        // off at the top, hop out; the cart rolls back down
    render(&s, dir, "cart3d_7_hopped_out_in_town");
    tick(&s, 200);

    // switched off (Select): the little stop sign
    s.cartOn = false; s.cartFill = 0.3f;
    at(-0.9f, home + 1.8f, -0.55f, -0.3f); tick(&s, 40);
    render(&s, dir, "cart3d_8_switched_off");
    s.cartOn = true;

    // co-op: one cart, your partner rides it
    s.partnerCart = true; s.partnerCartOn = true;
    s.partner = true; s.partnerX = CART3D_X; s.partnerZ = home + 1.0f; s.partnerYaw = 3.1416f;
    s.partnerRiding = true; s.partnerAnim = 4;
    at(-1.2f, home + 7.0f, 0.15f, -0.2f);
    for (int i = 0; i < 60; i++) { if (i > 20) s.partnerZ += 0.12f; tick(&s, 1); }
    render(&s, dir, "cart3d_9_coop_partner_rides");
    return 0;
}
