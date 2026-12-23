// The Wardrobe's outfits. Part of wardrobe3d.c (included there once, after hats3d.h, whose
// Art / Rod / Star4 it uses).
//
// Each outfit dresses the torso (buildTorso, which also carries what's strapped to the back), the
// arms, the legs and the piece that hangs and swings behind (buildBack: capes, tails, scarves).
// You see your miner from behind most of the time, so every outfit has something on its back.
// Colors: OUTDYE, one row per outfit in the O_* order; in Art() pictures a..t = O_TOP..O_B4.

// O_TOP TOP2 TOP3 BOT BOT2 BOOT BOOT2 | A1..A5 | GLOW GLOW2 SLV SLV2 | B1..B4 (SLV / SLV2 left out = the top's)
static const Dye OUTDYE[W3_NUM_OUTFITS][20] = {
    {   // Classic Overalls: shirt, bib and trousers, boots, brass, thread, leather, rope, hanky; steel, wood, glove
        { 62, 126, 224, CM_CLOTH }, { 40, 88, 176, CM_CLOTH }, { 116, 172, 246, CM_CLOTH }, { 158, 96, 50, CM_CANVAS }, { 114, 66, 34, CM_CANVAS }, { 82, 54, 38, CM_LEATHER }, { 42, 28, 24, CM_LEATHER },
        { 250, 196, 70, CM_SHINE }, { 232, 170, 104, CM_PLAIN }, { 104, 62, 34, CM_LEATHER }, { 226, 200, 146, CM_ROPE }, { 226, 48, 48, CM_CLOTH }, { 0 }, { 0 }, { 0 }, { 0 },
        { 176, 184, 200, CM_STEEL }, { 206, 150, 84, CM_WOOD }, { 196, 142, 78, CM_LEATHER } },
    {   // Forest Ranger: tunic, leggings, boots, gold, red, leather, bowstring, lacing; leaf gem; arrow wood, bow wood, pouch, blue fletching
        { 64, 152, 62, CM_LEAF }, { 40, 108, 46, CM_CLOTH }, { 122, 196, 82, CM_LEAF }, { 152, 128, 82, CM_CLOTH }, { 112, 92, 58, CM_CLOTH }, { 104, 66, 38, CM_LEATHER }, { 64, 40, 24, CM_LEATHER },
        { 250, 200, 74, CM_SHINE }, { 220, 52, 44, CM_CLOTH }, { 128, 80, 42, CM_LEATHER }, { 176, 160, 128, CM_PLAIN }, { 206, 186, 142, CM_CLOTH }, { 120, 255, 140, CM_GLOW }, { 0 }, { 0 }, { 0 },
        { 222, 184, 124, CM_PLAIN }, { 146, 84, 38, CM_WOOD }, { 166, 108, 58, CM_LEATHER }, { 70, 160, 236, CM_FEATHER } },
    {   // Fisher's Raincoat: slicker, waders, rubber boots, wood, rope, lining, light strip; wicker, fish
        { 255, 214, 30, CM_PAINT }, { 212, 158, 14, CM_PAINT }, { 255, 238, 120, CM_PAINT }, { 62, 112, 88, CM_LEATHER }, { 42, 82, 64, CM_LEATHER }, { 30, 92, 74, CM_PAINT }, { 16, 52, 44, CM_LEATHER },
        { 168, 104, 52, CM_WOOD }, { 244, 232, 196, CM_ROPE }, { 44, 92, 168, CM_CLOTH }, { 226, 242, 250, CM_HOLO }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 },
        { 206, 152, 86, CM_ROPE }, { 146, 98, 50, CM_ROPE }, { 96, 168, 220, CM_MAIL }, { 206, 226, 240, CM_MAIL } },
    {   // Diamond Suit
        { 226, 246, 254, CM_SILK }, { 170, 214, 236, CM_SILK }, { 255, 255, 255, CM_SILK }, { 206, 234, 248, CM_SILK }, { 158, 200, 226, CM_SILK }, { 92, 190, 232, CM_GEM }, { 54, 136, 190, CM_GEM },
        { 110, 226, 255, CM_GEM }, { 52, 164, 232, CM_GEM }, { 216, 252, 255, CM_GEM }, { 0 }, { 0 }, { 130, 250, 255, CM_LIGHT }, { 0 }, { 0 }, { 0 }, { 214, 224, 240, CM_SHINE } },
    {   // Shadow Ninja: wrap, plates, trousers, tabi, scarlet, mail, steel, strap; fuse; gold
        { 56, 54, 72, CM_CLOTH }, { 34, 32, 46, CM_PAINT }, { 92, 90, 112, CM_CLOTH }, { 40, 38, 52, CM_CLOTH }, { 24, 22, 32, CM_CLOTH }, { 196, 26, 44, CM_CLOTH }, { 126, 14, 32, CM_CLOTH },
        { 226, 28, 48, CM_SILK }, { 148, 12, 34, CM_SILK }, { 128, 130, 148, CM_MAIL }, { 214, 220, 234, CM_STEEL }, { 28, 26, 36, CM_CLOTH }, { 255, 170, 60, CM_GLOW }, { 0 }, { 0 }, { 0 },
        { 250, 194, 64, CM_SHINE } },
    {   // Dragon Scale
        { 224, 40, 34, CM_SCALE }, { 150, 18, 30, CM_LEATHER }, { 255, 98, 50, CM_SCALE }, { 104, 26, 32, CM_SCALE }, { 66, 16, 24, CM_SCALE }, { 246, 186, 60, CM_SCALE }, { 188, 126, 34, CM_SCALE },
        { 255, 200, 64, CM_SHINE }, { 200, 134, 34, CM_GOLD }, { 250, 238, 204, CM_HORN }, { 255, 176, 84, CM_HORN }, { 0 }, { 255, 176, 40, CM_FLAME }, { 0 }, { 224, 40, 34, CM_SCALE }, { 0 } },
    {   // Speedrunner: orange, white, black sole; side stripe, bolt, ribbon; boosters
        { 255, 122, 20, CM_PAINT }, { 206, 78, 10, CM_PAINT }, { 252, 252, 255, CM_PAINT }, { 238, 240, 248, CM_SILK }, { 186, 190, 206, CM_SILK }, { 34, 34, 44, CM_LEATHER }, { 90, 240, 255, CM_LIGHT },
        { 255, 116, 20, CM_PAINT }, { 206, 212, 224, CM_STEEL }, { 255, 236, 60, CM_LIGHT }, { 255, 66, 40, CM_PAINT }, { 60, 120, 240, CM_SILK }, { 96, 236, 255, CM_FLAME }, { 236, 255, 255, CM_GLOW }, { 0 }, { 0 },
        { 255, 206, 60, CM_SHINE }, { 255, 246, 190, CM_GLOW }, { 150, 158, 176, CM_BRUSHED } },
    {   // Golden Suit: cloth of gold, shoes; shirt, bow, rose, button; diamond; burgundy satin, rose heart, leaf
        { 255, 204, 60, CM_SILK }, { 206, 150, 30, CM_SILK }, { 255, 236, 140, CM_SHINE }, { 246, 188, 50, CM_SILK }, { 194, 138, 28, CM_SILK }, { 44, 32, 28, CM_PAINT }, { 24, 18, 16, CM_LEATHER },
        { 255, 253, 246, CM_CLOTH }, { 34, 30, 40, CM_VELVET }, { 224, 26, 52, CM_VELVET }, { 206, 146, 40, CM_GOLD }, { 0 }, { 196, 246, 255, CM_GEM }, { 0 }, { 0 }, { 0 },
        { 112, 16, 44, CM_SILK }, { 146, 6, 34, CM_VELVET }, { 60, 150, 62, CM_LEAF } },
    {   // Royal Robes: velvet, gold, gold shade, ermine, spots; ruby; sapphire, emerald
        { 138, 48, 206, CM_VELVET }, { 94, 26, 152, CM_VELVET }, { 184, 104, 240, CM_SILK }, { 94, 30, 146, CM_VELVET }, { 64, 18, 108, CM_VELVET }, { 122, 44, 178, CM_VELVET }, { 246, 196, 60, CM_SHINE },
        { 255, 202, 62, CM_SHINE }, { 198, 136, 36, CM_SHINE }, { 253, 251, 247, CM_FUR }, { 34, 30, 38, CM_PLAIN }, { 0 }, { 255, 36, 74, CM_GEM }, { 0 }, { 0 }, { 0 },
        { 64, 146, 255, CM_GEM }, { 46, 232, 126, CM_GEM } },
    {   // Starweave: night velvet, gold, cloak; star glows; pale light, nebula
        { 46, 50, 150, CM_VELVET }, { 30, 30, 104, CM_VELVET }, { 84, 84, 210, CM_NEBULA }, { 44, 38, 130, CM_VELVET }, { 30, 26, 92, CM_VELVET }, { 42, 36, 126, CM_LEATHER }, { 28, 24, 84, CM_LEATHER },
        { 255, 226, 116, CM_SHINE }, { 206, 164, 66, CM_GOLD }, { 78, 48, 176, CM_VELVET }, { 46, 28, 116, CM_VELVET }, { 0 }, { 255, 244, 170, CM_GLOW }, { 150, 220, 255, CM_GLOW }, { 0 }, { 0 },
        { 150, 176, 255, CM_LIGHT }, { 120, 84, 220, CM_NEBULA } },
    {   // Drip Tracksuit: black silk, white sneakers, gold, diamond, bright gold; ice; sole, diamond light, deep
        { 46, 40, 58, CM_SILK }, { 24, 20, 32, CM_KNIT }, { 80, 74, 100, CM_SILK }, { 40, 35, 50, CM_SILK }, { 26, 22, 34, CM_SILK }, { 252, 252, 255, CM_PAINT }, { 200, 202, 216, CM_PAINT },
        { 255, 200, 44, CM_SHINE }, { 206, 138, 22, CM_SHINE }, { 176, 242, 255, CM_GEM }, { 255, 238, 146, CM_SHINE }, { 0 }, { 120, 228, 255, CM_GEM }, { 0 }, { 0 }, { 0 },
        { 160, 90, 255, CM_LIGHT }, { 236, 253, 255, CM_GEM } },
    {   // Keybearer Armor: steel; gold, blue; the five gems; cape light
        { 186, 196, 216, CM_STEEL }, { 122, 132, 158, CM_BRUSHED }, { 230, 238, 250, CM_STEEL }, { 96, 104, 126, CM_MAIL }, { 66, 72, 92, CM_MAIL }, { 156, 166, 188, CM_STEEL }, { 98, 106, 128, CM_BRUSHED },
        { 252, 198, 66, CM_SHINE }, { 34, 62, 158, CM_VELVET }, { 255, 50, 54, CM_GEM }, { 96, 220, 255, CM_GEM }, { 86, 236, 100, CM_GEM }, { 236, 84, 246, CM_GEM }, { 255, 226, 80, CM_GEM }, { 0 }, { 0 },
        { 62, 100, 216, CM_VELVET } },
    {   // Trader's Vest: linen, trousers, boots, vest, vest shade, brass, purse, scarf; lantern, potion; pack, carpet, blue potion
        { 246, 238, 218, CM_CLOTH }, { 206, 194, 166, CM_CLOTH }, { 255, 252, 242, CM_CLOTH }, { 116, 82, 58, CM_CANVAS }, { 82, 56, 40, CM_CANVAS }, { 86, 54, 34, CM_LEATHER }, { 54, 34, 24, CM_LEATHER },
        { 172, 78, 38, CM_LEATHER }, { 116, 50, 26, CM_LEATHER }, { 250, 200, 72, CM_SHINE }, { 172, 128, 76, CM_LEATHER }, { 22, 166, 154, CM_SILK }, { 255, 206, 96, CM_LIGHT }, { 255, 74, 128, CM_LIGHT }, { 0 }, { 0 },
        { 188, 132, 74, CM_LEATHER }, { 198, 36, 58, CM_VELVET }, { 80, 170, 255, CM_LIGHT } },
    // ---- the rebirth worlds' outfits ----
    {   // Emberforge Plate
        { 88, 80, 98, CM_IRON }, { 54, 48, 62, CM_IRON }, { 144, 136, 156, CM_STEEL }, { 54, 42, 48, CM_LEATHER }, { 36, 28, 34, CM_LEATHER }, { 70, 60, 74, CM_IRON }, { 30, 25, 30, CM_LEATHER },
        { 232, 156, 70, CM_SHINE }, { 162, 100, 44, CM_GOLD }, { 126, 32, 28, CM_VELVET }, { 176, 54, 34, CM_VELVET }, { 240, 70, 26, CM_FLAME }, { 255, 144, 36, CM_FLAME }, { 255, 230, 136, CM_GLOW }, { 74, 67, 84, CM_IRON }, { 0 } },
    {   // Glacier Parka
        { 62, 148, 222, CM_CLOTH }, { 36, 102, 176, CM_CLOTH }, { 140, 208, 250, CM_CLOTH }, { 62, 74, 108, CM_CLOTH }, { 44, 53, 80, CM_CLOTH }, { 158, 112, 78, CM_LEATHER }, { 88, 62, 50, CM_LEATHER },
        { 252, 253, 255, CM_FUR }, { 206, 220, 242, CM_FUR }, { 255, 140, 40, CM_ROPE }, { 212, 160, 96, CM_WOOD }, { 40, 56, 92, CM_LEATHER }, { 150, 242, 255, CM_LIGHT }, { 0 }, { 0 }, { 0 } },
    {   // Mycelium Mantle
        { 90, 140, 68, CM_LEAF }, { 56, 98, 48, CM_LEAF }, { 142, 194, 90, CM_LEAF }, { 98, 74, 60, CM_BARK }, { 70, 52, 44, CM_BARK }, { 124, 88, 58, CM_LEATHER }, { 76, 54, 40, CM_LEATHER },
        { 240, 74, 122, CM_CAP }, { 170, 44, 86, CM_CAP }, { 246, 230, 202, CM_FLESH }, { 200, 168, 146, CM_FLESH }, { 48, 132, 76, CM_LEAF }, { 190, 255, 130, CM_SPARKLE }, { 110, 244, 218, CM_GLOW }, { 120, 92, 66, CM_BARK }, { 84, 64, 50, CM_BARK } },
    {   // Star Voyager Suit
        { 240, 244, 254, CM_PAINT }, { 184, 194, 218, CM_CLOTH }, { 255, 255, 255, CM_PAINT }, { 226, 232, 246, CM_CLOTH }, { 168, 176, 200, CM_CLOTH }, { 104, 84, 184, CM_PAINT }, { 50, 46, 92, CM_LEATHER },
        { 122, 84, 226, CM_SILK }, { 76, 50, 160, CM_CLOTH }, { 255, 206, 80, CM_SHINE }, { 130, 140, 164, CM_BRUSHED }, { 255, 84, 92, CM_GLOW }, { 104, 236, 255, CM_LIGHT }, { 255, 240, 160, CM_FLAME }, { 0 }, { 0 } },
};

// torso box with rounded vertical edges: x -TW..TW, z -TD..TD
static void roundBox(int x0, int y0, int z0, int x1, int y1, int z1, int r, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int ex = x - x0 < x1 - 1 - x ? x - x0 : x1 - 1 - x, ez = z - z0 < z1 - 1 - z ? z - z0 : z1 - 1 - z;
        if (ex + ez < r) continue;
        V(x, y, z, c);
    }
}
static void shell(int x0, int y0, int z0, int x1, int y1, int z1, int r, int c) {   // hollow rounded box (skirts)
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) {
        int ex = x - x0 < x1 - 1 - x ? x - x0 : x1 - 1 - x, ez = z - z0 < z1 - 1 - z ? z - z0 : z1 - 1 - z;
        if (ex + ez < r) continue;
        if (ex > 0 && ez > 0 && ex + ez > r) continue;
        V(x, y, z, c);
    }
}
// paint the front / back of the torso (covers the chamfers too)
static void FR(int x0, int y0, int x1, int y1, int c) { Rc(x0, y0, -TD, x1, y1, -TD + 2, c); }
static void BK(int x0, int y0, int x1, int y1, int c) { Rc(x0, y0, TD - 2, x1, y1, TD, c); }
static void AROUND(int y0, int y1, int c) { Rc(-TW - 1, y0, -TD - 1, TW + 1, y1, TD + 1, c); }
static void FP(int x0, int y0, int x1, int y1, int c) { B(x0, y0, -TD - 1, x1, y1, -TD, c); }   // protruding from the front

