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
#define PET_QUADS 4000          // high + low detail, per pet: built in a scratch buffer, then kept in an exact-size copy
#define PET_PARTS 8
#define PET_PAL 20
#define LOD_DIST 7.0f           // farther than this from the camera: the half-resolution mesh

typedef struct { int q0, q1, l0, l1; float pv[3]; } PPart;
typedef struct {
    VoxQuad* quads;             // malloc'd at the built size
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

// an ellipsoid (only for small parts: big ones cost many quads)
static void Ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++)
        for (int z = (int)floorf(cz - rz); z <= (int)ceilf(cz + rz); z++)
            for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); x++) {
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                if (dx * dx + dy * dy + dz * dz <= 1.0f) V(x, y, z, c);
            }
}
// shaggy fur: on every solid surface voxel of color `from` in the box, a hash picks a shade, and
// some of them get a tuft sticking out (dir: the outward axis 0 = +x .. 5 = -z)
static void fur(int x0, int y0, int z0, int x1, int y1, int z1, int from, int c1, int c2, int c3, unsigned seed) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        if (Gt(x, y, z) != from) continue;
        unsigned h = hsh(seed + (unsigned)(x + 64) * 73856093u + (unsigned)(y + 64) * 19349663u + (unsigned)(z + 64) * 83492791u);
        V(x, y, z, (h & 7) < 2 ? c2 : (h & 7) == 2 ? c3 : c1);
    }
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int c = Gt(x, y, z);
        if (c != c1 && c != c2 && c != c3) continue;
        unsigned h = hsh(seed * 7u + (unsigned)(x + 64) * 92821u + (unsigned)(y + 64) * 68917u + (unsigned)(z + 64) * 1237u);
        if (h % 9) continue;
        static const int D[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
        int d = (int)((h >> 8) % 6);
        if (d == 3) continue;                                         // not downward
        int nx = x + D[d][0], ny = y + D[d][1], nz = z + D[d][2];
        if (!Gt(nx, ny, nz)) V(nx, ny, nz, c);
    }
}

// ===================================================================
//  Magma Crab (Crimson): a basalt shell split by glowing lava seams, eyes
//  on stalks, a big crusher claw and a smaller pincer, six jointed legs
// ===================================================================
enum { CR_BODY, CR_CLAW_L, CR_CLAW_R, CR_LEGS_L, CR_LEGS_R };
static void crabClaw(int big, int c, int tip, int lava) {
    int s = big ? 1 : 0;
    RBox(6.5f, 5, -10, 10, 8.5f, -4, 1.2f, 11);                      // the arm
    RBox(6.5f, 3.5f, -15.5f - s * 2, 12.5f + s, 11 + s, -8.5f, 2.8f, c);   // the bulky palm
    RcIf(6, 3, -20, 15, 5, -8, c, 12);
    RBox(7.5f, 3.5f, -19.5f - s * 2, 11.5f + s, 6.5f, -14, 1.3f, c); // the fixed jaw
    RBox(7, 7.5f + s, -20.5f - s * 2, 12 + s, 10.5f + s, -14, 1.5f, c);    // the moving finger
    for (int x = 8; x < 11 + s; x++) { V(x, 7 + s, -16 - s * 2, tip); V(x, 6, -16 - s * 2, tip); }   // teeth
    for (int x = 8; x < 11 + s; x++) { V(x, 8 + s, -21 - s * 2, tip); V(x, 4, -20 - s * 2, tip); }   // dark tips
    for (int y = 5; y < 10; y += 2) V(13 + s, y + s, -12 + (y & 2), lava);                     // lava seams on the palm
    V(12 + s, 10 + s, -11, lava); V(11 + s, 11 + s, -12, 5); V(9, 11 + s, -10, lava);
}
static void buildCrab(PetModel* P) {
    pc(1, 58, 42, 44, 0); pc(2, 92, 62, 56, 0); pc(3, 132, 92, 78, 0); pc(4, 255, 118, 30, 1);
    pc(5, 255, 214, 96, 1); pc(6, 214, 92, 52, 0); pc(7, 204, 66, 40, 0); pc(8, 54, 28, 26, 0);
    pc(9, 20, 12, 12, 0); pc(10, 255, 255, 255, 0); pc(11, 176, 62, 40, 0); pc(12, 128, 40, 28, 0);
    pc(13, 92, 30, 30, 0); pc(14, 236, 142, 96, 0);
    partBegin(-14, 0, -10, 14, 24, 12);
    RBox(-10, 3, -7, 10, 12, 9, 4.0f, 2);                           // the shell
    RBoxC(-9, 4, -6, 9, 16, 8, 5.0f, 11, 1);                        // the domed top, darker
    RcIf(-14, 0, -10, 14, 6, 12, 2, 6);                             // orange underside
    for (int z = -5; z < 8; z++) for (int x = -9; x < 10; x++) {    // lava seams wandering over the top
        int t = topY(x, z);
        if (t < 8) continue;
        bool seam = abs(x - (int)floorf(sinf(z * 0.55f) * 3.0f)) == 0 || (abs(z - 1 - x / 3) == 0 && abs(x) > 3) || (abs(z + 3 + x / 4) == 0 && x < -3);
        if (seam) { V(x, t, z, 4); if (((x + z) & 3) == 0) V(x, t, z, 5); }
    }
    for (int x = -9; x <= 9; x += 3) { int t = topY(x, 8); if (t > 0) V(x, t, 9, 4); }   // seam ends glowing at the back edge
    for (int x = -5; x < 5; x++) front(x, 6, 13);                   // mouth
    for (int x = -3; x < 3; x += 2) front(x, 5, 14);                 // mouth plates
    for (int s = 0; s < 2; s++) {                                    // eye stalks
        int x0 = s ? 3 : -5;
        B(x0, 10, -6, x0 + 2, 15, -4, 11);
        Ell(x0 + 1.0f, 16.5f, -5.0f, 2.2f, 2.2f, 2.2f, 10);
        V(x0 + (s ? 1 : 0), 16, -8, 9); V(x0 + (s ? 1 : 0), 17, -8, 9); V(x0 + (s ? 0 : 1), 17, -8, 9);
        V(x0 + (s ? 1 : 0), 17, -7, 10);
    }
    partEnd(&P->part[CR_BODY], 0, 0, 0);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(5, 2, -26, 16, 14, -3);
        crabClaw(s, 7, 8, 4);
        partEnd(&P->part[s ? CR_CLAW_R : CR_CLAW_L], 8.5f, 6.5f, -7);
        partBegin(7, 0, -6, 20, 10, 10);
        for (int k = 0; k < 3; k++) {                                // three jointed legs, angled back
            int z = -3 + k * 4, kx = 15 + (k == 1), kz = z + k;
            line(9, 6, z, kx, 9, kz, 11); line(9, 7, z, kx, 10, kz, 11);
            line(kx, 9, kz, kx + 2, 0, kz + 1, 12); line(kx - 1, 9, kz, kx + 1, 1, kz + 1, 11);
            V(kx, 10, kz, 14);                                       // knee
        }
        partEnd(&P->part[s ? CR_LEGS_R : CR_LEGS_L], 9, 7, 2);
        MIR = false;
    }
}

// ===================================================================
//  Cinder Imp (Crimson): a pot-bellied little fire imp with a mane of
//  flickering flame, curled horns, a wide fanged grin, glowing eyes,
//  leathery wings and a tail with a flame at the tip
// ===================================================================
enum { IM_BODY, IM_FLAME, IM_WING_L, IM_WING_R, IM_TAIL, IM_ARM_L, IM_ARM_R };
static void buildImp(PetModel* P) {
    pc(1, 192, 52, 40, 0); pc(2, 132, 30, 30, 0); pc(3, 232, 92, 60, 0); pc(4, 244, 152, 92, 0);
    pc(5, 62, 40, 40, 0); pc(6, 240, 222, 190, 0); pc(7, 255, 240, 120, 1); pc(8, 40, 10, 10, 0);
    pc(9, 255, 118, 30, 1); pc(10, 255, 214, 80, 1); pc(11, 255, 252, 214, 1); pc(12, 110, 30, 40, 0);
    pc(13, 70, 24, 30, 0); pc(14, 52, 10, 10, 0); pc(15, 255, 250, 240, 0); pc(16, 40, 24, 24, 0);
    partBegin(-10, 0, -10, 10, 28, 9);
    RBox(-5, 3, -4.5f, 5, 12, 5, 3.6f, 1);                          // pot belly
    RBox(-3.5f, 4, -5, 3.5f, 10, -1, 2.5f, 4);                      // belly patch
    RBox(-6.5f, 10, -6, 6.5f, 21, 5.5f, 4.2f, 1);                   // the big head
    Rc(-10, 10, -10, 10, 12, 10, 2);                                // jaw shade
    B(-3, 0, -2, -1, 4, 1, 2); B(1, 0, -2, 3, 4, 1, 2);              // legs
    for (int x = -3; x < 3; x++) if (x != -1 && x != 0) V(x, 0, -3, 16);   // toe claws
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -4;
        for (int y = 15; y < 18; y++) frontRow(x0, x0 + 3, y, 7);    // glowing eyes
        front(s ? x0 + 1 : x0 + 1, 16, 8); front(s ? x0 + 1 : x0 + 1, 15, 8);
        frontRow(x0, x0 + 3, 18, 2);                                 // angry brows
        front(s ? x0 + 2 : x0, 19, 2);
    }
    for (int x = -4; x < 4; x++) front(x, 12, 14);                   // grin
    front(-5, 13, 14); front(4, 13, 14);
    front(-3, 12, 15); front(2, 12, 15);                             // fangs
    front(-1, 14, 3); front(0, 14, 3);                               // nose
    for (int s = 0; s < 2; s++) {                                    // curled horns
        MIR = !s;
        static const int HN[][3] = { { 4, 20, -2 }, { 5, 21, -2 }, { 6, 22, -1 }, { 7, 23, 0 }, { 7, 24, 1 }, { 6, 25, 2 } };
        for (int i = 0; i < 6; i++) {
            int c = i >= 4 ? 6 : 5;
            if (i < 3) B(HN[i][0], HN[i][1], HN[i][2], HN[i][0] + 2, HN[i][1] + 2, HN[i][2] + 2, c);
            else V(HN[i][0], HN[i][1], HN[i][2], c);
        }
        B(6, 14, -1, 8, 17, 1, 1); V(8, 16, 0, 3); V(8, 17, 0, 3);    // pointy ears
        MIR = false;
    }
    partEnd(&P->part[IM_BODY], 0, 0, 0);
    partBegin(-7, 17, -5, 7, 32, 9);                                // the flame mane: layered tongues of fire
    for (int i = 0; i < 9; i++) {
        float x = -5 + i * 1.25f, z = 1 + (i % 3) * 2.0f;
        int h = 6 + (int)(hsh((unsigned)i * 131u) % 6);
        for (int k = 0; k < h; k++) {
            float r = 1.8f - k * 0.18f; if (r < 0.5f) r = 0.5f;
            int c = k < h / 3 ? 9 : k < h * 2 / 3 ? 10 : 11;
            Ell(x, 20.0f + k, z - k * 0.25f, r, 0.7f, r, c);
        }
    }
    partEnd(&P->part[IM_FLAME], 0, 20, 2);
    static const WPt IW[] = { { 19, 2 }, { 16, 8 }, { 11, 10 }, { 6, 7 }, { 4, 4 } };
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(3, 9, -4, 22, 14, 12);
        wing(4, 11, 11, -1, IW, 5, 13, 12, 2, 6);
        partEnd(&P->part[s ? IM_WING_R : IM_WING_L], 4, 11.5f, 2);
        partBegin(3, 3, -8, 10, 12, 2);                              // arms with little claws
        B(5, 7, -3, 7, 11, -1, 1); B(5, 5, -6, 7, 8, -2, 1); V(5, 5, -7, 16); V(6, 5, -7, 16);
        partEnd(&P->part[s ? IM_ARM_R : IM_ARM_L], 6, 10, -2);
        MIR = false;
    }
    partBegin(-3, 0, 3, 3, 14, 24);                                 // a whip tail with a flame tip
    for (int i = 0; i < 14; i++) { int y = 5 - (i < 6 ? i / 3 : 2) + (i > 9 ? (i - 9) : 0); V(-1, y, 4 + i, 1); V(0, y, 4 + i, 1); if (i < 6) V(-1, y + 1, 4 + i, 1); }
    B(-2, 9, 17, 2, 11, 21, 2); V(-1, 11, 18, 2); V(0, 11, 18, 2);  // the spade
    Ell(0, 12.5f, 19.5f, 1.4f, 1.8f, 1.4f, 9); V(0, 14, 19, 10); V(-1, 14, 20, 11);
    partEnd(&P->part[IM_TAIL], 0, 4, 5);
}

