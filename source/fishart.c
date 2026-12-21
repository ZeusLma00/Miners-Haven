// The 24 fish as voxel models (see fishart.h). Bodies are rounded hulls built
// from a few cross sections; fins, whiskers and each world's special parts are
// painted on top, letter by letter.
#include "fishart.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static FishArt A;
#define CZ 10                                          // the middle: z 9 and 10 are the center pair
#define ALL(x, y, z) for (int y = 0; y < FA_H; y++) for (int z = 0; z < FA_D; z++) for (int x = 0; x < FA_W; x++)

static void P(char c, int r, int g, int b, int glow) {
    A.pal[c - 'a' + 1] = (VoxCol){ (unsigned char)r, (unsigned char)g, (unsigned char)b, (unsigned char)glow };
}
static int  K(char c) { return c == '.' ? 0 : c - 'a' + 1; }
static void S(int x, int y, int z, char c) { voxSet(x, y, z, K(c)); }
static bool is(int x, int y, int z, char c) { return voxGet(x, y, z) == K(c); }
static void S2(int x, int y, int dz, char c) { S(x, y, CZ + dz, c); S(x, y, CZ - 1 - dz, c); }   // both sides, dz out from the middle
static unsigned hsh(int a, int b) {
    unsigned n = (unsigned)a * 374761393u + (unsigned)b * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return n ^ (n >> 16);
}

// A cross section: how far along (x), half height above / below the center line, half width, center line height
typedef struct { float x, up, down, w, cy; } Sec;
static void hullAt(const Sec* k, int n, float x, Sec* o) {
    int i = 0;
    while (i < n - 2 && x > k[i + 1].x) i++;
    float t = (x - k[i].x) / (k[i + 1].x - k[i].x);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    t = t * t * (3 - 2 * t) * 0.5f + t * 0.5f;
    o->up = k[i].up + (k[i + 1].up - k[i].up) * t;  o->down = k[i].down + (k[i + 1].down - k[i].down) * t;
    o->w = k[i].w + (k[i + 1].w - k[i].w) * t;      o->cy = k[i].cy + (k[i + 1].cy - k[i].cy) * t;
}
// The body: 'back' above, 'side' in the middle, 'belly' below
static void hull(const Sec* k, int n, char back, char side, char belly, float backAt, float bellyAt) {
    for (int x = (int)k[0].x; x < (int)ceilf(k[n - 1].x); x++) {
        Sec o; hullAt(k, n, x + 0.5f, &o);
        for (int y = 0; y < FA_H; y++) {
            float d = y + 0.5f - o.cy, h = d > 0 ? o.up : o.down;
            if (h <= 0 || fabsf(d) > h) continue;
            float hw = o.w * sqrtf(1 - (d / h) * (d / h));
            char c = d > 0 && d / h > backAt ? back : d < 0 && -d / h > bellyAt ? belly : side;
            for (int z = 0; z < FA_D; z++) if (fabsf(z + 0.5f - CZ) <= hw || (hw > 0.2f && (z == CZ || z == CZ - 1))) S(x, y, z, c);
        }
    }
}
// Letters onto a flat sheet at depth z (thin: 1 voxel, or 2 when mid). Row 0 = top at y; '.' leaves what's there
static void sheet(int x, int y, const char* const* rows, int n, bool thick) {
    for (int j = 0; j < n; j++)
        for (int i = 0; rows[j][i]; i++)
            if (rows[j][i] != '.') { S(x + i, y - j, CZ, rows[j][i]); if (thick) S(x + i, y - j, CZ - 1, rows[j][i]); }
}
#define SHEET(x, y, ...) do { static const char* const R_[] = { __VA_ARGS__ }; sheet(x, y, R_, sizeof R_ / sizeof *R_, true); } while (0)
#define THIN(x, y, ...)  do { static const char* const R_[] = { __VA_ARGS__ }; sheet(x, y, R_, sizeof R_ / sizeof *R_, false); } while (0)

static int outer(int x, int y) {                       // the outermost filled voxel, counted out from the middle (-1: none)
    for (int d = FA_D / 2 - 1; d >= 0; d--) if (voxGet(x, y, CZ + d)) return d;
    return -1;
}
static void skin(int x, int y, char c) { int d = outer(x, y); if (d >= 0) S2(x, y, d, c); }      // paint the side
// A pair of side fins: rows sweep back and out from the body
static void sideFin(int x, int y, int len, int drop, char c, char tip) {
    int d0 = outer(x, y); if (d0 < 0) d0 = 1;
    for (int i = 0; i < len; i++)
        for (int j = 0; j <= drop - (i * drop) / (len + 1); j++) S2(x - i, y - j - i / 3, d0 + 1 + i / 2, i >= len - 1 || j == drop - (i * drop) / (len + 1) ? tip : c);
}
static void eye(int x, int y, char iris) {             // 'k' pupil, 'l' the white of the eye / glint (every palette has both)
    int d = outer(x, y); if (d < 0) d = 1;
    for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++) { int e = outer(x + i, y + j); if (e >= 0 && (i || j)) { if (abs(i) + abs(j) == 1) S2(x + i, y + j, e, iris); } }
    S2(x, y, d, 'k'); S2(x + 1, y, outer(x + 1, y) < 0 ? d : outer(x + 1, y), 'k');
    S2(x + 1, y + 1, outer(x + 1, y + 1) < 0 ? d : outer(x + 1, y + 1), 'l');
    A.eyeX = x + 1.0f; A.eyeY = y + 0.5f; A.eyeZ = d + 1.0f;
}
static void neck(int x) {
    int y0 = -1, y1 = -1; float w = 1;
    for (int y = 0; y < FA_H; y++) { int d = outer(x, y); if (d >= 1) { if (y0 < 0) y0 = y; y1 = y; if (d + 1 > w) w = d + 1; } }
    if (y0 < 0) { y0 = 9; y1 = 13; }
    A.neckX = x + 0.5f; A.neckY = (y0 + y1 + 1) * 0.5f; A.neckUp = A.neckDown = (y1 + 1 - y0) * 0.5f; A.neckZ = w;
}
static void gill(int x, int y0, int y1, char c) { for (int y = y0; y <= y1; y++) skin(x - ((y == y0 || y == y1) ? 1 : 0), y, c); }
static void scales(char on, char c) {                  // a staggered scale pattern over one body color
    ALL(x, y, z) if (is(x, y, z, on) && ((x + (y & 1) * 2) % 4 == 0)) S(x, y, z, c);
}
static void specks(char on, char c, int one, int seed) { ALL(x, y, z) if (is(x, y, z, on) && hsh(x * 31 + y + seed, z) % (unsigned)one == 0) S(x, y, z, c); }

