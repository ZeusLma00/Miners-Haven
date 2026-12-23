// The world keys (see keyart.h): the five models, then the pictures made from them.
#include "keyart.h"
#include <math.h>
#include <string.h>

#define CX 13.0f                // the middle of the shaft
#define CZ 7.0f
#define PI_F 3.14159265f

// ===================================================================
//  Building kit: rounded shapes, shaded as they're painted (light from the upper left, in front)
// ===================================================================
typedef struct { unsigned char s, h, m, d; } Mat;      // four tones of a material: shine, light, plain, dark
static VoxCol pal[KA_PAL];
static int nPal;
static bool solid;              // for the 3D world, which has its own light: fewer painted tones, so fewer, bigger faces

static unsigned char col(int rgb, int glow) {
    if (nPal >= KA_PAL) return 1;
    pal[nPal] = (VoxCol){ (unsigned char)(rgb >> 16), (unsigned char)(rgb >> 8), (unsigned char)rgb, (unsigned char)glow };
    return (unsigned char)nPal++;
}
static Mat mat(int s, int h, int m, int d, int glow) {
    Mat q;
    q.s = col(s, glow); q.h = col(h, glow); q.m = col(m, glow); q.d = col(d, glow);
    return q;
}
static int tone(Mat q, float nx, float ny, float nz) {         // (nx, ny, nz) needn't be unit length
    float l = sqrtf(nx * nx + ny * ny + nz * nz);
    float k = l > 0.0001f ? (-0.56f * nx + 0.52f * ny - 0.64f * nz) / l : 1;
    if (solid) return k > 0.62f ? q.h : k > -0.72f ? q.m : q.d;
    return k > 0.90f ? q.s : k > 0.52f ? q.h : k > -0.20f ? q.m : q.d;
}
static float sq(float a) { return a * a; }

// Calls PAINT for every voxel (its center is px, py, pz) of a box around the shape
#define EACH(x0, y0, z0, x1, y1, z1) \
    for (int y = (int)floorf(y0); y < (int)ceilf(y1); y++) for (int z = (int)floorf(z0); z < (int)ceilf(z1); z++) for (int x = (int)floorf(x0); x < (int)ceilf(x1); x++)
#define PX (x + 0.5f)
#define PY (y + 0.5f)
#define PZ (z + 0.5f)

static void ball(float cx, float cy, float cz, float rx, float ry, float rz, Mat q) {
    EACH(cx - rx, cy - ry, cz - rz, cx + rx, cy + ry, cz + rz) {
        float a = (PX - cx) / rx, b = (PY - cy) / ry, c = (PZ - cz) / rz;
        if (a * a + b * b + c * c <= 1) voxSet(x, y, z, tone(q, a / rx, b / ry, c / rz));
    }
}
// a round bar from one point to another, r0 thick at the start, r1 at the end
static void rod(float x0, float y0, float z0, float x1, float y1, float z1, float r0, float r1, Mat q) {
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0, len = dx * dx + dy * dy + dz * dz, r = fmaxf(r0, r1);
    EACH(fminf(x0, x1) - r, fminf(y0, y1) - r, fminf(z0, z1) - r, fmaxf(x0, x1) + r, fmaxf(y0, y1) + r, fmaxf(z0, z1) + r) {
        float t = len > 0 ? ((PX - x0) * dx + (PY - y0) * dy + (PZ - z0) * dz) / len : 0;
        t = t < 0 ? 0 : t > 1 ? 1 : t;
        float a = PX - x0 - dx * t, b = PY - y0 - dy * t, c = PZ - z0 - dz * t;
        if (a * a + b * b + c * c <= sq(r0 + (r1 - r0) * t)) voxSet(x, y, z, tone(q, a, b, c));
    }
}
// a disc across the shaft (a collar), y0..y1
static void disc(float y0, float y1, float r, Mat q) {
    EACH(CX - r, y0, CZ - r, CX + r, y1, CZ + r) {
        float a = PX - CX, c = PZ - CZ, e = a * a + c * c;
        if (e <= r * r) voxSet(x, y, z, e < sq(r - 1) && y + 1 >= y1 ? q.h : tone(q, a, y + 1 >= y1 ? 1.5f : -0.5f, c));
    }
}
// a ring facing you; rope > 0: laid like a rope, with that many turns
static void ring(float cx, float cy, float R, float r, float a0, float a1, int rope, Mat q) {
    EACH(cx - R - r, cy - R - r, CZ - r, cx + R + r, cy + R + r, CZ + r) {
        float a = PX - cx, b = PY - cy, c = PZ - CZ, e = sqrtf(a * a + b * b), t = atan2f(b, a);
        if (t < a0) t += 2 * PI_F;
        if (t > a1 || sq(e - R) + c * c > r * r) continue;
        int v = tone(q, a / e * (e - R), b / e * (e - R), c);
        if (rope) {
            float k = t * rope / (2 * PI_F) + (e - R) / r * 0.45f;
            if (k - floorf(k) < 0.30f) v = v == q.s ? q.m : q.d;
        }
        voxSet(x, y, z, v);
    }
}
// a cut stone: its facets are the four sides you see
static void gem(float cx, float cy, float cz, float rx, float ry, float rz, Mat q) {
    EACH(cx - rx, cy - ry, cz - rz, cx + rx, cy + ry, cz + rz) {
        float a = PX - cx, b = PY - cy, c = PZ - cz, k = fabsf(a) / rx + fabsf(b) / ry;
        if (k + fabsf(c) / rz * 0.8f > 1.05f) continue;
        voxSet(x, y, z, k < 0.42f ? (a - b < 0 ? q.s : q.h) : a < 0 ? (b > 0 ? q.s : q.h) : b > 0 ? q.m : q.d);
    }
}
// recolors the shaft's surface along a spiral: turns per voxel, how wide (0..1), how far out it stands
static void spiral(float y0, float y1, float r, float turns, float phase, float width, float out, Mat q) {
    EACH(CX - r - out, y0, CZ - r - out, CX + r + out, y1, CZ + r + out) {
        float a = PX - CX, c = PZ - CZ, e = sqrtf(a * a + c * c);
        if (e > r + out || e < r - 1.3f) continue;
        float k = atan2f(c, a) / (2 * PI_F) + (y + 0.5f) * turns + phase;
        if (k - floorf(k) < width) voxSet(x, y, z, tone(q, a, 0.6f, c));
    }
}
// The teeth, drawn row by row from the top; the first letter touches the shaft.
// s h m d = the metal's tones, a b = accents; capital letters stand out of the plate
static void teeth(const char* const* rows, int n, int top, Mat q, int a, int b) {
    for (int r = 0; r < n; r++) for (int k = 0; rows[r][k]; k++) {
        char c = rows[r][k];
        if (c == '.') continue;
        bool up = c < 'a';
        if (up) c = (char)(c + 32);
        int v = c == 's' ? q.s : c == 'h' ? q.h : c == 'd' ? q.d : c == 'a' ? a : c == 'b' ? b : q.m;
        voxBox(14 + k, top - r, up ? 4 : 5, 15 + k, top - r + 1, up ? 10 : 9, v);
    }
}
static void dot(int x, int y, int c) {                         // paints the voxel you see at (x, y) from the front, and from the back
    for (int z = 0; z < KA_D; z++) if (voxGet(x, y, z)) { voxSet(x, y, z, c); break; }
    for (int z = KA_D - 1; z >= 0; z--) if (voxGet(x, y, z)) { voxSet(x, y, z, c); break; }
}