// ===================================================================
//  Yeti Cub (Frost): a shaggy white snowball of a cub with a pale blue
//  face, tiny ivory horns, rosy cheeks, huge padded feet and frost
//  crystals growing out of its back
// ===================================================================
enum { YE_BODY, YE_HEAD, YE_ARM_L, YE_ARM_R, YE_LEG_L, YE_LEG_R };
static void buildYeti(PetModel* P) {
    pc(1, 240, 245, 252, 0); pc(2, 218, 226, 240, 0); pc(3, 255, 255, 255, 0); pc(4, 150, 188, 228, 0);
    pc(5, 112, 150, 200, 0); pc(6, 30, 34, 60, 0); pc(7, 255, 255, 255, 0); pc(8, 238, 150, 170, 0);
    pc(9, 240, 230, 200, 0); pc(10, 196, 180, 150, 0); pc(11, 140, 240, 255, 1); pc(12, 210, 252, 255, 1);
    pc(13, 92, 126, 176, 0); pc(14, 60, 70, 110, 0);
    partBegin(-12, 4, -10, 12, 26, 11);
    RBox(-9, 6, -7, 9, 22, 9, 6.0f, 1);                             // round fluffy body
    RBox(-6, 7, -8, 6, 17, -2, 3.5f, 2);                            // a greyer belly
    fur(-12, 4, -10, 12, 26, 11, 1, 1, 1, 2, 11);
    static const int CRY[4][3] = { { -3, 20, 5 }, { 2, 21, 4 }, { -1, 18, 8 }, { 4, 17, 7 } };   // frost crystals on the back
    for (int i = 0; i < 4; i++) {
        int x = CRY[i][0], y = CRY[i][1], z = CRY[i][2], h = 3 + (i & 1) * 2;
        for (int k = 0; k < h; k++) { V(x, y + k, z + k / 2, 11); V(x + 1, y + k, z + k / 2, k < h - 1 ? 11 : 12); }
        V(x, y + h, z + h / 2, 12);
    }
    partEnd(&P->part[YE_BODY], 0, 6, 0);
    partBegin(-10, 16, -13, 10, 36, 6);
    RBox(-7.5f, 18, -9, 7.5f, 31, 4, 5.0f, 1);                      // head
    fur(-10, 16, -13, 10, 36, 6, 1, 1, 1, 2, 23);
    RBox(-5, 19, -10, 5, 27, -5, 2.6f, 4);                          // the blue face
    RBox(-3, 19, -11, 3, 23, -7, 1.6f, 5);                          // muzzle
    B(-1, 22, -12, 1, 23, -11, 14);                                 // nose
    front(-1, 20, 6); front(0, 20, 6); front(-2, 21, 6); front(1, 21, 6);   // smile
    front(-2, 20, 7); front(1, 20, 7);                               // little fangs
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -4;
        frontRow(x0, x0 + 3, 24, 6); frontRow(x0, x0 + 3, 25, 6); frontRow(x0 + (s ? 0 : 1), x0 + (s ? 2 : 3), 26, 6);
        front(s ? x0 + 1 : x0 + 1, 25, 7);                           // shine
        front(s ? x0 + 2 : x0, 22, 8);                               // rosy cheek
    }
    for (int x = -5; x < 5; x++) { int z = 999; for (int zz = -13; zz < 6; zz++) if (Gt(x, 28, zz)) { z = zz; break; } if (z < 999) V(x, 28, z, (x & 1) ? 3 : 1); }   // fringe
    for (int s = 0; s < 2; s++) {                                    // tiny ivory horns
        MIR = !s;
        B(4, 30, -4, 6, 32, -2, 9); V(5, 32, -3, 9); V(5, 33, -2, 10); V(6, 33, -2, 10);
        MIR = false;
    }
    partEnd(&P->part[YE_HEAD], 0, 20, -2);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(7, 6, -7, 15, 22, 6);
        RBox(8, 8, -4, 13, 20, 3, 2.4f, 1);
        fur(7, 6, -7, 15, 22, 6, 1, 1, 1, 2, 41);
        RBox(8.5f, 7, -5, 12.5f, 11, 1, 1.8f, 4);                    // blue paw
        V(9, 7, -5, 14); V(11, 7, -5, 14);
        partEnd(&P->part[s ? YE_ARM_R : YE_ARM_L], 10.5f, 18, 0);
        partBegin(1, 0, -10, 10, 10, 6);
        RBox(2, 3, -4, 8, 10, 4, 2.4f, 1);
        fur(1, 0, -10, 10, 10, 6, 1, 1, 1, 2, 57);
        RBox(1.5f, 0, -9, 8.5f, 4, 4, 1.8f, 4);                      // big padded foot
        Rc(1, 0, -10, 10, 1, 6, 13);                                 // its sole
        V(2, 1, -9, 9); V(4, 1, -10, 9); V(6, 1, -10, 9); V(8, 1, -9, 9);   // toe claws
        partEnd(&P->part[s ? YE_LEG_R : YE_LEG_L], 5, 8, 0);
        MIR = false;
    }
}

// ===================================================================
//  Snow Owl (Frost): a round snowy owl flecked with grey, great golden
//  eyes in a heart-shaped face, a hooked beak, ear tufts, layered wing
//  feathers with grey-barred tips and feathered feet with dark talons
// ===================================================================
enum { OW_BODY, OW_HEAD, OW_WING_L, OW_WING_R };
static void buildOwl(PetModel* P) {
    pc(1, 244, 246, 252, 0); pc(2, 210, 216, 228, 0); pc(3, 120, 126, 140, 0); pc(4, 255, 255, 255, 0);
    pc(5, 255, 204, 60, 1); pc(6, 20, 20, 26, 0); pc(7, 60, 54, 50, 0); pc(8, 232, 160, 60, 0);
    pc(9, 255, 255, 255, 0); pc(10, 190, 230, 255, 1); pc(11, 88, 92, 104, 0); pc(12, 234, 236, 244, 0);
    partBegin(-9, 0, -8, 9, 20, 10);
    RBox(-6.5f, 3, -5.5f, 6.5f, 17, 6.5f, 5.0f, 1);                 // round body
    for (int y = 4; y < 17; y++) for (int z = -6; z < 8; z++) for (int x = -7; x < 7; x++)   // grey flecks in rows
        if (Gt(x, y, z) == 1 && (y % 3 == 0) && (hsh((unsigned)(x * 5 + y * 31 + z * 17)) % 3 == 0)) V(x, y, z, 3);
    RcIf(-9, 0, -8, 9, 14, -3, 3, 1);                               // a clean white chest
    for (int z = 5; z < 10; z++) for (int x = -3; x < 3; x++) if (z - 5 < 3 - abs(x + 0) / 2) V(x, 4 + (z - 5) / 2, z, (x + z) & 1 ? 2 : 3);   // tail
    for (int s = 0; s < 2; s++) {                                    // feathered feet with talons
        int x0 = s ? 1 : -4;
        B(x0, 0, -3, x0 + 3, 4, 1, 12);
        V(x0, 0, -4, 7); V(x0 + 1, 0, -4, 7); V(x0 + 2, 0, -4, 7); V(x0 + 1, 0, 1, 7);
    }
    partEnd(&P->part[OW_BODY], 0, 0, 0);
    partBegin(-9, 12, -10, 9, 30, 7);
    RBox(-6.5f, 14, -6.5f, 6.5f, 25, 5.5f, 4.6f, 1);                // head
    for (int y = 21; y < 26; y++) for (int z = -7; z < 6; z++) for (int x = -7; x < 7; x++)
        if (Gt(x, y, z) == 1 && z > -3 && hsh((unsigned)(x * 7 + y * 13 + z * 3)) % 4 == 0) V(x, y, z, 3);
    for (int s = 0; s < 2; s++) {                                    // the facial disc + great eyes
        int x0 = s ? 1 : -5;
        for (int y = 17; y < 22; y++) for (int x = x0; x < x0 + 4; x++) front(x, y, 4);
        for (int y = 18; y < 21; y++) frontRow(x0 + (s ? 0 : 1), x0 + (s ? 3 : 4), y, 5);
        front(x0 + (s ? 1 : 2), 19, 6); front(x0 + (s ? 1 : 2), 20, 6); front(x0 + (s ? 2 : 1), 19, 6);
        front(x0 + (s ? 1 : 2), 20, 9);                              // the glint
        frontRow(x0, x0 + 4, 22, 2);                                 // brows
        MIR = !s;                                                    // ear tufts
        B(4, 24, -3, 6, 26, 0, 2); V(5, 26, -2, 3); V(5, 27, -1, 3);
        MIR = false;
    }
    B(-1, 16, -8, 1, 19, -7, 8); V(-1, 15, -8, 7); V(0, 15, -8, 7); V(-1, 18, -9, 8); V(0, 18, -9, 8);   // hooked beak
    V(-1, 24, -7, 10); V(0, 24, -7, 10); V(0, 25, -6, 10);          // a frosty crest
    partEnd(&P->part[OW_HEAD], 0, 15, 0);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(4, 4, -6, 26, 16, 14);
        for (int f = 0; f < 6; f++) {                                // layered feathers fanning out
            float a = 0.25f + f * 0.17f;
            int len = 9 + f * 2;
            for (int t = 0; t < len; t++) {
                int x = 6 + (int)floorf(cosf(a) * t * 0.95f), z = -3 + f * 2 + (int)floorf(sinf(a) * t * 0.55f);
                int c = t > len - 4 ? ((t & 1) ? 3 : 11) : (t > len - 7 && (t & 1)) ? 3 : f < 2 ? 12 : 1;
                V(x, 10, z, c); V(x, 10, z + 1, c);
                if (t < 6) V(x, 11, z, f < 3 ? 2 : 1);
            }
        }
        B(5, 9, -4, 9, 12, 6, 1);                                    // the shoulder
        partEnd(&P->part[s ? OW_WING_R : OW_WING_L], 6, 10.5f, 0);
        MIR = false;
    }
}