// What's strapped to the back can reach up behind the head, but not into it.
static void clearHead(void) {
    for (int y = NECK; y < NECK + 9; y++) for (int z = -9; z < 9; z++) for (int x = -9; x < 9; x++) if (Gt(x, y, z)) V(x, y, z, 0);
}

static void buildTorso(void) {
    roundBox(-TW, HIP, -TD, TW, NECK, TD, 2, KO(O_TOP));
    // round the shoulders
    for (int z = -TD; z < TD; z++) { V(-TW, NECK - 1, z, 0); V(TW - 1, NECK - 1, z, 0); }
    switch (OUT) {
    case 0: {  // Classic Overalls: canvas bib on crossed straps, a tool belt with a hammer and a pouch,
               // a hanky in the bib, a coil of rope and a rolled blanket on the back
        AROUND(HIP, HIP + 5, KO(O_BOT));
        FR(-4, HIP, 4, NECK - 4, KO(O_BOT)); B(-4, HIP + 4, -TD - 1, 4, NECK - 4, -TD, KO(O_BOT)); B(-4, NECK - 5, -TD - 1, 4, NECK - 4, -TD, KO(O_A2));     // the bib, its stitched edge
        for (int s = 0; s < 2; s++) {
            int x = s ? 3 : -5;
            B(x, NECK - 4, -TD - 1, x + 2, NECK, -TD, KO(O_BOT)); B(x, NECK, -TD, x + 2, NECK + 1, TD, KO(O_BOT)); B(x, NECK - 5, -TD - 2, x + 2, NECK - 3, -TD - 1, KO(O_A1));          // straps, brass buckles
        }
        for (int k = 0; k < NECK - HIP - 4; k++) { int x = -4 + k * 7 / (NECK - HIP - 5); BK(x - 1, NECK - 1 - k, x + 1, NECK - k, KO(O_BOT)); BK(-x - 1, NECK - 1 - k, -x + 1, NECK - k, KO(O_BOT)); }     // crossed at the back
        B(-3, HIP + 4, -TD - 2, 2, HIP + 7, -TD - 1, KO(O_BOT2)); B(-3, HIP + 6, -TD - 2, 2, HIP + 7, -TD - 1, KO(O_A2)); B(-2, HIP + 7, -TD - 2, 0, HIP + 9, -TD - 1, KO(O_A5)); V(1, HIP + 7, -TD - 2, KO(O_B2)); V(1, HIP + 8, -TD - 2, KO(O_B2));   // pocket, hanky, pencil
        AROUND(HIP, HIP + 3, KO(O_BOT2)); B(-TW - 1, HIP, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A3)); B(-TW, HIP, -TD, TW, HIP + 2, TD, KO(O_A3)); B(-2, HIP - 1, -TD - 2, 2, HIP + 3, -TD, KO(O_A1)); B(-1, HIP, -TD - 2, 1, HIP + 2, -TD - 1, KO(O_A3));   // belt
        B(-TW - 2, HIP - 5, -3, -TW, HIP + 1, 2, KO(O_A3)); B(-TW - 3, HIP - 1, -3, -TW, HIP + 1, 2, KO(O_B3)); V(-TW - 3, HIP - 2, -1, KO(O_A1));                                // pouch
        B(TW, HIP - 6, -1, TW + 1, HIP + 4, 0, KO(O_B2)); B(TW, HIP + 2, -4, TW + 2, HIP + 5, 3, KO(O_B1)); B(TW, HIP - 1, -2, TW + 2, HIP + 1, 1, KO(O_A3));                                   // hammer in its loop
        for (int y = 0; y < 9; y++) for (int x = -5; x < 5; x++) {                                                                                                       // the rope
            float d = sqrtf((x + 0.5f) * (x + 0.5f) + (y - 4.0f) * (y - 4.0f));
            if (d < 4.7f && d > 2.2f) B(x, HIP + 3 + y, TD, x + 1, HIP + 4 + y, d > 3.5f ? TD + 2 : TD + 3, KO(O_A4));
        }
        B(-1, HIP + 9, TD, 1, HIP + 13, TD + 4, KO(O_A3)); B(-1, HIP + 2, TD, 1, HIP + 5, TD + 4, KO(O_A3));
        break; }
    case 1: {  // Forest Ranger: a scalloped leaf cape over the shoulders, a strap of pouches, a
               // quiver full of arrows and a longbow on the back
        AROUND(HIP, HIP + 2, KO(O_BOT));
        for (int x = -TW; x < TW; x += 3) FR(x, HIP + 3, x + 1, NECK - 5, KO(O_TOP2));                          // laced tunic
        FR(-1, HIP + 3, 1, NECK - 4, KO(O_A5)); for (int y = HIP + 4; y < NECK - 4; y += 2) FP(-1, y, 1, y + 1, KO(O_A3));
        shell(-TW - 1, HIP - 4, -TD - 1, TW + 1, HIP + 1, TD + 1, 2, KO(O_TOP)); for (int x = -TW - 1; x < TW + 1; x++) for (int z = -TD - 1; z < TD + 1; z++) if (((x + z + 40) % 4) < 2) V(x, HIP - 4, z, 0); else if (Gt(x, HIP - 4, z)) V(x, HIP - 4, z, KO(O_TOP3));     // tunic skirt
        B(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 3, TD + 1, KO(O_A3)); B(-2, HIP, -TD - 2, 2, HIP + 4, -TD - 1, KO(O_A1)); B(-1, HIP + 1, -TD - 2, 1, HIP + 3, -TD - 1, KO(O_A3));             // belt
        B(-TW - 2, HIP - 2, -3, -TW, HIP + 2, 1, KO(O_A3)); V(-TW - 3, HIP, -1, KO(O_A1)); B(2, HIP - 2, -TD - 3, 5, HIP + 1, -TD - 1, KO(O_B3)); B(2, HIP, -TD - 3, 5, HIP + 1, -TD - 1, KO(O_BOOT2));  // pouches
        for (int k = 0; k < 11; k++) { int x = -5 + k; B(x, NECK - 3 - k * 9 / 10, -TD - 1, x + 1, NECK - 1 - k * 9 / 10, -TD, KO(O_A3)); }                           // the strap, a leaf pin on it
        for (int y = NECK - 5; y < NECK; y++) {                                                             // the cape: three rows of leaves
            int g = y < NECK - 3 ? 2 : 1;
            shell(-TW - g, y, -TD - g, TW + g, y + 1, TD + g, 2, y == NECK - 3 || y == NECK - 5 ? KO(O_TOP3) : KO(O_TOP));
        }
        for (int x = -TW - 2; x < TW + 2; x++) for (int z = -TD - 2; z < TD + 2; z++) if (((x - z + 40) % 4) < 2) V(x, NECK - 5, z, 0);
        B(-3, NECK - 2, -TD - 2, 3, NECK, -TD, KO(O_A2)); B(-1, NECK - 4, -TD - 3, 1, NECK - 1, -TD - 1, KO(O_A1)); V(-1, NECK - 3, -TD - 3, KO(O_GLOW)); V(0, NECK - 3, -TD - 3, KO(O_GLOW));     // clasp
        for (int k = 0; k < 13; k++) { int x = 1 + k / 4; B(x - 2, HIP - 1 + k, TD + 1 + k / 5, x + 3, HIP + k, TD + 6 + k / 5, k == 1 || k == 10 ? KO(O_A1) : KO(O_A3)); }                // the quiver
        static const signed char AR[5][3] = { { 2, 3, 6 }, { 4, 3, 4 }, { 6, 4, 5 }, { 3, 5, 5 }, { 5, 5, 6 } };
        for (int i = 0; i < 5; i++) { int x = AR[i][0], z = TD + AR[i][1] + 2, y = HIP + 12, h = AR[i][2]; B(x, y, z, x + 1, y + h, z + 1, KO(O_B1)); B(x, y + h - 2, z - (i & 1), x + 1 + (i & 1 ? 0 : 1), y + h + 1, z + 1, i % 2 ? KO(O_A2) : KO(O_B4)); }
        for (int k = 0; k < 21; k++) {                                                                                                                          // the bow, slung across
            float t = k / 20.0f, a = (t - 0.5f) * 2.0f; int x = -10 + (int)(5.6f * a * a + 0.5f), y = HIP - 5 + k; B(x, y, TD + 3, x + (k > 7 && k < 13 ? 2 : 1), y + 1, TD + 5, k > 7 && k < 13 ? KO(O_BOOT2) : KO(O_B2)); if (k > 0 && k < 20) V(-4, y, TD + 4, KO(O_A4));
        }
        break; }
    case 2: {  // Fisher's Raincoat: a shiny slicker with storm flaps and rope toggles, light strips,
               // the hood down, and a wicker creel on the back with a tail sticking out
        shell(-TW - 1, HIP - 6, -TD - 1, TW + 1, NECK - 1, TD + 1, 2, KO(O_TOP)); shell(-TW - 2, HIP - 7, -TD - 2, TW + 2, HIP - 3, TD + 2, 2, KO(O_TOP)); shell(-TW - 2, HIP - 7, -TD - 2, TW + 2, HIP - 6, TD + 2, 2, KO(O_TOP2));
        Rc(-TW - 2, HIP - 5, -TD - 2, TW + 2, HIP - 4, TD + 2, KO(O_A4)); Rc(-TW - 1, NECK - 6, -TD - 1, TW + 1, NECK - 5, TD + 1, KO(O_A4));                         // light strips
        B(-2, HIP - 6, -TD - 3, 2, NECK - 3, -TD - 1, KO(O_TOP)); B(-2, HIP - 6, -TD - 3, -1, NECK - 3, -TD - 2, KO(O_TOP2)); Rc(-2, HIP - 5, -TD - 3, 2, HIP - 4, -TD - 1, KO(O_A4)); Rc(-2, NECK - 6, -TD - 3, 2, NECK - 5, -TD - 1, KO(O_A4));    // storm flap
        for (int i = 0; i < 4; i++) { int y = HIP - 2 + i * 3; B(-3, y, -TD - 4, 2, y + 1, -TD - 3, KO(O_A1)); V(-4, y, -TD - 3, KO(O_A2)); V(2, y, -TD - 3, KO(O_A2)); }      // toggles on rope loops
        for (int s = 0; s < 2; s++) { int x = s ? 3 : -TW - 1; B(x, HIP - 3, -TD - 3, x + 4, HIP + 1, -TD - 1, KO(O_TOP)); B(x, HIP + 1, -TD - 3, x + 4, HIP + 2, -TD - 1, KO(O_TOP3)); V(x + 1, HIP, -TD - 4, KO(O_A1)); }        // pockets
        roundBox(-TW - 1, NECK - 3, -TD - 2, TW + 1, NECK, TD + 1, 2, KO(O_TOP)); Rc(-TW - 1, NECK - 1, -TD - 2, TW + 1, NECK, TD + 1, KO(O_TOP3)); B(-1, NECK - 3, -TD - 2, 1, NECK, -TD - 1, KO(O_TOP2));     // collar
        B(-5, NECK - 4, TD + 1, 5, NECK + 1, TD + 4, KO(O_TOP)); B(-4, NECK - 2, TD + 2, 4, NECK + 1, TD + 3, KO(O_A3)); B(-5, NECK, TD + 1, 5, NECK + 1, TD + 2, KO(O_TOP3));                                   // the hood
        B(-4, HIP - 3, TD + 1, 5, HIP + 6, TD + 6, KO(O_B1)); for (int y = HIP - 2; y < HIP + 5; y += 3) Rc(-4, y, TD + 1, 5, y + 1, TD + 6, KO(O_B2)); B(-5, HIP + 5, TD + 1, 6, HIP + 7, TD + 7, KO(O_B2)); B(-1, HIP + 3, TD + 6, 2, HIP + 6, TD + 7, KO(O_A1)); V(0, HIP + 4, TD + 7, KO(O_A2));   // the creel
        Art('z', TD + 3, 2, 2, HIP + 13, (const char* const[]){ "s...s", "ss.ss", ".sss.", "..t..", ".ttt.", ".sts.", ".sts." }, 7, KO(0));                                                              // somebody's tail
        break; }
    case 3: {  // Diamond Suit: a breastplate cut from one stone round a glowing core, silver
               // edges, and a fan of crystal growing from the back
        AROUND(HIP, HIP + 3, KO(O_A2)); Rc(-TW - 1, HIP + 2, -TD - 1, TW + 1, HIP + 3, TD + 1, KO(O_B1)); B(-2, HIP - 1, -TD - 2, 2, HIP + 3, -TD, KO(O_B1)); B(-1, HIP, -TD - 3, 1, HIP + 2, -TD - 1, KO(O_GLOW));
        for (int y = HIP + 3; y < NECK; y++) for (int x = -TW; x < TW; x++) {                                      // the cut: a diamond, facets lit and deep
            int cy = HIP + 8; float d = fabsf(x + 0.5f) + fabsf(y + 0.5f - cy);
            if (d > 7.0f) continue;
            V(x, y, -TD - 1, (x < 0) != (y < cy) ? KO(O_A2) : KO(O_A1));
            if (d <= 5.0f) V(x, y, -TD - 2, d > 4.0f ? KO(O_B1) : (x < 0) != (y < cy) ? KO(O_A1) : KO(O_A3));
            if (d <= 2.4f) V(x, y, -TD - 3, KO(O_GLOW));
        }
        Rc(-TW, NECK - 2, -TD, TW, NECK, TD, KO(O_B1)); B(-4, NECK - 1, -TD - 1, 4, NECK + 1, -TD + 1, KO(O_A1));
        for (int y = HIP + 3; y < NECK - 2; y += 4) BK(-TW, y, TW, y + 1, KO(O_TOP2));
        {   // the fan: seven shards, the middle ones tallest
            static const signed char SH[7][4] = { { 0, 13, 0, 4 }, { -4, 11, -3, 3 }, { 4, 11, 3, 3 }, { -6, 7, -7, 3 }, { 6, 7, 7, 3 }, { -3, -6, -2, 2 }, { 3, -6, 2, 2 } };      // x, how far up, sideways, width
            for (int i = 0; i < 7; i++) for (int k = 0; k < abs(SH[i][1]) + 1; k++) {
                int n = abs(SH[i][1]), w = SH[i][3] - (k > n * 2 / 3 ? 1 : 0) - (k > n - 2 ? 1 : 0), x = SH[i][0] + SH[i][2] * k / n - w / 2, y = HIP + 6 + (SH[i][1] > 0 ? k : -k), z = TD + (i < 3 ? 1 : 0) + (SH[i][1] > 0 ? k * 5 / 6 : 0);          // (leaning back, clear of the head)
                if (z > TD + 7) z = TD + 7;
                if (w < 1) w = 1;
                if (y >= NECK + 6) continue;
                B(x, y, z, x + w, y + 1, z + 2 + (i == 0), k > n - 3 ? KO(O_A3) : KO(O_A1)); V(x, y, z + 1 + (i == 0), KO(O_A2)); if (i == 0 && k < n - 3) V(x + w / 2, y, z + 3, KO(O_GLOW));
            }
        }
        B(-3, HIP + 4, TD, 3, HIP + 9, TD + 2, KO(O_B1));
        break; }
    case 4: {  // Shadow Ninja: a crossed wrap over lacquered plates laced in red, smoke bombs on the
               // sash, and two katanas crossed on the back
        int top = NECK - 1;
        for (int y = HIP + 3; y <= top; y++) {
            int lx = -5 + (top - y) * 8 / (top - HIP - 3);
            if (lx > 4) lx = 4;
            B(lx, y, -TD - 1, lx + 2, y + 1, -TD, KO(O_A5)); V(lx + 1, y, -TD - 1, KO(O_A2));
        }
        FR(-2, NECK - 3, 2, NECK, KO(O_TOP3)); for (int y = NECK - 3; y < NECK; y++) for (int x = -2; x < 2; x++) if ((x + y) & 1) V(x, y, -TD, KO(O_A3));          // mail at the throat
        for (int k = 0; k < 3; k++) { int y = HIP + 3 + k * 3; B(-TW - 1, y, -2, -TW, y + 2, 3, KO(O_TOP2)); B(TW, y, -2, TW + 1, y + 2, 3, KO(O_TOP2)); BK(-TW, y, TW, y + 1, KO(O_TOP2)); }
        AROUND(HIP, HIP + 3, KO(O_A1)); B(-TW - 1, HIP, -TD - 1, TW + 1, HIP + 3, TD + 1, KO(O_A1)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A2));
        B(-5, HIP - 1, -TD - 3, -1, HIP + 3, -TD - 1, KO(O_A2)); B(-5, HIP - 6, -TD - 2, -3, HIP, -TD - 1, KO(O_A1)); B(-3, HIP - 5, -TD - 2, -1, HIP, -TD - 1, KO(O_A2));                   // the knot
        for (int i = 0; i < 2; i++) { int x = 2 + i * 3; Ell(x + 1.0f, HIP + 0.5f, -TD - 2.0f, 1.5f, 1.6f, 1.6f, HIP - 2, KO(O_TOP3)); V(x, HIP + 2, -TD - 2, KO(O_GLOW)); }                     // smoke bombs, fuses lit
        for (int k = 0; k < 4; k++) for (int s = 0; s < 2; s++) { int x = (s ? 1 : -TW) , y = HIP - 5 + k * 0; if (!k) { B(x, y, -TD - 1, x + TW - 1, HIP, -TD, KO(O_TOP2)); Rc(x, y, -TD - 1, x + TW - 1, y + 1, -TD, KO(O_A1)); B(x, HIP - 5, TD, x + TW - 1, HIP, TD + 1, KO(O_TOP2)); Rc(x, y, TD, x + TW - 1, y + 1, TD + 1, KO(O_A1)); } }   // skirt plates
        roundBox(-TW - 1, NECK - 2, -TD - 1, TW + 1, NECK, TD + 1, 2, KO(O_A1)); Rc(-TW - 1, NECK - 2, -TD - 1, TW + 1, NECK - 1, TD + 1, KO(O_A2));                                      // the scarf
        for (int s = 0; s < 2; s++) for (int i = 0; i < 26; i++) {                                              // the katanas: lacquered sheath, gold guard, wrapped grip
            float f = i / 25.0f;
            int x = (int)floorf((-7.5f + f * 16.0f)), y = (int)floorf(HIP - 4 + f * 21), z = TD + 1 + s * 2 + i * 5 / 18, c = i < 16 ? (i % 6 == 3 ? KO(O_B1) : KO(O_TOP2)) : i == 16 ? KO(O_B1) : (i & 1) ? KO(O_A1) : KO(O_A4);
            if (s) x = -1 - x - 1;
            if (i == 16) B(x - 1, y - 1, z, x + 3, y + 2, z + 2, c); else B(x, y, z, x + 2, y + 2, z + 2, c);
        }
        break; }
    case 5: {  // Dragon Scale: real scales, a plated gold belly, a horned collar, a glowing gem in the
               // belt, and a pair of folded wings (the tail is the back part)
        for (int y = HIP + 2; y < NECK - 1; y++) { int hw = y < HIP + 8 ? 3 : 2 + (NECK - 1 - y) / 2; B(-hw, y, -TD - 1, hw, y + 1, -TD, ((y - HIP) % 3) ? KO(O_A4) : KO(O_A2)); }
        for (int y = HIP + 4; y < NECK - 2; y += 3) { B(-TW - 1, y, -TD, -TW, y + 1, TD, KO(O_TOP3)); B(TW, y, -TD, TW + 1, y + 1, TD, KO(O_TOP3)); }
        B(-TW - 1, HIP, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1)); B(-3, HIP - 1, -TD - 2, 3, HIP + 3, -TD, KO(O_A1)); B(-1, HIP - 1, -TD - 3, 1, HIP + 3, -TD - 1, KO(O_GLOW)); B(-2, HIP, -TD - 3, 2, HIP + 2, -TD - 1, KO(O_GLOW));
        for (int s = 0; s < 2; s++) { int x = s ? 1 : -TW; for (int k = 0; k < 6; k++) { int w = TW - 1 - k / 2; B(s ? x : x + (TW - 1 - w), HIP - 1 - k, -TD - 1, (s ? x : x + (TW - 1 - w)) + w, HIP - k, -TD, k % 3 == 2 ? KO(O_TOP3) : KO(O_TOP)); } }       // a skirt of scales
        roundBox(-TW - 1, NECK - 2, -TD - 1, TW + 1, NECK, TD + 1, 2, KO(O_A1)); for (int x = -5; x < 6; x += 3) { B(x, NECK, TD, x + 1, NECK + 2, TD + 1, KO(O_A3)); V(x, NECK + 2, TD + 1, KO(O_A3)); }
        for (int s = 0; s < 2; s++) {                                                                          // the wings, folded: gold bones, a dark red web
            static const char* const WG[17] = {
                "........j.", ".......hh.", "......hhh.", ".....hhbh.", "....hhbbh.", "...hhbbab.", "..hhbbabb.", ".hhbbabbbh", ".hbbbabbbb", "hhbbabbabb", "hbbbabbabb", "hbbabbab.b", "hbbabbab..", "hb.ab.ab..", "h..ab.a...", "h..a..a...", "...h..h..." };
            for (int r = 0; r < 17; r++) for (int c = 0; c < 10; c++) if (WG[r][c] != '.') {
                int x = s ? 10 - c : c - 11, z = TD + 2 + (c < 5 ? 2 : c < 8 ? 1 : 0);
                V(x, NECK + 3 - r, z, KO(WG[r][c] - 'a')); if (WG[r][c] == 'h') V(x, NECK + 3 - r, z + 1, KO(O_A1));
            }
        }
        B(-3, NECK - 7, TD, 3, NECK - 2, TD + 2, KO(O_TOP2));
        break; }
    case 6: {  // Speedrunner: a slick race jacket with a lightning bolt, chequered flanks, a gold
               // medal, and twin boosters under a race number
        for (int y = HIP; y < NECK; y++) for (int z = -TD + 1; z < TD - 1; z++) { int c = (((y - HIP) / 2 + (z + TD) / 2) & 1) ? KO(O_TOP3) : KO(O_BOOT); if (y < NECK - 1) { V(-TW, y, z, c); V(TW - 1, y, z, c); } }        // chequered flanks
        B(-1, HIP, -TD - 1, 0, NECK, -TD, KO(O_A2)); V(-1, NECK - 3, -TD - 2, KO(O_A2));
        AROUND(HIP, HIP + 2, KO(O_BOOT)); FR(-TW, HIP + 2, TW, HIP + 3, KO(O_A4));
        roundBox(-TW + 1, NECK - 1, -TD, TW - 1, NECK + 1, TD, 2, KO(O_TOP2)); Rc(-TW, NECK, -TD, TW, NECK + 1, TD, KO(O_TOP3)); B(-3, NECK, -TD + 1, 3, NECK + 1, TD - 1, 0);
        Art('z', -TD - 1, 1, -5, NECK - 1, (const char* const[]){ "...jjj", "..jjj.", ".jjj..", "jjjjj.", "..jjj.", ".jjj..", ".jj...", "jj....", "j....." }, 9, KO(0));                                  // the bolt
        B(2, NECK - 3, -TD - 1, 3, NECK, -TD, KO(O_A5)); B(4, NECK - 3, -TD - 1, 5, NECK, -TD, KO(O_A5)); B(3, NECK - 5, -TD - 1, 4, NECK - 2, -TD, KO(O_A5)); Art('z', -TD - 2, 1, 2, NECK - 4, (const char* const[]){ ".q.", "qrq", "qqq", ".q." }, 4, KO(0));    // the medal
        Art('z', TD, 1, -5, NECK - 1, (const char* const[]){ "cccccccccc", "cfffffffc.", "cc..ff..cc", "cccfffcccc", "ccccffcccc", "ccccffcccc", "ccccffcccc", "cccffffccc", "cccccccccc" }, 9, KO(0)); B(-5, NECK - 3, TD, 5, NECK - 1, TD + 1, KO(O_TOP3)); B(-1, NECK - 8, TD, 1, NECK - 2, TD + 1, KO(O_BOOT)); B(-2, NECK - 4, TD, -1, NECK - 3, TD + 1, KO(O_BOOT)); B(-2, NECK - 8, TD, 2, NECK - 7, TD + 1, KO(O_BOOT));     // number 1
        for (int s = 0; s < 2; s++) {                                                                          // boosters
            int x = s ? 1 : -5;
            B(x, HIP - 1, TD, x + 4, HIP + 4, TD + 4, KO(O_B3)); B(x + 1, HIP - 1, TD, x + 3, HIP + 4, TD + 5, KO(O_B3)); B(x, HIP + 2, TD, x + 4, HIP + 3, TD + 5, KO(O_A1)); B(x, HIP + 4, TD + 1, x + 4, HIP + 5, TD + 3, KO(O_A4));
            B(x + 1, HIP - 2, TD + 1, x + 3, HIP - 1, TD + 4, KO(O_BOOT)); B(x + 1, HIP - 4, TD + 1, x + 3, HIP - 2, TD + 4, KO(O_GLOW)); B(x + 1, HIP - 6, TD + 2, x + 2, HIP - 4, TD + 3, KO(O_GLOW2));
        }
        break; }
    case 7: {  // Golden Suit: cloth of gold, burgundy satin lapels, a watch chain, a red rose, long
               // coat tails, and a big jewel-eyed dollar sewn on the back
        int vb = NECK - 8;
        for (int y = vb; y < NECK; y++) {
            int hw = (y - vb + 1) * 4 / 8;
            FR(-hw, y, hw, y + 1, KO(O_A1));
            B(-hw - 2, y, -TD - 1, -hw, y + 1, -TD, KO(O_B1)); B(hw, y, -TD - 1, hw + 2, y + 1, -TD, KO(O_B1));      // lapels
        }
        B(-TW, NECK - 5, -TD - 2, -4, NECK - 4, -TD - 1, KO(O_B1)); B(4, NECK - 5, -TD - 2, TW, NECK - 4, -TD - 1, KO(O_B1));
        B(-1, NECK - 3, -TD - 2, 1, NECK - 2, -TD, KO(O_B1)); B(-3, NECK - 4, -TD - 2, -1, NECK - 1, -TD, KO(O_A2)); B(1, NECK - 4, -TD - 2, 3, NECK - 1, -TD, KO(O_A2)); V(-1, NECK - 5, -TD - 1, KO(O_GLOW)); V(-1, NECK - 7, -TD - 1, KO(O_GLOW));      // bow tie, diamond studs
        B(-1, HIP + 1, -TD - 1, 1, HIP + 2, -TD, KO(O_GLOW)); B(-1, HIP + 3, -TD - 1, 1, HIP + 4, -TD, KO(O_GLOW));
        for (int k = 0; k < 6; k++) V(1 + k, HIP + 3 - (k == 0 || k == 5 ? 0 : k == 1 || k == 4 ? 1 : 2), -TD - 1, k & 1 ? KO(O_A4) : KO(O_TOP3));                       // watch chain
        B(-TW, NECK - 7, -TD - 2, -TW + 3, NECK - 4, -TD, KO(O_A3)); V(-TW + 1, NECK - 6, -TD - 3, KO(O_B2)); V(-TW, NECK - 8, -TD - 1, KO(O_B3)); V(-TW + 2, NECK - 8, -TD - 1, KO(O_B3));                    // the rose
        for (int s = 0; s < 2; s++) { int x = s ? 1 : -TW; for (int k = 0; k < 10; k++) { int w = TW - 1 - (k > 6 ? k - 6 : 0); B(s ? x : x + TW - 1 - w, HIP - 1 - k, TD - 1, (s ? x : x + TW - 1 - w) + w, HIP - k, TD + 1, k == 9 || (k > 5 && 0) ? KO(O_B1) : KO(O_TOP)); } B(s ? 1 : -2, HIP - 9, TD, s ? 2 : -1, HIP + 1, TD + 1, KO(O_B1)); }          // coat tails
        AROUND(HIP, HIP + 1, KO(O_TOP2));
        Art('z', TD, 1, -4, NECK - 1, (const char* const[]){ "...qq...", ".qqqqqq.", "qq.qq.qq", "qq.qq...", ".qqqqqq.", "...qq.qq", "qq.qq.qq", ".qqqqqq.", "...qq..." }, 9, KO(0)); V(-1, NECK - 5, TD + 1, KO(O_GLOW)); V(0, NECK - 5, TD + 1, KO(O_GLOW)); V(-1, NECK - 6, TD + 1, KO(O_GLOW)); V(0, NECK - 6, TD + 1, KO(O_GLOW));
        break; }
    case 8: {  // Royal Robes: velvet to the shins, broad gold borders set with stones, an ermine
               // mantle, a chain of office with a great ruby
        shell(-TW - 1, HIP - 8, -TD - 1, TW + 1, HIP, TD + 1, 2, KO(O_TOP)); shell(-TW - 2, HIP - 9, -TD - 2, TW + 2, HIP - 3, TD + 2, 2, KO(O_TOP));
        for (int x = -TW - 2; x < TW + 2; x += 4) Rc(x, HIP - 7, -TD - 2, x + 1, HIP - 3, TD + 2, KO(O_TOP2));                                // folds
        Rc(-TW - 2, HIP - 9, -TD - 2, TW + 2, HIP - 7, TD + 2, KO(O_A1)); for (int x = -TW; x < TW + 1; x += 4) B(x, HIP - 8, -TD - 3, x + 1, HIP - 7, -TD - 2, x & 4 ? KO(O_B1) : KO(O_B2));
        B(-3, HIP - 7, -TD - 3, 3, NECK - 3, -TD - 1, KO(O_TOP3)); B(-3, HIP - 9, -TD - 3, -2, NECK - 3, -TD - 2, KO(O_A1)); B(2, HIP - 9, -TD - 3, 3, NECK - 3, -TD - 2, KO(O_A1));                          // the front panel...
        for (int y = HIP - 6; y < NECK - 6; y += 4) { B(-1, y, -TD - 4, 1, y + 2, -TD - 3, KO(O_A1)); V(-2, y + 1, -TD - 4, KO(O_A2)); V(1, y + 1, -TD - 4, KO(O_A2)); }                                    // ...with gold lilies
        B(-TW - 1, HIP, -TD - 2, TW + 1, HIP + 2, TD + 1, KO(O_A1)); B(-2, HIP - 1, -TD - 4, 2, HIP + 3, -TD - 2, KO(O_A2)); B(-1, HIP, -TD - 5, 1, HIP + 2, -TD - 3, KO(O_B1));
        roundBox(-TW - 2, NECK - 5, -TD - 2, TW + 2, NECK, TD + 2, 3, KO(O_A3)); roundBox(-TW - 2, NECK - 5, -TD - 2, TW + 2, NECK - 4, TD + 2, 3, KO(O_A3));
        static const signed char SP[12][2] = { { -6, 4 }, { -3, 2 }, { 0, 4 }, { 3, 2 }, { 6, 4 }, { -7, 1 }, { 5, 1 }, { -1, 1 }, { -5, 3 }, { 2, 3 }, { 7, 2 }, { -4, 1 } };
        for (int i = 0; i < 12; i++) { B(SP[i][0], NECK - 1 - SP[i][1], -TD - 3, SP[i][0] + 1, NECK + 1 - SP[i][1], -TD - 2, i < 5 || i > 9 ? KO(O_A4) : 0); B(SP[i][0], NECK - 1 - SP[i][1], TD + 1, SP[i][0] + 1, NECK + 1 - SP[i][1], TD + 2, KO(O_A4)); }
        for (int i = 0; i < 6; i++) { B(-6 + i, NECK - 2 - i, -TD - 4, -4 + i, NECK - i, -TD - 2, i & 1 ? KO(O_A2) : KO(O_A1)); B(4 - i, NECK - 2 - i, -TD - 4, 6 - i, NECK - i, -TD - 2, i & 1 ? KO(O_A2) : KO(O_A1)); }           // the chain of office
        Ell(0, NECK - 8.0f, -TD - 4.0f, 3.0f, 3.0f, 1.6f, NECK - 12, KO(O_A1)); B(-2, NECK - 9, -TD - 7, 2, NECK - 7, -TD - 5, KO(O_GLOW)); B(-1, NECK - 10, -TD - 7, 1, NECK - 6, -TD - 5, KO(O_GLOW));
        break; }
    case 9: {  // Starweave: a robe cut from the night sky, a gold moon at the throat, a sash of
               // light, star clasps
        shell(-TW - 1, HIP - 6, -TD - 1, TW + 1, HIP, TD + 1, 2, KO(O_TOP)); Rc(-TW - 1, HIP - 6, -TD - 1, TW + 1, HIP - 5, TD + 1, KO(O_A1)); for (int x = -TW; x < TW; x += 3) V(x, HIP - 7, -TD - 1, KO(O_GLOW));     // hem of stars
        B(-2, HIP - 6, -TD - 2, 2, NECK - 3, -TD, KO(O_TOP3)); B(-3, HIP - 6, -TD - 2, -2, NECK - 3, -TD - 1, KO(O_A1)); B(2, HIP - 6, -TD - 2, 3, NECK - 3, -TD - 1, KO(O_A1));
        static const signed char CN[6][2] = { { -1, -4 }, { 0, -1 }, { -1, 4 }, { 1, 6 }, { -1, 8 }, { 0, 2 } };
        for (int i = 0; i < 6; i++) V(CN[i][0], HIP + CN[i][1], -TD - 3, i & 1 ? KO(O_GLOW2) : KO(O_GLOW));
        B(-TW - 1, HIP, -TD - 2, TW + 1, HIP + 3, TD + 1, KO(O_A3)); B(-TW - 1, HIP + 1, -TD - 2, TW + 1, HIP + 2, TD + 1, KO(O_B1)); 
        Star4(0, HIP + 1, -TD - 4, 2, KO(O_A1), KO(O_GLOW)); B(-1, HIP, -TD - 3, 2, HIP + 3, -TD - 2, KO(O_A2)); B(3, HIP - 5, -TD - 2, 5, HIP, -TD - 1, KO(O_B1)); B(3, HIP - 6, -TD - 2, 5, HIP - 5, -TD - 1, KO(O_A1));                             // sash
        roundBox(-TW - 1, NECK - 3, -TD - 2, TW + 1, NECK, TD + 2, 2, KO(O_A3)); Rc(-TW - 1, NECK - 3, -TD - 2, TW + 1, NECK - 2, TD + 2, KO(O_A1)); B(-3, NECK, -TD - 1, 3, NECK + 1, TD + 1, KO(O_A1));
        Art('z', -TD - 3, 1, -3, NECK, (const char* const[]){ "..hhh..", ".hhh...", "hhh..m.", "hhh.mmm", "hhh..m.", ".hhhh..", "..hhhh." }, 7, KO(0));                                                      // the moon and its star
        for (int s = 0; s < 2; s++) Star4(s ? TW - 1 : -TW, NECK - 2, -TD - 3, 1, KO(O_GLOW), KO(O_GLOW2));
        break; }
    case 10: { // Drip Tracksuit: gold poured over the shoulders and running down, a chain as
               // thick as a rope with an iced diamond, "DRIP" in gold across the back
        B(-1, HIP, -TD - 1, 0, NECK - 1, -TD, KO(O_A2)); AROUND(HIP, HIP + 2, KO(O_TOP2));
        for (int x = -TW; x < TW; x++) for (int f = 0; f < 2; f++) {                                              // the pour, front and back
            int len = 2 + (int)(hsh((unsigned)((x + 20) / 2 * 5 + f * 31)) % 6), z = f ? TD : -TD - 1;
            if (f && x > -6 && x < 5) len = 2 + len / 4;
            B(x, NECK - 1 - len, z, x + 1, NECK, z + 1, KO(O_A1)); V(x, NECK - 1 - len, z, KO(O_A4));
        }
        Rc(-TW, NECK - 1, -TD, TW, NECK, TD, KO(O_A1));
        roundBox(-TW + 1, NECK, -TD, TW - 1, NECK + 1, TD, 2, KO(O_TOP)); B(-3, NECK, -TD, 3, NECK + 1, TD - 1, 0);                                              // collar
        for (int i = 0; i < 7; i++) {                                                                       // the chain
            int c = (i & 1) ? KO(O_A2) : KO(O_A4), y = NECK - 2 - i;
            B(-5 + i * 5 / 8, y, -TD - 3, -3 + i * 5 / 8, y + 2, -TD - 1, c); B(3 - i * 5 / 8, y, -TD - 3, 5 - i * 5 / 8, y + 2, -TD - 1, c);
        }
        Art('z', -TD - 3, 2, -4, NECK - 7, (const char* const[]){ ".kkkkkk.", "kmmmmmmk", "kmrmmrmk", ".kmmmmk.", "..kmmk..", "...kk..." }, 6, KO(0)); B(-2, NECK - 9, -TD - 4, 2, NECK - 7, -TD - 3, KO(O_B2)); B(-1, NECK - 10, -TD - 4, 1, NECK - 8, -TD - 3, KO(O_GLOW));    // the ice
        Art('z', TD, 1, -TW, NECK - 4, (const char* const[]){ "hh.hhh.h.hh.", "h.hh.hh.h.h.", "h.hhhh.hhh..", "h.hh.hh.h...", "hh.h.hh.h..." }, 5, KO(0));                                                    // DRIP
        for (int k = 0; k < 5; k++) { int x = -TW + 1 + k * 5 / 2, len = 1 + (int)(hsh((unsigned)k * 3 + 1) % 3); B(x, NECK - 8 - len, TD, x + 1, NECK - 8, TD + 1, KO(O_A4)); }
        break; }
    case 11: { // Keybearer Armor: mirror plate edged in gold, the five world keys' gems round a great
               // gold key, a ring of keys on the belt, hinged tassets
        for (int y = HIP + 2; y < NECK - 7; y += 3) { B(-TW - 1, y, -TD - 1, TW + 1, y + 2, TD + 1, KO(O_TOP)); Rc(-TW - 1, y, -TD - 1, TW + 1, y + 1, TD + 1, KO(O_TOP2)); }   // lames
        roundBox(-TW, NECK - 9, -TD - 2, TW, NECK - 1, -TD + 1, 1, KO(O_TOP3)); Rc(-TW, NECK - 9, -TD - 2, TW, NECK - 8, -TD, KO(O_A1)); Rc(-TW, NECK - 2, -TD - 2, TW, NECK - 1, -TD, KO(O_A1)); B(-TW, NECK - 8, -TD - 2, -TW + 1, NECK - 2, -TD - 1, KO(O_A1)); B(TW - 1, NECK - 8, -TD - 2, TW, NECK - 2, -TD - 1, KO(O_A1));
        Art('z', -TD - 3, 1, -2, NECK - 2, (const char* const[]){ ".hhh.", "hh.hh", "h.m.h", "hh.hh", ".hhh.", "..h..", "..hh.", "..h..", "..hh." }, 9, KO(0));                                                          // the key
        static const int GEM[5] = { O_A5, O_A3, O_A4, O_GLOW, O_GLOW2 }; static const signed char GP[5][2] = { { -5, -4 }, { 4, -4 }, { -4, -7 }, { 3, -7 }, { 0, 1 } };            // Haven, Crimson, Frost, Fungal, Celestial
        for (int i = 0; i < 4; i++) B(GP[i][0], NECK + GP[i][1], -TD - 3, GP[i][0] + 1, NECK + GP[i][1] + 2, -TD - 2, KO(GEM[i]));
        B(-TW - 1, HIP, -TD - 2, TW + 1, HIP + 2, TD + 1, KO(O_BOT2)); Rc(-TW - 1, HIP + 1, -TD - 2, TW + 1, HIP + 2, TD + 1, KO(O_A1)); B(-2, HIP - 1, -TD - 3, 2, HIP + 3, -TD - 1, KO(O_A1)); B(-1, HIP, -TD - 4, 1, HIP + 2, -TD - 2, KO(O_GLOW2));
        for (int s = 0; s < 2; s++) { int x = s ? 1 : -TW - 1; for (int k = 0; k < 2; k++) { B(x, HIP - 3 - k * 3, -TD - 2 + k, x + TW, HIP - k * 3, -TD - 1 + k, KO(O_TOP)); Rc(x, HIP - 3 - k * 3, -TD - 2 + k, x + TW, HIP - 2 - k * 3, -TD - 1 + k, KO(O_A1)); } }          // tassets
        B(TW + 1, HIP - 2, -2, TW + 2, HIP + 1, 1, KO(O_A1)); V(TW + 1, HIP - 1, -1, 0); Art('x', TW + 1, 1, -4, HIP - 3, (const char* const[]){ "h..k..", "hh.k.j", "h..kkj", "hh...j", "....jj" }, 5, KO(0));       // keys on a ring
        roundBox(-TW, NECK - 1, -TD - 1, TW, NECK + 2, TD + 1, 3, KO(O_TOP2)); B(-4, NECK, -TD, 4, NECK + 2, TD, 0); Rc(-TW, NECK + 1, -TD - 1, TW, NECK + 2, TD + 1, KO(O_A1));                                  // gorget
        break; }
    case 12: { // Trader's Vest: embroidered leather over a linen shirt, a coin purse, and the whole
               // shop on the back: a stuffed pack, a rolled carpet, a lantern, potions
        int vb = HIP + 5;
        Rc(-TW, HIP, -TD, TW, NECK, TD, KO(O_A1));
        for (int y = vb; y < NECK; y++) { int hw = 1 + (y - vb) * 3 / (NECK - vb); FR(-hw, y, hw, y + 1, KO(O_TOP)); B(-hw - 1, y, -TD - 1, -hw, y + 1, -TD, KO(O_A3)); B(hw, y, -TD - 1, hw + 1, y + 1, -TD, KO(O_A3)); }     // gold braid
        B(-1, HIP, -TD - 1, 1, vb, -TD, KO(O_A2)); for (int y = HIP + 2; y < vb; y += 2) { V(-2, y, -TD - 1, KO(O_A3)); V(1, y, -TD - 1, KO(O_A3)); }
        for (int s = 0; s < 2; s++) { int x = s ? 3 : -TW; B(x, HIP + 3, -TD - 1, x + 3, HIP + 6, -TD, KO(O_A2)); B(x, HIP + 6, -TD - 1, x + 3, HIP + 7, -TD, KO(O_A3)); }                                         // pockets
        V(4, HIP + 7, -TD - 1, KO(O_TOP3)); V(4, HIP + 8, -TD - 1, KO(O_TOP3)); V(5, HIP + 7, -TD - 1, KO(O_TOP3));
        B(-TW - 1, HIP, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_BOT2)); B(-2, HIP - 1, -TD - 2, 2, HIP + 3, -TD, KO(O_A3)); B(-1, HIP, -TD - 2, 1, HIP + 2, -TD - 1, KO(O_BOT2));
        Ell(TW - 0.5f, HIP - 2.5f, -TD - 1.5f, 2.6f, 3.0f, 2.4f, HIP - 6, KO(O_A4)); B(TW - 2, HIP, -TD - 3, TW + 1, HIP + 1, -TD, KO(O_A3)); V(TW - 1, HIP - 2, -TD - 4, KO(O_A3)); V(TW - 2, HIP - 4, -TD - 4, KO(O_A3));                       // coin purse
        roundBox(-TW - 1, NECK - 2, -TD - 1, TW + 1, NECK, TD + 1, 2, KO(O_A5)); B(-3, NECK - 3, -TD - 2, 2, NECK, -TD, KO(O_A5)); B(-3, NECK - 8, -TD - 2, -1, NECK - 3, -TD, KO(O_A5)); Rc(-3, NECK - 7, -TD - 2, -1, NECK - 6, -TD, KO(O_A3));      // scarf
        B(-5, HIP + 1, TD, 5, HIP + 10, TD + 6, KO(O_B1)); B(-4, HIP, TD, 4, HIP + 11, TD + 6, KO(O_B1)); B(-6, HIP + 8, TD, 6, HIP + 11, TD + 7, KO(O_A2)); B(-4, HIP + 2, TD + 6, 4, HIP + 6, TD + 8, KO(O_A2)); B(-4, HIP + 5, TD + 6, 4, HIP + 7, TD + 9, KO(O_B1)); B(-1, HIP + 4, TD + 8, 1, HIP + 6, TD + 9, KO(O_A3));       // the pack
        for (int s = 0; s < 2; s++) { int x = s ? 3 : -4; B(x, HIP + 6, TD + 6, x + 1, HIP + 11, TD + 8, KO(O_BOT2)); V(x, HIP + 7, TD + 8, KO(O_A3)); }
        for (int x = -8; x < 8; x++) for (int y = -3; y < 3; y++) for (int z = -3; z < 3; z++) { float d = (y + 0.5f) * (y + 0.5f) + (z + 0.5f) * (z + 0.5f); if (d < 7.5f) V(x, HIP + 13 + y, TD + 4 + z, x == -8 || x == 7 ? (d < 2 ? KO(O_A3) : KO(O_B2)) : (x + 8) % 5 == 2 ? KO(O_A3) : (x + 8) % 5 == 0 ? KO(O_A5) : KO(O_B2)); }      // the carpet
        B(-9, HIP + 3, TD + 2, -6, HIP + 7, TD + 5, KO(O_GLOW)); B(-9, HIP + 7, TD + 2, -6, HIP + 8, TD + 5, KO(O_A3)); B(-9, HIP + 2, TD + 2, -6, HIP + 3, TD + 5, KO(O_A3)); B(-8, HIP + 8, TD + 3, -7, HIP + 10, TD + 4, KO(O_A3));                                                      // lantern
        B(5, HIP + 1, TD + 2, 8, HIP + 4, TD + 5, KO(O_GLOW2)); B(6, HIP + 4, TD + 3, 7, HIP + 6, TD + 4, KO(O_TOP3)); B(5, HIP + 5, TD + 1, 8, HIP + 7, TD + 3, KO(O_B3)); V(6, HIP + 7, TD + 2, KO(O_TOP3));                                                                               // potions
        break; }
    case 13: {  // Emberforge Plate (Crimson): black iron split by glowing cracks, a furnace door for a
                // heart, a brass gorget, hanging tassets
        for (int c = 0; c < 6; c++) {                                               // the cracks wander down the plates
            int x = -TW + 1 + c * 2, y = NECK - 2 - (int)(hsh((unsigned)c) % 4), back = c & 1;
            for (int k = 0; k < 7; k++) {
                int z = back ? TD - 1 : -TD;
                if (Gt(x, y, z)) V(x, y, z, k % 3 == 1 ? KO(O_GLOW) : KO(O_A5));
                y--; if (hsh((unsigned)(c * 31 + k)) % 2) x += (hsh((unsigned)(c * 7 + k)) & 1) ? 1 : -1;
            }
        }
        for (int i = 0; i < 5; i++) { V(-TW, HIP + 3 + i * 2, -2 + i % 3, KO(O_A5)); V(TW - 1, HIP + 4 + i * 2, 1 - i % 3, KO(O_A5)); }
        B(-5, NECK - 9, -TD - 1, 5, NECK - 1, -TD, KO(O_TOP3));                      // breastplate, bevelled
        Rc(-5, NECK - 9, -TD - 1, 5, NECK - 8, -TD, KO(O_TOP2)); V(-5, NECK - 2, -TD - 1, 0); V(4, NECK - 2, -TD - 1, 0); V(-5, NECK - 9, -TD - 1, 0); V(4, NECK - 9, -TD - 1, 0);
        B(-3, NECK - 8, -TD - 2, 3, NECK - 2, -TD - 1, KO(O_A1));                    // the furnace: brass frame, fire, bars
        B(-2, NECK - 7, -TD - 2, 2, NECK - 3, -TD - 1, KO(O_GLOW)); B(-1, NECK - 7, -TD - 2, 1, NECK - 5, -TD - 1, KO(O_GLOW2));
        for (int y = NECK - 7; y < NECK - 3; y++) { V(-2, y, -TD - 3, KO(O_TOP2)); V(1, y, -TD - 3, KO(O_TOP2)); }
        Rc(-3, NECK - 8, -TD - 2, 3, NECK - 7, -TD - 1, KO(O_A2)); V(2, NECK - 5, -TD - 3, KO(O_A1));
        AROUND(HIP, HIP + 2, KO(O_A2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1));
        B(-2, HIP, -TD - 2, 2, HIP + 3, -TD, KO(O_A1)); B(-1, HIP + 1, -TD - 3, 1, HIP + 2, -TD - 2, KO(O_GLOW));
        for (int q = 0; q < 4; q++) {                                                // tassets: two at the front, one on each hip
            int x0 = q == 0 ? -TW - 1 : q == 1 ? 1 : q == 2 ? -TW - 2 : TW + 1, x1 = q == 0 ? -1 : q == 1 ? TW + 1 : x0 + 1;
            int z0 = q < 2 ? -TD - 2 : -3, z1 = q < 2 ? -TD - 1 : 3;
            B(x0, HIP - 5, z0, x1, HIP, z1, KO(O_TOP)); Rc(x0, HIP - 5, z0, x1, HIP - 4, z1, KO(O_A1)); Rc(x0, HIP - 2, z0, x1, HIP - 1, z1, KO(O_TOP2));
        }
        roundBox(-TW, NECK - 1, -TD - 1, TW, NECK + 1, TD + 1, 3, KO(O_A2)); Rc(-TW, NECK, -TD - 1, TW, NECK + 1, TD + 1, KO(O_A1));   // gorget
        B(-4, NECK, -TD + 1, 4, NECK + 1, TD - 1, 0);
        break; }
    case 14: {  // Glacier Parka (Frost): quilted down with a fur hem, toggles, big pockets, the hood
                // resting on your shoulders and an ice axe strapped across the back
        shell(-TW - 1, HIP - 5, -TD - 1, TW + 1, NECK - 2, TD + 1, 1, KO(O_TOP));    // puffier than the body
        for (int y = HIP - 5; y < NECK - 2; y++) if ((y - HIP + 60) % 4 == 0) Rc(-TW - 1, y, -TD - 1, TW + 1, y + 1, TD + 1, KO(O_TOP2));      // quilting
        Rc(-TW - 1, NECK - 5, -TD - 1, TW + 1, NECK - 4, TD + 1, KO(O_TOP3));
        shell(-TW - 2, HIP - 7, -TD - 2, TW + 2, HIP - 4, TD + 2, 1, KO(O_A1));       // fur hem
        for (int z = -TD - 2; z < TD + 2; z++) for (int x = -TW - 2; x < TW + 2; x++) if (Gt(x, HIP - 7, z) && (x + z + 40) % 4 == 0) V(x, HIP - 7, z, 0);        // tufts
        B(-1, HIP - 4, -TD - 2, 1, NECK - 2, -TD - 1, KO(O_A5));                      // the placket with its toggles
        for (int i = 0; i < 4; i++) { int y = HIP - 2 + i * 4; B(-2, y, -TD - 3, 2, y + 1, -TD - 2, KO(O_A3)); V(-3, y, -TD - 2, KO(O_A4)); V(2, y, -TD - 2, KO(O_A4)); }
        for (int q = 0; q < 2; q++) {                                                 // pockets with fur flaps
            int x = q ? 2 : -TW;
            B(x, HIP - 1, -TD - 2, x + TW - 2, HIP + 3, -TD - 1, KO(O_TOP2)); B(x, HIP + 3, -TD - 2, x + TW - 2, HIP + 4, -TD - 1, KO(O_A1));
        }
        roundBox(-TW - 1, NECK - 3, -TD - 2, TW + 1, NECK, TD + 2, 1, KO(O_A1));      // the fur ruff, in two rolls
        B(-TW, NECK, -TD - 1, TW, NECK + 1, TD + 1, KO(O_A1)); Rc(-TW - 1, NECK - 2, -TD - 2, TW + 1, NECK - 1, TD + 2, KO(O_A2));
        for (int x = -TW; x < TW; x += 3) { V(x, NECK - 4, -TD - 2, KO(O_A1)); V(x, NECK - 4, TD + 1, KO(O_A1)); }
        B(-1, NECK - 3, -TD - 2, 1, NECK - 1, -TD - 1, KO(O_A2)); B(-1, NECK - 5, -TD - 3, 1, NECK - 3, -TD - 2, KO(O_GLOW));   // an ice crystal pull
        roundBox(-5, NECK - 7, TD + 1, 5, NECK, TD + 4, 1, KO(O_TOP));   // the hood, folded down
        B(-4, NECK - 6, TD + 3, 4, NECK, TD + 5, KO(O_A1)); B(-3, NECK - 5, TD + 3, 3, NECK - 1, TD + 5, 0); B(-3, NECK - 5, TD + 3, 3, NECK - 1, TD + 4, KO(O_TOP2)); B(-2, NECK - 4, TD + 3, 2, NECK - 2, TD + 4, KO(O_A5));
        for (int y = -4; y < 4; y++) for (int x = -4; x < 4; x++) {                   // a coil of climbing rope, an ice screw on it
            float d = hypotf(x + 0.5f, y + 0.5f);
            if (d > 1.9f && d < 4.1f) B(x + 3, HIP + 1 + y, TD + 1, x + 4, HIP + 2 + y, d < 3.2f ? TD + 4 : TD + 3, KO(O_A3));
        }
        B(2, HIP + 3, TD + 2, 4, HIP + 6, TD + 5, KO(O_A5)); B(1, HIP - 4, TD + 2, 2, HIP + 2, TD + 3, KO(O_A2));
        for (int i = 0; i < 6; i++) { int z = TD + 4 + i * 3 / 5; B(-6 + i * 3 / 2, HIP - 3 + i * 3, z, -5 + i * 3 / 2, HIP + i * 3 + (i < 5), z + 1, i & 1 ? KO(O_A5) : KO(O_A4)); }      // the ice axe
        B(0, HIP + 13, TD + 6, 9, HIP + 15, TD + 7, KO(O_A2)); B(7, HIP + 11, TD + 6, 9, HIP + 13, TD + 7, KO(O_A2)); B(8, HIP + 9, TD + 6, 9, HIP + 11, TD + 7, KO(O_GLOW)); B(-2, HIP + 12, TD + 6, 0, HIP + 16, TD + 7, KO(O_GLOW));
        break; }
    case 15: {  // Mycelium Mantle (Fungal): a bark tunic wound with glowing threads, a skirt of leaves,
                // a leafy collar and mushrooms budding off the belt
        for (int y = HIP; y < NECK; y++) for (int z = -TD; z < TD; z++) for (int x = -TW; x < TW; x++) {
            if (Gt(x, y, z) != KO(O_TOP)) continue;
            unsigned h = hsh((unsigned)((x + 9) / 3 * 71 + (z + 9) / 3 * 37));                        // long strips of bark
            V(x, y, z, h % 3 == 0 ? KO(O_TOP2) : KO(O_TOP));
        }
        for (int q = 0; q < 2; q++) for (int k = 0; k < 4; k++) {                     // mycelium threads winding up it, brightest at the ends
            int y = HIP + 3 + k * 3 + q, c = k == 3 ? KO(q ? O_GLOW2 : O_GLOW) : KO(O_A5), x0 = q ? -TW + 1 + k : TW - 4 - k;
            B(x0, y, -TD, x0 + 3, y + 1, -TD + 1, c); V(q ? x0 + 2 : x0, y + 1, -TD, c); V(q ? x0 + 3 : x0 - 1, y + 2, -TD, KO(q ? O_GLOW2 : O_GLOW));
            B(q ? -TW : TW - 1, y, -TD + 1 + k, q ? -TW + 1 : TW, y + 1, -TD + 4 + k, c);
        }
        for (int l = 0; l < 10; l++) {                                                // the skirt: pointed leaves, long and short
            float a = l * 0.6283f + 0.31f, cs = cosf(a), sn = sinf(a), k = 1.0f / fmaxf(fabsf(cs) / (TW + 0.6f), fabsf(sn) / (TD + 0.6f));
            int cx = (int)floorf(cs * k), cz = (int)floorf(sn * k), len = l & 1 ? 8 : 6;
            bool side = fabsf(cs) / (TW + 0.6f) > fabsf(sn) / (TD + 0.6f);
            for (int j = 0; j < len; j++) {
                int w = j < len - 2 ? 1 : 0, c = l & 1 ? KO(O_TOP2) : KO(O_TOP3);
                for (int e = -w; e <= w; e++) V(side ? cx : cx + e, HIP - j, side ? cz + e : cz, c);
            }
        }
        AROUND(HIP, HIP + 2, KO(O_BOT2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_SLV));
        B(-1, HIP, -TD - 3, 1, HIP + 2, -TD - 1, KO(O_A3)); Ell(0, HIP + 2, -TD - 2, 3.0f, 2.4f, 2.4f, HIP + 2, KO(O_A1)); V(-1, HIP + 4, -TD - 3, KO(O_A3)); V(1, HIP + 3, -TD - 4, KO(O_A3));   // the buckle
        B(-5, HIP + 1, -TD - 2, -4, HIP + 3, -TD - 1, KO(O_A3)); B(-6, HIP + 3, -TD - 3, -3, HIP + 4, -TD - 1, KO(O_GLOW2));      // a small glowing one beside it
        for (int l = 0; l < 6; l++) {                                                 // collar of leaves standing out over the shoulders
            float a = l * 1.0472f + 0.52f;
            for (int j = 0; j < 3; j++) {
                float r = 4.4f + j * 1.4f;
                int x = (int)floorf(cosf(a) * r * 1.25f), z = (int)floorf(sinf(a) * r), y = NECK - 1 - (j > 1 ? 1 : 0);
                B(x, y, z, x + 2, y + 1, z + 2, j == 2 ? KO(O_TOP3) : KO(O_A5));
            }
        }
        FP(-2, NECK - 4, 2, NECK - 3, KO(O_A5)); FP(-1, NECK - 5, 1, NECK - 3, KO(O_GLOW));                               // brooch: a spore
        break; }
    case 16: {  // Star Voyager Suit (Celestial): a white pressure suit, a gold-and-steel collar ring,
                // a chest console with hoses, a harness and a jetpack
        for (int y = HIP + 3; y < NECK - 1; y += 4) Rc(-TW, y, -TD, TW, y + 1, TD, KO(O_TOP2));                          // folds
        Rc(-TW, HIP, -1, -TW + 1, NECK, 1, KO(O_BOT2)); Rc(TW - 1, HIP, -1, TW, NECK, 1, KO(O_BOT2));                      // side zips
        FR(-5, HIP + 2, -4, NECK, KO(O_A1)); FR(4, HIP + 2, 5, NECK, KO(O_A1)); BK(-5, HIP + 2, -3, NECK, KO(O_A1)); BK(3, HIP + 2, 5, NECK, KO(O_A1));   // harness
        Rc(-5, NECK - 1, -TD, -3, NECK, TD, KO(O_A1)); Rc(3, NECK - 1, -TD, 5, NECK, TD, KO(O_A1));
        FP(-5, NECK - 4, -3, NECK - 3, KO(O_A3)); FP(3, NECK - 4, 5, NECK - 3, KO(O_A3));
        B(-3, HIP + 4, -TD - 2, 3, NECK - 3, -TD, KO(O_A4));                         // the console: a star chart on its screen, lights, a dial
        Rc(-3, HIP + 4, -TD - 2, 3, HIP + 5, -TD, KO(O_BOT2)); Rc(-3, NECK - 4, -TD - 2, 3, NECK - 3, -TD, KO(O_TOP2));
        B(-2, NECK - 7, -TD - 3, 2, NECK - 4, -TD - 2, KO(O_BOOT2)); V(-2, NECK - 5, -TD - 3, KO(O_GLOW)); V(-1, NECK - 6, -TD - 3, KO(O_GLOW)); V(0, NECK - 5, -TD - 3, KO(O_GLOW2)); V(1, NECK - 7, -TD - 3, KO(O_GLOW));
        V(-2, HIP + 5, -TD - 3, KO(O_A5)); V(0, HIP + 5, -TD - 3, KO(O_A3)); V(1, HIP + 5, -TD - 3, KO(O_GLOW));
        for (int q = 0; q < 2; q++) {                                                 // hoses from the console round to the pack
            int sx = q ? 1 : -1;
            B(sx > 0 ? 3 : -TW - 1, HIP + 4, -TD - 1, sx > 0 ? TW + 1 : -3, HIP + 5, -TD, KO(O_BOT2)); B(sx > 0 ? TW : -TW - 1, HIP + 4, -TD - 1, sx > 0 ? TW + 1 : -TW, HIP + 5, TD + 1, KO(O_BOT2));
            V(sx > 0 ? 4 : -5, HIP + 4, -TD - 1, KO(O_A4)); V(sx > 0 ? TW : -TW - 1, HIP + 4, 0, KO(O_A4));
        }
        AROUND(HIP, HIP + 2, KO(O_A2)); Rc(-TW - 1, HIP + 1, -TD - 1, TW + 1, HIP + 2, TD + 1, KO(O_A1)); FP(-2, HIP, 2, HIP + 2, KO(O_A3)); V(-1, HIP, -TD - 1, KO(O_GLOW2)); V(0, HIP, -TD - 1, KO(O_GLOW2));
        for (int z = -TD - 2; z < TD + 2; z++) for (int x = -TW; x < TW; x++) {        // the helmet's collar ring
            float dx = (x + 0.5f) / (TW + 0.2f), dz = (z + 0.5f) / (TD + 1.6f), d = dx * dx + dz * dz;
            if (d > 1.0f || d < 0.42f) continue;
            V(x, NECK - 1, z, KO(O_A4)); V(x, NECK, z, KO(O_A3));
        }
        for (int i = 0; i < 8; i++) { float a = i * 0.7854f; V((int)floorf(cosf(a) * (TW - 0.4f)), NECK, (int)floorf(sinf(a) * (TD + 1.0f)), i & 1 ? KO(O_GLOW) : KO(O_A2)); }
        // the jetpack: two tanks with nose cones and glowing nozzles, a spine, fins, a blinking aerial
        B(-2, HIP + 2, TD, 2, NECK - 1, TD + 3, KO(O_BOT2)); B(-1, HIP + 4, TD + 3, 1, NECK - 3, TD + 4, KO(O_A2)); B(-1, NECK - 6, TD + 4, 1, NECK - 4, TD + 5, KO(O_GLOW));
        for (int q = 0; q < 2; q++) {
            int x0 = q ? 1 : -6, x1 = x0 + 5, z0 = TD + 1, z1 = TD + 6;
            for (int k = 0; k < 2; k++) B(x0 + k, HIP + 1, z0 + 1 - k, x1 - k, NECK, z1 - 1 + k, KO(O_TOP));                       // round tanks, two gold bands, the outer side in shade
            B(q ? x1 - 1 : x0, HIP + 1, z0 + 1, q ? x1 : x0 + 1, NECK, z1 - 1, KO(O_TOP2));
            for (int y = HIP + 3; y < NECK - 1; y += NECK - 5 - HIP) for (int k = 0; k < 2; k++) Rc(x0 + k, y, z0 + 1 - k, x1 - k, y + 1, z1 - 1 + k, KO(O_A3));
            B(x0 + 1, NECK, z0 + 1, x1 - 1, NECK + 1, z1 - 1, KO(O_A1)); B(x0 + 2, NECK + 1, z0 + 2, x1 - 2, NECK + 3, z1 - 2, KO(O_A1));      // nose cone
            B(x0 + 1, HIP, z0 + 1, x1 - 1, HIP + 1, z1 - 1, KO(O_BOT2)); for (int k = 0; k < 2; k++) B(x0 + k, HIP - 2, z0 + 1 - k, x1 - k, HIP, z1 - 1 + k, KO(O_A4));
            B(x0 + 1, HIP - 4, z0 + 1, x1 - 1, HIP - 2, z1 - 1, KO(O_GLOW)); B(x0 + 2, HIP - 6, z0 + 2, x1 - 2, HIP - 4, z1 - 2, KO(O_GLOW2));
            int fx = q ? TW : -TW - 1;
            for (int k = 0; k < 5; k++) B(fx, HIP + k - 1, TD + 2, fx + 1, HIP + k, TD + 7 - k, k == 0 ? KO(O_A2) : KO(O_A1));      // fins
        }
        B(1, NECK - 1, TD + 5, 2, NECK + 5, TD + 6, KO(O_A4)); V(1, NECK + 5, TD + 5, KO(O_A5));
        break; }
    }
}