// ===================================================================
//  The keys
// ===================================================================
static void haven(void) {
    Mat gold = mat(0xFFF6B4, 0xFFD85E, 0xE4A932, 0x96601C, 0);
    Mat wood = mat(0xCB8F56, 0xA56C3C, 0x7C4C2A, 0x4E2E1C, 0);
    Mat steel = mat(0xFFFFFF, 0xCED8E4, 0x94A0B4, 0x5A6478, 0);
    Mat amber = mat(0xFFFBD8, 0xFFDC6E, 0xFFA628, 0xD86A12, 1);
    int groove = col(0x5E3A12, 0);
    // shaft: gold with turned grooves, a walnut grip between two collars
    rod(CX, 6, CZ, CX, 24, CZ, 2.4f, 2.4f, gold);
    ball(CX, 5.6f, CZ, 2.0f, 1.9f, 2.0f, gold);
    disc(15, 17, 3.2f, gold);
    rod(CX, 18, CZ, CX, 23, CZ, 2.9f, 2.9f, wood);
    spiral(17, 24, 2.9f, 0.22f, 0, 0.22f, 0.3f, gold);
    disc(23, 25, 4.3f, gold); disc(25, 26, 3.3f, gold); disc(17, 18, 3.6f, gold);
    // bow: rope-edged ring, studded like a cogwheel
    for (int i = 1; i < 8; i++) {
        float a = -PI_F / 2 + i * PI_F / 4;
        ball(CX + cosf(a) * 10.7f, 36.2f + sinf(a) * 10.7f, CZ, 1.25f, 1.25f, 1.5f, gold);
    }
    ring(CX, 36.2f, 9.2f, 1.6f, -PI_F, PI_F, 20, gold);
    // crossed pickaxes
    for (int s = -1; s <= 1; s += 2) {
        float z = s < 0 ? 5.4f : 8.0f, hx = CX + s * 4.3f, hy = 39.9f;
        rod(CX - s * 5.8f, 29.8f, z, hx, hy, z, 0.9f, 0.9f, wood);
        rod(hx, hy, z, hx - s * 3.3f, hy + 2.6f, z, 1.25f, 0.6f, steel);
        rod(hx, hy, z, hx + s * 2.6f, hy - 3.4f, z, 1.25f, 0.6f, steel);
        dot((int)hx, (int)hy, steel.d);
    }
    gem(CX, 34.4f, 4.6f, 3.0f, 3.4f, 3.0f, amber);
    // the bit: two wards with windows cut in them
    static const char* const BIT[] = {
        "HHHHHHHHs.",
        "Hmmmmmmmmh",
        "Hm..mm..mh",
        "Hm..mm..md",
        "Hmmmmmmmmd",
        "Hmmmddd...",
        "Hmm.......",
        "Hmmmhhhhs.",
        "Hmammmmmmh",
        "HmmmDDm.md",
        "DDdd..dddd",
    };
    teeth(BIT, 11, 15, gold, groove, 0);
    for (int y = 7; y < 15; y += 2) dot(12, y, groove);
}