// ===================================================================
//  Shroomling (Fungal): a little mushroom kid. A big domed violet cap
//  with glowing spots and pleated gills under the rim, a cream stem body
//  with a shy face, stubby arms and feet, a baby mushroom on its cap
// ===================================================================
enum { SH_BODY, SH_CAP, SH_ARM_L, SH_ARM_R, SH_LEG_L, SH_LEG_R };
static void buildShroom(PetModel* P) {
    pc(1, 238, 226, 202, 0); pc(2, 210, 194, 166, 0); pc(3, 152, 72, 176, 0); pc(4, 104, 44, 132, 0);
    pc(5, 196, 116, 216, 0); pc(6, 120, 255, 196, 1); pc(7, 220, 255, 232, 1); pc(8, 214, 184, 204, 0);
    pc(9, 164, 122, 156, 0); pc(10, 26, 18, 34, 0); pc(11, 255, 255, 255, 0); pc(12, 244, 156, 176, 0);
    pc(13, 98, 42, 66, 0); pc(14, 150, 112, 84, 0); pc(15, 226, 72, 64, 0); pc(16, 255, 236, 226, 0);
    partBegin(-8, 2, -8, 8, 17, 8);
    RBox(-6, 3, -5.5f, 6, 9, 5.5f, 3.2f, 1);                         // the stem, wider at the bottom
    RBox(-5, 6, -4.5f, 5, 16, 4.5f, 3.2f, 1);
    for (int y = 3; y < 16; y++) for (int z = -6; z < 7; z++) for (int x = -7; x < 7; x++)   // fibrous streaks
        if (Gt(x, y, z) == 1 && hsh((unsigned)(x * 977 + z * 131 + (y / 3) * 7)) % 5 == 0) V(x, y, z, 2);
    for (int s = 0; s < 2; s++) {                                    // big shy eyes
        int x0 = s ? 1 : -4;
        frontRow(x0, x0 + 3, 10, 10); frontRow(x0, x0 + 3, 11, 10); frontRow(x0, x0 + 3, 12, 10);
        front(s ? x0 + 1 : x0 + 1, 12, 11); front(s ? x0 + 2 : x0, 11, 11);
        front(s ? x0 + 2 : x0, 8, 12); front(s ? x0 + 3 : x0 - 1, 8, 12);    // blush
    }
    front(-1, 8, 13); front(0, 8, 13); front(-2, 9, 13); front(1, 9, 13);    // a tiny smile
    partEnd(&P->part[SH_BODY], 0, 3, 0);
    partBegin(-13, 12, -13, 13, 31, 13);
    RBoxC(-10, 10, -10, 10, 24, 10, 6.8f, 15, 3);       // the dome
    for (int z = -12; z < 12; z++) for (int x = -12; x < 12; x++) {   // the rim curls down, gills underneath
        float r = sqrtf((x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f));
        if (r < 9.6f && r > 4.5f) {
            float a = atan2f(z + 0.5f, x + 0.5f);
            V(x, 14, z, ((int)floorf(a * 9.55f) & 1) ? 9 : 8);
        }
        if (r < 10.1f && r > 8.4f) { V(x, 14, z, 4); V(x, 15, z, 4); }
    }
    for (int y = 15; y < 31; y++) for (int z = -13; z < 13; z++) for (int x = -13; x < 13; x++) {  // shading: light crown, dark rim
        if (Gt(x, y, z) != 3) continue;
        if (y >= 23) V(x, y, z, 5);
        else if (y <= 16) V(x, y, z, 4);
    }
    static const int SP[][3] = { { 0, 0, 3 }, { -5, -3, 2 }, { 5, -4, 2 }, { 4, 5, 2 }, { -4, 5, 2 }, { 0, -8, 1 }, { 8, 1, 1 }, { -8, 0, 1 }, { 1, 8, 1 }, { -2, -6, 1 } };
    for (unsigned i = 0; i < sizeof SP / sizeof SP[0]; i++)          // glowing spots, brighter middles
        for (int dz = -SP[i][2]; dz <= SP[i][2]; dz++) for (int dx = -SP[i][2]; dx <= SP[i][2]; dx++) {
            if (dx * dx + dz * dz > SP[i][2] * SP[i][2] + 1) continue;
            int x = SP[i][0] + dx, z = SP[i][1] + dz, t = topY(x, z);
            if (t < 15) continue;
            V(x, t, z, (dx == 0 && dz == 0) ? 7 : 6);
        }
    B(3, 22, 1, 5, 26, 3, 16); Ell(4, 26.5f, 2, 2.3f, 1.3f, 2.3f, 15);   // a baby mushroom on the cap
    V(3, 27, 2, 16); V(5, 26, 1, 16);
    partEnd(&P->part[SH_CAP], 0, 14, 0);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(4, 5, -4, 10, 12, 3);
        B(5, 8, -1, 7, 11, 1, 1);
        Ell(7.5f, 7.5f, -0.5f, 1.6f, 1.6f, 1.6f, 1);
        V(8, 7, -2, 2);
        partEnd(&P->part[s ? SH_ARM_R : SH_ARM_L], 5.5f, 10, 0);
        partBegin(0, 0, -6, 7, 5, 4);
        RBox(1, 1, -3, 5, 5, 2, 1.4f, 1);
        RBox(0.5f, 0, -5, 5.5f, 2, 2.5f, 0.9f, 14);                  // little brown boots
        V(1, 1, -5, 2); V(3, 1, -5, 2);
        partEnd(&P->part[s ? SH_LEG_R : SH_LEG_L], 3, 4, 0);
        MIR = false;
    }
}

// ===================================================================
//  Spore Toad (Fungal): a squat warty swamp toad with bulging golden
//  eyes, a wide grin, a puffing throat sac, glowing spore sacs and a
//  little mushroom on its back, folded jumping legs, and a long tongue
// ===================================================================
enum { TO_BODY, TO_THROAT, TO_TONGUE, TO_LEG_L, TO_LEG_R, TO_ARM_L, TO_ARM_R };
static void buildToad(PetModel* P) {
    pc(1, 96, 146, 98, 0); pc(2, 64, 104, 72, 0); pc(3, 220, 216, 164, 0); pc(4, 132, 176, 108, 0);
    pc(5, 132, 84, 156, 0); pc(6, 196, 255, 120, 1); pc(7, 250, 255, 206, 1); pc(8, 250, 206, 80, 0);
    pc(9, 18, 18, 22, 0); pc(10, 48, 30, 40, 0); pc(11, 232, 108, 140, 0); pc(12, 252, 172, 192, 0);
    pc(13, 238, 206, 172, 0); pc(14, 255, 255, 255, 0); pc(15, 204, 182, 132, 0); pc(16, 236, 236, 224, 0);
    partBegin(-12, 0, -12, 12, 22, 12);
    RBox(-10, 1, -9, 10, 13, 10, 5.2f, 1);                           // the squat body + head in one
    RcIf(-12, 0, -12, 12, 5, 12, 1, 3);                              // pale belly
    for (int y = 5; y < 14; y++) for (int z = -10; z < 11; z++) for (int x = -11; x < 11; x++) {   // warts + spots
        if (Gt(x, y, z) != 1) continue;
        unsigned h = hsh((unsigned)(x * 31 + y * 1013 + z * 7919));
        if (h % 11 == 0) V(x, y, z, 4);
        else if (h % 23 == 1 && y > 8) V(x, y, z, 5);
        else if (y >= 12) V(x, y, z, 2);
    }
    for (int x = -9; x <= 8; x++) front(x, 6, 10);                    // the wide mouth line
    front(-10, 7, 10); front(9, 7, 10);
    for (int s = 0; s < 2; s++) {                                     // bulging eyes on top
        float cx = s ? 5.0f : -5.0f;
        Ell(cx, 13.5f, -5.5f, 3.2f, 3.0f, 3.0f, 8);
        for (int x = (int)cx - 3; x <= (int)cx + 3; x++) for (int z = -9; z <= -2; z++) { int t = topY(x, z); if (t >= 15) V(x, t, z, 2); }   // lids
        for (int x = (int)cx - 1; x <= (int)cx; x++) for (int y = 13; y <= 14; y++)   // a round pupil + a shine
            for (int z = -12; z < 0; z++) if (Gt(x, y, z)) { V(x, y, z, (y == 14 && x == (int)cx - (s ? 0 : 1)) ? 14 : 9); break; }
        front(s ? 7 : -8, 9, 4); front(s ? 7 : -8, 8, 4);             // cheek warts
        V(s ? 1 : -2, 9, -10, 10);                                    // nostrils
    }
    static const float SAC[4][3] = { { -4, 12, 3 }, { 4, 12, 4 }, { -1, 12.5f, 7 }, { 6, 10, 7.5f } };
    for (int i = 0; i < 4; i++) {                                     // glowing spore sacs
        Ell(SAC[i][0], SAC[i][1], SAC[i][2], 1.8f, 1.6f, 1.8f, 6);
        V((int)SAC[i][0], (int)SAC[i][1] + 1, (int)SAC[i][2], 7);
    }
    B(-6, 12, 0, -4, 16, 2, 16); Ell(-5, 16.5f, 1, 2.6f, 1.4f, 2.6f, 5);   // a mushroom on its back
    V(-6, 17, 0, 6); V(-4, 17, 2, 6); V(-5, 18, 1, 6);
    partEnd(&P->part[TO_BODY], 0, 0, 0);
    partBegin(-6, 0, -12, 6, 8, -4);                                  // the throat sac
    Ell(0, 4.0f, -8, 4.2f, 2.8f, 2.6f, 13);
    V(-1, 3, -11, 16); V(1, 2, -11, 16);
    partEnd(&P->part[TO_THROAT], 0, 5, -7);
    partBegin(-3, 4, -30, 3, 9, -6);                                  // the tongue (out only while it strikes)
    B(-1, 6, -26, 1, 7, -7, 11);
    Ell(0, 6.5f, -27, 2.2f, 1.4f, 2.2f, 12);
    partEnd(&P->part[TO_TONGUE], 0, 6.5f, -8);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(5, 0, -4, 17, 9, 13);                               // folded hind leg + webbed foot
        RBox(7, 1, 0, 13, 8, 10, 2.6f, 1);
        RcIf(7, 1, 0, 13, 3, 10, 1, 3);
        RBox(9, 0, -3, 15, 2, 4, 0.8f, 15);
        for (int k = 0; k < 3; k++) V(10 + k * 2, 0, -4, 15);
        V(10, 6, 3, 4); V(12, 5, 6, 4);
        partEnd(&P->part[s ? TO_LEG_R : TO_LEG_L], 9, 4, 5);
        partBegin(4, 0, -12, 10, 7, -3);                              // front arm
        B(5, 1, -9, 7, 6, -6, 1);
        B(4, 0, -11, 9, 1, -7, 15); V(4, 0, -12, 15); V(6, 0, -12, 15); V(8, 0, -12, 15);
        partEnd(&P->part[s ? TO_ARM_R : TO_ARM_L], 6, 5, -7);
        MIR = false;
    }
}