// one arm (side 0 = left, 1 = right): sleeve, cuff, hand, and the outfit's shoulder pieces
static void buildArm(int s) {
    int x0 = s ? TW : -TW - 4, x1 = x0 + 4, xo = s ? x1 : x0 - 1;    // xo: the outside column for pads
    int top = NECK - 1, hand0 = HIP - 1, hand1 = HIP + 3;
    B(x0, hand1, -2, x1, top, 2, KO(O_SLV));
    B(x0, hand0, -2, x1, hand1, 2, K_HAND);
    Rc(x0, hand0, -2, x1, hand0 + 1, 2, K_HAND2);
    V(s ? x0 : x1 - 1, hand1 - 1, -3, K_HAND);                                      // thumb
    if (CH == CH_YUKI) { B(x0 - 1 + s, hand0 - 1, -3, x1 + s, hand1, 3, K_HAND); Rc(x0 - 1 + s, hand0 - 1, -3, x1 + s, hand0, 3, K_HAND2); }
    switch (OUT) {
    case 0:   // rolled sleeves over a checked cuff, a leather work glove
        Rc(x0, hand1, -2, x1, HIP + 6, 2, CH == CH_YUKI ? K_HAIR : K_SKIN); B(x0 - (s ? 0 : 1), HIP + 6, -3, x1 + s, HIP + 8, 3, KO(O_TOP3)); Rc(x0 - 1, HIP + 6, -3, x1 + 1, HIP + 7, 3, KO(O_TOP2));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_B3)); B(x0 - (s ? 0 : 1), hand1 - 1, -3, x1 + s, hand1 + 1, 3, KO(O_A3)); V(s ? x0 : x1 - 1, hand1 - 1, -3, KO(O_B3));
        break;
    case 1:   // laced leather bracer, an archer's guard on the left
        for (int y = hand1; y < HIP + 7; y++) Rc(x0, y, -2, x1, y + 1, 2, KO(O_A3));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 1, 3, KO(O_BOOT2)); B(x0 - (s ? 0 : 1), HIP + 6, -3, x1 + s, HIP + 8, 3, KO(O_TOP3));
        for (int y = hand1 + 1; y < HIP + 6; y += 2) { V(xo, y, -1, KO(O_A4)); V(xo, y, 0, KO(O_A4)); }
        break;
    case 2:   // glossy sleeves, a light strip, a fat cuff and rubber gloves
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 3, 3, KO(O_TOP)); Rc(x0 - 1, hand1 + 2, -3, x1 + 1, hand1 + 3, 3, KO(O_TOP2)); Rc(x0, HIP + 7, -2, x1, HIP + 8, 2, KO(O_A4));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOOT)); V(s ? x0 : x1 - 1, hand1 - 1, -3, KO(O_BOOT));
        break;
    case 3:   // a pauldron of standing crystal, a silver-edged bracer
        B(x0 - 1, top - 4, -3, x1 + 1, top + 1, 3, KO(O_A1)); Rc(x0 - 1, top - 4, -3, x1 + 1, top - 3, 3, KO(O_B1));
        for (int k = 0; k < 4; k++) { static const signed char H[4] = { 5, 3, 4, 2 }; int z = -3 + (k & 1) * 3, x = s ? x1 - 1 - (k > 1 ? 2 : 0) : x0 - 1 + (k > 1 ? 2 : 0); B(x, top + 1, z, x + 2, top + H[k], z + 2, k & 1 ? KO(O_A2) : KO(O_A1)); B(s ? x + 1 : x, top + H[k], z, s ? x + 2 : x + 1, top + H[k] + 2, z + 1, KO(O_A3)); }
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 4, 3, KO(O_A1)); Rc(x0 - 1, hand1 + 3, -3, x1 + 1, hand1 + 4, 3, KO(O_B1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_B1)); B(s ? x1 + 1 : x0 - 2, hand1 + 1, -1, s ? x1 + 2 : x0 - 1, hand1 + 3, 1, KO(O_GLOW));
        B(x0, hand0, -2, x1, hand1, 2, KO(O_A2));
        break;
    case 4:   // three laced shoulder plates, wrapped forearms with a steel guard, dark gloves
        for (int k = 0; k < 3; k++) { int g = 2 - k; B(x0 - (s ? 0 : g), top - 1 - k * 2, -3, x1 + (s ? g : 0), top + 1 - k * 2, 3, KO(O_TOP2)); Rc(x0 - 3, top - 1 - k * 2, -3, x1 + 3, top - k * 2, 3, KO(O_A1)); }
        for (int y = hand1; y < HIP + 7; y++) Rc(x0, y, -2, x1, y + 1, 2, (y & 1) ? KO(O_A3) : KO(O_TOP3));
        B(s ? x1 : x0 - 1, hand1, -2, s ? x1 + 1 : x0, HIP + 7, 2, KO(O_A4)); B(x0, hand1 + 1, -3, x1, HIP + 6, -2, KO(O_A4)); Rc(x0, hand1 + 3, -3, x1, hand1 + 4, -2, KO(O_A1));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOT2));
        break;
    case 5:   // scaled sleeves, a horned shoulder, a gold bracer, claws
        for (int k = 0; k < 2; k++) { B(x0 - (s ? 0 : 1), top - 2 - k * 3, -3, x1 + s, top + 1 - k * 3, 3, KO(O_TOP)); Rc(x0 - 1, top - 2 - k * 3, -3, x1 + 1, top - 1 - k * 3, 3, KO(O_TOP3)); }
        B(s ? x1 - 1 : x0 - 1, top + 1, -2, s ? x1 + 1 : x0 + 1, top + 3, 1, KO(O_A3)); B(s ? x1 : x0 - 1, top + 3, -1, s ? x1 + 1 : x0, top + 5, 1, KO(O_A3)); V(s ? x1 : x0 - 1, top + 5, 0, KO(O_A3));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 4, 3, KO(O_A1)); Rc(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 3, 3, KO(O_A2)); B(s ? x1 + 1 : x0 - 2, hand1 + 1, -1, s ? x1 + 2 : x0 - 1, hand1 + 3, 1, KO(O_GLOW));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2));
        for (int z = -2; z < 2; z += 1) if (z != 0) B(s ? x1 - 1 : x0, hand0 - 1, z, s ? x1 : x0 + 1, hand0 + 1, z + 1, KO(O_A3));
        break;
    case 6:   // chequered shoulders, a stripe of light down the arm, driving gloves
        for (int y = top - 4; y < top; y++) for (int z = -2; z < 2; z++) V(s ? x1 - 1 : x0, y, z, (((y - top + 8) / 2 + (z + 2) / 2) & 1) ? KO(O_TOP3) : KO(O_BOOT));
        B(s ? x1 : x0 - 1, hand1 + 3, -1, s ? x1 + 1 : x0, top - 4, 1, KO(O_A3));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 2, 3, KO(O_TOP3)); Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOOT)); Rc(x0, hand0 + 1, -2, x1, hand0 + 2, 2, KO(O_A1));
        break;
    case 7:   // white cuff, diamond cufflink, gold rings; an epaulette
        Rc(x0, hand1, -2, x1, hand1 + 1, 2, KO(O_A1)); B(x0 - (s ? 0 : 1), hand1 + 1, -3, x1 + s, hand1 + 3, 3, KO(O_B1)); B(s ? x1 + 1 : x0 - 2, hand1 + 1, -1, s ? x1 + 2 : x0 - 1, hand1 + 3, 1, KO(O_GLOW));
        B(x0 - (s ? 0 : 1), top - 1, -3, x1 + s, top + 1, 3, KO(O_B1)); for (int z = -3; z < 3; z += 2) B(s ? x1 : x0 - 1, top - 3, z, s ? x1 + 1 : x0, top - 1, z + 1, KO(O_TOP3));
        Rc(x0, hand0 + 1, -2, x1, hand0 + 2, -1, KO(O_TOP3));
        break;
    case 8:   // wide bell sleeves edged in gold, ermine cuffs, a jewelled ring
        B(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 6, 3, KO(O_TOP)); B(x0 - 1, hand1, -4, x1 + 1, hand1 + 3, 4, KO(O_TOP)); Rc(x0 - 1, hand1 + 2, -4, x1 + 1, hand1 + 3, 4, KO(O_A1)); Rc(x0 - 1, hand1, -4, x1 + 1, hand1 + 2, 4, KO(O_A3)); for (int z = -4; z < 4; z += 3) V(s ? x1 : x0 - 1, hand1 + ((z + 4) & 1), z, KO(O_A4));
        B(x0 - (s ? 0 : 1), top - 3, -3, x1 + s, top, 3, KO(O_A3)); V(s ? x1 : x0 - 1, top - 2, -2, KO(O_A4)); V(s ? x1 : x0 - 1, top - 1, 1, KO(O_A4)); V(x0 + 1, hand0 + 1, -3, KO(O_B1));
        break;
    case 9:   // cloaked shoulder edged in gold with a star on it, a cuff of light
        B(x0 - (s ? 0 : 2), top - 4, -3, x1 + (s ? 2 : 0), top + 1, 3, KO(O_A3)); Rc(x0 - 2, top - 4, -3, x1 + 2, top - 3, 3, KO(O_A1));
        for (int d = -2; d < 3; d++) { V(s ? x1 + 2 : x0 - 3, top - 1 + d, -1, KO(O_GLOW)); V(s ? x1 + 2 : x0 - 3, top - 1, -1 + d, KO(O_GLOW)); }
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 3, 3, KO(O_A3)); Rc(x0 - 1, hand1 + 2, -3, x1 + 1, hand1 + 3, 3, KO(O_A1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_GLOW2));
        break;
    case 10:  // gold running down the sleeve, ribbed cuff, an iced watch, rings
        for (int z = -2; z < 2; z++) { int len = 2 + (int)(hsh((unsigned)(z * 7 + s * 3 + 40)) % 5); B(s ? x1 : x0 - 1, top - len, z, s ? x1 + 1 : x0, top, z + 1, KO(O_A1)); V(s ? x1 : x0 - 1, top - len, z, KO(O_A4)); }
        B(x0 - (s ? 0 : 1), top - 1, -3, x1 + s, top + 1, 3, KO(O_A1));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 2, 3, KO(O_TOP2));
        if (!s) { B(x0 - 1, hand1 - 1, -3, x1, hand1 + 1, 3, KO(O_A1)); B(x0 - 2, hand1 - 2, -2, x0 - 1, hand1 + 2, 2, KO(O_A4)); B(x0 - 3, hand1 - 1, -1, x0 - 2, hand1 + 1, 1, KO(O_GLOW)); }
        Rc(x0, hand0 + 1, -2, x1, hand0 + 2, -1, KO(O_A4));
        break;
    case 11:  // three-tier pauldron, gold-edged, a gem on top; fluted gauntlets
        for (int k = 0; k < 3; k++) { int g = k == 1 ? 2 : 1; B(x0 - (s ? 0 : g), top - 1 - k * 2, -4 + (k == 2), x1 + (s ? g : 0), top + 1 - k * 2, 4 - (k == 2), KO(k == 0 ? O_TOP3 : O_TOP)); Rc(x0 - 2, top - 1 - k * 2, -4, x1 + 2, top - k * 2, 4, KO(O_A1)); }
        B(s ? x1 - 1 : x0 - 1, top + 1, -1, s ? x1 + 1 : x0 + 1, top + 2, 1, KO(O_A1)); B(s ? x1 : x0 - 1, top + 2, -1, s ? x1 + 1 : x0, top + 4, 1, KO(s ? O_A3 : O_A4));
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 5, 3, KO(O_TOP3)); Rc(x0 - 1, hand1 + 4, -3, x1 + 1, hand1 + 5, 3, KO(O_A1)); Rc(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 2, 3, KO(O_TOP2));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2)); Rc(x0, hand0 + 2, -2, x1, hand0 + 3, 2, KO(O_A1));
        break;
    case 12:  // linen rolled over a braided band, bangles, the vest's shoulder
        Rc(x0, hand1, -2, x1, HIP + 5, 2, CH == CH_YUKI ? K_HAIR : K_SKIN);
        B(x0 - (s ? 0 : 1), HIP + 5, -3, x1 + s, HIP + 8, 3, KO(O_TOP)); Rc(x0 - 1, HIP + 5, -3, x1 + 1, HIP + 6, 3, KO(O_TOP2));
        B(x0 - (s ? 0 : 1), hand1, -3, x1 + s, hand1 + 1, 3, KO(O_A3)); Rc(x0, hand1 + 2, -2, x1, hand1 + 3, 2, KO(O_A5));
        B(x0 - (s ? 0 : 1), top - 2, -3, x1 + s, top + 1, 3, KO(O_A1)); Rc(x0 - 1, top - 2, -3, x1 + 1, top - 1, 3, KO(O_A3));
        break;
    case 13:  // layered pauldron with a lava seam and two spikes, iron gauntlet with hot knuckles
        B(x0 - 1, top - 5, -4, x1 + 1, top - 2, 4, KO(O_TOP2)); Rc(x0 - 1, top - 5, -4, x1 + 1, top - 4, 4, KO(O_A2));
        B(x0 - 1, top - 2, -3, x1 + 1, top - 1, 3, KO(O_GLOW));
        B(x0 - 1, top - 1, -4, x1 + 1, top + 2, 4, KO(O_TOP)); Rc(x0 - 1, top - 1, -4, x1 + 1, top, 4, KO(O_A1)); Rc(x0 - 1, top + 1, -4, x1 + 1, top + 2, 4, KO(O_TOP3));
        for (int z = -4; z < 4; z += 7) { V(x0 - 1, top + 1, z, 0); V(x1, top + 1, z, 0); }
        for (int k = 0; k < 2; k++) { int z = k ? 1 : -3; B(s ? x1 - 1 : x0 - 1, top + 2, z, s ? x1 + 1 : x0 + 1, top + 3, z + 2, KO(O_TOP2)); V(s ? x1 : x0 - 1, top + 3, z, KO(O_A1)); V(s ? x1 : x0 - 1, top + 4, z, KO(O_A1)); }
        Rc(x0, hand1 + 5, -2, x1, hand1 + 6, 2, KO(O_A5));
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 4, 3, KO(O_TOP)); Rc(x0 - 1, hand1 + 3, -3, x1 + 1, hand1 + 4, 3, KO(O_A1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_TOP2));
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_TOP2)); V(s ? x1 - 1 : x0, hand0 + 2, -2, KO(O_A5)); V(s ? x1 - 1 : x0, hand0 + 2, 1, KO(O_A5));
        break;
    case 14:  // puffed sleeve in three rolls, a fur cuff, thick mittens
        B(x0 - 1, hand1 + 2, -3, x1 + 1, top + 1, 3, KO(O_TOP));
        for (int y = hand1 + 2; y < top + 1; y++) { int k = (y - hand1) % 4; if (k == 1) Rc(x0 - 1, y, -3, x1 + 1, y + 1, 3, KO(O_TOP2)); }
        for (int z = -3; z < 3; z += 5) { V(x0 - 1, top, z, 0); V(x1, top, z, 0); }
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 2, 3, KO(O_A1)); Rc(x0 - 1, hand1, -3, x1 + 1, hand1 + 1, 3, KO(O_A2));
        B(x0, hand0, -3, x1, hand1, 2, KO(O_A3)); Rc(x0, hand0 + 2, -3, x1, hand0 + 3, 2, KO(O_A5)); V(s ? x0 : x1 - 1, hand1 - 1, -4, KO(O_A3));
        break;
    case 15:  // a mushroom cap for a shoulder (big on the right, a cluster on the left), wrapped wrists
        if (s) {
            B(x0 + 1, top - 2, -1, x1, top + 2, 1, KO(O_A3));
            B(x0 - 1, top, -4, x1 + 1, top + 1, 4, KO(O_A4)); B(x0 - 2, top + 1, -4, x1 + 2, top + 2, 4, KO(O_A2)); B(x0 - 1, top + 1, -5, x1 + 1, top + 2, 5, KO(O_A2));
            B(x0 - 2, top + 2, -3, x1 + 2, top + 3, 3, KO(O_A1)); B(x0 - 1, top + 2, -4, x1 + 1, top + 4, 4, KO(O_A1)); B(x0, top + 4, -2, x1, top + 5, 2, KO(O_A1));
            B(x1 - 2, top + 2, -5, x1, top + 4, -4, KO(O_A3)); B(x1 + 1, top + 2, 0, x1 + 2, top + 4, 2, KO(O_A3)); V(x1 + 1, top + 3, -2, KO(O_GLOW)); B(x0, top + 4, -1, x0 + 2, top + 5, 1, KO(O_A3)); V(x0, top + 2, -4, KO(O_GLOW));
        } else {
            B(x0 - 1, top - 3, -3, x1, top + 1, 3, KO(O_TOP2)); Rc(x0 - 1, top, -3, x1, top + 1, 3, KO(O_TOP3));                // moss
            static const signed char M[3][4] = { { 0, 3, -2, O_GLOW2 }, { 2, 2, 1, O_A1 }, { -1, 1, 1, O_GLOW } };
            for (int k = 0; k < 3; k++) { int x = x0 + M[k][0], z = M[k][2], h = M[k][1]; B(x, top + 1, z, x + 1, top + 1 + h, z + 1, KO(O_A3)); B(x - 1, top + 1 + h, z - 1, x + 2, top + 2 + h, z + 2, KO(M[k][3])); V(x, top + 2 + h, z, KO(M[k][3])); }
        }
        for (int y = hand1; y < HIP + 7; y++) if (y & 1) Rc(x0, y, -2, x1, y + 1, 2, KO(O_SLV2)); else Rc(x0, y, -2, x1, y + 1, 2, KO(O_A4));
        for (int k = 0; k < 3; k++) { int z = -2 + k * 2 - (k == 2); B(s ? x1 : x0 - 1, HIP + 5 - k % 2, z, s ? x1 + 1 : x0, HIP + 8, z + 1, KO(O_TOP3)); }       // leaves at the elbow
        V(s ? x1 - 1 : x0, HIP + 5, 0, KO(O_GLOW));
        break;
    case 16:  // violet joint rings, a gold band, a wrist console, heavy gloves
        for (int y = top - 4; y < top + 1; y++) Rc(x0, y, -2, x1, y + 1, 2, KO(O_BOT2));
        B(x0 - (s ? 0 : 1), top - 3, -3, x1 + s, top + 1, 3, KO(O_TOP)); Rc(x0 - 1, top - 3, -3, x1 + 1, top - 2, 3, KO(O_A3)); V(xo, top - 1, 0, KO(O_GLOW2)); V(xo, top - 1, -1, KO(O_GLOW2));
        Rc(x0, HIP + 5, -2, x1, HIP + 6, 2, KO(O_A1)); Rc(x0, HIP + 7, -2, x1, HIP + 8, 2, KO(O_A1));
        B(x0 - 1, hand1, -3, x1 + 1, hand1 + 2, 3, KO(O_A4)); Rc(x0 - 1, hand1 + 1, -3, x1 + 1, hand1 + 2, 3, KO(O_A3));
        if (!s) { B(x0 - 2, hand1 + 1, -2, x0 - 1, hand1 + 5, 2, KO(O_A4)); B(x0 - 3, hand1 + 2, -1, x0 - 2, hand1 + 4, 1, KO(O_GLOW)); V(x0 - 2, hand1 + 4, 1, KO(O_A5)); }
        Rc(x0, hand0, -2, x1, hand1, 2, KO(O_BOOT)); Rc(x0, hand0, -2, x1, hand0 + 1, 2, KO(O_BOOT2));
        break;
    }
}

