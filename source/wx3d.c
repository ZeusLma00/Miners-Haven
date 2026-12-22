// Voxel props for the town's weather events: see wx3d.h.
#include "wx3d.h"
#include "mesh3d.h"
#include "vox3d.h"
#include "riverside.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265f
#endif

// ===================================================================
//  Building: one event's models at a time, three detail levels each
// ===================================================================
#define WM_MAX  6               // models per event
#define WQ_MAX  3600
typedef struct { int q[3], n[3]; float half, height; } WModel;
static VoxQuad wPool[WQ_MAX];
static VoxMesh wMesh = { wPool, 0, WQ_MAX };
static WModel  wMod[WM_MAX];
static VoxCol  wPal[64];
static int     nWPal, nWMod, wBuilt;    // wBuilt = the event whose models are in memory
static int     gw, gh, gd;
static float   gs;

static unsigned wh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static float wf(unsigned n) { return (wh(n) & 0xffff) / 65535.0f; }
static int col(int r, int g, int b, int glow) {
    if (nWPal >= 64) return 1;
    wPal[nWPal].r = (unsigned char)r; wPal[nWPal].g = (unsigned char)g; wPal[nWPal].b = (unsigned char)b; wPal[nWPal].glow = (unsigned char)glow;
    return nWPal++;
}
static void begin(int w, int h, int d, float vs) { gw = w; gh = h; gd = d; gs = vs; voxBegin(w, h, d); }
static void finish(void) {
    if (nWMod >= WM_MAX) return;
    WModel* m = &wMod[nWMod++];
    m->half = 0.5f * sqrtf((float)(gw * gw + gd * gd)) * gs; m->height = gh * gs;
    float ox = -gw * gs * 0.5f, oz = -gd * gs * 0.5f;
    int w = gw, h = gh, d = gd;
    for (int lod = 0; lod < 3; lod++) {
        if (lod) voxHalve(&w, &h, &d);
        m->q[lod] = wMesh.n;
        m->n[lod] = voxMesh(&wMesh, ox, 0, oz, gs * (1 << lod));
    }
}
static void ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = 0; y < gh; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float a = (x + 0.5f - cx) / rx, b = (y + 0.5f - cy) / ry, e = (z + 0.5f - cz) / rz;
        if (a * a + b * b + e * e <= 1.0f) voxSet(x, y, z, c);
    }
}

// ---- Ember Storm: a cinder mound, split by lava, with a molten pool on top; and one tongue of flame ----
static void emberModels(void) {
    int rock = col(74, 54, 56, 0), rockHi = col(104, 78, 74, 0), rockDk = col(48, 34, 38, 0), ash = col(136, 118, 112, 0);
    int lava = col(255, 104, 26, 1), hot = col(255, 206, 84, 1), dim = col(196, 52, 22, 1);
    begin(20, 11, 20, 1 / 17.0f);
    for (int z = 0; z < 20; z++) for (int x = 0; x < 20; x++) {
        float dx = x - 9.5f, dz = z - 9.5f, a = atan2f(dz, dx), d = sqrtf(dx * dx + dz * dz);
        float R = 8.7f + 1.0f * sinf(a * 3 + 0.7f) + 0.7f * sinf(a * 7 + 2);
        if (d > R) continue;
        float t = 1 - d / R;
        int h = 1 + (int)(8.4f * (t > 0.52f ? 0.52f : t) / 0.52f * (0.82f + 0.18f * sinf(a * 5)) + wf((unsigned)(x / 3 * 31 + z / 3 * 57)) * 1.4f);
        bool pool = d < 3.2f;
        if (pool) h = 7;
        float crack = fabsf(sinf(a * 2.5f + d * 0.46f));               // five seams running down from the pool
        for (int y = 0; y < h; y++) {
            int c = y < 1 ? rockDk : y == h - 1 && y > 4 ? rockHi : rock;
            if (pool && y == h - 1) c = d < 1.8f ? hot : lava;
            else if (crack < 0.17f && y >= h - 1 && y > 0) c = d < 6 ? lava : dim;
            else if (y == h - 1 && wh((unsigned)(x / 2 * 91 + z / 2 * 13)) % 9 == 0) c = ash;
            voxSet(x, y, z, c);
        }
    }
    for (int i = 0; i < 5; i++) {                                      // jagged teeth round the pool
        float a = i * 1.2566f + 0.4f;
        int x = (int)(9.0f + cosf(a) * 4.6f), z = (int)(9.0f + sinf(a) * 4.6f), h = 8 + (int)(wh((unsigned)i * 7 + 1) % 3);
        voxBox(x, 3, z, x + 2, h, z + 2, i & 1 ? rockHi : rock);
        voxSet(x, h, z, rockDk);
    }
    finish();
    begin(9, 18, 9, 1 / 24.0f);                                        // a flame: red skin, orange body, yellow heart
    for (int y = 0; y < 18; y++) {
        float t = y / 17.0f, r = (t < 0.25f ? 2.6f + t * 5.6f : 4.0f * (1 - (t - 0.25f) / 0.75f)) + 0.35f;
        float cx = 4.5f + 0.9f * sinf(t * 5.0f), cz = 4.5f + 0.7f * cosf(t * 4.0f);
        for (int z = 0; z < 9; z++) for (int x = 0; x < 9; x++) {
            float d = sqrtf((x + 0.5f - cx) * (x + 0.5f - cx) + (z + 0.5f - cz) * (z + 0.5f - cz));
            if (d > r) continue;
            voxSet(x, y, z, y < 5 ? hot : t > 0.72f || d > r - 0.7f ? (y < 9 ? lava : dim) : lava);
        }
    }
    voxSet(6, 13, 3, lava); voxSet(2, 11, 6, lava);                    // sparks coming off
    finish();
}

