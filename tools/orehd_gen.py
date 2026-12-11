#!/usr/bin/env python3
"""HD ore textures (32x32) for Miner's Haven 3D. Writes source/blockart_hd.c.

    python3 tools/orehd_gen.py source/blockart_hd.c [preview.png]

Every ore keeps its old look (same style as tools/blockart_gen.py: nuggets,
gems, veins, runes...) but is drawn at twice the size with real lighting:
each style builds a material map and a height map, the height map is lit
from the top left, and the light is cut into palette letters. The colors
are worked out at runtime in blockart.c from the ore color (world-tinted),
the ore's host rock and its accent color, so a world tint still applies.

Letters:
  0-5  host rock, dark .. light         k  deep crevice (near black)
  a-g  ore, darkest .. near white       u v w  accent: dark, base, glowing
  z    white glint
"""
import math
import random
import sys

import numpy as np

sys.path.insert(0, __file__.rsplit("/", 1)[0])
from blockart_gen import ORES  # noqa: E402  (same order / host / accent colors)

S = 32
LX, LY, LZ = -0.55, -0.62, 0.56
_l = math.sqrt(LX * LX + LY * LY + LZ * LZ)
LX, LY, LZ = LX / _l, LY / _l, LZ / _l

HOST, ORE, ACC, CREV, GLINT = 0, 1, 2, 3, 4


def value_noise(rnd, cells, size=S):
    g = np.array([[rnd.random() for _ in range(cells + 1)] for _ in range(cells + 1)])
    out = np.zeros((size, size))
    for y in range(size):
        fy = y / size * cells
        y0 = int(fy); ty = fy - y0
        ty = ty * ty * (3 - 2 * ty)
        for x in range(size):
            fx = x / size * cells
            x0 = int(fx); tx = fx - x0
            tx = tx * tx * (3 - 2 * tx)
            a = g[y0][x0] * (1 - tx) + g[y0][x0 + 1] * tx
            b = g[y0 + 1][x0] * (1 - tx) + g[y0 + 1][x0 + 1] * tx
            out[y][x] = a * (1 - ty) + b * ty
    return out


def fbm(rnd, base=4, octaves=3):
    out = np.zeros((S, S)); amp = 1.0; tot = 0
    for o in range(octaves):
        out += value_noise(rnd, base * (2 ** o)) * amp
        tot += amp; amp *= 0.5
    return out / tot


