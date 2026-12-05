#include <3ds.h>
#include <citro2d.h>
#include <stdlib.h>
#include <time.h>

#define BLOCK 16
#define COLS 20  // 320 / 16
#define ROWS 15  // 240 / 16

enum { EMPTY, STONE, COAL, IRON, COPPER, NUM_TYPES };

static int grid[ROWS][COLS];
static int inventory[NUM_TYPES];

static u32 blockColor(int type) {
    switch (type) {
        case STONE:  return C2D_Color32(120, 120, 120, 255);
        case COAL:   return C2D_Color32(30, 30, 30, 255);
        case IRON:   return C2D_Color32(200, 160, 130, 255);
        case COPPER: return C2D_Color32(210, 120, 50, 255);
        default:     return C2D_Color32(60, 40, 25, 255); // dug-out dirt
    }
}

static void generateWorld(void) {
    for (int y = 0; y < ROWS; y++) {
        for (int x = 0; x < COLS; x++) {
            int r = rand() % 100;
            if (r < 8)       grid[y][x] = COAL;
            else if (r < 13) grid[y][x] = IRON;
            else if (r < 17) grid[y][x] = COPPER;
            else             grid[y][x] = STONE;
        }
    }
}

int main(void) {
    gfxInitDefault();
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
    C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
    C2D_Prepare();

    C3D_RenderTarget* top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    C3D_RenderTarget* bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    srand(time(NULL));
    generateWorld();

    while (aptMainLoop()) {
        hidScanInput();
        u32 kDown = hidKeysDown();
        u32 kHeld = hidKeysHeld();

        if (kDown & KEY_START) break;
        if (kDown & KEY_A) generateWorld(); // test button: new world

        if (kHeld & KEY_TOUCH) {
            touchPosition touch;
            hidTouchRead(&touch);
            int cx = touch.px / BLOCK;
            int cy = touch.py / BLOCK;
            if (cx >= 0 && cx < COLS && cy >= 0 && cy < ROWS && grid[cy][cx] != EMPTY) {
                inventory[grid[cy][cx]]++;
                grid[cy][cx] = EMPTY;
            }
        }

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        // Top screen: inventory as colored bars (text comes next step)
        C2D_TargetClear(top, C2D_Color32(20, 20, 35, 255));
        C2D_SceneBegin(top);
        for (int t = STONE; t < NUM_TYPES; t++) {
            float y = 20 + (t - 1) * 30;
            C2D_DrawRectSolid(20, y, 0, BLOCK, BLOCK, blockColor(t));
            int len = inventory[t] * 3;
            if (len > 340) len = 340;
            C2D_DrawRectSolid(46, y + 4, 0, len, 8, blockColor(t));
        }

        // Bottom screen: mining grid
        C2D_TargetClear(bot, C2D_Color32(0, 0, 0, 255));
        C2D_SceneBegin(bot);
        for (int y = 0; y < ROWS; y++)
            for (int x = 0; x < COLS; x++)
                C2D_DrawRectSolid(x * BLOCK, y * BLOCK, 0, BLOCK - 1, BLOCK - 1, blockColor(grid[y][x]));

        C3D_FrameEnd(0);
    }

    C2D_Fini();
    C3D_Fini();
    gfxExit();
    return 0;
}