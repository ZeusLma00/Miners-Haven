// The Wardrobe's hats. Part of wardrobe3d.c (included there once, after its voxel helpers).
//
// A hat is up to three parts: the hat itself (buildHat) and two pieces that move on their own
// (buildHatFx): a pom-pom that wobbles, bandana tails in the wind, ears that twitch, a halo
// that turns. T = HTOP is the first row above the head, which fills x / z -8..8 (z = -8 is the face)
// and T-16..T-1; the eyes are 5-7 rows over the chin (E(r) = that face row), so a brim stays at
// T-5 or higher in front. Spore's own mushroom cap is wider than most hats: CAPPED leaves out
// what would hang inside it.
//
// Colors: HATDYE, one row per hat, KH(0..15) = letters a..p in the Art() pictures.

#define CAPPED (CH == CH_SPORE)
#define E(r) (HY0 + (r))

static const Dye HATDYE[W3_NUM_HATS][16] = {
    {   // Miner Helmet: a shell, b shade, c light edge, d dark metal, e chrome, f lens, g hot middle, h strap, i brass, j black, k cable, l hazard yellow
        { 255, 190, 30, CM_PAINT }, { 206, 134, 18, CM_PAINT }, { 255, 226, 110, CM_PAINT }, { 66, 66, 78, CM_IRON }, { 214, 222, 234, CM_STEEL }, { 255, 236, 150, CM_LIGHT },
        { 255, 255, 236, CM_GLOW }, { 92, 56, 36, CM_LEATHER }, { 236, 176, 74, CM_SHINE }, { 34, 32, 38, CM_LEATHER }, { 206, 52, 40, CM_PLAIN }, { 255, 214, 40, CM_PAINT } },
    {   { 0, 0, 0, 0 } },                                                                              // No Hat
    {   // Cowboy: a felt, b shade, c light edge, d band, e silver, f turquoise, g gold, h gold shade, i feather, j feather tip, k feather red
        { 176, 104, 46, CM_VELVET }, { 124, 68, 28, CM_VELVET }, { 222, 156, 84, CM_LEATHER }, { 60, 34, 24, CM_LEATHER }, { 224, 230, 240, CM_SHINE }, { 44, 214, 206, CM_GEM },
        { 255, 200, 56, CM_SHINE }, { 200, 138, 30, CM_GOLD }, { 250, 246, 236, CM_FEATHER }, { 48, 40, 44, CM_FEATHER }, { 214, 48, 44, CM_FEATHER } },
    {   // Wool Beanie: a red wool, b dark red, c cream, d cream shade, e pine green, f pale blue, g fleece, h pom red
        { 222, 44, 56, CM_KNIT }, { 160, 26, 42, CM_KNIT }, { 252, 246, 232, CM_KNIT }, { 214, 206, 196, CM_KNIT }, { 20, 104, 92, CM_KNIT }, { 142, 206, 246, CM_KNIT },
        { 255, 252, 244, CM_FUR }, { 236, 70, 78, CM_FUR } },
    {   // Viking: a iron, b iron shade, c gold, d gold shade, e horn, f horn dark, g horn tip, h mail, i ruby, j fur, k fur shade
        { 150, 160, 182, CM_IRON }, { 96, 104, 126, CM_IRON }, { 250, 190, 62, CM_GOLD }, { 186, 126, 34, CM_SHINE }, { 244, 230, 196, CM_HORN }, { 200, 168, 118, CM_HORN },
        { 78, 58, 46, CM_HORN }, { 128, 136, 154, CM_MAIL }, { 255, 46, 66, CM_GEM }, { 122, 84, 56, CM_FUR }, { 88, 58, 40, CM_FUR } },
    {   // Wizard: a velvet, b shade, c lining / brim edge, d belt, e gold, f star glow, g pale glow, h teal glow, i violet light, j patch
        { 84, 54, 200, CM_VELVET }, { 54, 32, 142, CM_VELVET }, { 138, 92, 246, CM_SILK }, { 70, 42, 34, CM_LEATHER }, { 252, 196, 64, CM_SHINE }, { 255, 226, 92, CM_GLOW },
        { 255, 250, 206, CM_GLOW }, { 96, 246, 232, CM_GLOW }, { 206, 126, 255, CM_GLOW }, { 178, 70, 170, CM_CLOTH } },
    {   // Fox Ears: a fur, b fur shade, c dark tip, d cream, e pink, f cord red, g gold, h mask white, i mask shade, j mask red, k mask dark, l cheek gold
        { 246, 128, 36, CM_FUR }, { 200, 86, 22, CM_FUR }, { 62, 36, 34, CM_FUR }, { 255, 244, 224, CM_FUR }, { 255, 166, 172, CM_VELVET }, { 216, 36, 50, CM_SILK },
        { 255, 204, 64, CM_SHINE }, { 252, 250, 246, CM_PAINT }, { 210, 206, 212, CM_PAINT }, { 226, 40, 48, CM_PAINT }, { 40, 30, 38, CM_PLAIN }, { 250, 186, 50, CM_SHINE } },
    {   // Top Hat: a silk, b shade, c light, d band red, e band shade, f gold, g gold shade, h gem, i note green, j note light, k card white, l card red, m monocle glass
        { 44, 44, 60, CM_SILK }, { 26, 26, 38, CM_SILK }, { 74, 74, 98, CM_SILK }, { 214, 28, 48, CM_SILK }, { 146, 14, 34, CM_SILK }, { 255, 204, 66, CM_SHINE },
        { 196, 134, 36, CM_GOLD }, { 160, 240, 255, CM_GEM }, { 84, 166, 92, CM_CLOTH }, { 178, 226, 160, CM_CLOTH }, { 255, 252, 246, CM_PLAIN }, { 226, 30, 44, CM_PLAIN }, { 196, 236, 250, CM_GLASS } },
    {   // Crown: a gold, b gold shade, c bright gold, d velvet, e velvet shade, f ruby, g sapphire, h emerald, i pearl, j ermine, k ermine spots
        { 255, 196, 48, CM_GOLD }, { 192, 128, 28, CM_GOLD }, { 255, 224, 110, CM_SHINE }, { 190, 24, 52, CM_VELVET }, { 128, 10, 36, CM_VELVET }, { 255, 40, 70, CM_GEM },
        { 60, 140, 255, CM_GEM }, { 40, 232, 120, CM_GEM }, { 255, 250, 240, CM_PEARL }, { 252, 250, 246, CM_FUR }, { 36, 32, 38, CM_PLAIN } },
    {   // Halo: a light, b hot light, c gold, d gold shade, e feather, f feather shade, g feather tip, h sky gem, i mote
        { 255, 226, 110, CM_LIGHT }, { 255, 252, 214, CM_GLOW }, { 255, 206, 84, CM_SHINE }, { 206, 146, 46, CM_GOLD }, { 255, 254, 250, CM_FEATHER }, { 214, 222, 240, CM_FEATHER },
        { 255, 236, 186, CM_FEATHER }, { 110, 206, 255, CM_GEM }, { 255, 244, 170, CM_GLOW } },
    {   // Drip Cap: a black, b panel shade, c gold, d gold shade, e bright gold, f diamond, g diamond light, h diamond deep, i brim purple, j sticker
        { 52, 44, 74, CM_CLOTH }, { 30, 25, 46, CM_CLOTH }, { 255, 196, 40, CM_SHINE }, { 206, 134, 20, CM_SHINE }, { 255, 236, 136, CM_SHINE }, { 116, 226, 255, CM_GEM },
        { 232, 252, 255, CM_GEM }, { 52, 156, 236, CM_GEM }, { 150, 60, 226, CM_SILK }, { 255, 255, 255, CM_HOLO } },
    {   // Bucket Hat: a olive, b shade, c light, d band, e red, f white, g fish silver, h fish blue, i orange, j steel, k lure green, l yellow, m feather teal, n dark
        { 132, 150, 74, CM_CANVAS }, { 92, 108, 50, CM_CANVAS }, { 172, 188, 106, CM_CANVAS }, { 84, 58, 38, CM_LEATHER }, { 232, 40, 44, CM_PAINT }, { 252, 250, 244, CM_PAINT },
        { 206, 224, 236, CM_MAIL }, { 62, 128, 204, CM_MAIL }, { 255, 132, 32, CM_PAINT }, { 214, 220, 230, CM_SHINE }, { 80, 236, 96, CM_PAINT }, { 255, 220, 50, CM_PAINT }, { 40, 206, 206, CM_FEATHER }, { 30, 28, 32, CM_PLAIN } },
    {   // Pith Helmet: a canvas, b shade, c light, d cloth green, e cloth shade, f brass, g leather, h parchment, i parchment shade, j ribbon, k compass face, l needle red, m quill, n quill tip, o needle light
        { 232, 208, 150, CM_CANVAS }, { 186, 158, 102, CM_CANVAS }, { 250, 234, 188, CM_CANVAS }, { 74, 128, 72, CM_CLOTH }, { 48, 90, 52, CM_CLOTH }, { 240, 180, 70, CM_SHINE },
        { 120, 72, 40, CM_LEATHER }, { 252, 234, 184, CM_CLOTH }, { 206, 174, 112, CM_CLOTH }, { 206, 36, 44, CM_SILK }, { 250, 250, 240, CM_PLAIN }, { 240, 40, 40, CM_GLOW }, { 90, 170, 236, CM_FEATHER },
        { 240, 250, 255, CM_FEATHER }, { 40, 60, 90, CM_PLAIN } },
    {   // Team Bandana: a red, b shade, c white, d dark, e grey, f light green, g gold, h gold shade, i foam
        { 226, 32, 44, CM_CLOTH }, { 158, 16, 32, CM_CLOTH }, { 255, 250, 242, CM_CLOTH }, { 44, 46, 56, CM_PAINT }, { 104, 110, 126, CM_BRUSHED }, { 96, 255, 130, CM_LIGHT },
        { 255, 206, 62, CM_SHINE }, { 194, 134, 30, CM_GOLD }, { 26, 26, 30, CM_FUR } },
    {   // Ember Visor: a iron, b dark iron, c fire, d hot fire, e light iron, f brass, g black, h deep fire, i lava rock, j flame, k flame tip
        { 104, 98, 114, CM_IRON }, { 58, 53, 68, CM_IRON }, { 255, 138, 34, CM_FLAME }, { 255, 224, 120, CM_GLOW }, { 162, 156, 174, CM_STEEL }, { 232, 160, 74, CM_SHINE },
        { 40, 20, 24, CM_PLAIN }, { 236, 62, 24, CM_FLAME }, { 170, 62, 34, CM_MOLTEN }, { 255, 170, 44, CM_FLAME }, { 255, 240, 170, CM_FLAME } },
    {   // Frost Crown: a ice, b pale ice, c deep ice, d snow, e cold light, f silver, g fur, h dark silver
        { 126, 200, 250, CM_ICE }, { 206, 242, 255, CM_ICE }, { 60, 132, 220, CM_ICE }, { 250, 253, 255, CM_RIME }, { 150, 246, 255, CM_LIGHT }, { 200, 214, 236, CM_GOLD },
        { 246, 250, 255, CM_FUR }, { 96, 122, 180, CM_STEEL } },
    {   // Spore Cap: a cap, b cap shade, c spot glow, d flesh, e gill, f cap light, g teal cap, h spore
        { 236, 70, 114, CM_CAP }, { 160, 40, 84, CM_CAP }, { 206, 255, 140, CM_SPARKLE }, { 248, 226, 202, CM_FLESH }, { 200, 156, 142, CM_FLESH }, { 255, 134, 160, CM_CAP },
        { 70, 206, 188, CM_CAP }, { 226, 255, 170, CM_GLOW } },
    {   // Star Diadem: a gold, b gold shade, c star, d sapphire, e bright gold, f white star, g amethyst, h veil
        { 255, 202, 66, CM_GOLD }, { 194, 136, 38, CM_GOLD }, { 255, 234, 130, CM_LIGHT }, { 70, 150, 255, CM_GEM }, { 255, 232, 140, CM_SHINE }, { 255, 255, 244, CM_GLOW },
        { 180, 104, 255, CM_GEM }, { 150, 206, 255, CM_GLOW } },
};

