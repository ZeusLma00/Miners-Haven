// Animated 3D Worlds Portal and Rebirth portal. See portals3d.h.
// Built in 2D-art pixels (1 px = 1/14 unit) with the same sizes, colors and
// timings as scenery.c, so they read as the 2D portals stood up in 3D.
// Model space: x = across (the viewer's left is +x), y = up from the ground,
// the front faces -z and depth runs toward +z.
#include "portals3d.h"
#include "vox3d.h"
#include "c3parts.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define PX (1.0f / 14.0f)

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

enum { P_STONE = 1, P_MORTAR, P_HILITE, P_LINTEL, P_CAP, P_KEY, P_GEM, P_BACK, P_CART, P_CARTRIM, P_ORE, P_WHEEL, P_PLINTH,
       T_STEP1, T_STEP2, T_STEP3, T_HI1, T_HI2, T_HI3, T_PED, T_PEDHI, T_RING, T_RIM, T_KEY, T_GEM, T_GEMHI, NUM_PC };
static VoxCol PAL[NUM_PC];
static void pc(int i, int r, int g, int b, int glow) { PAL[i].r = (unsigned char)r; PAL[i].g = (unsigned char)g; PAL[i].b = (unsigned char)b; PAL[i].glow = (unsigned char)glow; }

#define PQ 1400
static VoxQuad quads[PQ];
static VoxMesh mesh = { quads, 0, PQ };
static int wq0, wq1, tq0, tq1;
static bool built;

// voxels are 2 px; helpers take voxel coordinates relative to the model origin (grid offset)
static int OX, OY, OZ;
static void Bx(int x0, int y0, int z0, int x1, int y1, int z1, int c) { voxBox(x0 - OX, y0 - OY, z0 - OZ, x1 - OX, y1 - OY, z1 - OZ, c); }
static void Vx(int x, int y, int z, int c) { voxSet(x - OX, y - OY, z - OZ, c); }
static int  Gx(int x, int y, int z) { return voxGet(x - OX, y - OY, z - OZ); }