// ===================================================================
//  Glow Moth (Fungal): a fluffy moth with a snowy ruff, feathery
//  antennae, big dark eyes, a lantern-glowing tail, and two pairs of
//  veined wings with glowing eyespots and long trailing tails
// ===================================================================
enum { MT_BODY, MT_WF_L, MT_WF_R, MT_WB_L, MT_WB_R };
static void mothWing(int back) {
    // an elliptical wing lobe at y = 12, veins, a dark edge band, a glowing rim and an eyespot
    float cx = back ? 9.5f : 12.5f, cz = back ? 5.5f : -3.5f, rx = back ? 7.5f : 10.5f, rz = back ? 5.5f : 6.0f;
    int y = back ? 11 : 12;
    for (int z = -12; z < 20; z++) for (int x = 2; x < 26; x++) {
        float dx = (x + 0.5f - cx) / rx, dz = (z + 0.5f - cz) / rz, d = dx * dx + dz * dz;
        if (d > 1.0f || x < 3) continue;
        float rr = sqrtf(d);
        int c = rr > 0.92f ? 15 : rr > 0.78f ? 7 : rr > 0.5f ? 6 : 5;
        V(x, y, z, c);
    }
    if (back) {                                                       // the long trailing tail
        for (int t = 0; t < 12; t++) {
            int x = 11 + t / 3, z = 9 + t;
            V(x, y, z, t > 8 ? 15 : 6); V(x + 1, y, z, t > 8 ? 8 : 7);
        }
    }
    for (int v = 0; v < 4; v++) {                                     // raised veins from the root
        float a = (back ? 0.2f : -0.75f) + v * (back ? 0.32f : 0.28f);
        for (int t = 2; t < (back ? 9 : 13); t++) {
            int x = 3 + (int)floorf(cosf(a) * t), z = (back ? 2 : -1) + (int)floorf(sinf(a) * t);
            if (Gt(x, y, z)) V(x, y + 1, z, 10);
        }
    }
    float ex = back ? 10.5f : 14.5f, ez = back ? 6.0f : -4.0f, er = back ? 2.2f : 3.0f;
    for (int z = (int)(ez - er - 1); z <= (int)(ez + er + 1); z++) for (int x = (int)(ex - er - 1); x <= (int)(ex + er + 1); x++) {
        float d = sqrtf((x + 0.5f - ex) * (x + 0.5f - ex) + (z + 0.5f - ez) * (z + 0.5f - ez));
        if (d <= er + 0.6f && Gt(x, y, z)) { V(x, y, z, d < 1.0f ? 9 : d < er - 0.4f ? 8 : 12); V(x, y + 1, z, d < 1.0f ? 9 : d < er - 0.4f ? 8 : 12); }
    }
}
static void buildMoth(PetModel* P) {
    pc(1, 234, 224, 204, 0); pc(2, 200, 188, 166, 0); pc(3, 252, 250, 244, 0); pc(4, 140, 196, 166, 0);
    pc(5, 160, 228, 204, 0); pc(6, 112, 196, 184, 0); pc(7, 60, 110, 132, 0); pc(8, 255, 214, 100, 1);
    pc(9, 255, 255, 220, 1); pc(10, 226, 250, 240, 0); pc(11, 180, 255, 210, 1); pc(12, 30, 30, 52, 0);
    pc(13, 255, 255, 255, 0); pc(14, 206, 172, 118, 0); pc(15, 150, 255, 226, 1); pc(16, 120, 100, 90, 0);
    partBegin(-9, 2, -15, 9, 26, 15);
    Ell(0, 12, -2, 4.6f, 4.6f, 4.6f, 1);                              // the fuzzy thorax
    fur(-6, 7, -7, 6, 18, 3, 1, 1, 2, 3, 5);
    for (float a = 0; a < 6.28f; a += 0.3f)                           // the snowy ruff around the neck
        V((int)floorf(cosf(a) * 4.4f), (int)floorf(11.5f + sinf(a) * 4.4f), -6, 3);
    Ell(0, 12.5f, -8, 3.6f, 3.4f, 3.0f, 1);                           // head
    for (int s = 0; s < 2; s++) {                                     // big dark eyes on the sides
        float ex = s ? 2.6f : -2.6f;
        Ell(ex, 12.5f, -9.2f, 1.7f, 2.0f, 1.7f, 12);
        V(s ? 3 : -4, 13, -11, 13);
    }
    V(-1, 10, -11, 2); V(0, 10, -11, 2);                              // tiny mouth parts
    RBox(-3, 9, 1, 3, 15, 12, 2.6f, 1);                               // abdomen, banded, a lantern tip
    for (int z = 3; z < 12; z += 3) Rc(-4, 8, z, 4, 16, z + 1, 4);
    Rc(-4, 8, 10, 4, 16, 13, 11); V(0, 12, 12, 9);
    for (int s = 0; s < 2; s++) {                                     // feathery antennae
        MIR = !s;
        for (int t = 0; t < 9; t++) {                                 // a thin shaft with feathery side barbs
            int x = 1 + t / 3, y = 15 + t, z = -9 - t / 2;
            V(x, y, z, 14);
            if (t > 1 && t < 8 && !(t & 1)) { V(x + 1, y - 1, z, 14); V(x - 1, y - 1, z - 1, 14); }
        }
        for (int k = 0; k < 3; k++) line(2, 9, -4 + k * 3, 5, 4, -5 + k * 4, 16);   // legs
        MIR = false;
    }
    partEnd(&P->part[MT_BODY], 0, 0, 0);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(2, 11, -12, 26, 14, 4);
        mothWing(0);
        partEnd(&P->part[s ? MT_WF_R : MT_WF_L], 3, 12.5f, -2);
        partBegin(2, 10, -1, 20, 13, 22);
        mothWing(1);
        partEnd(&P->part[s ? MT_WB_R : MT_WB_L], 3, 11.5f, 2);
        MIR = false;
    }
}

// ===================================================================
//  Moon Rabbit (Celestial): a lavender-white bunny with a glowing
//  crescent on its brow, starry blue eyes, a navy collar with a little
//  moon charm, long ears (one floppy), big hind feet, a cotton tail
// ===================================================================
enum { RB_BODY, RB_HEAD, RB_EAR_L, RB_EAR_R, RB_LEG_L, RB_LEG_R, RB_TAIL };
static void buildRabbit(PetModel* P) {
    pc(1, 234, 230, 248, 0); pc(2, 198, 192, 226, 0); pc(3, 252, 252, 255, 0); pc(4, 242, 172, 204, 0);
    pc(5, 255, 236, 140, 1); pc(6, 64, 78, 168, 0); pc(7, 255, 255, 255, 0); pc(8, 238, 128, 168, 0);
    pc(9, 60, 54, 90, 0); pc(10, 190, 222, 255, 1); pc(11, 232, 184, 206, 0); pc(12, 246, 190, 214, 0);
    pc(13, 255, 255, 255, 0); pc(14, 50, 58, 124, 0); pc(15, 120, 150, 230, 0);
    partBegin(-9, 0, -9, 9, 18, 11);
    RBox(-6, 2, -5, 6, 15, 9, 5.0f, 1);                               // a sitting pear-shaped body
    RBox(-5, 3, -6.5f, 5, 12, 0, 3.0f, 3);                            // a fluffy white chest
    fur(-9, 2, -9, 9, 16, 11, 1, 1, 2, 1, 71);
    for (int s = 0; s < 2; s++) {                                     // little front paws
        int x0 = s ? 1 : -4;
        B(x0, 0, -6, x0 + 3, 4, -3, 1); V(x0 + 1, 0, -7, 11); V(x0 + (s ? 2 : 0), 0, -7, 1);
    }
    for (float a = 0; a < 6.28f; a += 0.22f) {                        // the starry collar
        int x = (int)floorf(cosf(a) * 4.6f), z = (int)floorf(2 + sinf(a) * 4.6f);
        V(x, 14, z, 14); V(x, 13, z, (int)(a * 4.5f) % 5 == 0 ? 10 : 14);
    }
    B(-1, 10, -6, 1, 13, -5, 5); V(-1, 12, -7, 5); V(0, 11, -7, 5);   // the moon charm
    partEnd(&P->part[RB_BODY], 0, 0, 0);
    partBegin(-9, 12, -12, 9, 26, 5);
    RBox(-5.5f, 14, -8, 5.5f, 24, 3, 4.2f, 1);                        // head
    Ell(-4, 16.5f, -6, 2.6f, 2.2f, 2.4f, 1); Ell(4, 16.5f, -6, 2.6f, 2.2f, 2.4f, 1);   // chubby cheeks
    RBox(-3, 15, -10, 3, 19, -6, 1.6f, 3);                            // muzzle
    B(-1, 18, -11, 1, 19, -10, 8);                                    // nose
    front(-1, 16, 9); front(0, 16, 9); front(-2, 17, 9); front(1, 17, 9);   // mouth
    front(-1, 15, 13); front(0, 15, 13);                              // buck teeth
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -3;
        for (int y = 19; y < 22; y++) frontRow(x0, x0 + 2, y, 6);     // starry blue eyes
        front(s ? x0 : x0 + 1, 21, 7); front(s ? x0 + 1 : x0, 19, 10);
        front(s ? x0 + 2 : x0 - 1, 17, 12); front(s ? x0 + 3 : x0 - 2, 17, 12);   // blush
    }
    front(-2, 23, 5); front(-1, 23, 5); front(0, 23, 5); front(1, 23, 5); front(-3, 22, 5); front(2, 22, 5);   // the crescent
    front(-1, 22, 1); front(0, 22, 1);
    fur(-9, 21, -12, 9, 26, 5, 1, 1, 2, 3, 83);
    partEnd(&P->part[RB_HEAD], 0, 15, -3);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(0, 22, -5, 8, 40, 2);                               // a long ear, pink inside, a star near the tip
        for (int t = 0; t < 15; t++) {
            int w = t < 10 ? 3 : t < 13 ? 2 : 1, x0 = 2 + (t > 7 ? 1 : 0);
            for (int x = x0; x < x0 + w; x++) {
                V(x, 23 + t, -1, t >= 12 ? 2 : 1); V(x, 23 + t, 0, t >= 12 ? 2 : 1);
                V(x, 23 + t, -2, (w == 3 && x == x0 + 1 && t > 1 && t < 11) ? 4 : t >= 12 ? 2 : 1);
            }
        }
        V(3, 33, -3, 10);
        partEnd(&P->part[s ? RB_EAR_R : RB_EAR_L], 3, 23, -1);
        partBegin(2, 0, -8, 11, 11, 10);                              // big hind leg + long foot
        RBox(3, 2, 0, 9, 10, 8, 2.8f, 1);
        RBox(3.5f, 0, -6, 8.5f, 3, 6, 1.4f, 1);
        Rc(3, 0, -7, 9, 1, 6, 11);
        V(4, 1, -7, 2); V(6, 1, -7, 2); V(8, 1, -7, 2);
        partEnd(&P->part[s ? RB_LEG_R : RB_LEG_L], 6, 6, 4);
        MIR = false;
    }
    partBegin(-4, 3, 7, 4, 11, 15);
    Ell(0, 7, 10.5f, 2.9f, 2.9f, 2.5f, 13);
    V(-1, 9, 12, 10);
    partEnd(&P->part[RB_TAIL], 0, 7, 9);
}

