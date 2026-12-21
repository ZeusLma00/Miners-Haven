// The Merchant's wares: see wares3d.h. Bottles are turned on a lathe (a radius
// per layer), built once, and drawn with voxDraw.
#include "wares3d.h"
#include "vox3d.h"
#include <math.h>
#include <string.h>

#define GR 15                   // the bottles' grid: 15 x 24 x 15, middle column 7
#define GY 24
#define WS (1.0f / 38.0f)       // one voxel in blocks
enum { W_GLASS = 1, W_SHINE, W_LIQ, W_LIQL, W_LIQD, W_CORK, W_GOLD, W_GOLDD, W_IRON, W_RED, W_WHITE, W_FLAME, W_EMBER, W_STONE, W_PALN };

const unsigned char WARE_LIQUID[6][3] = { { 255, 200, 50 }, { 90, 200, 255 }, { 110, 230, 120 }, { 255, 110, 190 }, { 255, 146, 56 }, { 176, 116, 255 } };
const unsigned char WARE_BREW_RGB[5][3] = { { 255, 200, 60 }, { 255, 140, 40 }, { 130, 214, 255 }, { 150, 240, 100 }, { 196, 130, 255 } };

enum { M_BREW0 = WARE_BOTTLES, M_STAR = M_BREW0 + 5, M_COUNT };
static VoxQuad quads[3600];
static VoxMesh mesh = { quads, 0, 3600 };
static struct { int q0, q1; } part[M_COUNT];
static bool built;

static unsigned hsh(int a, int b) { unsigned n = (unsigned)a * 374761393u + (unsigned)b * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return n ^ (n >> 16); }
// One round layer: a rim of glass with the filling inside. fill 0 = solid rim color
static void disc(int y, float r, int rim, int fill) {
    for (int z = 0; z < GR; z++) for (int x = 0; x < GR; x++) {
        float dx = x - 7, dz = z - 7, d = sqrtf(dx * dx + dz * dz);
        if (d > r) continue;
        voxSet(x, y, z, fill && d <= r - 0.9f ? fill : rim);
    }
}
static void lathe(const char* radii, int y0, int rim) { for (int i = 0; radii[i]; i++) if (radii[i] != '.') disc(y0 + i, (radii[i] - '0') + 0.35f, rim, 0); }
static void shine(int y0, int y1) {                     // a highlight down two sides of the glass, so it shows from any side
    for (int y = y0; y <= y1; y++) for (int s = -1; s <= 1; s += 2) for (int d = 7; d > 0; d--)
        if (voxGet(7 + s * d, y, 7 - s * 2)) { voxSet(7 + s * d, y, 7 - s * 2, W_SHINE); break; }
}
static void done(int id, float ox, float oy, float oz) { part[id].q0 = mesh.n; voxMesh(&mesh, ox, oy, oz, 1); part[id].q1 = mesh.n; }