static void build(void) {
    pc(P_STONE, 118, 112, 118, 0); pc(P_MORTAR, 90, 84, 92, 0); pc(P_HILITE, 140, 134, 140, 0); pc(P_LINTEL, 128, 120, 128, 0);
    pc(P_CAP, 108, 100, 108, 0); pc(P_KEY, 200, 60, 50, 0); pc(P_GEM, 255, 140, 120, 1); pc(P_BACK, 30, 6, 6, 1);
    pc(P_CART, 90, 92, 100, 0); pc(P_CARTRIM, 120, 122, 132, 0); pc(P_ORE, 160, 110, 60, 0); pc(P_WHEEL, 40, 40, 44, 0); pc(P_PLINTH, 100, 95, 102, 0);
    pc(T_STEP1, 96, 80, 120, 0); pc(T_STEP2, 112, 94, 138, 0); pc(T_STEP3, 126, 106, 152, 0);
    pc(T_HI1, 124, 108, 150, 0); pc(T_HI2, 140, 122, 166, 0); pc(T_HI3, 156, 136, 182, 0);
    pc(T_PED, 120, 100, 150, 0); pc(T_PEDHI, 150, 130, 180, 0); pc(T_RING, 120, 100, 150, 0); pc(T_RIM, 150, 130, 180, 0);
    pc(T_KEY, 120, 100, 150, 0); pc(T_GEM, 255, 140, 255, 1); pc(T_GEMHI, 255, 255, 255, 1);

    // ---- Worlds Portal: arch 30 x 35 voxels, 6 deep; the mine cart on the viewer's left ----
    OX = -24; OY = 0; OZ = -2;
    voxBegin(48, 36, 10);
    for (int s = 0; s < 2; s++) {
        int x0 = s ? -14 : 8;                                       // pillars (2D x0+2 and x0+46, mirrored)
        Bx(x0 - 1, 0, -1, x0 + 7, 2, 7, P_PLINTH);
        Bx(x0, 0, 0, x0 + 6, 28, 6, P_STONE);
        static const int MORTAR[6] = { 2, 7, 11, 16, 20, 25 };
        for (int j = 0; j < 6; j++)
            for (int z = 0; z < 6; z++) for (int x = x0; x < x0 + 6; x++)
                if (x == x0 || x == x0 + 5 || z == 0 || z == 5) Vx(x, MORTAR[j], z, P_MORTAR);
        for (int y = 2; y < 28; y++) if (Gx(x0 + 5, y, 0) == P_STONE) { Vx(x0 + 5, y, 0, P_HILITE); for (int z = 0; z < 6; z++) if (Gx(x0 + 5, y, z) == P_STONE) Vx(x0 + 5, y, z, P_HILITE); }
    }
    Bx(-15, 26, 0, 15, 33, 6, P_LINTEL);
    Bx(-12, 33, 1, 12, 35, 5, P_CAP);
    Bx(-2, 28, -1, 2, 34, 6, P_KEY);
    Bx(-1, 30, -2, 1, 32, -1, P_GEM);
    Bx(-8, 0, 5, 8, 26, 6, P_BACK);                                 // the deep red inside the gateway
    // mine cart (2D: left of the arch, here on the viewer's left = +x)
    Bx(16, 1, 0, 23, 5, 5, P_CART); Bx(16, 4, 0, 23, 5, 5, P_CARTRIM);
    Bx(17, 5, 1, 22, 6, 4, P_ORE); Bx(18, 6, 2, 21, 7, 3, P_ORE);
    Bx(17, 0, -1, 19, 2, 0, P_WHEEL); Bx(20, 0, -1, 22, 2, 0, P_WHEEL); Bx(17, 0, 5, 19, 2, 6, P_WHEEL); Bx(20, 0, 5, 22, 2, 6, P_WHEEL);
    wq0 = mesh.n;
    voxMesh(&mesh, OX * 2.0f, OY * 2.0f, OZ * 2.0f, 2.0f);
    wq1 = mesh.n;

    // ---- Rebirth portal: steps, pedestal, the stone ring, keystone ----
    OX = -13; OY = 0; OZ = -2;
    voxBegin(26, 34, 13);
    Bx(-12, 0, -1, 12, 2, 10, T_STEP1); Bx(-12, 1, -1, 12, 2, 10, T_HI1);
    Bx(-10, 2, 0, 10, 4, 9, T_STEP2);   Bx(-10, 3, 0, 10, 4, 9, T_HI2);
    Bx(-7, 4, 1, 7, 7, 8, T_STEP3);     Bx(-7, 6, 1, 7, 7, 8, T_HI3);
    Bx(-4, 7, 2, 4, 11, 7, T_PED);      Bx(2, 7, 2, 4, 11, 7, T_PEDHI);
    for (int y = 8; y < 32; y++)
        for (int x = -12; x < 12; x++) {
            float dx = x + 0.5f, dy = y + 0.5f - 20.0f, r = sqrtf(dx * dx + dy * dy);
            if (r >= 10.0f && r < 11.2f) Bx(x, y, 1, x + 1, y + 1, 8, T_RIM);
            else if (r >= 8.5f && r < 10.0f) Bx(x, y, 2, x + 1, y + 1, 7, T_RING);
        }
    Bx(-2, 29, 1, 2, 33, 8, T_KEY);
    Bx(-1, 30, 0, 1, 32, 1, T_GEM); Vx(0, 31, -1, T_GEMHI);
    tq0 = mesh.n;
    voxMesh(&mesh, OX * 2.0f, OY * 2.0f, OZ * 2.0f, 2.0f);
    tq1 = mesh.n;
    built = true;
}

// model px -> world
static VoxXf XF;
static void toW(float x, float y, float z, float out[3]) { float p[3] = { x, y, z }; voxXfApply(&XF, p, out); }
static void glowBox(float x, float y, float z, float hx, float hy, float hz, const float rgb[3]) {
    // an axis box in model px, glowing; drawn as its front face + top (they are thin)
    float p[4][3];
    toW(x - hx, y + hy, z - hz, p[0]); toW(x + hx, y + hy, z - hz, p[1]); toW(x + hx, y - hy, z - hz, p[2]); toW(x - hx, y - hy, z - hz, p[3]);
    voxGlowQuad(p, rgb);
    toW(x - hx, y + hy, z - hz, p[0]); toW(x + hx, y + hy, z - hz, p[1]); toW(x + hx, y + hy, z + hz, p[2]); toW(x - hx, y + hy, z + hz, p[3]);
    voxGlowQuad(p, rgb);
}
static void glowCubeM(float x, float y, float z, float half, const float rgb[3]) {
    float c[3];
    toW(x, y, z, c);
    voxGlowCube(c, half * PX, rgb);
}

