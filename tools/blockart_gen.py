#!/usr/bin/env python3
"""Generates source/blockart_data.c: a 15x15 pixel-art texture for every ore
and 16x16 tiling back-wall patterns (two variants) for every mine section.

    python3 tools/blockart_gen.py source/blockart_data.c

Each ore is drawn by a "style" function with its own seed, so every ore gets
its own layout. Hand edits are fine too: the output is plain text maps.

Ore map letters (colors are worked out in blockart.c from the ore color,
the ore's host rock color and its accent color):
  m host rock   n host rock dark   o host rock light   k very dark
  b ore color   d ore dark   x ore darkest   l ore light   h ore highlight
  a accent      A accent light
Back wall letters: 0-4 dark..light shades of the section palette, a/A glow.
Back walls are 64x64 and wrap at the edges; each dug-out cell shows the
16x16 piece under it, so the wall flows across neighboring cells.
"""
import math
import random
import sys

N = 15  # ore texture size (blocks are 16 px with a 1 px gap)
T = 64  # back wall size: each dug-out cell shows one 16x16 piece of it


class Grid:
    def __init__(self, fill, n=N):
        self.n = n
        self.g = [[fill] * n for _ in range(n)]

    def ok(self, x, y):
        return 0 <= x < self.n and 0 <= y < self.n

    def set(self, x, y, c):
        if self.ok(x, y):
            self.g[y][x] = c

    def get(self, x, y):
        return self.g[y][x] if self.ok(x, y) else None

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.set(xx, yy, c)

    def rows(self):
        return ["".join(r) for r in self.g]


def shade_mask(G, mask, body="b", top="l", bot="d", hi="h", shadow=None):
    """Paint a set of pixels as a lit lump: light top edge, dark bottom edge,
    one highlight pixel, optional shadow under it on the host rock."""
    for (x, y) in mask:
        c = body
        if (x, y - 1) not in mask:
            c = top
        elif (x, y + 1) not in mask or (x + 1, y) not in mask:
            c = bot
        G.set(x, y, c)
    if hi and mask:
        tx, ty = min(mask, key=lambda p: (p[1] + p[0] * 0.7))
        G.set(tx, ty, hi)
    if shadow:
        for (x, y) in mask:
            for (sx, sy) in ((x + 1, y + 1), (x, y + 1)):
                if (sx, sy) not in mask and G.get(sx, sy) in ("m", "o"):
                    G.set(sx, sy, shadow)


def speckle(G, rnd, chars, n, on=("m",)):
    for _ in range(n):
        x, y = rnd.randrange(G.n), rnd.randrange(G.n)
        if G.get(x, y) in on:
            G.set(x, y, rnd.choice(chars))


BLOBS = [
    [".##.", "####", ".##."],
    ["##.", "###", ".##"],
    [".#.", "###", "##."],
    ["###", "###"],
    [".##", "###", "##."],
    ["##", "##"],
    [".###.", "#####", ".###."],
    ["#..", "##.", "###"],
]


def place_blobs(G, rnd, count, shapes, body="b", top="l", bot="d", hi="h", shadow="n", margin=1):
    used = set()
    tries = 0
    placed = 0
    while placed < count and tries < 400:
        tries += 1
        shp = shapes[rnd.randrange(len(shapes))]
        h, w = len(shp), len(shp[0])
        x0 = rnd.randrange(margin, G.n - w - margin + 1)
        y0 = rnd.randrange(margin, G.n - h - margin + 1)
        mask = {(x0 + i, y0 + j) for j in range(h) for i in range(w) if shp[j][i] == "#"}
        grow = {(x + dx, y + dy) for (x, y) in mask for dx in (-1, 0, 1) for dy in (-1, 0, 1)}
        if grow & used:
            continue
        used |= mask
        shade_mask(G, mask, body, top, bot, hi, shadow)
        placed += 1


