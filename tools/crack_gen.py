#!/usr/bin/env python3
"""Damage cracks for blocks -> source/blockart_cracks.c (both the 32x32 set for the
3D view and the 15x15 set for the bottom screen, drawn from the same crack lines).

    python3 tools/crack_gen.py            writes source/blockart_cracks.c

One set of crack lines grows out of the spot you hit. Every stage keeps all the
cracks of the stage before it and adds more: a chip, then long cracks, side
branches, links between them, wider gaps, and at last pieces falling out.
Letters: X = deep gap, x = crack, y = its lit lip, s = the hollow where a piece broke off.
"""
import math
import os
import random

STAGES = 7                       # = BLOCKART_CRACKS (source/blockart_layout.h)
SEED = 11


def walk(rnd, x, y, ang, length, wander):
    """A jagged line in 0..1 space: short straight bits, each turned a little."""
    pts, gone = [(x, y)], 0.0
    side = rnd.choice((-1, 1))
    while gone < length:
        step = min(rnd.uniform(0.05, 0.10), length - gone + 0.01)
        a = ang + side * rnd.uniform(0.25, 1.0) * wander
        side = -side
        x += math.cos(a) * step
        y += math.sin(a) * step
        gone += step
        pts.append((x, y))
    return pts


def lines():
    """(points, stage it starts at, stage it is finished at, stage it gets wide)"""
    rnd = random.Random(SEED)
    cx, cy, out = 0.47, 0.50, []
    mains = []
    # the long cracks: the first two are the ones you see from the first hit
    plan = [(0.45, 0.66, 0.6, 3.0, 5), (3.50, 0.62, 0.8, 3.4, 5), (2.25, 0.62, 2.0, 4.0, 6),
            (5.25, 0.62, 2.4, 4.4, 6), (1.40, 0.56, 3.2, 5.2, 7), (4.35, 0.58, 3.8, 5.8, 7)]
    for ang, length, s0, s1, wide in plan:
        p = walk(rnd, cx, cy, ang, length, 0.75)
        mains.append((ang, p))
        out.append((p, s0, s1, wide))
    # side branches off them
    for i, (ang, p) in enumerate(mains):
        for frac, turn in ((0.42, 0.9), (0.70, -1.0)):
            x, y = p[int(len(p) * frac)]
            s0 = max(plan[i][2] + 1.6, 2.4) + (0.8 if turn < 0 else 0)
            out.append((walk(rnd, x, y, ang + turn, rnd.uniform(0.16, 0.28), 0.6), s0, s0 + 1.4, 9))
    # links from one crack to the next: the block comes apart into pieces
    order = sorted(mains, key=lambda m: m[0])
    for ring, s0 in ((0.50, 4.2), (0.86, 5.4)):
        for i in range(len(order)):
            if ring > 0.8 and i % 2:
                continue
            a, b = order[i][1], order[(i + 1) % len(order)][1]
            (x0, y0), (x1, y1) = a[int((len(a) - 1) * ring)], b[int((len(b) - 1) * ring)]
            mid = (x0 + x1) / 2 + rnd.uniform(-0.04, 0.04), (y0 + y1) / 2 + rnd.uniform(-0.04, 0.04)
            s = s0 + rnd.uniform(0, 1.2)
            out.append(([(x0, y0), mid, (x1, y1)], s, s + 0.9, 9))
    return (cx, cy), out, order


