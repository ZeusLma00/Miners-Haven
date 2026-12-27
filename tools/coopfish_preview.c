// PC preview of co-op fishing in the 3D beta: the wide co-op dock, every
// player holding their rod (actors3d.c fishing pose) and each one's line,
// bobber, bite, reel and catch leap (fish3d_geom.c), over the real town from
// world3d_preview.c's software rasterizer. Build like actors3d_preview.c with
// this file instead, plus source/fish3d_geom.c + fishart.c:
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/coopfish_preview.c $S/fish3d_geom.c $S/fishart.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c \
//     $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/vox3d.c $S/actors3d.c \
//     $S/portals3d.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/boards3d.c $S/font_data.c $S/wall3d.c $S/wardrobe3d.c -lm -lz -o coopfish_preview
//   ./coopfish_preview outdir      (writes .ppm files)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "fish3d_types.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }

static F3Vtx fv[26000];
static F3Lists fl;
static Fish3DView VW;
static Fish3DState ME;
static F3Angler OTH[F3_MAX_OTHERS];
static const uint32_t WHITE = 0xFFFFFFFFu;
static Tex white = { &WHITE, 1, 1, false };

static void drawRange(const F3Range* r, bool blend) {
    for (int i = r->start; i + 2 < r->start + r->count; i += 3) {
        Vtx3 t[3];
        for (int k = 0; k < 3; k++) {
            const F3Vtx* q = &fv[i + k];
            t[k].x = q->x; t[k].y = q->y; t[k].z = q->z; t[k].u = 0.5f; t[k].v = 0.5f; t[k].r = q->r; t[k].g = q->g; t[k].b = q->b;
        }
        const Vtx3* p[3] = { &t[0], &t[1], &t[2] };
        drawTri(p, &white, blend);
    }
}

static void viewAxes(float r[3], float u[3]) {   // rows of V (camera right / up)
    r[0] = V[0]; r[1] = V[1]; r[2] = V[2]; u[0] = V[4]; u[1] = V[5]; u[2] = V[6];
}

// one frame of the world + actors + fishing; writes it when name != NULL
static void frame(C3State* s, C3Camera* fixedCam, const char* dir, const char* name) {
    s->frame++;
    VW.frame = s->frame;
    C3Camera cam;
    c3Camera(s, &cam);
    if (fixedCam) { memcpy(cam.eye, fixedCam->eye, sizeof cam.eye); cam.yaw = fixedCam->yaw; cam.pitch = fixedCam->pitch; }
    setCamera(&cam);
    float r[3], u[3];
    viewAxes(r, u);
    c3Build(s, &cam, rects);
    f3Build(fv, 26000, &VW, &ME, OTH, r, u, &fl);
    if (!name) return;
    skyRects = 0;
    drawSky3D(cam.yaw, cam.pitch, 0.0f, s->frame);
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    fogNear = cam.fogNear; fogFar = cam.fogFar;
    memcpy(fogC, cam.fogColor, sizeof fogC);
    fogOn = false; drawBatch(TEX_SKYLINE, false);
    fogOn = true;
    for (int t = 0; t < NUM_TEX3; t++) if (t != TEX_SKYLINE && t != TEX_WATER) drawBatch(t, false);
    fogOn = false;
    drawRange(&fl.underOpaque, false); drawRange(&fl.underAlpha, true);
    fogOn = true;
    drawBatch(TEX_WATER, true);
    fogOn = false;
    drawRange(&fl.overOpaque, false); drawRange(&fl.overAlpha, true);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    printf("%-26s fish verts %d\n", name, fl.total);
}

static void camAt(C3Camera* c, float x, float y, float z, float tx, float ty, float tz) {
    c->eye[0] = x; c->eye[1] = y; c->eye[2] = z;
    float dx = tx - x, dy = ty - y, dz = tz - z;
    c->yaw = atan2f(-dx, -dz);
    c->pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
}