// ---- shapes ----
// how far a voxel is from the hat's middle, measured the way the head is shaped (a rounded square)
static float sq4(int x, int z) { float dx = x + 0.5f, dz = z + 0.5f; dx *= dx; dz *= dz; return sqrtf(sqrtf(dx * dx + dz * dz)); }
static float rnd(int x, int z) { float dx = x + 0.5f, dz = z + 0.5f; return sqrtf(dx * dx + dz * dz); }
static float angOf(int x, int z) { return atan2f(z + 0.5f, x + 0.5f); }                            // -pi/2 = the front
// a ring / plate that follows the head (HS) or is round (HR0), radius r0..r1, rows y0..y1
static void HS(int y0, int y1, float r0, float r1, int c) {
    for (int z = -20; z < 20; z++) for (int x = -20; x < 20; x++) { float d = sq4(x, z); if (d >= r0 && d < r1) B(x, y0, z, x + 1, y1, z + 1, c); }
}
static void HRing(int y0, int y1, float r0, float r1, int c) {
    for (int z = -20; z < 20; z++) for (int x = -20; x < 20; x++) { float d = rnd(x, z); if (d >= r0 && d < r1) B(x, y0, z, x + 1, y1, z + 1, c); }
}
// a dome that starts out head-shaped and rounds off toward the top: h rows from y0,
// in steps two high (half the faces to draw), single ones near the top where they'd show
static void HDome(int y0, int h, float r, int c) {
    for (int k = 0; k < h; k++) {
        float f = ((k < h - 3 ? (k & ~1) + 0.5f : (float)k) + 0.4f) / h, rr = r * sqrtf(1.0f - f * f);
        for (int z = -14; z < 14; z++) for (int x = -14; x < 14; x++) {
            float d = sq4(x, z) * (1.0f - f) + rnd(x, z) * f;
            if (d < rr) V(x, y0 + k, z, c);
        }
    }
}
static int topOf(int x, int z, int y1, int y0) { for (int y = y1; y >= y0; y--) if (Gt(x, y, z)) return y; return y0 - 1; }
// a rod of w x w voxels from one point to another
static void Rod(float x0, float y0, float z0, float x1, float y1, float z1, int w, int c) {
    float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0, l = fmaxf(fabsf(dx), fmaxf(fabsf(dy), fabsf(dz)));
    int n = (int)(l + 0.5f); if (n < 1) n = 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / n;
        int x = (int)floorf(x0 + dx * t), y = (int)floorf(y0 + dy * t), z = (int)floorf(z0 + dz * t);
        B(x, y, z, x + w, y + w, z + w, c);
    }
}
// A picture painted in voxels: rows from the top, letters a.. = palette keys base + 0.., '.' leaves
// what's there, '_' cuts a hole. axis 'z': columns run along +x from u0 (seen from the front that's
// right to left), 'x': along +z. plane = the voxel layer it goes in, dep layers deep.
static void Art(char axis, int plane, int dep, int u0, int ytop, const char* const* rows, int n, int base) {
    for (int r = 0; r < n; r++) for (int c = 0; rows[r][c]; c++) {
        char ch = rows[r][c];
        if (ch == '.') continue;
        int k = ch == '_' ? 0 : base + (ch - 'a');
        for (int d = 0; d < dep; d++) if (axis == 'z') V(u0 + c, ytop - r, plane + d, k); else V(plane + d, ytop - r, u0 + c, k);
    }
}
#define ROWS_OF(a) ((int)(sizeof(a) / sizeof((a)[0])))
// a four-pointed star standing up, in the x-y plane
static void Star4(int x, int y, int z, int r, int c, int core) {
    B(x - r, y, z, x + r + 1, y + 1, z + 1, c); B(x, y - r, z, x + 1, y + r + 1, z + 1, c);
    if (r > 1) B(x - 1, y - 1, z, x + 2, y + 2, z + 1, c);
    V(x, y, z, core);
}