static void build(void) {
    built = true;
    mesh.n = 0;
    // plain bottles: liquid from the foot up, glass over it, a stopper
    static const char* const LIQ[WARE_BOTTLES] = { "3455543", "34444332", "345555543" }, *const NECK[WARE_BOTTLES] = { "211", "2111", "321" };
    for (int i = 0; i < WARE_BOTTLES; i++) {
        voxBegin(GR, GY, GR);
        int n = (int)strlen(LIQ[i]), k = (int)strlen(NECK[i]);
        for (int y = 0; y < n; y++) disc(y, LIQ[i][y] - '0' + 0.35f, y < 2 ? W_LIQD : y >= n - 2 ? W_LIQL : W_LIQ, 0);
        lathe(NECK[i], n, W_GLASS);
        if (i == 2) { disc(0, 4.35f, W_GOLD, 0); disc(n, 3.35f, W_GOLD, 0); disc(n + k, 1.4f, W_GOLD, 0); disc(n + k + 1, 2.3f, W_GOLD, 0); disc(n + k + 2, 1.3f, W_GOLD, 0); }
        else        { disc(n + k, 2.0f, W_CORK, 0); disc(n + k + 1, 1.4f, W_CORK, 0); }
        shine(2, n - 2);
        done(i, -7.5f, 0, -7.5f);
    }
    // Haven: a crowned Quintuple
    voxBegin(GR, GY, GR);
    lathe("56", 0, W_GOLD); lathe("345666654", 2, W_LIQ); disc(3, 4.3f, W_LIQD, 0); disc(9, 5.3f, W_LIQL, 0); shine(4, 9);
    lathe("4322", 11, W_GLASS); disc(11, 4.35f, W_GOLD, 0); lathe("234", 15, W_GOLD);
    for (int k = 0; k < 8; k++) { int x = 7 + (int)lroundf(4 * cosf(k * 0.785f)), z = 7 + (int)lroundf(4 * sinf(k * 0.785f)); voxSet(x, 18, z, W_GOLD); if (k & 1) voxSet(x, 19, z, W_RED); else voxSet(x, 19, z, W_GOLD); if (!(k & 1)) voxSet(x, 20, z, W_WHITE); }
    done(M_BREW0, -7.5f, 0, -7.5f);
    // Ember Tonic: a banded iron jar with fire in it
    voxBegin(GR, GY, GR);
    lathe("56", 0, W_IRON);
    static const char JAR[] = "667777666554";
    for (int y = 0; y < 12; y++) {
        disc(2 + y, JAR[y] - '0' + 0.35f, W_LIQ, 0);
        for (int z = 0; z < GR; z++) for (int x = 0; x < GR; x++) if (voxGet(x, 2 + y, z)) {        // tongues of flame climbing the glass
            float a = atan2f(z - 7.0f, x - 7.0f), h = 5.5f + 3.5f * sinf(a * 4) + 1.8f * sinf(a * 9 + 1);
            voxSet(x, 2 + y, z, y < h - 4 ? W_WHITE : y < h - 1.5f ? W_FLAME : y < h + 1.5f ? W_EMBER : W_RED);
        }
    }
    disc(5, 7.4f, W_IRON, 0); disc(10, 6.9f, W_IRON, 0); disc(14, 4.4f, W_IRON, 0); disc(15, 5.4f, W_IRON, 0); disc(16, 3.4f, W_IRON, 0);
    for (int k = 0; k < 4; k++) for (int y = 2; y < 14; y++) { int dx = k == 0 ? 1 : k == 1 ? -1 : 0, dz = k == 2 ? 1 : k == 3 ? -1 : 0; for (int d = 8; d > 0; d--) if (voxGet(7 + dx * d, y, 7 + dz * d)) { voxSet(7 + dx * d, y, 7 + dz * d, W_IRON); break; } }
    voxBox(6, 17, 6, 9, 18, 9, W_GOLD);
    done(M_BREW0 + 1, -7.5f, 0, -7.5f);
    // Frost Draught: an icicle point-down in a silver stand, frost crystals round the rim
    voxBegin(GR, GY, GR);
    lathe("65", 0, W_IRON);
    for (int k = 0; k < 3; k++) for (int y = 2; y < 9; y++) { float a = k * 2.094f + 0.5f; voxSet(7 + (int)lroundf(4.6f * cosf(a)), y, 7 + (int)lroundf(4.6f * sinf(a)), W_IRON); }
    static const char ICE[] = "112233445555";
    for (int y = 0; y < 12; y++) for (int z = 0; z < GR; z++) for (int x = 0; x < GR; x++) {
        int dx = x - 7, dz = z - 7, r = ICE[y] - '0';
        if ((dx < 0 ? -dx : dx) + (dz < 0 ? -dz : dz) > r + (r > 2) || dx * dx + dz * dz > r * r + 2) continue;                 // faceted
        voxSet(x, 3 + y, z, (dx > 0) == (dz > 0) ? (y > 7 ? W_LIQL : W_LIQ) : hsh(y / 3, dx > 0) % 5 == 0 ? W_WHITE : W_LIQD);
    }
    for (int k = 0; k < 6; k++) { float a = k * 1.047f; int x = 7 + (int)lroundf(4.5f * cosf(a)), z = 7 + (int)lroundf(4.5f * sinf(a)); for (int j = 0; j < 2 + (k & 1) * 2; j++) voxSet(x, 15 + j, z, j ? W_WHITE : W_LIQL); }
    disc(15, 2.4f, W_GLASS, 0); disc(16, 1.6f, W_CORK, 0); disc(17, 1.6f, W_CORK, 0);
    done(M_BREW0 + 2, -7.5f, 0, -7.5f);
    // Spore Tea: a moss-green flask under a spotted cap
    voxBegin(GR, GY, GR);
    lathe("4566654", 0, W_LIQ); disc(0, 4.35f, W_LIQD, 0); disc(1, 5.35f, W_LIQD, 0); disc(6, 4.35f, W_LIQL, 0); shine(2, 5);
    for (int k = 0; k < 9; k++) { float a = k * 2.4f; for (int d = 7; d > 0; d--) { int x = 7 + (int)lroundf(d * cosf(a)), z = 7 + (int)lroundf(d * sinf(a)), y = 1 + k * 5 % 5; if (voxGet(x, y, z)) { voxSet(x, y, z, W_FLAME); break; } } }
    lathe("333", 7, W_WHITE); disc(9, 5.3f, W_CORK, 0);
    static const char CAP[] = "77653";
    for (int y = 0; y < 5; y++) { disc(10 + y, CAP[y] - '0' + 0.35f, W_RED, 0);
        for (int z = 0; z < GR; z++) for (int x = 0; x < GR; x++) if (voxGet(x, 10 + y, z) && ((x / 3 + z / 3 * 3 + y / 2) % 4 == 0) && (x % 3 != 2) && (z % 3 != 2)) voxSet(x, 10 + y, z, W_WHITE); }
    done(M_BREW0 + 3, -7.5f, 0, -7.5f);
    // Stardust Elixir: a glass star full of night, on a gold foot
    voxBegin(GR, GY, GR);
    lathe("543", 0, W_GOLD);
    for (int y = 0; y < 17; y++) for (int x = 0; x < GR; x++) {
        float dx = x - 7, dy = y - 7.5f, a = atan2f(dx, dy), d = sqrtf(dx * dx + dy * dy);
        float seg = fabsf(fmodf(a + 6.2832f * 2 + 0.6283f, 1.2566f) - 0.6283f), r = 3.3f / cosf(1.2566f * 0.5f - seg) * (1 + 0.9f * (1 - seg / 0.6283f));      // five points
        if (d > r) continue;
        int t = d < r - 3.5f ? 3 : d < r - 1.6f ? 2 : 1;
        for (int z = 7 - t; z <= 7 + t; z++) {
            bool edge = d > r - 1.3f;
            voxSet(x, 3 + y, z, edge ? W_SHINE : hsh(x * 9 + y, z) % 6 == 0 ? W_WHITE : hsh(x, y * 3 + z) % 4 == 0 ? W_LIQL : (x + y) % 5 < 2 ? W_LIQD : W_LIQ);
        }
    }
    disc(20, 1.4f, W_GOLD, 0); disc(21, 2.2f, W_GOLD, 0); disc(22, 1.2f, W_GOLD, 0);
    done(M_BREW0 + 4, -7.5f, 0, -7.5f);
    // the Star Shard: a cut star with four long points up, down and across, two short ones front and back
    voxBegin(23, 23, 15);
    for (int y = 0; y < 23; y++) for (int z = 0; z < 15; z++) for (int x = 0; x < 23; x++) {
        float dx = fabsf(x - 11.0f), dy = fabsf(y - 11.0f), dz = fabsf(z - 7.0f) * 1.55f;
        if (powf(dx / 11.6f, 0.62f) + powf(dy / 11.6f, 0.62f) + powf(dz / 11.6f, 0.62f) > 1.02f) continue;
        bool l = (x < 11) == (y < 11), up = y > 11;
        voxSet(x, y, z, dx + dy < 3 ? W_WHITE : up && !l ? W_LIQL : up || !l ? W_LIQ : W_LIQD);
    }
    done(M_STAR, -11.5f, -11.5f, -7.5f);
}

