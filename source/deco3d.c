// Each world's town decorations as real 3D voxel models (see deco3d.h).
// chase, Dec 10 (#38): the old flat 2D billboards -> voxel models in all 5 worlds.
//   Haven:     barrel stack + crate, flower planter, haystack with pitchfork, pines
//   Crimson:   lava rock (glowing cracks), ember brazier, thorn bramble, dead trees
//   Frost:     snowman, ice crystals (glow at night), snowy rock with icicles, snowy pines
//   Fungal:    glowcap cluster, spotted puffball (glow at night), mossy stump, giant mushrooms
//   Celestial: floating crystal shard, star lantern, meteorite with glowing veins, crystal spires
// Every world also gets voxel trees / bushes (colors from scenery.c's world looks)
// and voxel lamp posts. Models are greedy-meshed once per world (deco3dBake),
// with a half-resolution copy for far away (LOD), and drawn through vox3d into
// their own TEX_VOXW batch. The plaza medallion stays a painted ground decal (TEX_DECO).
#include "deco3d.h"
#include "mesh3d.h"
#include "c3parts.h"          // V1.7 Hermes idea 7: c3pLight for the tool trophy
#include "places3d.h"
#include "wardrobe3d.h"      // V1.7 Hermes idea 7: the tool trophy uses the real pickaxe models
#include "vox3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static uint32_t* A;

static uint32_t C(int r, int g, int b) {
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return ((uint32_t)r << 24) | ((uint32_t)g << 16) | ((uint32_t)b << 8) | 255u;
}
static uint32_t dim(uint32_t c, int pct) { return C((int)(c >> 24) * pct / 100, (int)((c >> 16) & 255) * pct / 100, (int)((c >> 8) & 255) * pct / 100); }
static unsigned hh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static unsigned h3(int x, int y, int z) { return hh((unsigned)(x * 73856093) ^ (unsigned)(y * 19349663) ^ (unsigned)(z * 83492791)); }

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

// ============ V1.7 Hermes idea 7: trophy shelf runtime state ============
// main.c owns the assignments and pushes them every frame via deco3dSetShelf;
// the shelf is drawn at the front of the Hall of Fame (FAC_TROPHY) below.
static const int* shKind = NULL;
static const int* shIdx = NULL;
static int shN = 0;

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
enum { M_PROP0, M_PROP1, M_PROP2, M_TREE_BIG, M_TREE, M_TREE_SMALL, M_BUSH, M_LAMP,
       // V1.7 Hermes idea 7: trophy shelf (keep parallel with the DECO enum in deco3d.h)
       M_SHELF, M_TBOSS0, M_TBOSS1, M_TBOSS2, M_TBOSS3, M_TBOSS4, M_TKEY, M_TDRIP, NUM_MODELS };
typedef struct { int q[3], n[3]; float half, height; } Model;   // quads [q, q + n) per detail level (full, half, quarter resolution)
#define MAX_VQ 7000
static VoxQuad quadPool[MAX_VQ];
static VoxMesh MESH = { quadPool, 0, MAX_VQ };
static Model MOD[NUM_MODELS];
static int bakedWorld = -1;
static int GW_, GH_, GD_;
static float VS;                 // voxel size of the model being built (world units)

static void begin(int w, int h, int d, float vs) { GW_ = w; GH_ = h; GD_ = d; VS = vs; voxBegin(w, h, d); }

