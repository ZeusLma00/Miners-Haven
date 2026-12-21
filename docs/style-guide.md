# MinersHaven 3D — Visual Style Guide

Research snapshot of branch `3D` / working tree at `C:/Users/nothi/MinersHaven`. All line refs verified against the current checkout (main.c ~8,990 lines; settings.c; npcui.c/.h; font.c). Every palette entry below has an exact file:line source. New content features (shop stock, alchemy UI, quest log, weather overlays, visitor dialogues, trophy shelf, pet accessories, hardcore indicator) must follow these rules to look native.

---

## 1. Screen & layout geometry

| Item | Value | Source |
|---|---|---|
| Top screen (3D world + HUD/menus/overlay UI) | 400 x 240, center x = 200 | throughout main.c |
| Bottom screen (info rail, shop lists, settings touch area) | 320 x 240, center x = 160 | throughout main.c |
| World grid block size | `BLOCK 16` | source/main.c:138 |
| Playfield columns | `COLS 14` (20 − 3 − 3) | source/main.c:139 |
| Playfield X offset (centering math) | `FIELD_X = ((320/BLOCK) - COLS)/2 * BLOCK = 48` | source/main.c:143 |
| Bottom-screen info rail | `RAIL_X 272`, `RAIL_W 48` — pinned to RIGHT edge; left content area is x ∈ [0, 272) | source/main.c:5351-5352 |
| Settings rows grid | `ROW_Y0 28`, `ROW_H 15` (28 + 14*15 = 238) | source/settings.c:119-120 |
| Settings arrow touch areas (bottom screen) | `ARROW_L 196`, `ARROW_R 290` | source/settings.c:121-122 |

**Rule:** overlay panels are always full-screen (no partial-window panels): menu rect is `(16, 14, 368, 224)` on top screen — see shopPanel recipe. Room-mode dialog boxes and town overlays use `(24, 150, 352, 64)` or full-width banners. Never leave a gap at the bezel edges; the wood/brass frame IS the screen edge treatment.

---

## 2. Global palette helpers (main.c) — use these, never raw hex

```c
// source/main.c:6190
enum { AL_LEFT, AL_CENTER, AL_RIGHT };

// source/main.c:6192
static float drawTextf(int align, float x, float y, float scale, u32 color, const char* fmt, ...);

// source/main.c:6207
static void rect(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a);   // C2D_DrawRectSolid wrapper
```

| Helper | RGB(a=255) | Hex | Role | Source |
|---|---|---|---|---|
| `white()` | 255,255,255 | #FFFFFF | primary text (item names, body) | main.c:6220 |
| `grey()` | 205,205,222 | #CDCDDE | dim/secondary text | main.c:6221 |
| `green()` | 130,238,130 | #82EE82 | money-affordable, values-on, positive state | main.c:6222 |
| `red()` | 255,125,120 | #FF7D78 | money-unaffordable, errors/off | main.c:6223 |
| `gold()` | 255,200,70 | #FFC846 | headers, titles, alerts, selection accents | main.c:6224 |
| `purple()` | 225,175,255 | #E1AFFF | speaker names in room dialogues, special flavor | main.c:6266 |

Text alignment: `drawTextf` auto-shifts x by measured width (`fontWidthC`) for AL_CENTER/AL_RIGHT and returns the text width — use the returned width to chain inline labels (e.g. shop keeper line). Never hand-compute centering offsets.

**World tint:** everything drawn inside a cave is multiplied toward the cave color — `caveTint()` (main.c:6213) blends `tintPct` toward cave RGB and scales down 85%. New cave content does not need to re-tint; just draw with normal colors.

---

## 3. Per-world theme table (ShopTheme) — the extension point for all new UI

```c
// source/main.c:~6298-6310 (struct), 6311-6325 (data), 6326-6327 (macros)
typedef struct {
    u8 border[3], plank[3], seam[3], header[3], trim[3], rivet[3];
    u8 row[3], rowSel[3], rowHi[3], rowHiSel[3], rowShadow[3], outline[3], outlineIn[3], pointer[3];
    u8 tabOff[3], tabOffText[3], title[3], desc[3], special[3];
} ShopTheme;
#define TH (&SHOP_THEMES[uiShopTheme ... clamped to 0])
#define TC(c) (c)[0], (c)[1], (c)[2]        // expands u8[3] into rect() args
```

