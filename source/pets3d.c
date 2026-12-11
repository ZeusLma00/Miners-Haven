// The 3D pets as detailed voxel models (1 voxel = 1/28 block). See pets3d.h.
//
// Model space: feet at y = 0, x = the pet's right, -z = the way it faces.
// Every part is painted into vox3d's scratch grid in model voxels, meshed
// relative to its pivot (where it bends), then meshed again at half
// resolution for the far-away copy. Right-side parts are written once and
// mirrored for the left side (MIR).
#include "pets3d.h"
#include "vox3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>
#ifdef PETS3D_DEBUG
#include <stdio.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define VPX (1.0f / 28.0f)
#define PET_QUADS 2000          // high + low detail, per pet
#define PET_PARTS 8
#define PET_PAL 20
#define LOD_DIST 7.0f           // farther than this from the camera: the half-resolution mesh

typedef struct { int q0, q1, l0, l1; float pv[3]; } PPart;
typedef struct {
    VoxQuad quads[PET_QUADS];
    VoxMesh mesh;
    PPart part[PET_PARTS];
    VoxCol pal[PET_PAL];
    int minZ;                   // the most forward voxel (reach)
    int hiQuads, loQuads;
    bool built;
} PetModel;
static PetModel petM[PETS3D_N];

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }

// ===================================================================
//  Part builder
// ===================================================================
static PetModel* CUR;
static int PX0, PY0, PZ0, PW, PH, PD;
static bool MIR;                                    // writing the left-side copy of a right-side part
static int mx(int x) { return MIR ? -1 - x : x; }

static void partBegin(int x0, int y0, int z0, int x1, int y1, int z1) {
    if (MIR) { int a = -x1, b = -x0; x0 = a; x1 = b; }
    PX0 = x0; PY0 = y0; PZ0 = z0; PW = x1 - x0; PH = y1 - y0; PD = z1 - z0;
    voxBegin(PW, PH, PD);
}
static void V(int x, int y, int z, int c) {
    x = mx(x);
    if (x < PX0 || y < PY0 || z < PZ0 || x >= PX0 + PW || y >= PY0 + PH || z >= PZ0 + PD) return;
    voxSet(x - PX0, y - PY0, z - PZ0, c);
    if (c && z < CUR->minZ) CUR->minZ = z;
}
static int Gt(int x, int y, int z) { x = mx(x); return voxGet(x - PX0, y - PY0, z - PZ0); }
static void B(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) V(x, y, z, c);
}
static void Rc(int x0, int y0, int z0, int x1, int y1, int z1, int c) {          // recolor solid voxels in a box
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) if (Gt(x, y, z)) V(x, y, z, c);
}
static void RcIf(int x0, int y0, int z0, int x1, int y1, int z1, int from, int c) {   // recolor one color in a box
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) if (Gt(x, y, z) == from) V(x, y, z, c);
}
// a box with rounded edges and corners (radius rad), only rows y >= ymin: big flat faces
// mesh into few quads, so bodies stay cheap while still looking soft
static void RBoxC(float x0, float y0, float z0, float x1, float y1, float z1, float rad, int ymin, int c) {
    for (int y = (int)floorf(y0); y < (int)ceilf(y1); y++) {
        if (y < ymin) continue;
        for (int z = (int)floorf(z0); z < (int)ceilf(z1); z++)
            for (int x = (int)floorf(x0); x < (int)ceilf(x1); x++) {
                float p[3] = { x + 0.5f, y + 0.5f, z + 0.5f }, lo[3] = { x0 + rad, y0 + rad, z0 + rad }, hi[3] = { x1 - rad, y1 - rad, z1 - rad };
                float d2 = 0;
                for (int k = 0; k < 3; k++) {
                    if (p[k] < (k == 0 ? x0 : k == 1 ? y0 : z0) || p[k] > (k == 0 ? x1 : k == 1 ? y1 : z1)) { d2 = 1e9f; break; }
                    float q = p[k] < lo[k] ? lo[k] - p[k] : p[k] > hi[k] ? p[k] - hi[k] : 0;
                    d2 += q * q;
                }
                if (d2 <= rad * rad) V(x, y, z, c);
            }
    }
}
static void RBox(float x0, float y0, float z0, float x1, float y1, float z1, float rad, int c) { RBoxC(x0, y0, z0, x1, y1, z1, rad, -999, c); }
// paint the front-most solid voxel at (x, y) (faces, eyes, noses on round heads)
static int front(int x, int y, int c) {
    for (int z = PZ0; z < PZ0 + PD; z++) if (Gt(x, y, z)) { V(x, y, z, c); return z; }
    return 999;
}
static void frontRow(int x0, int x1, int y, int c) { for (int x = x0; x < x1; x++) front(x, y, c); }
static int topY(int x, int z) {
    for (int y = PY0 + PH - 1; y >= PY0; y--) if (Gt(x, y, z)) return y;
    return -999;
}
static void line(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    int n = abs(x1 - x0); if (abs(y1 - y0) > n) n = abs(y1 - y0); if (abs(z1 - z0) > n) n = abs(z1 - z0);
    if (n == 0) { V(x0, y0, z0, c); return; }
    for (int i = 0; i <= n; i++)
        V((int)floorf(x0 + (x1 - x0) * (float)i / n + 0.5f), (int)floorf(y0 + (y1 - y0) * (float)i / n + 0.5f),
          (int)floorf(z0 + (z1 - z0) * (float)i / n + 0.5f), c);
}
// a stone box with its edges knocked off, shaded in blocky patches (light / dark facets)
static void stoneBox(int x0, int y0, int z0, int x1, int y1, int z1, int base, int dark, int light, unsigned seed) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int ex = (x - x0 < x1 - 1 - x) ? x - x0 : x1 - 1 - x;
        int ey = (y - y0 < y1 - 1 - y) ? y - y0 : y1 - 1 - y;
        int ez = (z - z0 < z1 - 1 - z) ? z - z0 : z1 - 1 - z;
        if ((ex == 0) + (ey == 0) + (ez == 0) >= 2) continue;
        unsigned h = hsh(seed + (unsigned)((x + 64) / 4) * 73856093u + (unsigned)((y + 64) / 4) * 19349663u + (unsigned)((z + 64) / 4) * 83492791u) % 8;
        V(x, y, z, h < 2 ? dark : h == 2 ? light : base);
    }
}