static void draw(int id, const unsigned char rgb[3], float x, float y, float z, float yaw, float s, const float light[3]) {
    if (!built) build();
    int r = rgb[0], g = rgb[1], b = rgb[2];
    #define MIX(c, t, k) (unsigned char)((c) + ((t) - (c)) * (k) / 100)
    VoxCol pal[W_PALN] = {
        [W_GLASS] = { 206, 224, 240, 0 }, [W_SHINE] = { MIX(r, 255, 72), MIX(g, 255, 72), MIX(b, 255, 72), 1 },
        [W_LIQ] = { r, g, b, 1 }, [W_LIQL] = { MIX(r, 255, 40), MIX(g, 255, 40), MIX(b, 255, 40), 1 }, [W_LIQD] = { r * 7 / 10, g * 7 / 10, b * 7 / 10, 1 },
        [W_CORK] = { 186, 132, 78, 0 }, [W_GOLD] = { 240, 194, 76, 0 }, [W_GOLDD] = { 190, 140, 44, 0 }, [W_IRON] = { 92, 98, 116, 0 },
        [W_RED] = { 214, 52, 48, 0 }, [W_WHITE] = { 255, 250, 232, 1 }, [W_FLAME] = { 255, 226, 110, 1 }, [W_EMBER] = { 255, 140, 36, 1 }, [W_STONE] = { 120, 116, 130, 0 },
    };
    #undef MIX
    VoxXf xf;
    voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z);
    voxXfRotY(&xf, yaw);
    voxXfScale(&xf, s);
    voxDraw(&mesh, part[id].q0, part[id].q1, &xf, pal, light);
}
void wareBottle(int shape, int liquid, float x, float y, float z, float yaw, const float light[3]) { draw(shape % WARE_BOTTLES, WARE_LIQUID[liquid % 6], x, y, z, yaw, WS, light); }
void wareBrew(int world, float x, float y, float z, float yaw, const float light[3]) {
    if (world < 0 || world > 4) world = 0;
    draw(M_BREW0 + world, WARE_BREW_RGB[world], x, y, z, yaw, WS * 1.35f, light);      // the star of the counter: bigger
}
void wareStar(float x, float y, float z, float yaw, float scale, const float light[3]) {
    static const unsigned char GOLD[3] = { 255, 206, 70 };
    draw(M_STAR, GOLD, x, y, z, yaw, WS * scale, light);
}