// ---- Aurora Night: ice crystals; the last three palette slots are the glowing tips (recolored every frame) ----
#define AUR_GLOW 3
static int aurCol0;
static void auroraModels(void) {
    int snow = col(238, 246, 255, 0), snowDk = col(196, 214, 238, 0);
    int ice = col(142, 196, 236, 0), iceHi = col(206, 236, 252, 0), iceDk = col(96, 146, 206, 0);
    aurCol0 = nWPal;
    for (int i = 0; i < AUR_GLOW; i++) col(160, 255, 210, 1);
    begin(22, 25, 22, 1 / 17.5f);
    ell(11, 0, 11, 9.5f, 3.1f, 9, snowDk);                             // a drift of snow...
    ell(10.3f, 0.6f, 10.3f, 8, 3.2f, 7.3f, snow);
    static const struct { float x, z, lx, lz, r; int h; } K[7] = {     // ...and the crystals leaning out of it
        { 11, 11, 0.02f, 0.03f, 2.6f, 25 }, { 6.6f, 8.8f, -0.20f, -0.10f, 2.0f, 17 }, { 15.4f, 9.5f, 0.22f, -0.08f, 2.1f, 19 },
        { 9.5f, 15.4f, -0.06f, 0.24f, 1.8f, 15 }, { 14.7f, 14.7f, 0.20f, 0.18f, 1.6f, 12 }, { 6.6f, 13.2f, -0.26f, 0.12f, 1.5f, 10 }, { 11.7f, 5.9f, 0.05f, -0.24f, 1.7f, 13 } };
    for (int i = 0; i < 7; i++)
        for (int y = 1; y < K[i].h; y++) {
            float t = (float)y / K[i].h, r = K[i].r * (t < 0.66f ? 1.0f : (1 - t) / 0.34f) + 0.2f;
            float cx = K[i].x + K[i].lx * y, cz = K[i].z + K[i].lz * y;
            for (int z = 0; z < 22; z++) for (int x = 0; x < 22; x++) {
                float dx = x + 0.5f - cx, dz = z + 0.5f - cz, ax = fabsf(dx), az = fabsf(dz);
                float d = ax * 0.866f + az * 0.5f; if (az > d) d = az;  // six flat sides
                if (d > r) continue;
                int c = t > 0.80f ? aurCol0 + i % AUR_GLOW : t < 0.16f ? iceDk : dx > r * 0.4f ? iceDk : dx < -r * 0.3f ? iceHi : ice;
                voxSet(x, y, z, c);
            }
        }
    finish();
}