static void buildHat(void) {
    int T = HTOP;
    switch (HAT) {
    case 0: {  // Miner Helmet: ribbed hard hat, hazard stripes round the rim, a big headlamp on a
               // leather strap, its battery pack and cable at the back
        HDome(T - 4, 12, 10.6f, KH(0));
        HS(T - 5, T - 4, 0, 12.2f, KH(1));                                                    // the brim, and its peak at the front
        for (int z = -16; z < -9; z++) for (int x = -9; x < 9; x++) { float d = (x + 0.5f) * (x + 0.5f) / 81.0f + (z + 9.0f) * (z + 9.0f) / 49.0f; if (d < 1.0f) V(x, T - 5, z, KH(0)); }
        for (int z = -12; z < 12; z++) for (int x = -12; x < 12; x++) {                         // hazard stripes, leaning
            float d = sq4(x, z);
            if (d < 9.8f || d >= 11.1f) continue;
            for (int y = T - 4; y < T - 1; y++) {
                int s = abs(z) > abs(x) ? x : z;
                V(x, y, z, ((s + y + 80) % 6) < 3 ? KH(9) : KH(11));
            }
        }
        for (int r = 0; r < 3; r++) {                                                         // three ribs over the top
            int x0 = r == 0 ? -1 : r == 1 ? -6 : 4;
            for (int z = -11; z < 11; z++) {
                int y = topOf(x0, z, T + 9, T - 1), y2 = topOf(x0 + 1, z, T + 9, T - 1);
                if (y2 < y) y = y2;
                if (y >= T - 1) B(x0, y + 1, z, x0 + 2, y + (r ? 2 : 3), z + 1, r ? KH(1) : KH(2));
            }
        }
        for (int z = -11; z < 11; z++) for (int x = -12; x < 12; x++) if (sq4(x, z) >= 10.1f && sq4(x, z) < 11.4f) V(x, T - 1, z, KH(7));     // the lamp's strap
        // the lamp: a round housing, a chrome ring, a lens with a hot middle
        for (int y = -5; y < 5; y++) for (int x = -5; x < 5; x++) {
            float d = sqrtf((x + 0.5f) * (x + 0.5f) + (y + 0.5f) * (y + 0.5f));
            if (d > 5.0f) continue;
            B(x, T + 1 + y, -13, x + 1, T + 2 + y, -8, KH(3));
            if (d > 3.7f) B(x, T + 1 + y, -15, x + 1, T + 2 + y, -13, KH(4)); else V(x, T + 1 + y, -14, d < 1.8f ? KH(6) : KH(5));
        }
        B(-1, T + 6, -13, 1, T + 7, -10, KH(8)); B(5, T, -12, 6, T + 2, -10, KH(8)); B(-6, T, -12, -5, T + 2, -10, KH(8));          // brass switch, hinges
        B(-4, T - 3, 11, 4, T + 3, 14, KH(3)); Rc(-4, T + 2, 11, 4, T + 3, 14, KH(4)); B(-3, T - 1, 14, 3, T + 1, 15, KH(11)); B(-1, T - 1, 14, 0, T + 1, 15, KH(9)); V(3, T + 1, 14, KH(5));   // the battery
        Rod(4, T, 11, 10, T + 1, 5, 1, KH(10)); Rod(10, T + 1, 5, 11, T + 1, -5, 1, KH(10)); Rod(11, T + 1, -5, 5, T + 1, -11, 1, KH(10));            // the cable
        for (int s = 0; s < 2; s++) B(s ? 11 : -12, T - 3, -2, s ? 12 : -11, T, 1, KH(8));                                          // strap buckles
        break; }
    case 1: break;   // No Hat
    case 2: {  // Cowboy Hat: a wide brim swept up at the sides, a deep crease, a band of silver
               // and turquoise, a sheriff's star and an eagle feather (it sways)
        for (int z = -16; z < 16; z++) for (int x = -16; x < 16; x++) {
            float dx = (x + 0.5f) / 15.5f, dz = (z + 0.5f) / 15.5f, d = dx * dx + dz * dz;
            if (d > 1.0f) continue;
            float up = dx * dx * 8.5f - dz * dz * 1.4f + 0.5f;
            int y = T - 4 + (int)floorf(up), c = d > 0.84f ? KH(2) : KH(0);
            B(x, y - (fabsf(dx) > 0.55f ? 1 : 0), z, x + 1, y + 1, z + 1, KH(1)); V(x, y, z, c);
        }
        for (int y = T - 4; y < T + 9; y++) {
            float f = (y - T + 4) / 13.0f, rx = 8.9f - 1.6f * f * f, rz = 9.6f - 0.8f * f;
            for (int z = -10; z < 10; z++) for (int x = -9; x < 9; x++) {
                float dx = (x + 0.5f) / rx, dz = (z + 0.5f) / rz;
                if (dx * dx + dz * dz > 1.0f) continue;
                if (y > T + 4 && fabsf(x + 0.5f) < (y - T - 3) * 0.55f && z > -8) continue;             // the crease, open at the back
                if (y > T + 3 && z < -4 && fabsf(x + 0.5f) > 6.5f - (y - T - 3) * 0.55f) continue;       // pinched at the front
                V(x, y, z, y > T + 6 ? KH(2) : KH(0));
            }
        }
        for (int z = -11; z < 11; z++) for (int x = -10; x < 10; x++) {                         // the band
            float dx = (x + 0.5f) / 9.8f, dz = (z + 0.5f) / 10.5f, d = dx * dx + dz * dz;
            if (d <= 1.0f && d > 0.70f) B(x, T - 3, z, x + 1, T, z + 1, KH(3));
        }
        for (int i = 0; i < 7; i++) {                                                         // conchos: silver, a turquoise in each
            float a = -1.5708f + (i + 1) * 0.7854f;
            int x = (int)floorf(cosf(a) * 9.6f), z = (int)floorf(sinf(a) * 10.4f);
            B(x - 1, T - 3, z - 1, x + 1, T, z + 1, KH(4));
            V(x + (cosf(a) > 0.3f ? 1 : cosf(a) < -0.3f ? -2 : 0), T - 2, z + (sinf(a) > 0.3f ? 1 : sinf(a) < -0.3f ? -2 : 0), KH(5));
        }
        static const char* const STAR[9] = {
            "....g....", "...ggg...", "h..ggg..h", "ggggggggg", ".gggfggg.", "..ggggg..", ".ggg.ggg.", ".gg...gg.", ".h.....h." };
        Art('z', -11, 1, -4, T + 3, STAR, 9, KH(0)); Art('z', -12, 1, -4, T + 3, (const char* const[]){ "", "....g....", "....g....", "...ggg...", "...gfg...", "....g...." }, 6, KH(0));
        break; }
    case 3: {  // Wool Beanie: chunky knit with a snowflake band, ear flaps lined with fleece,
               // braided strings, and a big pom-pom that wobbles
        HDome(T - 4, 14, 10.6f, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T - 1; y < T + 10; y++) {
            if (!Gt(x, y, z)) continue;
            int s = abs(z) > abs(x) ? x : z, r = y - (T - 1), m = (s + 47) % 7;
            static const char FLAKE[5][8] = { "...c...", ".c.c.c.", "..ccc..", ".c.c.c.", "...c..." };  // the snowflake band: cream on green
            if (r < 5) V(x, y, z, FLAKE[r][m] == 'c' ? KH(2) : KH(4));
            else if (r == 5 || r == 9) V(x, y, z, KH(2));
        }
        HS(T - 6, T - 1, 8.6f, 11.6f, KH(2)); HS(T - 6, T - 5, 8.6f, 11.6f, KH(3)); HS(T - 2, T - 1, 10.6f, 11.6f, KH(3));                       // the turned-up cuff
        Rc(-12, T - 4, -12, 12, T - 3, 12, KH(0));
        if (!CAPPED) for (int s = 0; s < 2; s++) {                                           // ear flaps, strings
            int x = s ? 9 : -11, xo = s ? 11 : -12;
            for (int k = 0; k < 8; k++) { int w = k < 4 ? 5 : 8 - k; B(x, T - 7 - k, -w, x + 2, T - 6 - k, w, KH(0)); B(xo, T - 7 - k, -w, xo + 1, T - 6 - k, w, k == 2 ? KH(2) : k == 3 ? KH(4) : k == 4 ? KH(2) : KH(1)); }
            B(x, T - 15, -1, x + 2, T - 14, 1, KH(6));
            for (int k = 0; k < 8; k++) B(s ? x + (k & 1) : x + 1 - (k & 1), T - 16 - k, -1, (s ? x + (k & 1) : x + 1 - (k & 1)) + 1, T - 15 - k, 1, k & 1 ? KH(2) : KH(0));
            B(x - (s ? 0 : 1), T - 26, -2, x + (s ? 3 : 2), T - 23, 1, KH(6));
        }
        break; }
    case 4: {  // Viking Helm: an iron dome strapped with gold, a spectacle guard, a ruby, mail
               // hanging at the back, and huge ringed horns
        HDome(T - 5, 13, 10.4f, KH(0));
        for (int k = -11; k < 11; k++) for (int j = -1; j < 1; j++) {                            // gold straps over the top
            int y = topOf(j, k, T + 8, T - 5); if (y >= T - 5) B(j, y, k, j + 1, y + 2, k + 1, KH(2));
            y = topOf(k, j, T + 8, T - 5); if (y >= T - 5) B(k, y, j, k + 1, y + 2, j + 1, KH(2));
        }
        B(-2, T + 8, -2, 2, T + 10, 2, KH(3)); B(-1, T + 10, -1, 1, T + 12, 1, KH(2));                   // the spike
        HS(T - 5, T - 1, 9.4f, 11.6f, KH(2)); HS(T - 5, T - 4, 9.4f, 11.6f, KH(3)); HS(T - 2, T - 1, 9.4f, 11.6f, KH(3));                         // brow band
        for (int i = 0; i < 12; i++) { float a = i * 0.5236f + 0.26f, cs = cosf(a), sn = sinf(a), k = 11.5f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn)); int x = (int)floorf(cs * k), z = (int)floorf(sn * k); B(x, T - 3, z, x + 1, T - 2, z + 1, KH(3)); }
        B(-2, T - 5, -13, 2, T, -11, KH(3)); B(-1, T - 4, -14, 1, T - 1, -12, KH(8));                   // the ruby
        static const char* const SPEC[8] = {                                                 // round the eyes, down the nose
            "ddddddddddddddddd", "dc____cccc____cd", "c______cc______c", "c______cc______c", "dc____cccc____cd", ".dccccdccdccccd.", ".......cc.......", ".......dd......." };
        if (!CAPPED) { static const char* const S0[1] = { "cccccccccccccccc" }; Art('z', -10, 1, -8, T - 6, S0, 1, KH(0)); Art('z', -10, 1, -8, T - 7, SPEC + 1, 7, KH(0)); }
        else B(-1, E(4), -10, 1, E(10), -9, KH(2));
        if (!CAPPED) for (int z = -3; z < 11; z++) for (int x = -11; x < 11; x++) {                // mail to the shoulders, a wavy gold hem
            float d = sq4(x, z);
            if (d < 9.3f || d > 10.4f || (CH == CH_NOVA && z > 3)) continue;      // (Nova's hair falls over it)
            int s = abs(z) > abs(x) ? x : z, y0 = T - 16 + (z < 1 ? (1 - z) * 2 : 0) + (((s + 40) >> 1) & 1);
            B(x, y0, z, x + 1, T - 5, z + 1, KH(7)); V(x, y0, z, KH(3));
        }
        for (int s = 0; s < 2; s++) {                                                          // horns: out, up, and in again
            float px = 10.5f, py = T - 1.0f, a = 0.10f;
            for (int i = 0; i < 26; i++) {
                float r = 3.4f - i * 0.115f;
                int c = i < 3 ? KH(3) : i == 9 || i == 10 ? KH(2) : i > 20 ? KH(6) : i % 5 == 4 ? KH(5) : KH(4);
                if (i < 3 || i == 9 || i == 10) r += 0.7f;
                for (int y = (int)floorf(py - r); y <= (int)ceilf(py + r); y++) for (int x = (int)floorf(px - r); x <= (int)ceilf(px + r); x++) for (int z = -4; z < 4; z++) {
                    float dx = x + 0.5f - px, dy = y + 0.5f - py, dz = z + 0.5f + i * 0.09f;
                    if (dx * dx + dy * dy + dz * dz <= r * r) V(s ? x : -1 - x, y, z, c);
                }
                px += cosf(a); py += sinf(a); a += 0.085f;
            }
        }
        break; }
    case 5: {  // Wizard Hat: a tall velvet cone that bends and slumps, a wavy brim, a buckled
               // belt, glowing moon and stars; magic stars circle it
        for (int z = -16; z < 16; z++) for (int x = -16; x < 16; x++) {
            float d = rnd(x, z), a = angOf(x, z), r = 15.2f + 0.7f * sinf(a * 5.0f + 1.0f);
            if (d > r) continue;
            int y = T - 4 + (d > 9.5f ? (int)floorf((sinf(a * 3.0f + 0.5f) * 1.5f + (sinf(a) < -0.6f ? 1.6f : 0.0f)) * (d - 9.5f) / 5.0f + 0.5f) : 0);
            V(x, y, z, d > r - 1.5f ? KH(2) : KH(0)); V(x, y - 1, z, KH(1));
        }
        for (int k = 0; k < 20; k++) {
            float f = k / 23.0f, r = 9.6f * powf(1.0f - f, 0.85f) + 1.0f, cz = f * f * 9.0f, cx = sinf(f * 3.4f) * 2.6f;
            if (k == 9 || k == 10 || k == 16) r += 0.9f;                                       // where the cloth folds over itself
            for (int z = -11; z < 18; z++) for (int x = -12; x < 12; x++) {
                float dx = x + 0.5f - cx, dz = z + 0.5f - cz;
                if (dx * dx + dz * dz <= r * r) V(x, T - 3 + k, z, k == 9 || k == 16 ? KH(1) : KH(0));
            }
        }
        for (int k = 0; k < 12; k++) {                                                          // the tip flops over, a gold star on the end
            float t = k / 11.0f, r = 3.2f * (1.0f - t) + 0.9f;
            Ell(0.6f - t * 2.0f, T + 16.5f + sinf(t * 2.6f) * 4.0f - t * 2.5f, 6.2f + t * 9.0f, r, r, r, T + 5, k == 5 ? KH(1) : KH(0));
        }
        Star4(-2, T + 13, 16, 2, KH(4), KH(6)); B(-2, T + 13, 15, -1, T + 14, 18, KH(4));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) if (rnd(x, z) < 10.6f && rnd(x, z) > 8.4f) B(x, T - 3, z, x + 1, T, z + 1, KH(3));   // the belt
        static const char* const BUCK[5] = { "eeeeee", "e____e", "e.ff.e", "e____e", "eeeeee" };
        Art('z', -12, 1, -3, T + 1, BUCK, 5, KH(0));
        B(-3, T - 3, -11, 3, T + 1, -10, KH(3)); B(-1, T - 2, -12, 1, T, -11, KH(5));
        static const char* const MOON[7] = { "..fff..", ".fff...", "fff....", "ff.....", "fff....", ".fff..f", "..ffff." };          // laid over the cone's front
        for (int r = 0; r < 7; r++) for (int c = 0; c < 7; c++) if (MOON[r][c] != '.') for (int z = -12; z < 6; z++) if (Gt(c - 3, T + 9 - r, z)) { V(c - 3, T + 9 - r, z - 1, KH(5)); break; }
        static const signed char ST[7][3] = { { -30, 3, 6 }, { -6, 5, 5 }, { 6, 3, 7 }, { 15, 7, 6 }, { 23, 3, 5 }, { 30, 8, 7 }, { 13, 13, 5 } };     // embroidered stars: angle * 10, row, color
        for (int i = 0; i < 7; i++) {
            float cs = cosf(ST[i][0] * 0.1f), sn = sinf(ST[i][0] * 0.1f);
            for (float r = 16; r > 1; r -= 0.5f) {
                float f = ST[i][1] / 23.0f;
                int x = (int)floorf(sinf(f * 3.4f) * 2.6f + cs * r), z = (int)floorf(f * f * 9.0f + sn * r), y = T - 3 + ST[i][1];
                if (!Gt(x, y, z)) continue;
                if (fabsf(cs) > 0.7f) { B(x, y - 1, z, x + 1, y + 2, z + 1, KH(ST[i][2])); B(x, y, z - 1, x + 1, y + 1, z + 2, KH(ST[i][2])); }
                else { B(x, y - 1, z, x + 1, y + 2, z + 1, KH(ST[i][2])); B(x - 1, y, z, x + 2, y + 1, z + 1, KH(ST[i][2])); }
                break;
            }
        }
        B(-8, T - 1, 5, -5, T + 3, 8, 0);                                                       // (a corner worn through, patched)
        for (int y = T; y < T + 4; y++) for (int z = 4; z < 9; z++) for (int x = -10; x < -3; x++) if (Gt(x, y, z) == KH(0)) V(x, y, z, KH(9));
        break; }
    case 6: {  // Fox Ears: big soft ears (they twitch) on a red cord, a
               // painted fox mask pushed up on the forehead, a bow and a bell behind
        for (int x = -9; x < 9; x++) {
            int y = T + (CAPPED ? 0 : 1), ax = x < 0 ? -1 - x : x;
            if (ax >= 8) y = T - 2;
            B(x, y - (ax >= 7 ? 2 : 0), -2, x + 1, y + 1, 0, KH(5));
        }
        if (!CAPPED) for (int s = 0; s < 2; s++) B(s ? 9 : -10, T - 9, -2, s ? 10 : -9, T - 1, 0, KH(5));
        {
            static const char* const M0[11] = {                                                 // the mask: brow marks, slit eyes, whiskers, snout
                "..hhhhhhhhhh..", ".hhhhjhhjhhhh.", "hhjhhhjjhhhjhh", "hhjjhhjjhhjjhh", "hhhkkhhhhkkhhh", "hhkkkkhhkkkkhh", "ihhhhkhhkhhhhi", ".ijjhhhhhhjji.", "..ihhjhhjhhi..", "...ihhkkhhi...", "....ihhhhi...." };
            static const char* const M1[11] = { "", "", ".....hjjh.....", ".....hjjh.....", ".....hhhh.....", ".....hhhh.....", ".....hhhh.....", "....hhhhhh....", "....hjhhjh....", "....hhkkhh....", ".....hhhh....." };
            static const char* const M2[11] = { "", "", "", "", "", "", "", ".....hhhh.....", ".....hhhh.....", ".....hkkh.....", ".....hhhh....." };
            int y = T + 7;
            Art('z', -10, 1, -7, y, M0, 11, KH(0)); Art('z', -11, 1, -7, y, M1, 11, KH(0)); Art('z', -12, 1, -7, y, M2, 11, KH(0));
            for (int s = 0; s < 2; s++) { int x = s ? 5 : -8; B(x, y, -10, x + 3, y + 2, -9, KH(7)); B(s ? x + 1 : x, y + 2, -10, s ? x + 3 : x + 2, y + 4, -9, KH(7)); B(x + 1, y, -11, x + 2, y + 2, -10, KH(9)); V(s ? x + 2 : x, y + 4, -10, KH(9)); }      // its ears
            for (int s = 0; s < 2; s++) { int x = s ? 8 : -9; B(x, T - 1, -10, x + 1, T + 3, 10, KH(5)); B(s ? 7 : -8, T, -10, s ? 9 : -7, T + 2, -9, KH(11)); }                                   // gold studs, the cord round the head
        }
        B(-9, T - 1, 9, 9, T + 2, 10, KH(5)); B(-6, T - 2, 10, -1, T + 3, 12, KH(5)); B(1, T - 2, 10, 6, T + 3, 12, KH(5)); B(-5, T - 1, 12, -2, T + 2, 13, KH(5)); B(2, T - 1, 12, 5, T + 2, 13, KH(5));          // a big bow at the back...
        for (int s = 0; s < 2; s++) { int x = s ? 1 : -4; B(x + (s ? 1 : -1), T - 13, 11, x + (s ? 4 : 2), T - 2, 12, KH(5)); B(x + (s ? 1 : -1), T - 14, 11, x + (s ? 4 : 2), T - 13, 12, KH(11)); }        // ...its ribbons
        Ell(0, T - 0.5f, 13.0f, 2.6f, 2.6f, 2.0f, T - 4, KH(6)); B(-1, T - 3, 14, 1, T - 1, 16, KH(10));                                                                                    // ...and a gold bell
        break; }
    case 7: {  // Top Hat: a tall flared silk crown, scarlet band with a diamond buckle, a banknote
               // and an ace tucked in it, gold piping, and a monocle on a chain
        for (int z = -14; z < 14; z++) for (int x = -14; x < 14; x++) {
            float d = rnd(x, z);
            if (d > 13.4f) continue;
            int up = fabsf(x + 0.5f) > 11.0f ? 2 : fabsf(x + 0.5f) > 9.0f ? 1 : 0;
            V(x, T - 4 + up, z, d > 12.3f ? KH(5) : KH(1)); if (up) V(x, T - 5 + up, z, KH(1));
        }
        for (int y = T - 3; y < T + 14; y++) {
            float f = (y - T + 3) / 16.0f, r = 8.9f - 1.4f * sinf(f * 3.14f) + f * f * 1.6f;
            HRing(y, y + 1, 0, r, y == T + 13 ? KH(2) : KH(0));
        }
        HRing(T + 13, T + 14, 9.4f, 10.6f, KH(5));
        for (int y = T - 3; y < T + 2; y++) HRing(y, y + 1, 7.0f, 9.5f, y == T - 3 || y == T + 1 ? KH(6) : y == T - 2 ? KH(4) : KH(3));
        static const char* const BUCK[7] = { ".fffff.", "ffgggff", "fgh_hgf", "fg_h_gf", "fgh_hgf", "ffgggff", ".fffff." };
        Art('z', -11, 1, -3, T + 2, BUCK, 7, KH(0)); B(-3, T - 3, -10, 4, T + 2, -9, KH(6)); B(-1, T - 2, -12, 2, T + 1, -10, KH(7));
        for (int k = 0; k < 7; k++) B(-10, T + k, -3 + k / 3, -9, T + 1 + k, 4 + k / 3, k == 6 || k == 0 ? KH(8) : KH(9));      // the banknote, folded
        B(-11, T + 1, -2, -10, T + 5, 4, KH(8)); B(-11, T + 2, 0, -10, T + 4, 2, KH(9)); B(-11, T - 2, -3, -9, T + 1, 4, KH(3));
        static const char* const CARD[7] = { "kkkkk", "kl.lk", "lllll", "lllll", "klllk", "kklkk", "kkkkk" };                    // the ace of hearts
        for (int d = 0; d < 1; d++) { B(9, T, -3, 10, T + 7, 2, KH(10)); Art('x', 10, 1, -3, T + 6, CARD, 7, KH(0)); B(10, T - 2, -4, 11, T + 1, 3, KH(3)); }
        {                                                                                        // the monocle, on the right eye
            static const char* const MONO[6] = { ".ffff.", "f____f", "f____f", "f____f", "f____f", ".ffff." };
            Art('z', -10, 1, 0, E(9), MONO, 6, KH(0)); V(2, E(7), -10, KH(12)); V(3, E(8), -10, KH(12));
            for (int k = 0; k < 9; k++) V(6 + k / 3, E(6) - 1 + k + (k > 6 ? 1 : 0), -10 + k / 4, k & 1 ? KH(6) : KH(5));
        }
        break; }
    case 8: {  // Royal Crown: an ermine rim, a jewelled gold band, crosses and pearls round the top,
               // velvet puffed up inside, two arches and the orb over it all
        HDome(T - 3, 11, 9.2f, KH(3));
        for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) for (int y = T; y < T + 8; y++) if (Gt(x, y, z) && (((int)floorf((angOf(x, z) + 3.2f) * 2.55f)) & 1)) V(x, y, z, KH(4));     // gathered velvet
        HS(T - 6, T - 3, 8.4f, 11.8f, KH(9)); HS(T - 6, T - 5, 11.0f, 11.8f, 0);
        for (int i = 0; i < 16; i++) { float a = i * 0.3927f + 0.2f, cs = cosf(a), sn = sinf(a), k = 11.6f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn)); int x = (int)floorf(cs * k), z = (int)floorf(sn * k); B(x, T - 5 + (i & 1), z, x + 1, T - 4 + (i & 1), z + 1, KH(10)); }
        HS(T - 3, T + 2, 9.0f, 10.8f, KH(0)); HS(T - 3, T - 2, 9.0f, 11.3f, KH(2)); HS(T + 1, T + 2, 9.0f, 11.3f, KH(2));
        for (int i = 0; i < 12; i++) {                                                          // set stones
            float a = -1.5708f + i * 0.5236f, cs = cosf(a), sn = sinf(a), k = 10.9f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn));
            int x = (int)floorf(cs * k), z = (int)floorf(sn * k), g = KH(5 + i % 3);
            if (i % 3) { B(x, T - 2, z, x + 1, T + 1, z + 1, KH(8)); B(x, T - 1, z, x + 1, T, z + 1, g); }
        }
        for (int i = 0; i < 4; i++) {                                                           // a big stone and a cross on each side
            static const char* const CROSS[9] = { "...c...", "..cac..", "...a...", "c..a..c", "caafaac", "c..a..c", "...a...", "..aaa..", "..bab.." };
            int zf = i == 0 ? -11 : 10;
            if (i < 2) { Art('z', zf, 1, -3, T + 10, CROSS, 9, KH(0)); Art('z', i ? 9 : -10, 1, -3, T + 10, (const char* const[]){ "", "...a...", "...a...", "...a...", ".aaaaa.", "...a...", "...a...", "..aaa..", "..bab.." }, 9, KH(0)); }
            else { int xf = i == 2 ? -11 : 10; Art('x', xf, 1, -3, T + 10, CROSS, 9, KH(0)); Art('x', i == 2 ? -10 : 9, 1, -3, T + 10, (const char* const[]){ "", "...a...", "...a...", "...a...", ".aaaaa.", "...a...", "...a...", "..aaa..", "..bab.." }, 9, KH(0)); }
        }
        B(-3, T - 2, -13, 3, T + 1, -11, KH(2)); B(-2, T - 3, -13, 2, T + 2, -11, KH(2)); B(-2, T - 2, -14, 2, T + 1, -12, KH(5));                 // the great ruby
        for (int i = 0; i < 4; i++) {                                                           // low points between, a pearl on each
            int sx = i & 1 ? 1 : -1, sz = i & 2 ? 1 : -1, x = sx > 0 ? 7 : -9, z = sz > 0 ? 7 : -9;
            B(x, T + 2, z, x + 2, T + 5, z + 2, KH(0)); B(x - (sx < 0 ? 0 : 0), T + 5, z, x + 2, T + 7, z + 2, KH(8));
        }
        for (int k = -9; k < 9; k++) {                                                          // arches, pearls along them
            float f = (k + 0.5f) / 9.6f;
            int y = T + 4 + (int)(7.5f * sqrtf(1.0f - f * f));
            B(k, y, -1, k + 1, y + 2, 1, KH(0)); B(-1, y, k, 1, y + 2, k + 1, KH(0));
            if (((k + 20) % 3) == 1) { V(k, y + 2, 0, KH(8)); V(0, y + 2, k, KH(8)); }
        }
        Ell(0, T + 14.0f, 0, 2.6f, 2.6f, 2.6f, T + 11, KH(6)); B(-3, T + 13, -3, 3, T + 14, 3, KH(2)); B(-1, T + 16, 0, 1, T + 21, 1, KH(2)); B(-2, T + 18, 0, 2, T + 20, 1, KH(2)); 
        break; }
    case 9: {  // Halo: a slim gold circlet with a pair of white wings at the temples (the halo itself
               // is a moving part: a sun of gold and light, turning over the head)
        HS(T - 4, T - 2, 8.9f, 10.0f, KH(2)); if (!CAPPED) B(-2, T - 5, -11, 2, T - 1, -9, KH(3));
        B(-1, T - 4, -12, 1, T - 2, -10, KH(7)); V(-1, T - 1, -10, KH(2)); V(0, T - 1, -10, KH(2));
        for (int s = 0; s < 2; s++) {
            static const char* const W0[14] = {                                                  // from the side: feathers sweeping up and back
                "............gg", "..........eeeg", ".........eeee.", ".......eeeeefg", ".....eeeeeffe.", "....eeeeeefeeg", "...eeeefffeee.", "..eeeefeeeeeg.", ".deeefeeeeef..", ".deeeeeeeffg..", "dcceeeeffee...", "dcceeefeeg....", ".dcceeeg......", "..dd.ee......." };
            static const char* const W1[14] = { "", "", "", "", ".......ee.....", "......eee.....", ".....eee......", "....eee.......", "...eee........", "..eeee........", "..ceee........", "..cee.........", "", "" };
            int x = s ? 10 : -11, o = CAPPED ? (s ? 3 : -3) : 0;
            Art('x', x + o, 1, -5, T + 5, W0, 14, KH(0)); Art('x', x + o + (s ? 1 : -1), 1, -5, T + 5, W1, 14, KH(0));
        }
        break; }
    case 10: {  // Drip Cap: a black snapback with gold poured over the top, running down in fat
                // drips; a huge iced diamond on the front, a gold-edged flat brim (one drop falls)
        HDome(T - 5, 13, 10.4f, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T - 5; y < T + 8; y++) if (Gt(x, y, z) && (x == -1 || x == 0 || z == 0 || z == -1)) V(x, y, z, KH(1));   // panels
        for (int z = -12; z < 12; z++) for (int x = -12; x < 12; x++) {                          // the gold
            float a = angOf(x, z), d = sq4(x, z);
            int i = (int)floorf((a + 3.1416f) * 3.4f), len = (int)(hsh((unsigned)(i * 7 + 3)) % 9);
            if (d >= 11.6f) continue;
            float edge = (a + 3.1416f) * 3.4f - i;                                              // rounded drips: full in the middle of each strip
            int y0 = T + 6 - ((edge > 0.18f && edge < 0.82f) ? len : 0);
            for (int y = T + 9; y >= y0; y--) {
                bool skin = !Gt(x, y, z) && (Gt(x - 1, y, z) == KH(0) || Gt(x + 1, y, z) == KH(0) || Gt(x, y, z - 1) == KH(0) || Gt(x, y, z + 1) == KH(0) || Gt(x, y - 1, z) == KH(0) || Gt(x - 1, y, z) == KH(1) || Gt(x + 1, y, z) == KH(1) || Gt(x, y, z - 1) == KH(1) || Gt(x, y, z + 1) == KH(1) || Gt(x, y - 1, z) == KH(1));
                if (skin) V(x, y, z, y == y0 && y0 < T + 6 ? KH(4) : KH(2));
            }
        }
        B(-2, T + 8, -2, 2, T + 10, 2, KH(4));                                                   // the button
        HS(T - 5, T - 4, 9.4f, 11.2f, KH(3));
        B(-4, T - 4, 8, 4, T, 12, 0); for (int x = -4; x < 4; x++) for (int z = 7; z < 9; z++) V(x, T - 4, z + 1, x & 1 ? KH(4) : KH(8)); B(-5, T - 4, 9, -4, T + 1, 12, KH(3)); B(4, T - 4, 9, 5, T + 1, 12, KH(3)); B(-4, T, 9, 4, T + 1, 12, KH(3));      // the snap strap at the back
        for (int z = -21; z < -9; z++) for (int x = -9; x < 9; x++) {                             // the brim
            float d = (x + 0.5f) * (x + 0.5f) / 81.0f + (z > -14 ? 0 : (z + 14.0f) * (z + 14.0f) / 50.0f);
            if (d > 1.0f) continue;
            bool rim = (x + (x < 0 ? -1.5f : 2.5f)) * (x + (x < 0 ? -1.5f : 2.5f)) / 81.0f + (z > -13 ? 0 : (z + 12.6f) * (z + 12.6f) / 50.0f) > 1.0f;
            V(x, T - 5, z, KH(8)); V(x, T - 4, z, rim ? KH(2) : KH(0));
            if (rim) V(x, T - 5, z, KH(3));
        }
        for (int z = -4; z < 1; z++) for (int x = 0; x < 5; x++) if ((z + 1.5f) * (z + 1.5f) + (x - 2.0f) * (x - 2.0f) < 7.0f) V(x + 2, T - 3, z - 14, KH(9));   // the sticker left on
        static const char* const GEM[9] = { "..eeeeeee..", ".eggfgfgge.", "eggfffffgge", "eghfffffhge", ".ehhfffhhe.", "..ehhfhhe..", "...ehhhe...", "....ehe....", ".....e....." };
        Art('z', -13, 2, -5, T + 5, GEM, 9, KH(0)); Art('z', -14, 1, -5, T + 5, (const char* const[]){ "", "...fgggf...", "..fgggggf..", "...fgggf...", "....fgf....", ".....f....." }, 6, KH(0));
        break; }
    case 11: {  // Bucket Hat: an angler's hat with a stitched, floppy brim, a whole tackle box
                // pinned round it; a caught fish and a float swing from the brim
        for (int y = T - 5; y < T + 6; y++) { float f = (y - T + 5) / 11.0f; HS(y, y + 1, 0, 10.6f - 1.3f * f - (y == T + 5 ? 0.9f : 0.0f), KH(0)); }
        HS(T + 2, T + 3, 8.0f, 10.0f, KH(1));
        for (int z = -16; z < 16; z++) for (int x = -16; x < 16; x++) {
            float d = rnd(x, z), a = angOf(x, z);
            if (d > 15.4f || sq4(x, z) < 9.4f) continue;
            float f = (d - 9.4f) / 6.0f;
            int y = T - 5 + (int)floorf(f * (sinf(a) < -0.5f ? 1.2f : -2.4f) + 0.7f * sinf(a * 4.0f) * f + 0.5f);
            V(x, y, z, d > 14.2f ? KH(2) : ((int)d) % 3 == 0 ? KH(1) : KH(0)); V(x, y + 1, z, d < 11.5f ? KH(0) : Gt(x, y + 1, z));
        }
        HS(T - 3, T, 9.6f, 11.2f, KH(3));                                                        // leather band, and what's hooked in it
        {
            static const char* const FISH[7] = { "...iiii...i", "..iiiiii.ii", ".infffiiii.", "iiiffffiii.", "iifffffiii.", "..iiiiii.ii", "...iiii...i" };      // an orange badge on the front
            Art('z', -12, 1, -5, T + 4, FISH, 7, KH(0)); Art('z', -13, 1, -5, T + 4, (const char* const[]){ "", "....ii.....", "...iiiii...", "...iiiii...", "....iii...." }, 5, KH(0)); B(-3, T - 2, -11, 5, T + 4, -9, KH(3));
        }
        for (int s = 0; s < 2; s++) {
            int x = s ? 11 : -12, xo = s ? 12 : -13;
            Art('x', x, 1, -7, T + 3, (const char* const[]){ "..ee...", ".eeee..", ".eeee..", ".ffff..", ".ffff..", "..ff...", "..j....", "..j.j..", "..jjj.." }, 9, KH(0));       // red and white spoon
            Art('x', xo, 1, -7, T + 3, (const char* const[]){ "", "..ee...", "..ee...", "..ff...", "..ff..." }, 5, KH(0));
            if (s) Art('x', x, 1, 1, T + 4, (const char* const[]){ "...m..m", "..mmmm.", ".lmmmm.", "llmmm..", "lnl....", "jl.....", "j.j....", "jjj...." }, 8, KH(0));               // a fly: teal feathers
            else Art('x', x, 1, 1, T + 3, (const char* const[]){ "..kkkk.", ".knkkkk", "kkkllkk", ".kkkkk.", "..j..j.", ".jj.jj." }, 6, KH(0));                                // a green plug
        }
        Art('z', 11, 1, -8, T + 3, (const char* const[]){ ".ll.....", "llll..jj", "lnll.jjj", ".ll..jj.", "..j...j.", ".jj..jj." }, 6, KH(0));                                   // a duck and a spinner at the back
        Art('z', 11, 1, 2, T + 3, (const char* const[]){ "e..e", "ee.e", ".ee.", "e.ee", ".j..", "jj.." }, 6, KH(0));                                                       // a red worm
        break; }
    case 12: {  // Pith Helmet: a tall explorer's helmet with a wrapped green scarf, a brass compass,
                // a treasure map rolled into the band and a blue quill (it sways)
        HDome(T - 5, 16, 10.9f, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T; y < T + 11; y++) {
            if (!Gt(x, y, z)) continue;
            float a = (angOf(x, z) + 3.1416f) * 0.9549f + 0.25f;                                  // six panels, a raised seam between
            if (a - floorf(a) < 0.16f) V(x, y, z, KH(1)); else if (((int)a & 1)) V(x, y, z, KH(2));
        }
        for (int z = -17; z < 17; z++) for (int x = -15; x < 15; x++) {                           // the brim slopes down, longest front and back
            float d = sqrtf((x + 0.5f) * (x + 0.5f) / (14.2f * 14.2f) + (z + 0.5f) * (z + 0.5f) / (16.2f * 16.2f));
            if (d > 1.0f || sq4(x, z) < 9.0f) continue;
            int y = T - 4 - (int)((d - 0.62f) * 5.5f);
            if (z < -9 && y < T - 5) y = T - 5;
            V(x, y, z, d > 0.93f ? KH(6) : KH(0)); if (d < 0.86f) V(x, y - 1, z, KH(1));
        }
        HS(T - 4, T - 3, 9.0f, 11.1f, KH(4)); HS(T - 3, T - 1, 9.0f, 11.8f, KH(3)); HS(T - 1, T, 9.0f, 11.1f, KH(4)); HS(T, T + 1, 9.0f, 11.5f, KH(3));    // the scarf, wrapped twice
        for (int k = 0; k < 10; k++) B(-3 + k / 4, T - 5 - k, 11 + k / 5, 1 + k / 5, T - 4 - k, 12 + k / 5, k > 7 ? KH(4) : KH(3));     // its loose end
        B(-2, T + 11, -2, 2, T + 12, 2, KH(5)); B(-1, T + 12, -1, 1, T + 13, 1, KH(5)); B(-2, T + 13, -2, 2, T + 14, 2, KH(5));                // vent
        static const char* const COMP[9] = { "...fff...", ".ffkkkff.", ".fkklkkf.", "fkkllkkkf", "fkkkokkkf", "fkkkookkf", ".fkkokkf.", ".ffkkkff.", "...fff..." };
        Art('z', -13, 1, -4, T + 5, COMP, 9, KH(0)); for (int y = -4; y < 5; y++) for (int x = -4; x < 5; x++) if (x * x + y * y < 21) B(x, T + 1 + y, -12, x + 1, T + 2 + y, -9, KH(5));
        static const char* const RING[9] = { "...fff...", ".ff...ff.", ".f.....f.", "f.......f", "f.......f", "f.......f", ".f.....f.", ".ff...ff.", "...fff..." };
        Art('z', -14, 1, -4, T + 5, RING, 9, KH(0));
        for (int k = -7; k < 8; k++) for (int y = -2; y < 2; y++) for (int x = -2; x < 2; x++) {        // the map, rolled, a ribbon round it
            float d = (x + 0.5f) * (x + 0.5f) + (y + 0.5f) * (y + 0.5f);
            if (d > 5.0f) continue;
            bool in = d < 1.0f;
            V(-13 + x, T + 1 + y + (k + 7) / 4, k, k == -7 || k == 7 ? (in ? KH(8) : KH(7)) : abs(k) < 2 ? KH(9) : KH(7));
        }
        if (!CAPPED) for (int s = 0; s < 2; s++) { int x = s ? 9 : -10; B(x, T - 14, -3, x + 1, T - 5, -1, KH(6)); B(x, T - 9, -4, x + 1, T - 7, 0, KH(5)); }                    // chin strap
        break; }
    case 13: {  // Team Bandana: tied tight, white border and big dots, a gold team star, and
                // a radio headset over it, its mic by the mouth (the tails stream behind)
        HDome(T - 5, 13, 10.0f, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T - 5; y < T + 8; y++) {
            if (!Gt(x, y, z)) continue;
            int s = abs(z) > abs(x) ? x : z, v = y - T;
            if (y < T - 3) { V(x, y, z, y == T - 5 ? KH(1) : KH(2)); continue; }
            int m = (s + 48 + (v > 0 ? 3 : 0)) % 6;                                    // two rows of big dots
            if (v >= -2 && v < 3 && v != 0 && m < 2 && z < 6) V(x, y, z, KH(2));
        }
        static const char* const STAR[9] = { "....g....", "....g....", "...ggg...", "ggggggggg", ".ggggggg.", "..ggggg..", "..ggggg..", ".ggg.ggg.", ".g.....g." };
        Art('z', -11, 1, -4, T + 4, STAR, 9, KH(0)); Art('z', -12, 1, -4, T + 4, (const char* const[]){ "", "", "....g....", "...ggg...", "..ggggg..", "...ggg...", "...g.g..." }, 7, KH(0));
        B(-3, T - 5, 9, 3, T - 1, 13, KH(0)); B(-2, T - 4, 13, 2, T - 2, 14, KH(1));                 // the knot
        for (int s = 0; s < 2; s++) {                                                              // headset cups, each with a ring of light
            int x = s ? 8 : -11;
            for (int y = -5; y < 5; y++) for (int z = -5; z < 5; z++) {
                float d = sqrtf((y + 0.5f) * (y + 0.5f) + (z + 0.5f) * (z + 0.5f));
                if (d > 5.0f) continue;
                B(x, E(7) + y, z - 1, x + 3, E(8) + y, z, KH(8));
                int xo = s ? 11 : -12;
                V(xo, E(7) + y, z - 1, d > 3.9f ? KH(4) : d > 2.6f ? KH(5) : KH(3)); if (d < 2.6f) V(s ? 12 : -13, E(7) + y, z - 1, KH(3));
            }
            if (!CAPPED) B(s ? 10 : -12, E(12), -2, s ? 12 : -10, T + 1, 0, KH(4));
        }
        if (!CAPPED) for (int x = -12; x < 12; x++) {                                              // the band over the top
            float f = (x + 0.5f) / 12.0f; int y = T + 1 + (int)(8.6f * sqrtf(1.0f - f * f));
            B(x, y, -2, x + 1, y + 2 + (fabsf(f) > 0.8f ? 2 : 0), 0, fabsf(f) < 0.45f ? KH(8) : KH(3));
        }
        Rod(-12, E(4), -4, -9, E(1), -11, 1, KH(4)); Rod(-9, E(1), -11, -4, E(1), -12, 1, KH(4)); B(-5, E(0), -13, -2, E(3), -11, KH(8)); V(-2, E(1), -12, KH(5));    // the mic
        break; }
    // ---- the rebirth worlds' hats ----
    case 14: {  // Ember Visor (Crimson): a forged iron helm split by lava, a visor over the eyes with
                // a furnace behind it, curled iron horns; the crest is a mane of fire (it flickers)
        HDome(T - 5, 13, 10.4f, KH(0));
        for (int z = -11; z < 11; z++) for (int x = -11; x < 11; x++) for (int y = T - 5; y < T + 8; y++) {
            if (!Gt(x, y, z)) continue;
            if (y < T - 3) V(x, y, z, KH(1)); else if (y >= T + 5) V(x, y, z, KH(4));
            else if (x == -5 || x == 4) V(x, y, z, KH(1));
            else if ((x < -5 || x > 4) && ((z * 2 + y * 3 + 400) % 17) < 2) V(x, y, z, KH(7));       // cracks full of lava
        }
        for (int i = 0; i < 12; i++) { float a = i * 0.5236f + 0.26f, cs = cosf(a), sn = sinf(a), k = 10.5f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn)); V((int)floorf(cs * k), T - 4, (int)floorf(sn * k), KH(5)); }   // brass rivets
        for (int z = -10; z < 11; z++) { int y = topOf(0, z, T + 8, T - 4); if (y > T - 4) { B(-2, y + 1, z, 2, y + 2, z + 1, KH(5)); B(-1, y + 1, z, 1, y + 2, z + 1, KH(8)); } }       // the crest's socket, molten
        B(-9, T - 13, -11, 9, T - 4, -9, KH(0));                                      // the visor
        B(-9, T - 7, -12, 9, T - 5, -11, KH(4)); B(-8, T - 5, -12, 8, T - 4, -11, KH(1)); B(-9, T - 13, -12, 9, T - 12, -11, KH(5));
        B(-8, T - 11, -12, 8, T - 7, -11, KH(6));                                 // the slit's dark frame, the fire in it
        B(-7, T - 11, -13, -1, T - 8, -12, KH(2)); B(1, T - 11, -13, 7, T - 8, -12, KH(2));
        B(-6, T - 10, -13, -2, T - 8, -12, KH(3)); B(2, T - 10, -13, 6, T - 8, -12, KH(3));
        B(-1, T - 13, -14, 1, T - 6, -11, KH(5));                                 // brass nose ridge
        for (int k = 0; k < 4; k++) { V(-6 + k * 2 - (k > 1), T - 13, -13, KH(7)); V(5 - k * 2 + (k > 1), T - 13, -13, KH(7)); }   // breathing holes
        for (int q = 0; q < 2; q++) {                                                      // side guards, hinges, a short horn over each
            int x = q ? 9 : -10;
            B(x, T - 12, -10, x + 1, T - 4, -2, KH(1)); Rc(x, T - 12, -10, x + 1, T - 11, -2, KH(5));
            B(x, T - 9, -4, x + 1, T - 4, 3, KH(0));
            B(q ? 10 : -12, T - 9, -4, q ? 12 : -10, T - 4, 1, KH(5)); B(q ? 12 : -13, T - 8, -3, q ? 13 : -12, T - 5, 0, KH(2));
            float px = 10.5f, py = T + 0.5f, pz = -3.0f;
            for (int i = 0; i < 15; i++) {
                float r = 2.7f - i * 0.14f;
                for (int y = (int)floorf(py - r); y <= (int)ceilf(py + r); y++) for (int xx = (int)floorf(px - r); xx <= (int)ceilf(px + r); xx++) for (int z = (int)floorf(pz - r); z <= (int)ceilf(pz + r); z++) {
                    float dx = xx + 0.5f - px, dy = y + 0.5f - py, dz = z + 0.5f - pz;
                    if (dx * dx + dy * dy + dz * dz <= r * r) V(q ? xx : -1 - xx, y, z, i > 11 ? KH(2) : i > 9 ? KH(7) : i % 4 == 2 ? KH(5) : KH(1));
                }
                px += i < 6 ? 0.75f : 0.2f; py += i < 5 ? 0.15f : 0.95f; pz -= i < 5 ? 0.2f : 0.55f;
            }
        }
        break; }
    case 15: {  // Frost Crown: shards of glacier ice standing in a silver band, a deep fur brim,
                // icicles at the back, and one great snowflake turning over it
        Ell(0, (float)(T - 4), 0, 8.2f, 5.0f, 8.2f, T - 4, KH(3));                           // a cap of snow
        HS(T - 6, T - 3, 8.2f, 12.2f, KH(6)); HS(T - 6, T - 5, 11.3f, 12.2f, 0); HS(T - 4, T - 3, 11.3f, 12.2f, 0);
        HS(T - 3, T, 7.6f, 10.8f, KH(5)); HS(T - 3, T - 2, 10.0f, 11.3f, KH(7)); 
        for (int i = 0; i < 10; i++) {                                                        // the shards: three steps each, leaning out, a lit and a deep facet
            float a = -1.5708f + i * 0.6283f, cs = cosf(a), sn = sinf(a);
            int h = i == 0 ? 18 : (i & 1 ? 14 : 9) - (int)(2.5f + 2.5f * sn), w = i == 0 || (i & 1) ? 4 : 3, y = T;
            int x = (int)floorf(cs * 9.0f - w * 0.5f + 0.5f), z = (int)floorf(sn * 9.0f - w * 0.5f + 0.5f);
            for (int k = 0; k < w; k++) {                                                      // each step one voxel narrower, drawn in from the middle of the crown
                int sh = k == 0 ? h / 2 : k == w - 1 ? 2 : (h - h / 2 - 1) / (w - 2), sw = w - k, x1 = x + sw, z1 = z + sw, m = sw / 2;
                B(x, y, z, x1, y + sh, z1, k == w - 1 ? KH(3) : KH(0));
                if (m && k < w - 1) { if (i & 1) B(x, y, z, x + m, y + sh, z1, KH(1)); else B(x1 - m, y, z, x1, y + sh, z1, KH(2)); }
                y += sh;
                if (cs > 0.3f) x++;
                if (sn > 0.3f) z++;
            }
        }
        B(-1, T + 1, -11, 1, T + 9, -10, KH(4));                                                // light caught inside the tallest one
        static const char* const HEART[7] = { "..ff..", ".ffff.", "ffeeff", "feeeef", "ffeeff", ".ffff.", "..ff.." };
        Art('z', -12, 1, -3, T + 2, HEART, 7, KH(0)); Art('z', -13, 1, -3, T + 2, (const char* const[]){ "", "", "..ee..", ".eeee.", "..ee.." }, 5, KH(0));                       // the heart of the crown
        for (int s = 0; s < 2; s++) B(s ? 11 : -12, T - 3, -2, s ? 12 : -11, T, 2, KH(4));
        for (int i = 0; i < 8; i++) {                                                         // icicles
            int x = -8 + i * 2 + (i > 3), len = 3 + (int)(hsh((unsigned)(i * 5 + 1)) % 5);
            B(x, T - 6 - len, 10, x + 1, T - 6, 12, KH(1)); V(x, T - 7 - len, 10, KH(3));
        }
        break; }
    case 16: {  // Spore Cap (Fungal): a wide glossy mushroom with gills underneath, spots that glow
                // at the heart, little ones growing on it and spores adrift round it
        static const unsigned char R[13] = { 15, 15, 15, 15, 14, 14, 12, 12, 10, 10, 7, 7, 4 };    // the cap's outline, from the rim up
        for (int i = 0; i < 13; i++) Disc(T - 4 + i, 0, R[i] + 0.4f, 0, i < 2 ? KH(1) : i > 9 ? KH(5) : KH(0));
        Disc(T - 5, 0, 15.4f, 0, KH(1));
        for (int z = -14; z < 14; z++) for (int x = -14; x < 14; x++) if (Gt(x, T - 5, z) && x * x + z * z < 180) V(x, T - 5, z, (abs(x) > abs(z) ? z : x) & 1 ? KH(3) : KH(4));   // gills
        static const signed char SPOT[10][4] = {                                              // spots on its skin: angle * 10, y (from T), size * 10
            { -16, 1, 38 }, { -7, 4, 29 }, { 2, 0, 35 }, { 11, 3, 31 }, { 19, 0, 34 }, { 27, 4, 29 }, { 33, 0, 35 }, { -23, 5, 28 }, { 5, 7, 25 }, { -12, 8, 25 } };
        for (int i = 0; i < 10; i++) {                                                         // (each stands a voxel proud of the cap)
            float a = SPOT[i][0] * 0.1f, r = R[SPOT[i][1] + 4], rs = SPOT[i][2] * 0.1f, cx = cosf(a) * r, cy = T + SPOT[i][1] + 0.5f, cz = sinf(a) * r;
            for (int y = T - 2; y <= (int)cy + 4; y++) for (int z = (int)cz - 5; z <= (int)cz + 5; z++) for (int x = (int)cx - 5; x <= (int)cx + 5; x++) {
                float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz, d2 = dx * dx + dy * dy + dz * dz;
                if (d2 > rs * rs) continue;
                if (Gt(x, y, z)) V(x, y, z, d2 < (rs - 1.2f) * (rs - 1.2f) ? KH(2) : KH(3));
                else if (d2 < (rs - 1.7f) * (rs - 1.7f)) V(x, y, z, KH(2));
            }
        }
        if (!CAPPED) {                                                                          // the veil ring and its tatters
            HS(T - 7, T - 5, 9.0f, 10.4f, KH(3));
            for (int i = 0; i < 5; i++) { int k = -8 + i * 4; B(k, T - 9 - (i & 1), 9, k + 2, T - 7, 10, KH(3)); B(-10, T - 9 - (i & 1), k, -9, T - 7, k + 2, KH(3)); B(9, T - 9 - (i & 1), k, 10, T - 7, k + 2, KH(3)); }
        }
        B(6, T + 4, 3, 8, T + 12, 5, KH(3)); B(4, T + 11, 1, 10, T + 13, 7, KH(6)); B(3, T + 11, 2, 11, T + 12, 6, KH(6)); B(5, T + 13, 2, 9, T + 14, 6, KH(6)); B(6, T + 14, 3, 8, T + 15, 5, KH(2)); V(4, T + 12, 0, KH(2)); V(3, T + 12, 4, KH(2));
        B(-7, T + 3, 7, -5, T + 9, 9, KH(3)); B(-9, T + 8, 5, -3, T + 10, 11, KH(6)); B(-8, T + 10, 6, -4, T + 11, 10, KH(6)); B(-7, T + 11, 7, -5, T + 12, 9, KH(2));
        B(-9, T + 3, -4, -8, T + 7, -3, KH(3)); B(-10, T + 6, -5, -7, T + 8, -2, KH(5)); V(-9, T + 8, -4, KH(2));
        break; }
    case 17: {  // Star Diadem (Celestial): an open gold circlet that sweeps up to a glowing star,
                // gems round it, crescent moons at the temples; tiny stars circle above
        for (int z = -13; z < 13; z++) for (int x = -13; x < 13; x++) {
            float dx = x + 0.5f, dz = z + 0.5f, d = sq4(x, z);
            if (d < 9.6f || d > 11.2f) continue;
            int up = dz < 0 && fabsf(dx) < 8.0f ? (int)((8.0f - fabsf(dx)) * 0.85f) : 0;     // the peak at the front
            V(x, T - 5, z, KH(1)); V(x, T - 4, z, KH(0)); V(x, T - 3, z, KH(4));
            for (int k = 1; k <= up; k++) {
                bool rim = k == up || k == up - 1, web = (x + 20 + k) % 3 == 0;              // open filigree between the band and its rim
                if (rim || web) V(x, T - 3 + k, z, k == up ? KH(4) : KH(0));
            }
        }
        for (int i = 0; i < 9; i++) {                                                        // set stones: sapphire, amethyst
            float a = 0.1f + i * 0.7f - 0.35f;
            if (a > 4.2f && a < 5.2f) continue;
            float cs = cosf(a), sn = sinf(a), k = 11.4f / sqrtf(sqrtf(cs * cs * cs * cs + sn * sn * sn * sn));
            int x = (int)floorf(cs * k), z = (int)floorf(sn * k);
            B(x, T - 5, z, x + 1, T - 2, z + 1, i & 1 ? KH(6) : KH(3));
        }
        for (int dy = -8; dy <= 8; dy++) for (int dx = -7; dx <= 7; dx++) {                  // the star: four long points, a hot core
            int ax = abs(dx), ay = abs(dy);
            float f = (ax < ay ? ax : ay) * 2.4f + (ax < ay ? ay : ax * 1.2f);
            if (f <= 8.2f) V(dx, T + 6 + dy, -12, f < 4.0f ? KH(5) : KH(2));
            if (f <= 4.6f) V(dx, T + 6 + dy, -13, KH(5));
            if (f <= 6.2f) V(dx, T + 6 + dy, -11, KH(0));
            if (f <= 4.0f) V(dx, T + 6 + dy, -10, KH(4));
        }
        for (int q = 0; q < 2; q++) {                                                         // crescent moons, a pearl hanging from each
            int x = q ? 11 : -12;
            for (int dy = -5; dy <= 5; dy++) for (int dz = -5; dz <= 5; dz++) {
                float a = dy * dy + dz * dz, b = (dy - 1.8f) * (dy - 1.8f) + (dz - 1.4f) * (dz - 1.4f);
                if (a <= 26.0f && b > 14.0f) B(x, T - 2 + dy, dz, x + 1, T - 1 + dy, dz + 1, KH(4));
            }
            if (!CAPPED) { V(x, T - 8, -1, KH(1)); V(x, T - 9, -1, KH(0)); B(x, T - 12, -2, x + 1, T - 9, 0, KH(3)); V(x, T - 13, -1, KH(5)); }
        }
        break; }
    }
}