// ===================================================================
//  Star Whale (Celestial): a little sky whale, deep blue with nebula
//  patches and a back full of glowing stars joined into constellations,
//  a pale pleated belly, a kind eye, flippers and wide tail flukes
// ===================================================================
enum { WH_BODY, WH_TAIL, WH_FIN_L, WH_FIN_R };
static void buildWhale(PetModel* P) {
    pc(1, 52, 66, 146, 0); pc(2, 36, 44, 106, 0); pc(3, 194, 206, 238, 0); pc(4, 150, 166, 214, 0);
    pc(5, 255, 248, 196, 1); pc(6, 150, 228, 255, 1); pc(7, 112, 80, 176, 0); pc(8, 16, 16, 34, 0);
    pc(9, 255, 255, 255, 0); pc(10, 84, 104, 194, 0); pc(11, 120, 150, 232, 1); pc(12, 24, 30, 70, 0);
    pc(13, 230, 156, 210, 0);
    partBegin(-10, 2, -20, 10, 22, 16);
    RBox(-8, 4, -18, 8, 18, 4, 6.2f, 1);                              // the big round head + chest
    RBox(-6.5f, 6, -2, 6.5f, 16.5f, 15, 5.0f, 1);                     // tapering to the tail
    for (int y = 2; y < 22; y++) for (int z = -20; z < 16; z++) for (int x = -10; x < 10; x++) {
        if (Gt(x, y, z) != 1) continue;
        unsigned h = hsh((unsigned)((x + 32) / 3) * 92821u + (unsigned)((y + 32) / 3) * 68917u + (unsigned)((z + 32) / 4) * 1237u);
        if (y < 9 && (z < 8 || y < 7)) V(x, y, z, (x & 1) && y < 7 ? 4 : 3);   // pleated pale belly
        else if (y >= 15) V(x, y, z, h % 4 == 0 ? 7 : 2);                        // dark back, nebula patches
        else if (h % 7 == 0) V(x, y, z, 7);
    }
    static const int ST[][2] = { { -3, -12 }, { 2, -8 }, { -1, -3 }, { 3, 2 }, { -2, 7 }, { 1, 11 }, { 5, -2 }, { -5, 0 } };
    for (unsigned i = 0; i + 1 < 6; i++) {                            // a constellation down the back
        int x0 = ST[i][0], z0 = ST[i][1], x1 = ST[i + 1][0], z1 = ST[i + 1][1];
        int n = abs(z1 - z0) > abs(x1 - x0) ? abs(z1 - z0) : abs(x1 - x0);
        for (int k = 1; k < n; k++) { int x = x0 + (x1 - x0) * k / n, z = z0 + (z1 - z0) * k / n, t = topY(x, z); if (t > 0) V(x, t, z, 11); }
    }
    for (unsigned i = 0; i < sizeof ST / sizeof ST[0]; i++) {
        int x = ST[i][0], z = ST[i][1], t = topY(x, z);
        V(x, t, z, (i & 1) ? 6 : 5); V(x, t + 1, z, (i & 1) ? 6 : 5);
    }
    for (int y = 9; y < 15; y++) for (int z = -16; z < 12; z++) for (int x = -9; x < 9; x++)   // scattered stars on the flanks
        if (Gt(x, y, z) && hsh((unsigned)(x * 7 + y * 131 + z * 1031)) % 41 == 0) V(x, y, z, 5);
    B(-1, 18, -9, 1, 19, -7, 12);                                     // blowhole
    for (int s = 0; s < 2; s++) {                                     // eye, cheek, the long smile
        int sx = s ? 1 : -1;
        for (int x = s ? 9 : -10; s ? x >= 0 : x < 0; x -= sx) if (Gt(x, 10, -12)) { V(x, 10, -12, 8); V(x, 11, -12, 8); V(x, 11, -13, 9); V(x, 10, -11, 8); break; }
        for (int z = -18; z < -6; z++) {
            int y = 8 + (z > -10 ? 1 : 0);
            for (int x = s ? 9 : -10; s ? x >= 0 : x < 0; x -= sx) if (Gt(x, y, z)) { V(x, y, z, 12); break; }
        }
        for (int x = s ? 9 : -10; s ? x >= 0 : x < 0; x -= sx) if (Gt(x, 9, -15)) { V(x, 9, -15, 13); break; }
    }
    partEnd(&P->part[WH_BODY], 0, 0, 0);
    partBegin(-13, 6, 12, 13, 17, 30);
    RBox(-4.5f, 8, 12, 4.5f, 15, 21, 3.0f, 1);                        // the tail stock
    RcIf(-13, 6, 12, 13, 10, 30, 1, 3);
    for (int z = 20; z < 30; z++) for (int x = -13; x < 13; x++) {    // the flukes: two swept lobes, a notch
        float ax = fabsf(x + 0.5f), lead = 20 + ax * 0.45f, trail = 25.5f + ax * 0.35f - (ax < 1.5f ? 1.5f : 0) - (ax > 9 ? (ax - 9) * 1.6f : 0);
        if (ax > 12.5f || z < lead || z > trail) continue;
        int c = (z > trail - 1.2f || ax > 11) ? 10 : 1;
        V(x, 11, z, c); V(x, 12, z, (ax > 3 && hsh((unsigned)(x * 3 + z * 17)) % 9 == 0) ? 6 : c == 10 ? 10 : 2);
    }
    partEnd(&P->part[WH_TAIL], 0, 11.5f, 13);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(6, 4, -12, 20, 10, 2);
        for (int z = -11; z < 2; z++) for (int x = 6; x < 19; x++) { // a long flipper, pale underside, star tip
            float t = (x - 6) / 12.0f, zc = -7 + t * 4.5f, hw = 3.2f - t * 2.2f;
            if (fabsf(z + 0.5f - zc) > hw) continue;
            V(x, 7, z, fabsf(z + 0.5f - zc) > hw - 1 ? 10 : 1); V(x, 6, z, 3);
        }
        V(17, 8, -2, 6); V(16, 8, -3, 5);
        partEnd(&P->part[s ? WH_FIN_R : WH_FIN_L], 7, 7, -6);
        MIR = false;
    }
}

