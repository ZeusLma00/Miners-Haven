// The Shop rooms' building kit. See shopkit3d.h.
#include "shopkit3d.h"
#include "mesh3d.h"
#include "shops3d.h"
#include "vox3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define X0 (-SHOP_HX)
#define X1 SHOP_HX
#define Z0 SHOP_Z0
#define Z1 SHOP_Z1
#define H  SHOP_H

static SkLight lightAt;
static int   nQuads;
#define MAX_SHADE 24
static float shadeR[MAX_SHADE][5];     // skShade: where props stand on the floor
static int   nShade;
static int   item, sliceFrom, sliceQuads, sliceNext;       // skSlice
static bool  off;                      // what's being built belongs to another slice
void skSlice(int from, int quads) { item = 0; sliceFrom = from; sliceQuads = nQuads + quads; sliceNext = 0; nShade = 0; off = false; }
bool skNext(void) {
    off = item < sliceFrom || nQuads >= sliceQuads;
    if (off && item >= sliceFrom && !sliceNext) sliceNext = item;
    item++;
    return !off;
}
int skSliceEnd(void) { return sliceNext; }
static float cl01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// ===================================================================
//  Inks
// ===================================================================
typedef struct { float lo[3], hi[3]; unsigned char tile; bool rot, glow; } Ink;
#define MAX_INK 48
static Ink inks[MAX_INK];
static int nInk;
static void rgbOf(int c, float out[3]) { out[0] = (c >> 16) / 255.0f; out[1] = (c >> 8 & 255) / 255.0f; out[2] = (c & 255) / 255.0f; }
static void inkSet(Ink* k, int lo, int hi, int tile) {
    float a[3];
    rgbOf(lo, k->lo); rgbOf(hi, k->hi);
    k->tile = tile & 63; k->rot = (tile & SK_ROT) != 0; k->glow = (tile & SK_GLOWS) != 0;
    skTileAvg(k->tile, a);
    for (int i = 0; i < 3; i++) { k->lo[i] /= a[i]; k->hi[i] /= a[i]; }      // a gray tile keeps the ink's color on average
}
int skInk(int lo, int hi, int tile) {
    if (off) return 1;
    if (nInk >= MAX_INK) return MAX_INK - 1;
    inkSet(&inks[nInk], lo, hi, tile);
    return nInk++;
}
int skTint(int rgb, int tile) {
    if (off) return 1;
    int o[2] = { 0, 0 };
    for (int s = 16; s >= 0; s -= 8) {
        int v = rgb >> s & 255, a = v * 78 / 100, b = v * 112 / 100;
        o[0] |= a << s; o[1] |= (b > 255 ? 255 : b) << s;
    }
    return skInk(o[0], o[1], tile);
}

// ===================================================================
//  Quads into the room's layer
// ===================================================================
// What nobody can ever see from inside the room (the camera stays off the walls, over the floor)
static bool unseen(const float c[3], const float n[3]) {
    if (n[1] < -0.9f && c[1] < 0.5f) return true;                   // undersides near the floor
    if (n[1] > 0.9f && c[1] > H - 0.2f) return true;
    if (n[0] < -0.9f && c[0] < X0 + 0.5f) return true;              // backs against a wall (nobody gets within half a unit of
    if (n[0] > 0.9f && c[0] > X1 - 0.5f) return true;               // the side walls: places3d.c shopSolid, shopCamSolid)
    if (n[2] < -0.9f && c[2] < Z0 + 0.5f) return true;
    if (n[2] > 0.9f && c[2] > Z1 - 0.25f) return true;
    return false;
}
// uv in the atlas (texels from the top left), pulled in a hair so a corner never reads the next tile
static void uvOf(float x, float y, float cx, float cy, float out[2]) {
    x += x < cx ? 0.03f : -0.03f; y += y < cy ? 0.03f : -0.03f;
    out[0] = x / SK_TEX; out[1] = 1.0f - y / SK_TEX;
}
static void emit(const float p[4][3], const float txy[4][2], const float n[3], const float rgb[4][3], bool glow) {
    float c[3] = { 0, 0, 0 }, uv[4][2], col[4][3], tx = 0, ty = 0;
    for (int i = 0; i < 4; i++) { for (int a = 0; a < 3; a++) c[a] += p[i][a] * 0.25f; tx += txy[i][0] * 0.25f; ty += txy[i][1] * 0.25f; }
    if (unseen(c, n)) return;
    for (int i = 0; i < 4; i++) {
        uvOf(txy[i][0], txy[i][1], tx, ty, uv[i]);
        float l[3] = { 1.1f, 1.1f, 1.1f };
        if (!glow) lightAt(p[i], n, l);
        for (int a = 0; a < 3; a++) col[i][a] = rgb[i][a] * l[a];
    }
    meshQuadSeen(TEX_SHOP, p, uv, col);
    nQuads++;
}