// ---- Spore Bloom: glowcaps ----
static void capShroom(float cx, float cz, int stem, float R, float H, float bend, int st, int stDk, int cap, int capHi, int capDk, int gill, int spot) {
    for (int y = 0; y < stem + 2; y++) {
        float t = (float)y / stem, r = R * 0.18f + 0.65f + (t < 0.2f ? (0.2f - t) * 4.0f : 0), x0 = cx + bend * t * t;
        for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
            float dx = x + 0.5f - x0, dz = z + 0.5f - cz;
            if (dx * dx + dz * dz <= r * r) voxSet(x, y, z, dx > r * 0.35f ? stDk : st);
        }
    }
    float tx = cx + bend;
    for (int y = 0; y <= (int)H + 1; y++) for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
        float dx = x + 0.5f - tx, dz = z + 0.5f - cz, d = sqrtf(dx * dx + dz * dz), e = y / H;
        float r = e >= 1 ? 0 : R * sqrtf(1 - e * e);
        if (d > r) continue;
        if (y == 0 && d < R - 1.0f) { voxSet(x, stem + y, z, gill); continue; }   // glowing gills
        voxSet(x, stem + y, z, y <= 1 ? capDk : (dx + dz < -R * 0.2f && y > H * 0.45f) ? capHi : cap);
    }
    for (int i = 0; i < 7; i++) {                                      // glowing spots on top
        float a = i * 2.4f + cx, rr = R * (0.14f + 0.11f * i), sx = tx + cosf(a) * rr, sz = cz + sinf(a) * rr, sr = i % 3 == 0 ? 1.15f : 0.75f;
        for (int z = 0; z < gd; z++) for (int x = 0; x < gw; x++) {
            float dx = x + 0.5f - sx, dz = z + 0.5f - sz;
            if (dx * dx + dz * dz > sr * sr) continue;
            for (int y = stem + (int)H + 1; y > stem; y--) if (voxGet(x, y, z)) { voxSet(x, y, z, spot); break; }
        }
    }
}
static void sporeModels(void) {
    int st = col(238, 226, 206, 0), stDk = col(196, 178, 160, 0), moss = col(74, 132, 82, 0), mossHi = col(116, 176, 98, 0);
    int c1 = col(38, 150, 140, 0), c1h = col(84, 206, 180, 0), c1d = col(24, 98, 104, 0), g1 = col(120, 255, 206, 1), s1 = col(206, 255, 222, 1);
    int c2 = col(176, 70, 160, 0), c2h = col(226, 124, 206, 0), c2d = col(116, 40, 116, 0), g2 = col(255, 150, 232, 1), s2 = col(255, 224, 246, 1);
    begin(24, 26, 23, 1 / 15.0f);
    ell(12, 0, 11.5f, 9, 2.1f, 8, moss); ell(10, 0.3f, 10, 5.5f, 2.4f, 5.5f, mossHi);
    capShroom(12, 12, 16, 7.8f, 6.5f, 1.2f, st, stDk, c1, c1h, c1d, g1, s1);
    capShroom(6, 6, 8, 4.6f, 4.0f, -0.8f, st, stDk, c2, c2h, c2d, g2, s2);
    capShroom(18, 6, 5, 3.3f, 3.0f, 0.6f, st, stDk, c1, c1h, c1d, g1, s1);
    capShroom(5, 17, 3, 2.5f, 2.3f, -0.4f, st, stDk, c2, c2h, c2d, g2, s2);
    finish();
}

// ---- Starfall: a chubby five-pointed star, and the crater it hovers over ----
static void starModels(void) {
    int gold = col(255, 214, 84, 1), hi = col(255, 246, 190, 1), dk = col(236, 160, 56, 1), eye = col(70, 44, 60, 0), pink = col(255, 140, 130, 1);
    begin(27, 27, 9, 1 / 28.0f);
    for (int y = 0; y < 27; y++) for (int x = 0; x < 27; x++) {
        float dx = x + 0.5f - 13.5f, dy = y + 0.5f - 12.6f, d = sqrtf(dx * dx + dy * dy), a = atan2f(dx, dy);
        float p = fmodf(a + 2 * (float)M_PI + 0.6283f, 1.2566f) - 0.6283f;      // angle from the nearest point
        float f = fabsf(p) / 0.6283f, R = 13.2f * (1 - f) + 6.6f * f;           // rounded star outline
        R = R * 0.93f + 0.5f;
        if (d > R) continue;
        float th = 4.4f * (1 - d / R * 0.72f);
        for (int z = 0; z < 9; z++) if (fabsf(z + 0.5f - 4.5f) <= th)
            voxSet(x, y, z, d > R - 1.6f ? dk : (dy - dx > 5 && d < R - 2.5f) ? hi : gold);
    }
    for (int side = 0; side < 2; side++)                                        // a sleepy little face, front and back
        for (int z = side ? 8 : 0; side ? z >= 0 : z < 9; z += side ? -1 : 1)
            if (voxGet(13, 12, z)) {
                for (int e = -1; e <= 1; e += 2) {
                    int x = 13 + e * 3;
                    voxSet(x, 13, z, eye); voxSet(x, 14, z, eye); voxSet(x + e * 2, 11, z, pink);
                }
                voxSet(12, 11, z, eye); voxSet(13, 10, z, eye); voxSet(14, 11, z, eye);
                break;
            }
    finish();
    int soil = col(112, 92, 134, 0), soilHi = col(150, 128, 172, 0), soilDk = col(74, 58, 98, 0), gem = col(170, 210, 255, 1), gem2 = col(255, 190, 250, 1);
    begin(20, 6, 20, 1 / 16.0f);
    for (int z = 0; z < 20; z++) for (int x = 0; x < 20; x++) {                 // the rim, with star dust glittering in it
        float dx = x + 0.5f - 10, dz = z + 0.5f - 10, d = sqrtf(dx * dx + dz * dz), a = atan2f(dz, dx);
        float R = 8.4f + 0.8f * sinf(a * 5), h = 3.6f - fabsf(d - (R - 2.2f)) * 1.4f + 0.7f * sinf(a * 6 + 2);
        if (d > R) continue;
        int hh = h < 1 ? 1 : (int)h;
        for (int y = 0; y < hh; y++) voxSet(x, y, z, y == hh - 1 && hh > 2 ? soilHi : y == 0 && d < R - 3.5f ? soilDk : soil);
        unsigned q = wh((unsigned)(x * 57 + z * 131));
        if (q % 23 == 0) voxSet(x, hh, z, q & 64 ? gem : gem2);
    }
    finish();
}