static void buildLeg(int s) {
    int x0 = s ? 0 : -LW, x1 = s ? LW : 0, xo = s ? x1 - 1 : x0, xin = s ? x0 : x1 - 1;
    B(x0, 0, -3, x1, HIP + 1, 3, KO(O_BOT));
    Rc(xin, 4, -3, xin + 1, HIP, 3, KO(O_BOT2));
    // boots with a toe and a sole
    int bh = 5;
    if (OUT == 1 || OUT == 2 || OUT == 3 || OUT == 12) bh = 7;
    if (OUT == 6 || OUT == 4 || OUT == 10) bh = 4;
    if (OUT >= 13) bh = OUT == 15 ? 6 : 7;
    B(x0, 0, -4, x1, bh, 3, KO(O_BOOT)); Rc(x0, 0, -4, x1, 1, 3, KO(O_BOOT2));
    if (CH == CH_YUKI) { B(x0 - (s ? 0 : 1), bh, -4, x1 + s, bh + 2, 4, K_HAIR); for (int z = -4; z < 4; z += 3) V(s ? x1 : x0 - 1, bh - 1, z, K_HAIR2); }   // fur cuffs
    switch (OUT) {
    case 0:   // stitched seam, leather knee pads, turned-up cuffs, laced boots with steel toes
        B(x0, 6, -4, x1, 9, -3, KO(O_A3)); V(x0 + 1, 8, -5, KO(O_A1)); V(x1 - 2, 8, -5, KO(O_A1)); Rc(x0, 7, 2, x1, 8, 3, KO(O_A3));
        B(x0, bh, -4, x1, bh + 1, 4, KO(O_A2)); Rc(xo, bh + 1, -1, xo + 1, HIP - 1, 0, KO(O_A2));
        Rc(x0, 0, -4, x1, 2, -3, KO(O_B1)); B(x0, 0, -5, x1, 2, -4, KO(O_B1)); for (int y = 2; y < bh; y += 2) { V(x0 + 1, y, -4, KO(O_A4)); V(x1 - 2, y, -4, KO(O_A4)); V(x0 + 2, y + 1, -4, KO(O_A4)); }
        break;
    case 1:   // tall boots with a folded top and crossed straps, a hunting knife
        B(x0 - (s ? 0 : 1), bh - 1, -4, x1 + s, bh + 1, 4, KO(O_A3)); Rc(x0 - 1, bh - 1, -4, x1 + 1, bh, 4, KO(O_BOOT2));
        for (int y = 2; y < bh - 1; y += 2) Rc(x0, y, -4, x1, y + 1, 3, KO(O_BOOT2));
        V(x0 + 2, 2, -4, KO(O_A1)); V(x0 + 2, 4, -4, KO(O_A1));
        if (s) { B(x1, 3, -1, x1 + 1, bh + 1, 1, KO(O_BOOT2)); B(x1, bh + 1, -1, x1 + 1, bh + 2, 1, KO(O_A1)); B(x1, bh + 2, -1, x1 + 1, bh + 4, 0, KO(O_B2)); }
        break;
    case 2:   // shiny wellingtons with a light rim and a tread
        B(x0 - (s ? 0 : 1), bh - 1, -4, x1 + s, bh, 4, KO(O_BOOT2)); Rc(x0, bh - 2, -4, x1, bh - 1, 3, KO(O_A4)); B(x0, 0, -5, x1, 3, -4, KO(O_BOOT)); Rc(x0, 0, -5, x1, 1, 3, KO(O_BOOT2)); V(x0 + 1, 2, -5, KO(O_A4));
        break;
    case 3:   // crystal knee shards, silver bands, faceted toes
        B(x0, 6, -4, x1, 10, -3, KO(O_A1)); B(x0 + 1, 7, -5, x1 - 1, 10, -4, KO(O_A3)); V(x0 + 2, 10, -5, KO(O_A3)); V(x0 + 2, 11, -5, KO(O_GLOW));
        B(x0, 0, -5, x1, 3, -4, KO(O_A1)); Rc(x0, 0, -5, x1, 1, 3, KO(O_B1)); Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_B1)); B(s ? x1 : x0 - 1, 3, -1, s ? x1 + 1 : x0, 8, 1, KO(O_A2));
        break;
    case 4:   // shin wraps under a steel guard, a kunai at the thigh, split-toe tabi
        for (int y = bh; y < bh + 5; y++) Rc(x0, y, -3, x1, y + 1, 3, (y & 1) ? KO(O_A3) : KO(O_TOP3));
        B(x0 + 1, bh, -4, x1 - 1, bh + 5, -3, KO(O_A4)); V(x0 + 2, bh + 5, -4, KO(O_A4)); Rc(x0, bh + 1, -4, x1, bh + 2, -3, KO(O_A1));
        Rc(xin + (s ? 1 : -1) * 2, 0, -4, xin + (s ? 1 : -1) * 2 + 1, 2, -3, KO(O_BOOT2));
        if (s) { B(x1, 5, -1, x1 + 1, 8, 0, KO(O_A4)); B(x1, 8, -2, x1 + 1, 9, 1, KO(O_A2)); B(x1, 9, -1, x1 + 1, 11, 0, KO(O_A1)); }
        break;
    case 5:   // scale guards over the knee, gold greaves, three claws
        B(x0, bh, -4, x1, bh + 3, -3, KO(O_TOP)); B(x0, bh + 3, -5, x1, bh + 5, -3, KO(O_TOP3)); B(x0 + 2, bh + 5, -5, x0 + 3, bh + 6, -4, KO(O_A3));
        Rc(x0, 2, -4, x1, 3, 3, KO(O_BOOT2)); for (int k = 0; k < 3; k++) { int x = x0 + k * 2 - (k == 2 && LW < 5); B(x, 0, -6, x + 1, 1, -4, KO(O_A3)); B(x, 1, -5, x + 1, 2, -4, KO(O_A3)); }
        B(s ? x1 : x0 - 1, 1, 0, s ? x1 + 1 : x0, 4, 2, KO(O_A3));
        break;
    case 6:   // flame stripe, white sneakers with a light sole and little gold wings
        for (int k = 0; k < 6; k++) Rc(xo, bh + k, -2 + k / 3, xo + 1, bh + k + 1, 2 - k / 2, KO(O_A1));
        Rc(xo, bh, -1, xo + 1, bh + 3, 0, KO(O_A3));
        B(x0, 0, -5, x1, 2, 3, KO(O_BOOT2)); Rc(x0, 0, -5, x1, 1, 3, KO(O_GLOW)); B(x0, 2, -5, x1, 3, -3, KO(O_TOP3)); Rc(x0, 3, -4, x1, 4, -3, KO(O_A1)); Rc(x0, 2, -4, x1, 4, 3, KO(O_TOP3)); Rc(x0 + 1, 3, -4, x1 - 1, 4, -1, KO(O_A1));
        for (int k = 0; k < 4; k++) B(s ? x1 : x0 - 1, 2 + k, k - 1, s ? x1 + 1 : x0, 3 + k, 3 + k - (k == 3), k & 1 ? KO(O_B1) : KO(O_TOP3));
        break;
    case 7:   // pressed crease, satin stripe, gold-tipped patent shoes with spats
        Rc(x0 + 2, bh, -3, x0 + 3, HIP, -2, KO(O_TOP3)); Rc(xo, bh, -1, xo + 1, HIP, 1, KO(O_B1));
        Rc(x0, 3, -4, x1, bh, 3, KO(O_A1)); V(xo, 4, -1, KO(O_TOP3)); V(xo, 3, 1, KO(O_TOP3)); B(x0 + 1, 0, -5, x1 - 1, 2, -4, KO(O_TOP3)); V(x0 + 1, 2, -4, KO(O_GLOW));
        break;
    case 8:   // curled gold slippers with a jewel
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A1)); B(x0 + 1, 0, -5, x1 - 1, 2, -4, KO(O_BOOT)); B(x0 + 1, 2, -6, x1 - 1, 4, -5, KO(O_A1)); V(x0 + 2, 3, -4, KO(O_B1));
        break;
    case 9:   // boots of night, a gold moon on the shin, glowing soles
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A1)); Rc(x0, 0, -4, x1, 1, 3, KO(O_GLOW2)); B(x0, 0, -5, x1, 2, -4, KO(O_A1)); V(x0 + 2, 2, -5, KO(O_GLOW));
        B(x0 + 1, bh, -4, x0 + 3, bh + 3, -3, KO(O_A1)); V(x0 + 2, bh + 1, -4, KO(O_GLOW)); 
        break;
    case 10:  // gold side stripe with drips, white sneakers, a see-through sole full of light
        Rc(xo, bh, -1, xo + 1, HIP, 1, KO(O_A1)); B(s ? x1 : x0 - 1, HIP - 4, -1, s ? x1 + 1 : x0, HIP, 0, KO(O_A4)); B(s ? x1 : x0 - 1, HIP - 2, 0, s ? x1 + 1 : x0, HIP, 1, KO(O_A1));
        B(x0, 0, -5, x1, 2, 4, KO(O_BOOT2)); Rc(x0, 0, -5, x1, 1, 4, KO(O_B1)); B(x0, 2, -5, x1, 3, -4, KO(O_BOOT));
        V(x0 + 1, 3, -4, KO(O_A1)); V(x0 + 3, 3, -4, KO(O_A1)); V(x0 + 2, 2, -5, KO(O_A1)); Rc(xo, 2, -2, xo + 1, 3, 2, KO(O_A1)); V(xo, 3, 1, KO(O_A1)); Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_BOOT2));
        break;
    case 11:  // winged knee cops, fluted greaves banded in gold, pointed sabatons
        B(x0, bh + 1, -5, x1, bh + 4, -3, KO(O_TOP3)); B(x0 + 1, bh + 2, -6, x1 - 1, bh + 3, -5, KO(O_A1)); B(s ? x1 : x0 - 1, bh + 1, -3, s ? x1 + 1 : x0, bh + 4, 1, KO(O_TOP3)); Rc(x0 - 1, bh + 3, -5, x1 + 1, bh + 4, 1, KO(O_A1));
        B(x0, bh - 1, -4, x1, bh + 1, 3, KO(O_A1)); Rc(x0 + 2, 2, -4, x0 + 3, bh - 1, -3, KO(O_TOP3));
        B(x0, 0, -5, x1, 2, -4, KO(O_TOP3)); B(x0 + 1, 0, -6, x1 - 1, 1, -5, KO(O_A1));
        break;
    case 12:  // baggy linen tucked into turned-down boots, big brass buckles
        B(x0 - (s ? 0 : 1), bh, -4, x1 + s, bh + 3, 4, KO(O_BOT)); Rc(x0 - 1, bh, -4, x1 + 1, bh + 1, 4, KO(O_BOT2));
        B(x0 - (s ? 0 : 1), bh - 2, -5, x1 + s, bh, 4, KO(O_BOOT2)); Rc(x0 - 1, bh - 2, -5, x1 + 1, bh - 1, 4, KO(O_A2)); B(x0 + 1, 2, -5, x1 - 1, 4, -4, KO(O_A3)); V(x0 + 2, 3, -5, KO(O_BOOT2)); Rc(x0, 2, -3, x1, 4, 3, KO(O_BOOT2));
        break;
    case 13:  // greaves with a crack of fire, brass knee cops, iron toes
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A1));
        B(x0, bh + 1, -4, x1, bh + 4, -3, KO(O_TOP)); B(x0 + 1, bh + 1, -5, x1 - 1, bh + 3, -4, KO(O_A1)); V(x0 + 2, bh + 2, -5, KO(O_GLOW));
        V(x0 + 1, 5, -4, KO(O_A5)); V(x0 + 2, 4, -4, KO(O_GLOW)); V(x0 + 2, 3, -4, KO(O_A5)); V(x0 + 3, 2, -4, KO(O_A5));
        B(x0, 0, -5, x1, 2, -4, KO(O_TOP3)); Rc(x0, 0, -5, x1, 1, -4, KO(O_BOOT2)); V(xo, 3, 1, KO(O_A5)); V(xo, 4, 0, KO(O_GLOW));
        break;
    case 14:  // snow boots: fur tops, cross lacing, crampons
        B(x0 - (s ? 0 : 1), bh - 1, -5, x1 + s, bh + 1, 4, KO(O_A1)); for (int z = -5; z < 4; z += 2) V(s ? x1 : x0 - 1, bh - 1, z, KO(O_A2)); for (int x = x0; x < x1; x += 2) V(x, bh - 1, -5, KO(O_A2));
        for (int y = 2; y < bh - 1; y += 2) { V(x0 + 1, y, -4, KO(O_A3)); V(x1 - 2, y, -4, KO(O_A3)); V(x0 + 2, y + 1, -4, KO(O_A4)); }
        for (int z = -4; z < 3; z += 2) { V(x0, 0, z, KO(O_A5)); V(x1 - 1, 0, z, KO(O_A5)); } B(x0 + 1, 0, -5, x0 + 2, 1, -4, KO(O_A5)); B(x1 - 2, 0, -5, x1 - 1, 1, -4, KO(O_A5));
        break;
    case 15:  // root wraps up the shin, mossy boots, one tiny mushroom each
        for (int y = bh; y < HIP - 1; y++) for (int x = x0; x < x1; x++) if ((x + y + 20) % 4 == 0) { V(x, y, -3, KO(O_SLV)); V(x1 - 1 - (x - x0), y, 2, KO(O_SLV)); }
        Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_TOP3)); Rc(x0 + 1, bh - 2, -4, x1 - 2, bh - 1, 3, KO(O_TOP2)); V(x0 + 1, 2, -4, KO(O_TOP2)); V(x0 + 3, 3, -4, KO(O_TOP3));
        V(xo, bh, -1, KO(O_A3)); V(s ? xo + 1 : xo - 1, bh - 1, -1, KO(O_A3)); B(s ? xo : xo - 1, bh + 1, -2, s ? xo + 2 : xo + 1, bh + 2, 1, s ? KO(O_GLOW) : KO(O_A1));
        break;
    case 16:  // knee ring, moon boots with a thick sole and a line of light
        Rc(x0, HIP - 4, -3, x1, HIP - 3, 3, KO(O_A1)); Rc(x0, HIP - 2, -3, x1, HIP - 1, 3, KO(O_A1)); B(x0 + 1, HIP - 4, -4, x1 - 1, HIP - 1, -3, KO(O_TOP2));
        B(x0, bh - 2, -4, x1, bh, 3, KO(O_BOOT)); Rc(x0, bh - 1, -4, x1, bh, 3, KO(O_A3));
        B(x0, 0, -5, x1, 4, 4, KO(O_BOOT)); Rc(x0, 0, -5, x1, 2, 4, KO(O_BOOT2)); Rc(x0, 2, -5, x1, 3, 4, KO(O_GLOW)); Rc(x0 + 1, 3, -5, x1 - 1, 4, -4, KO(O_A1));
        break;
    }
}