// A ray: a flat winged body (y is thin). wing[x] = half span
static void rayBody(const signed char* wing, int n, int x0, int y, char top, char edge, char belly) {
    for (int i = 0; i < n; i++)
        for (int z = 0; z < FA_D; z++) {
            float d = fabsf(z + 0.5f - CZ);
            if (d > wing[i]) continue;
            bool e = d > wing[i] - 1.2f;
            S(x0 + i, y, z, e ? edge : belly);
            if (!e) S(x0 + i, y + 1, z, top);
            if (d < wing[i] * 0.45f && i > 1 && i < n - 1) S(x0 + i, y + 2, z, top);
            if (d < wing[i] * 0.25f && i > 3 && i < n - 3) S(x0 + i, y + 3, z, top);
        }
}

static void common(int er, int eg, int eb) { P('k', 18, 18, 28, 0); P('l', 250, 250, 255, 0); P('j', er, eg, eb, 0); A.size = 0.029f; A.wag = FW_TAIL; A.flat = false; }

const FishArt* fishArtBuild(int sp) {
    memset(&A, 0, sizeof A);
    voxBegin(FA_W, FA_H, FA_D);
    common(235, 200, 90);
    switch (sp) {
    case 0: {   // Pebble Perch: a stocky river-stone fish, spiny back fin
        P('a', 104, 104, 118, 0); P('b', 150, 150, 165, 0); P('c', 206, 204, 200, 0); P('d', 84, 84, 98, 0); P('e', 178, 126, 92, 0); P('f', 206, 156, 116, 0);
        static const Sec k[] = { { 7, 1.6f, 1.6f, 1, 11.5f }, { 13, 4.5f, 3.6f, 2.6f, 11.5f }, { 21, 6, 5, 4, 11.5f }, { 28, 4.4f, 4.4f, 3.4f, 11.2f }, { 32, 1.7f, 2, 1.6f, 10.6f } };
        hull(k, 5, 'a', 'b', 'c', 0.55f, 0.5f);
        specks('b', 'a', 7, 3); specks('b', 'c', 11, 9); specks('a', 'd', 5, 1);
        for (int x = 13; x < 27; x += 4) for (int y = 11; y < 17; y++) { skin(x, y, 'd'); }        // perch bars
        SHEET(12, 20, ".....e..e.e...", "...e.e.ee.ee..", "..efeefeefee..", ".effeffeffefe.");
        SHEET(2, 15, "ee.....", "fee....", ".ffee..", "..ffee.", "..fffe.", "..ffee.", ".ffee..", "fee....", "ee.....");
        SHEET(15, 6, ".fff..", "..ff..", "..e...");
        sideFin(23, 9, 4, 3, 'f', 'e'); gill(25, 9, 14, 'd'); eye(28, 13, 'j'); S2(31, 10, 0, 'd'); S2(32, 10, 0, 'd');
        break; }
    case 1: {   // Leadfin Loach: long and low, a barbeled bottom feeder with a lead sheen
        P('a', 66, 74, 116, 0); P('b', 105, 115, 160, 0); P('c', 178, 184, 208, 0); P('d', 52, 58, 94, 0); P('e', 140, 150, 196, 0); P('f', 214, 180, 120, 0);
        static const Sec k[] = { { 5, 1.8f, 1.8f, 1, 11 }, { 12, 2.6f, 2.4f, 2, 11 }, { 22, 3.2f, 2.8f, 2.8f, 11 }, { 30, 3, 2.6f, 2.8f, 11 }, { 34, 1.6f, 1.6f, 1.7f, 10.2f } };
        hull(k, 5, 'a', 'b', 'c', 0.4f, 0.45f);
        for (int x = 7; x < 28; x++) { skin(x, 11, (x / 3) & 1 ? 'd' : 'b'); if (x % 5 < 3) skin(x, 13, 'd'); }
        SHEET(1, 14, "de...", "dee..", ".eee.", ".eed.", ".eee.", "dee..", "de...");
        SHEET(14, 16, "..de..", ".deee.", "deeeee");
        SHEET(12, 8, "eeee", ".dee", "..d.");
        sideFin(26, 9, 5, 2, 'e', 'd');
        for (int i = 0; i < 3; i++) { S2(33 + (i > 1), 8 - i, 1, 'f'); S2(32, 8 - i, 2, 'f'); }      // barbels
        gill(28, 9, 13, 'd'); eye(30, 12, 'j');
        break; }
    case 2: {   // Ruby Minnow: little, quick, a row of cut rubies down its side
        P('a', 150, 24, 44, 0); P('b', 235, 60, 70, 0); P('c', 255, 190, 180, 0); P('d', 255, 120, 130, 1); P('e', 200, 40, 60, 0); P('f', 255, 214, 214, 1);
        static const Sec k[] = { { 9, 1.4f, 1.4f, 1, 11.5f }, { 14, 3, 2.8f, 1.9f, 11.5f }, { 21, 4, 3.8f, 2.6f, 11.5f }, { 27, 3, 3, 2.2f, 11.5f }, { 30, 1.4f, 1.4f, 1.2f, 11.3f } };
        hull(k, 5, 'a', 'b', 'c', 0.5f, 0.5f);
        for (int x = 11; x < 24; x++) { skin(x, 11, x % 3 == 1 ? 'f' : 'd'); if (x % 3 == 1) { skin(x, 12, 'd'); skin(x, 10, 'd'); } }
        SHEET(3, 16, "ee.....", "bee....", ".bbe...", "..dbbe.", "..dbbbe", "..dbbe.", ".bbe...", "bee....", "ee.....");
        SHEET(17, 17, ".be...", ".bbe..", "dbbbe.");
        SHEET(17, 8, "dbbe.", ".be..");
        sideFin(23, 10, 3, 2, 'e', 'd'); eye(26, 12, 'j'); A.size = 0.025f;
        break; }
    case 3: {   // Steel Trout: brushed-steel plates, riveted seams, a blue-tempered back
        P('a', 92, 116, 158, 0); P('b', 176, 188, 208, 0); P('c', 226, 232, 240, 0); P('d', 122, 132, 152, 0); P('e', 240, 246, 255, 1); P('f', 104, 146, 210, 0);
        static const Sec k[] = { { 6, 1.7f, 1.7f, 1, 11.5f }, { 12, 3.4f, 3, 2.2f, 11.5f }, { 20, 4.6f, 4.2f, 3.4f, 11.5f }, { 28, 3.8f, 3.6f, 3, 11.4f }, { 34, 1.4f, 1.8f, 1.5f, 10.6f } };
        hull(k, 5, 'a', 'b', 'c', 0.45f, 0.5f);
        for (int x = 9; x < 27; x += 5) for (int y = 8; y < 16; y++) skin(x, y, (y & 1) ? 'd' : 'e');     // plate seams + rivets
        for (int x = 8; x < 30; x++) if (outer(x, 11) > 0 && x % 5 != 4) skin(x, 11, 'f');
        SHEET(1, 17, "ff....", "bff...", "dbbf..", ".dbbf.", "..dbbf", "..dbbf", "..dbbf", ".dbbf.", "dbbf..", "bff...", "ff....");
        SHEET(17, 18, "...ff.", "..fbbf", ".fbdbb", "fbbdbb"); SHEET(10, 16, "ff.", ".fb");
        SHEET(13, 8, "bdbf", ".bbf", "..f."); sideFin(25, 9, 5, 2, 'd', 'f');
        gill(27, 8, 14, 'd'); eye(30, 12, 'j'); for (int x = 31; x < 34; x++) skin(x, 10, 'd');
        A.size = 0.031f;
        break; }
    case 4: {   // Glow Eel: a dark eel with light cells down both flanks
        P('a', 22, 64, 48, 0); P('b', 34, 104, 66, 0); P('c', 130, 240, 100, 1); P('d', 210, 255, 170, 1); P('e', 16, 46, 38, 0); P('f', 70, 170, 84, 0);
        static const Sec k[] = { { 1, 0.8f, 0.8f, 0.6f, 14 }, { 8, 1.8f, 1.8f, 1.3f, 9.5f }, { 16, 2.5f, 2.4f, 1.9f, 12.5f }, { 24, 2.6f, 2.5f, 2.2f, 10.5f }, { 30, 2.8f, 2.4f, 2.3f, 12 }, { 35, 1.3f, 1.4f, 1.5f, 11.6f } };
        hull(k, 6, 'a', 'b', 'f', 0.45f, 0.6f);
        for (int x = 3; x < 30; x++) { Sec o; hullAt(k, 6, x + 0.5f, &o); int y = (int)o.cy; if (x % 4 != 0) skin(x, y, x % 4 == 2 ? 'd' : 'c');
            S(x, (int)(o.cy + o.up) + 1, CZ, x % 3 ? 'f' : 'c'); S(x, (int)(o.cy + o.up) + 1, CZ - 1, x % 3 ? 'f' : 'c');
            if (x < 22) { S(x, (int)(o.cy - o.down) - 1, CZ, 'e'); S(x, (int)(o.cy - o.down) - 1, CZ - 1, 'e'); } }
        P('j', 255, 240, 120, 1); eye(31, 13, 'j'); for (int x = 32; x < 35; x++) skin(x, 11, 'e'); sideFin(27, 11, 3, 2, 'f', 'c');
        A.wag = FW_EEL; A.size = 0.032f;
        break; }
    case 5: {   // Dragon Koi: horned, whiskered, white with crimson-violet patches and flowing fins
        P('a', 236, 226, 232, 0); P('b', 230, 70, 180, 0); P('c', 250, 246, 246, 0); P('d', 168, 30, 120, 0); P('e', 255, 150, 220, 0); P('f', 255, 214, 110, 1);
        static const Sec k[] = { { 8, 1.7f, 1.7f, 1.1f, 11.5f }, { 14, 3.8f, 3.4f, 2.6f, 11.5f }, { 21, 5, 4.4f, 3.8f, 11.5f }, { 28, 4, 3.8f, 3.4f, 11.5f }, { 32, 2, 2.2f, 2, 11 } };
        hull(k, 5, 'b', 'a', 'c', 0.35f, 0.5f);
        ALL(x, y, z) if (is(x, y, z, 'a') && (hsh(x / 5, y / 4 + (z >= CZ) * 7) % 3) == 0) S(x, y, z, 'b');
        scales('b', 'd');
        for (int x = 10; x < 27; x += 2) { Sec o; hullAt(k, 5, x + 0.5f, &o); int y = (int)(o.cy + o.up); S2(x, y, 0, 'f'); S2(x, y + 1, 0, x % 4 ? 'd' : 'f'); }   // dragon ridge
        SHEET(0, 18, "bb.......", "ebb......", ".eebb....", "..eebbd..", "...eebbdd", "...eebbdd", "...eebbdd", "..eebbd..", ".eebb....", "ebb......", "bb.......", "b........");
        SHEET(14, 7, "beeb.", ".beeb", "..be.", "...b.");
        sideFin(24, 9, 7, 4, 'e', 'b'); gill(27, 8, 14, 'd'); eye(29, 13, 'j');
        for (int i = 0; i < 4; i++) { S2(27 - i, 16 + i / 2, 2, 'f'); S2(33 + (i > 0) - (i > 2), 9 - i, 2 + i / 2, 'f'); }                                         // horns, whiskers
        A.size = 0.033f;
        break; }
    case 6: {   // Golden Carp: big coin scales and a crown of a back fin
        P('a', 206, 150, 30, 0); P('b', 255, 215, 60, 0); P('c', 255, 240, 170, 0); P('d', 228, 176, 40, 0); P('e', 255, 250, 200, 1); P('f', 226, 60, 70, 1);
        static const Sec k[] = { { 7, 1.9f, 1.9f, 1.2f, 11 }, { 13, 5, 4, 2.8f, 11 }, { 20, 7, 5.6f, 4.6f, 11 }, { 27, 5.6f, 5, 4.2f, 11 }, { 32, 2.4f, 2.8f, 2.4f, 10 } };
        hull(k, 5, 'a', 'b', 'c', 0.6f, 0.55f);
        ALL(x, y, z) if (is(x, y, z, 'b') && x < 26) { int m = (x + ((y / 3) & 1) * 2) % 4; if (y % 3 == 0 || m == 0) S(x, y, z, 'd'); else if (m == 2 && y % 3 == 2) S(x, y, z, 'e'); }
        SHEET(13, 21, "e...e...e...e", "b...f...b...f", "bb.bbb.bbb.bb", "abababababab.", ".ababababab..");
        SHEET(1, 17, "ab.....", "abb....", ".abbb..", "..dbbb.", "..dbbbb", "..dbbbb", "..dbbb.", ".abbb..", "abb....", "ab.....");
        SHEET(14, 5, "abba.", ".abba", "..ab."); sideFin(24, 8, 5, 3, 'd', 'a'); gill(26, 7, 14, 'a'); eye(28, 13, 'e');
        for (int i = 0; i < 3; i++) S2(33, 7 - i, 1, 'a');
        A.size = 0.034f;
        break; }
    case 7: {   // Moonfin: a round moon of a fish, a glowing crescent on its side, tall sails
        P('a', 120, 142, 216, 0); P('b', 175, 195, 255, 0); P('c', 222, 232, 255, 0); P('d', 92, 108, 180, 0); P('e', 250, 252, 255, 1); P('f', 150, 172, 244, 0);
        static const Sec k[] = { { 8, 1.8f, 1.8f, 1, 11.5f }, { 13, 6, 6, 1.9f, 11.5f }, { 20, 7.6f, 7.6f, 2.9f, 11.5f }, { 27, 5.6f, 5.6f, 2.5f, 11.5f }, { 31, 1.8f, 1.8f, 1.4f, 11.5f } };
        hull(k, 5, 'a', 'b', 'c', 0.7f, 0.7f);
        ALL(x, y, z) if (is(x, y, z, 'b')) { float dx = x - 18.5f, dy = y - 11.5f, d = dx * dx + dy * dy, ex = x - 20.8f, e = ex * ex + (dy - 0.8f) * (dy - 0.8f);
            if (d < 26 && e > 20) S(x, y, z, 'e'); else if (hsh(x, y) % 19 == 0) S(x, y, z, 'd'); }                                                                // the crescent, craters
        SHEET(9, 23, "...f.......", "...ff......", "..dffc.....", "..dfffc....", "...dffffc..", "....dffffc.");
        SHEET(9, 5,  "....dffffc.", "...dffffc..", "..dfffc....", "..dffc.....", "...ff......", "...f.......");
        SHEET(3, 15, "ff...", "dff..", ".dff.", "..dff", "..dff", ".dff.", "dff..", "ff...");
        sideFin(24, 10, 4, 3, 'f', 'c'); eye(27, 13, 'e'); A.size = 0.031f;
        break; }
    case 8: {   // Lantern Eel: near black, carrying its own brass lantern on a stalk
        P('a', 52, 44, 70, 0); P('b', 78, 66, 100, 0); P('c', 124, 104, 140, 0); P('d', 255, 220, 110, 1); P('e', 255, 250, 210, 1); P('f', 178, 128, 60, 0);
        static const Sec k[] = { { 1, 0.8f, 0.8f, 0.6f, 8 }, { 8, 1.9f, 1.8f, 1.3f, 12 }, { 15, 2.5f, 2.4f, 1.9f, 9 }, { 22, 2.7f, 2.6f, 2.2f, 10.5f }, { 27, 3.2f, 2.8f, 2.7f, 9.5f }, { 32, 1.6f, 1.9f, 1.8f, 9 } };
        hull(k, 6, 'a', 'b', 'c', 0.4f, 0.5f);
        for (int x = 3; x < 25; x++) { Sec o; hullAt(k, 6, x + 0.5f, &o); if (x % 5 == 0) { skin(x, (int)o.cy, 'd'); } int y = (int)(o.cy + o.up) + 1; S2(x, y, 0, 'b'); if (x % 2) S2(x, y + 1, 0, 'a'); }
        static const signed char ST[8][2] = { { 26, 13 }, { 26, 14 }, { 27, 15 }, { 28, 16 }, { 29, 17 }, { 30, 17 }, { 31, 17 }, { 32, 16 } };
        for (int i = 0; i < 8; i++) S2(ST[i][0], ST[i][1], 0, 'f');
        for (int y = 11; y < 16; y++) for (int z = CZ - 2; z < CZ + 2; z++) for (int x = 30; x < 34; x++) S(x, y, z, y == 15 || y == 11 ? 'f' : (x == 31 || x == 32) ? 'e' : 'd');   // the lantern
        P('j', 255, 214, 90, 1); eye(28, 10, 'j'); for (int x = 29; x < 32; x += 2) S2(x, 8, outer(x, 8) < 0 ? 1 : outer(x, 8), 'l');
        A.wag = FW_EEL; A.size = 0.032f;
        break; }
    case 9: {   // Ghost Pike: long-jawed and see-through pale, bones showing, tattered fins
        P('a', 168, 190, 214, 0); P('b', 206, 224, 240, 0); P('c', 238, 246, 255, 0); P('d', 132, 156, 188, 0); P('e', 120, 235, 255, 1); P('f', 250, 254, 255, 1);
        static const Sec k[] = { { 5, 1.6f, 1.6f, 1, 11.5f }, { 11, 2.9f, 2.8f, 2, 11.5f }, { 20, 3.4f, 3.2f, 2.6f, 11.5f }, { 26, 2.8f, 2.8f, 2.3f, 11.5f }, { 30, 1.4f, 1.8f, 1.8f, 11.2f }, { 36, 0.8f, 1.2f, 1.3f, 10.8f } };
        hull(k, 6, 'a', 'b', 'c', 0.5f, 0.5f);
        for (int x = 8; x < 25; x++) skin(x, 11, 'f');
        for (int x = 9; x < 24; x += 3) for (int j = 1; j < 3; j++) { skin(x - j / 2, 11 + j, 'f'); skin(x - j / 2, 11 - j, 'f'); }                                  // spine + ribs
        THIN(0, 18, "b......", ".ab....", "bba....", ".abb...", "..abbd.", "...abbd", "..babbd", "..abbd.", ".abb...", "ba.b...", ".b.....", "b......");
        THIN(9, 18, "b..b.b..", ".ab.abb.", ".abbabbd", "..abbbbd"); THIN(9, 8, "abbbd.", ".ab.b.", ".b..b.", "....b.");
        sideFin(23, 10, 5, 2, 'a', 'c'); for (int x = 30; x < 36; x++) { skin(x, 11, 'd'); if (x % 2) S2(x, 10, outer(x, 10) < 0 ? 0 : outer(x, 10), 'f'); }
        P('j', 120, 235, 255, 1); eye(27, 13, 'j'); S2(27, 13, outer(27, 13), 'e'); S2(28, 13, outer(28, 13), 'f'); A.size = 0.034f;
        break; }
    case 10: {  // Gilded Goby: blunt, big-eyed, plated in coins
        P('a', 200, 128, 20, 0); P('b', 255, 195, 40, 0); P('c', 255, 232, 150, 0); P('d', 255, 246, 190, 1); P('e', 168, 100, 16, 0); P('f', 235, 160, 30, 0);
        static const Sec k[] = { { 9, 1.8f, 1.8f, 1.2f, 10.5f }, { 15, 3.2f, 3, 2.6f, 10.5f }, { 23, 4.6f, 3.8f, 4, 10.5f }, { 29, 4.4f, 3.6f, 4.2f, 10.5f }, { 32, 2.6f, 2.6f, 3, 10 } };
        hull(k, 5, 'a', 'b', 'c', 0.55f, 0.5f);
        for (int i = 0; i < 4; i++) { int cx = 12 + i * 4, cy = 11 - (i & 1) * 2; for (int j = -1; j <= 1; j++) for (int q = -1; q <= 1; q++) skin(cx + q, cy + j, !j && !q ? 'e' : abs(j) + abs(q) == 1 ? 'd' : 'f'); }   // coins
        SHEET(14, 17, ".a.a.a.", ".babab.", "fbfbfbf", "fbfbfbf"); SHEET(3, 14, ".ffb..", "ffbbb.", "fbfbbb", "fbfbbb", "fbfbbb", "ffbbb.", ".ffb..");
        sideFin(24, 9, 6, 4, 'f', 'a'); eye(28, 14, 'd'); S2(29, 15, 2, 'k'); for (int x = 30; x < 33; x++) skin(x, 9, 'e'); A.size = 0.026f;
        break; }
    case 11: {  // Starfall Ray: ember wings, a burning star for a tail tip
        P('a', 196, 84, 70, 0); P('b', 255, 140, 100, 0); P('c', 255, 214, 170, 0); P('d', 255, 240, 160, 1); P('e', 255, 170, 60, 1); P('f', 140, 50, 60, 0);
        static const signed char w[20] = { 2, 3, 5, 6, 8, 9, 9, 10, 10, 10, 9, 9, 8, 7, 6, 5, 4, 3, 3, 2 };
        rayBody(w, 20, 14, 10, 'b', 'e', 'c');
        ALL(x, y, z) if (is(x, y, z, 'b')) { int q = hsh(x * 7, z) % 11; if (q == 0) S(x, y, z, 'd'); else if (q < 3) S(x, y, z, 'a'); }
        for (int x = 4; x < 15; x++) { S2(x, 11, 0, x & 1 ? 'f' : 'a'); if (x > 9) S2(x, 12, 0, 'a'); }
        for (int z = -3; z <= 3; z++) for (int x = -3; x <= 3; x++) if (abs(x) + abs(z) <= 3 && (abs(x) < 2 || abs(z) < 1 || abs(x) + abs(z) < 3)) S(3 + x, 11, CZ + z, abs(x) + abs(z) < 2 ? 'd' : 'e');
        S(3, 12, CZ, 'd'); S(3, 10, CZ, 'd');
        for (int s = 0; s < 2; s++) { S2(29, 13, 2, 'k'); S2(30, 13, 2, 'k'); S2(30, 14, 2, 'l'); S2(29, 14, 2, 'j'); }
        A.eyeX = 30; A.eyeY = 13.7f; A.eyeZ = 3; A.wag = FW_RAY; A.flat = true; A.size = 0.034f;
        break; }
    // ---- Crimson World ----
    case 12: {  // Ember Chub: a lump of hot coal with fins, cracks glowing through
        P('a', 58, 40, 44, 0); P('b', 170, 58, 38, 0); P('c', 240, 150, 80, 0); P('d', 255, 150, 40, 1); P('e', 255, 226, 110, 1); P('f', 112, 40, 38, 0);
        static const Sec k[] = { { 7, 2, 2, 1.3f, 11 }, { 12, 4.6f, 4.2f, 3, 11 }, { 20, 6.4f, 5.8f, 5, 11 }, { 28, 5, 5, 4.4f, 11 }, { 32, 2.4f, 3, 2.6f, 10.2f } };
        hull(k, 5, 'a', 'b', 'c', 0.35f, 0.55f);
        ALL(x, y, z) { int v = voxGet(x, y, z); if ((v == K('a') || v == K('b')) && x < 27) { int q = (x * 2 + y * 3 + (int)(hsh(x / 3, y / 3) % 5)) % 11; if (q == 0) S(x, y, z, 'e'); else if (q == 1 || q == 10) S(x, y, z, 'd'); else if (v == K('b') && q == 5) S(x, y, z, 'f'); } }
        SHEET(12, 20, "...d...e..d.", "..de..dd.de.", ".ade.adeade.", "aabdaabdabd."); SHEET(1, 16, "de.....", "edd....", ".eddb..", "..eddba", "..eddba", "..eddba", ".eddb..", "edd....", "de.....");
        SHEET(15, 5, "bdd.", ".bde", "..e."); sideFin(24, 9, 5, 3, 'b', 'd'); gill(26, 7, 14, 'a'); P('j', 255, 210, 80, 1); eye(28, 13, 'j'); for (int x = 30; x < 33; x++) skin(x, 9, 'a');
        break; }
    case 13: {  // Magmafin Eel: plates of cooled rock, lava in the joints, a crest of flame
        P('a', 44, 34, 42, 0); P('b', 70, 50, 56, 0); P('c', 255, 110, 40, 1); P('d', 255, 190, 60, 1); P('e', 255, 245, 170, 1); P('f', 196, 44, 34, 0);
        static const Sec k[] = { { 1, 0.9f, 0.9f, 0.7f, 8.5f }, { 7, 2, 1.9f, 1.5f, 11 }, { 14, 2.8f, 2.6f, 2.2f, 8.5f }, { 21, 3, 2.8f, 2.5f, 11 }, { 28, 3.4f, 3, 2.9f, 9.5f }, { 35, 1.6f, 1.8f, 1.8f, 9.4f } };
        hull(k, 6, 'a', 'b', 'f', 0.3f, 0.55f);
        for (int x = 2; x < 30; x++) { Sec o; hullAt(k, 6, x + 0.5f, &o);
            if (x % 4 == 1) for (int y = 0; y < FA_H; y++) for (int z = 0; z < FA_D; z++) if (voxGet(x, y, z)) S(x, y, z, y > o.cy ? 'c' : 'd');
            int y = (int)(o.cy + o.up) + 1, h = 1 + (x * 5 % 7) / 2; for (int j = 0; j < h && x < 27; j++) S2(x, y + j, 0, j == 0 ? 'c' : j == 1 ? 'd' : 'e'); }
        P('j', 255, 230, 90, 1); eye(30, 11, 'j'); for (int x = 29; x < 35; x++) { skin(x, 9, 'c'); if (x % 2) skin(x, 8, 'e'); } sideFin(26, 9, 4, 3, 'c', 'd');
        A.wag = FW_EEL; A.size = 0.034f;
        break; }
    case 14: {  // Cinder Lionfish: striped, and every spine ends in a live ember
        P('a', 120, 22, 34, 0); P('b', 226, 80, 52, 0); P('c', 255, 226, 196, 0); P('d', 255, 170, 60, 1); P('e', 255, 244, 170, 1); P('f', 78, 16, 30, 0);
        static const Sec k[] = { { 9, 1.7f, 1.7f, 1.2f, 10.5f }, { 14, 3.6f, 3.2f, 2.5f, 10.5f }, { 21, 4.8f, 4.2f, 3.6f, 10.5f }, { 28, 4, 3.6f, 3.2f, 10.5f }, { 33, 1.8f, 2.2f, 2, 9.8f } };
        hull(k, 5, 'b', 'b', 'c', 0.9f, 0.7f);
        ALL(x, y, z) if (is(x, y, z, 'b') || is(x, y, z, 'c')) { int q = (x + (y > 10 ? (y - 10) / 2 : 0)) % 5; if (q == 0) S(x, y, z, 'c'); else if (q == 2) S(x, y, z, 'a'); }
        for (int i = 0; i < 6; i++) { int x = 13 + i * 3, h = 22 - (i > 3 ? (i - 3) * 2 : (3 - i)); for (int y = 14; y <= h; y++) { int xx = x - (y - 14) / 3; S2(xx, y, 0, y == h ? 'e' : y > h - 2 ? 'd' : (y & 1) ? 'c' : 'a'); if (y < h - 3) S2(xx + 1, y, 0, 'b'); } }   // the spines
        for (int i = 0; i < 5; i++) for (int j = 0; j < 8 - i; j++) S2(24 - i * 2 - j / 2, 10 - i / 2 + (i < 2 ? j / 2 : -j / 3), 4 + j * 5 / 8, j == 7 - i ? 'e' : j == 6 - i ? 'd' : (j & 1) ? 'c' : 'b');   // fanned side fins
        SHEET(2, 15, ".de....", "dbbc...", ".dabbc.", "ebbabbc", "dbbabbc", "ebbabbc", ".dabbc.", "dbbc...", ".de....");
        SHEET(13, 7, "acbb.", "dacb.", "edac.", ".ed.."); P('j', 255, 200, 80, 1); eye(28, 12, 'j'); S2(30, 14, 1, 'd'); S2(30, 15, 1, 'e'); for (int x = 31; x < 34; x++) skin(x, 9, 'f');
        A.size = 0.034f;
        break; }
    // ---- Frost World ----
    case 15: {  // Rimefin Smelt: a slim sliver of ice, frost needles for fins
        P('a', 112, 164, 214, 0); P('b', 176, 214, 240, 0); P('c', 236, 248, 255, 0); P('d', 250, 254, 255, 1); P('e', 142, 206, 246, 0); P('f', 84, 130, 188, 0);
        static const Sec k[] = { { 7, 1.3f, 1.3f, 0.9f, 11.5f }, { 13, 2.6f, 2.5f, 1.7f, 11.5f }, { 21, 3.3f, 3.2f, 2.3f, 11.5f }, { 29, 2.6f, 2.6f, 2.1f, 11.5f }, { 34, 1.1f, 1.3f, 1.2f, 11 } };
        hull(k, 5, 'a', 'b', 'c', 0.4f, 0.4f);
        for (int x = 9; x < 27; x++) { skin(x, 12, x % 4 == 3 ? 'd' : 'e'); if (x % 4 == 3) { skin(x, 13, 'd'); skin(x, 11, 'd'); } }                             // little snow stars
        SHEET(1, 17, "d......", ".ce....", "dcee...", ".dceeb.", "..dceeb", "..dceeb", ".dceeb.", "dcee...", ".ce....", "d......");
        SHEET(15, 18, "d..d..d..", "c..c.dc..", "e.dc.ce.d", "ecceecece"); SHEET(15, 8, "ceceec", ".ed.ed", "..d..d"); sideFin(25, 10, 4, 2, 'e', 'd');
        gill(27, 9, 14, 'f'); P('j', 220, 240, 255, 0); eye(29, 12, 'j'); A.size = 0.028f;
        break; }
    case 16: {  // Aurora Pike: the northern lights ripple down a midnight-blue hunter
        P('a', 30, 48, 92, 0); P('b', 44, 78, 130, 0); P('c', 196, 220, 240, 0); P('d', 110, 255, 190, 1); P('e', 100, 210, 255, 1); P('f', 196, 130, 255, 1);
        static const Sec k[] = { { 5, 1.7f, 1.7f, 1.1f, 11.5f }, { 11, 3.2f, 3, 2.2f, 11.5f }, { 20, 3.8f, 3.6f, 3, 11.5f }, { 27, 3, 3, 2.6f, 11.5f }, { 31, 1.7f, 2, 2, 11.2f }, { 36, 0.9f, 1.3f, 1.4f, 10.8f } };
        hull(k, 6, 'a', 'b', 'c', 0.45f, 0.55f);
        for (int x = 7; x < 29; x++) { int y = 11 + (int)lroundf(1.3f * sinf(x * 0.7f)); skin(x, y, 'd'); skin(x, y + 1, 'e'); if (x % 3) skin(x, y + 2, 'f'); }                 // the ribbon
        SHEET(0, 17, "ff.....", "eff....", "deeb...", ".deebb.", "..deebb", "..deebb", "..deebb", ".deebb.", "deeb...", "eff....", "ff.....");
        SHEET(9, 19, "...f.ff.", "..ff.fee", ".feefeed", "beedeedb", "bbebbebb"); SHEET(9, 8, "bdebb.", ".eeb..", ".ff...", "f....."); sideFin(24, 9, 5, 3, 'b', 'e');
        gill(26, 8, 14, 'a'); P('j', 160, 255, 220, 1); eye(28, 13, 'j'); for (int x = 30; x < 36; x++) skin(x, 11, x % 2 ? 'a' : 'c'); A.size = 0.035f;
        break; }
    case 17: {  // Crystal Sturgeon: an armored old giant, a ridge of blue crystals down its back
        P('a', 86, 104, 140, 0); P('b', 134, 154, 188, 0); P('c', 216, 226, 238, 0); P('d', 90, 170, 255, 1); P('e', 190, 236, 255, 1); P('f', 60, 74, 108, 0);
        static const Sec k[] = { { 5, 1.5f, 1.5f, 1.1f, 11 }, { 12, 3.2f, 2.8f, 2.4f, 10.5f }, { 21, 4.4f, 3.6f, 3.6f, 10 }, { 28, 3.4f, 3, 3.2f, 9.8f }, { 32, 1.6f, 1.6f, 2.1f, 9.4f }, { 36, 0.7f, 0.8f, 1.2f, 9.8f } };
        hull(k, 6, 'a', 'b', 'c', 0.4f, 0.4f);
        for (int x = 7; x < 28; x += 3) { Sec o; hullAt(k, 6, x + 0.5f, &o); skin(x, (int)o.cy, 'c'); skin(x + 1, (int)o.cy, 'f'); skin(x, (int)o.cy - 1, 'f'); }                   // armor scutes
        for (int i = 0; i < 6; i++) { int x = 9 + i * 3; Sec o; hullAt(k, 6, x + 0.5f, &o); int y = (int)(o.cy + o.up), h = 2 + (i == 2 || i == 3 ? 3 : i == 1 || i == 4 ? 2 : 0);
            for (int j = 0; j <= h; j++) { S2(x - j / 3, y + j, 0, j == h ? 'e' : 'd'); if (j < h - 1) { S2(x + 1 - j / 3, y + j, 0, 'd'); S2(x - j / 3, y + j, 1, j ? 'd' : 'e'); } } }   // the crystals
        SHEET(0, 19, "ff......", ".fbb....", "..fbbb..", "...fabb.", "...fabbb", "....abbb", "...fabb.", "..fbb...", "..ff....");
        SHEET(9, 7, "abbf", ".af.", ".f.."); sideFin(26, 8, 6, 2, 'a', 'c'); for (int i = 0; i < 3; i++) { S2(32, 7 - i, 1, 'c'); S2(33, 7 - i, 0, 'c'); }
        P('j', 190, 236, 255, 1); eye(29, 11, 'j'); A.size = 0.038f;
        break; }
    // ---- Fungal World ----
    case 18: {  // Sporecap Carp: mossy scales, and it really does have mushrooms growing on it
        P('a', 84, 128, 52, 0); P('b', 135, 195, 70, 0); P('c', 226, 226, 170, 0); P('d', 212, 66, 72, 0); P('e', 255, 244, 226, 0); P('f', 62, 96, 44, 0); P('g', 236, 220, 190, 0);
        static const Sec k[] = { { 7, 1.8f, 1.8f, 1.2f, 9.5f }, { 13, 4, 3.8f, 2.8f, 9.5f }, { 21, 5.2f, 4.8f, 4.2f, 9.5f }, { 28, 4.4f, 4.2f, 3.8f, 9.5f }, { 32, 2, 2.4f, 2.2f, 8.8f } };
        hull(k, 5, 'a', 'b', 'c', 0.5f, 0.55f); scales('b', 'a'); specks('a', 'f', 4, 5);
        static const signed char MU[3][4] = { { 13, 13, 2, 3 }, { 19, 14, 3, 4 }, { 25, 13, 1, 2 } };                                                            // x, y, stalk, cap radius
        for (int i = 0; i < 3; i++) { int mx = MU[i][0], my = MU[i][1], st = MU[i][2], r = MU[i][3];
            for (int j = 0; j < st; j++) for (int z = -1; z < 1; z++) { S(mx, my + j, CZ + z, 'g'); S(mx + 1, my + j, CZ + z, 'g'); }
            for (int j = 0; j < 3; j++) for (int x = -r; x <= r; x++) for (int z = -r; z <= r; z++) { float q = r + 0.4f - j * 0.9f; if (q > 0 && x * x + z * z <= q * q) S(mx + (x > 0 ? x : x), my + st + j, CZ + z, (hsh(x * 3 + i, z * 5 + j) % 6) == 0 ? 'e' : 'd'); } }
        SHEET(1, 14, "bf.....", "bbf....", ".abb...", "..abbb.", "..fabbb", "..abbb.", ".abb...", "bbf....", "bf.....");
        SHEET(14, 5, "abbf.", ".abf.", "..f.."); sideFin(24, 7, 5, 3, 'b', 'f'); gill(26, 6, 12, 'f'); eye(28, 11, 'j'); for (int x = 30; x < 33; x++) skin(x, 8, 'f');
        A.size = 0.032f;
        break; }
    case 19: {  // Venomfin Ray: toxic warning rings and a dripping stinger
        P('a', 74, 120, 44, 0); P('b', 116, 168, 66, 0); P('c', 212, 232, 160, 0); P('d', 210, 255, 90, 1); P('e', 84, 44, 110, 0); P('f', 160, 90, 200, 0);
        static const signed char w[20] = { 1, 3, 4, 6, 8, 9, 10, 10, 10, 10, 10, 9, 9, 8, 7, 6, 5, 4, 3, 2 };
        rayBody(w, 20, 14, 10, 'b', 'e', 'c'); specks('b', 'a', 5, 2);
        static const signed char RG[5][2] = { { 19, 0 }, { 23, 5 }, { 23, -5 }, { 26, 0 }, { 18, 5 } };
        for (int i = 0; i < 6; i++) { int cx = i < 5 ? RG[i][0] : 18, cz = i < 5 ? RG[i][1] : -5;
            for (int x = -2; x <= 2; x++) for (int z = -2; z <= 2; z++) { int q = x * x + z * z; if (q > 5) continue; for (int y = 13; y > 9; y--) if (voxGet(cx + x, y, CZ + cz + z)) { S(cx + x, y, CZ + cz + z, q <= 1 ? 'd' : 'e'); break; } } }
        for (int x = 1; x < 15; x++) { S2(x, 11 + (x < 6 ? (6 - x) / 2 : 0), 0, x % 3 ? 'e' : 'f'); if (x > 8) S2(x, 12, 0, 'a'); }
        S2(0, 14, 0, 'd'); S2(1, 15, 0, 'd'); S2(2, 14, 0, 'd'); S2(3, 14, 1, 'f');
        S2(29, 13, 2, 'k'); S2(30, 13, 2, 'k'); S2(30, 14, 2, 'l'); S2(29, 14, 2, 'd');
        A.eyeX = 30; A.eyeY = 13.7f; A.eyeZ = 3; A.wag = FW_RAY; A.flat = true; A.size = 0.034f;
        break; }
    case 20: {  // Puffcap Blowfish: a toadstool that decided to be a fish
        P('a', 206, 48, 58, 0); P('b', 240, 222, 186, 0); P('c', 252, 246, 232, 0); P('d', 255, 250, 240, 0); P('e', 188, 160, 112, 0); P('f', 170, 255, 120, 1);
        static const Sec k[] = { { 8, 1.6f, 1.6f, 1.2f, 11 }, { 11, 5, 5, 4.6f, 11 }, { 20, 9, 8.6f, 8, 11 }, { 28, 6.6f, 6.4f, 6, 11 }, { 32, 2.2f, 2.4f, 2.4f, 10.5f } };
        hull(k, 5, 'a', 'b', 'c', 0.12f, 0.5f);
        ALL(x, y, z) if (is(x, y, z, 'a')) { int cx = x / 5, cz = z / 5, cy = y / 5; float dx = x % 5 - 2, dz = z % 5 - 2, dy = y % 5 - 2; if ((hsh(cx + cy * 9, cz) & 1) && dx * dx + dz * dz + dy * dy < 4.2f) S(x, y, z, 'd'); }          // white cap spots
        ALL(x, y, z) if (is(x, y, z, 'b') && (y == 11 || y == 10) && ((x ^ z) & 1)) S(x, y, z, 'e');                                                            // gills under the cap
        for (int i = 0; i < 15; i++) { float an = i * 2.39996f, up = -0.9f + (i % 5) * 0.28f, c = sqrtf(1 - up * up); int x = (int)(19.5f + cosf(an) * c * 9.5f), y = (int)(11 + up * 9.6f), z = (int)(CZ + sinf(an) * c * 9.0f);
            if (x < 27) { S(x, y, z, 'f'); } }                                                                                                                      // glowing spines
        SHEET(3, 14, "ab...", "aabb.", ".abbb", ".abbb", "aabb.", "ab..."); sideFin(22, 10, 3, 2, 'e', 'a'); eye(28, 13, 'j'); S2(32, 10, 1, 'a'); S2(32, 9, 1, 'a'); S2(33, 10, 0, 'a');
        A.wag = FW_PUFF; A.size = 0.03f;
        break; }
    // ---- Celestial World ----
    case 21: {  // Nebula Guppy: a tiny fish with a whole nebula for a tail
        P('a', 86, 62, 168, 0); P('b', 176, 168, 240, 0); P('c', 236, 232, 255, 0); P('d', 255, 110, 220, 1); P('e', 110, 150, 255, 1); P('f', 255, 250, 210, 1); P('g', 128, 64, 196, 0);
        static const Sec k[] = { { 16, 1.7f, 1.7f, 1.1f, 11.5f }, { 21, 3.2f, 3, 2.2f, 11.5f }, { 26, 3.8f, 3.6f, 2.8f, 11.5f }, { 31, 2.6f, 2.6f, 2.2f, 11.5f }, { 34, 1.1f, 1.2f, 1.2f, 11.5f } };
        hull(k, 5, 'a', 'b', 'c', 0.45f, 0.5f); specks('a', 'f', 9, 4);
        for (int x = 0; x < 17; x++) { float h = 10.6f * powf(1 - x / 17.5f, 0.62f) + 1; for (int y = 0; y < FA_H; y++) { float d = y + 0.5f - 11.5f; if (fabsf(d) > h || (x < 2 && (y & 3) == 0)) continue;
            float s = sinf(x * 0.55f + d * 0.5f) + 0.6f * sinf(d * 0.9f - x * 0.3f); char c = hsh(x * 5, y) % 17 == 0 ? 'f' : s > 0.7f ? 'd' : s > -0.1f ? 'g' : s > -0.8f ? 'e' : 'a'; S(x, y, CZ - 1 + (((x + y) / 5) & 1), c); } }           // the nebula
        SHEET(20, 18, "de...", "gde..", ".gdeb"); SHEET(20, 8, "gdeb", "de.."); sideFin(27, 10, 3, 2, 'e', 'd'); eye(30, 12, 'j'); A.size = 0.028f;
        break; }
    case 22: {  // Stellar Sailfin: a golden lance under a sail that holds a constellation
        P('a', 40, 46, 104, 0); P('b', 230, 190, 140, 0); P('c', 255, 236, 206, 0); P('d', 255, 214, 90, 1); P('e', 60, 70, 150, 0); P('f', 250, 252, 255, 1);
        static const Sec k[] = { { 4, 1.3f, 1.3f, 0.9f, 8 }, { 10, 2.7f, 2.5f, 1.9f, 8 }, { 18, 3.5f, 3.2f, 2.7f, 8 }, { 25, 2.8f, 2.8f, 2.4f, 8 }, { 29, 1.3f, 1.5f, 1.5f, 7.8f }, { 36, 0.5f, 0.5f, 0.6f, 8.2f } };
        hull(k, 6, 'a', 'b', 'c', 0.3f, 0.5f);
        for (int x = 7; x < 26; x++) if (outer(x, 8) > 0) skin(x, 8, x % 3 ? 'd' : 'f');
        for (int x = 7; x < 26; x++) { int h = 10 + (int)(10.5f * sinf((x - 6) * 0.148f)); if (h > 23) h = 23; for (int y = 10; y <= h; y++) { char c = y == h ? 'd' : x % 4 == 0 ? 'a' : 'e'; S(x, y, CZ, c); S(x, y, CZ - 1, c); } }     // the sail
        static const signed char ST[7][2] = { { 10, 14 }, { 12, 18 }, { 15, 16 }, { 17, 20 }, { 19, 15 }, { 21, 18 }, { 23, 14 } };
        for (int i = 0; i < 7; i++) S2(ST[i][0], ST[i][1], 0, 'f');
        SHEET(0, 14, "da....", "dea...", ".dea..", "..dea.", "...dea", "...dea", "..dea.", ".dea..", "dea...", "da...."); SHEET(12, 5, "ead.", ".ead", "..d."); sideFin(23, 7, 6, 2, 'e', 'd');
        for (int x = 29; x < 36; x++) S2(x, 8, 0, 'd');
        eye(26, 9, 'j'); A.size = 0.037f;
        break; }
    default: {  // Comet Angler: all jaw, fishing the dark with a comet on a string
        P('a', 34, 26, 72, 0); P('b', 62, 48, 120, 0); P('c', 122, 100, 186, 0); P('d', 120, 220, 255, 1); P('e', 240, 252, 255, 1); P('f', 250, 246, 226, 0); P('g', 20, 14, 40, 0);
        static const Sec k[] = { { 6, 1.6f, 1.6f, 1.1f, 9.5f }, { 11, 4, 3.8f, 2.8f, 9.5f }, { 19, 6.4f, 6.2f, 5, 9.5f }, { 26, 6.2f, 6.6f, 5.4f, 9 }, { 31, 3.4f, 5, 4, 8 } };
        hull(k, 5, 'a', 'b', 'c', 0.5f, 0.6f); ALL(x, y, z) if ((is(x, y, z, 'a') || is(x, y, z, 'b')) && hsh(x * 13 + y, z * 3) % 23 == 0) S(x, y, z, 'e');                                                        // starlight freckles
        for (int x = 25; x < 34; x++) for (int z = 0; z < FA_D; z++) for (int y = 6; y < 10; y++) if (voxGet(x, y, z)) S(x, y, z, y == 6 || y == 9 ? ((x + z) & 1 ? 'f' : 'g') : 'g');                                                      // the jaw
        static const signed char LR[9][2] = { { 22, 15 }, { 22, 16 }, { 23, 17 }, { 24, 18 }, { 25, 19 }, { 27, 20 }, { 28, 20 }, { 29, 20 }, { 26, 19 } };
        for (int i = 0; i < 9; i++) S2(LR[i][0], LR[i][1], 0, 'c');
        for (int y = 17; y < 21; y++) for (int z = -2; z < 2; z++) for (int x = 30; x < 34; x++) if ((x == 31 || x == 32) + (y == 18 || y == 19) + (z == -1 || z == 0) > 0) S(x, y, CZ + z, (x == 31 || x == 32) && (y == 18 || y == 19) ? 'e' : 'd');   // the comet
        for (int i = 0; i < 6; i++) S2(29 - i, 21 + (i > 2) + (i > 4), 0, i & 1 ? 'e' : 'd');                                                                                  // ...and its tail
        SHEET(0, 14, "dc.....", "bdc....", "abbc...", ".abbb..", "..abbb.", "..abbb.", ".abbb..", "abbc...", "bdc....", "dc....."); SHEET(10, 16, "c.c.c..", "bcbcbc.", "abababa"); sideFin(21, 8, 5, 4, 'c', 'd');
        P('j', 120, 220, 255, 1); eye(26, 13, 'j'); A.size = 0.034f;
        break; }
    }
    neck(A.flat ? 26 : (int)A.eyeX - 6);
    return &A;
}