static void partEnd(PPart* p, float px, float py, float pz) {
    static unsigned char cp[VOX_MAX * VOX_MAX * VOX_MAX];
    if (MIR) px = -px;
    VoxMesh* m = &CUR->mesh;
    p->q0 = m->n;
    voxMesh(m, PX0 - px, PY0 - py, PZ0 - pz, 1.0f);
    p->q1 = m->n;
    // half resolution: each 2x2x2 block of voxels -> one (glowing colors win, then the most common)
    int w = PW > VOX_MAX ? VOX_MAX : PW, h = PH > VOX_MAX ? VOX_MAX : PH, d = PD > VOX_MAX ? VOX_MAX : PD;
    for (int y = 0; y < h; y++) for (int z = 0; z < d; z++) for (int x = 0; x < w; x++) cp[(y * d + z) * w + x] = (unsigned char)voxGet(x, y, z);
    int w2 = (w + 1) / 2, h2 = (h + 1) / 2, d2 = (d + 1) / 2;
    voxBegin(w2, h2, d2);
    for (int y = 0; y < h2; y++) for (int z = 0; z < d2; z++) for (int x = 0; x < w2; x++) {
        int col[8], cnt[8], n = 0, glow = 0;
        for (int k = 0; k < 8; k++) {
            int X = x * 2 + (k & 1), Y = y * 2 + ((k >> 1) & 1), Z = z * 2 + (k >> 2);
            if (X >= w || Y >= h || Z >= d) continue;
            int c = cp[(Y * d + Z) * w + X];
            if (!c) continue;
            if (CUR->pal[c].glow) glow = c;
            int j = 0;
            while (j < n && col[j] != c) j++;
            if (j == n) { col[n] = c; cnt[n] = 0; n++; }
            cnt[j]++;
        }
        if (!n) continue;
        int best = 0;
        for (int j = 1; j < n; j++) if (cnt[j] > cnt[best]) best = j;
        voxSet(x, y, z, glow ? glow : col[best]);
    }
    p->l0 = m->n;
    voxMesh(m, PX0 - px, PY0 - py, PZ0 - pz, 2.0f);
    p->l1 = m->n;
    p->pv[0] = px; p->pv[1] = py; p->pv[2] = pz;
    CUR->hiQuads += p->q1 - p->q0;
#ifdef PETS3D_DEBUG
    printf("  part hi %d lo %d\n", p->q1 - p->q0, p->l1 - p->l0);
#endif
    CUR->loQuads += p->l1 - p->l0;
}

static void pc(int i, int r, int g, int b, int glow) {
    VoxCol* c = &CUR->pal[i];
    c->r = (unsigned char)r; c->g = (unsigned char)g; c->b = (unsigned char)b; c->glow = (unsigned char)glow;
}

// A wing (right side; MIR for the left): a 1-voxel membrane at height y from the body
// (x = xr) out to the finger tips, an arm bone along the leading edge to the wrist, and a
// finger bone from the wrist to every tip. pts: the outer tip first, then each finger
// tip inward, then the root on the body. The trailing edge scallops in between tips.
typedef struct { int x, z; } WPt;
static void wing(int xr, int y, int wx, int wz, const WPt* pts, int n, int bone, int skin, int skin2, int claw) {
    for (int x = xr; x <= pts[0].x; x++) {
        float ze = -99; int seg = 0;
        for (int i = 0; i + 1 < n; i++) {
            int xa = pts[i + 1].x, xb = pts[i].x;
            if (x >= xa && x <= xb) {
                float t = xb == xa ? 0.0f : (float)(x - xa) / (float)(xb - xa);
                ze = pts[i + 1].z + (pts[i].z - pts[i + 1].z) * t - 2.6f * sinf(t * M_PI) * (i + 2 < n ? 1.0f : 0.4f);
                seg = i;
                break;
            }
        }
        float lead = x <= wx ? (float)wz : wz + (pts[0].z - wz) * (float)(x - wx) / (float)(pts[0].x - wx);
        for (int z = (int)floorf(lead) + 1; z <= (int)floorf(ze); z++) V(x, y, z, (seg & 1) ? skin2 : skin);
    }
    B(xr, y, wz - 1, wx + 1, y + 2, wz + 1, bone);                  // the arm (leading edge)
    for (int i = 0; i + 1 < n; i++) {
        line(wx, y, wz, pts[i].x, y, pts[i].z, bone);
        int hx = (wx + pts[i].x) / 2, hz = (wz + pts[i].z) / 2;     // raised near the wrist
        line(wx, y + 1, wz, hx, y + 1, hz, bone);
    }
    V(wx + 1, y + 1, wz - 2, claw); V(wx + 1, y + 2, wz - 2, claw); // thumb claw
}