`SHOP_THEMES[NUM_CAVES]` gives every shop menu a world identity: Haven = wooden planks + brass; Ember Forge = riveted iron, glowing orange seams; Frostbite = frosted wood under snow (ice blues); Fungal = mossy boards + glowing caps (greens); Starfall Emporium = midnight marble + gold.

**Haven (shop 0) reference values:** border `22,16,12`, plank `46,34,25`, seam `40,29,21`, header `30,22,16`, trim `205,160,80` (brass), rivet `230,190,100`. Row colors continue in the same table (`row`, `rowSel`, `rowHi`, `rowShadow`, `outline`, `outlineIn`, `pointer`). Ember example: border `58,48,50`… pointer `255,170,70`; Celestial example: border `10,10,30`, trim `236,198,96`.

**Rule for new features:** if the feature lives inside a shop/wardrobe menu, read colors from `TH` via `TC()` — do NOT hardcode palette values in new code. Standalone screens (settings, alchemy) may use their own constants but should match the family below.

---

## 4. Text conventions — fonts and scales

Renderer: `source/font.c`. A baked bitmap atlas; scale→size mapping: **baked em ≈ 27 × scale** (`fontPick`, font.c:51-53). Use `drawTextf` for all new text (handles alignment); `fontDraw`/`fontWidth` exist for raw use (npcui, settings), `fontDrawInk` for the parchment dialogue ink.

| Scale | Typical use | Example refs |
|---|---|---|
| 0.33-0.36 | tiny badges (NEW chip text 0.33), sub-labels, rail labels, progress captions, key-banner body | main.c:7258 (NEW 0.33), 7259 (cost 0.38), drawInfoRail labels 0.36 (~8982), room-dialog speaker name 0.42, banner desc 0.36 |
| 0.38-0.46 | **body text**: row names, item lines, help/footer hints, weather timers | shop row name 0.42 (main.c:7259 area), settings HELP 0.42, weather overlay 0.45 (main.c ~7908), full-backpack alert 0.46 |
| 0.5 | **menu titles & tabs**, NPC name tab, toast, hook-it prompts | shop title/tabs 0.5 (drawShopTabs ~6643, drawTextf call main.c:~6719), shop money 0.55, npcui name tab 0.5 (npcui.c:~105), toast 0.5 (main.c:8272) |
| 0.6 | **HUD big numbers**: money counter, backpack count | main.c:7916-7917 (`$%s` / `Backpack %d/%d`, AL_CENTER/AL_RIGHT y=4) |
| 0.65+ | rare dramatic text (mining waiting message 0.65, hook-it flash 0.95) | main.c:~7567, ~7573 |

**Text color roles:**
- Gold `gold()` = titles, "obtained!", selection accents, affordable-highlight chips. Header bar text uses theme `title`/`desc` colors instead (TC(t->title), TC(t->desc)).
- White `white()` = primary content (item names, dialog body after INK treatment).
- Grey `grey()` (205,205,222) = disabled/dim text; settings unselected arrows use darker `120,110,130`; "R: backpack" hint uses `180,180,205` (main.c ~7920).
- Green/red pair = can/cannot-afford state for costs and toggles (`green()`/`red()`); money HUD always green.
- Purple = speaker name + special flavor text only.

**Money formatting:** `moneyStr()` (main.c:~1193) — "12,345" below 1M then K/M/B/T/Qa suffixes; commas inserted every 3 digits by `fmtNum` (main.c ~6287). Always use it for currency.

---

## 5. Panel recipes (copy these exact structures)

### 5a. Shop/wardrobe panel — "wooden counter with brass trim" (`shopPanel`, main.c:6377)
```c
rect(16, 14, 368, 224, TC(t->border), 250);          // outer frame, alpha 250
rect(18, 16, 364, 220, TC(t->plank), 250);           // wood surface
// vertical plank seams every 26 px: x=18..382 step 26, rect(x,38,1,174,TC(t->seam))
// (theme 4 / marble: diagonal veins of 1px dots instead)
rect(18, 16, 364, 21, TC(t->header), 255);           // header bar, y=16..37
rect(18, 37,  364,   1, TC(t->trim)), 255);          // brass trim under header
rect(18, 212, 364,   1, TC(t->trim), 255);           // brass trim above footer
// 3x3 rivets at corners (19,17) (378,17) (19,232) (378,232), TC(t->rivet)
```
Header layout: shop name at `AL_LEFT (26, 17)` scale **0.5** in `TC(t->title)`; keeper line at `(26 + nameWidth + 6, 20)` scale **0.36** `TC(t->desc)` prefixed "- ". Money counter `AL_RIGHT (372, 18)` scale **0.55** green `$%s` (main.c:~6719).