class C:
    """One ore texture being built."""

    def __init__(self, rnd):
        self.rnd = rnd
        self.mat = np.full((S, S), HOST)
        self.h = np.zeros((S, S))          # height (lit from the top left)
        self.bias = np.zeros((S, S))       # brightness nudge (levels)
        self.acc = np.zeros((S, S))        # accent strength 0..1 (u/v/w)
        self.nrm = {}                      # (x, y) -> fixed normal (flat facets)

    def ok(self, x, y):
        return 0 <= x < S and 0 <= y < S

    # ---- host rock ----
    def rock(self, rough=1.0, pebbles=10, cracks=2):
        r = self.rnd
        n = fbm(r, 3, 4)
        self.h += n * 2.2 * rough
        self.bias += (fbm(r, 6, 2) - 0.5) * 1.2
        for _ in range(pebbles):
            cx, cy, rad = r.uniform(0, S), r.uniform(0, S), r.uniform(1.2, 3.0)
            for y in range(int(cy - rad - 1), int(cy + rad + 2)):
                for x in range(int(cx - rad - 1), int(cx + rad + 2)):
                    if not self.ok(x, y):
                        continue
                    d = math.hypot((x - cx) / rad, (y - cy) / (rad * 0.75))
                    if d < 1:
                        self.h[y][x] += math.sqrt(1 - d * d) * 1.4
        for _ in range(cracks):
            self.crack(r.uniform(4, S - 4), r.uniform(4, S - 4), r.randrange(6, 14))

    def crack(self, x, y, n, mat=None):
        r = self.rnd
        a = r.uniform(0, 6.283)
        for _ in range(n):
            ix, iy = int(x), int(y)
            if self.ok(ix, iy) and (mat is None or self.mat[iy][ix] == mat):
                self.mat[iy][ix] = CREV
            a += r.uniform(-0.7, 0.7)
            x += math.cos(a); y += math.sin(a)

    # ---- ore shapes ----
    def blob(self, cx, cy, rx, ry, height=2.5, wob=0.25, mat=ORE, bias=0.0):
        r = self.rnd
        ph = [r.uniform(0, 6.28) for _ in range(3)]
        pts = []
        for y in range(int(cy - ry - 2), int(cy + ry + 3)):
            for x in range(int(cx - rx - 2), int(cx + rx + 3)):
                if not self.ok(x, y):
                    continue
                dx, dy = (x + 0.5 - cx) / rx, (y + 0.5 - cy) / ry
                ang = math.atan2(dy, dx)
                rr = 1 + wob * (0.5 * math.sin(ang * 3 + ph[0]) + 0.3 * math.sin(ang * 5 + ph[1]) + 0.2 * math.sin(ang * 2 + ph[2]))
                d = math.hypot(dx, dy) / rr
                if d < 1:
                    self.mat[y][x] = mat
                    self.nrm.pop((x, y), None)
                    self.h[y][x] = max(self.h[y][x], 3.0 + math.sqrt(1 - d * d) * height + r.uniform(-0.15, 0.15))
                    self.bias[y][x] = bias
                    pts.append((x, y))
        return pts

    def facet_gem(self, cx, cy, rad, sides=8, table=0.42, rot=0.0, mat=ORE):
        """A cut gem seen from above: a flat table and sloped facets around it."""
        for y in range(int(cy - rad - 1), int(cy + rad + 2)):
            for x in range(int(cx - rad - 1), int(cx + rad + 2)):
                if not self.ok(x, y):
                    continue
                dx, dy = x + 0.5 - cx, y + 0.5 - cy
                ang = math.atan2(dy, dx) - rot
                sec = math.floor(ang / (2 * math.pi / sides) + 0.5)
                ca = sec * 2 * math.pi / sides + rot
                # distance to the polygon edge along this facet's normal
                proj = dx * math.cos(ca) + dy * math.sin(ca)
                if proj > rad * math.cos(math.pi / sides) * 1.0:
                    continue
                self.mat[y][x] = mat
                t = proj / (rad * math.cos(math.pi / sides))
                if t < table:
                    self.nrm[(x, y)] = (0.0, 0.0, 1.0)
                    self.h[y][x] = 6.0
                else:
                    tilt = 0.6
                    self.nrm[(x, y)] = (math.cos(ca) * tilt, math.sin(ca) * tilt, 0.8)
                    self.h[y][x] = 6.0 - (t - table) * 3
                    self.bias[y][x] = ((sec * 37 + 11) % 3 - 1) * 0.75        # neighbouring facets catch light differently
                    if abs(ang - (sec * 2 * math.pi / sides)) % (2 * math.pi / sides) < 0.12:
                        self.bias[y][x] += 0.8                                 # facet edges
                if t < table and (dx - dy) * 0.7 + rad * 0.15 > 0 and abs(dx + dy) < rad * 0.3:
                    self.bias[y][x] += 1.2                                     # a reflection across the table
        # star facets: a thin bright line from the table corners
        return

    def prism(self, x0, y0, ang, length, w, tip=4.0, mat=ORE):
        """A crystal column standing up from (x0, y0) toward angle ang (0 = up)."""
        ux, uy = math.sin(ang), -math.cos(ang)       # along the crystal
        px, py = -uy, ux                              # across
        for y in range(S):
            for x in range(S):
                vx, vy = x + 0.5 - x0, y + 0.5 - y0
                a = vx * ux + vy * uy
                b = vx * px + vy * py
                if a < -0.5 or a > length:
                    continue
                half = w if a < length - tip else w * (length - a) / tip
                if abs(b) > half:
                    continue
                self.mat[y][x] = mat
                side = b / max(half, 0.01)
                # two facets with a ridge in the middle, the top facets tilt up
                nx = px * side * 0.9
                ny = py * side * 0.9
                if a > length - tip:
                    nx += ux * 0.5; ny += uy * 0.5
                self.nrm[(x, y)] = (nx, ny, 0.6)
                self.h[y][x] = 5 + a * 0.05

    def line(self, pts, w, mat=ORE, height=1.8, ridge=True):
        """A thick wobbly line through pts: ridge shading across it."""
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            seg = math.hypot(bx - ax, by - ay) or 1
            for y in range(S):
                for x in range(S):
                    vx, vy = x + 0.5 - ax, y + 0.5 - ay
                    t = max(0, min(1, (vx * (bx - ax) + vy * (by - ay)) / (seg * seg)))
                    d = math.hypot(x + 0.5 - (ax + (bx - ax) * t), y + 0.5 - (ay + (by - ay) * t))
                    if d < w:
                        hh = 3 + (math.sqrt(1 - (d / w) ** 2) * height if ridge else height)
                        if self.mat[y][x] != mat or hh > self.h[y][x]:
                            self.mat[y][x] = mat
                            self.h[y][x] = max(self.h[y][x] if self.mat[y][x] == mat else 0, hh)

    def wander(self, x, y, ang, steps, step=1.6, turn=0.5):
        r = self.rnd
        pts = [(x, y)]
        for _ in range(steps):
            ang += r.uniform(-turn, turn)
            x += math.cos(ang) * step; y += math.sin(ang) * step
            pts.append((x, y))
        return pts

    def glints(self, n, on=ORE, mat=GLINT, minlev=None):
        """Single bright pixels on the lit side of `on` pixels."""
        r = self.rnd
        cands = [(x, y) for y in range(S) for x in range(S) if self.mat[y][x] == on]
        r.shuffle(cands)
        for (x, y) in cands[:n]:
            self.mat[y][x] = mat
            if mat == ACC:
                self.acc[y][x] = 1.0

    def sparkle(self, cx, cy, size, mat=GLINT):
        """A 4-point star."""
        for i in range(-size, size + 1):
            for (x, y) in ((cx + i, cy), (cx, cy + i)):
                if self.ok(x, y):
                    self.mat[y][x] = mat if abs(i) < size else ACC
                    self.acc[y][x] = 1.0 if abs(i) < size else 0.5
        for (dx, dy) in ((1, 1), (-1, -1), (1, -1), (-1, 1)):
            if size >= 3 and self.ok(cx + dx, cy + dy):
                self.mat[cy + dy][cx + dx] = ACC
                self.acc[cy + dy][cx + dx] = 0.5

    # ---- lighting -> letters ----
    def normal(self, x, y):
        if (x, y) in self.nrm:
            nx, ny, nz = self.nrm[(x, y)]
        else:
            h = self.h
            xl, xr = max(x - 1, 0), min(x + 1, S - 1)
            yu, yd = max(y - 1, 0), min(y + 1, S - 1)
            m = self.mat[y][x]
            # only take slopes within the same material (edges get their own bevel below)
            hl = h[y][xl] if self.mat[y][xl] == m else h[y][x] - 0.9
            hr = h[y][xr] if self.mat[y][xr] == m else h[y][x] - 0.9
            hu = h[yu][x] if self.mat[yu][x] == m else h[y][x] - 0.9
            hd = h[yd][x] if self.mat[yd][x] == m else h[y][x] - 0.9
            nx, ny, nz = -(hr - hl) * 0.5, -(hd - hu) * 0.5, 1.0
        ln = math.sqrt(nx * nx + ny * ny + nz * nz)
        return nx / ln, ny / ln, nz / ln

    def render(self, spec=True):
        out = []
        for y in range(S):
            row = []
            for x in range(S):
                m = self.mat[y][x]
                if m == CREV:
                    row.append("k"); continue
                if m == GLINT:
                    row.append("z"); continue
                if m == ACC:
                    a = self.acc[y][x]
                    row.append("w" if a > 0.75 else "v" if a > 0.4 else "u"); continue
                nx, ny, nz = self.normal(x, y)
                rel = (nx * LX + ny * LY + nz * LZ) / LZ          # 1 = flat
                if m == HOST:
                    # contact shadow: an ore lump up-left of this rock pixel
                    sh = 0
                    for d in (1, 2):
                        if x - d >= 0 and y - d >= 0 and self.mat[y - d][x - d] not in (HOST, CREV):
                            sh += 1.3 / d
                    lev = 2.9 + (rel - 1) * 3.0 + self.bias[y][x] - sh
                    lev = int(round(max(0, min(5, lev))))
                    row.append("012345"[lev])
                else:
                    lev = 3.0 + (rel - 1) * 4.2 + self.bias[y][x]
                    if spec and rel > 1.55:
                        lev += 1
                    lev = int(round(max(0, min(6, lev))))
                    row.append("abcdefg"[lev])
            out.append("".join(row))
        return out