// ===================================================================
//  Mole: plump velvet digger, star nose, beady eyes, mining helmet with
//  a lamp, giant shovel paws with ivory claws
// ===================================================================
enum { MO_BODY, MO_HEAD, MO_PAW_L, MO_PAW_R, MO_FOOT_L, MO_FOOT_R, MO_TAIL };
static void buildMole(PetModel* P) {
    pc(1, 128, 88, 66, 0); pc(2, 176, 134, 104, 0); pc(3, 100, 68, 52, 0); pc(4, 240, 196, 60, 0);
    pc(5, 190, 144, 38, 0); pc(6, 255, 250, 200, 1); pc(7, 22, 14, 16, 0); pc(8, 240, 138, 158, 0);
    pc(9, 236, 196, 176, 0); pc(10, 90, 60, 46, 0); pc(11, 250, 242, 224, 0); pc(12, 255, 255, 255, 0);
    pc(13, 212, 92, 124, 0); pc(14, 255, 230, 130, 0); pc(15, 146, 104, 80, 0);
    // body: a soft loaf, lighter belly, darker back, a few fur tufts
    partBegin(-12, 0, -9, 12, 22, 18);
    RBox(-9, 1, -7, 9, 18, 15, 7.0f, 1);
    Rc(-12, 0, -9, 12, 7, 12, 2);
    Rc(-12, 15, -9, 12, 22, 18, 3);
    for (int z = 0; z <= 12; z += 4) for (int x = -5; x <= 5; x += 5) { int t = topY(x, z); if (t > 0) V(x, t + 1, z + (x & 1), 3); }
    partEnd(&P->part[MO_BODY], 0, 0, 0);
    // head: rounded, pointed snout, star nose, beady eyes, the helmet
    partBegin(-11, 1, -24, 11, 24, 1);
    RBox(-7, 4, -17, 7, 17, -1, 4.5f, 1);
    Rc(-11, 1, -24, 11, 8, 1, 2);
    RBox(-3.5f, 6, -21, 3.5f, 12, -14, 2.2f, 2);
    B(-1, 8, -23, 1, 10, -21, 8);                                   // star nose: the middle
    for (int i = 0; i < 10; i++) {
        float a = i * 2 * M_PI / 10, cx = cosf(a), cy = sinf(a);
        V((int)floorf(cx * 2.2f), (int)floorf(9 + cy * 2.2f), -22, 8);
        V((int)floorf(cx * 3.1f), (int)floorf(9 + cy * 3.1f), -22, 13);
    }
    for (int s = 0; s < 2; s++) {                                    // beady eyes with a shine
        int x0 = s ? 3 : -5;
        frontRow(x0, x0 + 2, 12, 7); frontRow(x0, x0 + 2, 13, 7);
        front(s ? x0 + 1 : x0, 13, 12);
        front(x0, 11, 15); front(x0 + 1, 11, 15);                    // a pale ring under them
    }
    RBox(-9, 15, -19, 9, 16, 1, 2.5f, 5);                           // helmet brim
    RBoxC(-8, 10, -17.5f, 8, 21.5f, -0.5f, 4.5f, 16, 4);            // helmet dome
    B(-1, 21, -14, 1, 22, -3, 5);                                   // ridge
    Rc(-6, 19, -16, -2, 22, -11, 14);                               // shine
    B(-3, 16, -20, 3, 21, -17, 5);                                  // lamp housing
    B(-2, 17, -21, 2, 20, -20, 6);                                  // lamp glass
    B(-8, 9, -11, -7, 15, -9, 10); B(7, 9, -11, 8, 15, -9, 10);     // chin strap
    partEnd(&P->part[MO_HEAD], 0, 10, -6);
    // front paws: broad pink palms, three ivory claws each
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        int x0 = 5;
        partBegin(x0 - 1, 0, -17, x0 + 8, 11, -2);
        B(x0 + 1, 3, -9, x0 + 5, 10, -3, 1);
        Rc(x0 + 1, 3, -9, x0 + 5, 5, -3, 15);
        B(x0, 1, -12, x0 + 7, 4, -5, 9);
        B(x0 + 1, 4, -11, x0 + 6, 5, -6, 9);
        for (int c = 0; c < 3; c++) {
            int x = x0 + c * 3;
            B(x, 1, -15, x + 1, 3, -12, 11); V(x, 1, -16, 11);
        }
        partEnd(&P->part[s ? MO_PAW_R : MO_PAW_L], x0 + 3, 8, -6);
        // hind feet
        partBegin(3, 0, 8, 10, 3, 17);
        B(4, 0, 9, 9, 2, 15, 9);
        V(4, 0, 15, 11); V(6, 0, 15, 11); V(8, 0, 15, 11);
        partEnd(&P->part[s ? MO_FOOT_R : MO_FOOT_L], 6.5f, 2, 11);
        MIR = false;
    }
    partBegin(-2, 4, 14, 2, 9, 21);
    B(-1, 5, 14, 1, 7, 19, 9); V(-1, 6, 19, 13); V(0, 6, 19, 13);
    partEnd(&P->part[MO_TAIL], 0, 6, 15);
}