### 5b. List row — "card with selection ring" (`shopRowEx`, main.c:6396; `shopListRow` main.c:6674)
```c
// selected:
rect(22, y-4, 356, h+4, TC(t->outline), 255);       // outer ring
rect(23, y-3, 354, h+2, TC(t->outlineIn), 255);     // inner ring
rect(24, y-2, 352, h,   TC(sel ? t->rowSel : t->row), 255);
rect(24, y-2, 352, 1,   TC(sel ? t->rowHiSel : t->rowHi), 255);      // top highlight line
rect(24, y-3+h, 352, 1, TC(t->rowShadow), 255);                     // bottom shadow line
// special (world-only) row: left stripe rect(24,y-2,3,h) + full-row overlay alpha 18
// selected pointer: blinking 2px bar at x=18-b, mid-row height 8
```
Standard row geometry in shop body: `y = 67 + i * 20.5f`, `x = 26`, `w = 196`, `h = 18`; icon slot `(x+4, y+3)`; name at `(x+21, y+2)` scale 0.42; cost/status `AL_RIGHT (x+w-4, y+3)` scale 0.38; level progress bar 1px at `y+15` (track `rowShadow`, fill `pointer` alpha 220).

### 5c. Badge chips ("NEW", alerts)
```c
rect(nx, y+4, 22, 10, 120, 80, 20, 255);        // dark bronze frame (main.c:7258 area)
rect(nx+1, y+5, 20, 8, 255, 214, 90, 255);      // gold fill
drawTextf(AL_CENTER, nx+11, y+3, 0.33f, C2D_Color32(70,34,10,255), "NEW");
```

### 5d. Sub-info panels (bottom-screen rails) — `infoPanel` (main.c:8946) + `infoBar` (~8957)
```c
rect(x, y, w, h, 34, 26, 22, 255);              // dark brown body
rect(x, y, w, 2, 200, 150, 60, 255);            // brass top trim (this is the house trim color!)
rect(x, y+h-2, w, 2, 14, 10, 8, 255);           // near-black bottom shadow
drawTextf(AL_LEFT, x+5, y+3, 0.34f, gold(), "%s", title);
// progress bar: track rect(x,y,w,h, 18,16,26) then fill w*frac with caller RGB; clamp frac 0..1
```
Bottom-screen vertical rail (`drawInfoRail` ~8959): body `rgb(22,16,14)` full height, 2px left brass edge `rgb(200,150,60)`; selected tab fill `rgb(92,66,34)` + 3px gold accent bar `rgb(255,200,70)` on its LEFT edge; unselected `(44,34,28)`. Labels AL_CENTER scale 0.36: selected `rgb(255,230,150)`, alert-active `gold()`, else `grey()`. Alert dot 4x4 gold blinking `(frameCount/20)%2` at rail right edge.

### 5e. NPC dialogue box — parchment (`npcui.c:79-138`)
```c
box(X-2, Y-2, W+4, H+4, C2D_Color32(40,26,16, 245));   // dark wood frame (X=10,Y=138,W=380,H=96)
box(X,   Y,   W,   H,   C2D_Color32(250,240,214,245)); // parchment paper
box(X,   Y,     W, 2, C2D_Color32(205,160,80,255));    // brass trim top & bottom
// name tab: dark box + lighter inner (120,84,50), text rgb(255,214,110) scale 0.5
// body: INK = rgb(46,28,16), TEXT_SCALE 0.52 (npcui.h:13), fontDrawInk, LINE_H 18, MAX_LINES 4
// page dots 4x4: active rgb(205,140,60), done rgb(200,182,150)
// "A >" prompt: rgb(160,88,28) scale 0.46, blinks (age/20)%2
```

### 5f. Room-mode event dialog (`drawRoomHud` ~main.c:7743 region, called from drawTop3DEye)
```c
rect(24, 150, 352, 64, C2D_Color32(10,4,20,225));       // translucent dark box
rect(24, 150, 352, 2, C2D_Color32(200,160,80,225));     // brass top line (same as bottom)
speaker: AL_LEFT (34, Y+4) scale 0.42 purple(); body white() 0.45 wrapped; hint "A: ..." gold() centered.
```