# =================================================================== styles
def st_stone(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    c.h += fbm(r, 3, 4) * 3.0
    c.bias += (fbm(r, 8, 2) - 0.5) * 1.6
    if seed == 0:                                   # dirt: crumbly, pebbles + roots
        for _ in range(16):
            c.blob(r.uniform(0, S), r.uniform(0, S), r.uniform(1.0, 2.2), r.uniform(0.8, 1.6), 1.6, 0.3, ORE, bias=r.choice([-0.8, 0.6]))
        for _ in range(3):
            pts = c.wander(r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.28), 9, 1.4, 0.8)
            for (x, y) in pts:
                if c.ok(int(x), int(y)):
                    c.mat[int(y)][int(x)] = CREV
        for _ in range(40):
            x, y = r.randrange(S), r.randrange(S)
            c.bias[y][x] -= 1.2
    else:                                           # stone: cobbled rock with seams
        for _ in range(9):
            c.blob(r.uniform(2, S - 2), r.uniform(2, S - 2), r.uniform(3, 6), r.uniform(2.2, 4), 1.2, 0.35, ORE, bias=r.uniform(-0.7, 0.5))
        for _ in range(3):
            c.crack(r.uniform(4, S - 4), r.uniform(4, S - 4), r.randrange(8, 16), mat=ORE)


def st_nuggets(c, seed):
    r = c.rnd
    c.rock()
    n = 7 if seed == 3 else 6
    placed = []
    for _ in range(80):
        if len(placed) >= n:
            break
        rad = r.uniform(2.6, 4.6) if seed == 3 else r.uniform(2.2, 4.0)
        x, y = r.uniform(rad + 1, S - rad - 1), r.uniform(rad + 1, S - rad - 1)
        if any(math.hypot(x - px, y - py) < rad + pr + 1.5 for (px, py, pr) in placed):
            continue
        placed.append((x, y, rad))
        c.blob(x, y, rad * 1.15, rad * 0.9, 2.6, 0.32)
    # tiny flecks of the ore in the rock
    for _ in range(14):
        x, y = r.randrange(S), r.randrange(S)
        if c.mat[y][x] == HOST:
            c.mat[y][x] = ORE; c.h[y][x] = 4.5
    c.glints(5 if seed == 3 else 3)


def st_coal(c, seed):
    r = c.rnd
    c.rock(pebbles=6)
    for _ in range(6):
        cx, cy, rad = r.uniform(5, S - 5), r.uniform(5, S - 5), r.uniform(4.0, 6.5)
        c.facet_gem(cx, cy, rad, sides=r.choice([5, 6, 7]), table=r.uniform(0.2, 0.5), rot=r.uniform(0, 3))
    # sheen: accent on a few top-left facets
    for (x, y), (nx, ny, nz) in list(c.nrm.items()):
        if nx < -0.4 and ny < -0.2 and r.random() < 0.35:
            c.mat[y][x] = ACC; c.acc[y][x] = 0.5
    c.glints(4, on=ORE, mat=ACC)


def st_veins(c, seed):
    r = c.rnd
    c.rock(pebbles=8, cracks=1)
    for k in range(3 if seed != 1 else 2):
        y0 = 5 + k * 10 + r.uniform(-2, 2)
        pts = [(-2, y0)]
        x, y = -2, y0
        while x < S + 2:
            x += r.uniform(3, 5); y += r.uniform(-3, 3)
            y = max(2, min(S - 2, y))
            pts.append((x, y))
        c.line(pts, r.uniform(1.6, 2.6), ORE, 2.0)
        # side branches
        for _ in range(2):
            bx, by = pts[r.randrange(1, len(pts) - 1)]
            c.line(c.wander(bx, by, r.uniform(0, 6.28), 4, 1.5, 0.6), 1.0, ORE, 1.2)
    # patina / glow specks along the vein edges
    for y in range(S):
        for x in range(S):
            if c.mat[y][x] == ORE:
                edge = any(c.ok(x + dx, y + dy) and c.mat[y + dy][x + dx] == HOST for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)))
                if edge and r.random() < 0.22:
                    c.mat[y][x] = ACC; c.acc[y][x] = r.choice([0.3, 0.6, 0.9])
    c.glints(3)


def st_flakes(c, seed):
    r = c.rnd
    c.rock(pebbles=6)
    for _ in range(22):
        cx, cy = r.uniform(1, S - 1), r.uniform(1, S - 1)
        a = r.uniform(0, 3.14); L = r.uniform(1.5, 3.5); W = r.uniform(0.7, 1.3)
        tilt = r.uniform(-0.6, 0.6)
        for y in range(int(cy - 4), int(cy + 5)):
            for x in range(int(cx - 4), int(cx + 5)):
                if not c.ok(x, y):
                    continue
                vx, vy = x + 0.5 - cx, y + 0.5 - cy
                u = vx * math.cos(a) + vy * math.sin(a); v = -vx * math.sin(a) + vy * math.cos(a)
                if abs(u) < L and abs(v) < W:
                    c.mat[y][x] = ORE
                    c.nrm[(x, y)] = (tilt, -abs(tilt) * 0.5 + r.uniform(-0.1, 0.1), 0.8)
    c.glints(6)