// Halves the scratch grid (w, h, d in/out): each 2x2x2 block becomes its most common
// color (empty unless at least 3 of the 8 are filled)
static unsigned char copyG[VOX_MAX * VOX_MAX * VOX_MAX];
static void halve(int* w, int* h, int* d) {
    int W = *w, H = *h, D = *d;
    for (int y = 0; y < H; y++) for (int z = 0; z < D; z++) for (int x = 0; x < W; x++)
        copyG[(y * D + z) * W + x] = (unsigned char)voxGet(x, y, z);
    int w2 = (W + 1) / 2, h2 = (H + 1) / 2, d2 = (D + 1) / 2;
    voxBegin(w2, h2, d2);
    for (int y = 0; y < h2; y++) for (int z = 0; z < d2; z++) for (int x = 0; x < w2; x++) {
        int cs[8], n = 0;
        for (int k2 = 0; k2 < 8; k2++) {
            int xx = x * 2 + (k2 & 1), yy = y * 2 + ((k2 >> 1) & 1), zz = z * 2 + (k2 >> 2);
            if (xx >= W || yy >= H || zz >= D) continue;
            int c = copyG[(yy * D + zz) * W + xx];
            if (c) cs[n++] = c;
        }
        if (n < 3) continue;
        int best = cs[0], bestN = 0;
        for (int i = 0; i < n; i++) { int cnt = 0; for (int j = 0; j < n; j++) cnt += cs[j] == cs[i]; if (cnt > bestN) { bestN = cnt; best = cs[i]; } }
        voxSet(x, y, z, best);
    }
    *w = w2; *h = h2; *d = d2;
}
// Meshes the scratch grid into model k (feet at y 0, centered on x/z), plus the
// half- and quarter-resolution copies for far away
static void finish(int k) {
    Model* m = &MOD[k];
    float ox = -GW_ * VS * 0.5f, oz = -GD_ * VS * 0.5f;
    m->half = 0.5f * sqrtf((float)(GW_ * GW_ + GD_ * GD_)) * VS;
    m->height = GH_ * VS;
    int w = GW_, h = GH_, d = GD_;
    for (int lod = 0; lod < 3; lod++) {
        if (lod) halve(&w, &h, &d);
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
static void spire(const TreeLook* t, int H, float R, bool twin) {
    float c = GW_ * 0.5f;
    int leaf = colA(t->leaf, G_NONE), lit = colA(t->leafLit, G_NONE), tip = col(255, 255, 255, G_ALWAYS);
    for (int y = 0; y < H; y++) spireDiamond(c, c, R * powf(1.0f - (float)y / H, 0.85f) + 0.35f, y, leaf);
    if (twin) {
        int h2 = H / 2;
        for (int y = 0; y < h2; y++) spireDiamond(c + 2.5f + y * 0.18f, c + 1.5f, (R * 0.55f) * (1.0f - (float)y / h2) + 0.3f, y, leaf);
        for (int y = 0; y < H / 3; y++) spireDiamond(c - 2.2f - y * 0.15f, c - 1.8f, (R * 0.4f) * (1.0f - (float)y / (H / 3)) + 0.3f, y, leaf);
    }
    litSide(leaf, lit, GW_, GH_, GD_);
    voxSet((int)c, H - 1, (int)c, tip); voxSet((int)c, H - 2, (int)c, tip);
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

static void celestialProps(void) {
    begin(10, 20, 10, 0.15f);                                  // floating crystal shard (hovers + turns, see deco3dBuild)
    {
        int cr = col(170, 130, 255, G_NONE), lit = col(236, 210, 255, G_NONE), dk = col(100, 60, 190, G_NONE), ridge = col(225, 205, 255, G_ALWAYS);
        for (int y = 0; y < 20; y++) {
            float r = y < 7 ? 4.2f * (y + 1) / 8.0f : 4.2f * (1.0f - (y - 7) / 13.0f) + 0.3f;
            spireDiamond(5, 5, r, y, cr);
        }
        litSide(cr, lit, GW_, GH_, GD_);
        for (int y = 0; y < 20; y++) for (int z = 0; z < 10; z++) for (int x = 0; x < 10; x++) {
            int v = voxGet(x, y, z);
            if (v == cr && (!voxGet(x + 1, y, z) || !voxGet(x, y, z + 1))) voxSet(x, y, z, dk);
            if (v && (x == 5 || z == 5) && (!voxGet(x + 1, y, z) || !voxGet(x - 1, y, z) || !voxGet(x, y, z + 1) || !voxGet(x, y, z - 1))) voxSet(x, y, z, ridge);
        }
    }
    finish(M_PROP0);
    begin(10, 23, 10, 0.15f);                                  // star lantern on a post
    {
        int post = col(90, 80, 130, G_NONE), base = col(110, 100, 150, G_NONE), frame = col(60, 50, 100, G_NONE), gold = col(255, 230, 140, G_NONE);
        int glass = colDN(190, 180, 230, 255, 240, 180), star = col(255, 240, 170, G_ALWAYS);
        voxBox(2, 0, 2, 8, 2, 8, base); voxBox(4, 2, 4, 6, 13, 6, post);
        voxBox(2, 13, 2, 8, 14, 8, gold); voxBox(2, 14, 2, 8, 19, 8, frame); voxBox(2, 19, 2, 8, 20, 8, gold);
        for (int y = 15; y < 18; y++) for (int i = 3; i < 7; i++) { voxSet(i, y, 2, glass); voxSet(i, y, 7, glass); voxSet(2, y, i, glass); voxSet(7, y, i, glass); }
        voxBox(4, 20, 4, 6, 23, 6, star); voxBox(3, 21, 4, 7, 22, 6, star); voxBox(4, 21, 3, 6, 22, 7, star);
    }
    finish(M_PROP1);
    begin(16, 10, 14, 0.15f);                                  // meteorite with glowing veins
    {
        int rock = col(54, 46, 78, G_NONE), lt = col(84, 72, 120, G_NONE);
        blob(8, 1.5f, 7, 6.8f, 7.0f, 6.0f, rock, 41, true);
        topCap(rock, lt, GW_, GH_, GD_);
        cracks(col(255, 200, 255, G_ALWAYS), 3, 7);
        voxSet(5, 6, 3, col(255, 255, 220, G_ALWAYS)); voxSet(11, 4, 10, col(255, 255, 220, G_ALWAYS));
    }
    finish(M_PROP2);
}

static void trophyShelf(void);   // V1.7 Hermes idea 7: built every world; main.c assigns what sits where

static void buildModels(int world) {
    MESH.n = 0; nPal = 1;
    const TreeLook* t = &TL[world < 0 || world > 4 ? 0 : world];
    switch (world) {
    case 1:  crimsonProps(); break;
    case 2:  frostProps(); break;
    case 3:  fungalProps(); break;
    case 4:  celestialProps(); break;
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
    case 4:      // crystal spires
        begin(12, 22, 12, 0.37f); spire(t, 22, 3.7f, true); finish(M_TREE_BIG);
        begin(8, 18, 8, 0.33f);   spire(t, 18, 2.4f, false); finish(M_TREE);
        begin(8, 14, 8, 0.26f);   spire(t, 14, 2.3f, false); finish(M_TREE_SMALL);
        break;
    default:     // Haven / Frost pines (Frost's lit color is snow)
        begin(16, 22, 16, 0.37f); pine(t, 22, 16, 4, 1.2f); finish(M_TREE_BIG);
        begin(12, 18, 12, 0.33f); pine(t, 18, 12, 3, 0.9f); finish(M_TREE);
        begin(10, 14, 10, 0.26f); pine(t, 14, 10, 3, 0.8f); finish(M_TREE_SMALL);
        break;
    }
    begin(12, 5, 10, 0.18f); bush(t, world * 13 + 1); finish(M_BUSH);
    begin(8, 34, 8, 0.12f); lamp(); finish(M_LAMP);
    trophyShelf();                                           // V1.7 Hermes idea 7: shelf + trophies
    bakedWorld = world;
}

// ---------------- V1.7 Hermes idea 7: trophy shelf models ----------------

void deco3dSetShelf(const int* kind, const int* idx, int n) {
    shKind = kind; shIdx = idx; shN = n < 0 ? 0 : (n > DECO_SHELF_SLOTS ? DECO_SHELF_SLOTS : n);
}

// The tool trophy: the real pickaxe model, built once and rebuilt when a different tier is placed
static VoxMesh sToolMesh;
static VoxCol  sToolPal[W3_PAL];
static int     sToolTier = -1;
static bool shelfToolModel(int tier) {
    if (tier < 0 || tier >= W3_PICK_TIERS) return false;
    if (!sToolMesh.q) {                                    // one buffer for the session
        sToolMesh.q = (VoxQuad*)malloc(sizeof(VoxQuad) * W3_TOOL_MAX_QUADS);
        sToolMesh.n = 0; sToolMesh.cap = sToolMesh.q ? W3_TOOL_MAX_QUADS : 0;
    }
    if (!sToolMesh.q) return false;                        // out of memory: no tool trophy this session
    if (sToolTier != tier) {                              // a different tool got placed: rebuild
        sToolTier = tier;
        sToolMesh.n = 0;
        if (!wardrobe3dToolMesh(tier, &sToolMesh, sToolPal)) return false;
    }
    return true;
}

static void trophyShelf(void) {
    int stone = col(122, 118, 110, G_NONE), wood = col(110, 74, 42, G_NONE), woodDk = col(78, 52, 30, G_NONE);
    // The plinth every trophy stands on: foot slab, shaft, stone cap (M_SHELF)
    begin(7, 5, 6, 0.16f);
    voxBox(0, 0, 0, 7, 1, 6, woodDk);
    voxBox(2, 1, 1, 5, 4, 5, wood);
    voxBox(1, 4, 0, 6, 5, 6, stone);
    finish(M_SHELF);
    // Five boss statues: a stone base with a crystal spire in that world's ore colour
    // (the same palette the plaza medallion uses, so each reads as "this world")
    static const unsigned char TBOSS_COL[5][3] = {
        { 240, 200, 60 }, { 214, 44, 60 }, { 110, 200, 245 }, { 120, 210, 90 }, { 170, 120, 255 },
    };
    for (int w = 0; w < 5; w++) {
        begin(6, 10, 6, 0.16f);
        voxBox(0, 0, 0, 6, 3, 6, stone);
        int cr = col(TBOSS_COL[w][0], TBOSS_COL[w][1], TBOSS_COL[w][2], G_NONE);
        int bright = colDN(TBOSS_COL[w][0] * 4 / 3 > 255 ? 255 : TBOSS_COL[w][0] * 4 / 3,
                           TBOSS_COL[w][1] * 4 / 3 > 255 ? 255 : TBOSS_COL[w][1] * 4 / 3,
                           TBOSS_COL[w][2] * 4 / 3 > 255 ? 255 : TBOSS_COL[w][2] * 4 / 3,
                           TBOSS_COL[w][0], TBOSS_COL[w][1], TBOSS_COL[w][2]);
        for (int y = 3; y < 10; y++) {                       // tapering diamond spire
            float r = 2.3f * (1.0f - (float)(y - 3) / 7.0f) + 0.5f;
            for (int z = 0; z < 6; z++) for (int x = 0; x < 6; x++)
                if (fabsf(x + 0.5f - 3.0f) + fabsf(z + 0.5f - 3.0f) <= r) voxSet(x, y, z, cr);
        }
        litSide(cr, bright, GW_, GH_, GD_);
        voxSet(3, 9, 3, col(255, 255, 255, G_ALWAYS));       // the tip catches the light
        finish(M_TBOSS0 + w);
    }
    // The world key trophy: a stone base with a chunky golden key standing on it
    begin(6, 8, 6, 0.15f);
    voxBox(0, 0, 0, 6, 2, 6, stone);
    int gold = col(240, 200, 90, G_NONE), goldHi = colDN(255, 230, 140, 200, 150, 60);
    voxBox(2, 3, 2, 4, 7, 4, gold);                           // the shaft
    voxSet(1, 7, 3, gold); voxSet(5, 7, 3, gold);             // the bow (a cross reads as a ring at this size)
    voxSet(3, 7, 1, gold); voxSet(3, 7, 5, gold);
    voxBox(4, 3, 2, 6, 5, 4, gold);                           // the teeth
    litSide(gold, goldHi, GW_, GH_, GD_);
    finish(M_TKEY);
    // The Drip trophy: a wooden plaque with a golden fish extruded on its front face
    begin(8, 5, 4, 0.14f);
    voxBox(0, 0, 0, 8, 5, 4, wood);
    voxBox(1, 1, 2, 7, 4, 3, col(64, 60, 54, G_NONE));        // the recessed panel (back half)
    int fish = col(240, 180, 80, G_NONE);
    for (int y = 1; y < 4; y++) for (int x = 1; x < 7; x++) { // the body: an ellipse on the front face
        float dx = (x - 3.5f) / 2.2f, dy = (y - 2.0f) / 1.2f;
        if (dx * dx + dy * dy <= 1.0f) { voxSet(x, y, 1, fish); voxSet(x, y, 0, fish); }
    }
    voxSet(6, 1, 0, fish); voxSet(7, 2, 0, fish); voxSet(6, 3, 0, fish);   // the tail fin
    voxSet(3, 3, 0, col(40, 40, 44, G_NONE));                 // the eye
    voxSet(4, 4, 0, colDN(150, 200, 250, 60, 130, 220));      // a water droplet above (glows at night)
    finish(M_TDRIP);
}

// ---------------- plaza medallion ----------------
static void medallion(int world) {
    static const uint8_t ore[5][3] = { { 240, 200, 60 }, { 214, 44, 60 }, { 110, 200, 245 }, { 120, 210, 90 }, { 170, 120, 255 } };
    const uint8_t* o = ore[world < 0 || world > 4 ? 0 : world];
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            float dx = x - 31.5f, dy = y - 31.5f, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx);
            uint32_t c = 0;
            if (d < 31.5f) {
                unsigned h = hh(x * 13 + y * 71);
                if (d > 28.5f) c = C(60, 54, 58);                                         // outer ring
                else if (d > 25.5f) c = ((int)((a + 3.1416f) * 10) & 1) ? C(196, 188, 176) : C(150, 144, 136);   // ring of pale stones
                else if (d > 24.5f) c = C(60, 54, 58);
                else c = (h % 5 == 0) ? C(112, 106, 104) : C(128, 122, 118);              // field
                // eight-point star in the world's ore colour
                float k = fabsf(cosf(a * 4)), k2 = fabsf(cosf(a * 4 + 0.785f));
                float r1 = 4 + 19 * powf(k, 6), r2 = 4 + 11 * powf(k2, 6);
                if (d < r1 || d < r2) {
                    bool hi = (d < r1 ? sinf(a * 8) : cosf(a * 8)) > 0;
                    c = d < r1 ? C(o[0] * (hi ? 105 : 80) / 100, o[1] * (hi ? 105 : 80) / 100, o[2] * (hi ? 105 : 80) / 100)
                               : C(220, 214, 200);
                }
                if (d < 4.5f) c = C(60, 54, 58);
                if (d < 3.0f) c = C(o[0], o[1], o[2]);
                if ((h & 7) == 0 && d < 28.5f) c = dim(c, 90);
            }
            A[(64 + y) * DECO_ATLAS + x] = c;
        }
}


static void decoCacheClear(void);
void deco3dBake(int world, uint32_t* pix) {
    A = pix;
    memset(pix, 0, sizeof(uint32_t) * DECO_ATLAS * DECO_ATLAS);
    medallion(world);
    buildModels(world);
    decoCacheClear();
}

// ---------------- placement ----------------
typedef struct { float x, z; int slot; float scale; } Deco;
static const Deco SPOTS[] = {
    { -6.5f, 1.1f, 0, 1.1f }, { -4.3f, 0.9f, 2, 0.9f }, { 5.2f, 1.0f, 1, 1.0f }, { 7.6f, 1.2f, 0, 0.95f },
    { -13.5f, 1.4f, 2, 1.1f }, { 15.5f, 1.6f, 1, 1.0f }, { -11.4f, 4.4f, 0, 1.0f }, { 11.6f, 4.3f, 2, 0.95f },
    { -10.3f, 12.4f, 1, 0.9f }, { -10.3f, 21.9f, 2, 0.9f }, { 10.7f, 11.6f, 0, 0.9f }, { 10.7f, 21.0f, 2, 0.9f },
    { -5.5f, 37.6f, 2, 1.0f }, { 5.0f, 37.8f, 1, 0.95f }, { 18.0f, 11.3f, 0, 1.0f }, { 17.6f, 17.4f, 2, 1.0f },
};
#define NUM_SPOTS_D ((int)(sizeof SPOTS / sizeof SPOTS[0]))
static const float LAMP[8][2] = { { -9.5f, 4 }, { 9.5f, 4 }, { -9.5f, 32 }, { 9.5f, 32 }, { -3, 1.5f }, { 3, 1.5f }, { -9.5f, 18 }, { 9.5f, 12.2f } };

static bool spotUsable(int i) { return !places3dKeepClear(SPOTS[i].x, SPOTS[i].z); }

static void quad(const float o[3], const float U[3], const float V[3], int px, int py, int w, int h, const float col3[3]) {
    float p[4][3], uv[4][2], c[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    float u0 = (px + 0.02f) / DECO_ATLAS, u1 = (px + w - 0.02f) / DECO_ATLAS;
    float v0 = 1.0f - (py + 0.02f) / DECO_ATLAS, v1 = 1.0f - (py + h - 0.02f) / DECO_ATLAS;
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0; uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    for (int k = 0; k < 4; k++) { c[k][0] = col3[0]; c[k][1] = col3[1]; c[k][2] = col3[2]; }
    meshQuadC(TEX_DECO, p, uv, c);
}

// per-frame state
static float EYE[3], LIT[3];
static const VoxCol* PAL;
static bool frameOn;
static int  forceLod = -1;          // static bake: every model at this detail level (-1 = by distance)
void deco3dForceLod(int lv) { forceLod = lv; }

void deco3dBegin(const C3State* s, const float eye[3]) {
    EYE[0] = eye[0]; EYE[1] = eye[1]; EYE[2] = eye[2];
    LIT[0] = s->outside[0]; LIT[1] = s->outside[1]; LIT[2] = s->outside[2];
    PAL = s->night ? palNight : palDay;
    frameOn = bakedWorld >= 0;
    voxFrame(eye);
}

// Placed models that never move are kept in world space (perf, V1.3.1): the first time a model is
// placed at a spot its 3 detail levels are transformed once, after that it's only drawn
#define DC_MAX 128
typedef struct { int model; float x, y, z, scale, yaw; int q[3], n[3]; } DInst;
static DInst  dinst[DC_MAX];
static int    nDinst;
static VoxWQ* dq;
static int    dqN, dqCap;
static void decoCacheClear(void) { nDinst = 0; dqN = 0; }
static const DInst* decoCached(int model, float x, float y, float z, float scale, float yaw) {
    for (int i = 0; i < nDinst; i++) {
        const DInst* d = &dinst[i];
        if (d->model == model && d->x == x && d->z == z && d->y == y && d->scale == scale && d->yaw == yaw) return d;
    }
    if (nDinst >= DC_MAX) return NULL;
    const Model* m = &MOD[model];
    int need = m->n[0] + m->n[1] + m->n[2];
    if (dqN + need > dqCap) {
        int cap = dqCap ? dqCap : 8192;
        while (cap < dqN + need) cap *= 2;
        VoxWQ* nq = (VoxWQ*)realloc(dq, sizeof(VoxWQ) * cap);
        if (!nq) return NULL;
        dq = nq; dqCap = cap;
    }
    DInst* d = &dinst[nDinst++];
    d->model = model; d->x = x; d->y = y; d->z = z; d->scale = scale; d->yaw = yaw;
    VoxXf xf; voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z); voxXfRotY(&xf, yaw); voxXfScale(&xf, scale);
    for (int lv = 0; lv < 3; lv++) {
        d->q[lv] = dqN;
        d->n[lv] = voxBakeWorld(&MESH, m->q[lv], m->q[lv] + m->n[lv], &xf, dq + dqN);
        dqN += d->n[lv];
    }
    return d;
}
static void decoPlace(int model, float x, float y, float z, float scale, float yaw, bool still);
void deco3dPlace(int model, float x, float y, float z, float scale, float yaw) { decoPlace(model, x, y, z, scale, yaw, true); }
static void decoPlace(int model, float x, float y, float z, float scale, float yaw, bool still) {
    if (!frameOn || model < 0 || model >= NUM_MODELS) return;
    const Model* m = &MOD[model];
    float r = m->half * scale, h = m->height * scale;
    int vis = meshBoxView(x - r, y - 0.1f, z - r, x + r, y + h, z + r);
    if (!vis) return;
    float dx = x - EYE[0], dz = z - EYE[2], d2 = dx * dx + dz * dz;
    float lod = DECO_LOD_DIST * (0.6f + 0.4f * scale * m->height / 2.4f);   // big trees keep detail a little further
    if (c3Detail == C3_DETAIL_MED) lod *= 0.6f;            // Settings > Graphics detail: simpler models sooner
    else if (c3Detail == C3_DETAIL_LOW) lod *= 0.3f;
    int lv = d2 > 4.0f * lod * lod ? 2 : d2 > lod * lod ? 1 : 0;
    if (forceLod >= 0) lv = forceLod;
    if (c3Detail == C3_DETAIL_LOW && lv == 0) lv = 1;      // Low: never the full-resolution copy
    voxSetBatch(TEX_VOXW);
    if (vis == 1) meshViewSkip(true);
    while (lv > 0 && m->n[lv] < 8) lv--;                   // thin models lose everything at quarter size: keep the half one
    const DInst* ci = still ? decoCached(model, x, y, z, scale, yaw) : NULL;
    if (ci) voxDrawWorld(dq + ci->q[lv], ci->n[lv], PAL, LIT);
    else {
        VoxXf xf; voxXfIdent(&xf);
        voxXfTrans(&xf, x, y, z); voxXfRotY(&xf, yaw); voxXfScale(&xf, scale);
        voxDraw(&MESH, m->q[lv], m->q[lv] + m->n[lv], &xf, PAL, LIT);
    }
    if (vis == 1) meshViewSkip(false);
    voxSetBatch(TEX_MISC);
}

void deco3dBuild(const C3State* s, const float eye[3]) { deco3dBuildPart(s, eye, 0); }
void deco3dBuildPart(const C3State* s, const float eye[3], int part) {
    bool stat = part != 2, dyn = part != 1;
    // the medallion in the middle of the plaza (a painted ground decal)
    if (stat) {
        float lit[3] = { s->outside[0], s->outside[1], s->outside[2] };
        float o[3] = { -3.0f, 0.035f, 15.0f }, U[3] = { 6.0f, 0, 0 }, V[3] = { 0, 0, 6.0f };
        quad(o, U, V, 0, 64, 64, 64, lit);
    }
    deco3dBegin(s, eye);
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        const Deco* d = &SPOTS[i];
        if (!spotUsable(i)) continue;
        float yaw = (float)(hh(i * 31 + 5) % 628) / 100.0f, y = 0.0f;
        bool moves = s->cave == 4 && d->slot == 0;
        if (moves ? !dyn : !stat) { if (!(dyn && s->cave == 1 && d->slot == 1)) continue; goto embers; }
        if (moves) {                 // the shard hovers and slowly turns
            y = 0.45f + 0.15f * sinf(s->frame * 0.05f + i);
            yaw += s->frame * 0.012f;
        }
        decoPlace(M_PROP0 + d->slot, d->x, y, d->z, d->scale, yaw, !moves);
    embers:
        if (dyn && s->cave == 1 && d->slot == 1 && frameOn) {      // embers rising off the brazier
            for (int k = 0; k < 3; k++) {
                int t = (s->frame + k * 23 + i * 7) % 70;
                float c[3] = { d->x + 0.25f * sinf(t * 0.11f + k * 2.1f), 1.6f * d->scale + t * 0.022f, d->z + 0.25f * cosf(t * 0.09f + k) };
                float f = 1.0f - t / 70.0f, rgb[3] = { 1.1f, 0.45f + 0.4f * f, 0.12f };
                if (meshBoxView(c[0] - 0.1f, c[1] - 0.1f, c[2] - 0.1f, c[0] + 0.1f, c[1] + 0.1f, c[2] + 0.1f)) voxGlowCube(c, 0.035f * (0.4f + f), rgb);
            }
        }
    }
    // voxel lamp posts (the glass lights up at night)
    if (stat) for (int i = 0; i < 8; i++) deco3dPlace(M_LAMP, LAMP[i][0], 0, LAMP[i][1], 1.0f, i * 1.5708f);

    // ---- V1.7 Hermes idea 7: the trophy shelf along the Hall of Fame's front ----
    // Eight fixed slots on open ground in front of FAC_TROPHY; plinths are cached like
    // props (decoPlace still=true), so assigning a trophy never costs a re-mesh.
    if (shKind) {
        for (int i = 0; i < shN && i < DECO_SHELF_SLOTS; i++) {
            float px = 5.0f + i * 1.25f, pz = 36.0f;
            decoPlace(M_SHELF, px, 0.0f, pz, 1.0f, 0.0f, true);          // the plinth (cached)
            int k = shKind[i];
            if (k == TROPHY_NONE) continue;
            float ty = MOD[M_SHELF].height - 0.08f;                      // trophy feet, sunk into the cap
            int idx = shIdx ? shIdx[i] : -1;
            if (k == TROPHY_BOSS && idx >= 0)
                decoPlace(M_TBOSS0 + idx, px, ty, pz, 1.0f, 0.0f, true);   // out-of-range idx falls through the NUM_MODELS guard
            else if (k == TROPHY_KEY && idx >= 0)
                decoPlace(M_TKEY, px, ty, pz, 1.0f, 0.0f, true);
            else if (k == TROPHY_DRIP && idx >= 0)
                decoPlace(M_TDRIP, px, ty, pz - 0.25f, 1.0f, 0.0f, true);  // plaque pushed forward: the fish faces the plaza
            else if (k == TROPHY_TOOL && shelfToolModel(idx)) {           // the real pickaxe model, hanging on its handle
                VoxXf xf;
                voxXfIdent(&xf);
                voxXfTrans(&xf, px, ty + 0.30f, pz - 0.30f);
                voxXfRotY(&xf, (float)M_PI * 0.5f);                      // its icon side turns to face the plaza (-z)
                voxXfRotZ(&xf, -(float)M_PI * 0.5f);                     // head / bit up
                voxXfScale(&xf, 0.8f);
                float light[3];
                c3pLight(px, ty + 0.4f, pz - 0.3f, 1.0f, light);
                voxSetBatch(TEX_VOXW);
                voxDraw(&sToolMesh, 0, sToolMesh.n, &xf, sToolPal, light);
                voxSetBatch(TEX_MISC);
            }
        }
    }
}

bool deco3dSolid(int world, float x, float z) {
    (void)world;
    for (int i = 0; i < NUM_SPOTS_D; i++) {
        float r = 0.5f * SPOTS[i].scale, dx = x - SPOTS[i].x, dz = z - SPOTS[i].z;
        if (dx * dx + dz * dz < r * r && spotUsable(i)) return true;
    }
    for (int i = 0; i < 8; i++) {
        float dx = x - LAMP[i][0], dz = z - LAMP[i][1];
        if (dx * dx + dz * dz < 0.25f * 0.25f) return true;
    }
    return false;
}
#ifdef DECO_STATS
#include <stdio.h>
void deco3dStats(void) { for (int k = 0; k < NUM_MODELS; k++) printf("  model %d: %d / %d / %d quads\n", k, MOD[k].n[0], MOD[k].n[1], MOD[k].n[2]); printf("  total %d, pal %d\n", MESH.n, nPal); }
#endif