// ===================================================================
//  Bat: a purple fluff ball with a pale ruff, tall ears, big glowing
//  eyes, tiny fangs, and wings with finger bones
// ===================================================================
enum { BA_BODY, BA_WING_L, BA_WING_R };
static void buildBat(PetModel* P) {
    pc(1, 92, 70, 124, 0); pc(2, 142, 114, 176, 0); pc(3, 58, 42, 84, 0); pc(4, 150, 112, 188, 0);
    pc(5, 255, 220, 90, 1); pc(6, 252, 252, 252, 0); pc(7, 228, 138, 178, 0); pc(8, 40, 22, 44, 0);
    pc(9, 50, 34, 72, 0); pc(10, 130, 96, 168, 0); pc(11, 232, 222, 200, 0); pc(12, 255, 250, 220, 1);
    partBegin(-9, 0, -9, 9, 28, 8);
    RBox(-5.5f, 2, -4.5f, 5.5f, 13, 5.5f, 4, 1);                   // body
    RBox(-5.5f, 10, -5, 5.5f, 19.5f, 4.5f, 3.6f, 1);               // head
    Rc(-9, 3, -9, 9, 11, -3, 2);                                   // the ruff on the chest
    V(-3, 3, -5, 2); V(2, 3, -5, 2); V(0, 2, -5, 2); V(-6, 8, 0, 1); V(5, 8, 0, 1); V(-1, 13, 5, 3); V(0, 7, 6, 3);
    for (int s = 0; s < 2; s++) {                                    // ears: tall, pointed, pink inside
        MIR = !s;
        for (int t = 0; t < 9; t++) {
            float cx = 3.4f + t * 0.42f, hw = 2.1f - t * 0.22f;
            for (int x = 0; x < 9; x++) {
                float dx = fabsf(x + 0.5f - cx);
                if (dx > hw && !(t >= 7 && dx < 0.6f)) continue;
                V(x, 18 + t, 0, 1);
                V(x, 18 + t, -1, (dx <= hw - 0.9f && t < 7) ? 7 : 1);
            }
        }
        MIR = false;
    }
    B(-2, 12, -7, 2, 15, -5, 4);                                   // snout
    V(-1, 14, -7, 7); V(0, 14, -7, 7);                              // nose
    for (int s = 0; s < 2; s++) {                                    // big glowing eyes, dark pupils
        int x0 = s ? 1 : -4;
        for (int y = 15; y < 18; y++) frontRow(x0, x0 + 3, y, 5);
        front(x0 + 1, 16, 8); front(s ? x0 + 1 : x0 + 1, 17, 12);
        front(s ? x0 + 2 : x0, 18, 3);                               // brow tuft
    }
    V(-2, 11, -6, 6); V(1, 11, -6, 6);                               // fangs
    B(-3, 0, 0, -1, 2, 2, 3); B(1, 0, 0, 3, 2, 2, 3);                 // little feet
    V(-3, 0, -1, 11); V(-2, 0, -1, 11); V(1, 0, -1, 11); V(2, 0, -1, 11);
    partEnd(&P->part[BA_BODY], 0, 0, 0);
    static const WPt BW[] = { { 27, 0 }, { 23, 8 }, { 16, 11 }, { 9, 9 }, { 5, 6 } };
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(4, 8, -6, 30, 14, 14);
        wing(5, 10, 16, -3, BW, 5, 9, 4, 10, 11);
        partEnd(&P->part[s ? BA_WING_R : BA_WING_L], 5, 10.5f, -1);
        MIR = false;
    }
}

// ===================================================================
//  Rock Golem: a boulder body with a glowing crystal core, moss and
//  flowers on its shoulders, a heavy brow over cyan eyes, huge fists
// ===================================================================
enum { GO_TORSO, GO_HEAD, GO_ARM_L, GO_ARM_R, GO_LEG_L, GO_LEG_R };
static void buildGolem(PetModel* P) {
    pc(1, 146, 144, 136, 0); pc(2, 112, 110, 104, 0); pc(3, 184, 182, 172, 0); pc(4, 110, 240, 255, 1);
    pc(5, 96, 156, 72, 0); pc(6, 62, 112, 52, 0); pc(7, 64, 62, 60, 0); pc(8, 60, 176, 214, 1);
    pc(9, 250, 226, 110, 0); pc(10, 236, 140, 180, 0); pc(11, 170, 252, 255, 1); pc(12, 96, 94, 90, 0);
    partBegin(-10, 7, -9, 10, 25, 9);
    stoneBox(-9, 8, -6, 9, 22, 6, 1, 2, 3, 11);
    stoneBox(-7, 10, -7, 7, 19, -5, 1, 2, 3, 23);                  // belly
    B(-3, 13, -8, 3, 19, -7, 7);                                   // the core in its socket
    B(-2, 14, -8, 2, 18, -7, 4); B(-1, 15, -9, 1, 17, -8, 11);
    static const int CR[][2] = { { -4, 19 }, { -5, 20 }, { -6, 21 }, { 3, 12 }, { 4, 11 }, { 5, 10 }, { 3, 19 }, { 4, 20 }, { -4, 12 }, { -5, 11 } };
    for (unsigned i = 0; i < sizeof CR / sizeof CR[0]; i++) front(CR[i][0], CR[i][1], i < 6 ? 8 : 12);   // glowing veins
    for (int y = 9; y < 15; y++) front(-6 + (y & 1), y, 7);         // a crack
    for (int z = -6; z < 6; z++) for (int x = -9; x < 9; x++) {     // moss on the shoulders, hanging over the edge
        int t = topY(x, z);
        if (t < 20) continue;
        unsigned h = hsh((unsigned)(x * 31 + z * 17)) % 5;
        if (h < 3) V(x, t, z, h ? 5 : 6);
        if (h == 0 && (x == -9 || x == 8 || z == -6 || z == 5)) V(x, t - 1, z, 6);
    }
    V(-6, 22, -2, 9); V(5, 22, 1, 10); V(-2, 22, 3, 9); V(6, 22, -3, 9);    // flowers
    B(-4, 15, 6, -2, 20, 8, 4); B(1, 17, 6, 3, 21, 8, 8); B(-1, 12, 6, 1, 15, 7, 4); V(-3, 20, 7, 11); V(2, 21, 7, 11);   // crystals on the back
    partEnd(&P->part[GO_TORSO], 0, 8, 0);
    partBegin(-8, 21, -9, 8, 36, 7);
    stoneBox(-6, 22, -6, 6, 31, 5, 1, 2, 3, 37);
    B(-7, 28, -7, 7, 30, -5, 12);                                  // brow
    B(-5, 26, -7, -2, 27, -6, 4); B(2, 26, -7, 5, 27, -6, 4);      // eyes
    V(-4, 26, -7, 11); V(3, 26, -7, 11);
    for (int x = -3; x < 3; x++) front(x, 24, 7);                  // mouth
    front(-2, 23, 7); front(1, 23, 7);
    for (int z = -6; z < 5; z++) for (int x = -6; x < 6; x++) {     // mossy top
        int t = topY(x, z);
        if (t >= 29 && hsh((unsigned)(x * 13 + z * 7 + 5)) % 3) V(x, t, z, (x + z) & 1 ? 5 : 6);
    }
    V(0, 31, 0, 6); V(0, 32, 0, 6); V(1, 33, 0, 5); V(-1, 33, 0, 5); V(1, 33, -1, 5);   // sprout
    partEnd(&P->part[GO_HEAD], 0, 22, -1);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(8, 2, -8, 19, 24, 7);
        stoneBox(10, 13, -3, 15, 22, 3, 1, 2, 3, 51);              // upper arm
        stoneBox(9, 3, -5, 17, 13, 5, 1, 2, 3, 67);                // fist
        for (int x = 10; x <= 14; x += 2) B(x, 8, -6, x + 1, 11, -5, 3);   // knuckles
        V(9, 6, -4, 7); V(16, 7, 3, 7);
        Rc(10, 21, -3, 15, 22, 3, 5); V(12, 21, -3, 6); V(14, 20, 2, 6);    // moss on the shoulder
        partEnd(&P->part[s ? GO_ARM_R : GO_ARM_L], 12.5f, 20, 0);
        partBegin(2, 0, -7, 9, 10, 5);
        stoneBox(3, 0, -4, 8, 9, 4, 2, 12, 1, 83);
        B(3, 0, -6, 8, 2, -4, 3);
        partEnd(&P->part[s ? GO_LEG_R : GO_LEG_L], 5.5f, 9, 0);
        MIR = false;
    }
}