// ===================================================================
//  Astral Phoenix (Celestial): a violet firebird whose feathers burn
//  pink, orange and gold toward the tips, a glowing crest of three
//  plumes, a golden hooked beak and mask, and long streaming tail
//  feathers that each end in a cosmic eye
// ===================================================================
enum { PH_BODY, PH_HEAD, PH_WING_L, PH_WING_R, PH_TAIL };
static int fireGrad(float t) { return t < 0.45f ? 1 : t < 0.65f ? 10 : t < 0.8f ? 4 : t < 0.93f ? 3 : 6; }
static void buildPhoenix(PetModel* P) {
    pc(1, 132, 72, 204, 0); pc(2, 86, 42, 152, 0); pc(3, 255, 204, 84, 1); pc(4, 255, 132, 64, 1);
    pc(5, 120, 232, 255, 1); pc(6, 255, 250, 226, 1); pc(7, 244, 194, 84, 0); pc(8, 22, 12, 40, 0);
    pc(9, 255, 255, 255, 0); pc(10, 232, 112, 204, 0); pc(11, 64, 40, 64, 0); pc(12, 255, 255, 255, 1);
    pc(13, 188, 136, 238, 0); pc(14, 200, 150, 60, 0);
    partBegin(-8, 0, -9, 8, 20, 10);
    RBox(-5, 6, -6, 5, 16, 7, 4.0f, 1);                               // body
    RBox(-4, 7, -6.5f, 4, 15, 1, 3.4f, 13);                           // a pale breast
    RcIf(-6, 6, -1, 6, 16, 8, 13, 1);
    for (int y = 6; y < 16; y++) for (int z = -7; z < 8; z++) for (int x = -6; x < 6; x++) {   // scalloped feather rows
        int c = Gt(x, y, z);
        if ((c == 1 || c == 13) && ((y + (x & 1)) % 3 == 0)) V(x, y, z, c == 13 ? 10 : 2);
    }
    for (int s = 0; s < 2; s++) {                                     // golden legs + dark talons
        int x0 = s ? 1 : -3;
        B(x0, 2, -1, x0 + 2, 7, 1, 7);
        B(x0, 0, -3, x0 + 2, 2, 1, 14); V(x0, 0, -4, 11); V(x0 + 1, 0, -4, 11); V(x0, 0, 1, 11);
    }
    partEnd(&P->part[PH_BODY], 0, 0, 0);
    partBegin(-7, 12, -15, 7, 34, 6);
    RBox(-2.5f, 12, -6, 2.5f, 18, -1, 2.0f, 1);                       // neck
    RBox(-4, 16, -11, 4, 23, -3, 3.0f, 1);                            // head
    B(-1, 18, -14, 1, 21, -11, 7); V(-1, 17, -14, 7); V(0, 17, -14, 7); V(-1, 18, -15, 14); V(0, 18, -15, 14);   // hooked beak
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 1 : -3;
        frontRow(x0, x0 + 2, 20, 8); front(s ? x0 : x0 + 1, 21, 8);   // eyes
        front(s ? x0 + 1 : x0, 21, 9);
        front(s ? x0 + 2 : x0 - 1, 20, 3); front(s ? x0 + 2 : x0 - 1, 21, 3);   // the gold mask
        front(s ? x0 + 2 : x0 - 1, 19, 4);
    }
    for (int p = 0; p < 3; p++) {                                     // the crest: three plumes, glowing tips
        int x = p - 1, len = 9 + (p == 1) * 3;
        for (int t = 0; t < len; t++) {
            int y = 22 + t * 2 / 3 + (p == 1), z = -7 + t;
            int c = fireGrad((float)t / len);
            V(x, y, z, c); if (t < len - 2) V(x, y - 1, z, c == 1 ? 2 : c);
        }
        V(x, 22 + (len - 1) * 2 / 3 + (p == 1) + 1, -7 + len - 1, 12);
    }
    partEnd(&P->part[PH_HEAD], 0, 15, -3);
    for (int s = 0; s < 2; s++) {
        MIR = !s;
        partBegin(3, 6, -8, 33, 15, 18);
        for (int f = 0; f < 8; f++) {                                 // layered feathers, violet roots, burning tips
            float a = 0.05f + f * 0.16f;
            int len = 12 + f * 2 - (f > 5 ? (f - 5) * 4 : 0);
            for (int t = 0; t < len; t++) {
                int x = 5 + (int)floorf(cosf(a) * t * 0.98f), z = -4 + f + (int)floorf(sinf(a) * t * 0.6f);
                int c = fireGrad((float)t / len);
                V(x, 11, z, c); V(x, 11, z + 1, c);
                if (t < 7) V(x, 12, z, f < 3 ? 13 : 1);
            }
        }
        B(4, 10, -4, 9, 13, 5, 1);                                    // the shoulder
        V(8, 13, -3, 12); V(14, 12, 0, 12);                           // star sparks on the wing
        partEnd(&P->part[s ? PH_WING_R : PH_WING_L], 5, 11.5f, 0);
        MIR = false;
    }
    partBegin(-9, 2, 4, 9, 16, 38);
    for (int f = 0; f < 5; f++) {                                     // streaming tail feathers ending in cosmic eyes
        float sp = (f - 2) * 0.28f;
        int len = 22 + (f == 2) * 6 - abs(f - 2) * 2;
        int ex = 0, ey = 0, ez = 0;
        for (int t = 0; t < len; t++) {
            float u = (float)t / len;
            int x = (int)floorf(sinf(sp) * t * 0.7f + 0.5f), y = 10 - (int)floorf(sinf(u * M_PI) * 5) + (int)floorf(u * 2), z = 5 + t;
            int c = u < 0.3f ? 1 : u < 0.6f ? 10 : 4;
            V(x, y, z, c); if (u < 0.55f) V(x, y + 1, z, c == 1 ? 2 : c);
            ex = x; ey = y; ez = z;
        }
        Ell(ex + 0.5f, ey + 0.5f, ez + 1.5f, 1.9f, 1.9f, 1.4f, 5);    // the eye
        V(ex, ey, ez + 1, 6); V(ex, ey + 1, ez + 1, 3);
    }
    partEnd(&P->part[PH_TAIL], 0, 10, 6);
}

// ===================================================================
//  Animation
// ===================================================================
typedef struct { float st, atk, ph, mv; int strike, frame; const float* L; bool lo; } PetAnim;
static PetModel* AM;
static const PetAnim* AA;

// ===================================================================
//  V1.7 Hermes idea 9: pet accessories. One small mesh per kind, baked lazily
//  (same OOM-safe pattern as the pets). Each pet has an anchor part (+ a lift so
//  the thing sits ONTOP); meshes are built around their own origin so one bake
//  fits every pet. Hats ride the generic body transform — they bob/walk/lunge with
//  the pet but don't follow individual anim quirks. Deliberately chunky: it has to
//  read at 1/28 scale and across the fog.
// ===================================================================

static void accBuildBandana(PetModel* P) {    // a cloth band around the head + two hanging tails
    pc(0, 200, 54, 60, 0);                     // crimson cloth
    pc(1, 150, 38, 44, 0);                     // darker fold / knot
    partBegin(-7, -5, -7, 7, 5, 7);            // generous window: shapes clamp inside it
    RBox(-5.0f,  0.0f, -5.0f,  5.0f, 2.5f, 5.0f, 1.0f, 0);   // the band itself
    RBox(-5.0f, -4.0f,  3.5f, -3.5f, 0.5f, 5.0f, 0.5f, 1);   // left tail
    RBox( 3.5f, -3.0f,  3.5f,  5.0f, 0.5f, 5.0f, 0.5f, 1);   // right tail (shorter = wind-blown feel)
    V(0, 2, 4, 1);                                               // the knot at the front
    partEnd(&P->part[0], 0, 0, 0);           // pivot at the anchor point: every pet lines up
}

static void accBuildCrown(PetModel* P) {      // a little gold crown with one gem
    pc(0, 255, 214, 84, 40);                   // warm gold (slight glow so it shines indoors)
    pc(1, 60, 190, 230, 60);                    // the gem: cold blue
    partBegin(-6, -1, -6, 6, 7, 6);
    RBox(-4.0f, 0.0f, -4.0f, 4.0f, 2.0f, 4.0f, 1.5f, 0);        // ring base
    for (int s = 0; s < 4; s++) {            // four spikes at the corners
        float sx = (s & 1) ? 3.0f : -3.0f, sz = (s & 2) ? 3.0f : -3.0f;
        RBox(sx - 0.8f, 2.0f, sz - 0.8f, sx + 0.8f, 4.5f, sz + 0.8f, 0.4f, 0);
    }
    V(0, 3, 3, 1);                                                 // gem on the front face
    partEnd(&P->part[0], 0, 0, 0);
}

static void accBuildParty(PetModel* P) {      // a striped party cone with a pom
    pc(0, 250, 90, 140, 0);                   // pink tiers
    pc(1, 250, 250, 250, 0);                   // white tier / pom
    pc(2, 60, 170, 240, 30);                    // blue tip
    partBegin(-5, -1, -5, 5, 9, 5);
    RBox(-3.0f, 0.0f, -3.0f, 3.0f, 2.0f, 3.0f, 1.0f, 0);         // wide brim band
    RBox(-2.0f, 2.0f, -2.0f, 2.0f, 4.0f, 2.0f, 0.5f, 1);         // white middle tier
    RBox(-1.0f, 4.0f, -1.0f, 1.0f, 6.0f, 1.0f, 0.4f, 2);         // blue tip tier
    V( 0, 7, 0, 1); V( 1, 7, 0, 1); V(-1, 7, 0, 1); V(0, 7, 1, 1); V(0, 8, 0, 1);   // the pom
    partEnd(&P->part[0], 0, 0, 0);
}

static void accBuildWorldHat(PetModel* P) {   // a wide-brimmed explorer hat
    pc(0, 120, 84, 52, 0);                      // worn leather brown
    pc(1, 90, 62, 38, 0);                        // darker band
    partBegin(-9, -1, -9, 9, 7, 9);
    RBox(-7.0f,  0.0f, -7.0f,  7.0f, 1.0f,  7.0f, 2.0f, 0);     // the brim: flat and wide
    RBoxC(-3.0f, 1.0f, -3.0f,  3.0f, 5.0f,  3.0f, 2.0f, 1, 0); // rounded crown
    RBox(-3.0f,  1.0f, -3.0f,  3.0f, 2.0f,  3.0f, 1.0f, 1);     // band around the crown base
    partEnd(&P->part[0], 0, 0, 0);
}

static const void* builds[ACC_N] = { NULL, accBuildBandana, accBuildCrown, accBuildParty, accBuildWorldHat };
static PetModel accModels[ACC_N];             // one per kind; ACC_NONE's slot is never touched

// Where each pet wears things: anchor part + lift so it sits on top (bodies/heads differ). Values are
// first guesses — adjust per-pet here after seeing them on hardware or in the deco3d preview.
static const struct { int part; float dy; } ACC_ANC[PETS3D_N] = {
    { MO_HEAD,  4.0f }, { BA_BODY,  9.0f }, { GO_HEAD,  5.0f }, { DR_HEAD,  5.0f }, { FX_HEAD,  4.0f },
    { CR_BODY,  7.0f }, { IM_BODY, 10.0f }, { YE_HEAD,  4.0f }, { OW_HEAD,  4.0f }, { SH_CAP,   3.0f },
    { TO_BODY,  6.0f }, { MT_BODY,  5.0f }, { RB_HEAD,  4.0f }, { WH_BODY,  6.0f }, { PH_HEAD,  4.0f },
};

// Bake one accessory kind — mirrors model()'s flow exactly: windowed shapes into a scratch buffer,
// then one malloc. On OOM we mark it built with n=0 and simply never draw it (no retries, no crash).
static PetModel* accM(int kind) {
    if (kind <= ACC_NONE || kind >= ACC_N) return NULL;
    PetModel* P = &accModels[kind];
    if (P->built) return P;
    memset(P, 0, sizeof *P);
    static VoxQuad scratch[PET_QUADS];
    P->mesh.q = scratch; P->mesh.n = 0; P->mesh.cap = PET_QUADS;
    CUR = P; MIR = false;
    ((void (*)(PetModel*))builds[kind])(P);                        // fills pal[] and P->part[0] (via partEnd)
    P->quads = (VoxQuad*)malloc(sizeof(VoxQuad) * (P->mesh.n ? P->mesh.n : 1));
    if (!P->quads) { P->mesh.n = 0; P->quads = scratch; }       // out of memory: draw nothing rather than crash
    else memcpy(P->quads, scratch, sizeof(VoxQuad) * P->mesh.n);
    P->mesh.q = P->quads; P->mesh.cap = P->mesh.n;
    P->built = true;
    return P;
}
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