### 5g. Settings menu (settings.c:~158-228)
Full-screen dark blue gradient bands (`rect(0, i*20, 320, 20, 22-i, 24-i, 44-2i)`); header text AL_CENTER scale ~0.6 gold `rgb(255,215,110)` + brass rules `rgb(200,150,60)` at y=46 and y=214; row = name (white/gold if selected) + value right (`green()` on / `red()` off / white camera); selected row fill `rgb(70,52,30)` with 3px gold accent bar `rgb(255,200,70)` at left; arrows `<`/`>` AL_RIGHT at ARROW_L/R positions — gold when selectable, `rgb(120,110,130)` otherwise. Footer HELP: grey `rgb(205,205,222)` scale 0.42 centered y=228. Flash messages (save/load etc.): AL_CENTER (200,98) scale 0.45 gold.

---

## 6. HUD placement conventions (town screen, main.c ~7903-7995)

| Element | Anchor | Scale | Color | Source |
|---|---|---|---|---|
| Weather event banner | AL_LEFT (8,6) | 0.45 | gold-rush `255,220,90` / meteor `255,170,120` | ~main.c:7908-7912 |
| Money `$%s` | AL_CENTER (200,4) | 0.6 | green() | main.c:7916 |
| Backpack `%d/%d` | AL_RIGHT (392,4) | 0.6 | white / `255,160,60` when full | main.c:7917 |
| Backpack bar | rect(300,26,92,6) track `50,52,76`; fill `120,200,255`, orange when full | — | ~main.c:7921-7923 |
| "R: backpack" hint | AL_RIGHT (392,34) | 0.36 | `180,180,205` | ~main.c:7926 |
| Mine-cart state | AL_RIGHT (392,46) | 0.34 | `150,220,150` on / `200,150,150` off | ~main.c:7928-7931 |
| "Backpack full! Visit the Marketplace." | AL_CENTER (200, 26 or 70 under boss HUD) | 0.46 | `255,160,60` | ~main.c:7934 |

**Rule:** persistent HUD lives on TOP screen corners/center-top; world-dependent state (floor name, weather timers) top-left; money/bag right. Toasts are transient AL_CENTER (200,26) scale 0.5 gold (`toastTimer`-driven, main.c:8272). Notice banners slide in from the right edge with easing `(age/20)*90-90`, dark overlay alpha ≤230 fading out over last 40 frames (key-banner pattern ~main.c:7860-7905).

---

## 7. Icons & pictograms — procedural shapes, NOT texture sheets

Everything UI-side is drawn with `rect()` primitives on small grids; only the 3D world/voxels use shbin texture sheets (`build/world3d_shbin.h`, `fish3d_shbin.h`).

- **Upgrade icons** (`upgradeIcon`, main.c:6420): 12×12 px, drawn from ~4-8 solid rects each (backpack = body+strap+buckle; pickaxe = head bar + handle; bolt/stair/star/cart/coin/clover bursts). Icon slot `(x+4, y+3)` inside a row. Scaled versions use `C2D_ViewTranslate` + `C2D_ViewScale(sc)` around the draw (`upgradeIconAt`, ~main.c:6610).
- **Tab icons** (`shopTabIcon`, ~main.c:6617): same 12×12 idiom; "special" tab star glows with `g = 0.75 + 0.25*sinf(frameCount*0.08)` multiplicative pulse on the theme color, white 2×2 core pixel.
- **Tool/pick icons**: rack drawing (two mini picks + wooden bar) via ~4 rects each (~main.c:6630).
- **World keys** (`drawWorldKey`, main.c ~6271): 16×9 "ASCII art" strings × per-world 4-color ramps (X/h/d/g), drawn as `s×s` solid pixels with a soft drop shadow pass first (offset 0.6×s, black alpha 120); `dim` = greyscale via `(R+G+B)/3 * 0.6`. This is the house style for collectible pictograms: define art as char grids + color tables, render pixels with rect().
- **NPC portraits** (npcui.c): 8×8 face grids at 7px/pixel inside a two-tone frame (92,64,40 outer / 150,190,210 inner).

---

## 8. Animation conventions