// ===================================================================
//  Baby Dragon: red scales, a plated yellow belly, back spines, curled
//  horns, slit-pupil glowing eyes, leathery wings, a spade-tipped tail
// ===================================================================
enum { DR_BODY, DR_HEAD, DR_WING_L, DR_WING_R, DR_TAIL };
static void buildDragon(PetModel* P) {
    pc(1, 226, 84, 52, 0); pc(2, 160, 46, 34, 0); pc(3, 250, 206, 96, 0); pc(4, 150, 60, 120, 0);
    pc(5, 194, 94, 150, 0); pc(6, 242, 234, 208, 0); pc(7, 255, 246, 120, 1); pc(8, 40, 16, 16, 0);
    pc(9, 222, 166, 70, 0); pc(10, 120, 36, 40, 0); pc(11, 248, 244, 228, 0); pc(12, 196, 178, 146, 0);
    pc(13, 244, 120, 88, 0);
    partBegin(-9, 0, -9, 9, 20, 13);
    RBox(-6.5f, 3, -6.5f, 6.5f, 15.5f, 11, 4.5f, 1);
    for (int y = 0; y < 11; y++) for (int z = -9; z < 13; z++) for (int x = -9; x < 9; x++) {   // belly + chest plates
        if (Gt(x, y, z) != 1) continue;
        bool belly = y < 6 || (z < -4 && abs(x) < 4 && y < 12);
        if (belly) V(x, y, z, (z + 9) % 3 == 0 ? 9 : 3);
    }
    Rc(-9, 15, -9, 9, 16, 13, 2);                                  // darker scales along the back
    for (int z = -4; z <= 8; z += 3) {                               // back spines
        int t = topY(0, z);
        B(-1, t + 1, z, 1, t + 2, z + 2, 2); V(-1, t + 2, z + 1, 2); V(0, t + 2, z + 1, 2);
    }
    B(-6, 0, -5, -2, 5, -1, 1); B(2, 0, -5, 6, 5, -1, 1);             // front legs
    B(-7, 0, 4, -2, 6, 9, 1); B(2, 0, 4, 7, 6, 9, 1);                 // hind legs
    for (int x = -6; x < 7; x++) if (x != -2 && x != -1 && x != 0 && x != 1 && (x & 1)) { V(x, 0, -6, 11); V(x, 0, 3, 11); }   // claws
    partEnd(&P->part[DR_BODY], 0, 0, 0);
    partBegin(-9, 9, -22, 9, 30, 0);
    RBox(-3, 9, -8, 3, 17, -2, 2, 1);                              // neck
    RBox(-5.5f, 13, -15.5f, 5.5f, 23.5f, -4.5f, 3.6f, 1);          // head
    RBox(-4, 14, -20, 4, 19, -12, 1.6f, 1);                        // snout
    Rc(-4, 14, -21, 4, 15, -9, 3);                                 // jaw
    front(-3, 17, 8); front(2, 17, 8);                               // nostrils
    V(-3, 14, -21, 11); V(2, 14, -21, 11);                           // tiny teeth
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 2 : -5;
        for (int y = 19; y < 22; y++) frontRow(x0, x0 + 3, y, 7);    // glowing eyes
        for (int y = 19; y < 22; y++) front(x0 + 1, y, 8);           // slit pupils
        frontRow(x0, x0 + 3, 22, 2);                                 // brow
        front(s ? x0 + 2 : x0, 16, 13);                              // cheek
    }
    for (int s = 0; s < 2; s++) {                                    // frills + curled horns
        MIR = !s;
        B(6, 16, -9, 7, 19, -7, 2); V(7, 18, -7, 2); V(7, 17, -6, 2);
        static const int HN[][3] = { { 3, 22, -9 }, { 3, 23, -8 }, { 4, 24, -7 }, { 4, 25, -6 }, { 4, 26, -4 }, { 5, 26, -3 }, { 5, 25, -2 } };
        for (int i = 0; i < 7; i++) {
            int c = i >= 5 ? 12 : 6;
            if (i < 4) B(HN[i][0], HN[i][1], HN[i][2], HN[i][0] + 2, HN[i][1] + 2, HN[i][2] + 1, c);
            else V(HN[i][0], HN[i][1], HN[i][2], c);
        }
        MIR = false;
    }
    B(-1, 23, -12, 1, 25, -11, 2); B(-1, 23, -9, 1, 24, -8, 2);     // head spikes
    partEnd(&P->part[DR_HEAD], 0, 13, -5);
    static const WPt DW[] = { { 26, -1 }, { 23, 7 }, { 17, 11 }, { 10, 10 }, { 5, 7 } };
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(4, 12, -7, 29, 18, 14);
        wing(5, 14, 15, -3, DW, 5, 10, 4, 5, 11);
        partEnd(&P->part[s ? DR_WING_R : DR_WING_L], 5, 14.5f, -1);
        MIR = false;
    }
    partBegin(-6, 2, 8, 6, 22, 36);
    float cyEnd = 8;
    for (int i = 0; i <= 18; i += 3) {                               // tapering segments, curling up at the end
        float r = 3.6f - i * 0.13f, cy = 8 - i * 0.12f + (i > 10 ? (i - 10) * 0.55f : 0);
        cyEnd = cy;
        RBox(-r, cy - r, 9.0f + i, r, cy + r, 12.5f + i, r * 0.6f, 1);
        if (i < 12) RcIf(-6, 2, 9 + i, 6, (int)floorf(cy - r * 0.3f), 13 + i, 1, 3);
        int t = topY(0, 10 + i); V(-1, t + 1, 10 + i, 2); V(0, t + 1, 10 + i, 2);
    }
    static const int SW[6] = { 1, 3, 4, 4, 2, 1 };                   // spade
    for (int k = 0; k < 6; k++) B(-SW[k], (int)cyEnd, 29 + k, SW[k], (int)cyEnd + 2, 30 + k, 2);
    partEnd(&P->part[DR_TAIL], 0, 8, 9);
}