void portals3dDrawVortex(const float center[3], const float right[3], const float up[3], const float normal[3],
                         float radius, int frame, const float camEye[3]) {
    voxFrame(camEye);
    float pulse = 0.5f + 0.5f * sinf(frame * 0.08f);
    float k = radius / 17.0f;                                       // 2D px -> world units at this size
    // point on the vortex: (a, b) across in 2D px, d = depth into the portal (px, + = deeper)
    #define VP(out, a, b, d) do { for (int _i = 0; _i < 3; _i++) out[_i] = center[_i] + (right[_i] * (a) + up[_i] * (b) - normal[_i] * (d)) * k; } while (0)
    float core[3] = { 26 / 255.0f, 6 / 255.0f, 46 / 255.0f };
    const int SEG = 16;
    for (int i = 0; i < SEG; i++) {                                 // the dark disc, sunk 7 px in
        float a0 = i * 2 * M_PI / SEG, a1 = (i + 1) * 2 * M_PI / SEG;
        float p[4][3];
        VP(p[0], 0, 0, 7.5f); VP(p[1], 0, 0, 7.5f);
        VP(p[2], cosf(a0) * 17, sinf(a0) * 17, 6.0f); VP(p[3], cosf(a1) * 17, sinf(a1) * 17, 6.0f);
        voxGlowQuad(p, core);
    }
    for (int arm = 0; arm < 3; arm++)                               // spiral arms: dots sinking toward the middle
        for (int j = 0; j < 14; j++) {
            float t = j / 14.0f;
            float a = frame * 0.09f + arm * 2.094f + t * 4.2f;
            float rad = 2 + t * 14;
            float rgb[3] = { lerpf(255, 120, t) / 255.0f, lerpf(220, 50, t) / 255.0f, 1.0f };
            float c[3];
            VP(c, -cosf(a) * rad, -sinf(a) * rad, lerpf(6.8f, 2.5f, t));
            voxGlowCube(c, 1.1f * k, rgb);
        }
    float hot[3] = { 1.0f, 230 / 255.0f, 1.0f };
    float cr = (4 + 2 * pulse);
    for (int i = 0; i < 8; i++) {                                   // pulsing core
        float a0 = i * 2 * M_PI / 8, a1 = (i + 1) * 2 * M_PI / 8;
        float p[4][3];
        VP(p[0], 0, 0, 5.5f); VP(p[1], 0, 0, 5.5f);
        VP(p[2], cosf(a0) * cr, sinf(a0) * cr, 5.5f); VP(p[3], cosf(a1) * cr, sinf(a1) * cr, 5.5f);
        voxGlowQuad(p, hot);
    }
    #undef VP
}