// ---- Market Day: paper lanterns, a balloon, a crate of goods ----
static int balCol;
static void marketModels(void) {
    static const unsigned char LC[2][2][3] = { { { 255, 96, 74 }, { 255, 170, 96 } }, { { 255, 196, 84 }, { 255, 236, 160 } } };
    int cap = col(92, 58, 44, 0), tas = col(222, 74, 74, 0), gold = col(240, 200, 100, 0);
    for (int k = 0; k < 2; k++) {
        int body = col(LC[k][0][0], LC[k][0][1], LC[k][0][2], 1), rib = col(LC[k][1][0], LC[k][1][1], LC[k][1][2], 1);
        begin(9, 14, 9, 1 / 21.0f);
        for (int y = 3; y < 11; y++) {
            float r = y == 3 || y == 10 ? 3.2f : y == 4 || y == 9 ? 4.1f : 4.6f;
            for (int z = 0; z < 9; z++) for (int x = 0; x < 9; x++) {
                float dx = x + 0.5f - 4.5f, dz = z + 0.5f - 4.5f;
                if (dx * dx + dz * dz <= r * r) voxSet(x, y, z, y == 5 || y == 8 ? rib : body);
            }
        }
        voxBox(3, 11, 3, 6, 12, 6, cap); voxBox(4, 12, 4, 5, 14, 5, gold);
        voxBox(3, 2, 3, 6, 3, 6, cap); voxBox(4, 0, 4, 5, 2, 5, tas);
        finish();
        begin(4, 7, 4, 1 / 11.0f);                                     // the same one for a distance: a few big faces
        voxBox(0, 2, 0, 4, 6, 4, body); voxBox(0, 4, 0, 4, 5, 4, rib);
        voxBox(1, 6, 1, 3, 7, 3, cap); voxBox(1, 1, 1, 3, 2, 3, cap);
        finish();
    }
    balCol = col(230, 70, 76, 0); col(170, 50, 60, 0);                 // a balloon (its two reds are swapped per balloon)
    int shine = col(255, 246, 240, 0);
    begin(9, 12, 9, 1 / 32.0f);
    for (int y = 2; y < 12; y++) {
        static const float R[10] = { 1.6f, 2.6f, 3.5f, 4.2f, 4.6f, 4.6f, 4.6f, 4.2f, 3.4f, 2.0f };
        for (int z = 0; z < 9; z++) for (int x = 0; x < 9; x++) {
            float dx = x + 0.5f - 4.5f, dz = z + 0.5f - 4.5f;
            if (dx * dx + dz * dz <= R[y - 2] * R[y - 2]) voxSet(x, y, z, y < 5 ? balCol + 1 : balCol);
        }
    }
    voxBox(4, 1, 4, 5, 2, 5, balCol + 1); voxBox(3, 0, 4, 6, 1, 5, balCol + 1);   // the knot
    voxBox(1, 8, 0, 3, 10, 2, 0); voxBox(1, 8, 1, 3, 10, 2, shine);
    finish();
    int wood = col(166, 116, 70, 0), woodHi = col(198, 146, 92, 0), woodDk = col(112, 74, 46, 0);
    int red = col(214, 60, 54, 0), redHi = col(244, 120, 96, 0), grn = col(98, 168, 78, 0), org = col(244, 152, 52, 0), leaf = col(66, 122, 58, 0), cream = col(246, 236, 214, 0);
    begin(30, 22, 22, 1 / 26.0f);                                      // slatted crate: apples one side, oranges the other
    voxBox(0, 0, 0, 30, 14, 22, woodDk);
    for (int y = 0; y < 14; y += 5) {
        voxBox(0, y, 0, 30, y + 4, 1, wood); voxBox(0, y, 21, 30, y + 4, 22, wood); voxBox(0, y, 0, 1, y + 4, 22, wood); voxBox(29, y, 0, 30, y + 4, 22, wood);
        voxBox(0, y + 3, 0, 30, y + 4, 1, woodHi); voxBox(0, y + 3, 21, 30, y + 4, 22, woodHi);
    }
    for (int x = 0; x < 30; x += 27) { voxBox(x, 0, 0, x + 3, 15, 1, woodHi); voxBox(x, 0, 21, x + 3, 15, 22, woodHi); }
    voxBox(14, 13, 1, 16, 16, 21, wood);                               // the divider
    for (int k = 0; k < 2; k++) for (int i = 0; i < 6; i++) {
        float x = (k ? 19.5f : 4.5f) + (i % 2) * 5.6f, z = 4.6f + (i / 2) * 6.2f, y = 14.6f + ((i / 2) == 1 ? 1.4f : 0);
        ell(x, y, z, 2.9f, 2.9f, 3.1f, k ? org : (i % 4 == 0 ? grn : red));
        voxSet((int)x, (int)(y + 2.9f), (int)z, leaf);
        if (!k && i % 4) voxSet((int)(x - 1), (int)(y + 1.6f), (int)(z - 2.4f), redHi);
    }
    voxBox(11, 6, 0, 19, 12, 1, cream);                                // the price card
    voxBox(12, 9, 0, 18, 10, 1, red); voxBox(12, 7, 0, 16, 8, 1, woodDk);
    finish();
}