// ===================================================================
//  Crystal Fox: slim and blue with a white chest and cheek fluff, tall
//  ears tipped with crystal, crystals along the spine, and a big glowing
//  faceted crystal tail
// ===================================================================
enum { FX_BODY, FX_HEAD, FX_LEG0, FX_LEG1, FX_LEG2, FX_LEG3, FX_TAIL };
static void buildFox(PetModel* P) {
    pc(1, 120, 170, 230, 0); pc(2, 82, 126, 198, 0); pc(3, 228, 242, 255, 0); pc(4, 170, 204, 240, 0);
    pc(5, 150, 240, 255, 1); pc(6, 80, 200, 240, 1); pc(7, 30, 30, 62, 0); pc(8, 36, 36, 62, 0);
    pc(9, 58, 74, 140, 0); pc(10, 214, 250, 255, 1); pc(11, 255, 255, 255, 0); pc(12, 250, 200, 220, 0);
    partBegin(-7, 6, -13, 7, 26, 13);
    RBox(-4.5f, 9.5f, -8.5f, 4.5f, 18.5f, 10.5f, 3.6f, 1);
    RBox(-4, 9.5f, -9.5f, 4, 18, -4, 3, 3);                        // white chest
    RcIf(-7, 6, -13, 7, 12, 13, 1, 3);                             // belly
    RcIf(-7, 17, -13, 7, 26, 13, 1, 2);                            // darker back
    B(-3, 15, -10, 3, 21, -6, 1); Rc(-3, 15, -11, 3, 21, -9, 3);   // neck
    static const int SP[3][2] = { { -4, 3 }, { 1, 4 }, { 6, 3 } };
    for (int i = 0; i < 3; i++) {                                    // crystals on the spine
        int z = SP[i][0], h = SP[i][1], t = topY(0, z);
        B(-1, t + 1, z, 1, t + h, z + 2, 6); V(-1, t + h, z, 5); V(0, t + h, z + 1, 10);
        V(-2, t + 1, z + 1, 5); V(1, t + 1, z, 5);
    }
    partEnd(&P->part[FX_BODY], 0, 0, 0);
    partBegin(-8, 14, -23, 8, 37, -2);
    RBox(-4.8f, 17.5f, -14.5f, 4.8f, 26.5f, -5.5f, 3.6f, 1);
    B(-2, 18, -19, 2, 21, -13, 3); B(-1, 21, -18, 1, 22, -13, 4);  // muzzle + bridge
    B(-1, 20, -20, 1, 22, -19, 8);                                 // nose
    V(-1, 18, -19, 2); V(0, 18, -19, 2);                             // mouth
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        B(4, 18, -12, 6, 21, -8, 3); V(6, 18, -10, 3); V(6, 19, -9, 3);   // cheek fluff
        for (int t = 0; t < 9; t++) {                                     // ears
            int y = 26 + t, w = 4 - t / 2; if (w < 1) w = 1;
            int x0 = 1 + t / 3;
            for (int x = x0; x < x0 + w; x++) {
                int c = t >= 7 ? 5 : 1;
                V(x, y, -8, c);
                V(x, y, -9, t >= 7 ? 5 : (w >= 3 && x > x0 && x < x0 + w - 1) ? 12 : (t < 6 && w == 2 && x == x0 + 1) ? 12 : c);
            }
        }
        MIR = false;
    }
    for (int s = 0; s < 2; s++) {                                    // eyes
        int x0 = s ? 2 : -4;
        frontRow(x0, x0 + 2, 22, 7); frontRow(x0, x0 + 2, 23, 7);
        front(s ? x0 + 1 : x0, 23, 11);
        front(s ? x0 + 1 : x0, 24, 2);                               // brow mark
    }
    RcIf(-8, 14, -23, 8, 20, -2, 1, 3);                             // white jaw
    partEnd(&P->part[FX_HEAD], 0, 19, -8);
    for (int k = 0; k < 4; k++) {                                    // legs: k & 1 = right, k & 2 = back
        MIR = !(k & 1);
        int x0 = 1, z0 = (k & 2) ? 6 : -7;
        partBegin(x0 - 1, 0, z0 - 2, x0 + 4, 13, z0 + 4);
        B(x0, 0, z0, x0 + 3, 12, z0 + 3, (k & 2) ? 2 : 1);
        if (k & 2) B(x0, 7, z0 - 1, x0 + 3, 12, z0 + 3, 2);
        Rc(x0, 0, z0, x0 + 3, 4, z0 + 3, 9);
        B(x0, 0, z0 - 1, x0 + 3, 2, z0, 9);
        partEnd(&P->part[FX_LEG0 + k], x0 + 1.5f, 11, z0 + 1.5f);
        MIR = false;
    }
    partBegin(-8, 10, 7, 8, 34, 32);
    RBox(-2.5f, 12.5f, 8, 2.5f, 17.5f, 14, 2, 1);
    RBox(-5, 13.5f, 12, 5, 27, 26, 4.2f, 5);
    for (int y = 10; y < 34; y++) for (int z = 7; z < 32; z++) for (int x = -8; x < 8; x++) {   // facets
        if (Gt(x, y, z) != 5) continue;
        unsigned h = hsh((unsigned)((x + 32) / 4) * 92821u + (unsigned)((y + 32) / 4) * 68917u + (unsigned)((z + 32) / 4) * 1237u) % 5;
        V(x, y, z, h < 2 ? 6 : h == 2 ? 10 : 5);
    }
    RBox(-2.5f, 23, 22, 2.5f, 29, 28, 2, 10);                      // bright tip
    V(0, 29, 25, 11);
    partEnd(&P->part[FX_TAIL], 0, 15, 10);
}