static void crimson(void) {
    Mat iron = mat(0xCBB0AE, 0x907679, 0x5F4952, 0x382831, 0);
    Mat lava = mat(0xFFF4A0, 0xFFBE46, 0xFF7420, 0xC83414, 1);
    Mat ruby = mat(0xFFD2D2, 0xFF6474, 0xE01C48, 0x8C0A34, 1);
    Mat bone = mat(0xFFF6E2, 0xEAD6BC, 0xBE9E88, 0x7C5C54, 0);
    // shaft: iron with a vein of lava winding down it, spiked rings
    rod(CX, 6, CZ, CX, 23, CZ, 2.5f, 2.7f, iron);
    rod(CX, 6.5f, CZ, CX, 4.6f, CZ, 2.3f, 0.7f, iron);
    spiral(5, 23, 2.6f, 0.13f, 0.1f, 0.26f, 0.1f, lava);
    disc(16, 18, 3.5f, iron); disc(21, 23, 3.7f, iron);
    for (int s = -1; s <= 1; s += 2) rod(CX + s * 3, 17, CZ, CX + s * 5.4f, 18.6f, CZ, 1.0f, 0.4f, iron);
    // flames bursting out from behind the horns
    for (int i = 0; i < 9; i++) {
        float a = -0.42f + i * (PI_F + 0.84f) / 8, c = cosf(a), s = sinf(a), l = i & 1 ? 9.9f : 11.8f, o = c > 0.1f ? 1 : c < -0.1f ? -1 : 0;
        if (i == 4) l = 10.6f;
        rod(CX + c * 6.4f, 36 + s * 6.0f, 8.8f, CX + c * l * 0.86f, 36 + s * l * 0.82f, 8.8f, 2.1f, 1.5f, lava);
        rod(CX + c * l * 0.86f, 36 + s * l * 0.82f, 8.8f, CX + c * l - o * 0.3f, 36.8f + s * l * 0.88f, 8.8f, 1.4f, 0.45f, lava);
    }
    // the horns: up from the skull and round the ruby
    for (int s = -1; s <= 1; s += 2) {
        float px = CX + s * 3.0f, py = 28.5f;
        for (int i = 1; i <= 9; i++) {
            float a = -PI_F / 2 + 0.42f + i * 0.283f;
            float qx = CX + s * cosf(a) * 7.9f, qy = 36.2f + sinf(a) * 7.6f;
            rod(px, py, 6.4f, qx, qy, 6.4f, 2.2f - i * 0.15f, 2.2f - (i + 1) * 0.15f, iron);
            if (i > 1 && i < 9) dot((int)qx, (int)qy, i & 1 ? iron.s : iron.d);
            px = qx; py = qy;
        }
        rod(px, py, 6.4f, px - s * 1.4f, py - 0.4f, 6.0f, 0.8f, 0.5f, bone);       // pale tips
        rod(CX + s * 6.6f, 34.5f, CZ, CX + s * 3.6f, 35.4f, 4.6f, 1.1f, 0.6f, iron);   // claws on the stone
    }
    gem(CX, 36.8f, 6.0f, 4.0f, 5.8f, 4.4f, ruby);
    // the skull
    ball(CX, 27.6f, 6.0f, 4.7f, 3.7f, 4.6f, bone);
    voxBox(11, 22, 2, 15, 25, 8, bone.h); voxBox(14, 22, 2, 15, 25, 8, bone.m); voxBox(11, 22, 2, 15, 23, 4, bone.m);
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 14 : 10;
        voxBox(x0, 26, 0, x0 + 2, 28, 4, 0);                                       // eye sockets, embers inside
        voxBox(x0, 26, 3, x0 + 2, 28, 4, lava.d); voxSet(s ? 14 : 11, 27, 3, lava.s); voxSet(s ? 14 : 11, 26, 3, lava.h);
        voxSet(s ? 15 : 10, 28, 2, bone.d);
    }
    voxBox(12, 24, 0, 14, 25, 3, iron.d);                                          // nose
    voxBox(12, 22, 1, 13, 24, 3, bone.d); voxBox(14, 22, 1, 15, 24, 3, bone.d);    // teeth
    static const char* const BIT[] = {
        "HHHHHHHs..",
        "Hmmmmmmmhs",
        "Hambmmmd..",
        "Hmabmmhhhs",
        "Hmmaabmmd.",
        "Hmmmbad...",
        "Hmbaabhhs.",
        "Hmammbmmhs",
        "Hmbmmmdd..",
        "DDmmmms...",
        "..DDDd....",
    };
    teeth(BIT, 11, 15, iron, lava.h, lava.m);
}