// the back piece: cape, cloak, dragon tail or scarf tails (pivot at the top of the back)
static int buildBack(void) {
    switch (OUT) {
    case 4:   // scarf tails, long and ragged at the ends
        for (int i = 0; i < 15; i++) {
            int z = TD + 3 + (int)(i * 0.8f), y = NECK - 2 - (int)(i * 0.75f);
            B(-5, y, z, -1, y + 2, z + 1, KO(i > 12 ? O_A2 : O_A1)); if (i == 11) B(-5, y, z, -1, y + 2, z + 1, KO(O_B1));
            if (i < 11) { B(1, y - 1, z, 4, y + 1, z + 1, KO(i > 8 ? O_A2 : O_A1)); if (i == 7) B(1, y - 1, z, 4, y + 1, z + 1, KO(O_B1)); }
        }
        return W3_BACK_SCARF;
    case 5: { // dragon tail: tapers to the ground, a ridge of gold spikes, a spade at the tip
        for (int i = 0; i < 17; i++) {
            float f = i / 16.0f;
            int r = (int)(3.6f - f * 2.6f + 0.5f); if (r < 1) r = 1;
            int y = (int)(HIP + 1 - f * f * (HIP - 2)), z = (int)(TD + f * 14);
            B(-r, y - r, z, r, y + r, z + 1, KO(i % 3 == 2 ? O_TOP3 : O_TOP));
            Rc(-r, y - r, z, r, y - r + 1, z + 1, KO(O_A4));
            if (i % 3 == 1) B(-1, y + r, z, 1, y + r + (i < 9 ? 2 : 1), z + 1, KO(O_A3));
        }
        for (int k = 0; k < 5; k++) { int w = k == 0 ? 2 : k == 1 ? 4 : k == 2 ? 3 : k == 3 ? 2 : 1; B(-w, 2, TD + 14 + k, w, 4, TD + 15 + k, KO(O_A1)); B(-1, 2, TD + 14 + k, 1, 5, TD + 15 + k, KO(O_A2)); }
        return W3_BACK_TAIL; }
    case 8: { // royal cape: velvet, a broad gold border, ermine hem and collar, a great crown on it
        B(-TW - 2, 1, TD + 2, TW + 2, NECK - 2, TD + 3, KO(O_TOP2)); for (int x = -TW; x < TW; x += 5) B(x, 5, TD + 3, x + 1, NECK - 5, TD + 4, KO(O_TOP));
        B(-TW - 2, 1, TD + 2, TW + 2, 4, TD + 4, KO(O_A3)); for (int x = -TW; x < TW + 1; x += 3) V(x, 2 + ((x + 30) / 3 & 1), TD + 3, KO(O_A4));
        B(-TW - 2, 4, TD + 2, TW + 2, 5, TD + 4, KO(O_A1)); B(-TW - 2, 4, TD + 2, -TW - 1, NECK - 2, TD + 4, KO(O_A1)); B(TW + 1, 4, TD + 2, TW + 2, NECK - 2, TD + 4, KO(O_A1));
        static const char* const CR[9] = { "q...m...q", "h..hhh..h", "hh.hih.hh", "hhhhihhhh", "hhihhhihh", "hhhhhhhhh", "iiiiiiiii", "hrhqhqhrh", "iiiiiiiii" };
        Art('z', TD + 4, 1, -4, NECK - 5, CR, 9, KO(0));
        B(-TW - 2, NECK - 4, TD + 2, TW + 2, NECK, TD + 5, KO(O_A3)); for (int x = -TW; x < TW + 1; x += 3) V(x, NECK - 3 + ((x + 30) / 3 & 1), TD + 4, KO(O_A4));
        return W3_BACK_CAPE; }
    case 9: { // the star cloak: a piece of nebula, a constellation stitched across it, hood down
        B(-TW - 2, 2, TD + 2, TW + 2, NECK, TD + 3, KO(O_B2));
        B(-TW - 2, 1, TD + 2, TW + 2, 2, TD + 4, KO(O_A1)); B(-TW - 2, 1, TD + 2, -TW - 1, NECK, TD + 4, KO(O_A1)); B(TW + 1, 1, TD + 2, TW + 2, NECK, TD + 4, KO(O_A1));
        static const signed char ST[8][2] = { { -5, 5 }, { -2, 8 }, { 1, 6 }, { 4, 10 }, { 1, 13 }, { -4, 13 }, { -3, 17 }, { 3, 17 } }; static const signed char LN[7][2] = { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 1, 5 }, { 4, 7 } };
        for (int i = 0; i < 7; i++) { const signed char *a = ST[LN[i][0]], *b = ST[LN[i][1]]; Rod(a[0], a[1], TD + 3, b[0], b[1], TD + 3, 1, KO(O_B1)); }
        for (int i = 0; i < 8; i++) { int x = ST[i][0], y = ST[i][1]; if (i & 1) { B(x - 1, y, TD + 4, x + 2, y + 1, TD + 5, KO(O_GLOW)); B(x, y - 1, TD + 4, x + 1, y + 2, TD + 5, KO(O_GLOW)); } V(x, y, TD + 4, KO(i & 1 ? O_GLOW : O_GLOW2)); }
        B(-5, NECK - 5, TD + 2, 5, NECK + 1, TD + 6, KO(O_A3)); B(-4, NECK - 3, TD + 3, 4, NECK + 1, TD + 5, KO(O_A4)); B(-5, NECK, TD + 5, 5, NECK + 1, TD + 6, KO(O_A1));
        return W3_BACK_CAPE; }
    case 11: { // Keybearer cape: royal blue, gold hem, the great key, a gem of every world down the sides
        B(-TW - 2, 2, TD + 2, TW + 2, NECK, TD + 3, KO(O_A2)); for (int x = -TW + 1; x < TW; x += 5) B(x, 5, TD + 3, x + 1, 9, TD + 4, KO(O_B1));
        B(-TW - 2, 2, TD + 2, TW + 2, 4, TD + 4, KO(O_A1)); B(-TW - 2, 2, TD + 2, -TW - 1, NECK, TD + 4, KO(O_A1)); B(TW + 1, 2, TD + 2, TW + 2, NECK, TD + 4, KO(O_A1));
        static const char* const KEY[15] = { "..hhh..", ".hhhhh.", "hh...hh", "hh.n.hh", "hh...hh", ".hhhhh.", "..hhh..", "...h...", "...h...", "...h...", "...hhh.", "...h...", "...hhh.", "...hhh.", "......." };
        Art('z', TD + 3, 2, -3, NECK - 3, KEY, 14, KO(0));
        static const int GEM[5] = { O_A5, O_A3, O_A4, O_GLOW, O_GLOW2 };
        for (int i = 0; i < 5; i++) { int x = -TW + i * (2 * TW - 2) / 4; B(x, 2, TD + 4, x + 2, 4, TD + 5, KO(GEM[i])); }
        B(-TW - 2, NECK - 2, TD + 1, TW + 2, NECK, TD + 4, KO(O_TOP3)); B(-TW - 1, NECK - 3, TD + 3, -TW + 2, NECK, TD + 5, KO(O_A1)); B(TW - 2, NECK - 3, TD + 3, TW + 1, NECK, TD + 5, KO(O_A1));
        return W3_BACK_CAPE; }
    case 13:  // Emberforge cape: scorched red, burnt through at the hem where it still glows
        for (int x = -TW - 1; x < TW + 1; x++) {
            int bot = 2 + (int)(hsh((unsigned)(x * 13 + 5)) % 5);
            for (int y = bot; y < NECK; y++) {
                int c = y == bot ? O_GLOW2 : y == bot + 1 ? O_GLOW : y == bot + 2 ? O_A5 : (x + 20) % 4 == 0 ? O_A4 : O_A3;
                if (y > bot + 3 && y < NECK - 6 && hsh((unsigned)(x * 57 + y * 91)) % 23 == 0) c = O_A5;           // sparks still eating it
                V(x, y, TD + 1, KO(c));
                if (c == O_A4) V(x, y, TD + 2, KO(O_A4));                                                          // folds
            }
        }
        B(-TW - 1, NECK - 2, TD + 1, TW + 1, NECK, TD + 3, KO(O_TOP2)); for (int x = -TW; x < TW; x += 3) V(x, NECK - 1, TD + 3, KO(O_A1));
        return W3_BACK_CAPE;
    case 15:  // Mycelium cloak: rows of leaf scales over a gilled lining, veined with light, scalloped hem
        for (int row = 0; row * 5 < NECK - 3; row++) {                                                         // each row of leaves: tips lit, a vein down the middle
            int y1 = NECK - row * 5, y0 = y1 - 5 < 2 ? 2 : y1 - 5;
            B(-TW - 2, y0 + 1, TD + 1, TW + 2, y1, TD + 2, KO(row & 1 ? O_TOP2 : O_TOP));
            for (int x = -TW - 2 + (row & 1) * 2; x < TW + 1; x += 4) {
                int x1 = x + 3 < TW + 2 ? x + 3 : TW + 2, v = hsh((unsigned)(row * 7 + x * 3)) % 3;   // a glowing vein stands out
                B(x, y0, TD + 1, x1, y0 + 1, TD + 3, KO(O_TOP3)); B(x + 1, y0 + 1, v < 2 ? TD + 2 : TD + 1, x + 2, y0 + 3, v < 2 ? TD + 3 : TD + 2, KO(v == 0 ? O_GLOW : v == 1 ? O_GLOW2 : O_A5));
            }
        }
        B(-TW - 2, NECK - 2, TD + 2, TW + 2, NECK, TD + 4, KO(O_A4)); for (int x = -TW - 1; x < TW + 2; x += 2) B(x, NECK - 2, TD + 3, x + 1, NECK, TD + 4, KO(O_A3));        // a gilled collar
        B(3, NECK - 7, TD + 2, 4, NECK - 5, TD + 4, KO(O_A3)); B(2, NECK - 5, TD + 2, 5, NECK - 4, TD + 5, KO(O_A1)); B(-4, NECK - 11, TD + 2, -3, NECK - 10, TD + 4, KO(O_A3)); B(-5, NECK - 10, TD + 2, -2, NECK - 9, TD + 5, KO(O_GLOW));
        return W3_BACK_CAPE;
    default: return W3_BACK_NONE;
    }
}
