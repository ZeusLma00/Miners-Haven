#!/usr/bin/env python3
"""Miner's Haven logo, HOME Menu icon and CIA banner, drawn pixel by pixel.

Same rules as source/scenery.c: hard-edged pixels only, no anti-aliasing,
colors picked from the game's palette. Run:  python3 logo_art.py <out_dir>
Writes logo.png (+ big/transparent variants), icon.png (48x48),
banner.png (256x128) and preview sheets.
"""
import os
import sys
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else "assets"

# ---------------------------------------------------------------- palette
GOLD_HI = (255, 236, 140)
GOLD = (240, 200, 60)        # miner helmet 'Y'
GOLD_MID = (222, 166, 40)
GOLD_DK = (176, 112, 30)
OUTLINE = (46, 26, 18)
SHADOW = (24, 14, 12)
SKIN = (240, 190, 150)
SKIN_DK = (206, 150, 115)
EYE = (40, 30, 30)
SHIRT = (70, 120, 200)
SHIRT_DK = (50, 90, 160)
LAMP = (255, 250, 200)
WOOD = (150, 95, 55)
WOOD_DK = (110, 70, 40)
WOOD_LT = (186, 128, 76)
STONE = (112, 104, 112)
STONE_LT = (150, 142, 150)
STONE_DK = (74, 68, 78)
IRON = (176, 184, 196)
IRON_DK = (110, 116, 130)

# The five worlds: ore colour (base, highlight, dark)
WORLDS = [
    ("Haven", (240, 200, 60), (255, 244, 170), (170, 110, 20)),
    ("Crimson", (214, 44, 60), (255, 130, 130), (120, 16, 32)),
    ("Frost", (110, 200, 245), (220, 248, 255), (40, 110, 170)),
    ("Fungal", (120, 210, 90), (210, 255, 170), (50, 120, 50)),
    ("Celestial", (170, 120, 255), (236, 210, 255), (90, 50, 170)),
]


