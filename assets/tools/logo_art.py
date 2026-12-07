#!/usr/bin/env python3
"""Miner's Haven 3D logo, HOME Menu icon and CIA banner, drawn pixel by pixel.

Same look as the 2D game's logo (chunky gold 5x7 letters, outline, cave
backdrop, the miner, one ore per world), redone for the 3D beta: the letters
are extruded into solid gold blocks, a crystal "3D" stamps in under HAVEN,
the ores are 3D cubes and the cave floor runs off into the distance.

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
CRYSTAL_RAMP = [(236, 252, 255), (150, 230, 255), (96, 200, 250), (64, 160, 236), (44, 116, 206)]
CRYSTAL_SIDE = [(30, 84, 168), (24, 64, 140), (18, 48, 112)]
GOLD_SIDE = [(196, 124, 30), (160, 96, 26), (126, 72, 22)]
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
    "q": ["111", "001", "011", "001", "111"],          # small 3 (icon badge)
    "p": ["110", "101", "101", "101", "110"],          # small D (icon badge)
    "d": ["111100", "100010", "100001", "100001", "100001", "100010", "111100"],   # the big "3D"'s D: rounder so it can't read as 0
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


def draw_title(cv, s, cx, y, scale, ramp=None, outline=OUTLINE, shadow=2, gap=None,
               extrude=0, side=None):
    """Chunky title: gradient fill, top highlight, outline, drop shadow.
    extrude > 0 pushes each letter back into a solid block (depth faces go
    down and to the right, darker the further back), like a 3D sign."""
    if gap is None:
        gap = max(1, scale // 2 + 1)
    w, h, pts = text_mask(s, scale, gap)
    x0 = cx - w // 2 - extrude // 2
    ramp = ramp or [GOLD_HI, GOLD, GOLD, GOLD_MID, GOLD_DK]
    side = side or GOLD_SIDE
    depth = {}                     # extruded pixels -> how far back (1..extrude)
    for k in range(extrude, 0, -1):
        for (x, y_) in pts:
            q = (x + k, y_ + k)
            if q not in pts:
                depth[q] = k
    solid = pts | set(depth)
    ring = set()
    for (x, y_) in solid:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                q = (x + dx, y_ + dy)
                if q not in solid:
                    ring.add(q)
    # drop shadow (below + right)
    for (x, y_) in solid | ring:
        for k in range(1, shadow + 1):
            q = (x + (k if extrude else 0), y_ + k)
            if q not in solid and q not in ring:
                cv.px(x0 + q[0], y + q[1], SHADOW)
    for (x, y_) in ring:
        cv.px(x0 + x, y + y_, outline)
    for (x, y_), k in depth.items():
        # faces that look down (lit less) vs right (darkest), stepped like pixel art
        down = (x - 1, y_ - 1) in solid and (x, y_ - 1) in solid
        t = (k - 1) * len(side) // max(1, extrude)
        c = side[min(len(side) - 1, t + (0 if down else 1))]
        cv.px(x0 + x, y + y_, c)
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


def ore_cube(cv, x, y, world, size=12, seed=0):
    """A mine block as a little 3D cube: front face (like ore_block), a lit
    top face and a dark side face going back up and to the right."""
    _, base, hi, dk = world
    d = max(3, size // 3)              # depth of the top/side faces
    # top face: parallelogram from (x, y) back to (x + d, y - d)
    for k in range(1, d + 1):
        for i in range(size):
            c = STONE_LT if (i + k) % 5 else (170, 162, 170)
            if hash2(i, k, seed + 5) % 7 == 0:
                c = base if k > 1 and 2 < i < size - 3 else STONE
            cv.px(x + i + k, y - k, c)
    # side face
    for k in range(1, d + 1):
        for j in range(size):
            c = STONE_DK if (j + k) % 4 else (60, 54, 64)
            if hash2(k, j, seed + 9) % 8 == 0:
                c = dk
            cv.px(x + size - 1 + k, y + j - k, c)
    ore_block(cv, x, y, world, size=size, seed=seed)
    # outline around the whole cube
    pts = set()
    for j in range(size):
        for i in range(size):
            pts.add((x + i, y + j))
    for k in range(1, d + 1):
        for i in range(size):
            pts.add((x + i + k, y - k))
        for j in range(size):
            pts.add((x + size - 1 + k, y + j - k))
    for (px_, py_) in list(pts):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = (px_ + dx, py_ + dy)
            if q not in pts:
                cv.px(q[0], q[1], OUTLINE)


def perspective_floor(cv, horizon, top_col, far_col, seed=1, vx=None, rows=7, cols=14):
    """Mine floor tiles running off into the distance (a 3D look in flat pixels):
    rows get thinner toward the horizon and the seams meet at one vanishing point."""
    vx = cv.w // 2 if vx is None else vx
    H = cv.h - horizon
    for y in range(horizon, cv.h):
        t = (y - horizon) / max(1, H - 1)              # 0 at the horizon, 1 at the bottom
        c = tuple(int(far_col[k] + (top_col[k] - far_col[k]) * t) for k in range(3))
        # row seams: depth 1/z spacing
        z = 1.0 / (0.12 + t * 0.88)
        seam = (int(z * 2.2) != int((1.0 / (0.12 + min(1, t + 1.0 / H) * 0.88)) * 2.2))
        for x in range(cv.w):
            u = (x - vx) / max(0.15, t + 0.12)          # column seams converge on the vanishing point
            colseam = abs(u - round(u / 26) * 26) < 0.9
            cc = c
            if seam or colseam:
                cc = tuple(int(v * 0.62) for v in c)
            elif hash2(x // 2, y // 2, seed) % 13 == 0:
                cc = tuple(min(255, int(v * 1.18)) for v in c)
            cv.px(x, y, cc)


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
def miner_head(cv, ox, oy, lamp_dx=-4):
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
    lx, ly = cxh + lamp_dx, top + 3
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
def badge_3d(cv, cx, y, scale=2, extrude=2):
    """Small crystal "3D" stamp (icon corner), 3x5 letters."""
    draw_title(cv, "qp", cx, y, scale, ramp=CRYSTAL_RAMP[:4], side=CRYSTAL_SIDE,
               shadow=1, extrude=extrude, gap=scale)


def make_icon():
    cv = Canvas(48, 48)
    cave_backdrop(cv, top=(46, 34, 52), bottom=(18, 12, 22), seed=5,
                  glow=(24, 14, 26, (255, 230, 150)))
    # five world ores along the bottom, half buried (flat: cubes get muddy at 48 px)
    for i, w in enumerate(WORLDS):
        ore_block(cv, 1 + i * 9, 38 + (i % 2), w, size=10, seed=i + 1)
    cv.rect(0, 47, 48, 1, (10, 8, 12))
    # character layer
    ch = Canvas(48, 48)
    big = Canvas(48, 48)
    big.sprite(PICK, PICK_PAL, 22, 4, scale=2)
    outline_alpha(big)
    paste(ch, big)
    head = Canvas(48, 48)
    miner_head(head, 6, 6, lamp_dx=0)           # lamp a bit right of centre: the 3D stamp sits top-left
    outline_alpha(head)
    paste(ch, head)
    paste(cv, ch)
    # crystal "3D" stamp in the top-left corner, over the hat
    badge_3d(cv, 9, 2, scale=2, extrude=2)
    sparkle(cv, 41, 37)
    sparkle(cv, 22, 44)
    # border: 1px dark frame so it reads on the HOME menu
    for x in range(48):
        cv.px(x, 0, (12, 8, 14)); cv.px(x, 47, (12, 8, 14))
        cv.px(0, x, (12, 8, 14)); cv.px(47, x, (12, 8, 14))
    return cv


# ================================================================ LOGO
def make_logo(transparent=False):
    W, H = 248, 156
    cv = Canvas(W, H)
    if not transparent:
        cave_backdrop(cv, seed=2, glow=(W // 2, 44, 124, (255, 210, 120)))
        # crystal glow behind the "3D"
        gx, gy, r = W // 2 + 80, 64, 46
        for y in range(cv.h):
            for x in range(cv.w):
                d = ((x - gx) ** 2 + (y - gy) ** 2) ** 0.5
                if d < r:
                    a = (int(60 * (1 - d / r)) // 12) * 12
                    if a > 0:
                        cv.px(x, y, (120, 210, 255, a))
        perspective_floor(cv, H - 34, (100, 78, 62), (40, 30, 30), seed=3)
        rock_frame(cv, thick=4, seed=4)
    # title: extruded gold, then the crystal 3D stamped next to HAVEN
    draw_title(cv, "MINER'S", W // 2 - 4, 9, 4, shadow=2, extrude=3)
    draw_title(cv, "HAVEN", W // 2 - 34, 44, 5, shadow=2, extrude=4)
    draw_title(cv, "3d", W // 2 + 76, 40, 6, ramp=CRYSTAL_RAMP, side=CRYSTAL_SIDE, shadow=2, extrude=6)
    # five world ores as 3D cubes on the floor, the miner next to them
    by = H - 22
    bx0 = 106
    if not transparent:
        for i, w in enumerate(WORLDS):
            ore_cube(cv, bx0 + i * 24, by - 12 + (i % 2) * 2, w, size=13, seed=i + 7)
    mlayer = Canvas(W, H)
    mlayer.sprite(MINER, MINER_PAL, bx0 - 66, by - 40, scale=2)
    mlayer.sprite(PICK, PICK_PAL, bx0 - 44, by - 46, scale=2)
    outline_alpha(mlayer)
    if not transparent:
        paste(cv, mlayer)
        for (x, y, b) in [(30, 22, True), (214, 12, True), (24, 70, False), (226, 100, False),
                          (bx0 + 5, by - 14, False), (bx0 + 53, by - 15, True), (bx0 + 101, by - 13, False)]:
            sparkle(cv, x, y, big=b)
    sparkle(cv, W // 2 + 60, 42, big=True)
    sparkle(cv, W // 2 + 104, 82)
    return cv


# ================================================================ BANNER 256x128
def make_banner():
    W, H = 256, 128
    cv = Canvas(W, H)
    cave_backdrop(cv, seed=8, glow=(W // 2, 34, 130, (255, 210, 120)))
    # five world strips in the floor, each running off into the distance
    ground = [(98, 76, 60), (120, 40, 44), (200, 214, 230), (70, 60, 80), (120, 100, 170)]
    seg = W // 5 + 1
    floor = Canvas(W, H)
    for i, g in enumerate(ground):
        strip = Canvas(W, H)
        perspective_floor(strip, H - 24, g, tuple(int(v * 0.45) for v in g), seed=6 + i, vx=W // 2)
        for y in range(H - 24, H):
            for x in range(i * seg, min(W, (i + 1) * seg)):
                floor.p[x, y] = strip.p[x, y]
    paste(cv, floor)
    rock_frame(cv, thick=3, seed=9)
    # crystal glow behind the 3D
    gx, gy, r = W // 2, 60, 40
    for y in range(cv.h):
        for x in range(cv.w):
            d = ((x - gx) ** 2 + (y - gy) ** 2) ** 0.5
            if d < r:
                a = (int(56 * (1 - d / r)) // 12) * 12
                if a > 0:
                    cv.px(x, y, (120, 210, 255, a))
    draw_title(cv, "MINER'S HAVEN", W // 2, 10, 3, shadow=2, gap=2, extrude=2)
    draw_title(cv, "3d", W // 2, 40, 5, ramp=CRYSTAL_RAMP, side=CRYSTAL_SIDE, shadow=2, extrude=5)
    # one ore cube per world sitting on its own strip
    by = H - 24
    for i, w in enumerate(WORLDS):
        x = i * seg + seg // 2 - 8
        if i == 0:
            x += 12
        ore_cube(cv, x, by - 12, w, size=14, seed=i + 20)
        sparkle(cv, x + 3, by - 17, big=(i % 2 == 0))
    # the miner, left of Haven's ore, mid-swing
    ml = Canvas(W, H)
    ml.sprite(MINER, MINER_PAL, 6, by - 42 + 2, scale=2)
    ml.sprite(PICK, PICK_PAL, 22, by - 44, scale=2)
    outline_alpha(ml)
    paste(cv, ml)
    for (x, y) in [(30, 30), (226, 26), (84, 52), (172, 56)]:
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
    logo.save(os.path.join(OUT, "logo.png"), 6)            # 1488x936 for sharing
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