static void frost(void) {
    Mat ice = mat(0xFFFFFF, 0xCDEFFF, 0x82C6F2, 0x4680C8, 0);
    Mat deep = mat(0xBFE6FF, 0x74B2EC, 0x3C74C0, 0x224A8C, 0);
    Mat core = mat(0xFFFFFF, 0xC8FFFF, 0x78F0FF, 0x3CC4F0, 1);
    Mat snow = mat(0xFFFFFF, 0xF6FAFF, 0xDDE8F8, 0xB0C6E4, 0);
    const float cy = 36.6f;
    // shaft: a long six-sided crystal, blue at heart, ringed with frost
    EACH(CX - 3, 4, CZ - 3, CX + 3, 25, CZ + 3) {
        float a = PX - CX, c = PZ - CZ, r = PY < 7.5f ? 0.7f + (PY - 4) * 0.55f : 2.7f;
        float h = fmaxf(fabsf(a), fabsf(a) * 0.5f + fabsf(c) * 0.87f);
        if (h > r) continue;
        bool vein = ((x * 5 + y * 3 + (z > 6 ? 4 : 0)) % 17) < 2;
        voxSet(x, y, z, vein ? ice.s : a < -0.9f ? ice.h : a < 1.0f ? (c < 0 ? ice.m : deep.h) : deep.m);
    }
    for (int y = 6; y < 16; y++) dot(13, y, y % 5 == 1 ? core.s : core.m);         // light inside it
    disc(16, 17, 3.6f, snow); disc(17, 18, 3.0f, ice);
    // collar: a cluster of crystals growing up round the shaft
    for (int i = 0; i < 9; i++) {
        float a = i * 2 * PI_F / 9 + 0.35f, l = i & 1 ? 4.6f : 6.4f, c = cosf(a), s = sinf(a);
        rod(CX + c * 1.8f, 20.5f, CZ + s * 1.8f, CX + c * l, 23.0f + (i % 3) * 1.5f, CZ + s * (l - 0.8f), 1.4f, 0.45f, i & 1 ? deep : ice);
    }
    disc(19, 21, 3.7f, deep); disc(20, 21, 3.9f, snow);
    // bow: the snowflake
    for (int i = 0; i < 6; i++) {
        float a = PI_F / 2 + i * PI_F / 3, c = cosf(a), s = sinf(a), l = i == 3 ? 12.0f : 10.2f;
        rod(CX, cy, CZ, CX + c * l, cy + s * l, CZ, 1.7f, i == 3 ? 1.9f : 0.85f, ice);
        for (int k = 0; k < 2; k++) for (int t = -1; t <= 1; t += 2) {             // the feathers
            float at = k ? 7.6f : 4.9f, bl = k ? 2.7f : 3.7f, b = a + t * PI_F / 3;
            if (i == 3 && k) continue;
            rod(CX + c * at, cy + s * at, CZ, CX + c * at + cosf(b) * bl, cy + s * at + sinf(b) * bl, CZ, 0.95f, 0.6f, k ? ice : deep);
        }
        if (i != 3) ball(CX + c * 10.0f, cy + s * 10.0f, CZ, 1.1f, 1.1f, 1.4f, core);
    }
    gem(CX, cy, CZ, 3.5f, 4.0f, 4.6f, core);
    // teeth: icicles under a shelf of snow
    static const float IC[4][3] = { { 14.0f, 9.6f, 1.75f }, { 11.3f, 6.4f, 1.45f }, { 8.8f, 8.6f, 1.6f }, { 6.6f, 5.0f, 1.2f } };   // y, length, thickness
    voxBox(14, 6, 5, 17, 16, 9, deep.h); voxBox(16, 6, 5, 17, 16, 9, deep.m);
    for (int i = 0; i < 4; i++) {
        rod(CX + 2, IC[i][0], CZ, CX + 2 + IC[i][1], IC[i][0] - 0.5f, CZ, IC[i][2], 0.45f, ice);
        rod(CX + 2, IC[i][0], CZ, CX + 1 + IC[i][1] * 0.6f, IC[i][0] - 0.3f, 5.6f, 0.8f, 0.4f, core);
    }
    voxBox(14, 15, 4, 20, 17, 10, snow.h); voxBox(20, 15, 5, 22, 16, 9, snow.m); voxBox(14, 15, 4, 20, 16, 5, snow.m);
}