// ===================================================================
//  Animation
// ===================================================================
typedef struct { float st, atk, ph, mv; int strike, frame; const float* L; bool lo; } PetAnim;
static PetModel* AM;
static const PetAnim* AA;
static void drawP(int i, const VoxXf* xf) {
    const PPart* p = &AM->part[i];
    if (AA->lo) voxDraw(&AM->mesh, p->l0, p->l1, xf, AM->pal, AA->L);
    else        voxDraw(&AM->mesh, p->q0, p->q1, xf, AM->pal, AA->L);
}
static void at(VoxXf* out, const VoxXf* parent, int i) { *out = *parent; voxXfTrans(out, AM->part[i].pv[0], AM->part[i].pv[1], AM->part[i].pv[2]); }

static void animMole(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    voxXfTrans(&body, 0, fabsf(sinf(a->ph)) * 1.6f * a->mv, -a->atk * 3);
    voxXfRotZ(&body, sinf(a->ph) * 0.08f * a->mv); voxXfRotX(&body, -a->atk * 0.2f);
    drawP(MO_BODY, &body);
    at(&xf, &body, MO_HEAD); voxXfRotX(&xf, sinf(a->frame * 0.15f) * 0.06f * (1 - a->mv) - a->atk * 0.3f);
    voxXfRotY(&xf, sinf(a->frame * 0.031f) * 0.2f * (1 - a->mv)); drawP(MO_HEAD, &xf);
    for (int s = 0; s < 2; s++) {
        float p = a->strike > 0 ? sinf(a->frame * 1.1f + s * M_PI) * 0.9f : sinf(a->ph + s * M_PI) * 0.5f * a->mv;
        at(&xf, &body, MO_PAW_L + s); voxXfRotX(&xf, p); drawP(MO_PAW_L + s, &xf);
        at(&xf, &body, MO_FOOT_L + s); voxXfRotX(&xf, -sinf(a->ph + s * M_PI) * 0.5f * a->mv); drawP(MO_FOOT_L + s, &xf);
    }
    at(&xf, &body, MO_TAIL); voxXfRotY(&xf, sinf(a->frame * 0.2f) * 0.3f); drawP(MO_TAIL, &xf);
}
static void animBat(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float flap = sinf(a->frame * 0.38f) * 0.75f + 0.15f;
    voxXfTrans(&body, 0, sinf(a->frame * 0.12f) * 3.0f - a->atk * 4 - flap * 0.8f, -a->atk * 8);
    voxXfRotX(&body, -a->atk * 0.5f + a->mv * -0.12f);
    drawP(BA_BODY, &body);
    at(&xf, &body, BA_WING_L); voxXfRotZ(&xf, -flap); voxXfRotX(&xf, 0.45f); drawP(BA_WING_L, &xf);
    at(&xf, &body, BA_WING_R); voxXfRotZ(&xf, flap);  voxXfRotX(&xf, 0.45f); drawP(BA_WING_R, &xf);
}
static void animGolem(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    voxXfTrans(&body, 0, fabsf(sinf(a->ph * 0.7f)) * 1.2f * a->mv, 0);
    voxXfRotZ(&body, sinf(a->ph * 0.7f) * 0.06f * a->mv);
    float leg = sinf(a->ph * 0.7f) * 0.5f * a->mv;
    at(&xf, base, GO_LEG_L); voxXfRotX(&xf, leg);  drawP(GO_LEG_L, &xf);
    at(&xf, base, GO_LEG_R); voxXfRotX(&xf, -leg); drawP(GO_LEG_R, &xf);
    VoxXf up = body;
    voxXfTrans(&up, 0, 8, 0); voxXfRotX(&up, -a->atk * 0.2f + sinf(a->frame * 0.05f) * 0.02f); voxXfTrans(&up, 0, -8, 0);
    at(&xf, &up, GO_TORSO); drawP(GO_TORSO, &xf);
    at(&xf, &up, GO_HEAD); voxXfRotY(&xf, sinf(a->frame * 0.02f) * 0.18f); drawP(GO_HEAD, &xf);
    float st = a->st;
    float pound = a->strike > 0 ? (st < 0.5f ? smooth01(st * 2) * 2.4f : lerpf(2.4f, 0.5f, smooth01((st - 0.5f) * 3))) : 0;
    for (int s = 0; s < 2; s++) {
        float r = a->strike > 0 ? pound : (s ? -leg : leg) * 0.8f;
        at(&xf, &up, GO_ARM_L + s); voxXfRotX(&xf, r); voxXfRotZ(&xf, (s ? 1 : -1) * 0.05f); drawP(GO_ARM_L + s, &xf);
    }
}
static void animDragon(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    voxXfTrans(&body, 0, sinf(a->frame * 0.09f) * 2.4f, 0);
    voxXfRotX(&body, -a->mv * 0.1f);
    drawP(DR_BODY, &body);
    at(&xf, &body, DR_HEAD); voxXfRotX(&xf, sinf(a->frame * 0.05f) * 0.1f - a->atk * 0.35f); voxXfTrans(&xf, 0, 0, -a->atk * 3);
    voxXfRotY(&xf, sinf(a->frame * 0.017f) * 0.22f * (1 - a->mv));
    drawP(DR_HEAD, &xf);
    float flap = sinf(a->frame * 0.22f) * 0.65f + 0.2f;
    at(&xf, &body, DR_WING_L); voxXfRotZ(&xf, -flap); voxXfRotX(&xf, 0.35f); drawP(DR_WING_L, &xf);
    at(&xf, &body, DR_WING_R); voxXfRotZ(&xf, flap);  voxXfRotX(&xf, 0.35f); drawP(DR_WING_R, &xf);
    at(&xf, &body, DR_TAIL); voxXfRotY(&xf, sinf(a->frame * 0.07f) * 0.35f); voxXfRotX(&xf, sinf(a->frame * 0.05f) * 0.12f);
    drawP(DR_TAIL, &xf);
}
static void animFox(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float jump = a->strike > 0 ? sinf(a->st * M_PI) : 0;
    voxXfTrans(&body, 0, fabsf(sinf(a->ph)) * 1.2f * a->mv + jump * 6, -jump * 6);
    voxXfRotX(&body, (a->st < 0.5f ? 0.25f : -0.25f) * jump);
    float leg = sinf(a->ph) * 0.6f * a->mv;
    for (int k = 0; k < 4; k++) {
        float r = ((k == 0 || k == 3) ? leg : -leg) + jump * ((k & 2) ? -0.7f : 0.7f);
        at(&xf, &body, FX_LEG0 + k); voxXfRotX(&xf, r); drawP(FX_LEG0 + k, &xf);
    }
    drawP(FX_BODY, &body);
    at(&xf, &body, FX_HEAD); voxXfRotX(&xf, -0.4f * jump + sinf(a->frame * 0.04f) * 0.06f);
    voxXfRotY(&xf, sinf(a->frame * 0.013f) * 0.25f * (1 - a->mv)); drawP(FX_HEAD, &xf);
    at(&xf, &body, FX_TAIL); voxXfRotY(&xf, sinf(a->frame * 0.08f + a->ph) * 0.35f); voxXfRotX(&xf, 0.15f * sinf(a->frame * 0.05f));
    drawP(FX_TAIL, &xf);
}