static void fishState(Fish3DState* f, int state, int species, int r, int g, int b, bool drip) {
    f->active = true; f->state = state; f->timer = 30; f->species = species; f->showSp = -1;
    f->r = r; f->g = g; f->b = b; f->drip = drip;
    f->fishPos = 0.55f; f->fishVel = 0.002f; f->zonePos = 0.4f; f->zoneW = 0.25f; f->progress = 0.6f;
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    s.floor = 3; fillFloor(3, 1, 40);
    s.pets[0] = s.pets[1] = -1;
    int look[4] = { 0, 0, 0, -2 }, mate[4] = { 2, 4, 5, 4 };
    actors3dSetLook(look, mate);
    c3ResetPlayer();
    c3p.thirdPerson = true;
    VW.waterY = -0.25f; VW.world = 0; VW.light[0] = VW.light[1] = VW.light[2] = 1;

    // ---- solo: you fishing at the end of the plain dock ----
    s.bigDock = false; s.fishing = true;
    c3PlaceAtDock(-1);
    c3DockSpot(-1, &VW.dockX, &VW.dockY, &VW.dockZ, &VW.yaw);
    fishState(&ME, F3_WAIT, -1, 0, 0, 0, false);
    ME.castDist = 4.5f; ME.castSide = 0.4f; ME.timer = 200;
    for (int i = 0; i < 40; i++) frame(&s, NULL, dir, NULL);
    C3Camera c;
    camAt(&c, VW.dockX + 1.6f, 1.3f, VW.dockZ + 1.9f, VW.dockX + 0.1f, 0.8f, VW.dockZ);
    frame(&s, &c, dir, "cf_1_solo_hands_side");
    camAt(&c, VW.dockX - 2.4f, 2.2f, VW.dockZ + 1.6f, VW.dockX + 3.5f, -0.2f, VW.dockZ);
    frame(&s, &c, dir, "cf_2_solo_over_shoulder");
    camAt(&c, VW.dockX + 2.2f, 1.4f, VW.dockZ - 0.6f, VW.dockX, 0.9f, VW.dockZ);
    frame(&s, &c, dir, "cf_3_solo_front");

    // ---- co-op: the wide dock, 4 players at their spots ----
    s.bigDock = true; VW.crowded = true;
    c3PlaceAtDock(0);
    c3DockSpot(0, &VW.dockX, &VW.dockY, &VW.dockZ, &VW.yaw);
    fishState(&ME, F3_WAIT, -1, 0, 0, 0, false);
    ME.castDist = 4.0f; ME.castSide = 0.2f; ME.timer = 200;
    int looks[3][4] = { { 2, 4, 5, 4 }, { 4, 2, 1, -3 }, { 5, 6, 3, 2 } };
    for (int i = 0; i < 3; i++) {
        float y;
        C3Mate* m = &s.mate[i];
        memset(m, 0, sizeof *m);
        m->on = true; m->fishing = true; m->cx = m->cy = -1;
        c3DockSpot(i + 1, &m->x, &y, &m->z, &m->yaw);
        memcpy(m->look, looks[i], sizeof m->look);
        OTH[i].x = m->x; OTH[i].z = m->z; OTH[i].yaw = m->yaw; OTH[i].y = c3DeckLift(&s, m->x, m->z);
    }
    actors3dSetLook(look, looks[0]);
    // mate 0 (red): a bite; mate 1 (green): reeling a Drip fish; mate 2 (purple): reeling, then lands it
    fishState(&OTH[0].s, F3_BITE, -1, 0, 0, 0, false); OTH[0].s.castDist = 3.6f; OTH[0].s.castSide = -0.3f;
    fishState(&OTH[1].s, F3_REEL, 3, 230, 120, 60, true); OTH[1].s.castDist = 4.6f; OTH[1].s.castSide = 0.1f;
    fishState(&OTH[2].s, F3_REEL, 5, 90, 160, 230, false); OTH[2].s.castDist = 3.8f; OTH[2].s.castSide = 0.3f;
    for (int i = 0; i < 40; i++) frame(&s, NULL, dir, NULL);
    OTH[2].s.state = F3_DONE; OTH[2].s.landed++;                    // the purple player lands a fish
    for (int i = 0; i < 20; i++) frame(&s, NULL, dir, NULL);
    camAt(&c, 19.5f, 3.2f, 20.0f, 26.0f, 0.3f, 14.0f);
    frame(&s, &c, dir, "cf_4_coop_dock_overview");
    for (int i = 0; i < 40; i++) frame(&s, NULL, dir, NULL);
    camAt(&c, 29.5f, 2.4f, 18.5f, 25.5f, 0.7f, 14.0f);
    frame(&s, &c, dir, "cf_5_coop_from_river");
    // your own fishing camera (over the shoulder) with the others beside you
    float e[3], t[3];
    for (int i = 0; i < 80; i++) { f3Camera(&VW, &ME, e, t); frame(&s, NULL, dir, NULL); }
    f3Camera(&VW, &ME, e, t);
    camAt(&c, e[0], e[1], e[2], t[0], t[1], t[2]);
    frame(&s, &c, dir, "cf_6_coop_your_fish_camera");
    // the dock with nobody fishing (walk-around view)
    s.fishing = false; ME.active = false;
    for (int i = 0; i < 3; i++) { s.mate[i].on = false; OTH[i].s.active = false; }
    c3p.x = 21.0f; c3p.z = 14.0f; c3p.yaw = -1.5708f;
    for (int i = 0; i < 10; i++) frame(&s, NULL, dir, NULL);
    camAt(&c, 20.0f, 4.5f, 19.0f, 25.0f, 0.0f, 14.0f);
    frame(&s, &c, dir, "cf_7_coop_dock_empty");
    return 0;
}