def st_strata(c, seed):
    r = c.rnd
    c.rock(pebbles=4, cracks=0)
    ph = r.uniform(0, 6.28)
    for y in range(S):
        for x in range(S):
            w = y + 2.2 * math.sin(x * 0.28 + ph) + 1.2 * math.sin(x * 0.61 + ph * 2)
            band = (w / 7.0) % 1.0
            if band < 0.5:
                c.mat[y][x] = ORE
                c.h[y][x] = 3 + math.sin(band / 0.5 * math.pi) * 2.2
                if 0.22 < band < 0.28:
                    c.mat[y][x] = ACC; c.acc[y][x] = 0.55
    c.bias += (fbm(r, 8, 2) - 0.5) * 0.8
    c.glints(3)


def st_gems(c, seed):
    r = c.rnd
    c.rock(pebbles=7)
    layouts = [[(10, 10, 7.0), (23, 21, 5.5), (8, 25, 3.5), (25, 7, 3.0)],
               [(21, 9, 5.5), (10, 19, 7.0), (25, 25, 3.5), (6, 6, 2.6)]]
    for (x, y, rad) in layouts[seed % 2]:
        # dark setting ring
        for yy in range(int(y - rad - 2), int(y + rad + 3)):
            for xx in range(int(x - rad - 2), int(x + rad + 3)):
                if c.ok(xx, yy) and rad <= math.hypot(xx + 0.5 - x, yy + 0.5 - y) < rad + 1.0:
                    c.mat[yy][xx] = CREV
        c.facet_gem(x, y, rad, sides=8, table=0.45, rot=math.pi / 8)
        c.sparkle(int(x - rad * 0.35), int(y - rad * 0.35), 2 if rad > 5 else 1)
    c.glints(3)