void fishArtIcon(int sp, unsigned char o[FI_H][FI_W][4]) {
    const FishArt* f = fishArtBuild(sp);
    memset(o, 0, FI_H * FI_W * 4);
    for (int v = 0; v < FA_H; v++)
        for (int x = 0; x < FA_W; x++) {
            int c = 0, depth = 0;
            if (f->flat) {                                   // from above: z runs down the icon
                int z = v - (FA_H - FA_D) / 2;
                for (int y = FA_H - 1; y >= 0 && z >= 0 && z < FA_D && !c; y--) { c = voxGet(x, y, z); depth = (y - 10) * 3; }
            } else for (int z = FA_D - 1; z >= 0 && !c; z--) { c = voxGet(x, FA_H - 1 - v, z); depth = z - CZ; }
            if (!c) continue;
            VoxCol k = f->pal[c];
            int s = k.glow ? 100 : 84 + (depth > 4 ? 16 : depth < 0 ? 0 : depth * 4);     // the flank nearest you is brightest
            unsigned char* p = o[v + 1][x + 1];
            p[0] = k.r * s / 100; p[1] = k.g * s / 100; p[2] = k.b * s / 100; p[3] = 255;
        }
    for (int y = 0; y < FI_H; y++) for (int x = 0; x < FI_W; x++) {
        if (o[y][x][3] == 255) continue;
        for (int k = 0; k < 4; k++) {
            int nx = x + (k == 0) - (k == 1), ny = y + (k == 2) - (k == 3);
            if (nx >= 0 && ny >= 0 && nx < FI_W && ny < FI_H && o[ny][nx][3] == 255) { o[y][x][0] = 14; o[y][x][1] = 16; o[y][x][2] = 30; o[y][x][3] = 254; break; }
        }
    }
}