// ===================================================================
//  Props
// ===================================================================
#define MAX_Q 5000
static VoxQuad* tmp;
static int   gw, gh, gd;
static float tiltX, tiltZ;

bool skOpen(int world, SkLight light) {
    static int painted = -1;
    if (painted != world) { skTilesPaint(world); painted = world; }
    lightAt = light; nQuads = 0;
    skSlice(0, 1 << 24);
    if (!tmp) tmp = (VoxQuad*)malloc(sizeof(VoxQuad) * MAX_Q);
    return tmp != NULL;
}
void skClose(void) { free(tmp); tmp = NULL; }
int  skQuads(void) { return nQuads; }

void skBegin(int w, int h, int d) {
    if (!skNext()) return;
    gw = w > VOX_MAX ? VOX_MAX : w; gh = h > VOX_MAX ? VOX_MAX : h; gd = d > VOX_MAX ? VOX_MAX : d;
    voxBegin(gw, gh, gd);
    nInk = 1; tiltX = tiltZ = 0;
}
void skBox(int x0, int y0, int z0, int x1, int y1, int z1, int ink) { if (!off) voxBox(x0, y0, z0, x1, y1, z1, ink); }
// Big round shapes are cut from 2-voxel blocks: a quarter of the faces, just as round from where you stand
static float blk(int i, bool big) { return big ? (float)((i & ~1) + 1) : i + 0.5f; }
static void tube(int axis, float cu, float cv, float r0, float r1, int a0, int a1, int ink) {
    if (off) return;
    for (int a = a0; a < a1; a++) {
        float r = a1 - a0 > 1 ? r0 + (r1 - r0) * (a - a0) / (a1 - a0 - 1) : r0;
        for (int v = (int)floorf(cv - r) - 1; v <= cv + r + 1; v++) for (int u = (int)floorf(cu - r) - 1; u <= cu + r + 1; u++) {
            float du = blk(u, r > 5.2f) - cu, dv = blk(v, r > 5.2f) - cv;
            if (du * du + dv * dv > r * r) continue;
            if (axis == 1) voxSet(u, a, v, ink); else if (axis == 0) voxSet(a, u, v, ink); else voxSet(u, v, a, ink);
        }
    }
}
void skTubeY(float cx, float cz, float r0, float r1, int y0, int y1, int ink) { tube(1, cx, cz, r0, r1, y0, y1, ink); }
void skTubeX(float cy, float cz, float r0, float r1, int x0, int x1, int ink) { tube(0, cy, cz, r0, r1, x0, x1, ink); }
void skTubeZ(float cx, float cy, float r0, float r1, int z0, int z1, int ink) { tube(2, cx, cy, r0, r1, z0, z1, ink); }
void skBall(float cx, float cy, float cz, float rx, float ry, float rz, int ink) {
    if (off) return;
    bool bx = rx > 4.4f, by = ry > 3.4f && bx, bz = rz > 4.4f;
    for (int y = (int)floorf(cy - ry) - 1; y <= cy + ry + 1; y++) for (int z = (int)floorf(cz - rz) - 1; z <= cz + rz + 1; z++) for (int x = (int)floorf(cx - rx) - 1; x <= cx + rx + 1; x++) {
        float dx = (blk(x, bx) - cx) / rx, dy = (blk(y, by) - cy) / ry, dz = (blk(z, bz) - cz) / rz;
        if (dx * dx + dy * dy + dz * dz <= 1) voxSet(x, y, z, ink);
    }
}
void skLine(float x0, float y0, float z0, float x1, float y1, float z1, float r, int ink) {
    if (off) return;
    float len = fmaxf(fabsf(x1 - x0), fmaxf(fabsf(y1 - y0), fabsf(z1 - z0)));
    int n = (int)(len * 1.5f) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n, x = x0 + (x1 - x0) * t, y = y0 + (y1 - y0) * t, z = z0 + (z1 - z0) * t;
        if (r <= 0.6f) voxSet((int)floorf(x), (int)floorf(y), (int)floorf(z), ink);
        else skBall(x, y, z, r, r, r, ink);
    }
}
static unsigned hsh(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
void skSwap(int from, int to, int percent, int seed) {
    if (off) return;
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++)
        if (voxGet(x, y, z) == from && (int)(hsh((unsigned)(x * 7919 + y * 104729 + z * 1299709 + seed * 15485863)) % 100) < percent) voxSet(x, y, z, to);
}
void skTilt(float rx, float rz) { tiltX = rx; tiltZ = rz; }