static void build(int kind) {
    wMesh.n = 0; nWMod = 0; nWPal = 1; wBuilt = kind;
    switch (kind) {
    case TOWNWX_EMBER:    emberModels();  break;
    case TOWNWX_AURORA:   auroraModels(); break;
    case TOWNWX_SPORE:    sporeModels();  break;
    case TOWNWX_STARFALL: starModels();   break;
    case TOWNWX_MARKET:   marketModels(); break;
    default: break;
    }
}

// ===================================================================
//  Drawing
// ===================================================================
static float wEye[3], wLit[3];
static float lodDist(void) { return c3Detail == C3_DETAIL_HIGH ? 9.0f : c3Detail == C3_DETAIL_MED ? 6.0f : 3.5f; }
static bool inView(float x, float y, float z, float r, float h) { return meshBoxView(x - r, y - 0.05f, z - r, x + r, y + h, z + r) != 0; }
static float lodK = 1;                  // smaller = simpler copies sooner
static void draw(int k, float x, float y, float z, float yaw, float roll, float scale) {
    const WModel* m = &wMod[k];
    float r = m->half * scale;
    if (scale < 0.05f || !inView(x, y - r * (roll != 0), z, r, m->height * scale + r * (roll != 0))) return;
    float dx = x - wEye[0], dz = z - wEye[2], d = sqrtf(dx * dx + dz * dz), ld = lodDist() * lodK * (0.55f + 0.45f * m->height * scale);
    int lv = d > ld * 2.4f && c3Detail == C3_DETAIL_LOW ? 2 : d > ld ? 1 : 0;   // (the coarsest copy only on Low)
    while (lv > 0 && m->n[lv] < 10) lv--;
    VoxXf xf; voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z); voxXfRotY(&xf, yaw);
    if (roll != 0) voxXfRotZ(&xf, roll);
    voxXfScale(&xf, scale);
    voxTownBatch(m->n[lv] + 60);
    voxDraw(&wMesh, m->q[lv], m->q[lv] + m->n[lv], &xf, wPal, wLit);
}
static void dot(float x, float y, float z, float h, float r, float g, float b) {
    float c[3] = { x, y, z }, rgb[3] = { r, g, b };
    if (h > 0.004f && inView(x, y - h, z, h, 2 * h)) voxGlowCube(c, h, rgb);
}

// round the edge of the plaza, between the paths to the buildings
#define NSPOT 8
static const float SPOT[NSPOT][2] = {
    { -8.3f, 12.4f }, { 8.2f, 21.2f }, { -8.2f, 22.0f }, { 8.2f, 10.8f }, { -7.6f, 30.4f }, { 8.2f, 27.9f }, { -7.4f, 4.6f }, { 7.2f, 4.4f },
};
static float grown[NSPOT];             // how far each prop has come up (0..1), as last drawn
static bool  solid[NSPOT];
static float solidR;

bool wx3dSolid(float x, float z) {
    for (int i = 0; i < NSPOT; i++) {
        if (!solid[i]) continue;
        float dx = x - SPOT[i][0], dz = z - SPOT[i][1];
        if (dx * dx + dz * dz < solidR * solidR) return true;
    }
    return false;
}

