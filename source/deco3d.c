// Each world's town decorations as real 3D voxel models (see deco3d.h).
// chase, Dec 10 (#38): the old flat 2D billboards -> voxel models in all 5 worlds.
//   Haven:     barrel stack + crate, flower planter, haystack with pitchfork, pines
//   Crimson:   lava rock (glowing cracks), ember brazier, thorn bramble, dead trees
//   Frost:     snowman, ice crystals (glow at night), snowy rock with icicles, snowy pines
//   Fungal:    glowcap cluster, spotted puffball (glow at night), mossy stump, giant mushrooms
//   Celestial: its own models, celdeco3d.c (crystal shrine, moon lantern, geode, crystal clusters, starlight trees)
// Round the town stand two big ones per world, DECO_FAR0 + DECO_FAR1 (cave3d.c FAR_AT):
//   Haven: windmill, cherry tree - Crimson: basalt with a lava fall, a dragon's bones
//   Frost: ice spires, crag with a frozen waterfall - Fungal: giant bell mushroom, dead trunk with shelf mushrooms
// Every world also gets voxel trees / bushes (colors from scenery.c's world looks)
// and voxel lamp posts. Models are greedy-meshed once per world (deco3dBake),
// with a half-resolution copy for far away (LOD), and drawn through vox3d into
// their own TEX_VOXW batch.
#include "deco3d.h"
#include "tex3d.h"
#include "celdeco3d.h"
#include "mesh3d.h"
#include "places3d.h"
#include "shroomcaps.h"
#include "vox3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static unsigned hh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static unsigned h3(int x, int y, int z) { return hh((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)z * 83492791u); }

// ===================================================================
//  Palette: index 0 = empty. Each color has a day and a night version
//  (night-only glows: lamp glass, ice cores, mushroom spots...).
// ===================================================================
#define MAX_PAL 64
static VoxCol palDay[MAX_PAL], palNight[MAX_PAL];
static int nPal;
enum { G_NONE, G_ALWAYS, G_NIGHT };
static int col(int r, int g, int b, int glowMode) {
    for (int i = 1; i < nPal; i++)
        if (palDay[i].r == r && palDay[i].g == g && palDay[i].b == b && palDay[i].glow == (glowMode == G_ALWAYS) &&
            palNight[i].glow == (glowMode != G_NONE)) return i;
    if (nPal >= MAX_PAL) return nPal - 1;
    VoxCol c = { (unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)(glowMode == G_ALWAYS) };
    palDay[nPal] = c;
    c.glow = glowMode != G_NONE;
    palNight[nPal] = c;
    return nPal++;
}
static int colA(const unsigned char c[3], int glowMode) { return col(c[0], c[1], c[2], glowMode); }
// a night glow whose daytime color differs (lamp glass: pale grey by day, warm light at night)
static int colDN(int r, int g, int b, int nr, int ng, int nb) {
    if (nPal >= MAX_PAL) return nPal - 1;
    VoxCol d = { (unsigned char)r, (unsigned char)g, (unsigned char)b, 0 }, n = { (unsigned char)nr, (unsigned char)ng, (unsigned char)nb, 1 };
    palDay[nPal] = d; palNight[nPal] = n;
    return nPal++;
}

// Fungal: the giant mushrooms are one set of models, recolored when drawn. capRole says which
// colors change; capDay / capNight hold the palette once per cap color (shroomcaps.h).
enum { CAP_NONE, CAP_TOP, CAP_LIT, CAP_GILL, CAP_SPOT };
static unsigned char capRole[MAX_PAL];
static VoxCol capDay[SHROOM_CAPS][MAX_PAL], capNight[SHROOM_CAPS][MAX_PAL];
static void setRgb(VoxCol* c, const unsigned char rgb[3]) { c->r = rgb[0]; c->g = rgb[1]; c->b = rgb[2]; }
static void buildCapPalettes(void) {
    for (int k = 0; k < SHROOM_CAPS; k++) {
        const ShroomCap* sc = &SHROOM_CAP[k];
        memcpy(capDay[k], palDay, sizeof palDay);
        memcpy(capNight[k], palNight, sizeof palNight);
        for (int i = 1; i < nPal; i++) {
            const unsigned char* rgb = capRole[i] == CAP_TOP ? sc->cap : capRole[i] == CAP_LIT ? sc->lit : capRole[i] == CAP_GILL ? sc->gill : NULL;
            if (rgb) { setRgb(&capDay[k][i], rgb); setRgb(&capNight[k][i], rgb); }
            else if (capRole[i] == CAP_SPOT) setRgb(&capNight[k][i], sc->spotNight);
        }
    }
}

// ===================================================================
//  Shapes on vox3d's scratch grid (voxel coordinates, floats = centers)
// ===================================================================
static void cyl(float cx, float cz, float r, int y0, int y1, int c) {
    for (int y = y0; y < y1; y++)
        for (int z = (int)(cz - r - 1); z <= (int)(cz + r + 1); z++)
            for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++) {
                float dx = x + 0.5f - cx, dz = z + 0.5f - cz;
                if (dx * dx + dz * dz <= r * r) voxSet(x, y, z, c);
            }
}
static void ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)(cy - ry - 1); y <= (int)(cy + ry + 1); y++)
        for (int z = (int)(cz - rz - 1); z <= (int)(cz + rz + 1); z++)
            for (int x = (int)(cx - rx - 1); x <= (int)(cx + rx + 1); x++) {
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                if (dx * dx + dy * dy + dz * dz <= 1.0f) voxSet(x, y, z, c);
            }
}
// lumpy blob (rocks, bushes): an ellipsoid with a hashed wobble on its surface
static void blob(float cx, float cy, float cz, float rx, float ry, float rz, int c, int seed, bool flatBottom) {
    for (int y = (int)(cy - ry - 2); y <= (int)(cy + ry + 2); y++)
        for (int z = (int)(cz - rz - 2); z <= (int)(cz + rz + 2); z++)
            for (int x = (int)(cx - rx - 2); x <= (int)(cx + rx + 2); x++) {
                if (flatBottom && y < 0) continue;
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                float wob = 0.82f + 0.18f * (float)(h3(x / 2 + seed, y / 2, z / 2) % 100) / 100.0f;
                if (dx * dx + dy * dy + dz * dz <= wob * 1.1f) voxSet(x, y, z, c);
            }
}
// thick line (branches, stems, thorny vines)
static void line(float x0, float y0, float z0, float x1, float y1, float z1, float r, int c) {
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    int n = (int)(len * 2) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n;
        float px = x0 + dx * t, py = y0 + dy * t, pz = z0 + dz * t;
        if (r < 0.75f) voxSet((int)px, (int)py, (int)pz, c);
        else ell(px, py, pz, r, r, r, c);
    }
}
// recolor every voxel of color `from` that has open air right above it (snow caps, sunlit tops)
static void topCap(int from, int to, int w, int h, int d) {
    for (int y = h - 1; y >= 0; y--)
        for (int z = 0; z < d; z++)
            for (int x = 0; x < w; x++)
                if (voxGet(x, y, z) == from && voxGet(x, y + 1, z) == 0) voxSet(x, y, z, to);
}
// recolor voxels of `from` that face open air toward -x/-z (the "lit side" of the 2D art)
static void litSide(int from, int to, int w, int h, int d) {
    for (int y = 0; y < h; y++)
        for (int z = 0; z < d; z++)
            for (int x = 0; x < w; x++)
                if (voxGet(x, y, z) == from && (voxGet(x - 1, y, z) == 0 || voxGet(x, y, z - 1) == 0) &&
                    voxGet(x + 1, y, z) != 0) voxSet(x, y, z, to);
}

// ===================================================================
//  Models
// ===================================================================
enum { M_PROP0, M_PROP1, M_PROP2, M_TREE_BIG, M_TREE, M_TREE_SMALL, M_BUSH, M_LAMP, M_FAR0, M_FAR1, M_SAILS, NUM_MODELS };
typedef struct { int q[3], n[3]; float half, height; } Model;   // quads [q, q + n) per detail level (full, half, quarter resolution)
#define MAX_VQ 7000
static VoxQuad quadPool[MAX_VQ];
static VoxMesh MESH = { quadPool, 0, MAX_VQ };
static Model MOD[NUM_MODELS];
static int bakedWorld = -1;
static int GW_, GH_, GD_;
static float VS;                 // voxel size of the model being built (world units)