static void animCrab(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float scut = a->ph * 1.6f;
    voxXfTrans(&body, 0, fabsf(sinf(scut)) * 0.9f * a->mv + sinf(a->frame * 0.07f) * 0.25f, -a->atk * 2);
    voxXfRotZ(&body, sinf(scut) * 0.07f * a->mv); voxXfRotX(&body, -a->atk * 0.12f);
    drawP(CR_BODY, &body);
    for (int s = 0; s < 2; s++) {
        float g = sinf(scut + s * M_PI) * a->mv;
        at(&xf, &body, CR_LEGS_L + s); voxXfRotZ(&xf, (s ? 1 : -1) * (0.18f * g + 0.04f * sinf(a->frame * 0.09f))); voxXfRotY(&xf, 0.12f * g);
        drawP(CR_LEGS_L + s, &xf);
        // idle: claws clack up and down; strike: the big right claw rears up and slams, the left one jabs
        float r = sinf(a->frame * 0.11f + s * 1.7f) * 0.1f + 0.1f * a->mv * sinf(scut);
        if (a->strike > 0) {
            if (s) r = a->st < 0.45f ? 1.15f * smooth01(a->st / 0.45f) : lerpf(1.15f, -0.25f, smooth01((a->st - 0.45f) / 0.25f));
            else r = 0.35f * a->atk;
        }
        at(&xf, &body, CR_CLAW_L + s); voxXfRotX(&xf, r); voxXfRotY(&xf, (s ? -1 : 1) * 0.12f * sinf(a->frame * 0.05f)); drawP(CR_CLAW_L + s, &xf);
    }
}
static void animImp(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    voxXfTrans(&body, 0, sinf(a->frame * 0.13f) * 2.2f, -a->atk * 4);
    voxXfRotX(&body, -a->mv * 0.15f - a->atk * 0.25f); voxXfRotZ(&body, sinf(a->frame * 0.05f) * 0.06f);
    drawP(IM_BODY, &body);
    // the flame mane flickers: sways, leans back while flying, breathes in size
    at(&xf, &body, IM_FLAME); voxXfRotZ(&xf, sinf(a->frame * 0.31f) * 0.1f); voxXfRotX(&xf, sinf(a->frame * 0.23f) * 0.08f + a->mv * 0.25f);
    voxXfScale(&xf, 1.0f + sinf(a->frame * 0.47f) * 0.07f + a->atk * 0.25f); drawP(IM_FLAME, &xf);
    float flap = sinf(a->frame * 0.55f) * 0.7f + 0.2f;
    at(&xf, &body, IM_WING_L); voxXfRotZ(&xf, -flap); voxXfRotX(&xf, 0.3f); drawP(IM_WING_L, &xf);
    at(&xf, &body, IM_WING_R); voxXfRotZ(&xf, flap);  voxXfRotX(&xf, 0.3f); drawP(IM_WING_R, &xf);
    for (int s = 0; s < 2; s++) {                     // arms: idle fidget, strike = hurl embers overhand
        float r = sinf(a->frame * 0.09f + s * 2.1f) * 0.25f;
        if (a->strike > 0) r = a->st < 0.4f ? -1.6f * smooth01(a->st / 0.4f) : lerpf(-1.6f, 0.9f, smooth01((a->st - 0.4f) / 0.3f));
        at(&xf, &body, IM_ARM_L + s); voxXfRotX(&xf, -r); drawP(IM_ARM_L + s, &xf);
    }
    at(&xf, &body, IM_TAIL); voxXfRotY(&xf, sinf(a->frame * 0.09f) * 0.45f); voxXfRotX(&xf, sinf(a->frame * 0.07f) * 0.15f); drawP(IM_TAIL, &xf);
}
static void animYeti(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float wd = a->ph * 0.8f, leg = sinf(wd) * 0.55f * a->mv;
    for (int s = 0; s < 2; s++) { at(&xf, base, YE_LEG_L + s); voxXfTrans(&xf, 0, fabsf(sinf(wd)) * 0.6f * a->mv, 0); voxXfRotX(&xf, s ? -leg : leg); drawP(YE_LEG_L + s, &xf); }
    voxXfTrans(&body, 0, fabsf(sinf(wd)) * 1.4f * a->mv + sinf(a->frame * 0.06f) * 0.3f, 0);
    voxXfRotZ(&body, sinf(wd) * 0.12f * a->mv);
    float slam = a->strike > 0 ? (a->st < 0.5f ? smooth01(a->st * 2) : lerpf(1.0f, -0.2f, smooth01((a->st - 0.5f) * 3))) : 0;
    VoxXf up = body; voxXfTrans(&up, 0, 6, 0); voxXfRotX(&up, slam * 0.25f - (a->strike > 0 && a->st > 0.5f ? 0.3f : 0)); voxXfTrans(&up, 0, -6, 0);
    at(&xf, &up, YE_BODY); drawP(YE_BODY, &xf);
    at(&xf, &up, YE_HEAD); voxXfRotY(&xf, sinf(a->frame * 0.021f) * 0.3f * (1 - a->mv)); voxXfRotZ(&xf, sinf(a->frame * 0.043f) * 0.1f);
    drawP(YE_HEAD, &xf);
    for (int s = 0; s < 2; s++) {                     // arms swing while it waddles; strike = both overhead, then a slam
        float r = a->strike > 0 ? slam * 2.8f : (s ? leg : -leg) * 0.9f + sinf(a->frame * 0.08f + s) * 0.05f;
        at(&xf, &up, YE_ARM_L + s); voxXfRotX(&xf, r); voxXfRotZ(&xf, (s ? 1 : -1) * (0.15f + 0.1f * slam)); drawP(YE_ARM_L + s, &xf);
    }
}
static void animOwl(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    // flaps in bursts and glides between them; the head swivels around like an owl's
    float cyc = fmodf(a->frame * 0.012f, 1.0f), burst = cyc < 0.55f || a->mv > 0 ? 1.0f : 0.25f;
    float flap = sinf(a->frame * 0.27f) * 0.75f * burst + 0.25f;
    voxXfTrans(&body, 0, sinf(a->frame * 0.11f) * 1.6f - a->atk * 5, -a->atk * 7);
    voxXfRotX(&body, -a->mv * 0.15f - a->atk * 0.45f);
    drawP(OW_BODY, &body);
    float swivel = sinf(a->frame * 0.017f); swivel = swivel * swivel * swivel * 1.1f * (1 - a->mv);
    at(&xf, &body, OW_HEAD); voxXfRotY(&xf, swivel); voxXfRotZ(&xf, sinf(a->frame * 0.031f) * 0.12f); voxXfRotX(&xf, a->atk * 0.3f);
    drawP(OW_HEAD, &xf);
    float tuck = a->atk * 0.6f;
    at(&xf, &body, OW_WING_L); voxXfRotZ(&xf, -flap + tuck); voxXfRotX(&xf, 0.25f + tuck); drawP(OW_WING_L, &xf);
    at(&xf, &body, OW_WING_R); voxXfRotZ(&xf, flap - tuck);  voxXfRotX(&xf, 0.25f + tuck); drawP(OW_WING_R, &xf);
}
static void animShroom(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float bounce = fabsf(sinf(a->ph)) * 2.0f * a->mv;
    float leg = sinf(a->ph) * 0.6f * a->mv;
    for (int s = 0; s < 2; s++) { at(&xf, base, SH_LEG_L + s); voxXfTrans(&xf, 0, bounce * 0.4f, 0); voxXfRotX(&xf, s ? -leg : leg); drawP(SH_LEG_L + s, &xf); }
    // strike: a crouch, then the whole little body springs forward and the cap puffs up
    float crouch = a->strike > 0 && a->st < 0.35f ? smooth01(a->st / 0.35f) : 0;
    voxXfTrans(&body, 0, bounce - crouch * 1.2f + a->atk * 2, -a->atk * 3);
    voxXfRotZ(&body, sinf(a->ph) * 0.08f * a->mv); voxXfRotX(&body, -a->atk * 0.35f);
    drawP(SH_BODY, &body);
    at(&xf, &body, SH_CAP);
    voxXfRotZ(&xf, sinf(a->ph - 0.6f) * 0.12f * a->mv + sinf(a->frame * 0.04f) * 0.05f); voxXfRotX(&xf, sinf(a->frame * 0.029f) * 0.05f);
    voxXfScale(&xf, 1.0f + a->atk * 0.14f + sinf(a->frame * 0.09f) * 0.015f);
    drawP(SH_CAP, &xf);
    for (int s = 0; s < 2; s++) {
        float r = a->strike > 0 ? 1.4f * a->atk : (s ? leg : -leg) + sinf(a->frame * 0.07f + s * 2) * 0.12f;
        at(&xf, &body, SH_ARM_L + s); voxXfRotX(&xf, r); voxXfRotZ(&xf, (s ? 1 : -1) * 0.2f * a->atk); drawP(SH_ARM_L + s, &xf);
    }
}
static void animToad(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float hop = a->mv * fabsf(sinf(a->ph * 0.55f));
    voxXfTrans(&body, 0, hop * 5.0f, 0); voxXfRotX(&body, -a->mv * sinf(a->ph * 1.1f) * 0.18f + a->atk * 0.08f);
    drawP(TO_BODY, &body);
    // the throat sac puffs while it sits, and on the strike the tongue snaps out of the mouth
    float puff = a->mv > 0 || a->strike > 0 ? 0 : fmaxf(0, sinf(a->frame * 0.1f));
    at(&xf, &body, TO_THROAT); voxXfScale(&xf, 1.0f + puff * puff * 0.45f); drawP(TO_THROAT, &xf);
    if (a->strike > 0 && a->atk > 0.08f) {
        at(&xf, &body, TO_TONGUE); voxXfTrans(&xf, 0, 0, 17 * (1 - a->atk)); voxXfRotX(&xf, -0.05f); drawP(TO_TONGUE, &xf);
    }
    for (int s = 0; s < 2; s++) {
        at(&xf, &body, TO_LEG_L + s); voxXfRotX(&xf, -hop * 1.1f); voxXfTrans(&xf, 0, -hop * 3, hop * 2); drawP(TO_LEG_L + s, &xf);
        at(&xf, &body, TO_ARM_L + s); voxXfRotX(&xf, hop * 0.7f + a->atk * 0.3f); drawP(TO_ARM_L + s, &xf);
    }
}
static void animMoth(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float f = a->frame * 0.6f, flapF = sinf(f) * 0.85f + 0.15f, flapB = sinf(f - 0.5f) * 0.75f + 0.1f;
    voxXfTrans(&body, sinf(a->frame * 0.043f) * 1.5f, sinf(a->frame * 0.15f) * 2.0f + flapF * 0.6f, -a->atk * 7);
    voxXfRotX(&body, -a->mv * 0.12f - a->atk * 0.35f); voxXfRotZ(&body, sinf(a->frame * 0.043f) * 0.1f);
    drawP(MT_BODY, &body);
    at(&xf, &body, MT_WF_L); voxXfRotZ(&xf, -flapF); voxXfRotY(&xf, 0.1f * sinf(f)); drawP(MT_WF_L, &xf);
    at(&xf, &body, MT_WF_R); voxXfRotZ(&xf, flapF);  voxXfRotY(&xf, -0.1f * sinf(f)); drawP(MT_WF_R, &xf);
    at(&xf, &body, MT_WB_L); voxXfRotZ(&xf, -flapB); drawP(MT_WB_L, &xf);
    at(&xf, &body, MT_WB_R); voxXfRotZ(&xf, flapB);  drawP(MT_WB_R, &xf);
}
static void animRabbit(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float hop = a->mv * fabsf(sinf(a->ph * 0.6f));
    float big = a->strike > 0 ? sinf(a->st * M_PI) : 0;            // Moon Hop: a high hop and a stomp
    float h = hop * 4.5f + big * 9.0f;
    voxXfTrans(&body, 0, h, -big * 3); voxXfRotX(&body, -hop * 0.25f + (a->st > 0.6f ? -0.2f : 0.15f) * big);
    drawP(RB_BODY, &body);
    at(&xf, &body, RB_HEAD); voxXfRotX(&xf, sinf(a->frame * 0.05f) * 0.05f + hop * 0.1f); voxXfRotY(&xf, sinf(a->frame * 0.019f) * 0.25f * (1 - a->mv));
    voxXfRotZ(&xf, sinf(a->frame * 0.027f) * 0.08f);
    drawP(RB_HEAD, &xf);
    VoxXf head = xf;
    for (int s = 0; s < 2; s++) {                   // ears stream back on hops; the left one flops; little twitches
        float tw = sinf(a->frame * 0.07f + s * 3); tw = tw * tw * tw * tw * tw * tw * tw * tw;
        float back = hop * 0.5f + big * 0.6f;
        VoxXf e; e = head; voxXfTrans(&e, AM->part[RB_EAR_L + s].pv[0] - AM->part[RB_HEAD].pv[0], AM->part[RB_EAR_L + s].pv[1] - AM->part[RB_HEAD].pv[1], AM->part[RB_EAR_L + s].pv[2] - AM->part[RB_HEAD].pv[2]);
        voxXfRotX(&e, back + tw * 0.15f);
        voxXfRotZ(&e, s ? -0.08f - tw * 0.1f : 0.8f + sinf(a->frame * 0.05f) * 0.08f);
        drawP(RB_EAR_L + s, &e);
    }
    for (int s = 0; s < 2; s++) {
        float kick = hop * 0.9f + big * 1.0f;
        at(&xf, &body, RB_LEG_L + s); voxXfRotX(&xf, kick); drawP(RB_LEG_L + s, &xf);
    }
    at(&xf, &body, RB_TAIL); voxXfRotY(&xf, sinf(a->frame * 0.25f) * 0.25f); drawP(RB_TAIL, &xf);
}
static void animWhale(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float sw = a->frame * (0.07f + a->mv * 0.05f);
    voxXfTrans(&body, 0, sinf(sw) * 2.4f, -a->atk * 6);
    voxXfRotX(&body, sinf(sw) * 0.07f - a->atk * 0.2f); voxXfRotZ(&body, sinf(a->frame * 0.023f) * 0.07f);
    drawP(WH_BODY, &body);
    // the tail beats up and down a beat behind the body; strike = a big fluke slap
    at(&xf, &body, WH_TAIL); voxXfRotX(&xf, sinf(sw - 1.2f) * 0.32f + (a->strike > 0 ? -0.7f * sinf(a->st * 2 * M_PI) : 0)); drawP(WH_TAIL, &xf);
    for (int s = 0; s < 2; s++) {
        at(&xf, &body, WH_FIN_L + s); voxXfRotZ(&xf, (s ? 1 : -1) * (sinf(sw + 0.8f) * 0.3f - 0.1f)); voxXfRotY(&xf, (s ? -1 : 1) * 0.2f);
        drawP(WH_FIN_L + s, &xf);
    }
}
static void animPhoenix(const VoxXf* base, const PetAnim* a) {
    VoxXf body = *base, xf;
    float flap = sinf(a->frame * 0.19f) * 0.8f + 0.25f;
    voxXfTrans(&body, 0, sinf(a->frame * 0.08f) * 2.6f - flap * 1.0f, -a->atk * 6);
    voxXfRotX(&body, -a->mv * 0.2f - a->atk * 0.4f);
    drawP(PH_BODY, &body);
    at(&xf, &body, PH_HEAD); voxXfRotX(&xf, sinf(a->frame * 0.06f) * 0.08f + a->atk * 0.2f); voxXfRotY(&xf, sinf(a->frame * 0.015f) * 0.3f * (1 - a->mv));
    drawP(PH_HEAD, &xf);
    float spread = a->atk * 0.5f;                   // strike: wings fling back, a burst of flame
    at(&xf, &body, PH_WING_L); voxXfRotZ(&xf, -flap - spread); voxXfRotX(&xf, 0.3f + spread); drawP(PH_WING_L, &xf);
    at(&xf, &body, PH_WING_R); voxXfRotZ(&xf, flap + spread);  voxXfRotX(&xf, 0.3f + spread); drawP(PH_WING_R, &xf);
    at(&xf, &body, PH_TAIL); voxXfRotX(&xf, sinf(a->frame * 0.07f) * 0.12f + a->mv * 0.15f); voxXfRotY(&xf, sinf(a->frame * 0.05f) * 0.2f);
    drawP(PH_TAIL, &xf);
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
    //  build         anim         flies  hover  speed   half   lunge  scale
    { buildMole,    animMole,    false, 0.0f,  0.055f, 0.40f, 0.06f, 0.92f },   // Haven
    { buildBat,     animBat,     true,  1.05f, 0.085f, 0.22f, 0.14f, 1.00f },
    { buildGolem,   animGolem,   false, 0.0f,  0.045f, 0.32f, 0.26f, 1.00f },
    { buildDragon,  animDragon,  true,  1.05f, 0.075f, 0.30f, 0.06f, 0.95f },   // Crimson
    { buildCrab,    animCrab,    false, 0.0f,  0.060f, 0.45f, 0.08f, 0.92f },
    { buildImp,     animImp,     true,  0.95f, 0.080f, 0.28f, 0.10f, 0.95f },
    { buildFox,     animFox,     false, 0.0f,  0.090f, 0.30f, 0.11f, 0.90f },   // Frost
    { buildYeti,    animYeti,    false, 0.0f,  0.055f, 0.38f, 0.12f, 0.95f },
    { buildOwl,     animOwl,     true,  1.05f, 0.080f, 0.26f, 0.12f, 0.95f },
    { buildShroom,  animShroom,  false, 0.0f,  0.060f, 0.40f, 0.08f, 0.90f },   // Fungal
    { buildToad,    animToad,    false, 0.0f,  0.065f, 0.40f, 0.06f, 0.92f },
    { buildMoth,    animMoth,    true,  1.00f, 0.085f, 0.30f, 0.12f, 0.95f },
    { buildRabbit,  animRabbit,  false, 0.0f,  0.085f, 0.32f, 0.10f, 0.92f },   // Celestial
    { buildWhale,   animWhale,   true,  1.10f, 0.065f, 0.40f, 0.08f, 0.90f },
    { buildPhoenix, animPhoenix, true,  1.05f, 0.080f, 0.30f, 0.10f, 0.95f },
};