static void shroom(float cx, float y0, float cz, float h, float r, Mat cap, Mat stem, int spot) {     // a little one, upright
    rod(cx, y0, cz, cx, y0 + h, cz, r * 0.36f + 0.3f, r * 0.3f + 0.3f, stem);
    EACH(cx - r, y0 + h, cz - r, cx + r, y0 + h + r, cz + r) {
        float a = (PX - cx) / r, b = (PY - y0 - h) / (r * 0.95f), c = (PZ - cz) / r;
        if (b >= 0 && a * a + b * b + c * c <= 1) voxSet(x, y, z, tone(cap, a, b + 0.1f, c));
    }
    dot((int)cx - 1, (int)(y0 + h + r * 0.4f), spot);
}
static void fungal(void) {
    Mat bark = mat(0xD2A070, 0xA4744A, 0x744C34, 0x462C24, 0);
    Mat cap = mat(0xD8FFE8, 0x7CECB4, 0x32B488, 0x146C62, 0);
    Mat gill = mat(0xFFF8E0, 0xF6E2BC, 0xD2B088, 0x96745C, 0);
    Mat pink = mat(0xFFD0F0, 0xFF86CC, 0xD24AA0, 0x7E2670, 0);
    Mat spore = mat(0xFFFFE0, 0xE2FF92, 0xA0F060, 0x5CC048, 1);
    int leaf = col(0xA0DC58, 0), leafDk = col(0x528E34, 0), moss = col(0x74B048, 0);
    // shaft: a gnarled root, a vine climbing it
    rod(CX, 7, CZ, CX - 0.6f, 14, CZ, 2.1f, 2.5f, bark); rod(CX - 0.6f, 14, CZ, CX, 26, CZ, 2.4f, 2.7f, bark);
    rod(CX, 7.5f, CZ, CX + 0.8f, 4.6f, CZ, 1.8f, 0.6f, bark);
    for (int s = -1; s <= 1; s += 2) rod(CX, 8.5f, CZ, CX + s * 3.4f, 5.2f, CZ + s * 1.2f, 1.2f, 0.5f, bark);   // rootlets
    ball(CX - 2, 20, 5.6f, 1.5f, 1.8f, 1.5f, bark); dot(11, 20, bark.d);           // a knot
    for (int i = 0; i < 74; i++) {
        float t = i / 73.0f, a = t * 14.5f + 0.6f, y = 7 + t * 18, r = 3.1f;
        int x = (int)floorf(CX - 0.3f + cosf(a) * r), z = (int)floorf(CZ + sinf(a) * r);
        voxSet(x, (int)y, z, i & 1 ? moss : leafDk);
        if (i % 9 == 4) { int o = cosf(a) > 0 ? 1 : -1; voxSet(x + o, (int)y, z, leaf); voxSet(x + o, (int)y + 1, z, leaf); voxSet(x + 2 * o, (int)y + 1, z, leafDk); voxSet(x, (int)y + 1, z, leaf); }
    }
    // bow: roots growing round a spore light, up into the cap
    ring(CX, 32.6f, 6.6f, 1.75f, -PI_F, PI_F, 14, bark);
    ball(CX, 25.6f, CZ, 3.6f, 1.6f, 3.6f, bark);
    // the cap: gills underneath, a rolled edge, glowing spots
    EACH(1, 36, 0, 25, 39, 14) {
        float a = PX - CX, c = (PZ - CZ) * 1.75f, e = sqrtf(a * a + c * c);
        if (e < 8.6f + (y - 36) * 1.3f) voxSet(x, y, z, (x + (solid ? 0 : z > 6)) & 1 ? gill.h : y == 36 && !solid ? gill.d : gill.m);
    }
    EACH(1, 38, 0, 25, 48, 14) {
        float a = (PX - CX) / 12.1f, b = (PY - 38.2f) / 8.9f, c = (PZ - CZ) / 7.0f, k = a * a + b * b + c * c;
        if (b < -0.05f || k > 1) continue;
        voxSet(x, y, z, y == 38 ? cap.d : tone(cap, a * 1.1f, b + 0.12f, c * 1.1f));
    }
    static const signed char SP[][3] = { { 7, 41, 2 }, { 14, 43, 3 }, { 19, 40, 2 }, { 10, 45, 1 }, { 3, 40, 1 }, { 22, 41, 1 }, { 13, 39, 1 }, { 17, 45, 1 } };   // x, y, size
    for (unsigned i = 0; i < sizeof SP / sizeof *SP; i++) {
        int n = SP[i][2];
        for (int b = 0; b < n; b++) for (int a = 0; a < n + (n == 1); a++)
            if (!(n == 3 && (a == 0 || a == 2) && b == 2)) dot(SP[i][0] + a, SP[i][1] + b, a + b == 0 && n > 1 ? spore.m : a == 0 || b == n - 1 ? spore.s : spore.h);
    }
    ball(CX, 32.6f, CZ, 3.0f, 3.2f, 3.0f, spore);                                  // the spore light, on a thread
    voxBox(13, 35, 6, 14, 37, 7, gill.m);
    shroom(6.6f, 27.4f, 5.6f, 1.6f, 2.5f, pink, gill, gill.s); shroom(19.6f, 26.4f, 6.4f, 2.2f, 2.2f, pink, gill, gill.s);
    // teeth: shelf mushrooms, one above the other
    static const float SH[3][3] = { { 14.0f, 10.8f, 3.0f }, { 10.0f, 7.4f, 2.2f }, { 6.0f, 9.4f, 2.6f } };   // y, how far out, thickness
    for (int i = 0; i < 3; i++) {
        float y0 = SH[i][0], l = SH[i][1], h = SH[i][2];
        EACH(14, y0 - 1.0f, 1, CX + 1 + l, y0 + h, 13) {
            float a = (PX - CX - 0.5f) / l, b = (PY - y0) / h, c = (PZ - CZ) / (l * 0.52f), k = a * a + c * c;
            if (b >= 0 ? k + b * b > 1 : k > 0.80f || PY < y0 - 1.0f) continue;
            voxSet(x, y, z, b < 0 ? ((solid ? x >> 1 : x + z) & 1 ? gill.h : gill.m) : k > 0.74f && b < 0.5f ? pink.s : i == 1 ? tone(cap, a, b + 0.3f, c) : tone(pink, a, b + 0.3f, c));
        }
        dot(17 + i, (int)y0 + 1, gill.s); if (l > 8) dot(20, (int)y0 + 1, gill.s);
    }
}