- **Blinking selection pointer** — `(frameCount/15)%2` flips a 2px bar ±1px outside the row (main.c:6411); rail alert dots use `(frameCount/20)%2`; NPC "A >" prompt uses `(age/20)%2`; hook-it flash alternates gold/white at `(frameCount/4)%2` (~main.c:7572). Never animate with raw timers — everything is frame-count arithmetic.
- **Slow glow pulse** — `g = 0.7f + 0.3f * sinf(frameCount * 0.08f (+ phase))`, applied by multiplying each RGB channel (main.c:6406 special row stripe, 6627 tab star, 6955 pet bob ±3px at 0.1f/0.15f phases). The floor-preview "reachability" cue pulses `p = 170 + (int)(85 * sinf(frameCount * 0.2f))` → alpha band ~85-170 (main.c:8329); this is the house "active target / next thing" highlight. The floor preview itself is data-side: `nextSeed`/`rollNext()` roll the upcoming grid ahead of time and the cave face renders it as real ore (comment + code at main.c:1652-1744, save/load at 3452/3495).
- **Sparkle** — `(frameCount/8)%3 == 0` single-pixel twinkle (pick skin icon, ~main.c:7538).
- **Banner easing** — slide-in via linear `age/20` ramp then hold; fade-out by shrinking overlay alpha over last 40 frames; key banner adds `sinf(age*0.12)*2` bob + orbiting glint particles (`cosf/sincf` around center, ~main.c:7875-7884).
- **Toast timer** — `toastTimer` counts down; while > 0 suppress ambient blinking.

---

## 9. Do / Don't rules (distilled)

1. **DO** route shop-menu colors through `SHOP_THEMES`/`TH` + `TC()`. New per-world content should add theme entries, not inline constants.
2. **DO** use the helper trio `rect()` + palette functions (`white/green/red/gold/purple/grey`) + `drawTextf(align, x, y, scale, color, fmt)`. Never pass raw hex literals when a helper exists; settings.c's local `rgb()` macro is the exception pattern for its own screens.
3. **DO** keep the header/footer skeleton on every overlay: header bar 21px tall at y=16-37 with brass trim line, footer trim at y=212, full-screen frame (16,14)-(384,238).
4. **DO** signal selection with BOTH the ring (outline/outlineIn) and the blinking pointer bar; signal alerts with a gold chip or 4×4 blinking dot, never with sound alone.
5. **DO** align money right (`AL_RIGHT`) and titles left (`AL_LEFT`); center only HUD counters and prompts (`AL_CENTER`, x=200 top / x=160 bottom).
6. **DON'T** invent new font scales — reuse the ladder 0.33/0.34-0.36/0.38-0.42/0.45-0.46/0.5/0.55/0.6 and stick to baked sizes (em ≈ 27×scale, font.c:51).
7. **DON'T** draw partial-window panels or rounded-corner shapes; the game has no corner art — frames are straight rects + rivets.
8. **DON'T** use texture sheets for UI icons; draw 12×12 procedural rect clusters (or char-grid + color-table like `drawWorldKey`) so they scale with `C2D_ViewScale`.
9. **DON'T** hardcode affordability colors — cost text is always green/red pair via `money >= cost ? green() : red()`; state chips are white-on-gold or dark-bronze-framed gold like NEW.
10. **DO** format currency with `moneyStr()`/`fmtNum()` (comma groups, K/M/B/T/Qa suffixes) — never bare `%lld`.
11. **DON'T** animate with wall-clock timers; use `frameCount` arithmetic + `sinf` at 0.08-0.2f rad/frame and integer `(frameCount/N)%2` blinks.
12. **DO** reserve purple for speaker names/special flavor, gold for titles+alerts, green/red strictly for can/cannot state, grey/`180,180,205`/`120,110,130` for dim/hint/disabled text.

---

## 10. New-feature placement map (where each of the ~10 features naturally lives)

| Feature | Screen | Pattern to copy |
|---|---|---|
| Shop stock | shop body list | §5a-5b rows; theme colors via TH |
| Potion brewing (alchemy UI) | overlay menu | drawAlchemy pattern: full panel + row cards + right-detail (`X+42,Y+20` desc lines at 0.36, TC(t->desc)) |
| Quest log | bottom-screen rail tab "Quests" | infoPanel/drawInfoRail §5d; quest-ready alert dot convention |
| Weather event overlays | top screen AL_LEFT (8,6) | §6 weather banner row; timer `%d:%02d` suffix |
| Visitor NPC dialogues | npcui parchment | §5e box recipe + typewriter + page dots |
| Trophy shelf | hall/town area or info panel | grid of char-grid pictograms like drawWorldKey §7 |
| Pet accessories | wardrobe/pets list row | shopListRow + 12×12 procedural icons in icon slot |
| Hardcore mode indicator | HUD corner or settings row | settings selected-row accent bar or HUD chip (gold `255,200,70` on dark) |

---
*Guide compiled from branch `3D` working tree; all citations are file:line against that checkout. Read-only research — no repo files modified.*