# ---------------------------------------------------------------- ore styles
def st_stone(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    for _ in range(7):
        w, h = rnd.choice([(3, 2), (2, 2), (4, 2), (2, 1), (3, 3)])
        x, y = rnd.randrange(0, N - w + 1), rnd.randrange(0, N - h + 1)
        G.rect(x, y, w, h, "d")
        G.rect(x, y, w, 1, "l")
    x, y = rnd.randrange(3, 11), rnd.randrange(3, 11)
    for i in range(5):
        G.set(x + i, y + (i % 2), "x")


def st_nuggets(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 18)
    shapes = [BLOBS[i] for i in ((0, 1, 2), (3, 4, 1), (6, 0, 5), (6, 0, 4))[seed % 4]]
    place_blobs(G, rnd, 5 if seed == 3 else 4, shapes)


def st_coal(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 14)
    place_blobs(G, rnd, 4, [["####", "####", ".##."], ["###", "###", "##."], [".###", "####"]], body="b", top="d", bot="x", hi="h", shadow="n")
    speckle(G, rnd, "h", 3, on=("b",))


def st_veins(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 16)
    mask = set()
    for band in range(2 if seed != 1 else 1):
        y = rnd.randrange(3, 12)
        for x in range(N):
            for t in range(2 if seed != 1 else 3):
                mask.add((x, y + t))
            y += rnd.choice([-1, 0, 0, 1])
            y = max(1, min(N - 3, y))
    if seed == 1:  # a branch
        x, y = rnd.randrange(4, 10), 0
        while y < N:
            mask.add((x, y)); mask.add((x + 1, y))
            y += 1; x += rnd.choice([-1, 0, 1])
    shade_mask(G, mask, hi="h", shadow="n")
    if seed == 0:  # copper patina
        for (x, y) in list(mask)[:: 5]:
            G.set(x, y, "a")
    if seed == 2:
        speckle(G, rnd, "A", 4, on=("b", "l"))


def st_flakes(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "n", 10)
    for _ in range(22):
        x, y = rnd.randrange(N - 2), rnd.randrange(N - 1)
        if rnd.random() < 0.5:
            G.set(x, y, "h"); G.set(x + 1, y, "l"); G.set(x + 2, y, "b"); G.set(x + 1, y + 1, "n")
        else:
            G.set(x, y, "h"); G.set(x, y + 1, "b"); G.set(x + 1, y + 1, "n")


def st_strata(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    pal = ["d", "b", "l", "b", "x", "b"]
    y = 0
    i = 0
    phase = rnd.random() * 6
    while y < N + 3:
        th = rnd.choice([1, 2, 2, 3])
        c = pal[i % len(pal)]
        for x in range(N):
            off = int(round(math.sin(x * 0.55 + phase) * 1.2))
            for t in range(th):
                G.set(x, y + t + off, c)
        y += th
        i += 1
    speckle(G, rnd, "h", 4, on=("l",))


def gem(G, cx, cy, r):
    for dy in range(-r, r + 1):
        w = r - abs(dy)
        for dx in range(-w, w + 1):
            x, y = cx + dx, cy + dy
            if dy < 0:
                c = "h" if dx < 0 else "l"
            elif dy == 0:
                c = "l" if dx < 0 else "b"
            else:
                c = "b" if dx < 0 else "d"
            G.set(x, y, c)
    for dy in range(-r - 1, r + 2):
        w = r + 1 - abs(dy)
        for dx in (-w, w):
            if G.get(cx + dx, cy + dy) in ("m", "n", "o"):
                G.set(cx + dx, cy + dy, "k")
    G.set(cx - 1, cy - r + 1 if r > 1 else cy, "h")


def st_gems(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 18)
    layouts = [[(5, 5, 3), (11, 10, 2), (4, 11, 1)], [(10, 4, 2), (5, 9, 3), (12, 12, 1)], [(7, 7, 4), (2, 2, 1), (12, 12, 1)]]
    for (x, y, r) in layouts[seed % 3]:
        gem(G, x, y, r)


def st_hex(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    for y in range(N):
        for x in range(N):
            row = y // 4
            xo = x + (2 if row % 2 else 0)
            if y % 4 == 0 or xo % 5 == 0:
                G.set(x, y, "d")
            elif y % 4 == 1 and xo % 5 in (1, 2):
                G.set(x, y, "l")
    speckle(G, rnd, "h", 4, on=("l",))


def st_glass(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    for _ in range(4):
        x, y = rnd.randrange(N), rnd.randrange(N)
        for i in range(rnd.randrange(3, 7)):
            G.set(x + i, y + i, "h" if i < 2 else "l")
    for _ in range(3):  # conchoidal arcs
        cx, cy, r = rnd.randrange(N), rnd.randrange(N), rnd.randrange(3, 6)
        for a in range(0, 90, 12):
            G.set(int(cx + r * math.cos(math.radians(a + 180))), int(cy + r * math.sin(math.radians(a + 180))), "d")
    G.rect(0, N - 3, 4, 3, "x")
    for _ in range(3):
        x, y = rnd.randrange(N - 3), rnd.randrange(N - 3)
        G.rect(x, y, 3, 2, "l"); G.set(x, y, "h")
    if seed == 1:
        speckle(G, rnd, "aA", 14, on=("b", "d"))


def st_shards(G, rnd, seed):
    G.rect(0, 0, N, N, "n")
    speckle(G, rnd, "km", 14, on=("n",))
    xs = [[1, 5, 9, 12], [0, 4, 8, 11], [2, 6, 10]][seed % 3]
    for x in xs:
        h = rnd.randrange(6, 14)
        top = N - h
        for y in range(top, N):
            G.set(x, y, "h" if y < top + 3 else "l")
            G.set(x + 1, y, "b")
            G.set(x + 2, y, "d")
        G.set(x, top - 1, "h"); G.set(x + 1, top - 1, "l")
        G.set(x + 1, top - 2, "h")
        G.set(x + 2, top - 1, "k")


def st_metal(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    for y in range(2, N - 2, 3):
        x = rnd.randrange(0, 5)
        G.rect(x, y, rnd.randrange(5, 10), 1, "l")
    for (x, y) in ((1, 1), (N - 3, 1), (1, N - 3), (N - 3, N - 3)):
        G.set(x, y, "h"); G.set(x + 1, y, "l"); G.set(x, y + 1, "d"); G.set(x + 1, y + 1, "x")
    if seed == 1:  # star stamp
        for (x, y) in [(7, 4), (7, 5), (6, 6), (7, 6), (8, 6), (4, 7), (5, 7), (6, 7), (7, 7), (8, 7), (9, 7), (10, 7),
                       (6, 8), (7, 8), (8, 8), (5, 9), (6, 9), (8, 9), (9, 9), (5, 10), (9, 10)]:
            G.set(x, y, "A")
    if seed == 2:  # frost rime dripping off the top
        G.rect(0, 0, N, 2, "A")
        for x in range(0, N, 2):
            for y in range(2, 2 + rnd.randrange(1, 5)):
                G.set(x, y, "a")
    if seed == 0:  # bolt seam
        G.rect(0, 7, N, 1, "d"); G.rect(0, 8, N, 1, "h")


def st_cubes(G, rnd, seed):
    G.rect(0, 0, N, N, "x")
    for row, y in enumerate(range(0, N, 4)):
        for x in range(-2 if row % 2 else 0, N, 4):
            G.rect(x, y, 3, 1, "h")
            G.rect(x, y + 1, 2, 2, "b")
            G.set(x + 2, y + 1, "d"); G.set(x + 2, y + 2, "d")
            G.set(x, y + 1, "l")


def st_glow(G, rnd, seed):
    G.rect(0, 0, N, N, "n")
    speckle(G, rnd, "mk", 20, on=("n",))
    c = N // 2
    if seed == 2:  # luminite: many small glowing dots
        for _ in range(6):
            x, y = rnd.randrange(2, N - 2), rnd.randrange(2, N - 2)
            for (dx, dy) in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                G.set(x + dx, y + dy, "b")
            G.set(x, y, "A")
        return
    for y in range(N):
        for x in range(N):
            d = math.hypot(x - c, y - c)
            if d < 1.2:
                G.set(x, y, "h")
            elif d < 2.6:
                G.set(x, y, "A")
            elif d < 4.0:
                G.set(x, y, "l")
            elif d < 5.4:
                G.set(x, y, "b" if seed == 0 or (math.atan2(y - c, x - c) * 3 / math.pi) % 2 < 1 else "n")
            elif d < 6.4 and (x + y) % 2 == 0:
                G.set(x, y, "d")


def st_scales(G, rnd, seed):
    G.rect(0, 0, N, N, "x")
    for row, y in enumerate(range(-1, N, 3)):
        for x in range(-2 if row % 2 else 0, N, 4):
            G.rect(x + 1, y, 2, 1, "h")
            G.set(x, y + 1, "l"); G.rect(x + 1, y + 1, 2, 1, "b"); G.set(x + 3, y + 1, "d")
            G.set(x, y + 2, "b"); G.rect(x + 1, y + 2, 2, 1, "d"); G.set(x + 3, y + 2, "x")
    speckle(G, rnd, "A", 3, on=("b",))


RUNES = [
    ["..#..", ".###.", "#.#.#", "..#..", "..#..", ".#.#.", "#...#"],
    ["#####", "#...#", "..#..", ".###.", "..#..", "#...#", "#####"],
    ["..#..", ".#.#.", "#...#", ".#.#.", "..#..", ".#.#.", "#...#"],
]


def st_rune(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    G.rect(2, 2, 11, 11, "d")
    G.rect(3, 3, 9, 9, "b")
    G.rect(2, 2, 11, 1, "x"); G.rect(2, 12, 11, 1, "l")
    r = RUNES[seed % 3]
    for j, line in enumerate(r):
        for i, ch in enumerate(line):
            if ch == "#":
                G.set(5 + i, 4 + j, "A")
                for (dx, dy) in ((1, 0), (0, 1)):
                    if G.get(5 + i + dx, 4 + j + dy) == "b":
                        G.set(5 + i + dx, 4 + j + dy, "a")
    speckle(G, rnd, "h", 3, on=("b",))


def st_ice(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    speckle(G, rnd, "l", 26, on=("b",))
    speckle(G, rnd, "d", 10, on=("b",))
    for _ in range(5):
        x, y = rnd.randrange(N), rnd.randrange(N)
        dx, dy = rnd.choice([(1, 1), (1, -1), (-1, 1), (1, 0), (0, 1)])
        for i in range(rnd.randrange(4, 9)):
            G.set(x, y, "h")
            x += dx if rnd.random() < 0.8 else 0
            y += dy if rnd.random() < 0.8 else 0
    G.rect(0, 0, 3, 1, "A"); G.rect(0, 0, 1, 3, "A"); G.set(1, 1, "A")
    G.rect(N - 3, N - 1, 3, 1, "A"); G.rect(N - 1, N - 3, 1, 3, "A")
    if seed == 1:  # deep frozen core
        c = N // 2
        for dy in range(-3, 4):
            w = 3 - abs(dy)
            for dx in range(-w, w + 1):
                G.set(c + dx, c + dy, "a" if abs(dx) + abs(dy) < 3 else "d")
        G.set(c - 1, c - 1, "h")


def st_mycel(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 18)
    for _ in range(5):
        x, y = rnd.randrange(N), rnd.randrange(N)
        for i in range(10):
            G.set(x, y, "h")
            if rnd.random() < 0.5:
                x += rnd.choice([-1, 1])
            else:
                y += rnd.choice([-1, 1])
        G.set(x, y, "l")
    place_blobs(G, rnd, 2, [BLOBS[5], [".#.", "###"]], hi=None, shadow=None)


def st_spots(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    speckle(G, rnd, "l", 10, on=("b",))
    spots = [(3, 3), (10, 2), (7, 7), (2, 10), (11, 10), (6, 13)]
    for (x, y) in spots:
        x += rnd.randrange(-1, 2); y += rnd.randrange(-1, 2)
        G.rect(x - 1, y, 3, 1, "A"); G.set(x, y - 1, "A"); G.set(x, y + 1, "a")
        G.set(x - 1, y - 1, "h") if seed else None
    G.rect(0, N - 1, N, 1, "d")


def st_bubbles(G, rnd, seed):
    G.rect(0, 0, N, N, "d")
    speckle(G, rnd, "x", 16, on=("d",))
    for _ in range(6 if seed == 0 else 9):
        x, y = rnd.randrange(1, N - 2), rnd.randrange(1, N - 2)
        r = rnd.choice([1, 1, 2]) if seed == 0 else 1
        if r == 1:
            G.set(x, y - 1, "l"); G.set(x - 1, y, "l"); G.set(x + 1, y, "b"); G.set(x, y + 1, "b"); G.set(x, y, "a")
            G.set(x - 1, y - 1, "h")
        else:
            for a in range(0, 360, 30):
                G.set(int(round(x + 2 * math.cos(math.radians(a)))), int(round(y + 2 * math.sin(math.radians(a)))), "l" if a > 150 and a < 300 else "b")
            G.set(x - 1, y - 1, "h"); G.set(x, y, "a")


def st_drips(G, rnd, seed):
    G.rect(0, 0, N, N, "n")
    speckle(G, rnd, "km", 16, on=("n",))
    G.rect(0, 0, N, 3, "b")
    G.rect(0, 0, N, 1, "l")
    for x in range(N):
        if rnd.random() < 0.55:
            L = rnd.randrange(2, 10)
            for y in range(3, 3 + L):
                G.set(x, y, "b")
            G.set(x, 3 + L, "A")
            G.set(x, 2 + L, "l")
    speckle(G, rnd, "A", 4, on=("n", "m"))


def st_flower(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    speckle(G, rnd, "no", 18)
    for (cx, cy, big) in ((5, 5, True), (11, 11, False), (11, 3, False)):
        if big:
            for (dx, dy) in ((0, -2), (0, -1), (-1, -2), (1, -2), (0, 2), (0, 1), (-1, 2), (1, 2), (-2, 0), (-1, 0), (-2, -1), (-2, 1), (2, 0), (1, 0), (2, -1), (2, 1)):
                G.set(cx + dx, cy + dy, "b")
            for (dx, dy) in ((-1, -2), (-2, -1), (1, -2)):
                G.set(cx + dx, cy + dy, "l")
            G.set(cx, cy, "A"); G.set(cx + 1, cy + 1, "a")
            for y in range(cy + 3, N):
                G.set(cx, y, "o")
        else:
            for (dx, dy) in ((0, -1), (-1, 0), (1, 0), (0, 1)):
                G.set(cx + dx, cy + dy, "b")
            G.set(cx, cy, "A"); G.set(cx - 1, cy - 1, "l")


def st_stars(G, rnd, seed):
    G.rect(0, 0, N, N, "m")
    for _ in range(4):
        x, y = rnd.randrange(N), rnd.randrange(N)
        G.rect(x, y, rnd.randrange(2, 5), rnd.randrange(1, 3), "n")
    if seed == 1:  # spiral galaxy
        c = N / 2 - 0.5
        for i in range(60):
            t = i * 0.2
            r = 0.8 + t * 0.9
            for arm in (0, math.pi):
                x = int(round(c + r * math.cos(t + arm)))
                y = int(round(c + r * math.sin(t + arm) * 0.7))
                G.set(x, y, "b" if r > 3 else "l")
        G.set(int(c), int(c), "h"); G.set(int(c) + 1, int(c), "h")
    speckle(G, rnd, "bdl", 14, on=("m", "n"))
    speckle(G, rnd, "h", 4, on=("m", "n"))
    sx, sy = (10, 4) if seed == 0 else (3, 11)
    for i in range(-2, 3):
        G.set(sx + i, sy, "l" if i else "h"); G.set(sx, sy + i, "l" if i else "h")
    G.set(sx - 1, sy - 1, "b"); G.set(sx + 1, sy + 1, "b"); G.set(sx + 1, sy - 1, "b"); G.set(sx - 1, sy + 1, "b")


def st_sun(G, rnd, seed):
    G.rect(0, 0, N, N, "d")
    c = N // 2
    for k in range(16):
        a = k * math.pi / 8
        L = 7 if k % 2 == 0 else 5
        for r in range(3, L + 1):
            G.set(int(round(c + r * math.cos(a))), int(round(c + r * math.sin(a))), "b" if r < L else "l")
    for y in range(N):
        for x in range(N):
            d = math.hypot(x - c, y - c)
            if d < 3.3:
                G.set(x, y, "h" if d < 1.6 else "l")
            elif d > 7.5:
                G.set(x, y, "x")


def st_crater(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    speckle(G, rnd, "ld", 24, on=("b",))
    for (cx, cy, r) in ((5, 5, 3), (11, 10, 2), (3, 12, 1), (12, 3, 1)):
        for y in range(cy - r - 1, cy + r + 2):
            for x in range(cx - r - 1, cx + r + 2):
                d = math.hypot(x - cx, y - cy)
                if d <= r - 0.3:
                    G.set(x, y, "d" if (x - cx) + (y - cy) < 0 else "x" if r > 2 and d < 1.3 else "d")
                elif d <= r + 0.8:
                    G.set(x, y, "x" if (x - cx) + (y - cy) < -0.5 else "h")
    G.set(4, 4, "x")


STYLES = {f.__name__[3:]: f for f in [st_stone, st_nuggets, st_coal, st_veins, st_flakes, st_strata, st_gems, st_hex,
                                       st_glass, st_shards, st_metal, st_cubes, st_glow, st_scales, st_rune, st_ice,
                                       st_mycel, st_spots, st_bubbles, st_drips, st_flower, st_stars, st_sun, st_crater]}

# Ore list (same order as the enum in main.c). name, style, seed, host rock rgb, accent rgb
ORES = [
    ("Dirt",       "stone",   0, (60, 40, 25),    (60, 40, 25)),
    ("Stone",      "stone",   1, (120, 120, 120), (160, 160, 160)),
    ("Coal",       "coal",    0, (112, 110, 112), (180, 180, 190)),
    ("Iron",       "nuggets", 0, (118, 112, 106), (240, 220, 200)),
    ("Copper",     "veins",   0, (110, 98, 86),   (90, 190, 150)),
    ("Tin",        "flakes",  0, (92, 96, 104),   (240, 245, 255)),
    ("Lead",       "strata",  0, (70, 72, 90),    (150, 155, 190)),
    ("Ardite",     "veins",   2, (72, 34, 32),    (255, 140, 110)),
    ("Gold",       "nuggets", 3, (112, 96, 70),   (255, 250, 200)),
    ("Diamond",    "gems",    0, (78, 78, 88),    (220, 255, 255)),
    ("Cobalt",     "hex",     0, (30, 40, 90),    (140, 180, 255)),
    ("Obsidian",   "glass",   0, (30, 16, 50),    (150, 110, 220)),
    ("Quartz",     "shards",  0, (96, 90, 88),    (255, 255, 255)),
    ("Titanium",   "metal",   0, (90, 94, 110),   (220, 230, 255)),
    ("Osmium",     "cubes",   0, (40, 70, 80),    (200, 250, 255)),
    ("Uranium",    "glow",    0, (52, 60, 46),    (220, 255, 150)),
    ("Draconium",  "scales",  0, (70, 20, 60),    (255, 170, 240)),
    ("Mithril",    "rune",    0, (60, 80, 120),   (210, 240, 255)),
    ("Adamantite", "veins",   1, (34, 44, 40),    (170, 255, 200)),
    ("Plutonium",  "glow",    1, (66, 48, 44),    (255, 230, 200)),
    ("Starmetal",  "metal",   1, (120, 120, 70),  (255, 255, 220)),
    ("Voidstone",  "glass",   1, (14, 6, 30),     (210, 130, 255)),
    ("Eternium",   "rune",    1, (110, 110, 130), (255, 225, 120)),
    ("Frostite",   "ice",     0, (120, 160, 190), (250, 255, 255)),
    ("Glacium",    "shards",  1, (50, 80, 110),   (230, 250, 255)),
    ("Cryolite",   "gems",    1, (130, 170, 200), (255, 255, 255)),
    ("Rimesteel",  "metal",   2, (80, 90, 120),   (235, 250, 255)),
    ("Aurorium",   "strata",  1, (40, 90, 80),    (190, 140, 255)),
    ("Everfrost",  "ice",     1, (40, 60, 130),   (20, 40, 150)),
    ("Mycelite",   "mycel",   0, (96, 72, 52),    (255, 250, 235)),
    ("Sporite",    "spots",   0, (70, 90, 40),    (250, 255, 215)),
    ("Venomite",   "bubbles", 0, (40, 70, 20),    (230, 255, 120)),
    ("Luminite",   "glow",    2, (70, 92, 56),    (250, 255, 200)),
    ("Toxium",     "drips",   0, (32, 50, 28),    (220, 255, 160)),
    ("Bloomstone", "flower",  0, (96, 80, 92),    (255, 235, 120)),
    ("Astralite",  "stars",   0, (58, 48, 120),   (255, 255, 255)),
    ("Solarium",   "sun",     0, (90, 60, 20),    (255, 255, 220)),
    ("Lunarite",   "crater",  0, (110, 115, 130), (255, 255, 255)),
    ("Cosmium",    "stars",   1, (14, 8, 40),     (255, 230, 255)),
    ("Nebulite",   "swirl",   0, (60, 24, 70),    (130, 210, 255)),
    ("Celestium",  "rune",    2, (130, 120, 90),  (255, 190, 70)),
]


def st_swirl(G, rnd, seed):
    G.rect(0, 0, N, N, "b")
    ang = 0.7 + seed * 0.9
    for y in range(N):
        for x in range(N):
            v = (x * math.cos(ang) + y * math.sin(ang)) * 0.75 + math.sin(y * 0.6 + x * 0.25) * 1.6
            k = int(math.floor(v)) % 5
            G.set(x, y, "dbaAl"[k] if k != 4 else "b")
    speckle(G, rnd, "h", 5, on=("A",))


STYLES["swirl"] = st_swirl


def make_ore(i, name, style, seed):
    rnd = random.Random(i * 7919 + seed * 31 + 12345)
    G = Grid("m")
    STYLES[style](G, rnd, seed)
    return G.rows()


# Damage cracks (drawn darker as a block loses health): 3 stages
def make_cracks():
    rnd = random.Random(99)
    stages = []
    G = Grid(".")
    paths = [((7, 7), [(1, 1), (1, 0), (1, 1), (0, 1), (1, 1), (1, 0)]),
             ((7, 7), [(-1, -1), (-1, 0), (-1, -1), (0, -1), (-1, -1)]),
             ((7, 7), [(1, -1), (1, -1), (0, -1), (1, -1), (1, 0), (1, -1)]),
             ((7, 7), [(-1, 1), (0, 1), (-1, 1), (-1, 1), (0, 1), (-1, 0)]),
             ((3, 4), [(1, 0), (1, 1), (0, 1)]), ((10, 11), [(1, 0), (0, 1), (1, 1)])]
    for st, n in ((0, 2), (1, 4), (2, 6)):
        for (start, steps) in paths[:n]:
            x, y = start
            G.set(x, y, "x")
            for (dx, dy) in steps:
                x += dx; y += dy
                G.set(x, y, "x")
        stages.append(G.rows())
    return stages


# ---------------------------------------------------------------- back walls
# Sections (match mineSection() in blockart.c):
SECTIONS = [
    # name, palette 0..4 (dark..light), glow a, glow A, painter
    ("Topsoil",          [(22, 14, 8), (34, 22, 13), (44, 30, 18), (58, 40, 24), (74, 52, 32)], (120, 80, 40), (150, 110, 60), "topsoil"),
    ("Stone Layer",      [(16, 16, 20), (26, 26, 31), (34, 34, 40), (44, 44, 52), (58, 58, 66)], (180, 140, 80), (255, 200, 110), "bricks"),
    ("Crystal Caverns",  [(8, 6, 20), (16, 12, 32), (24, 18, 44), (34, 28, 60), (46, 40, 80)], (70, 160, 200), (150, 240, 255), "crystal"),
    ("Magma Depths",     [(14, 6, 4), (24, 10, 8), (34, 16, 12), (46, 22, 16), (58, 30, 22)], (200, 70, 10), (255, 160, 40), "basalt"),
    ("Crimson Depths",   [(14, 2, 4), (24, 4, 6), (34, 8, 10), (48, 12, 16), (64, 20, 24)], (150, 20, 30), (230, 60, 70), "veins"),
    ("The Void",         [(3, 1, 8), (7, 3, 15), (12, 6, 24), (18, 10, 34), (26, 16, 46)], (110, 60, 170), (210, 150, 255), "void"),
    ("Frozen Deep",      [(10, 18, 28), (16, 28, 42), (24, 40, 58), (34, 54, 76), (48, 72, 98)], (120, 180, 220), (210, 240, 255), "icebricks"),
    ("Glacier Heart",    [(4, 10, 30), (8, 18, 46), (14, 28, 64), (22, 40, 84), (34, 58, 110)], (80, 150, 230), (170, 230, 255), "glacier"),
    ("Fungal Hollows",   [(8, 12, 6), (14, 20, 10), (20, 28, 14), (28, 38, 20), (38, 50, 26)], (130, 120, 90), (210, 200, 170), "mycel"),
    ("Toxic Bloom",      [(4, 10, 6), (8, 16, 10), (12, 24, 14), (18, 32, 20), (24, 42, 26)], (60, 200, 80), (170, 255, 120), "glowshroom"),
    ("Celestial Rift",   [(3, 3, 12), (6, 6, 20), (10, 10, 30), (16, 15, 42), (24, 22, 56)], (160, 160, 230), (255, 255, 255), "starsky"),
    ("Starforge",        [(8, 4, 16), (16, 8, 30), (26, 12, 44), (38, 20, 58), (54, 30, 76)], (200, 160, 70), (255, 230, 140), "nebula"),
]


class Tile(Grid):
    def __init__(self, fill):
        super().__init__(fill, T)

    def set(self, x, y, c):  # tiles wrap so neighbors line up
        self.g[y % T][x % T] = c

    def get(self, x, y):
        return self.g[y % T][x % T]

    def rect(self, x, y, w, h, c):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                self.set(xx, yy, c)


def walk(G, rnd, x, y, n, c, wiggle=0.35, dx=0, dy=1, side=None):
    """A wandering 1px line (roots, cracks, veins, threads)."""
    for i in range(n):
        G.set(x, y, c)
        if side:
            G.set(x + 1, y, side)
        if rnd.random() < wiggle:
            if dy:
                x += rnd.choice([-1, 1])
            else:
                y += rnd.choice([-1, 1])
        else:
            x += dx; y += dy
    return x, y


def noise_fill(G, rnd, chars, n):
    for _ in range(n):
        G.set(rnd.randrange(T), rnd.randrange(T), rnd.choice(chars))


def bw_topsoil(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "02", 420)
    for _ in range(26):  # pebbles
        x, y = rnd.randrange(T), rnd.randrange(T)
        w = rnd.randrange(2, 5)
        G.rect(x, y, w, 2, "3"); G.rect(x, y, w - 1, 1, "4"); G.set(x + w - 1, y + 1, "2"); G.rect(x, y + 2, w, 1, "0")
    for _ in range(4):  # roots hanging down, with side shoots
        x, y = rnd.randrange(T), rnd.randrange(T)
        x, y = walk(G, rnd, x, y, rnd.randrange(20, 40), "a", 0.3, side="0")
        for _ in range(3):
            walk(G, rnd, x + rnd.randrange(-6, 6), y - rnd.randrange(4, 18), rnd.randrange(4, 9), "a", 0.5, dx=rnd.choice([-1, 1]), dy=0)
    for _ in range(3):  # a buried bone / worm
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x, y, 4, 1, "A"); G.set(x - 1, y - 1, "A"); G.set(x + 4, y + 1, "A")


def bw_bricks(G, rnd):
    G.rect(0, 0, T, T, "2")
    noise_fill(G, rnd, "13", 300)
    y = 0
    row = 0
    while y < T:  # rough stone courses of varying size
        h = 8
        x = rnd.randrange(8)
        while x < T + 8:
            w = rnd.randrange(8, 16)
            G.rect(x, y, 1, h, "0")
            G.rect(x + 1, y + 1, w - 2, 1, "3")
            G.rect(x + 1, y + h - 2, w - 2, 1, "1")
            if rnd.random() < 0.3:
                G.rect(x + 2, y + 3, w - 4, h - 5, rnd.choice("13"))
            x += w
        G.rect(0, y, T, 1, "0")
        y += h
        row += 1
    for _ in range(4):  # cracks
        walk(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.randrange(6, 14), "0", 0.5)
    for _ in range(2):  # moss
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(6):
            G.set(x + rnd.randrange(-2, 3), y + rnd.randrange(0, 2), "a")


def bw_crystal(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "02", 500)
    for _ in range(10):  # rock lumps
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x, y, rnd.randrange(4, 9), rnd.randrange(2, 4), "2"); G.rect(x, y, 4, 1, "3")
    for _ in range(5):  # crystal clusters
        x, y = rnd.randrange(T), rnd.randrange(T)
        for dx, h in ((-2, 3), (0, 6), (2, 4), (4, 2)):
            for i in range(h):
                G.set(x + dx, y - i, "a" if i < h - 1 else "A")
            G.set(x + dx + 1, y - h + 2, "4")
        G.rect(x - 3, y + 1, 9, 1, "0")
    noise_fill(G, rnd, "A", 10)


def bw_basalt(G, rnd):
    G.rect(0, 0, T, T, "2")
    x = 0
    while x < T:  # basalt columns with cracked joints
        w = rnd.randrange(5, 9)
        G.rect(x, 0, 1, T, "0"); G.rect(x + 1, 0, 1, T, "3")
        y = rnd.randrange(8)
        while y < T:
            G.rect(x, y, w, 1, "1"); G.rect(x, y + 1, w, 1, "3")
            y += rnd.randrange(8, 16)
        x += w
    for _ in range(3):  # glowing cracks
        walk(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.randrange(14, 30), "a", 0.45, side=None)
    noise_fill(G, rnd, "A", 14)


def bw_veins(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "023", 420)
    for _ in range(5):
        x, y = walk(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.randrange(20, 40), "a", 0.4, dx=1, dy=0)
        walk(G, rnd, x, y, 8, "a", 0.4)
    for _ in range(4):  # blisters
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x, y, 3, 3, "4"); G.set(x + 1, y + 1, "A"); G.rect(x, y + 3, 3, 1, "0")


def bw_void(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise_fill(G, rnd, "12", 360)
    for _ in range(3):  # faint swirls
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        for i in range(60):
            a = i * 0.25
            r = 1 + i * 0.22
            G.set(int(cx + r * math.cos(a)), int(cy + r * math.sin(a)), "3" if i % 4 else "4")
    noise_fill(G, rnd, "a", 14)
    noise_fill(G, rnd, "A", 6)


def bw_icebricks(G, rnd):
    G.rect(0, 0, T, T, "2")
    noise_fill(G, rnd, "13", 260)
    for row in range(T // 8):  # packed ice blocks
        y = row * 8
        G.rect(0, y, T, 1, "4"); G.rect(0, y + 7, T, 1, "0")
        x = rnd.randrange(12)
        while x < T + 12:
            G.rect(x, y, 1, 8, "1")
            G.rect(x + 2, y + 2, rnd.randrange(2, 6), 1, "3")
            x += rnd.randrange(10, 18)
    for _ in range(6):  # icicles hanging from the joints
        x, y = rnd.randrange(T), rnd.randrange(T // 8) * 8 + 8
        for i in range(rnd.randrange(3, 6)):
            G.set(x, y + i, "a")
        G.set(x, y + 5, "A")
    noise_fill(G, rnd, "A", 10)


def bw_glacier(G, rnd):
    G.rect(0, 0, T, T, "1")
    for y in range(T):  # big diagonal ice facets
        for x in range(T):
            k = (x + y * 2) % 32
            if k < 10:
                G.set(x, y, "2")
            elif k == 10:
                G.set(x, y, "4")
            elif k > 26:
                G.set(x, y, "0")
    for _ in range(5):
        walk(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.randrange(8, 16), "3", 0.5, dx=1, dy=1)
    for _ in range(12):  # frozen bubbles
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.set(x, y, "a"); G.set(x + 1, y, "a"); G.set(x, y - 1, "A")
    for _ in range(2):  # something frozen in the ice: a fish
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x, y, 4, 2, "a"); G.set(x + 4, y - 1, "a"); G.set(x + 4, y + 2, "a"); G.set(x + 1, y, "A")


def bw_mycel(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "023", 460)
    for _ in range(8):
        walk(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.randrange(12, 30), "a", 0.5)
    for _ in range(7):  # little mushrooms
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x - 1, y, 3, 1, "A"); G.set(x, y - 1, "A"); G.set(x, y + 1, "4"); G.set(x, y + 2, "4")


def bw_glowshroom(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "02", 420)
    for _ in range(4):  # hanging vines with glowing buds
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(16, 36)):
            G.set(x, y + i, "3")
            if i % 5 == 2:
                G.set(x + 1, y + i, "a")
            if rnd.random() < 0.25:
                x += rnd.choice([-1, 1])
    for _ in range(4):  # glowing toadstools
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.rect(x - 2, y, 5, 1, "a"); G.rect(x - 1, y - 1, 3, 1, "A"); G.set(x, y + 1, "4"); G.set(x, y + 2, "4")
    noise_fill(G, rnd, "A", 24)


def bw_starsky(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise_fill(G, rnd, "02", 200)
    for _ in range(4):  # nebula haze
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(40):
            G.set(x + rnd.randrange(-6, 7), y + rnd.randrange(-3, 4), "2")
    noise_fill(G, rnd, "a", 40)
    for _ in range(6):  # bright stars
        x, y = rnd.randrange(T), rnd.randrange(T)
        G.set(x, y, "A")
        if rnd.random() < 0.5:
            G.set(x - 1, y, "a"); G.set(x + 1, y, "a"); G.set(x, y - 1, "a"); G.set(x, y + 1, "a")


def bw_nebula(G, rnd):
    G.rect(0, 0, T, T, "1")
    ph = rnd.random() * 6
    for y in range(T):
        for x in range(T):
            v = math.sin(x * 2 * math.pi / T * 2 + ph) + math.sin((y * 2 + x) * 2 * math.pi / T + ph * 2) + math.sin(y * 2 * math.pi / T * 3)
            if v > 1.6: G.set(x, y, "4")
            elif v > 0.9: G.set(x, y, "3")
            elif v > 0.1: G.set(x, y, "2")
            elif v < -1.6: G.set(x, y, "0")
    for _ in range(3):  # constellations
        pts = [(rnd.randrange(T), rnd.randrange(T))]
        for _ in range(3):
            px, py = pts[-1]
            pts.append((px + rnd.randrange(-14, 15), py + rnd.randrange(-14, 15)))
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            n = max(abs(bx - ax), abs(by - ay), 1)
            for i in range(1, n):
                if i % 2 == 0:
                    G.set(ax + (bx - ax) * i // n, ay + (by - ay) * i // n, "a")
        for (x, y) in pts:
            G.set(x, y, "A")
    noise_fill(G, rnd, "a", 20)


PAINTERS = {f.__name__[3:]: f for f in [bw_topsoil, bw_bricks, bw_crystal, bw_basalt, bw_veins, bw_void, bw_icebricks,
                                         bw_glacier, bw_mycel, bw_glowshroom, bw_starsky, bw_nebula]}


def make_backwalls():
    out = []
    for si, (name, pal, a, A, painter) in enumerate(SECTIONS):
        rnd = random.Random(si * 101 + 5)
        G = Tile("1")
        PAINTERS[painter](G, rnd)
        out.append(G.rows())
    return out


def c_rgb(t):
    return "{ %d, %d, %d }" % t


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "blockart_data.c"
    L = []
    L.append("// GENERATED by tools/blockart_gen.py - edit the generator (or the maps by hand) and rerun.")
    L.append("// Ore textures (15x15) and mine back walls (16x16 tiles). Letters are explained in the generator.")
    L.append('#include "blockart.h"')
    L.append("")
    L.append("const OreArt ORE_ART[ORE_ART_COUNT] = {")
    for i, (name, style, seed, host, acc) in enumerate(ORES):
        rows = make_ore(i, name, style, seed)
        L.append("    { // %s (%s)" % (name, style))
        L.append("      %s, %s, {" % (c_rgb(host), c_rgb(acc)))
        for r in rows:
            L.append('        "%s",' % r)
        L.append("    } },")
    L.append("};")
    L.append("")
    L.append("const char* const CRACK_ART[3][15] = {")
    for st in make_cracks():
        L.append("    {")
        for r in st:
            L.append('        "%s",' % r)
        L.append("    },")
    L.append("};")
    L.append("")
    L.append("const BackWallArt BACKWALL_ART[NUM_SECTIONS] = {")
    walls = make_backwalls()
    for (name, pal, a, A, painter), rows in zip(SECTIONS, walls):
        L.append("    { // %s" % name)
        L.append('      "%s", { %s }, %s, %s, {' % (name, ", ".join(c_rgb(p) for p in pal), c_rgb(a), c_rgb(A)))
        for r in rows:
            L.append('        "%s",' % r)
        L.append("    } },")
    L.append("};")
    open(out, "w").write("\n".join(L) + "\n")
    print("wrote", out, len(ORES), "ores,", len(SECTIONS), "sections")


if __name__ == "__main__":
    main()