def st_hex(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    R = 5.2
    for y in range(S):
        for x in range(S):
            # nearest hex center in a pointy hex grid
            best = None
            for j in range(-1, 9):
                for i in range(-1, 6):
                    hx = i * R * 1.732 + (j % 2) * R * 0.866
                    hy = j * R * 1.5
                    d = math.hypot(x + 0.5 - hx, y + 0.5 - hy)
                    if best is None or d < best[0]:
                        best = (d, hx, hy, i * 31 + j)
            d, hx, hy, idx = best
            dx, dy = x + 0.5 - hx, y + 0.5 - hy
            a = math.atan2(dy, dx)
            sec = math.floor((a + math.pi / 6) / (math.pi / 3))
            ca = sec * math.pi / 3
            proj = dx * math.cos(ca) + dy * math.sin(ca)
            t = proj / (R * 0.866)
            if t > 0.88:
                c.mat[y][x] = CREV
            elif t > 0.55:
                c.nrm[(x, y)] = (math.cos(ca) * 0.8, math.sin(ca) * 0.8, 0.6)
            else:
                c.nrm[(x, y)] = (0, 0, 1)
                c.bias[y][x] = ((idx * 2654435761) % 7 - 3) * 0.18
    c.glints(5, on=ORE, mat=ACC)
    c.glints(3)


def st_glass(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    pts = [(r.uniform(0, S), r.uniform(0, S), (r.uniform(-0.7, 0.7), r.uniform(-0.7, 0.7))) for _ in range(9)]
    for y in range(S):
        for x in range(S):
            ds = sorted((math.hypot(x + 0.5 - px, y + 0.5 - py), i) for i, (px, py, _) in enumerate(pts))
            i = ds[0][1]
            nx, ny = pts[i][2]
            # conchoidal ripples inside each chip
            rip = math.sin(ds[0][0] * 0.9) * 0.08
            c.nrm[(x, y)] = (nx + rip, ny + rip * 0.5, 0.75)
            if ds[1][0] - ds[0][0] < 0.9:
                c.mat[y][x] = CREV if r.random() < 0.6 else ORE
                c.bias[y][x] = -1.5
    # a sheen streak across (accent)
    for y in range(S):
        for x in range(S):
            d = abs((x - y) * 0.707 + 4 + seed * 6)
            if d < 1.6 and c.mat[y][x] == ORE:
                c.mat[y][x] = ACC; c.acc[y][x] = 0.9 if d < 0.6 else 0.5
    c.glints(4)


def st_shards(c, seed):
    r = c.rnd
    c.rock(pebbles=5, cracks=1)
    crystals = [(6, 31, -0.35, 22, 2.6), (12, 31, -0.1, 27, 3.2), (19, 31, 0.15, 24, 3.0),
                (25, 31, 0.4, 18, 2.4), (15, 31, 0.0, 12, 2.0), (28, 31, 0.7, 11, 1.8), (3, 31, -0.7, 12, 1.8)]
    if seed:
        crystals = [(x, y, -a, l * 0.9, w) for (x, y, a, l, w) in crystals]
    for (x, y, a, L, w) in sorted(crystals, key=lambda t: -t[3]):
        c.prism(x, y, a, L, w, tip=w * 1.8)
    for _ in range(2):
        c.glints(2)


def st_metal(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    streak = fbm(r, 2, 1)
    for y in range(S):
        line = r.uniform(-0.5, 0.5)
        for x in range(S):
            c.bias[y][x] = line * 1.1 + (streak[y][x] - 0.5) * 1.2
            c.nrm[(x, y)] = (0, 0, 1)
    cuts = [[11, 21], [16], [10, 22]][seed % 3]
    vert = [None, 15, None][seed % 3]
    for cy in cuts:
        for x in range(S):
            c.mat[cy][x] = CREV
            if cy + 1 < S:
                c.bias[cy + 1][x] -= 1.0
            if cy - 1 >= 0:
                c.bias[cy - 1][x] += 0.9
    if vert:
        for y in range(S):
            c.mat[y][vert] = CREV
            c.bias[y][vert + 1] += 0.9
    # bevel at the block edge (plates)
    for i in range(S):
        c.bias[1][i] += 1.0; c.bias[i][1] += 0.7; c.bias[S - 2][i] -= 1.0; c.bias[i][S - 2] -= 0.8
    # rivets
    rows = [3] + [cy + 3 for cy in cuts]
    for ry in rows:
        if ry >= S - 2:
            continue
        for rx in (3, S - 4) if not vert else (3, vert - 3, vert + 4, S - 4):
            c.blob(rx + 0.5, ry + 0.5, 1.4, 1.4, 1.5, 0.0)
    # accent: engraved line
    for x in range(5, S - 5):
        yy = (cuts[0] + 4) if seed != 1 else 22
        if yy < S and c.mat[yy][x] == ORE:
            c.mat[yy][x] = ACC; c.acc[yy][x] = 0.5
    c.glints(3)


def st_cubes(c, seed):
    r = c.rnd
    c.mat[:, :] = CREV
    n = 4; cell = S / n
    for j in range(n):
        for i in range(n):
            x0 = int(i * cell) + 1; y0 = int(j * cell) + 1
            w = int(cell) - 2
            hh = r.uniform(0, 1)
            for y in range(y0, y0 + w):
                for x in range(x0, x0 + w):
                    c.mat[y][x] = ORE
                    t = min(x - x0, y - y0, x0 + w - 1 - x, y0 + w - 1 - y)
                    if t == 0:
                        if y == y0 or x == x0:
                            c.nrm[(x, y)] = (-0.6 if x == x0 else 0, -0.6 if y == y0 else 0, 0.7)
                        else:
                            c.nrm[(x, y)] = (0.6 if x == x0 + w - 1 else 0, 0.6 if y == y0 + w - 1 else 0, 0.7)
                    else:
                        c.nrm[(x, y)] = (0, 0, 1)
                        c.bias[y][x] = (hh - 0.5) * 1.2
            if r.random() < 0.4:
                c.mat[y0 + 1][x0 + 1] = ACC; c.acc[y0 + 1][x0 + 1] = 0.9
    c.glints(3)


def st_glow(c, seed):
    r = c.rnd
    c.rock(pebbles=7, cracks=0)
    cx, cy = [(16, 16), (14, 17), (17, 15)][seed % 3]
    # the rock around the core picks up its glow
    for y in range(S):
        for x in range(S):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if d < 13:
                c.bias[y][x] += (13 - d) * 0.11
    # thin glowing fissures running out through the rock
    for k in range(5):
        a = k * 1.2566 + r.uniform(-0.25, 0.25) + seed
        pts = c.wander(cx + math.cos(a) * 5, cy + math.sin(a) * 5, a, 8, 1.4, 0.35)
        for j, (x, y) in enumerate(pts):
            ix, iy = int(x), int(y)
            if c.ok(ix, iy):
                c.mat[iy][ix] = ACC
                c.acc[iy][ix] = 0.9 if j < 3 else 0.6 if j < 6 else 0.3
    # a cluster of glowing crystals in the middle
    for (dx, dy, rad, rot) in ((-7, 6, 2.6, 0.5), (7, -6, 2.4, 0.2), (0, 0, 6.5, 0.0)):
        for yy in range(int(cy + dy - rad - 2), int(cy + dy + rad + 3)):
            for xx in range(int(cx + dx - rad - 2), int(cx + dx + rad + 3)):
                if c.ok(xx, yy) and rad - 0.2 <= math.hypot(xx + 0.5 - cx - dx, yy + 0.5 - cy - dy) < rad + 0.9:
                    c.mat[yy][xx] = CREV
        c.facet_gem(cx + dx, cy + dy, rad, sides=6, table=0.4, rot=rot)
    for y in range(S):
        for x in range(S):
            if c.mat[y][x] == ORE:
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                c.bias[y][x] += 0.4
                if d < 2.4:
                    c.mat[y][x] = ACC; c.acc[y][x] = 1.0
    c.sparkle(int(cx) - 1, int(cy) - 2, 1)
    for _ in range(10):
        x, y = r.randrange(S), r.randrange(S)
        if c.mat[y][x] == HOST:
            c.mat[y][x] = ACC; c.acc[y][x] = r.choice([0.5, 0.9])


def st_scales(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    R = 5.0
    for y in range(S):
        for x in range(S):
            best = None
            for j in range(-1, 10):
                for i in range(-1, 6):
                    sx = i * R * 1.6 + (j % 2) * R * 0.8
                    sy = j * R * 0.9
                    d = math.hypot(x + 0.5 - sx, (y + 0.5 - sy) * 1.1)
                    if d < R and (best is None or sy > best[2]):
                        best = (d, sx, sy)
            if best is None:
                c.mat[y][x] = CREV; continue
            d, sx, sy = best
            t = d / R
            if t > 0.86:
                c.mat[y][x] = CREV if y + 0.5 > sy else ORE
                c.bias[y][x] = -1.2
            else:
                dx, dy = x + 0.5 - sx, y + 0.5 - sy
                c.nrm[(x, y)] = (dx / R * 0.7, dy / R * 0.7 - 0.25, 0.75)
                if 0.62 < t < 0.72 and dy > 0:
                    c.mat[y][x] = ACC; c.acc[y][x] = 0.5
    c.glints(4)


RUNES = [
    ["....#....", "...###...", "..#.#.#..", ".#..#..#.", "....#....", "....#....", "...#.#...", "..#...#..", ".#.....#."],
    ["#########", "#.......#", "....#....", "...###...", "..#.#.#..", "....#....", "....#....", "#.......#", "#########"],
    ["....#....", "...#.#...", "..#...#..", ".#..#..#.", "#..###..#", ".#..#..#.", "..#...#..", "...#.#...", "....#...."],
]


def st_rune(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    c.h += fbm(r, 4, 3) * 0.3
    # beveled frame: outer rim, a groove, the inner slab
    for y in range(S):
        for x in range(S):
            t = min(x, y, S - 1 - x, S - 1 - y)
            if t == 3:
                c.mat[y][x] = CREV
            elif t < 3:
                c.nrm[(x, y)] = (0, 0, 1)
                if t == 0 or t == 1:
                    c.bias[y][x] = 0.9 if (x < S - 1 - y) else -0.9
            elif t == 4:
                c.bias[y][x] = -0.9 if (x < S - 1 - y) else 0.9
    # corner studs
    for (sx, sy) in ((1.5, 1.5), (S - 1.5, 1.5), (1.5, S - 1.5), (S - 1.5, S - 1.5)):
        c.blob(sx, sy, 1.3, 1.3, 1.4, 0.0, bias=0.3)
    # the rune: carved 2 px strokes with a glowing core
    rr = RUNES[seed % 3]
    ox, oy = 7, 7
    for j, line in enumerate(rr):
        for i, ch in enumerate(line):
            if ch != "#":
                continue
            for (dx, dy) in ((0, 0), (1, 0), (0, 1), (1, 1)):
                x, y = ox + i * 2 + dx, oy + j * 2 + dy
                c.mat[y][x] = ACC; c.acc[y][x] = 1.0 if (dx + dy) == 0 else 0.7
    for y in range(S):
        for x in range(S):
            if c.mat[y][x] == ORE and any(c.ok(x - dx, y - dy) and c.mat[y - dy][x - dx] == ACC for dx, dy in ((1, 0), (0, 1), (1, 1))):
                c.mat[y][x] = ACC; c.acc[y][x] = 0.2      # the carved edge's shadow
    c.glints(3)


def st_ice(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    c.h += fbm(r, 2, 3) * 2.0
    for y in range(S):
        for x in range(S):
            c.bias[y][x] += (S - x - y) / S * 0.9          # light frosted top-left
    # internal fractures (bright lines) + trapped bubbles
    for _ in range(4):
        pts = c.wander(r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.28), 10, 1.6, 0.5)
        for (x, y) in pts:
            ix, iy = int(x), int(y)
            if c.ok(ix, iy):
                c.mat[iy][ix] = ACC if seed == 0 else GLINT
                c.acc[iy][ix] = 0.9
                if c.ok(ix + 1, iy + 1) and c.mat[iy + 1][ix + 1] == ORE:
                    c.bias[iy + 1][ix + 1] -= 1.4
    for _ in range(7):
        bx, by, br = r.uniform(3, S - 3), r.uniform(3, S - 3), r.uniform(0.8, 1.8)
        for y in range(int(by - 2), int(by + 3)):
            for x in range(int(bx - 2), int(bx + 3)):
                if c.ok(x, y):
                    d = math.hypot(x + 0.5 - bx, y + 0.5 - by)
                    if br - 0.6 < d < br:
                        c.bias[y][x] += 1.3
    # frost rim at the top
    for x in range(S):
        for y in range(int(2 + 1.5 * math.sin(x * 0.9 + seed))):
            c.mat[y][x] = GLINT if (x + y) % 3 else ORE
            c.bias[y][x] = 2.5
    c.glints(4)


def st_mycel(c, seed):
    r = c.rnd
    c.rock(pebbles=10, cracks=0)
    for _ in range(4):
        pts = c.wander(r.uniform(0, S), r.uniform(0, S), r.uniform(0, 6.28), 14, 1.5, 0.7)
        c.line(pts, 0.8, ORE, 0.8)
        for k in range(2, len(pts), 4):
            bx, by = pts[k]
            c.line(c.wander(bx, by, r.uniform(0, 6.28), 4, 1.3, 0.8), 0.6, ORE, 0.6)
    # small mushrooms: stem + cap
    for (mx, my, mr) in ((8, 22, 4.0), (22, 12, 3.2), (24, 26, 2.6)):
        for y in range(int(my), int(my + mr * 1.3)):
            for x in range(int(mx - 1), int(mx + 1)):
                c.mat[y][x] = ACC; c.acc[y][x] = 0.6
        cap = c.blob(mx, my - 0.5, mr, mr * 0.6, 2.4, 0.08, ORE)
        for (x, y) in cap:
            if y > my - 0.5:
                c.bias[y][x] -= 1.2
        for _ in range(3):
            x, y = int(mx + r.uniform(-mr * 0.6, mr * 0.6)), int(my - mr * 0.3)
            if c.ok(x, y):
                c.mat[y][x] = ACC; c.acc[y][x] = 0.9


def st_spots(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    c.h += fbm(r, 4, 3) * 2.5
    placed = []
    for _ in range(200):
        if len(placed) >= 9:
            break
        rad = r.uniform(2.0, 3.6)
        x, y = r.uniform(rad, S - rad), r.uniform(rad, S - rad)
        if any(math.hypot(x - px, y - py) < rad + pr + 1 for (px, py, pr) in placed):
            continue
        placed.append((x, y, rad))
        pts = c.blob(x, y, rad, rad, 2.2, 0.12, ACC)
        for (px, py) in pts:
            d = math.hypot(px + 0.5 - x, py + 0.5 - y) / rad
            c.acc[py][px] = 0.25 if d < 0.35 else 0.95 if (px < x and py < y and d < 0.8) else 0.6
    c.glints(3)


def st_bubbles(c, seed):
    r = c.rnd
    c.rock(pebbles=6, cracks=0)
    for (x, y, rx, ry) in ((11, 12, 9, 7), (23, 23, 7, 6)):
        c.blob(x, y, rx, ry, 0.6, 0.2)
    for _ in range(9):
        bx, by, br = r.uniform(5, S - 5), r.uniform(5, S - 5), r.uniform(1.4, 3.0)
        inside = c.mat[int(by)][int(bx)] == ORE
        for y in range(int(by - br - 1), int(by + br + 2)):
            for x in range(int(bx - br - 1), int(bx + br + 2)):
                if not c.ok(x, y):
                    continue
                d = math.hypot(x + 0.5 - bx, y + 0.5 - by)
                if d < br:
                    c.mat[y][x] = ACC if inside else ORE
                    c.acc[y][x] = 0.4
                    if d > br - 0.9:
                        c.acc[y][x] = 0.95 if (x < bx and y < by) else 0.5
                    c.h[y][x] = 5
        hx, hy = int(bx - br * 0.4), int(by - br * 0.4)
        if c.ok(hx, hy):
            c.mat[hy][hx] = GLINT


def st_drips(c, seed):
    r = c.rnd
    c.rock(pebbles=6, cracks=1)
    lens = [r.uniform(4, 26) for _ in range(S)]
    # smooth drip lengths: a few long drips
    for x in range(S):
        top = 7 + 2 * math.sin(x * 0.7)
        L = top + (lens[x] if (x % 5) in (1, 2) else 0)
        for y in range(S):
            if y < top or (y < L and (x % 5) in (1, 2)):
                c.mat[y][x] = ORE
                c.h[y][x] = 4
                c.nrm[(x, y)] = ((-0.5 if (x % 5) == 1 else 0.45) if y >= top else 0, 0.3 if y < 2 else 0, 0.8)
        if (x % 5) == 1 and L > top + 2:
            for (dx, dy) in ((0, 0), (1, 0), (0, 1), (1, 1), (-1, 0), (2, 0)):
                yy, xx = int(L) + dy, x + dx
                if c.ok(xx, yy):
                    c.mat[yy][xx] = ORE; c.nrm[(xx, yy)] = (-0.4 if dx <= 0 else 0.4, 0.4 if dy else -0.3, 0.8)
            if c.ok(x, int(L) - 1):
                c.mat[int(L) - 1][x] = GLINT
    for _ in range(6):
        x, y = r.randrange(S), r.randrange(2, 7)
        c.mat[y][x] = ACC; c.acc[y][x] = 0.9


def st_flower(c, seed):
    r = c.rnd
    c.rock(pebbles=8, cracks=0)
    for (fx, fy, fr) in ((10, 11, 6.0), (23, 22, 5.0), (24, 6, 3.2), (6, 26, 3.0)):
        petals = 5
        for k in range(petals):
            a = k * 6.283 / petals + 0.3
            c.blob(fx + math.cos(a) * fr * 0.55, fy + math.sin(a) * fr * 0.55, fr * 0.48, fr * 0.36, 1.8, 0.05)
        pts = c.blob(fx, fy, fr * 0.3, fr * 0.3, 1.5, 0.0, ACC)
        for (x, y) in pts:
            c.acc[y][x] = 0.95 if (x + y) % 2 else 0.6
    c.glints(4)


def st_stars(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    neb = fbm(r, 3, 4)
    for y in range(S):
        for x in range(S):
            c.nrm[(x, y)] = (0, 0, 1)
            c.bias[y][x] = (neb[y][x] - 0.5) * 3.0 - 0.6
            if neb[y][x] > 0.66:
                c.mat[y][x] = ACC; c.acc[y][x] = 0.25
    for _ in range(26):
        x, y = r.randrange(S), r.randrange(S)
        c.mat[y][x] = ACC if r.random() < 0.6 else GLINT
        c.acc[y][x] = r.choice([0.5, 0.9])
    for (x, y, s) in ([(9, 10, 3), (23, 21, 2), (24, 6, 1)] if seed == 0 else [(20, 11, 3), (8, 22, 2), (6, 6, 1)]):
        c.sparkle(x, y, s)


def st_sun(c, seed):
    r = c.rnd
    c.rock(pebbles=4, cracks=0)
    cx = cy = 15.5
    for y in range(S):
        for x in range(S):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy); a = math.atan2(dy, dx)
            ray = 0.5 + 0.5 * math.cos(a * 12)
            if d < 7:
                c.mat[y][x] = ACC; c.acc[y][x] = 1.0 if d < 4.5 else 0.7
            elif d < 7 + ray * 8:
                c.mat[y][x] = ORE
                c.nrm[(x, y)] = (0, 0, 1)
                c.bias[y][x] = 2.2 - (d - 7) * 0.32
            elif d < 15:
                c.bias[y][x] += (15 - d) * 0.15
    for y in range(S):
        for x in range(S):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if 6.2 < d < 7.0:
                c.mat[y][x] = ORE; c.nrm[(x, y)] = (0, 0, 1); c.bias[y][x] = 2.6
    c.glints(3)


def st_crater(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    c.h += fbm(r, 4, 3) * 1.6
    for (x0, y0, rad) in ((10, 10, 6.5), (23, 20, 5.0), (8, 25, 3.2), (25, 6, 2.6), (17, 28, 1.8)):
        for y in range(S):
            for x in range(S):
                d = math.hypot(x + 0.5 - x0, y + 0.5 - y0)
                if d < rad * 1.35:
                    t = d / rad
                    if t < 1:
                        c.h[y][x] -= (1 - t * t) * rad * 0.55          # bowl
                    else:
                        c.h[y][x] += (1.35 - t) * 2.4                 # rim
    for _ in range(30):
        x, y = r.randrange(S), r.randrange(S)
        c.bias[y][x] += r.choice([-1, 1]) * 0.9
    c.glints(3)


def st_swirl(c, seed):
    r = c.rnd
    c.mat[:, :] = ORE
    cx, cy = 15.5, 16.5
    for y in range(S):
        for x in range(S):
            dx, dy = x + 0.5 - cx, y + 0.5 - cy
            d = math.hypot(dx, dy); a = math.atan2(dy, dx)
            arm = math.sin(a * 2 + d * 0.42)
            c.nrm[(x, y)] = (0, 0, 1)
            c.bias[y][x] = arm * 1.6 - d * 0.04
            if arm > 0.55:
                c.mat[y][x] = ACC; c.acc[y][x] = 0.95 if arm > 0.85 else 0.6
            if d < 2.6:
                c.mat[y][x] = GLINT if d < 1.4 else ACC; c.acc[y][x] = 1
    for _ in range(14):
        x, y = r.randrange(S), r.randrange(S)
        c.mat[y][x] = GLINT


STYLES = {k[3:]: v for k, v in globals().items() if k.startswith("st_")}


def make_ore(i, name, style, seed):
    c = C(random.Random(i * 7919 + seed * 31 + 4242))
    STYLES[style](c, seed)
    return c.render()


def make_cracks():
    """3 stages of damage cracks, 32x32 ('x' = crack, 'y' = its lit lip)."""
    rnd = random.Random(7)
    stages = []
    G = [["."] * S for _ in range(S)]
    starts = [(16, 16)] * 4 + [(7, 8), (24, 24), (24, 8), (8, 23)]

    def walk(x, y, a, n, width):
        for _ in range(n):
            ix, iy = int(x), int(y)
            for w in range(width):
                if 0 <= ix + w < S and 0 <= iy < S:
                    G[iy][ix + w] = "x"
            if 0 <= ix - 1 < S and 0 <= iy - 1 < S and G[iy - 1][ix - 1] == ".":
                G[iy - 1][ix - 1] = "y"
            a += rnd.uniform(-0.5, 0.5)
            x += math.cos(a) * 1.2; y += math.sin(a) * 1.2
            if rnd.random() < 0.08:
                walk(x, y, a + rnd.choice([-1, 1]) * 0.9, n // 3, 1)

    angles = [0.7, 3.9, 5.5, 2.3, 0.2, 3.5, 1.9, 5.0]
    for n in (2, 5, 8):
        for k in range(len([s for s in stages]) and 0, 0):
            pass
        for k in range(n):
            if k < (0 if not stages else (2 if len(stages) == 1 else 5)):
                continue
            x, y = starts[k]
            walk(x, y, angles[k], 14 if k < 4 else 7, 2 if k < 2 else 1)
        stages.append(["".join(r) for r in G])
    return stages


# ---------------------------------------------------------------- preview
def preview(path, ores, rgb):
    from PIL import Image
    cols = 8; scale = 4; pad = 6
    rows = (len(ores) + cols - 1) // cols
    img = Image.new("RGB", (cols * (S * scale + pad) + pad, rows * (S * scale + pad) + pad), (24, 24, 28))
    for i, (rows_, (name, style, seed, host, acc)) in enumerate(zip(ores, ORES)):
        pal = palette(rgb[i], host, acc)
        tile = Image.new("RGB", (S, S))
        for y in range(S):
            for x in range(S):
                c = list(pal[rows_[y][x]])
                if y == 0 or x == 0:
                    c = [v + (255 - v) * 40 // 255 for v in c]
                if y == S - 1 or x == S - 1:
                    c = [v * 175 // 255 for v in c]
                tile.putpixel((x, y), tuple(c))
        tile = tile.resize((S * scale, S * scale), Image.NEAREST)
        img.paste(tile, (pad + (i % cols) * (S * scale + pad), pad + (i // cols) * (S * scale + pad)))
    img.save(path)


def palette(base, host, acc):
    """Same math as bakeOreHD() in blockart.c."""
    def mix(c, white, mul):
        return tuple(max(0, min(255, int((v + (255 - v) * white / 100) * mul / 100))) for v in c)
    p = {}
    for k, m in zip("012345", (30, 48, 66, 84, 100, 100)):
        p[k] = mix(host, 20 if k == "5" else 0, m)
    for k, (w, m) in zip("abcdefg", ((0, 28), (0, 48), (0, 72), (0, 100), (22, 100), (45, 100), (72, 100))):
        p[k] = mix(base, w, m)
    p["u"] = mix(acc, 0, 60); p["v"] = mix(acc, 0, 100); p["w"] = mix(acc, 55, 100)
    p["k"] = mix(host, 0, 16); p["z"] = (250, 250, 245)
    return p


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "blockart_hd.c"
    ores = [make_ore(i, *o[:3]) for i, o in enumerate(ORES)]
    L = ["// GENERATED by tools/orehd_gen.py - edit the generator (or the maps by hand) and rerun.",
         "// HD ore textures (32x32) for the 3D view; letters are explained in the generator.",
         '#include "blockart.h"', "",
         "const char* const ORE_HD[ORE_ART_COUNT][32] = {"]
    for (name, style, *_), rows in zip(ORES, ores):
        L.append("    { // %s (%s)" % (name, style))
        for r in rows:
            L.append('        "%s",' % r)
        L.append("    },")
    L.append("};")
    L.append("")
    L.append("const char* const CRACK_HD[3][32] = {")
    for st in make_cracks():
        L.append("    {")
        for r in st:
            L.append('        "%s",' % r)
        L.append("    },")
    L.append("};")
    open(out, "w").write("\n".join(L) + "\n")
    print("wrote", out, len(ores), "ores")
    if len(sys.argv) > 2:
        sys.path.insert(0, ".")
        import re
        txt = open(__file__.rsplit("/", 1)[0] + "/ore_rgb.h").read()
        rgb = [tuple(map(int, m)) for m in re.findall(r"\{(\d+),(\d+),(\d+)\}", txt)]
        preview(sys.argv[2], ores, rgb)
        print("preview", sys.argv[2])


if __name__ == "__main__":
    main()