static void celestial(void) {
    Mat blue = mat(0xAAA4FF, 0x6E66E0, 0x40369C, 0x241C5C, 0);
    Mat gold = mat(0xFFFAD2, 0xFFDE7C, 0xE2AC4A, 0x9A6830, 0);
    Mat star = mat(0xFFFFFF, 0xFFF6BE, 0xFFE070, 0xF0A83C, 1);
    Mat rose = mat(0xFFD6F4, 0xF08CDC, 0xB450B8, 0x6C2C80, 0);
    int speck = col(0xDCE4FF, 1), speck2 = col(0xFFF0A0, 1);
    // shaft: enamel with a gold band winding round it, stars between
    rod(CX, 6, CZ, CX, 24, CZ, 2.6f, 2.6f, blue);
    rod(CX, 6.5f, CZ, CX, 4.6f, CZ, 1.9f, 0.6f, gold);
    spiral(6, 24, 2.7f, 0.095f, 0.35f, 0.17f, 0.35f, gold);
    disc(6, 7, 3.1f, gold); disc(16, 17, 3.4f, gold); disc(17, 18, 2.9f, blue); disc(18, 19, 3.4f, gold);
    // collar: a ringed planet
    ball(CX, 23.6f, CZ, 3.9f, 3.3f, 3.9f, rose);
    EACH(5, 20, 0, 21, 27, 14) {
        float a = PX - CX, c = PZ - CZ, e = sqrtf(a * a + c * c);
        if (e > 4.4f && e < 6.9f && fabsf(PY - 23.6f - a * 0.22f) < 0.62f) voxSet(x, y, z, e < 5.4f ? gold.d : tone(gold, a, 1.0f, c));
    }
    // bow: the crescent, gold-edged enamel
    EACH(1, 25, 3, 25, 48, 11) {
        float a = PX - CX, b = PY - 36.6f, c = PZ - CZ, o = 10.9f - sqrtf(a * a + b * b), i = sqrtf(a * a + sq(b - 4.0f)) - 8.3f, e = fminf(o, i);
        if (e < 0 || PY > 43) continue;
        bool rim = e < 1.15f;
        if (fabsf(c) > (rim ? 2.6f : 1.9f)) continue;
        if (rim) voxSet(x, y, z, o < i ? tone(gold, a, b, c * 3) : tone(gold, -a, 4.0f - b, c * 3));
        else voxSet(x, y, z, tone(blue, a * 0.4f, b * 0.4f, c * 2.5f));
    }
    static const signed char ST[][2] = { { 6, 31 }, { 9, 28 }, { 15, 29 }, { 18, 30 }, { 4, 36 }, { 21, 35 }, { 12, 30 }, { 20, 32 }, { 13, 27 } };
    for (unsigned i = 0; i < sizeof ST / sizeof *ST; i++) dot(ST[i][0], ST[i][1], i & 1 ? speck2 : speck);
    // the star it holds: five points, a ridge down each
    EACH(CX - 7, 33, 3, CX + 7, 47, 11) {
        float a = PX - CX, b = PY - 39.6f, e = sqrtf(a * a + b * b), t = atan2f(a, b) / (2 * PI_F) * 5;
        t = fabsf(t - floorf(t + 0.5f)) * 2;                                       // 0 on a point, 1 between two
        float R = 6.9f / (1 + t * 1.45f);
        if (e > R || fabsf(PZ - CZ) > 0.8f + (1 - e / R) * 3.4f) continue;
        float u = atan2f(a, b) / (2 * PI_F) * 5; u -= floorf(u + 0.5f);
        voxSet(x, y, z, e < 1.7f ? star.s : u * (PZ < CZ ? 1 : -1) < 0 ? (a < 1 ? star.s : star.h) : (b < 0 || a > 3 ? star.d : star.m));
    }
    // the orbit round it, tilted, and its planet
    for (int i = 0; i < 90; i++) {
        float t = i * 2 * PI_F / 90, x = CX + cosf(t) * 12.0f, y = 35.0f + sinf(t) * 2.4f - cosf(t) * 2.2f, z = CZ + sinf(t) * 6.2f;
        if (!voxGet((int)x, (int)y, (int)z)) voxSet((int)floorf(x), (int)floorf(y), (int)floorf(z), i % 10 == 0 ? speck : sinf(t) < 0 ? gold.h : gold.m);
    }
    ball(CX + 8.6f, 31.8f, 2.9f, 2.4f, 2.4f, 2.4f, rose);
    static const char* const BIT[] = {
        "HHHHHHHHs.",
        "Hmmmmmmmhs",
        "Hmmbmmmmmh",
        "Hmbabmdddd",
        "Hmmbmmh...",
        "Hmmmmmmhs.",
        "Hmammmmmhh",
        "Hmmmddddd.",
        "Hmmmhs....",
        "Hmmmmmhhs.",
        "DDDDDDDd..",
    };
    // (enamel plate, gold edge: the letters h s d are the edge)
    for (int r = 0; r < 11; r++) for (int k = 0; BIT[r][k]; k++) {
        char c = BIT[r][k];
        if (c == '.') continue;
        bool in = c == 'm' || c == 'a' || c == 'b';
        int v = c == 'a' ? star.s : c == 'b' ? star.m : c == 'm' ? (r < 3 ? blue.h : blue.m) : c == 's' ? gold.s : c == 'h' || c == 'H' ? gold.h : gold.d;
        voxBox(14 + k, 15 - r, in ? 5 : 4, 15 + k, 16 - r, in ? 9 : 10, v);
    }
}