static void begin(int w, int h, int d, float vs) { GW_ = w; GH_ = h; GD_ = d; VS = vs; voxBegin(w, h, d); }

// Meshes the scratch grid into model k (feet at y 0, centered on x/z), plus the
// half- and quarter-resolution copies for far away
static void finish(int k) {
    Model* m = &MOD[k];
    float ox = -GW_ * VS * 0.5f, oz = -GD_ * VS * 0.5f;
    m->half = 0.5f * sqrtf((float)(GW_ * GW_ + GD_ * GD_)) * VS;
    m->height = GH_ * VS;
    int w = GW_, h = GH_, d = GD_;
    for (int lod = 0; lod < 3; lod++) {
        if (lod) voxHalve(&w, &h, &d);
        m->q[lod] = MESH.n;
        voxMesh(&MESH, ox, 0, oz, VS * (1 << lod));
        m->n[lod] = MESH.n - m->q[lod];
    }
}

// ---------------- trees, bushes, lamps ----------------
typedef struct { unsigned char leaf[3], leafLit[3], trunk[3], bushTop[3], bush[3], bushLit[3]; } TreeLook;
static const TreeLook TL[5] = {     // scenery.c WORLDS[].leaf/leafLit/trunk/bushTop/bush/bushLit
    { { 36, 96, 52 }, { 52, 120, 64 }, { 90, 60, 36 }, { 64, 140, 60 }, { 52, 124, 52 }, { 90, 170, 80 } },
    { { 170, 32, 44 }, { 210, 60, 64 }, { 58, 28, 30 }, { 120, 28, 34 }, { 100, 20, 28 }, { 170, 50, 50 } },
    { { 40, 90, 84 }, { 236, 246, 255 }, { 84, 60, 44 }, { 228, 238, 250 }, { 196, 212, 230 }, { 255, 255, 255 } },
    { { 196, 66, 150 }, { 236, 112, 192 }, { 226, 214, 186 }, { 84, 130, 64 }, { 70, 108, 54 }, { 130, 196, 84 } },
    { { 140, 210, 255 }, { 240, 250, 255 }, { 120, 100, 160 }, { 200, 170, 240 }, { 180, 150, 222 }, { 255, 230, 255 } },
};

static void pine(const TreeLook* t, int H, int W, int tiers, float trunkR) {
    float c = W * 0.5f;
    int trunk = colA(t->trunk, G_NONE), leaf = colA(t->leaf, G_NONE), lit = colA(t->leafLit, G_NONE);
    cyl(c, c, trunkR, 0, (int)(H * 0.4f), trunk);
    float base = H * 0.16f, tierH = (H - base) / (tiers * 0.7f + 0.3f);
    for (int k = 0; k < tiers; k++) {
        int y0 = (int)(base + k * tierH * 0.7f), y1 = (int)(y0 + tierH);
        if (y1 > H) y1 = H;
        float R = (W * 0.5f - 0.3f) * (1.0f - k * 0.2f);
        for (int y = y0; y < y1; y += 2) {
            float f = (float)(y - y0) / (y1 - y0);
            float r = R * (1.0f - f) + 0.7f;
            cyl(c, c, r, y, y + 2 > y1 ? y1 : y + 2, leaf);
        }
    }
    voxSet((int)c, H - 1, (int)c, leaf);
    topCap(leaf, lit, GW_, GH_, GD_);
}

static void deadTree(const TreeLook* t, int H, float tr, int branches, int seed) {
    float c = GW_ * 0.5f;
    int trunk = colA(t->trunk, G_NONE), leaf = colA(t->leaf, G_NONE), lit = colA(t->leafLit, G_NONE);
    float lean = ((int)(hh(seed) % 3) - 1) * 0.8f;
    cyl(c, c, tr + 1.0f, 0, 2, trunk);                                         // root flare
    line(c, 0, c, c + lean, H * 0.55f, c, tr, trunk);
    line(c + lean, H * 0.55f, c, c - lean * 0.5f, H * 0.82f, c + 0.6f, tr * 0.8f, trunk);
    for (int b = 0; b < branches; b++) {
        float a = seed * 1.7f + b * (6.2832f / branches) + (float)(hh(seed * 7 + b) % 100) / 100.0f;
        float by = H * (0.35f + 0.45f * b / branches);
        float len = GW_ * 0.5f - 2.5f - b * 0.4f;
        float ex = c + cosf(a) * len, ez = c + sinf(a) * len, ey = by + len * 0.55f;
        float mx = c + cosf(a) * len * 0.5f, mz = c + sinf(a) * len * 0.5f;
        line(c, by, c, mx, by + len * 0.12f, mz, tr * 0.6f, trunk);
        line(mx, by + len * 0.12f, mz, ex, ey, ez, tr * 0.45f, trunk);
        blob(ex, ey + 0.8f, ez, 2.3f, 1.4f, 2.3f, leaf, seed + b * 5, false);
    }
    blob(c - lean * 0.5f, H * 0.86f, c + 0.6f, 2.8f, 1.6f, 2.8f, leaf, seed + 99, false);
    topCap(leaf, lit, GW_, GH_, GD_);
}

static void giantShroom(const TreeLook* t, int H, float stemR, float capR) {
    float c = GW_ * 0.5f;
    int stem = colA(t->trunk, G_NONE), stemLit = col(190, 178, 150, G_NONE);
    int cap = colA(t->leaf, G_NONE), capLit = colA(t->leafLit, G_NONE), gill = col(110, 36, 84, G_NONE);
    int spot = colDN(250, 240, 230, 255, 236, 250);
    capRole[cap] = CAP_TOP; capRole[capLit] = CAP_LIT; capRole[gill] = CAP_GILL; capRole[spot] = CAP_SPOT;
    int capH = (int)(capR * 0.75f) + 2, capY0 = H - capH;
    cyl(c, c, stemR + 1.0f, 0, 2, stem);
    cyl(c, c, stemR, 0, capY0 + 1, stem);
    for (int y = 0; y < capY0; y++)                                         // the shaded stripe on the stem
        for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
            if (voxGet(x, y, z) == stem && x + 0.5f - c > stemR * 0.35f) voxSet(x, y, z, stemLit);
    for (int y = capY0; y < H; y++) {
        float f = (float)(y - capY0) / capH;
        float r = capR * sqrtf(1.0f - f * f * 0.92f);
        cyl(c, c, r, y, y + 1, y == capY0 ? gill : cap);
    }
    cyl(c, c, capR * 0.75f, capY0, capY0 + 1, gill);
    litSide(cap, capLit, GW_, GH_, GD_);
    for (int y = capY0 + 1; y < H; y++)                                     // white spots (glow a little at night)
        for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++) {
            int v = voxGet(x, y, z);
            if ((v == cap || v == capLit) && (h3(x / 2, y / 2, z / 2) % 7 == 0) &&
                (!voxGet(x + 1, y, z) || !voxGet(x - 1, y, z) || !voxGet(x, y + 1, z) || !voxGet(x, y, z + 1) || !voxGet(x, y, z - 1)))
                voxSet(x, y, z, spot);
        }
}

