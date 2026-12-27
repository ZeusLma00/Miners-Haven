// PC preview of the voxel town decorations (deco3d.c, chase #38): every world by
// day and by night from a few spots (props, lamp posts, trees, bushes), as .ppm
// files (tools/world3d_preview.c does the drawing).
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/deco3d_preview.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/blockart_hd.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/portals3d.c \
//     $S/actors3d.c $S/vox3d.c $S/boards3d.c $S/font_data.c $S/wall3d.c $S/pets3d.c $S/fish3d_geom.c $S/wardrobe3d.c -lm -lz -o deco3d_preview
//   ./deco3d_preview outdir
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    static C3State s;
    static const char* WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    static const float VIEW[5][4] = {      // x, z, yaw, pitch
        { -4.0f, 4.6f, 0.55f, -0.18f },    // props by the cave mouth
        { -8.6f, 7.2f, 0.35f, -0.12f },    // lamp post + prop
        { -19.0f, 15.0f, 1.5708f, 0.05f }, // west fence: trees + bushes
        { 2.0f, 33.0f, 3.1416f, 0.08f },   // south: trees past the fence
        { 0.0f, 22.0f, 0.0f, 0.12f },      // the hill over the cave
    };
    for (int w = 0; w < 5; w++)
        for (int n = 0; n < 2; n++) {
            fakeMs = (n ? 900ull : 300ull) * 1000;
            setupWorld(w, &s);
            s.floor = 1; fillFloor(1, 2, 20); s.frame = 300;
            s.pets[0] = -1;
            for (int v = 0; v < 5; v++) {
                c3ResetPlayer();
                c3p.thirdPerson = false;
                c3p.x = VIEW[v][0]; c3p.z = VIEW[v][1]; c3p.yaw = VIEW[v][2]; c3p.pitch = VIEW[v][3];
                char name[64];
                snprintf(name, sizeof name, "deco_%d%s_%s_v%d", w, n ? "n" : "d", WN[w], v);
                render(&s, dir, name);
            }
        }
    return 0;
}