const VoxCol* keyArtBuild(int world, bool in3D) {
    static void (*const MAKE[NUM_KEYART])(void) = { haven, crimson, frost, fungal, celestial };
    memset(pal, 0, sizeof pal);
    nPal = 1; solid = in3D;
    voxBegin(KA_W, KA_H, KA_D);
    MAKE[world < 0 || world >= NUM_KEYART ? 0 : world]();
    return pal;
}

// ===================================================================
//  The pictures
// ===================================================================
#define IW (KA_H - KA_Y0)       // the model lying down: 44 x 26, painted at two pixels a voxel
#define IH KA_W
static unsigned char pix[KEYART_TEX][KEYART_TEX][4];
static const unsigned char SIZE[NUM_KEYPICS][2] = { { KEYPIC_HERO_W, KEYPIC_HERO_H }, { KEYPIC_LARGE_W, KEYPIC_LARGE_H }, { 33, 20 }, { 25, 16 }, { 18, 11 } };
static void at(int size, int w, int* x, int* y) {              // where a picture sits in the sheet
    switch (size) {
    case KEYPIC_HERO:  *x = w % 2 * 91; *y = w / 2 * 55; break;
    case KEYPIC_LARGE: *x = 184; *y = w * 42; break;
    case KEYPIC_MED:   *x = w * 34; *y = 212; break;
    case KEYPIC_SMALL: *x = w * 26; *y = 234; break;
    default:           *x = 132 + w * 19; *y = 234; break;
    }
}
void keyPicSize(int size, int* w, int* h) { *w = SIZE[size][0]; *h = SIZE[size][1]; }

static unsigned char face[IH + 2][IW + 2];                     // the color you see, with an empty edge
static signed char depth[IH + 2][IW + 2];
static unsigned char art[IH * 2][IW * 2][4];