static void props(int kind, float str, int frame) {
    float T = (float)frame;
    for (int i = 0; i < NSPOT; i++) {
        float x = SPOT[i][0], z = SPOT[i][1], g = str * 1.9f - i * 0.11f;       // one after another
        g = g < 0 ? 0 : g > 1 ? 1 : g;
        grown[i] = g;
        if (g <= 0) continue;
        if (c3Detail == C3_DETAIL_LOW && (i & 1)) continue;
        if (!inView(x, 0, z, 1.3f, 3.6f)) continue;
        float pop = g < 1 ? g * (1.0f + 0.35f * sinf(g * 3.14159f)) : 1.0f;      // overshoots a little as it comes up
        float yaw = i * 1.9f, dx = x - wEye[0], dz = z - wEye[2], d = sqrtf(dx * dx + dz * dz);
        bool nearBy = d < lodDist() * 1.6f;
        switch (kind) {
        case TOWNWX_EMBER: {
            draw(0, x, -0.02f, z, yaw, 0, pop);
            float fy = 0.40f * pop;
            for (int f = 0; f < (nearBy ? 4 : 2); f++) {                         // flames licking out of the pool
                float a = f * 2.1f + i, w = T * (0.16f + f * 0.03f) + f * 1.7f + i;
                float r = f == 0 ? 0 : 0.13f;
                draw(1, x + cosf(a) * r, fy, z + sinf(a) * r, T * 0.05f + f * 1.3f, 0.12f * sinf(w * 0.7f), pop * ((f == 0 ? 0.95f : 0.6f) + 0.22f * sinf(w)));
            }
            if (nearBy) for (int k = 0; k < 6; k++) {
                float t = fmodf(T + k * 17 + i * 7, 84) / 84;
                dot(x + 0.3f * sinf(t * 7 + k * 2.1f) * t + t * 0.5f, 0.6f + t * 2.3f, z + 0.25f * cosf(t * 6 + k), 0.026f * (1.1f - t) * pop, 1.4f, 0.45f + 0.7f * (1 - t), 0.15f);
            }
            break;
        }
        case TOWNWX_AURORA:
            draw(0, x, 0, z, yaw, 0, pop * (0.92f + 0.1f * (i & 1)));
            if (nearBy) for (int k = 0; k < 5; k++) {                            // glitter coming off the points
                float t = fmodf(T + k * 26 + i * 11, 130) / 130, tw = sinf(t * 3.14159f);
                const VoxCol* c = &wPal[aurCol0 + k % AUR_GLOW];
                dot(x + 0.55f * cosf(k * 1.3f + t * 2), 0.7f + t * 1.5f, z + 0.55f * sinf(k * 1.3f + t * 2), 0.024f * tw * pop, c->r / 200.0f, c->g / 200.0f, c->b / 200.0f);
            }
            break;
        case TOWNWX_SPORE: {
            float br = 1.0f + 0.025f * sinf(T * 0.05f + i * 1.3f);               // it breathes...
            draw(0, x, 0, z, yaw, 0, pop * br);
            if (nearBy) for (int k = 0; k < 7; k++) {                            // ...and lets its spores go
                float t = fmodf(T + k * 21 + i * 13, 147) / 147;
                bool p = k & 1;
                dot(x + (0.2f + 0.6f * t) * cosf(k * 0.9f + t * 1.5f + i), 1.35f + t * 1.7f, z + (0.2f + 0.6f * t) * sinf(k * 0.9f + t * 1.5f + i), 0.03f * sinf(t * 3.14159f) * pop,
                    p ? 1.2f : 0.5f, p ? 0.65f : 1.25f, p ? 1.1f : 0.85f);
            }
            break;
        }
        case TOWNWX_STARFALL: {
            draw(1, x, -0.01f, z, yaw, 0, pop);
            float drop = 1 - g, y = 0.42f + 0.09f * sinf(T * 0.045f + i) + drop * 5.0f;   // comes down out of the sky, then hovers
            draw(0, x, y, z, T * 0.018f + i, 0.10f * sinf(T * 0.03f + i), 0.95f);
            if (nearBy) for (int k = 0; k < 4; k++) {
                float a = T * 0.03f + k * 1.5708f + i, tw = 0.5f + 0.5f * sinf(T * 0.13f + k * 2);
                dot(x + cosf(a) * 0.72f, y + 0.45f + 0.16f * sinf(a * 2), z + sinf(a) * 0.72f, 0.026f * tw + 0.006f, 1.3f, 1.2f, 0.7f);
            }
            break;
        }
        case TOWNWX_MARKET: {
            draw(5, x, 0, z, SPOT[i][0] < 0 ? -(float)M_PI / 2 : (float)M_PI / 2, 0, pop);
            static const unsigned char BC[5][3] = { { 236, 72, 78 }, { 78, 156, 236 }, { 250, 204, 74 }, { 104, 196, 110 }, { 236, 120, 200 } };
            int nb = nearBy ? 5 : 3;
            for (int k = 0; k < nb; k++) {                                       // a bunch of balloons tugging at their strings
                float a = k * 1.2566f + i, sw = 0.06f * sinf(T * 0.03f + k * 1.7f + i), by = (1.55f + 0.2f * (k & 1) + 0.03f * sinf(T * 0.05f + k)) * pop;
                float bx = x + 0.23f * cosf(a) + sw, bz = z + 0.23f * sinf(a) + sw * 0.6f;
                const unsigned char* bc = BC[(k + i) % 5];
                for (int q = 0; q < 2; q++) {
                    VoxCol* w = &wPal[balCol + q]; int m = q ? 74 : 100;
                    w->r = (unsigned char)(bc[0] * m / 100); w->g = (unsigned char)(bc[1] * m / 100); w->b = (unsigned char)(bc[2] * m / 100);
                }
                lodK = 0.5f; draw(4, bx, by, bz, a, sw * 0.8f, pop); lodK = 1;
                if (nearBy && inView(x, 0.6f, z, 0.3f, 1.2f)) {                  // its string, down to the crate
                    float h = 0.008f, sc[3] = { 0.86f * wLit[0], 0.84f * wLit[1], 0.8f * wLit[2] };
                    float p[4][3] = { { bx - h, by, bz }, { bx + h, by, bz }, { x + h, 0.62f, z }, { x - h, 0.62f, z } };
                    voxGlowQuad(p, sc);
                }
            }
            break;
        }
        default: break;
        }
    }
}