static PetModel* model(int pet) {
    PetModel* P = &petM[pet];
    if (!P->built) {
        memset(P->part, 0, sizeof P->part);
        memset(P->pal, 0, sizeof P->pal);
        static VoxQuad scratch[PET_QUADS];
        P->mesh.q = scratch; P->mesh.n = 0; P->mesh.cap = PET_QUADS;
        P->minZ = 0; P->hiQuads = P->loQuads = 0;
        CUR = P; MIR = false;
        DEFS[pet].build(P);
        P->quads = (VoxQuad*)malloc(sizeof(VoxQuad) * (P->mesh.n ? P->mesh.n : 1));
        if (!P->quads) { P->mesh.n = 0; P->quads = scratch; }   // out of memory: draw nothing rather than crash
        else memcpy(P->quads, scratch, sizeof(VoxQuad) * P->mesh.n);
        P->mesh.q = P->quads; P->mesh.cap = P->mesh.n;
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
                int acc, int trick, int trickT, const float light[3], const float camEye[3]) {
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

    // V1.7 Hermes idea 9: idle tricks — generic full-body transforms appended to the base matrix, so
    // all four work on every pet without touching any anim(). Offsets are in model voxels (pre-scale):
    // a hop lifts ~5 voxels ≈ a fifth of a block — plenty visible at this scale.
    if (trick >= 0 && trick < TRICK_N && trickT > 0) {
        float tp = 1.0f - clampf((float)trickT / (float)TRICK_LEN, 0.0f, 1.0f);   // 0 -> 1 as it plays out
        float arc = sinf(tp * M_PI);                                               // up and back down again
        switch (trick) {
            case TRICK_HOPSPIN:
                voxXfTrans(&base, 0, arc * 5.0f, 0);
                voxXfRotY(&base, tp * M_PI * 2.0f);                    // one full spin in the air
                break;
            case TRICK_BOW:
                voxXfRotX(&base, arc * 0.55f);                        // tip forward and back up
                voxXfTrans(&base, 0, -arc * 1.5f, 0);
                break;
            case TRICK_HEADSHAKE:
                voxXfRotY(&base, sinf(tp * M_PI * 4.0f) * 0.38f);      // quick no-no shakes
                break;
            default:                                                        // TRICK_BACKFLIP
                voxXfTrans(&base, 0, arc * 7.0f, 0);
                voxXfRotX(&base, -tp * M_PI * 2.0f);              // a full flip, feet-first out and back
                break;
        }
    }

    AM = P; AA = &a;
    D->anim(&base, &a);

    // V1.7 Hermes idea 9: the worn accessory rides the pet's anchor part, with a generic bob/lunge
    // match so it moves like the body does. Tiny meshes — baked once per kind, lazily (NULL on OOM).
    if (acc > ACC_NONE && acc < ACC_N) {
        PetModel* A = accM(acc);
        const int anc = ACC_ANC[pet].part;
        if (A && A->built && anc >= 0 && A->mesh.n) {
            VoxXf xf = base;                                          // pop/spin carries the hat along
            voxXfTrans(&xf, P->part[anc].pv[0],
                           P->part[anc].pv[1] + ACC_ANC[pet].dy + fabsf(sinf(a.ph)) * 1.6f * a.mv,  // walk bob
                           P->part[anc].pv[2] - a.atk * 3);                                       // attack lunge
            AM = A;                                                       // drawP reuses the pet's anim flags
            drawP(0, &xf);                                                  // single-part mesh lives at index 0
        }
    }
}