bool portals3dBuild(int which, float x, float z, int dir, const C3State* s) {
    // off screen: skip the whole portal (arch ~4.5 wide x 5 tall, plus its drifting embers/runes)
    if (!meshBoxView(x - 3.5f, -0.2f, z - 3.5f, x + 3.5f, 6.5f, z + 3.5f)) return true;
    if (!built) build();
    float eye[3], rx, rz;
    c3pCamera(eye, &rx, &rz);
    voxFrame(eye);
    static const float NX[4] = { 0, 1, 0, -1 }, NZ[4] = { 1, 0, -1, 0 };
    float nx = NX[dir & 3], nz = NZ[dir & 3];
    float yaw = atan2f(-nx, -nz);                                   // model front (-z) faces the way the facade did
    voxXfIdent(&XF);
    voxXfTrans(&XF, x, 0, z);
    voxXfRotY(&XF, yaw);
    voxXfScale(&XF, PX);
    int f = s->frame;
    float L[3];
    c3pLight(x, 2.0f, z, 1.0f, L);
    if (which == 0) {
        // Worlds Portal: the arch is built centered on x = 0, so it sits square on the path stub (cart beside it)
        voxDraw(&mesh, wq0, wq1, &XF, PAL, L);
        // the swirl: 9 bands drifting side to side, layered at three depths
        float glowA = (40 + 30 * sinf(f * 0.05f)) / 255.0f;
        float back[3] = { lerpf(30, 255, glowA) / 255.0f, lerpf(6, 60, glowA) / 255.0f, lerpf(6, 30, glowA) / 255.0f };
        {
            float p[4][3];
            toW(16, 52, 9.5f, p[0]); toW(-16, 52, 9.5f, p[1]); toW(-16, 0.2f, 9.5f, p[2]); toW(16, 0.2f, 9.5f, p[3]);
            voxGlowQuad(p, back);
        }
        for (int i = 0; i < 9; i++) {
            float off = 6.0f * sinf(f * 0.09f + i * 0.8f);
            float w = 24 - fabsf(off);
            float cx2 = -((18 + off + w * 0.5f) - 30);              // 2D x relative to the arch middle, mirrored
            float y = 51 - i * 6 - 1.5f;
            float rgb[3] = { 220 / 255.0f, (50 + i * 12) / 255.0f, 30 / 255.0f };
            glowBox(cx2, y, 3.0f + (i % 3) * 2.0f, w * 0.5f, 1.5f, 0.5f, rgb);
        }
        // the keystone gem pulses
        float g = 0.8f + 0.25f * sinf(f * 0.07f);
        float gem[3] = { g, g * 140 / 255.0f, g * 120 / 255.0f };
        glowCubeM(0, 62, -3.2f, 2.2f, gem);
        // embers drifting out of the gateway
        for (int i = 0; i < 6; i++) {
            float t = fmodf(f * 0.012f + i * 0.17f, 1.0f);
            float ex = (float)((int)(hsh(i + 5) % 24) - 12) + 3 * sinf(f * 0.04f + i);
            float rgb[3] = { 1.0f, 0.45f + 0.3f * (i & 1), 0.2f };
            glowCubeM(ex, 6 + t * 40, 6 - t * 16, 1.2f * (1 - t) + 0.3f, rgb);
        }
        return true;
    }
    // Rebirth portal
    voxDraw(&mesh, tq0, tq1, &XF, PAL, L);
    float pulse = 0.5f + 0.5f * sinf(f * 0.08f);
    {   // the vortex, recessed in the ring (40 px up, 9 px deep)
        float c[3], r[3], u[3], n[3], o[3];
        toW(0, 40, 2.5f * 2, c);
        toW(0, 0, 0, o);
        float a[3]; toW(-1, 0, 0, a); for (int i = 0; i < 3; i++) r[i] = (a[i] - o[i]) / PX;   // viewer's right
        toW(0, 1, 0, a); for (int i = 0; i < 3; i++) u[i] = (a[i] - o[i]) / PX;
        toW(0, 0, -1, a); for (int i = 0; i < 3; i++) n[i] = (a[i] - o[i]) / PX;
        portals3dDrawVortex(c, r, u, n, 17 * PX, f, eye);
    }
    // 8 runes on the ring, pulsing
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f;
        float ra = (140 + 115 * sinf(f * 0.07f + i * 0.9f)) / 255.0f;
        float rgb[3] = { 220 / 255.0f * ra + 0.08f, 150 / 255.0f * ra + 0.05f, ra + 0.1f };
        glowBox(-cosf(a) * 19.5f, 40 - sinf(a) * 19.5f, 1.2f, 1.5f, 1.5f, 0.6f, rgb);
    }
    // floating crystals either side: little bipyramids that bob and turn
    for (int sd = 0; sd < 2; sd++) {
        float cx2 = sd ? -21.5f : 21.5f, cy2 = 190 - (120 + 4.0f * sinf(f * 0.05f + sd * 3.0f)) - 5;
        float spin = f * 0.03f + sd;
        float top[3] = { 1.0f, 0.8f, 1.0f }, side1[3] = { 230 / 255.0f, 160 / 255.0f, 1.0f }, side2[3] = { 180 / 255.0f, 110 / 255.0f, 230 / 255.0f };
        for (int k = 0; k < 4; k++) {
            float a0 = spin + k * M_PI * 0.5f, a1 = a0 + M_PI * 0.5f;
            float e0[3] = { cx2 + cosf(a0) * 3, cy2, 8 + sinf(a0) * 3 }, e1[3] = { cx2 + cosf(a1) * 3, cy2, 8 + sinf(a1) * 3 };
            float p[4][3];
            toW(cx2, cy2 + 6, 8, p[0]); toW(cx2, cy2 + 6, 8, p[1]); toW(e1[0], e1[1], e1[2], p[2]); toW(e0[0], e0[1], e0[2], p[3]);
            voxGlowQuad(p, (k & 1) ? side1 : top);
            toW(cx2, cy2 - 5, 8, p[0]); toW(cx2, cy2 - 5, 8, p[1]); toW(e1[0], e1[1], e1[2], p[2]); toW(e0[0], e0[1], e0[2], p[3]);
            voxGlowQuad(p, (k & 1) ? side2 : side1);
        }
    }
    // keystone gem pulse
    {
        float g = 0.85f + 0.25f * pulse;
        float gem[3] = { g, g * 140 / 255.0f, g };
        glowCubeM(0, 62, -1.5f, 1.6f, gem);
    }
    // runes orbiting the ring on a tilted circle
    for (int i = 0; i < 3; i++) {
        float a = f * 0.03f + i * 2.094f;
        float rgb[3] = { 1.0f, 200 / 255.0f, 1.0f };
        glowCubeM(cosf(a) * 26, 30 - sinf(a) * 8, 8 + sinf(a) * 20, 1.8f, rgb);
    }
    // sparks rising out of the portal
    for (int i = 0; i < 5; i++) {
        float p = fmodf(f * 0.5f + i * 13.0f, 60.0f);
        float sx = -10 + (float)(hsh(i + 77) % 20) + 3.0f * sinf(f * 0.05f + i);
        float k = 1 - p / 60;
        float rgb[3] = { 230 / 255.0f, 170 / 255.0f, 1.0f };
        glowCubeM(-sx, 40 + p, 6, 1.1f * k + 0.2f, rgb);
    }
    return true;
}