// ===================================================================
//  The table (same order as main.c PETS[])
// ===================================================================
typedef struct {
    void (*build)(PetModel*);
    void (*anim)(const VoxXf*, const PetAnim*);
    bool  flies;
    float hover, speed, half, lunge, scale;
} PetDef;
static const PetDef DEFS[PETS3D_N] = {
    //  build        anim        flies  hover  speed   half   lunge  scale
    { buildMole,   animMole,   false, 0.0f,  0.055f, 0.40f, 0.06f, 0.92f },
    { buildBat,    animBat,    true,  1.05f, 0.085f, 0.22f, 0.14f, 1.00f },
    { buildGolem,  animGolem,  false, 0.0f,  0.045f, 0.32f, 0.26f, 1.00f },
    { buildDragon, animDragon, true,  1.05f, 0.075f, 0.30f, 0.06f, 0.95f },
    { buildFox,    animFox,    false, 0.0f,  0.090f, 0.30f, 0.11f, 0.90f },
};

static PetModel* model(int pet) {
    PetModel* P = &petM[pet];
    if (!P->built) {
        memset(P->part, 0, sizeof P->part);
        memset(P->pal, 0, sizeof P->pal);
        P->mesh.q = P->quads; P->mesh.n = 0; P->mesh.cap = PET_QUADS;
        P->minZ = 0; P->hiQuads = P->loQuads = 0;
        CUR = P; MIR = false;
        DEFS[pet].build(P);
        P->built = true;
    }
    return P;
}

static bool okPet(int pet) { return pet >= 0 && pet < PETS3D_N; }
bool  pets3dFlies(int pet) { return okPet(pet) && DEFS[pet].flies; }
float pets3dHover(int pet) { return okPet(pet) ? DEFS[pet].hover : 0; }
float pets3dSpeed(int pet) { return okPet(pet) ? DEFS[pet].speed : 0.06f; }
float pets3dHalf(int pet)  { return okPet(pet) ? DEFS[pet].half : 0.3f; }
float pets3dReach(int pet) {
    if (!okPet(pet)) return 0.5f;
    PetModel* P = model(pet);
    return -P->minZ * VPX * DEFS[pet].scale + DEFS[pet].lunge;
}
int pets3dQuads(int pet, bool lo) { if (!okPet(pet)) return 0; PetModel* P = model(pet); return lo ? P->loQuads : P->hiQuads; }

void pets3dDraw(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                const float light[3], const float camEye[3]) {
    if (!okPet(pet)) return;
    PetModel* P = model(pet);
    const PetDef* D = &DEFS[pet];
    PetAnim a;
    a.st = strike > 0 ? 1.0f - strike / 14.0f : 0.0f;
    a.atk = strike > 0 ? sinf(a.st * M_PI) : 0.0f;
    a.ph = walk * 9.0f;
    a.mv = walk > 0.0001f ? 1.0f : 0.0f;
    a.strike = strike; a.frame = frame; a.L = light;
    float dx = x - camEye[0], dy = y - camEye[1], dz = z - camEye[2];
    a.lo = dx * dx + dy * dy + dz * dz > LOD_DIST * LOD_DIST;
    VoxXf base; voxXfIdent(&base);
    voxXfTrans(&base, x, y, z); voxXfRotY(&base, yaw); voxXfScale(&base, VPX * D->scale);
    AM = P; AA = &a;
    D->anim(&base, &a);
}