// How open a corner is: darker the more of the 4 voxels in front of it are filled
static float nook(const VoxQuad* q, const float c[3]) {
    static const float K[5] = { 1.0f, 0.84f, 0.70f, 0.60f, 0.55f };
    int a = q->dir >> 1, u = (a + 1) % 3, v = (a + 2) % 3, n = 0, at[3];
    at[a] = (int)c[a] - (q->dir & 1);
    for (int i = -1; i <= 0; i++) for (int j = -1; j <= 0; j++) {
        at[u] = (int)c[u] + i; at[v] = (int)c[v] + j;
        n += voxGet(at[0], at[1], at[2]) != 0;
    }
    return K[n];
}
void skPutAt(float x, float y, float z, float yaw, float scale, float ox, float oy, float oz) {
    static const float NRM[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    if (!tmp || off) return;
    VoxMesh m = { tmp, 0, MAX_Q };
    voxMeshCell(16, NULL);                                 // no face crosses the edge of its tile
    voxMesh(&m, 0, 0, 0, 1);
    voxMeshCell(0, NULL);
    VoxXf xf;
    voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z);
    voxXfRotY(&xf, yaw);
    if (tiltX != 0) voxXfRotX(&xf, tiltX);
    if (tiltZ != 0) voxXfRotZ(&xf, tiltZ);
    float n[6][3];
    for (int d = 0; d < 6; d++) for (int i = 0; i < 3; i++) n[d][i] = xf.m[i * 3] * NRM[d][0] + xf.m[i * 3 + 1] * NRM[d][1] + xf.m[i * 3 + 2] * NRM[d][2];
    voxXfScale(&xf, SK_V * scale);
    voxXfTrans(&xf, -ox, -oy, -oz);
    bool foot = y < 0.02f && y > -0.02f;                   // stands on the floor: dark at the bottom
    for (int i = 0; i < m.n; i++) {
        const VoxQuad* q = &m.q[i];
        const Ink* k = &inks[q->col < nInk ? q->col : 1];
        int a = q->dir >> 1;
        float c[4][3], p[4][3], t[4][2], rgb[4][3];
        voxCorners(q, c);
        float base[3];                                      // the tile's cell this face lies in
        for (int e = 0; e < 3; e++) base[e] = floorf((c[0][e] + c[2][e]) * 0.5f / 16) * 16;
        for (int e = 0; e < 4; e++) {
            voxXfApply(&xf, c[e], p[e]);
            float u = (a == 0 ? c[e][2] - base[2] : c[e][0] - base[0]) * 2, v = (a == 1 ? c[e][2] - base[2] : 16 - (c[e][1] - base[1])) * 2;
            t[e][0] = (k->tile & 7) * 32 + (k->rot ? v : u); t[e][1] = (k->tile >> 3) * 32 + (k->rot ? u : v);
            float g = gh > 1 ? c[e][1] / gh : 1, s = k->glow ? 1 : nook(q, c[e]);
            if (foot && c[e][1] < 1 && !k->glow) s *= 0.72f;
            for (int b = 0; b < 3; b++) rgb[e][b] = (k->lo[b] + (k->hi[b] - k->lo[b]) * g) * s;
        }
        emit(p, t, n[q->dir], rgb, k->glow);
    }
}
void skPut(float x, float y, float z, float yaw, float scale) { skPutAt(x, y, z, yaw, scale, gw * 0.5f, 0, gd * 0.5f); }