// Market Day: strings hung from lamp post to lamp post (deco3d.c LAMP), lanterns and pennants by turns
static void strings(float str, int frame) {
    static const float P[6][2] = { { -9.5f, 4 }, { -9.5f, 19.05f }, { -9.5f, 32 }, { 9.5f, 32 }, { 9.5f, 12.2f }, { 9.5f, 4 } };
    static const int SEG[7][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 0 }, { 1, 4 } };
    float T = (float)frame, ropeC[3] = { 0.42f, 0.3f, 0.22f };
    int segs = c3Detail == C3_DETAIL_LOW ? 6 : 7;
    float reach = c3Detail == C3_DETAIL_HIGH ? 24.0f : 17.0f, farL = c3Detail == C3_DETAIL_HIGH ? 7.0f : 3.5f;
    for (int s = 0; s < segs; s++) {
        const float *a = P[SEG[s][0]], *b = P[SEG[s][1]];
        float dx = b[0] - a[0], dz = b[1] - a[1], L = sqrtf(dx * dx + dz * dz), yaw = atan2f(-dz, dx);
        int n = (int)(L / 1.55f);
        float out = str * 2.2f - s * 0.12f, sag = 0.045f * L;                    // unrolls along the string
        out = out < 0 ? 0 : out > 1 ? 1 : out;
        for (int k = 0; k <= n * 2; k++) {
            float t = (float)k / (n * 2);
            if (t > out) break;
            float x = a[0] + dx * t, z = a[1] + dz * t, y = 3.86f - 4 * sag * t * (1 - t);
            float ex = x - wEye[0], ez = z - wEye[2], d2 = ex * ex + ez * ez;
            if (d2 > reach * reach || !inView(x, y - 0.8f, z, 1.0f, 1.0f)) continue;
            if (k < n * 2) {                                                     // the rope to the next hook: a thin strip
                float t2 = (float)(k + 1) / (n * 2), y2 = 3.86f - 4 * sag * t2 * (1 - t2), x2 = a[0] + dx * t2, z2 = a[1] + dz * t2;
                float h = 0.014f + sqrtf(d2) * 0.0012f, rc[3] = { ropeC[0] * wLit[0], ropeC[1] * wLit[1], ropeC[2] * wLit[2] };
                float p[4][3] = { { x, y - h, z }, { x2, y2 - h, z2 }, { x2, y2 + h, z2 }, { x, y + h, z } };
                voxGlowQuad(p, rc);
            }
            float sw = 0.10f * sinf(T * 0.04f + k * 0.9f + s);
            if (k & 1) {                                                         // a run of pennants, flapping a little
                if (c3Detail == C3_DETAIL_LOW && d2 > 100) continue;
                static const float FC[4][3] = { { 0.90f, 0.30f, 0.32f }, { 0.34f, 0.65f, 0.90f }, { 0.99f, 0.82f, 0.34f }, { 0.42f, 0.75f, 0.45f } };
                float ux = dx / L, uz = dz / L;
                for (int f = 0; f < 4; f++) {                                    // cloth: a hem and a point, both sides seen
                    float o = -0.75f + f * 0.385f, fl = 0.07f * sinf(T * 0.09f + f * 1.3f + k), w = 0.33f;
                    float x0 = x + ux * o, z0 = z + uz * o, x1 = x0 + ux * w, z1 = z0 + uz * w;
                    float hem[3], pt[3];
                    for (int q = 0; q < 3; q++) { hem[q] = FC[(f + s) & 3][q] * wLit[q] * 0.72f; pt[q] = FC[(f + s) & 3][q] * wLit[q] * (0.92f + fl); }
                    float p0[4][3] = { { x0, y, z0 }, { x1, y, z1 }, { x1, y - 0.06f, z1 }, { x0, y - 0.06f, z0 } };
                    float mx = (x0 + x1) * 0.5f - uz * fl, mz = (z0 + z1) * 0.5f + ux * fl;
                    float p1[4][3] = { { x0, y - 0.06f, z0 }, { x1, y - 0.06f, z1 }, { mx + ux * 0.03f, y - 0.42f, mz + uz * 0.03f }, { mx - ux * 0.03f, y - 0.42f, mz - uz * 0.03f } };
                    voxGlowQuad(p0, hem); voxGlowQuad(p1, pt);
                }
            } else if (k > 0 && k < n * 2) draw(((k / 2 + s) & 1) * 2 + (d2 > farL * farL), x + sw * 0.3f, y - 0.72f, z, yaw + sw, sw, 1.08f);
        }
    }
}