class Canvas:
    def __init__(self, w, h, bg=(0, 0, 0, 0)):
        self.img = Image.new("RGBA", (w, h), bg)
        self.w, self.h = w, h
        self.p = self.img.load()

    def px(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            if len(c) == 4 and c[3] < 255:
                r, g, b, a = self.p[x, y]
                t = c[3] / 255
                self.p[x, y] = (int(r + (c[0] - r) * t), int(g + (c[1] - g) * t),
                                int(b + (c[2] - b) * t), max(a, c[3]))
            else:
                self.p[x, y] = tuple(c[:3]) + (255,)

    def get(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            return self.p[x, y]
        return (0, 0, 0, 0)

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.px(xx, yy, c)

    def sprite(self, rows, pal, x, y, scale=1, flip=False):
        for j, row in enumerate(rows):
            for i, ch in enumerate(row):
                if ch == "." or ch not in pal:
                    continue
                ii = (len(row) - 1 - i) if flip else i
                self.rect(x + ii * scale, y + j * scale, scale, scale, pal[ch])

    def save(self, path, scale=1):
        img = self.img
        if scale != 1:
            img = img.resize((self.w * scale, self.h * scale), Image.NEAREST)
        img.save(path)


def hash2(x, y, s=0):
    n = (x * 374761393 + y * 668265263 + s * 2246822519) & 0xFFFFFFFF
    n = ((n ^ (n >> 13)) * 1274126177) & 0xFFFFFFFF
    return (n ^ (n >> 16)) & 0xFFFF


# ---------------------------------------------------------------- sprites
# The in-game miner (scenery.c PLAYER_BODY + legs frame 0), plus a pickaxe.
MINER = [
    "...yYYYYy...",
    "..yYYYYYYY..",
    "..YYYYYYYYL.",
    ".yyyyyyyyyy.",
    "...SSSSSS...",
    "...SSSSeS...",
    "...SSSSSS...",
    "....SSSS....",
    "...BBBBBB...",
    "..BBOBBOBB..",
    "..BbOBBObBS.",
    "..SbOOOOObS.",
    "..S.OOOOO...",
    "....OOOOO...",
    "....OooOO...",
    "....OO.OO...",
    "....OO.OO...",
    "....OO.OO...",
    "....OO.OO...",
    "...KKK.KKK..",
    "...KKK.KKKK.",
]
MINER_PAL = {
    "Y": GOLD, "y": (190, 150, 40), "L": LAMP, "S": SKIN, "e": EYE,
    "B": SHIRT, "b": SHIRT_DK, "O": WOOD, "o": WOOD_DK, "K": (60, 45, 40),
}

# 13x13 pickaxe, head top-right, handle to bottom-left
PICK = [
    ".....IIIIi...",
    "...IIhhhIIi..",
    "..Ii....dIIi.",
    ".Ii.....WdIi.",
    ".i.....W..Ii.",
    "......W....i.",
    ".....W.......",
    "....W........",
    "...W.........",
    "..W..........",
    ".w...........",
    "w............",
    ".............",
]
PICK_PAL = {"I": IRON, "i": IRON_DK, "h": (230, 236, 244), "d": IRON_DK,
            "W": WOOD_LT, "w": WOOD_DK}

# 5x7 font
FONT = {
    "M": ["10001", "11011", "11111", "10101", "10001", "10001", "10001"],
    "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"],
    "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "H": ["10001", "10001", "10001", "11111", "10001", "10001", "10001"],
    "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"],
    "D": ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
    "T": ["11111", "00100", "00100", "00100", "00100", "00100", "00100"],
    "O": ["01110", "10001", "10001", "10001", "10001", "10001", "01110"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    "'": ["1", "1", "0", "0", "0", "0", "0"],
    " ": ["000", "000", "000", "000", "000", "000", "000"],
}


def text_mask(s, scale, gap):
    """Return (w, h, set of filled pixels) for a string in the 5x7 font."""
    pts = set()
    x = 0
    for ch in s:
        g = FONT[ch]
        for j, row in enumerate(g):
            for i, b in enumerate(row):
                if b == "1":
                    for dy in range(scale):
                        for dx in range(scale):
                            pts.add((x + i * scale + dx, j * scale + dy))
        x += len(g[0]) * scale + gap
    return x - gap, 7 * scale, pts


def draw_title(cv, s, cx, y, scale, ramp=None, outline=OUTLINE, shadow=2, gap=None):
    """Chunky gold title: gradient fill, top highlight, outline, drop shadow."""
    if gap is None:
        gap = max(1, scale // 2 + 1)
    w, h, pts = text_mask(s, scale, gap)
    x0 = cx - w // 2
    ramp = ramp or [GOLD_HI, GOLD, GOLD, GOLD_MID, GOLD_DK]
    ring = set()
    for (x, y_) in pts:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                q = (x + dx, y_ + dy)
                if q not in pts:
                    ring.add(q)
    # drop shadow (below + right)
    for (x, y_) in pts | ring:
        for k in range(1, shadow + 1):
            q = (x, y_ + k)
            if q not in pts and q not in ring:
                cv.px(x0 + x, y + y_ + k, SHADOW)
    for (x, y_) in ring:
        cv.px(x0 + x, y + y_, outline)
    for (x, y_) in pts:
        t = y_ / max(1, h - 1)
        c = ramp[min(len(ramp) - 1, int(t * len(ramp)))]
        if (x, y_ - 1) not in pts:          # top edge of a stroke catches the light
            c = ramp[0]
        elif (x, y_ + 1) not in pts:        # bottom edge darker
            c = ramp[-1]
        cv.px(x0 + x, y + y_, c)
    return x0, w, h


def ore_block(cv, x, y, world, size=14, seed=0):
    """A stone block with ore chunks in the world's colour (like a mine block)."""
    _, base, hi, dk = world
    cv.rect(x, y, size, size, STONE)
    cv.rect(x, y, size, 1, STONE_LT)
    cv.rect(x, y, 1, size, STONE_LT)
    cv.rect(x, y + size - 1, size, 1, STONE_DK)
    cv.rect(x + size - 1, y, 1, size, STONE_DK)
    for j in range(1, size - 1):
        for i in range(1, size - 1):
            if hash2(i, j, seed) % 9 == 0:
                cv.px(x + i, y + j, STONE_DK)
    s = size / 14
    chunks = [(3, 3, 4, 3), (8, 2, 3, 3), (7, 7, 4, 4), (2, 8, 3, 3)]
    for (cx, cy, w, h) in chunks:
        X, Y = x + int(cx * s), y + int(cy * s)
        W, H = max(2, int(w * s)), max(2, int(h * s))
        cv.rect(X, Y, W, H, base)
        cv.rect(X, Y + H - 1, W, 1, dk)
        cv.rect(X + W - 1, Y, 1, H, dk)
        cv.px(X, Y, hi)
        if W > 2:
            cv.px(X + 1, Y, hi)


def sparkle(cv, x, y, c=(255, 255, 230), big=False):
    cv.px(x, y, c)
    for d in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        cv.px(x + d[0], y + d[1], c + (170,))
    if big:
        for d in ((2, 0), (-2, 0), (0, 2), (0, -2)):
            cv.px(x + d[0], y + d[1], c + (90,))


def cave_backdrop(cv, top=(34, 26, 40), bottom=(14, 10, 18), seed=1, glow=None):
    """Dark cave wall: banded gradient (like the game's sky bands) + rock specks."""
    bands = 8
    for y in range(cv.h):
        t = int(y / cv.h * bands) / (bands - 1)
        c = tuple(int(top[k] + (bottom[k] - top[k]) * t) for k in range(3))
        for x in range(cv.w):
            cv.px(x, y, c)
    for y in range(cv.h):
        for x in range(cv.w):
            h = hash2(x // 3, y // 3, seed)
            if h % 23 == 0:
                cv.px(x, y, (60, 48, 66))
            elif h % 31 == 0:
                cv.px(x, y, (8, 6, 10))
    if glow:  # soft round lantern glow, dithered rings
        gx, gy, r, col = glow
        for y in range(cv.h):
            for x in range(cv.w):
                d = ((x - gx) ** 2 + (y - gy) ** 2) ** 0.5
                if d < r:
                    a = int(70 * (1 - d / r))
                    a = (a // 14) * 14
                    if a > 0:
                        cv.px(x, y, col + (a,))


def rock_frame(cv, thick=4, seed=3):
    """Jagged rocky border, like looking out of a cave mouth."""
    for x in range(cv.w):
        for y in range(cv.h):
            d = min(x, y, cv.w - 1 - x, cv.h - 1 - y)
            j = hash2(x // 2 if d in (y, cv.h - 1 - y) else y // 2, 7, seed) % 3
            if d < thick + j - 1:
                c = STONE_DK if d < thick + j - 2 else (52, 46, 58)
                if hash2(x, y, seed) % 7 == 0:
                    c = STONE
                cv.px(x, y, c)


# ---------------------------------------------------------------- big miner head (icon)
def miner_head(cv, ox, oy):
    """28x30 close-up miner: hard hat with glowing lamp, face, blue collar."""
    W = 28
    # hard hat dome: half ellipse
    cxh, top, rx, ry = ox + 14, oy + 2, 11, 10
    for y in range(top, top + ry + 1):
        for x in range(cxh - rx, cxh + rx + 1):
            dx, dy = (x - cxh) / rx, (y - (top + ry)) / ry
            d = dx * dx + dy * dy
            if d <= 1.0:
                c = GOLD
                if dx < -0.45 or d > 0.82:
                    c = GOLD_MID if dx > -0.6 else GOLD
                if dx > 0.45:
                    c = GOLD_MID
                if dx > 0.75 or (d > 0.86 and dx > 0):
                    c = GOLD_DK
                if -0.62 < dx < -0.35 and -0.85 < dy < -0.35:
                    c = GOLD_HI
                cv.px(x, y, c)
    # ridge down the middle
    for y in range(top + 1, top + ry):
        cv.px(cxh + 3, y, GOLD_MID)
    # brim
    by = top + ry + 1
    cv.rect(ox + 1, by, W - 2, 2, GOLD_MID)
    cv.rect(ox + 1, by, W - 2, 1, GOLD)
    cv.rect(ox + 1, by + 2, W - 2, 1, GOLD_DK)
    # lamp on the front of the hat
    lx, ly = cxh - 4, top + 3
    cv.rect(lx - 1, ly - 1, 7, 7, (90, 90, 100))
    cv.rect(lx, ly, 5, 5, (255, 236, 150))
    cv.rect(lx + 1, ly + 1, 3, 3, LAMP)
    cv.px(lx + 1, ly + 1, (255, 255, 255))
    # face
    fy = by + 3
    fx = ox + 5
    fw, fh = 18, 11
    cv.rect(fx, fy, fw, fh, SKIN)
    cv.rect(fx, fy, fw, 1, SKIN_DK)                 # brim shadow
    cv.rect(fx + fw - 2, fy, 2, fh, SKIN_DK)
    cv.px(fx, fy + fh - 1, (0, 0, 0, 0))
    cv.p[fx, fy + fh - 1] = (0, 0, 0, 0)
    # ears
    cv.rect(fx - 1, fy + 3, 1, 3, SKIN_DK)
    cv.rect(fx + fw, fy + 3, 1, 3, SKIN_DK)
    # eyes
    for ex in (fx + 4, fx + 11):
        cv.rect(ex, fy + 3, 2, 3, EYE)
        cv.px(ex, fy + 3, (255, 255, 255))
    # cheeks + smile + soot
    cv.rect(fx + 2, fy + 6, 2, 1, (236, 140, 120))
    cv.rect(fx + 14, fy + 6, 2, 1, (236, 140, 120))
    cv.rect(fx + 7, fy + 8, 4, 1, (150, 70, 60))
    cv.px(fx + 6, fy + 7, (150, 70, 60))
    cv.px(fx + 11, fy + 7, (150, 70, 60))
    cv.px(fx + 13, fy + 2, (170, 130, 110))
    cv.px(fx + 3, fy + 8, (170, 130, 110))
    # collar / shoulders
    sy = fy + fh
    cv.rect(ox + 2, sy, W - 4, 4, SHIRT)
    cv.rect(ox + 2, sy, W - 4, 1, (110, 160, 230))
    cv.rect(ox + W - 5, sy, 3, 4, SHIRT_DK)
    cv.rect(ox + 8, sy, 2, 4, WOOD)      # overall straps
    cv.rect(ox + 18, sy, 2, 4, WOOD)
    return by


def outline_alpha(cv, col=OUTLINE, region=None):
    """1px outline around every non-transparent pixel of a sprite layer."""
    src = cv.img.copy()
    p = src.load()
    for y in range(cv.h):
        for x in range(cv.w):
            if p[x, y][3] == 0:
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    xx, yy = x + dx, y + dy
                    if 0 <= xx < cv.w and 0 <= yy < cv.h and p[xx, yy][3] > 0:
                        cv.px(x, y, col)
                        break


def paste(dst, src, x=0, y=0):
    dst.img.alpha_composite(src.img, (x, y))


# ================================================================ ICON 48x48
def make_icon():
    cv = Canvas(48, 48)
    cave_backdrop(cv, top=(46, 34, 52), bottom=(18, 12, 22), seed=5,
                  glow=(24, 14, 26, (255, 230, 150)))
    # five world ores along the bottom, half buried
    for i, w in enumerate(WORLDS):
        ore_block(cv, 1 + i * 9 + (0 if i % 2 else 0), 38 + (i % 2), w, size=10, seed=i + 1)
    cv.rect(0, 47, 48, 1, (10, 8, 12))
    # character layer
    ch = Canvas(48, 48)
    pk = Canvas(48, 48)
    pk.sprite(PICK, PICK_PAL, 27, 9, scale=1)
    # make the pickaxe bigger: 2x but draw just the head region
    big = Canvas(48, 48)
    big.sprite(PICK, PICK_PAL, 22, 4, scale=2)
    outline_alpha(big)
    paste(ch, big)
    head = Canvas(48, 48)
    miner_head(head, 6, 6)
    outline_alpha(head)
    paste(ch, head)
    paste(cv, ch)
    # lamp beam sparkle + ore twinkles
    sparkle(cv, 41, 37, big=False)
    sparkle(cv, 4, 36)
    sparkle(cv, 22, 44)
    # border: 1px dark frame so it reads on the HOME menu
    for x in range(48):
        cv.px(x, 0, (12, 8, 14)); cv.px(x, 47, (12, 8, 14))
        cv.px(0, x, (12, 8, 14)); cv.px(47, x, (12, 8, 14))
    return cv


# ================================================================ LOGO
def make_logo(transparent=False):
    W, H = 220, 152
    cv = Canvas(W, H)
    if not transparent:
        cave_backdrop(cv, seed=2, glow=(W // 2, 40, 110, (255, 210, 120)))
        rock_frame(cv, thick=4, seed=4)
        # ground ledge
        for x in range(W):
            hgt = 20 + (hash2(x // 4, 1, 9) % 3)
            for y in range(H - hgt, H):
                c = (66, 50, 44) if y > H - hgt + 1 else (98, 76, 60)
                if hash2(x, y, 3) % 11 == 0:
                    c = (50, 38, 34)
                cv.px(x, y, c)
        rock_frame(cv, thick=4, seed=4)
    # title
    draw_title(cv, "MINER'S", W // 2, 10, 4, shadow=3)
    draw_title(cv, "HAVEN", W // 2, 46, 5, shadow=3)
    # "3DS EDITION" on a wooden plank sign
    tw, th, _ = text_mask("3DS EDITION", 1, 1)
    sx, sy, sw, sh = W // 2 - tw // 2 - 6, 91, tw + 12, 13
    cv.rect(sx - 1, sy - 1, sw + 2, sh + 2, OUTLINE)
    cv.rect(sx, sy, sw, sh, WOOD)
    cv.rect(sx, sy, sw, 1, WOOD_LT)
    cv.rect(sx, sy + sh - 1, sw, 1, WOOD_DK)
    for gx in range(sx + 7, sx + sw, 17):
        cv.rect(gx, sy + 2, 1, sh - 3, WOOD_DK)
    cv.px(sx + 2, sy + 2, IRON); cv.px(sx + sw - 3, sy + 2, IRON)
    cv.px(sx + 2, sy + sh - 3, IRON); cv.px(sx + sw - 3, sy + sh - 3, IRON)
    draw_title(cv, "3DS EDITION", W // 2, sy + 3, 1, ramp=[(255, 255, 255), (236, 228, 214)],
               outline=OUTLINE, shadow=0, gap=1)
    # five world ores on the ground, the miner next to them
    by = H - 22
    n = len(WORLDS)
    bx0 = W // 2 - (n * 18) // 2 + 26
    for i, w in enumerate(WORLDS):
        ore_block(cv, bx0 + i * 18, by - 14 + (0 if i % 2 == 0 else 2), w, size=14, seed=i + 7)
    mlayer = Canvas(W, H)
    mlayer.sprite(MINER, MINER_PAL, bx0 - 50, by - 21 * 2 + 4, scale=2)
    mlayer.sprite(PICK, PICK_PAL, bx0 - 28, by - 27, scale=2)
    outline_alpha(mlayer)
    paste(cv, mlayer)
    # sparkles
    for (x, y, b) in [(40, 20, True), (182, 16, True), (28, 66, False), (196, 70, False),
                      (bx0 + 5, by - 16, False), (bx0 + 41, by - 15, True), (bx0 + 77, by - 14, False)]:
        sparkle(cv, x, y, big=b)
    return cv


# ================================================================ BANNER 256x128
def make_banner():
    W, H = 256, 128
    cv = Canvas(W, H)
    cave_backdrop(cv, seed=8, glow=(W // 2, 34, 130, (255, 210, 120)))
    # five world strips in the floor: each world's ground colour, left to right
    ground = [(98, 76, 60), (120, 40, 44), (200, 214, 230), (70, 60, 80), (120, 100, 170)]
    seg = W // 5 + 1
    for i, g in enumerate(ground):
        for x in range(i * seg, min(W, (i + 1) * seg)):
            hgt = 22 + (hash2(x // 4, 2, 5) % 3)
            for y in range(H - hgt, H):
                c = g if y <= H - hgt + 1 else tuple(int(v * 0.62) for v in g)
                if hash2(x, y, 6) % 11 == 0:
                    c = tuple(int(v * 0.45) for v in g)
                cv.px(x, y, c)
    rock_frame(cv, thick=3, seed=9)
    draw_title(cv, "MINER'S HAVEN", W // 2, 12, 3, shadow=2, gap=2)
    # sub sign
    tw, _, _ = text_mask("3DS EDITION", 1, 1)
    sx, sy, sw, sh = W // 2 - tw // 2 - 6, 42, tw + 12, 13
    cv.rect(sx - 1, sy - 1, sw + 2, sh + 2, OUTLINE)
    cv.rect(sx, sy, sw, sh, WOOD)
    cv.rect(sx, sy, sw, 1, WOOD_LT)
    cv.rect(sx, sy + sh - 1, sw, 1, WOOD_DK)
    draw_title(cv, "3DS EDITION", W // 2, sy + 3, 1, ramp=[(255, 255, 255), (236, 228, 214)],
               shadow=0, gap=1)
    # one ore per world sitting on its own strip
    by = H - 23
    for i, w in enumerate(WORLDS):
        x = i * seg + seg // 2 - 8
        if i == 0:
            x += 10
        ore_block(cv, x, by - 16, w, size=16, seed=i + 20)
        sparkle(cv, x + 3, by - 17, big=(i % 2 == 0))
    # the miner, left of Haven's ore, mid-swing
    ml = Canvas(W, H)
    ml.sprite(MINER, MINER_PAL, 8, by - 42 + 2, scale=2)
    ml.sprite(PICK, PICK_PAL, 24, by - 44, scale=2)
    outline_alpha(ml)
    paste(cv, ml)
    for (x, y) in [(30, 26), (226, 22), (60, 50), (198, 54)]:
        sparkle(cv, x, y, big=True)
    return cv


def sheet(items, scale_to=None, pad=12, bg=(30, 24, 34)):
    imgs = [i for i in items]
    w = sum(i.width for i in imgs) + pad * (len(imgs) + 1)
    h = max(i.height for i in imgs) + pad * 2
    s = Image.new("RGBA", (w, h), bg + (255,))
    x = pad
    for i in imgs:
        s.alpha_composite(i, (x, pad + (h - 2 * pad - i.height) // 2))
        x += i.width + pad
    return s


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    pv = os.path.join(OUT, "previews")
    os.makedirs(pv, exist_ok=True)

    icon = make_icon()
    icon.save(os.path.join(OUT, "icon.png"))
    icon.save(os.path.join(pv, "icon_x8.png"), 8)

    logo = make_logo()
    logo.save(os.path.join(OUT, "logo_native.png"))
    logo.save(os.path.join(OUT, "logo.png"), 6)            # 1320x792 for sharing
    tl = make_logo(transparent=True)
    x0, y0, x1, y1 = tl.img.getbbox()
    tl.img = tl.img.crop((max(0, x0 - 4), max(0, y0 - 4), min(tl.w, x1 + 4), min(tl.h, y1 + 4)))
    tl.w, tl.h = tl.img.size
    tl.save(os.path.join(OUT, "logo_transparent.png"), 6)

    banner = make_banner()
    banner.save(os.path.join(OUT, "banner.png"))
    banner.save(os.path.join(pv, "banner_x4.png"), 4)

    # HOME menu mock: icon at 1x and 2x next to banner at 2x
    i1 = icon.img
    i2 = icon.img.resize((96, 96), Image.NEAREST)
    i4 = icon.img.resize((192, 192), Image.NEAREST)
    b2 = banner.img.resize((512, 256), Image.NEAREST)
    sheet([i1, i2, i4, b2]).save(os.path.join(pv, "home_menu_mock.png"))
    print("ok")