// The hat's moving pieces, i = 0 / 1. Fills in how it moves and what it turns round (pv), and
// draws it; returns false when this hat has none.
static bool buildHatFx(int i, W3HatFx* fx, float pv[3]) {
    int T = HTOP;
#define FX(k, x, y, z) (fx->kind = (k), pv[0] = (x), pv[1] = (float)(y), pv[2] = (z))
    switch (HAT * 2 + i) {
    case 2 * 2: {      // Cowboy: the feather in the band
        FX(W3_HFX_SWAY, 9.5f, T - 1, 3);
        static const char* const F[14] = { "...........jj", ".........jjjj", "........jjjj.", ".......iijj..", "......iiiii..", ".....iiiii...", "....iiiii....", "...kkkii.....", "...iikkk.....", "..iiii.......", "..iii........", ".iii.........", ".ik..........", "d............" };
        Art('x', 10, 1, 1, T + 13, F, 14, KH(0)); Art('x', 11, 1, 1, T + 13, (const char* const[]){ "", "...........jj", "..........j..", ".........j...", "........i....", ".......i.....", "......i......", ".....i.......", "....i........", "...i.........", "..i..........", ".i..........." }, 12, KH(0));
        return true; }
    case 2 * 2 + 1: return false;
    case 3 * 2:        // Beanie: the pom-pom
        FX(W3_HFX_WOBBLE, 0, T + 8, 0);
        Ell(0, T + 12.0f, 0, 5.4f, 5.0f, 5.4f, T + 7, KH(6));
        for (int z = -6; z < 6; z += 2) for (int x = -6; x < 6; x += 2) for (int y = T + 7; y < T + 18; y += 2) {     // tufts: some red, some standing out
            unsigned h = hsh((unsigned)(x * 31 + y * 17 + z * 101));
            if (h % 9 == 0) Rc(x, y, z, x + 2, y + 2, z + 2, KH(7));
        }
        for (int k = 0; k < 14; k++) { float a = k * 2.4f, b = -0.4f + k * 0.12f; int x = (int)floorf(cosf(a) * cosf(b) * 5.6f), y = (int)floorf(T + 12 + sinf(b) * 5.2f), z = (int)floorf(sinf(a) * cosf(b) * 5.6f); B(x, y, z, x + 1, y + 1, z + 1, k % 4 ? KH(6) : KH(7)); }
        return true;
    case 5 * 2:        // Wizard: stars and a tiny planet circling the hat
        FX(W3_HFX_ORBIT, 0, T + 6, 0);
        Star4(14, T + 6, 0, 2, KH(5), KH(6)); Star4(-8, T + 9, -12, 1, KH(7), KH(6)); Star4(-10, T + 4, 10, 2, KH(8), KH(6)); Star4(5, T + 11, 13, 1, KH(5), KH(6));
        V(11, T + 9, -8, KH(6)); V(0, T + 3, -15, KH(7)); V(-15, T + 7, 1, KH(6)); V(9, T + 4, 12, KH(8));
        return true;
    case 6 * 2: case 6 * 2 + 1: {   // Fox Ears: one each, they twitch
        FX(i ? W3_HFX_EAR_R : W3_HFX_EAR_L, i ? 5.0f : -5.0f, T, 0);
        for (int h = 0; h < 17; h++) {
            int w = h < 4 ? 10 : 10 - (h - 3) * 9 / 13; if (w < 1) w = 1;
            int off = h / 4, x0 = i ? 1 + off + (10 - w) / 2 : -11 - off + (10 - w) / 2;
            int c = h >= 12 ? KH(2) : KH(0);
            B(x0, T + h - 1, 1, x0 + w, T + h, 3, c); if (w > 2) B(x0 + 1, T + h - 1, 3, x0 + w - 1, T + h, 4, h >= 11 ? KH(2) : KH(1));
            if (w > 3 && h < 13) { B(x0 + 1, T + h - 1, 1, x0 + w - 1, T + h, 2, 0); B(x0 + 1, T + h - 1, 2, x0 + w - 1, T + h, 3, h < 4 ? KH(3) : KH(4)); }      // hollow, pink inside
            if (h < 7 && w > 4) { B(x0 + 2 + (h & 1), T + h - 1, 1, x0 + 3 + (h & 1), T + h, 2, KH(3)); if (h < 5) V(x0 + w - 3 - (h & 1), T + h - 1, 1, KH(3)); }                              // white tufts
        }
        return true; }
    case 9 * 2: {      // Halo: a gold sun round a ring of light
        FX(W3_HFX_HALO, 0, T + 9, 0);
        HRing(T + 8, T + 10, 6.0f, 7.8f, KH(0)); HRing(T + 8, T + 10, 6.5f, 7.2f, KH(1)); HRing(T + 8, T + 10, 7.8f, 9.0f, KH(2)); HRing(T + 8, T + 9, 7.8f, 9.4f, KH(3));
        for (int k = 0; k < 12; k++) {                                                        // rays, long and short
            float a = k * 0.5236f, cs = cosf(a), sn = sinf(a); int n = k & 1 ? 11 : 14;
            for (int r = 9; r < n; r++) { int x = (int)floorf(cs * r), z = (int)floorf(sn * r); B(x, T + 8, z, x + 1, T + 10, z + 1, r > n - 3 ? KH(1) : KH(2)); }
        }
        return true; }
    case 9 * 2 + 1:    // ...and motes of light under it
        FX(W3_HFX_ORBIT, 0, T + 6, 0);
        for (int k = 0; k < 9; k++) { float a = k * 0.698f, r = 5.0f + (k * 5 % 7); V((int)floorf(cosf(a) * r), T + 3 + (k * 3) % 5, (int)floorf(sinf(a) * r), k % 3 ? KH(8) : KH(1)); }
        return true;
    case 10 * 2:       // Drip Cap: a drop of gold that falls off the brim
        FX(W3_HFX_DRIP, 0, T - 5, 0);
        B(6, T - 8, -20, 8, T - 6, -18, KH(2)); B(6, T - 6, -19, 7, T - 5, -18, KH(4));
        return true;
    case 11 * 2: {     // Bucket Hat: the catch of the day, on a line
        FX(W3_HFX_SWING, -11.5f, T - 6, 6);
        B(-12, T - 11, 6, -11, T - 6, 7, KH(9));
        static const char* const F[12] = { "...hh....", "..hhhh...", ".hnhhhh..", ".hhhghhh.", ".hgggghh.", ".gggggghh", "..gggghh.", "..ggghh..", "...ghh...", "....h....", "..hhhhh..", ".hh...hh." };
        Art('x', -13, 3, 2, T - 11, F, 12, KH(0)); for (int k = 0; k < 2; k++) { V(k ? -11 : -13, T - 11, 5, 0); V(k ? -11 : -13, T - 12, 4, KH(0) ? Gt(-12, T - 12, 4) : 0); }
        return true; }
    case 11 * 2 + 1:   // ...and a red and white float
        FX(W3_HFX_SWING, 11.5f, T - 6, 2);
        B(11, T - 9, 2, 12, T - 6, 3, KH(9)); Ell(11.5f, T - 12.0f, 2.5f, 2.6f, 3.0f, 2.6f, T - 16, KH(4)); Rc(8, T - 16, -1, 15, T - 12, 6, KH(5)); B(11, T - 17, 2, 12, T - 14, 3, KH(13));
        return true;
    case 12 * 2: {     // Pith Helmet: the quill
        FX(W3_HFX_SWAY, 11.5f, T - 1, 3);
        static const char* const F[15] = { "..........nn..", "........nmmmn.", ".......mmmmmn.", "......mmmmmmm.", ".....mmmmmmm..", ".....mmmmmm...", "....mmmmmm....", "....mmmmm.....", "...mmmmm......", "...mmmm.......", "..mmmm........", "..mmm.........", "..m...........", ".n............", ".n............" };
        Art('x', 11, 1, 1, T + 13, F, 15, KH(0)); Art('x', 12, 1, 1, T + 13, (const char* const[]){ "", "", "..........n...", ".........n....", "........n.....", ".......n......", "......n.......", "......n.......", ".....n........", ".....n........", "....n.........", "...n..........", "..n...........", ".n............" }, 14, KH(0));
        return true; }
    case 13 * 2:       // Bandana: the two tails
        FX(W3_HFX_SWAY, 0, T - 3, 12);
        for (int s = 0; s < 2; s++) for (int k = 0; k < 13; k++) {
            int w = k < 3 ? 3 : k < 11 ? 4 : 2, x = (s ? 1 : -4) + (s ? k / 3 : -(k / 3)), y = T - 4 - k + (s ? 0 : 1), z = 12 + k / 3 + (s ? 0 : 1);
            B(x, y, z, x + w, y + 1, z + 1, k == 10 ? KH(2) : k > 10 ? KH(1) : KH(0));
            if (k % 4 == 2) { V(x + 1, y, z, KH(2)); V(x + 2, y, z, KH(2)); }
        }
        return true;
    case 14 * 2: {     // Ember Visor: the mane of fire
        FX(W3_HFX_FLAME, 0, T + 2, 2);
        static const char* const F[17] = {                                                      // from the side, blowing back
            "...............k........", "..............kk........", ".........k...kjk....k...", "........kk..kjjk...kk...", "....k...kjk.kjjjk.kjk...", "...kk..kjjkkjcjjkkjjk..k", "...kjk.kjjjjjccjjjjjk.kk", "..kjjkkjjcjjjcccjjcjkkjk", "..kjjjjjccjjcccccjccjjjk", ".kjjcjjcccccchccccccjjk.",
            ".kjccjjccchcchhcchccjjk.", "kjjccccchhhhhhhhhhccjjjk", "kjccchhhhhhhhhhhhhhccjk.", ".jcchhh...........hhccjk", "..chh...............hccj", "...h.................hcc", "......................hh" };
        Art('x', -1, 2, -11, T + 20, F, 17, KH(0));
        for (int r = 4; r < 13; r++) for (int c = 0; F[r][c]; c++) if (F[r][c] == 'c' || F[r][c] == 'h') { if ((c & 1) == 0 || r > 9) { V(-2, T + 20 - r, -11 + c, KH(r > 9 ? 7 : 9)); V(1, T + 20 - r, -11 + c, KH(r > 9 ? 7 : 9)); } }
        return true; }
    case 15 * 2: {     // Frost Crown: the snowflake
        FX(W3_HFX_HALO, 0, T + 17, 1);
        static const char* const F[13] = { "......b......", "....b.b.b....", ".b...bbb...b.", "..bb..b..bb..", "..bbb.b.bbb..", "....bbebb....", "bbbbbeeebbbbb", "....bbebb....", "..bbb.b.bbb..", "..bb..b..bb..", ".b...bbb...b.", "....b.b.b....", "......b......" };
        Art('z', 1, 1, -6, T + 23, F, 13, KH(0));
        return true; }
    case 16 * 2:       // Spore Cap: spores adrift
        FX(W3_HFX_ORBIT, 0, T + 4, 0);
        for (int k = 0; k < 11; k++) { float a = k * 1.9f, r = 14.0f + (k * 3) % 5; int x = (int)floorf(cosf(a) * r), y = T - 2 + (k * 5) % 14, z = (int)floorf(sinf(a) * r); int w = k % 4 == 0 ? 2 : 1; B(x, y, z, x + w, y + w, z + w, k % 3 ? KH(7) : KH(2)); }
        return true;
    case 17 * 2: {     // Star Diadem: a ring of tiny stars
        FX(W3_HFX_ORBIT, 0, T + 8, 0);
        for (int k = 0; k < 10; k++) {
            float a = k * 0.6283f; int x = (int)floorf(cosf(a) * 11.0f), y = T + 7 + (k & 1) * 3, z = (int)floorf(sinf(a) * 11.0f);
            if (k % 3 == 0) { B(x - 1, y, z, x + 2, y + 1, z + 1, KH(2)); B(x, y - 1, z, x + 1, y + 2, z + 1, KH(2)); V(x, y, z, KH(5)); B(x, y, z - 1, x + 1, y + 1, z + 2, KH(2)); }
            else V(x, y, z, k % 3 == 1 ? KH(5) : KH(7));
        }
        return true; }
    }
    return false;
#undef FX
}
#undef E