def raster(n, stage, hd):
    (cx, cy), segs, order = lines()
    g = [["."] * n for _ in range(n)]

    def dot(x, y, c, over=".ysx"):
        if 0 <= x < n and 0 <= y < n and g[y][x] in over:
            g[y][x] = c

    # pieces that broke off: hollows between the cracks near the middle, and off the edge
    hollows = []
    if stage >= 6 and hd:
        hollows += [(1, 0.18, 0.50)]
    if stage >= 7 and hd:
        hollows += [(4, 0.18, 0.50), (2, 0.50, 0.86), (0, 0.50, 0.86)]
    for i, f0, f1 in hollows:
        a, b = order[i][1], order[(i + 1) % len(order)][1]
        def at(p, f):
            return p[min(len(p) - 1, int(round((len(p) - 1) * f)))]
        poly = [at(a, f0), at(a, (f0 + f1) / 2), at(a, f1), at(b, f1), at(b, (f0 + f1) / 2), at(b, f0)]
        for y in range(n):
            for x in range(n):
                px, py, inside = (x + 0.5) / n, (y + 0.5) / n, False
                for k in range(len(poly)):
                    (x0, y0), (x1, y1) = poly[k], poly[k - 1]
                    if (y0 > py) != (y1 > py) and px < (x1 - x0) * (py - y0) / (y1 - y0) + x0:
                        inside = not inside
                if inside:
                    dot(x, y, "s")
    # the chip where the pickaxe lands
    r = (0.042 + 0.006 * stage) * n if hd else 0.05 * n
    for y in range(n):
        for x in range(n):
            d = math.hypot((x + 0.5) - cx * n, ((y + 0.5) - cy * n) * 1.15)
            if d < r:
                dot(x, y, "X" if d < r * 0.62 else "x")
    for pts, s0, s1, wide in segs:
        if not hd and wide == 9 and 4.2 < s0 < 5.4: # (15 pixels: no room for the fine ones)
            continue
        grown = max(0.0, min(1.0, (stage + 0.5 - s0) / (s1 - s0)))
        if grown <= 0:
            continue
        total = sum(math.dist(pts[i], pts[i + 1]) for i in range(len(pts) - 1))
        gone = 0.0
        for i in range(len(pts) - 1):
            (x0, y0), (x1, y1) = pts[i], pts[i + 1]
            L = math.dist(pts[i], pts[i + 1])
            m = max(2, int(L * n * 3))
            for k in range(m):
                f = (gone + L * k / m) / total
                if f > grown:
                    break
                x, y = int((x0 + (x1 - x0) * k / m) * n), int((y0 + (y1 - y0) * k / m) * n)
                # near the middle a crack is a deep gap, its growing tip a thin line
                deep = f < grown - (0.45 if hd else 0.7)
                dot(x, y, "X" if deep else "x")
                if hd and stage >= wide - 1 and f < 0.25 + 0.25 * (stage - wide + 1):   # it opens up
                    if abs(x1 - x0) > abs(y1 - y0):
                        dot(x, y + 1, "x", ".ys")
                    else:
                        dot(x + 1, y, "x", ".ys")
            gone += L
    if hd:                                       # light catches the lower right edge of every gap
        for y in range(n - 1):
            for x in range(n - 1):
                if g[y + 1][x + 1] in ".s" and g[y][x] == "X" and (g[y + 1][x] in "Xx" or g[y][x + 1] in "Xx"):
                    g[y + 1][x + 1] = "y"
    return ["".join(r) for r in g]


def main():
    L = ["// GENERATED by tools/crack_gen.py - edit the generator and rerun.",
         "// How a block breaks down, stage by stage. Letters: X = deep gap, x = crack, y = lit lip, s = broken-off hollow.",
         '#include "blockart.h"', ""]
    for name, n, hd in (("CRACK_ART", 15, False), ("CRACK_HD", 32, True)):
        L.append("const char* const %s[BLOCKART_CRACKS][%d] = {" % (name, n))
        for s in range(1, STAGES + 1):
            L.append("    {")
            L += ['        "%s",' % r for r in raster(n, s, hd)]
            L.append("    },")
        L += ["};", ""]
    here = os.path.dirname(os.path.abspath(__file__))
    with open(os.path.join(here, "..", "source", "blockart_cracks.c"), "w") as f:
        f.write("\n".join(L[:-1]) + "\n")


if __name__ == "__main__":
    main()