static void paintKey(int w) {
    const VoxCol* p = keyArtBuild(w, false);
    memset(face, 0, sizeof face); memset(depth, 99, sizeof depth); memset(art, 0, sizeof art);
    for (int v = 0; v < IH; v++) for (int u = 0; u < IW; u++)
        for (int z = 0; z < KA_D; z++) {
            int c = voxGet(v, KA_H - 1 - u, z);
            if (c) { face[v + 1][u + 1] = (unsigned char)c; depth[v + 1][u + 1] = (signed char)z; break; }
        }
    for (int v = 1; v <= IH; v++) for (int u = 1; u <= IW; u++)
        for (int q = 0; q < 4; q++) {                          // two by two: corners rounded off where the neighbors agree
            int du = q & 1 ? 1 : -1, dv = q & 2 ? 1 : -1;
            int side = face[v][u + du], up = face[v + dv][u], c = face[v][u], z = depth[v][u];
            if (side == up && side != face[v][u - du] && up != face[v - dv][u]) { c = side; z = depth[v][u + du]; }
            if (!c) continue;
            int k = 100, zs = depth[v][u + du], zu = depth[v + dv][u];
            if (!p[c].glow) {
                if (zu > z + 1) k += dv < 0 ? 14 : -18;        // an edge: lit above, dark below
                if (zs > z + 1) k += du < 0 ? 8 : -10;
                if (dv < 0 && zu + 1 < z) k -= 22;             // in the shadow of what stands in front
                if (du < 0 && zs + 1 < z) k -= 14;
            }
            unsigned char* o = art[(v - 1) * 2 + (q >> 1)][(u - 1) * 2 + (q & 1)];
            int g[3] = { p[c].r * k / 100, p[c].g * k / 100, p[c].b * k / 100 };
            for (int i = 0; i < 3; i++) o[i] = (unsigned char)(g[i] > 255 ? 255 : g[i]);
            o[3] = 255;
        }
    for (int s = 0; s < NUM_KEYPICS; s++) {
        int W = SIZE[s][0], H = SIZE[s][1], X, Y;
        at(s, w, &X, &Y);
        float f = (float)(IW * 2) / (W - 2), oy = (IH * 2 - (H - 2) * f) / 2;
        for (int y = 0; y < H - 2; y++) for (int x = 0; x < W - 2; x++) {      // the average of what each pixel covers
            float x0 = x * f, x1 = x0 + f, y0 = y * f + oy, y1 = y0 + f, sum[3] = { 0, 0, 0 }, a = 0;
            for (int j = (int)floorf(y0); j < y1; j++) for (int i = (int)x0; i < x1 && i < IW * 2; i++) {
                if (j < 0 || j >= IH * 2 || !art[j][i][3]) continue;
                float c = (fminf(x1, i + 1) - fmaxf(x0, i)) * (fminf(y1, j + 1) - fmaxf(y0, j));
                a += c;
                for (int q = 0; q < 3; q++) sum[q] += art[j][i][q] * c;
            }
            if (a < f * f * 0.42f) continue;
            unsigned char* o = pix[Y + 1 + y][X + 1 + x];
            float lift = s >= KEYPIC_MED ? 1.12f : 1.0f;                       // (small ones: a little brighter, they lose their glints)
            for (int q = 0; q < 3; q++) o[q] = (unsigned char)fminf(255, sum[q] / a * lift);
            o[3] = 255;
        }
        for (int y = Y; y < Y + H; y++) for (int x = X; x < X + W; x++) {      // the outline
            if (pix[y][x][3] == 255) continue;
            if ((x > X && pix[y][x - 1][3] == 255) || (x < X + W - 1 && pix[y][x + 1][3] == 255) || (y > Y && pix[y - 1][x][3] == 255) || (y < Y + H - 1 && pix[y + 1][x][3] == 255)) {
                pix[y][x][0] = 14; pix[y][x][1] = 12; pix[y][x][2] = 26; pix[y][x][3] = 254;
            }
        }
    }
}
const unsigned char* keyArtPixels(void) {
    memset(pix, 0, sizeof pix);
    for (int w = 0; w < NUM_KEYART; w++) paintKey(w);
    return &pix[0][0][0];
}

#ifndef SCENERY_PREVIEW
#include <3ds.h>
#include <citro2d.h>
static C3D_Tex tex;
static bool    ready;

static inline u32 swz(int x, int y) {
    u32 tile = ((y >> 3) * (KEYART_TEX >> 3) + (x >> 3)) << 6;
    return tile + ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}
void keyArtInit(void) {
    if (ready || !C3D_TexInit(&tex, KEYART_TEX, KEYART_TEX, GPU_RGBA5551)) return;
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    keyArtPixels();
    u16* dst = (u16*)tex.data;
    for (int y = 0; y < KEYART_TEX; y++) for (int x = 0; x < KEYART_TEX; x++) {
        const unsigned char* p = pix[y][x];
        dst[swz(x, y)] = (u16)((p[0] >> 3) << 11 | (p[1] >> 3) << 6 | (p[2] >> 3) << 1 | (p[3] ? 1 : 0));
    }
    C3D_TexFlush(&tex);
    ready = true;
}
void keyArtExit(void) {
    if (ready) C3D_TexDelete(&tex);
    ready = false;
}
void drawKeyPic(int world, int size, float x, float y, bool dim) {
    if (!ready || world < 0 || world >= NUM_KEYART || size < 0 || size >= NUM_KEYPICS) return;
    int sx, sy, w = SIZE[size][0], h = SIZE[size][1];
    at(size, world, &sx, &sy);
    Tex3DS_SubTexture s = { (u16)w, (u16)h, sx / (float)KEYART_TEX, 1.0f - sy / (float)KEYART_TEX, (sx + w) / (float)KEYART_TEX, 1.0f - (sy + h) / (float)KEYART_TEX };
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, dim ? C2D_Color32(136, 136, 156, 255) : C2D_Color32(255, 255, 255, 255), 1.0f);   // C2D_TintMult (set in fontInit): white = as painted
    C2D_DrawImageAt((C2D_Image){ &tex, &s }, x, y, 0, &t, 1, 1);
}
#endif