static void spireDiamond(float cx, float cz, float r, int y, int c) {
    for (int z = (int)(cz - r - 1); z <= (int)(cz + r + 1); z++)
        for (int x = (int)(cx - r - 1); x <= (int)(cx + r + 1); x++)
            if (fabsf(x + 0.5f - cx) + fabsf(z + 0.5f - cz) <= r) voxSet(x, y, z, c);
}
static void bush(const TreeLook* t, int seed) {
    float c = GW_ * 0.5f;
    int b = colA(t->bush, G_NONE), top = colA(t->bushTop, G_NONE), lit = colA(t->bushLit, G_NONE);
    blob(c, 1.2f, c, GW_ * 0.5f - 0.6f, GH_ - 1.4f, GD_ * 0.5f - 0.8f, b, seed, true);
    blob(c - 1.5f, 2.0f, c + 0.5f, 2.6f, GH_ - 2.4f, 2.2f, b, seed + 3, true);
    topCap(b, top, GW_, GH_, GD_);
    for (int y = 0; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
        if (voxGet(x, y, z) == b && h3(x, y, z) % 9 == 0 && (!voxGet(x - 1, y, z) || !voxGet(x, y, z - 1))) voxSet(x, y, z, lit);
}

static void lamp(void) {                              // 8 x 34 x 8, voxel 0.12
    int metal = col(50, 46, 54, G_NONE), frame = col(64, 60, 70, G_NONE);
    int glass = colDN(196, 206, 218, 255, 230, 150);
    voxBox(1, 0, 1, 7, 2, 7, metal);
    voxBox(2, 2, 2, 6, 3, 6, metal);
    voxBox(3, 3, 3, 5, 26, 5, metal);
    voxBox(2, 26, 2, 6, 27, 6, frame);
    voxBox(2, 27, 2, 6, 32, 6, frame);
    for (int y = 28; y < 31; y++)
        for (int i = 3; i < 5; i++) { voxSet(i, y, 2, glass); voxSet(i, y, 5, glass); voxSet(2, y, i, glass); voxSet(5, y, i, glass); }
    voxBox(1, 32, 1, 7, 33, 7, metal);
    voxBox(3, 33, 3, 5, 34, 5, metal);
}

// ---------------- each world's three props (voxel 0.15) ----------------
static void barrelAt(float cx, float cz, int y0, float r, int h) {
    int wood = col(150, 98, 56, G_NONE), top = col(186, 132, 80, G_NONE), band = col(84, 86, 96, G_NONE);
    for (int j = 0; j < h; j++) {
        bool mid = j > 0 && j < h - 1;
        cyl(cx, cz, r + (mid ? 0.45f : 0.0f), y0 + j, y0 + j + 1, (j == 1 || j == h - 2) ? band : j == h - 1 ? top : wood);
    }
}
static void havenProps(void) {
    begin(16, 13, 13, 0.15f);                                  // barrel stack + crate
    barrelAt(3.8f, 3.8f, 0, 2.8f, 7); barrelAt(3.8f, 9.4f, 0, 2.8f, 7); barrelAt(3.9f, 6.6f, 7, 2.6f, 6);
    {
        int wood = col(170, 118, 64, G_NONE), edge = col(120, 80, 44, G_NONE), lid = col(200, 150, 90, G_NONE);
        for (int y = 0; y < 7; y++) for (int z = 3; z < 10; z++) for (int x = 8; x < 15; x++) {
            int e = (y == 0 || y == 6) + (z == 3 || z == 9) + (x == 8 || x == 14);
            voxSet(x, y, z, e >= 2 ? edge : y == 6 ? lid : wood);
        }
        for (int k = 1; k < 6; k++) { voxSet(8 + k, k, 9, edge); voxSet(8 + k, k, 3, edge); voxSet(14, k, 3 + k, edge); }
    }
    finish(M_PROP0);
    begin(16, 11, 8, 0.15f);                                   // flower planter
    {
        int wood = col(140, 92, 52, G_NONE), rim = col(186, 132, 80, G_NONE), soil = col(84, 58, 40, G_NONE), stem = col(60, 130, 52, G_NONE);
        voxBox(1, 0, 1, 15, 4, 7, wood); voxBox(1, 3, 1, 15, 4, 7, rim); voxBox(2, 3, 2, 14, 4, 6, soil);
        voxBox(1, 1, 1, 15, 2, 7, col(110, 70, 40, G_NONE));
        static const unsigned char FL[4][3] = { { 240, 90, 110 }, { 250, 220, 90 }, { 180, 120, 240 }, { 255, 255, 255 } };
        int ctr = col(255, 230, 120, G_NONE);
        for (int k = 0; k < 10; k++) {
            int fx = 3 + (k % 5) * 2 + (k / 5), fz = 3 + (k / 5) * 2, fh = 3 + (int)(hh(k + 3) % 3);
            for (int y = 4; y < 4 + fh; y++) voxSet(fx, y, fz, stem);
            int c = colA(FL[k % 4], G_NONE), ty = 4 + fh;
            voxSet(fx - 1, ty, fz, c); voxSet(fx + 1, ty, fz, c); voxSet(fx, ty, fz - 1, c); voxSet(fx, ty, fz + 1, c); voxSet(fx, ty, fz, ctr);
        }
    }
    finish(M_PROP1);
    begin(16, 15, 14, 0.15f);                                  // haystack + pitchfork
    {
        int hay = col(226, 190, 86, G_NONE), dk = col(196, 156, 60, G_NONE), lt = col(250, 220, 120, G_NONE);
        ell(8, 0, 7, 7.2f, 10.0f, 6.2f, hay);
        for (int y = 0; y < 15; y++) for (int z = 0; z < 14; z++) for (int x = 0; x < 16; x++) {
            if (voxGet(x, y, z) != hay) continue;
            if (y % 3 == 1) voxSet(x, y, z, dk);
            else if (h3(x, y, z) % 11 == 0) voxSet(x, y, z, lt);
        }
        line(11, 5, 7, 14, 13, 6, 0.5f, col(130, 90, 50, G_NONE));
        int steel = col(150, 150, 160, G_NONE);
        voxBox(13, 13, 6, 16, 14, 7, steel); voxSet(13, 14, 6, steel); voxSet(15, 14, 6, steel); voxSet(14, 14, 6, steel);
    }
    finish(M_PROP2);
}

// glowing cracks running up a rock: for each height, the outermost voxel toward angle a
static void cracks(int glowC, int n, int seed) {
    float c = GW_ * 0.5f, cz = GD_ * 0.5f;
    for (int k = 0; k < n; k++) {
        float a = seed + k * (6.2832f / n);
        for (int y = 0; y < GH_; y++) {
            a += ((int)(hh(seed * 31 + k * 7 + y) % 3) - 1) * 0.18f;
            for (float r = GW_ * 0.6f; r > 0; r -= 0.5f) {
                int x = (int)(c + cosf(a) * r), z = (int)(cz + sinf(a) * r);
                if (voxGet(x, y, z)) { voxSet(x, y, z, glowC); break; }
            }
        }
    }
}
static void crimsonProps(void) {
    begin(16, 10, 14, 0.15f);                                  // lava rock
    {
        int rock = col(56, 32, 36, G_NONE), top = col(40, 24, 28, G_NONE), lt = col(80, 50, 54, G_NONE);
        blob(8, 1.5f, 7, 7.2f, 7.5f, 6.2f, rock, 11, true);
        blob(5, 5.0f, 6, 3.0f, 3.0f, 3.0f, rock, 17, true);
        topCap(rock, top, GW_, GH_, GD_);
        for (int y = 0; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
            if (voxGet(x, y, z) == rock && h3(x / 2, y, z / 2) % 6 == 0) voxSet(x, y, z, lt);
        cracks(col(255, 130, 40, G_ALWAYS), 4, 3);
    }
    finish(M_PROP0);
    begin(12, 15, 12, 0.15f);                                  // ember brazier
    {
        int metal = col(60, 56, 64, G_NONE), bowl = col(84, 80, 92, G_NONE), rim = col(130, 124, 140, G_NONE);
        for (int k = 0; k < 3; k++) { float a = k * 2.094f; line(6 + cosf(a) * 4.8f, 0, 6 + sinf(a) * 4.8f, 6 + cosf(a) * 2.5f, 8, 6 + sinf(a) * 2.5f, 0.5f, metal); }
        for (int y = 7; y < 10; y++) cyl(6, 6, 3.0f + (y - 7) * 0.9f, y, y + 1, bowl);
        cyl(6, 6, 5.2f, 10, 11, rim); cyl(6, 6, 4.0f, 10, 11, col(255, 90, 30, G_ALWAYS));
        int fo = col(240, 90, 30, G_ALWAYS), fm = col(255, 170, 50, G_ALWAYS), fi = col(255, 240, 150, G_ALWAYS);
        for (int y = 11; y < 15; y++) {
            float r = 3.6f - (y - 11) * 0.85f;
            cyl(6, 6, r, y, y + 1, fo); cyl(6, 6, r - 1.0f, y, y + 1, fm); cyl(6, 6, r - 2.0f, y, y + 1, fi);
        }
    }
    finish(M_PROP1);
    begin(16, 12, 16, 0.15f);                                  // thorn bramble
    {
        int vine = col(110, 26, 36, G_NONE), vlt = col(150, 40, 50, G_NONE), thorn = col(220, 200, 190, G_NONE), berry = col(255, 70, 80, G_NONE);
        for (int k = 0; k < 8; k++) {
            float a = k * 0.785f + 0.3f, x = 8, y = 0, z = 8, up = 1.3f + (k & 1) * 0.5f;
            for (int s = 0; s < 14; s++) {
                float nx = x + cosf(a) * 0.65f, nz = z + sinf(a) * 0.65f, ny = y + up;
                line(x, y, z, nx, ny, nz, 0.5f, s & 1 ? vine : vlt);
                if (s % 3 == 2) voxSet((int)nx, (int)ny + 1, (int)nz, thorn);
                x = nx; y = ny; z = nz; up -= 0.22f; a += 0.12f * (k & 2 ? -1 : 1);
                if (y < 0) break;
            }
        }
        for (int k = 0; k < 6; k++) voxSet(3 + (int)(hh(k) % 10), 4 + (int)(hh(k + 9) % 5), 3 + (int)(hh(k + 20) % 10), berry);
    }
    finish(M_PROP2);
}

static void frostProps(void) {
    begin(12, 20, 12, 0.15f);                                  // snowman
    {
        int snow = col(240, 246, 255, G_NONE), shade = col(206, 218, 238, G_NONE), dark = col(40, 40, 50, G_NONE);
        ell(6, 3.6f, 6, 4.3f, 3.8f, 4.3f, snow); ell(6, 9.2f, 6, 3.3f, 3.0f, 3.3f, snow); ell(6, 13.4f, 6, 2.5f, 2.5f, 2.5f, snow);
        for (int y = 0; y < 16; y++) for (int z = 0; z < 12; z++) for (int x = 0; x < 12; x++)
            if (voxGet(x, y, z) == snow && voxGet(x - 1, y, z) && !voxGet(x + 1, y, z)) voxSet(x, y, z, shade);
        cyl(6, 6, 3.0f, 15, 16, dark); cyl(6, 6, 1.8f, 16, 20, dark); cyl(6, 6, 1.9f, 16, 17, col(210, 60, 60, G_NONE));
        voxSet(5, 14, 8, dark); voxSet(7, 14, 8, dark);
        line(6, 13, 8.2f, 6, 13, 11, 0.4f, col(240, 140, 50, G_NONE));
        int scarf = col(210, 60, 60, G_NONE);
        cyl(6, 6, 3.0f, 11, 12, scarf); voxBox(7, 8, 8, 8, 11, 9, scarf);
        voxSet(6, 10, 9, dark); voxSet(6, 8, 9, dark); voxSet(6, 5, 10, dark);
        int stick = col(110, 76, 46, G_NONE);
        line(3, 9.5f, 6, 0, 12.5f, 6, 0.4f, stick); line(9, 9.5f, 6, 11.5f, 12.5f, 6, 0.4f, stick);
    }
    finish(M_PROP0);
    begin(14, 17, 14, 0.15f);                                  // ice crystals (their lit faces glow at night)
    {
        int ice = col(150, 220, 250, G_NONE), deep = col(80, 150, 210, G_NONE), lit = colDN(230, 250, 255, 200, 250, 255);
        static const float CR[5][6] = { { 7, 7, 7.5f, 16, 7, 2.4f }, { 4, 9, 1.5f, 10, 10.5f, 1.6f }, { 10, 4, 12.5f, 10, 2.5f, 1.6f },
                                        { 3, 4, 1.0f, 7, 2.0f, 1.2f }, { 11, 10, 12.5f, 7, 12, 1.2f } };
        for (int k = 0; k < 5; k++) {
            float x0 = CR[k][0], z0 = CR[k][1], x1 = CR[k][2], y1 = CR[k][3], z1 = CR[k][4], r = CR[k][5];
            int n = (int)(y1 * 2);
            for (int i = 0; i <= n; i++) {
                float t = (float)i / n, rr = t < 0.75f ? r : r * (1.0f - (t - 0.75f) / 0.25f) + 0.3f;
                spireDiamond(x0 + (x1 - x0) * t, z0 + (z1 - z0) * t, rr, (int)(y1 * t), ice);
            }
        }
        litSide(ice, lit, GW_, GH_, GD_);
        for (int y = 0; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
            if (voxGet(x, y, z) == ice && !voxGet(x + 1, y, z)) voxSet(x, y, z, deep);
    }
    finish(M_PROP1);
    begin(16, 11, 14, 0.15f);                                  // snowy rock with icicles
    {
        int rock = col(112, 122, 142, G_NONE), rlt = col(140, 150, 170, G_NONE), snow = col(244, 250, 255, G_NONE), ice = col(200, 236, 255, G_NONE);
        blob(8, 2.0f, 7, 7.0f, 6.5f, 6.0f, rock, 23, true);
        litSide(rock, rlt, GW_, GH_, GD_);
        topCap(rock, snow, GW_, GH_, GD_); topCap(rlt, snow, GW_, GH_, GD_);
        for (int y = 3; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++) {
            int v = voxGet(x, y, z);
            if (v && v != ice && !voxGet(x, y - 1, z) && h3(x, y, z) % 3 == 0) {
                int len = 1 + (int)(h3(z, x, y) % 3);
                for (int j = 1; j <= len && y - j >= 0; j++) voxSet(x, y - j, z, ice);
            }
        }
    }
    finish(M_PROP2);
}

static void smallShroom(float cx, float cz, int stemH, float capR, int capC, int spotC) {
    int stem = col(226, 214, 186, G_NONE);
    cyl(cx, cz, 0.9f, 0, stemH, stem);
    int capH = (int)(capR * 0.7f) + 1;
    for (int y = 0; y < capH; y++) {
        float f = (float)y / capH;
        cyl(cx, cz, capR * sqrtf(1.0f - f * f * 0.9f), stemH + y, stemH + y + 1, capC);
    }
    for (int y = stemH; y < stemH + capH + 1; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
        if (voxGet(x, y, z) == capC && !voxGet(x, y + 1, z) && h3(x, y, z) % 4 == 0) voxSet(x, y, z, spotC);
}
static void fungalProps(void) {
    begin(16, 13, 16, 0.15f);                                  // glowcap cluster
    {
        int spot = colDN(240, 240, 210, 255, 255, 210);
        smallShroom(5, 6, 5, 3.6f, col(120, 230, 200, G_NONE), spot);
        smallShroom(10, 10, 8, 4.4f, col(250, 200, 110, G_NONE), spot);
        smallShroom(12.5f, 4, 3, 2.4f, col(220, 120, 230, G_NONE), spot);
        smallShroom(3.5f, 12, 2, 1.8f, col(120, 230, 200, G_NONE), spot);
    }
    finish(M_PROP0);
    begin(16, 14, 16, 0.15f);                                  // spotted puffball
    {
        int puff = col(196, 166, 220, G_NONE), hi = col(230, 210, 245, G_NONE), base = col(150, 120, 170, G_NONE);
        int spot = colDN(170, 210, 150, 170, 255, 140);
        ell(8, 6.5f, 8, 7.0f, 6.8f, 7.0f, puff);
        cyl(8, 8, 6.5f, 0, 1, base);
        litSide(puff, hi, GW_, GH_, GD_);
        for (int y = 2; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++) {
            int v = voxGet(x, y, z);
            if ((v == puff || v == hi) && h3(x / 2, y / 2, z / 2) % 9 == 0 &&
                (!voxGet(x + 1, y, z) || !voxGet(x - 1, y, z) || !voxGet(x, y, z + 1) || !voxGet(x, y, z - 1) || !voxGet(x, y + 1, z)))
                voxSet(x, y, z, spot);
        }
    }
    finish(M_PROP1);
    begin(14, 9, 14, 0.15f);                                   // mossy stump
    {
        int bark = col(110, 80, 70, G_NONE), groove = col(88, 62, 56, G_NONE), root = col(96, 70, 62, G_NONE);
        int ring = col(176, 140, 110, G_NONE), ring2 = col(140, 108, 84, G_NONE), moss = col(84, 170, 96, G_NONE);
        cyl(7, 7, 5.6f, 0, 2, root); cyl(7, 7, 4.6f, 0, 7, bark);
        for (int y = 0; y < 7; y++) for (int z = 0; z < 14; z++) for (int x = 0; x < 14; x++) {
            int v = voxGet(x, y, z);
            if (v != bark) continue;
            float a = atan2f(z + 0.5f - 7, x + 0.5f - 7);
            if (((int)((a + 3.1416f) * 2.2f)) % 3 == 0) voxSet(x, y, z, groove);
        }
        cyl(7, 7, 4.6f, 6, 7, ring); cyl(7, 7, 3.0f, 6, 7, ring2); cyl(7, 7, 1.6f, 6, 7, ring);
        for (int y = 0; y < 8; y++) for (int z = 0; z < 14; z++) for (int x = 0; x < 14; x++) {
            int v = voxGet(x, y, z);
            if (v && v != ring && v != ring2 && !voxGet(x, y + 1, z) && h3(x / 2, 0, z / 2) % 5 == 0) voxSet(x, y + 1, z, moss);
            else if ((v == bark || v == groove) && h3(x / 2, y / 3, z / 2) % 9 == 0 && (!voxGet(x - 1, y, z) || !voxGet(x, y, z - 1))) voxSet(x, y, z, moss);
        }
        smallShroom(11.5f, 3, 2, 1.5f, col(250, 200, 110, G_NONE), colDN(240, 240, 210, 255, 255, 210));
    }
    finish(M_PROP2);
}

// ---------------- far things: two big ones a world, behind the fence and on the hill ----------------
// Their front is +z. Big voxels and flat sides: about as many quads as the tree each stands in for.
static void shadeBelow(int from, int to) {                 // undersides
    for (int y = 0; y < GH_; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++)
        if (voxGet(x, y, z) == from && !voxGet(x, y - 1, z)) voxSet(x, y, z, to);
}
static void bar(float x0, float y0, float z0, float x1, float y1, float z1, int w, int c) {      // a square beam, w voxels thick
    int n = (int)(fmaxf(fabsf(x1 - x0), fmaxf(fabsf(y1 - y0), fabsf(z1 - z0)))) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n;
        int x = (int)(x0 + (x1 - x0) * t), y = (int)(y0 + (y1 - y0) * t), z = (int)(z0 + (z1 - z0) * t);
        voxBox(x, y, z, x + w, y + w, z + w, c);
    }
}
#define SAIL_Y 7.65f                // the windmill's hub: how high, and how far in front
#define SAIL_Z 2.75f
static void havenFar(void) {
    begin(18, 33, 18, 0.30f);                                  // a windmill
    {
        int wall = col(246, 236, 214, G_NONE), stone = col(156, 150, 152, G_NONE), stoneLt = col(188, 182, 180, G_NONE), beam = col(124, 82, 52, G_NONE);
        int roof = col(182, 78, 58, G_NONE), roofLt = col(216, 108, 78, G_NONE), glass = colDN(122, 164, 196, 255, 214, 120), door = col(74, 104, 142, G_NONE);
        for (int y = 0; y < 25; y++) cyl(9, 9, 7.2f - (y / 6) * 0.75f, y, y + 1, y < 4 ? stone : y < 6 ? stoneLt : wall);
        cyl(9, 9, 8.6f, 9, 10, beam);                          // the gallery round it
        voxBox(7, 0, 15, 11, 6, 17, door); voxBox(6, 6, 15, 12, 7, 17, beam);
        for (int k = 0; k < 2; k++) for (int f = 0; f < 4; f++) {                                  // windows on four sides
            int y = 12 + k * 7, r = 6 - k;
            int x0 = f == 0 ? 8 + r : f == 1 ? 8 - r : 8, z0 = f == 2 ? 8 + r : f == 3 ? 8 - r : 8;
            for (int q = 0; q < 2; q++) for (int h = 0; h < 3; h++) for (int d = -1; d < 3; d++) {
                int x = f < 2 ? x0 + d : x0 + q, z = f < 2 ? z0 + q : z0 + d;
                if (voxGet(x, y + h, z) == wall) voxSet(x, y + h, z, glass);
            }
        }
        cyl(9, 9, 5.8f, 25, 26, beam);
        for (int y = 26; y < 33; y += 2) cyl(9, 9, 5.4f - (y - 26) * 0.72f, y, y + 2, y > 28 ? roofLt : roof);
        voxBox(8, 25, 12, 10, 27, 18, beam);                   // the shaft
    }
    finish(M_FAR0);
    begin(38, 38, 2, 0.30f);                                   // its sails, turned in deco3dBuild
    {
        int beam = col(110, 72, 46, G_NONE), cloth = col(255, 248, 232, G_NONE), red = col(214, 86, 72, G_NONE);
        for (int a = 0; a < 4; a++) for (int r = 1; r < 19; r++) for (int w = -1; w < 5; w++) {
            int c = w < 1 ? (w == 0 ? beam : 0) : r < 5 ? 0 : (r - 5) % 7 == 6 ? beam : r > 11 ? cloth : r < 12 && w < 4 ? red : cloth;
            if (!c) continue;
            int u = a & 1 ? w : r, v = a & 1 ? r : -w;
            if (a >= 2) { u = -u; v = -v; }
            voxSet(19 + u - (u < 0), 19 + v - (v < 0), 0, c);
        }
        voxBox(17, 17, 0, 21, 21, 2, beam);
    }
    finish(M_SAILS);
    begin(20, 19, 20, 0.60f);                                  // a great cherry tree in blossom
    {
        int bark = col(112, 74, 62, G_NONE), pink = col(246, 158, 196, G_NONE), lit = col(255, 206, 226, G_NONE), dark = col(208, 104, 160, G_NONE);
        voxBox(8, 0, 8, 12, 1, 12, bark); voxBox(9, 0, 9, 11, 10, 11, bark);
        bar(9, 6, 9, 4, 10, 7, 1, bark); bar(10, 6, 10, 15, 10, 12, 1, bark); bar(9, 7, 10, 9, 10, 15, 1, bark);
        ell(10, 14, 10, 6.6f, 4.6f, 6.6f, pink); ell(4.5f, 11, 8, 4.0f, 2.6f, 4.0f, pink); ell(15.5f, 11, 11, 4.0f, 2.6f, 4.0f, pink); ell(9, 11, 15.5f, 4.0f, 2.6f, 4.0f, pink);
        topCap(pink, lit, GW_, GH_, GD_); shadeBelow(pink, dark);
    }
    finish(M_FAR1);
}
static void crimsonFar(void) {
    begin(30, 27, 30, 0.42f);                                  // a hill of basalt pillars, lava running down between them
    {
        int rock = col(66, 42, 50, G_NONE), dark = col(48, 28, 36, G_NONE), top = col(98, 66, 72, G_NONE);
        int hot = col(255, 126, 30, G_ALWAYS), hotter = col(255, 206, 92, G_ALWAYS);
        static const signed char FLOW[14][2] = { { 5, 6 }, { 5, 7 }, { 6, 7 }, { 6, 8 }, { 6, 9 }, { 4, 5 }, { 3, 5 }, { 2, 5 }, { 2, 6 }, { 1, 6 }, { 6, 4 }, { 7, 4 }, { 7, 3 }, { 8, 3 } };     // (pillars of lava)
        for (int j = 0; j < 10; j++) for (int i = 0; i < 10; i++) {
            float dx = i - 4.6f, dz = j - 4.6f, d = sqrtf(dx * dx + dz * dz) / 5.4f;
            if (d >= 1) continue;
            unsigned r = h3(i, 5, j);
            int h = 1 + (int)(23 * powf(1 - d, 1.15f) + r % 4);
            bool lava = (i == 4 || i == 5) && (j == 4 || j == 5);
            if (lava) h = 21;
            for (int k = 0; k < 14; k++) if (FLOW[k][0] == i && FLOW[k][1] == j) { lava = true; h = 1 + (int)(23 * powf(1 - d, 1.15f)); }
            int x = i * 3, z = j * 3;
            if (lava) { voxBox(x, 0, z, x + 3, h, z + 3, hot); voxBox(x, h - 1, z, x + 3, h, z + 3, hotter); }
            else { voxBox(x, 0, z, x + 3, h, z + 3, r & 8 ? rock : dark); voxBox(x, h - 1, z, x + 3, h, z + 3, top); }
        }
    }
    finish(M_FAR0);
    begin(34, 18, 18, 0.54f);                                  // what's left of a dragon: its ribs and skull
    {
        int bone = col(236, 218, 192, G_NONE), shade = col(186, 158, 144, G_NONE), eye = col(255, 96, 40, G_ALWAYS);
        for (int i = 0; i < 6; i++) {
            float k = sinf(0.75f + i * 0.36f);
            int x = 2 + i * 4, hi = 6 + (int)(8.6f * k), out = 3 + (int)(5.2f * k), mid = hi / 2;
            for (int sd = 0; sd < 2; sd++) {                   // a rib in four straight pieces: out, down, down, in
                int a = sd ? 9 : 8, d = sd ? 1 : -1, z1 = a + d * out, z2 = a + d * (out - 2);
                voxBox(x, hi - 1, z2 < a ? z2 : a, x + 1, hi, (z2 < a ? a : z2) + 1, bone);
                voxBox(x, hi - 3, a + d * (out - 1), x + 1, hi - 1, a + d * (out - 1) + 1, bone);
                voxBox(x, mid - 1, z1, x + 1, hi - 2, z1 + 1, bone);
                voxBox(x, 0, a + d * (out - 1), x + 1, mid, a + d * (out - 1) + 1, shade);
            }
            voxBox(x - 1, hi, 7, x + 2, hi + 1, 11, shade); voxBox(x, hi + 1, 8, x + 1, hi + 3, 10, bone);
        }
        voxBox(25, 0, 5, 31, 5, 13, bone); voxBox(30, 0, 6, 34, 3, 12, bone); voxBox(26, 5, 6, 30, 6, 12, shade);      // the skull, lying on the ground
        voxBox(29, 3, 5, 31, 4, 6, eye); voxBox(29, 3, 12, 31, 4, 13, eye); voxBox(33, 2, 7, 34, 3, 8, shade); voxBox(33, 2, 10, 34, 3, 11, shade);
        for (int sd = 0; sd < 2; sd++) { int z = sd ? 12 : 5; voxBox(24, 5, z, 27, 7, z + 1, shade); voxBox(22, 7, z, 25, 9, z + 1, shade); voxBox(21, 9, z, 23, 12, z + 1, bone); }
    }
    finish(M_FAR1);
}
// a six-sided crystal from (x, z), leaning, with a point
static void iceCrystal(float x, float z, float r, int h, float lx, float lz, int side, int lit, int edge) {
    for (int y = 0; y < h; y++) {
        float t = (float)y / h, R = r * (t < 0.25f ? 1 : (1 - t) / 0.75f), cx = x + lx * (y < h * 3 / 4 ? y / 3 : h / 4), cz = z + lz * (y < h * 3 / 4 ? y / 3 : h / 4);
        R = floorf(R * 1.6f + 0.5f) / 1.6f;
        if (R < 0.6f) R = 0.6f;
        for (int k = (int)(cz - R - 1); k <= (int)(cz + R + 1); k++) for (int i = (int)(cx - R - 1); i <= (int)(cx + R + 1); i++) {
            float dx = fabsf(i + 0.5f - cx), dz = fabsf(k + 0.5f - cz);
            if (dx <= R && dx * 0.5f + dz <= R) voxSet(i, y, k, dx > R - 1.1f ? edge : i + 0.5f < cx ? lit : side);
        }
    }
}
static void frostFar(void) {
    int side = colDN(118, 182, 232, 52, 104, 196), lit = colDN(206, 238, 255, 104, 178, 244), edge = colDN(244, 252, 255, 150, 210, 255), snow = col(250, 253, 255, G_NONE), shade = col(196, 214, 240, G_NONE);
    begin(22, 28, 18, 0.54f);                                  // spires of ice, glowing at night
    blob(11, 0, 9, 9, 2.6f, 8.4f, shade, 41, true); topCap(shade, snow, GW_, GH_, GD_);
    iceCrystal(11, 9, 4.0f, 28, -0.12f, 0, side, lit, edge); iceCrystal(6.5f, 10, 2.9f, 19, -0.75f, 0.1f, side, lit, edge); iceCrystal(15.5f, 8, 3.0f, 21, 0.70f, 0.0f, side, lit, edge);
    iceCrystal(9, 13.5f, 2.2f, 12, -0.3f, 0.7f, side, lit, edge); iceCrystal(14.5f, 13, 2.2f, 11, 0.8f, 0.6f, side, lit, edge);
    finish(M_FAR0);
    begin(30, 28, 18, 0.42f);                                  // a crag with a waterfall frozen on it
    {
        int rock = col(104, 118, 150, G_NONE), dark = col(80, 92, 126, G_NONE), ice = col(142, 206, 244, G_NONE), pale = col(214, 242, 255, G_NONE);
        for (int j = 0; j < 4; j++) for (int i = 0; i < 10; i++) {
            unsigned r = h3(i, 9, j);
            float d = fabsf(i - 4.3f);
            int h = 26 - (int)(d * d * 0.95f) - j * 5 + (int)(r % 5);
            if (i > 3 && i < 6) h = 23 - j * 5;                // the cleft the water came down
            if (h < 2) h = 2;
            if (h > 27) h = 27;
            voxBox(i * 3, 0, j * 4, i * 3 + 3, h, j * 4 + 4, r & 4 ? rock : dark);
            voxBox(i * 3, h - 1, j * 4, i * 3 + 3, h + 1, j * 4 + 4, snow);
        }
        for (int j = 0; j < 4; j++) for (int x = 11; x < 19; x++) {                               // it spills from ledge to ledge, wider and longer in the middle
            int c = x % 3 == 0 ? pale : x % 3 == 1 ? ice : lit, z = j * 4 + 4 - (j == 3), y1 = 23 - j * 5, off = abs(2 * x - 29) / 2;
            if (off > 2 + j / 2) continue;
            voxBox(x, y1 - 6 + off, z, x + 1, y1 + 1, z + (x & 1 ? 2 : 1), c);
            voxBox(x, y1, z - 3, x + 1, y1 + 1, z, c);
        }
        for (int i = 0; i < 8; i++) { int x = i < 4 ? 1 + i * 2 : 13 + i * 2, l = 2 + (int)(hh(i) % 4), y = 0; while (y < 27 && voxGet(x, y, 11)) y++; if (y > 5) voxBox(x, y - 1 - l, 12, x + 1, y - 1, 13, pale); }
        cyl(14.5f, 15, 4.4f, 0, 1, ice);
    }
    finish(M_FAR1);
}
static void fungalFar(void) {
    begin(20, 25, 20, 0.58f);                                  // a tall bell mushroom, lanterns hanging from its rim
    {
        int stem = col(232, 220, 206, G_NONE), stemLo = col(196, 178, 190, G_NONE), cap = col(120, 92, 220, G_NONE), lit = col(172, 146, 252, G_NONE), hem = col(84, 58, 160, G_NONE);
        int spot = colDN(238, 232, 255, 214, 255, 240), vine = col(74, 138, 104, G_NONE), bulb = col(150, 255, 214, G_ALWAYS), bulb2 = col(255, 170, 232, G_ALWAYS);
        cyl(10, 10, 2.4f, 0, 1, stemLo);
        for (int k = 0; k < 4; k++) cyl(10 + (k == 1 || k == 2 ? 1 : 0), 10, 1.5f, k * 3, k * 3 + 3, k & 1 ? stemLo : stem);
        cyl(10, 10, 9.4f, 10, 11, hem);
        for (int y = 11; y < 25; y++) {
            float t = ((y - 11) & ~1) / 14.0f;
            cyl(10, 10, 8.0f * powf(1 - t * t, 0.62f) + 0.7f, y, y + 1, cap);
        }
        cyl(10, 10, 7.4f, 10, 11, 0); cyl(10, 10, 1.5f, 9, 12, stem);
        for (int y = 17; y < 25; y++) for (int z = 0; z < GD_; z++) for (int x = 0; x < GW_; x++) if (voxGet(x, y, z) == cap) voxSet(x, y, z, lit);
        for (int i = 0; i < 13; i++) {                         // spots: patches on its skin
            float a = i * 2.4f, cx = cosf(a), cz = sinf(a);
            int y0 = 12 + (i * 5) % 11;
            for (int v = 0; v < 2; v++) for (int u = 0; u < 2; u++)
                for (float r = 10; r > 1; r -= 0.5f) {
                    int x = (int)(10 + cx * r - cz * u), z = (int)(10 + cz * r + cx * u), c = voxGet(x, y0 + v, z);
                    if (c) { if (c == cap || c == lit) voxSet(x, y0 + v, z, spot); break; }
                }
        }
        for (int i = 0; i < 8; i++) {
            float a = i * 0.785f + 0.2f; int x = (int)(10 + cosf(a) * 8.4f), z = (int)(10 + sinf(a) * 8.4f), l = 2 + (int)(hh(i + 3) % 4);
            voxBox(x, 10 - l, z, x + 1, 10, z + 1, vine); voxBox(x, 8 - l, z, x + 1, 10 - l, z + 1, i & 1 ? bulb : bulb2);
        }
    }
    finish(M_FAR0);
    begin(20, 21, 20, 0.58f);                                  // an old trunk with shelves of fungus winding up it
    {
        int bark = col(96, 74, 84, G_NONE), barkLt = col(130, 102, 104, G_NONE), moss = col(96, 184, 104, G_NONE);
        int top[2] = { col(250, 164, 78, G_NONE), col(74, 200, 206, G_NONE) }, rim[2] = { col(255, 226, 172, G_NONE), col(196, 250, 246, G_NONE) }, under[2] = { col(255, 206, 128, G_NIGHT), col(130, 255, 236, G_NIGHT) };
        cyl(10, 10, 4.6f, 0, 2, bark);
        for (int z = 6; z < 14; z += 2) for (int x = 6; x < 14; x += 2) {                          // staves of bark, broken off at the top
            if ((x == 6 || x == 12) && (z == 6 || z == 12)) continue;
            unsigned r = h3(x, 3, z);
            voxBox(x, 0, z, x + 2, 14 + (int)(r % 6), z + 2, r & 8 ? bark : barkLt);
        }
        topCap(bark, moss, GW_, GH_, GD_); topCap(barkLt, moss, GW_, GH_, GD_);
        for (int i = 0; i < 7; i++) {
            float a = i * 1.9f + 0.6f, r = 4.4f - (i % 3) * 0.7f, cx = 10 + cosf(a) * 4.0f, cz = 10 + sinf(a) * 4.0f;
            int y = 2 + i * 2, k = i & 1;
            cyl(cx, cz, r - 0.9f, y, y + 1, under[k]); cyl(cx, cz, r, y + 1, y + 2, rim[k]); cyl(cx, cz, r - 1.1f, y + 2, y + 3, top[k]);
        }
    }
    finish(M_FAR1);
}

static void buildModels(int world) {
    MESH.n = 0; nPal = 1;
    memset(capRole, 0, sizeof capRole);
    bakedWorld = world;
    if (world == 4) { celDecoBake(); return; }                 // (celdeco3d.c)
    const TreeLook* t = &TL[world < 0 || world > 4 ? 0 : world];
    switch (world) {
    case 1:  crimsonProps(); break;
    case 2:  frostProps(); break;
    case 3:  fungalProps(); break;
    default: havenProps(); break;
    }
    switch (world) {
    case 1:      // dead trees
        begin(18, 22, 18, 0.37f); deadTree(t, 21, 1.3f, 5, 3); finish(M_TREE_BIG);
        begin(14, 18, 14, 0.33f); deadTree(t, 17, 0.9f, 3, 8); finish(M_TREE);
        begin(11, 14, 11, 0.26f); deadTree(t, 13, 0.8f, 3, 5); finish(M_TREE_SMALL);
        break;
    case 3:      // giant mushrooms
        begin(20, 21, 20, 0.37f); giantShroom(t, 21, 2.0f, 9.3f); finish(M_TREE_BIG);
        begin(14, 18, 14, 0.33f); giantShroom(t, 18, 1.3f, 6.4f); finish(M_TREE);
        begin(11, 14, 11, 0.26f); giantShroom(t, 14, 1.1f, 5.0f); finish(M_TREE_SMALL);
        break;
    default:     // Haven / Frost pines (Frost's lit color is snow)
        begin(16, 22, 16, 0.37f); pine(t, 22, 16, 4, 1.2f); finish(M_TREE_BIG);
        begin(12, 18, 12, 0.33f); pine(t, 18, 12, 3, 0.9f); finish(M_TREE);
        begin(10, 14, 10, 0.26f); pine(t, 14, 10, 3, 0.8f); finish(M_TREE_SMALL);
        break;
    }
    begin(12, 5, 10, 0.18f); bush(t, world * 13 + 1); finish(M_BUSH);
    switch (world) {
    case 1:  crimsonFar(); break;
    case 2:  frostFar(); break;
    case 3:  fungalFar(); break;
    default: havenFar(); break;
    }
    begin(8, 34, 8, 0.12f); lamp(); finish(M_LAMP);
    if (world == 3) buildCapPalettes();
}
static unsigned bakeId;             // goes up with every deco3dBake
void deco3dBake(int world) {
    buildModels(world);
    bakeId++;
}

// ---------------- placement ----------------
typedef struct { float x, z; int slot; float scale; } Deco;
static const Deco SPOTS[] = {
    { -9.6f, 1.1f, 0, 1.1f }, { -11.5f, 1.3f, 2, 0.9f }, { 9.6f, 1.1f, 1, 1.0f }, { 11.4f, 1.3f, 0, 0.95f },
    { -13.5f, 1.4f, 2, 1.1f }, { 15.5f, 1.6f, 1, 1.0f }, { -11.4f, 4.4f, 0, 1.0f }, { 11.6f, 4.3f, 2, 0.95f },
    { -10.3f, 12.4f, 1, 0.9f }, { -10.3f, 21.9f, 2, 0.9f }, { 10.7f, 11.6f, 0, 0.9f }, { 10.7f, 21.0f, 2, 0.9f },
    { -5.5f, 37.6f, 2, 1.0f }, { 5.0f, 37.8f, 1, 0.95f }, { 18.0f, 11.3f, 0, 1.0f }, { 17.6f, 17.4f, 2, 1.0f },
};
#define NUM_SPOTS_D ((int)(sizeof SPOTS / sizeof SPOTS[0]))
#define NUM_LAMPS 8
#define LAMP_LIGHT_Y 3.5f           // the glass
static const float LAMP[NUM_LAMPS][2] = { { -9.5f, 4 }, { 9.5f, 4 }, { -9.5f, 32 }, { 9.5f, 32 }, { -5.6f, 4.6f }, { 5.6f, 4.6f }, { -9.5f, 19.05f }, { 9.5f, 12.2f } };

static void spotAt(int world, int i, float* x, float* z) {      // Celestial's are wider: two stand a little further from the buildings
    *x = SPOTS[i].x; *z = SPOTS[i].z;
    if (world == 4 && i == 6) *x = -11.0f;
    if (world == 4 && i == 7) { *x = 11.0f; *z = 3.8f; }
}
static bool spotUsable(int i) { return !places3dKeepClear(SPOTS[i].x, SPOTS[i].z); }

// Everything here stands still, so it's baked once per world into mesh3d's placed models (GPU memory)
// and only the parts of the Celestial World's that move are built every frame
static float EYE[3], LIT[3];
static bool  baking;
static int   forceLod = -1;         // -1 = by Graphics detail
#define MAX_MILLS 4
static struct { float x, y, z, scale, yaw; } mill[MAX_MILLS];      // Haven's windmills: their sails turn
static int nMill;
unsigned deco3dVersion(void) { return bakeId; }
void deco3dForceLod(int lv) { forceLod = lv; }
#define MAX_MOVING 96
static struct { int model, lod; float x, y, z, scale, yaw; } moving[MAX_MOVING];
static int nMoving;
static VoxWQ* wq;                   // scratch while baking
static int    wqCap;

void deco3dBakeBegin(void) { baking = bakedWorld >= 0; nMoving = nMill = 0; }
void deco3dBakeEnd(void)   { baking = false; free(wq); wq = NULL; wqCap = 0; }

// The palette for a model standing at x, z: each giant mushroom's spot picks its cap color
static const VoxCol* palAt(int model, float x, float z, bool night) {
    if (bakedWorld != 3 || model < M_TREE_BIG || model > M_TREE_SMALL) return night ? palNight : palDay;
    int k = (int)(h3((int)floorf(x * 4), 7, (int)floorf(z * 4)) % SHROOM_CAPS);
    return night ? capNight[k] : capDay[k];
}
void deco3dPlace(int model, float x, float y, float z, float scale, float yaw) {
    if (!baking || model < 0 || model >= (bakedWorld == 4 ? DECO_CEL_END : M_SAILS)) return;
    // Medium and High: always the full model, however far away (chase: the simpler copies were an eyesore)
    int lv = model == M_LAMP ? 0 : forceLod >= 0 ? forceLod : c3Detail == C3_DETAIL_LOW ? 1 : 0;   // (a lamp's thin post vanishes in the simpler copy: never that one)
    float half, height;
    if (bakedWorld == 4) celDecoSize(model, &half, &height);
    else { half = MOD[model].half; height = MOD[model].height; }
    float r = half * scale, h = height * scale;
    const float box[6] = { x - r, y - (bakedWorld == 4 && model > M_LAMP ? 6.0f * scale : 0.1f), z - r, x + r, y + h, z + r };       // (an island hangs below its y)
    if (!meshModel(box, 17.0f * scale)) return;            // (that far off the Celestial models' tiles are smaller than a pixel)
    if (bakedWorld == 4) {
        if (celDecoStatic(model, x, y, z, scale, yaw, lv) && nMoving < MAX_MOVING) {
            moving[nMoving].model = model; moving[nMoving].lod = lv; moving[nMoving].scale = scale; moving[nMoving].yaw = yaw;
            moving[nMoving].x = x; moving[nMoving].y = y; moving[nMoving++].z = z;
        }
        return;
    }
    if (bakedWorld == 0 && model == M_FAR0 && nMill < MAX_MILLS) { mill[nMill].x = x; mill[nMill].y = y; mill[nMill].z = z; mill[nMill].scale = scale; mill[nMill++].yaw = yaw; }
    const Model* m = &MOD[model];
    while (lv > 0 && m->n[lv] < 8) lv--;                   // thin models lose everything when halved
    if (m->n[lv] > wqCap) {
        VoxWQ* n = (VoxWQ*)realloc(wq, sizeof(VoxWQ) * m->n[lv]);
        if (!n) return;
        wq = n; wqCap = m->n[lv];
    }
    VoxXf xf; voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z); voxXfRotY(&xf, yaw); voxXfScale(&xf, scale);
    int n = voxBakeWorld(&MESH, m->q[lv], m->q[lv] + m->n[lv], &xf, wq);
    float u0, v0, u1, v1, uv[4][2], c[4][3];
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    for (int i = 0; i < 4; i++) { uv[i][0] = (u0 + u1) * 0.5f; uv[i][1] = (v0 + v1) * 0.5f; }
    const VoxCol *day = palAt(model, x, z, false), *night = palAt(model, x, z, true);
    for (int i = 0; i < n; i++) {
        const VoxCol* pc[2] = { &day[wq[i].col], &night[wq[i].col] };
        bool same = !memcmp(pc[0], pc[1], sizeof(VoxCol));
        for (int k = 0; k < (same ? 1 : 2); k++) {
            bool glow = pc[k]->glow == 1;
            float s = (glow ? 1.12f : wq[i].shade) / 255.0f;
            for (int j = 0; j < 4; j++) { c[j][0] = pc[k]->r * s; c[j][1] = pc[k]->g * s; c[j][2] = pc[k]->b * s; }
            meshModelQuad(glow ? MESH_MK_GLOW : MESH_MK_LIT, same ? MESH_MW_ALWAYS : k ? MESH_MW_NIGHT : MESH_MW_DAY, wq[i].p, uv, c, wq[i].n);
        }
    }
}

// What moves, every frame
void deco3dBuild(const C3State* s, const float eye[3]) {
    for (int i = 0; i < 3; i++) { EYE[i] = eye[i]; LIT[i] = s->outside[i]; }
    if (bakedWorld < 0) return;
    voxFrame(eye);
    if (bakedWorld == 4) {
        celDecoBegin(EYE, LIT, s->night, s->frame);
        for (int i = 0; i < nMoving; i++) {
            float half, height, sc = moving[i].scale, x = moving[i].x, y = moving[i].y, z = moving[i].z;
            celDecoSize(moving[i].model, &half, &height);
            if (meshBoxView(x - half * sc, y - 0.1f, z - half * sc, x + half * sc, y + height * sc, z + half * sc))
                celDecoDraw(TEX_VOXW, moving[i].model, x, y, z, sc, moving[i].yaw, moving[i].lod);
        }
        return;
    }
    static const float one[3] = { 1, 1, 1 };
    meshModelsLight(MESH_MK_LIT, LIT);
    meshModelsLight(MESH_MK_GLOW, one);
    if (bakedWorld == 0)
        for (int i = 0; i < nMill; i++) {
            float sc = mill[i].scale, r = 6.6f * sc, y = mill[i].y + SAIL_Y * sc;
            if (!meshBoxView(mill[i].x - r, y - r, mill[i].z - r, mill[i].x + r, y + r, mill[i].z + r)) continue;
            VoxXf xf; voxXfIdent(&xf);
            voxXfTrans(&xf, mill[i].x, y, mill[i].z); voxXfRotY(&xf, mill[i].yaw); voxXfScale(&xf, sc); voxXfTrans(&xf, 0, 0, SAIL_Z);
            voxXfRotZ(&xf, -6.2832f * (float)((s->frame + i * 170) % 1500) / 1500.0f); voxXfTrans(&xf, 0, -19 * 0.30f, 0);
            voxTownBatch(MOD[M_SAILS].n[0]);
            voxDraw(&MESH, MOD[M_SAILS].q[0], MOD[M_SAILS].q[0] + MOD[M_SAILS].n[0], &xf, palDay, LIT);
            voxSetBatch(TEX_MISC);
        }
    if (s->cave != 1) return;
    voxSetBatch(TEX_VOXW);
    for (int i = 0; i < NUM_SPOTS_D; i++) {                        // Crimson: embers rising off the braziers
        const Deco* d = &SPOTS[i];
        if (d->slot != 1 || !spotUsable(i)) continue;
        for (int k = 0; k < 3; k++) {
            int t = (s->frame + k * 23 + i * 7) % 70;
            float c[3] = { d->x + 0.25f * sinf(t * 0.11f + k * 2.1f), 1.6f * d->scale + t * 0.022f, d->z + 0.25f * cosf(t * 0.09f + k) };
            float f = 1.0f - t / 70.0f, rgb[3] = { 1.1f, 0.45f + 0.4f * f, 0.12f };
            if (meshBoxView(c[0] - 0.1f, c[1] - 0.1f, c[2] - 0.1f, c[0] + 0.1f, c[1] + 0.1f, c[2] + 0.1f)) voxGlowCube(c, 0.035f * (0.4f + f), rgb);
        }
    }
    voxSetBatch(TEX_MISC);
}
// The props and lamp posts (between deco3dBakeBegin and deco3dBakeEnd)
void deco3dPlaceAll(void) {
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        const Deco* d = &SPOTS[i];
        if (!spotUsable(i)) continue;
        float dx, dz;
        spotAt(bakedWorld, i, &dx, &dz);
        float yaw = (float)(hh(i * 31 + 5) % 628) / 100.0f;
        if (bakedWorld == 4)                                       // these have a front (+x; the moon lantern +z): turned to the plaza
            yaw = atan2f(dz - 18.0f, -dx) + (d->slot == 1 ? -1.5708f : 0.0f) + (yaw - 3.14f) * 0.12f;
        deco3dPlace(M_PROP0 + d->slot, dx, 0, dz, d->scale, yaw);
    }
    // voxel lamp posts (the glass lights up at night, and lights what's round it: mesh3d.h meshLamps*)
    for (int i = 0; i < NUM_LAMPS; i++) deco3dPlace(M_LAMP, LAMP[i][0], 0, LAMP[i][1], 1.0f, i * 1.5708f);
}
int deco3dLamps(float at[][3], int cap) {
    int n = 0;
    for (; n < NUM_LAMPS && n < cap; n++) { at[n][0] = LAMP[n][0]; at[n][1] = LAMP_LIGHT_Y; at[n][2] = LAMP[n][1]; }
    return n;
}

bool deco3dSolid(int world, float x, float z) {
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        float sx, sz;
        spotAt(world, i, &sx, &sz);
        float r = (world == 4 ? 0.62f : 0.5f) * SPOTS[i].scale, dx = x - sx, dz = z - sz;
        if (dx * dx + dz * dz < r * r && spotUsable(i)) return true;
    }
    for (int i = 0; i < NUM_LAMPS; i++) {
        float dx = x - LAMP[i][0], dz = z - LAMP[i][1];
        if (dx * dx + dz * dz < 0.25f * 0.25f) return true;
    }
    return false;
}
#ifdef DECO_STATS
#include <stdio.h>
void deco3dStats(void) { for (int k = 0; k < NUM_MODELS; k++) printf("  model %d: %d / %d / %d quads\n", k, MOD[k].n[0], MOD[k].n[1], MOD[k].n[2]); printf("  total %d, pal %d\n", MESH.n, nPal); }
#endif