void wx3dBuild(const C3State* s, const float eye[3], float px, float pz) {
    int kind = s->townEvent;
    float str = s->townEventStr;
    if (kind < TOWNWX_EMBER || kind > TOWNWX_MARKET || str <= 0.01f) {
        memset(solid, 0, sizeof solid);
        return;
    }
    if (kind != wBuilt) build(kind);
    for (int i = 0; i < 3; i++) { wEye[i] = eye[i]; wLit[i] = s->outside[i]; }
    if (kind == TOWNWX_AURORA) {                                                 // the crystal tips run through the aurora's colors
        static const float K[4][3] = { { 120, 255, 176 }, { 110, 226, 255 }, { 176, 150, 255 }, { 255, 150, 220 } };
        for (int i = 0; i < AUR_GLOW; i++) {
            float p = fmodf(s->frame * 0.008f + i * 0.9f, 4.0f), f = p - (int)p;
            int a = (int)p & 3, b = (a + 1) & 3;
            wPal[aurCol0 + i].r = (unsigned char)(K[a][0] + (K[b][0] - K[a][0]) * f);
            wPal[aurCol0 + i].g = (unsigned char)(K[a][1] + (K[b][1] - K[a][1]) * f);
            wPal[aurCol0 + i].b = (unsigned char)(K[a][2] + (K[b][2] - K[a][2]) * f);
        }
    }
    voxFrame(eye);
    voxSetBatch(TEX_VOXW);
    props(kind, str, s->frame);
    if (kind == TOWNWX_MARKET) { lodK = 0.62f; strings(str, s->frame); lodK = 1; }
    voxSetBatch(TEX_MISC);
    solidR = kind == TOWNWX_SPORE || kind == TOWNWX_AURORA ? 0.42f : 0.5f;
    for (int i = 0; i < NSPOT; i++) {
        float dx = px - SPOT[i][0], dz = pz - SPOT[i][1];
        if (grown[i] < 0.5f || (c3Detail == C3_DETAIL_LOW && (i & 1))) solid[i] = false;
        else if (dx * dx + dz * dz > 1.0f) solid[i] = true;                      // only once you're clear of it
    }
}

void wx3dTint(int kind, float k, float sky[3], float outside[3]) {
    static const struct { float c[3], skyAmt, dim; } T[NUM_TOWNWX] = {          // color cast, how much of it the sky takes, outdoor light
        { { 1, 1, 1 }, 0, 1 },
        { { 1.0f, 0.82f, 0.42f }, 0.28f, 1.0f },      // Gold Rush
        { { 0.62f, 0.42f, 1.0f }, 0.28f, 1.0f },      // Meteor Shower
        { { 0.72f, 0.22f, 0.10f }, 0.42f, 0.92f },    // Ember Storm
        { { 0.12f, 0.30f, 0.42f }, 0.62f, 0.72f },    // Aurora Night: dusk falls, whatever the hour
        { { 0.42f, 0.86f, 0.62f }, 0.26f, 1.0f },     // Spore Bloom
        { { 0.42f, 0.48f, 0.95f }, 0.30f, 0.95f },    // Starfall
        { { 1.0f, 0.78f, 0.56f }, 0.18f, 1.05f },     // Market Day
    };
    if (kind <= TOWNWX_NONE || kind >= NUM_TOWNWX || k <= 0) return;
    for (int i = 0; i < 3; i++) {
        sky[i] += (T[kind].c[i] - sky[i]) * T[kind].skyAmt * k;
        float cast = kind == TOWNWX_AURORA ? (i == 0 ? 0.80f : i == 1 ? 1.02f : 1.16f) : 1.0f + (T[kind].c[i] - 0.8f) * 0.18f;
        outside[i] *= 1.0f + (cast * T[kind].dim - 1.0f) * k;
    }
}