// ===================================================================
//  The shell
// ===================================================================
void skShade(float x0, float z0, float x1, float z1, float reach) {
    if (nShade >= MAX_SHADE) return;
    float* r = shadeR[nShade++];
    r[0] = x0; r[1] = z0; r[2] = x1; r[3] = z1; r[4] = reach;
}
static float edge(float d, float reach, float dark) { return d >= reach ? 1 : dark + (1 - dark) * cl01(d / reach); }
static float openAt(float x, float y, float z, const float n[3]) {       // corners of the room are darker
    float s = 1;
    if (fabsf(n[0]) < 0.5f) s *= edge(x - X0, 0.7f, 0.74f) * edge(X1 - x, 0.7f, 0.74f);
    if (fabsf(n[2]) < 0.5f) s *= edge(z - Z0, 0.7f, 0.74f) * edge(Z1 - z, 0.7f, 0.74f);
    if (fabsf(n[1]) < 0.5f) s *= edge(y, 0.6f, 0.70f) * edge(H - y, 0.7f, 0.72f);
    if (n[1] > 0.5f && y < 0.1f)
        for (int i = 0; i < nShade; i++) {
            const float* r = shadeR[i];
            float dx = x < r[0] ? r[0] - x : x > r[2] ? x - r[2] : 0, dz = z < r[1] ? r[1] - z : z > r[3] ? z - r[3] : 0;
            s *= edge(sqrtf(dx * dx + dz * dz), r[4], 0.55f);
        }
    return s;
}
// A flat stretch of a tile: o = top left, U / V = along its right and down edges (units), n = facing.
// Cut into whole and part tiles, `sub` faces to a tile's side; ink runs lo (bottom of V) .. hi (top).
static void sheet(const Ink* k, const float o[3], const float U[3], const float V[3], const float n[3], float size, int sub, bool corners) {
    float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]), st = size / sub;
    int nu = (int)ceilf(lu / st - 0.001f), nv = (int)ceilf(lv / st - 0.001f);
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        float u[2] = { i * st, fminf((i + 1) * st, lu) }, v[2] = { j * st, fminf((j + 1) * st, lv) }, p[4][3], t[4][2], rgb[4][3];
        int cu = i / sub, cv = j / sub;
        for (int e = 0; e < 4; e++) {
            float uu = u[e == 1 || e == 2], vv = v[e >= 2];
            for (int a = 0; a < 3; a++) p[e][a] = o[a] + U[a] * uu / lu + V[a] * vv / lv;
            float tu = (uu / size - cu) * 32, tv = (vv / size - cv) * 32;
            t[e][0] = (k->tile & 7) * 32 + (k->rot ? tv : tu); t[e][1] = (k->tile >> 3) * 32 + (k->rot ? tu : tv);
            float g = 1 - vv / lv, s = corners && !k->glow ? openAt(p[e][0], p[e][1], p[e][2], n) : 1;
            for (int b = 0; b < 3; b++) rgb[e][b] = (k->lo[b] + (k->hi[b] - k->lo[b]) * g) * s;
        }
        emit(p, t, n, rgb, k->glow);
    }
}
// A wall's own frame: point u along it, y up, d out from it
static void wallAt(int side, float u, float y, float d, float p[3]) {
    p[1] = y;
    if (side == SK_BACK)       { p[0] = u; p[2] = Z0 + d; }
    else if (side == SK_FRONT) { p[0] = u; p[2] = Z1 - d; }
    else if (side == SK_WEST)  { p[0] = X0 + d; p[2] = u; }
    else                       { p[0] = X1 - d; p[2] = u; }
}
static const float WALLN[4][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 }, { -1, 0, 0 } };
static bool flips(int side) { return side == SK_FRONT || side == SK_WEST; }   // seen from inside, u runs right to left there
void skWall(int side, float u0, float u1, float y0, float y1, float out, int tile, int lo, int hi, float size) {
    if (!skNext()) return;
    Ink k; inkSet(&k, lo, hi, tile);
    float o[3], r[3], d[3], U[3], V[3];
    if (flips(side)) { float s = u0; u0 = u1; u1 = s; }
    wallAt(side, u0, y1, out, o); wallAt(side, u1, y1, out, r); wallAt(side, u0, y0, out, d);
    for (int a = 0; a < 3; a++) { U[a] = r[a] - o[a]; V[a] = d[a] - o[a]; }
    sheet(&k, o, U, V, WALLN[side], size, 1, true);
}
void skFloor(float x0, float z0, float x1, float z1, float y, int tile, int rgb, float size) {
    if (!skNext()) return;
    static const float N[3] = { 0, 1, 0 };
    Ink k; inkSet(&k, rgb, rgb, tile);
    float o[3] = { x0, y, z0 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z1 - z0 };
    sheet(&k, o, U, V, N, size, size > 0.7f ? 2 : 1, true);
}
void skCeil(float x0, float z0, float x1, float z1, float y, int tile, int rgb, float size) {
    if (!skNext()) return;
    static const float N[3] = { 0, -1, 0 };
    Ink k; inkSet(&k, rgb, rgb, tile);
    float o[3] = { x0, y, z1 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z0 - z1 };
    sheet(&k, o, U, V, N, size, 1, true);
}
void skBeam(float x0, float y0, float z0, float x1, float y1, float z1, int tile, int lo, int hi, float size) {
    if (!skNext()) return;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    // per face: corner, right edge, down edge, normal
    const float o[6][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 } };
    const float U[6][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 }, { sx, 0, 0 } };
    const float V[6][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz }, { 0, 0, -sz } };
    const float N[6][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 } };
    bool brick = (tile & 63) == SK_BRICK || (tile & 63) == SK_BLOCK || (tile & 63) == SK_COBBLE || (tile & 63) == SK_SLAB || (tile & 63) == SK_DRAWER || (tile & 63) == SK_BOOKS;
    for (int i = 0; i < 6; i++) {
        float w = fabsf(U[i][0]) + fabsf(U[i][2]), h = fabsf(V[i][1]) + fabsf(V[i][2]);
        int l = i == 5 ? lo : i == 4 ? hi : lo, t = i == 4 ? hi : i == 5 ? lo : hi;
        Ink k; inkSet(&k, l, t, tile);
        if (!brick && h > w) k.rot = !k.rot;                // grain along the beam
        sheet(&k, o[i], U[i], V[i], N[i], size, 1, false);
    }
}
void skPic(int pic, const float o[3], const float U[3], const float V[3], float bright) {
    if (!skNext()) return;
    int x, y, w, h;
    skPicRect(pic, &x, &y, &w, &h);
    float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
    float n[3] = { V[1] * U[2] - V[2] * U[1], V[2] * U[0] - V[0] * U[2], V[0] * U[1] - V[1] * U[0] }, ln = lu * lv;
    for (int a = 0; a < 3; a++) n[a] /= ln;
    int nu = (int)ceilf(lu / 0.8f), nv = (int)ceilf(lv / 0.8f);
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        float p[4][3], t[4][2], rgb[4][3];
        for (int e = 0; e < 4; e++) {
            float u = (float)(i + (e == 1 || e == 2)) / nu, v = (float)(j + (e >= 2)) / nv;
            for (int a = 0; a < 3; a++) { p[e][a] = o[a] + U[a] * u + V[a] * v; rgb[e][a] = bright > 0 ? bright : 1.0f; }
            t[e][0] = x + w * u; t[e][1] = y + h * v;
        }
        emit(p, t, n, rgb, bright > 0);
    }
}
void skWallPic(int pic, int side, float u, float y, float w, float h, float out) {
    float o[3], r[3], d[3], U[3], V[3], s = flips(side) ? -1 : 1;
    wallAt(side, u - s * w * 0.5f, y + h * 0.5f, out, o); wallAt(side, u + s * w * 0.5f, y + h * 0.5f, out, r); wallAt(side, u - s * w * 0.5f, y - h * 0.5f, out, d);
    for (int a = 0; a < 3; a++) { U[a] = r[a] - o[a]; V[a] = d[a] - o[a]; }
    skPic(pic, o, U, V, 0);
}
void skRug(int pic, float x0, float z0, float x1, float z1) {
    float o[3] = { x0, 0.012f, z0 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z1 - z0 };
    skPic(pic, o, U, V, 0);
}
