#!/usr/bin/env python3
# Miner's Haven 3D - the pictures of the Shop's upgrades. Art only; make_upgrade_icons.py bakes them.
#
# One function per upgrade, painted in a 36 x 36 space (x right, y down, light from the top left).
# Every picture is painted twice from the same function, once per size, so each is drawn 1:1:
#   BIG   36 x 36   the card on the right of the Shop
#   SMALL 16 x 16   the list on the left (p.s is True: leave out what would turn to mush)
# The Shop's tabs get 14 x 14 ones (TABS, at the end).
#
# To add an upgrade: write a function, put it in ICONS under the name of its UP_* id with the color
# of its glow, run make_upgrade_icons.py.
import math
import numpy as np
from PIL import Image, ImageDraw

# ---------------------------------------------------------------- materials, dark to light
LEATHER = [(48, 24, 18), (82, 44, 26), (118, 66, 34), (154, 92, 46), (188, 122, 64), (220, 160, 92), (246, 204, 140)]
HIDE = [(36, 20, 20), (58, 32, 26), (84, 48, 34), (110, 66, 44), (140, 90, 60), (174, 122, 84)]
WOOD = [(54, 28, 18), (88, 48, 24), (124, 72, 34), (160, 100, 48), (196, 134, 68), (230, 176, 104)]
STEEL = [(34, 38, 58), (62, 70, 96), (98, 110, 140), (142, 156, 186), (188, 202, 224), (226, 236, 248), (255, 255, 255)]
IRON = [(22, 20, 30), (40, 38, 52), (62, 60, 76), (88, 86, 104), (120, 118, 136), (160, 158, 174), (206, 204, 216)]
GOLD = [(96, 42, 14), (150, 82, 18), (206, 132, 28), (244, 182, 46), (255, 216, 88), (255, 242, 164), (255, 255, 232)]
RED = [(66, 10, 26), (112, 18, 34), (164, 30, 40), (212, 52, 48), (240, 92, 72), (255, 146, 112), (255, 206, 178)]
BLUE = [(18, 28, 72), (28, 50, 116), (42, 84, 164), (62, 124, 208), (98, 168, 238), (154, 210, 252), (220, 242, 255)]
GREEN = [(10, 44, 34), (18, 76, 42), (32, 114, 48), (58, 156, 56), (104, 196, 74), (164, 228, 108), (226, 252, 172)]
PURPLE = [(34, 14, 66), (60, 26, 110), (94, 44, 160), (134, 70, 206), (174, 110, 236), (212, 164, 252), (244, 224, 255)]
CYAN = [(10, 50, 88), (16, 90, 132), (28, 140, 176), (62, 190, 214), (124, 226, 238), (192, 248, 250), (255, 255, 255)]
PINK = [(110, 36, 60), (158, 62, 84), (204, 100, 114), (236, 142, 146), (250, 182, 178), (255, 216, 206)]
SKIN = [(98, 46, 40), (146, 78, 56), (190, 114, 78), (226, 154, 106), (246, 190, 142), (255, 222, 184)]
PAPER = [(112, 74, 44), (160, 116, 70), (200, 158, 102), (228, 194, 136), (244, 220, 168), (254, 240, 204)]
FUR = [(104, 116, 150), (146, 162, 194), (186, 202, 226), (218, 230, 244), (240, 246, 252), (255, 255, 255)]
ROCK = [(28, 24, 36), (48, 42, 58), (72, 64, 82), (100, 90, 108), (132, 122, 138), (170, 160, 172)]
LAVA = [(120, 16, 16), (190, 36, 16), (238, 80, 20), (255, 136, 32), (255, 196, 70), (255, 240, 150)]
NIGHT = [(14, 12, 44), (24, 22, 72), (38, 36, 104), (56, 56, 140), (84, 86, 178), (124, 130, 214)]
SPORE = [(8, 62, 66), (14, 104, 92), (28, 154, 118), (72, 206, 144), (146, 242, 176), (222, 255, 220)]
DARK = (22, 12, 18)
FIRE3 = ((214, 48, 18), (255, 138, 28), (255, 226, 110))


# ---------------------------------------------------------------- outlines (lists of points)
def oval(cx, cy, rx, ry=None, rot=0, a0=0, a1=360, n=64):
    ry = rx if ry is None else ry
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    out = []
    for i in range(n + 1):
        a = math.radians(a0 + (a1 - a0) * i / n)
        u, v = rx * math.cos(a), ry * math.sin(a)
        out.append((cx + u * c - v * s, cy + u * s + v * c))
    return out


def rbox(x0, y0, x1, y1, r=0.0):
    if r <= 0:
        return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]
    r = min(r, (x1 - x0) / 2, (y1 - y0) / 2)
    return (oval(x1 - r, y0 + r, r, r, 0, -90, 0, 8) + oval(x1 - r, y1 - r, r, r, 0, 0, 90, 8)
            + oval(x0 + r, y1 - r, r, r, 0, 90, 180, 8) + oval(x0 + r, y0 + r, r, r, 0, 180, 270, 8))


def bar(x0, y0, x1, y1, r0, r1=None):
    """A line with round ends, r0 thick at the start and r1 at the end (half widths)."""
    r1 = r0 if r1 is None else r1
    a = math.degrees(math.atan2(y1 - y0, x1 - x0))
    return oval(x0, y0, r0, r0, 0, a + 90, a + 270, 12) + oval(x1, y1, r1, r1, 0, a - 90, a + 90, 12)


def curve(*pts, closed=True, n=8):
    """Smooth line through the points (Catmull-Rom)."""
    m, out = len(pts), []
    for i in range(m if closed else m - 1):
        q = [pts[(i + k) % m] if closed else pts[min(max(i + k, 0), m - 1)] for k in (-1, 0, 1, 2)]
        for j in range(n):
            t = j / n
            out.append(tuple(0.5 * (2 * q[1][d] + (q[2][d] - q[0][d]) * t + (2 * q[0][d] - 5 * q[1][d] + 4 * q[2][d] - q[3][d]) * t * t
                                    + (3 * q[1][d] - q[0][d] - 3 * q[2][d] + q[3][d]) * t ** 3) for d in (0, 1)))
    if not closed:
        out.append(pts[-1])
    return out


def rope(pts, r0, r1=None):
    """A thick line along the points, as outlines to be joined."""
    r1 = r0 if r1 is None else r1
    n = len(pts) - 1
    return [bar(*pts[i], *pts[i + 1], r0 + (r1 - r0) * i / n, r0 + (r1 - r0) * (i + 1) / n) for i in range(n)]


def star(cx, cy, r, k=0.45, n=5, rot=-90):
    return [(cx + (r if i % 2 == 0 else r * k) * math.cos(math.radians(rot + i * 180 / n)),
             cy + (r if i % 2 == 0 else r * k) * math.sin(math.radians(rot + i * 180 / n))) for i in range(2 * n)]


def turn(pts, cx, cy, deg, dx=0.0, dy=0.0, k=1.0):
    """The same outline turned around cx, cy, scaled, then moved."""
    c, s = math.cos(math.radians(deg)) * k, math.sin(math.radians(deg)) * k
    return [(cx + (x - cx) * c - (y - cy) * s + dx, cy + (x - cx) * s + (y - cy) * c + dy) for x, y in pts]


# ---------------------------------------------------------------- the painter
class Paint:
    """Paints big and shrinks: parts are lit like little models, then become crisp pixels."""

    def __init__(s, size, small):
        s.size, s.s = size, small
        s.ss = 7 if size > 20 else 14
        s.n = size * s.ss
        s.k = s.n / 36.0
        s.X, s.Y = np.meshgrid((np.arange(s.n) + 0.5) / s.k, (np.arange(s.n) + 0.5) / s.k)
        s.c = np.zeros((s.n, s.n, 3))
        s.b = np.zeros((s.n, s.n), bool)                    # solid parts (they get the outline)
        s.under, s.over = [], []                            # light behind and in front: no outline
        s.sparks = []
        s.edge = 1.5 if small else 0.8

    # -- shapes to masks
    def m(s, *polys):
        im = Image.new("L", (s.n, s.n))
        d = ImageDraw.Draw(im)
        for p in polys:
            d.polygon([(x * s.k - 0.5, y * s.k - 0.5) for x, y in p], fill=1)
        return np.asarray(im, bool)

    def dist(s, mask, reach):
        """Distance to the outside in units, up to reach."""
        n = int(math.ceil(reach * s.k)) + 1
        big = 1e6
        g = np.where(mask, big, 0.0)
        for a in range(1, s.n):                             # down, then up the columns
            g[a] = np.minimum(g[a], g[a - 1] + 1)
        for a in range(s.n - 2, -1, -1):
            g[a] = np.minimum(g[a], g[a + 1] + 1)
        g = np.minimum(g, n + 1) ** 2
        d = g.copy()
        for q in range(1, n + 1):
            d[:, q:] = np.minimum(d[:, q:], g[:, :-q] + q * q)
            d[:, :-q] = np.minimum(d[:, :-q], g[:, q:] + q * q)
        return np.minimum(np.sqrt(d) / s.k, reach)

    def blur(s, a, r):
        q = max(1, int(round(r * s.k)))
        for _ in (0, 1):                                    # a box blur down, then across
            b = np.cumsum(np.pad(a, ((q + 1, q), (0, 0)), "edge"), 0)
            a = ((b[2 * q + 1:] - b[:-2 * q - 1]) / (2 * q + 1)).T
        return a

    # -- parts
    def solid(s, shape, ramp, round=3.0, amb=0.50, k=0.62, soft=0.35, tex=None, shine=0.0, edge=True, steps=True, inside=None):
        """A part with rounded edges (round = how far in the rounding goes), lit from the top left.
        shape: an outline, a list of outlines or a mask. tex: added to the light. inside: keep to that mask."""
        a = s.mask(shape)
        if inside is not None:
            a = a & inside
        if edge:
            e = s.grow(a, s.edge) & ~a & s.b
            if inside is not None:
                e &= inside
            s.c[e] = s.c[e] * 0.22 + np.array(DARK) * 0.55
        d = s.dist(a, round)
        if soft:
            d = s.blur(d, soft)
        t = np.clip(d / round, 0, 1)
        gy, gx = np.gradient(d * s.k)
        g = np.maximum(np.hypot(gx, gy), 1e-6)
        out = 1 - t
        nx, ny, nz = -gx / g * out, -gy / g * out, np.sqrt(np.clip(1 - out * out, 0, 1))
        lit = -0.52 * nx - 0.70 * ny + 0.49 * nz
        S = amb + k * (lit - 0.49)
        if shine:
            S = S + shine * np.clip((-0.36 * nx - 0.50 * ny + 0.79 * nz - 0.93) / 0.05, 0, 1)
        if tex is not None:
            S = S + tex
        s.fill(a, ramp, S, steps)
        s.b |= a
        return a

    def fill(s, a, ramp, S, steps=True):
        r = np.array(ramp, float)
        v = np.clip(np.broadcast_to(S, a.shape), 0, 1) * (len(r) - 1)
        if steps:                                           # tones with a narrow blend between them: reads as pixel art
            f = np.floor(v)
            v = f + np.clip((v - f - 0.5) * 3.0 + 0.5, 0, 1)
        i = np.minimum(v.astype(int), len(r) - 2)
        f = (v - i)[..., None]
        s.c[a] = (r[i] * (1 - f) + r[i + 1] * f)[a]

    def mask(s, shape):
        if isinstance(shape, np.ndarray):
            return shape
        return s.m(*shape) if isinstance(shape[0], list) else s.m(shape)

    def grow(s, a, r):
        return ~(s.dist(~a, r + 0.3) >= r)

    def mark(s, shape, rgb, a=1.0, inside=None):
        """Flat paint on top of what is there (never outside the solid parts)."""
        q = s.mask(shape) & s.b
        if inside is not None:
            q &= inside
        s.c[q] = s.c[q] * (1 - a) + np.array(rgb, float) * a

    def shadow(s, shape, dx=0.8, dy=1.4, a=0.45):
        """What the next part throws on the ones below it."""
        q = np.roll(s.mask(shape), (int(dy * s.k), int(dx * s.k)), (0, 1)) & s.b
        s.c[q] = s.c[q] * (1 - a) + np.array((16, 8, 22)) * a

    def glow(s, cx, cy, r, rgb, a=0.6):
        """Light falling on the parts."""
        q = np.clip(1 - np.hypot(s.X - cx, s.Y - cy) / r, 0, 1) ** 1.5 * a
        s.c = np.clip(s.c + np.array(rgb, float) * q[..., None], 0, 255)

    def light(s, shape, rgb, a=1.0, front=True):
        """Pure light or motion, no outline: sparks, flames, speed lines, steam."""
        (s.over if front else s.under).append((s.mask(shape), np.array(rgb, float), a))

    def spark(s, x, y, r, rgb=(255, 255, 255)):
        """A four-pointed glint, placed on whole pixels at the end. r = its arms in pixels."""
        s.sparks.append((x, y, r, rgb))

    # -- to pixels
    def pixels(s):
        n, q = s.size, s.ss
        box = lambda a: a.reshape(n, q, n, q, *a.shape[2:]).mean((1, 3))
        cov = box(s.b.astype(float))
        col = box(s.c * s.b[..., None]) / np.maximum(cov, 1e-6)[..., None]
        on = cov >= 0.5
        out, alpha = np.zeros((n, n, 3)), np.zeros((n, n))

        def lay(a, rgb):
            o = a + alpha * (1 - a)
            out[:] = np.where(o[..., None] > 0, (rgb * a[..., None] + out * (alpha * (1 - a))[..., None]) / np.maximum(o, 1e-6)[..., None], out)
            alpha[:] = o
        steps = lambda c: np.round(np.clip(c, 0, 1) * 4) / 4
        for a, rgb, k in s.under:
            lay(steps(box(a.astype(float))) * k, np.broadcast_to(rgb, out.shape))
        ring = np.zeros_like(on)                            # the outline: a dark shade of the color beside it
        acc, cnt = np.zeros((n, n, 3)), np.zeros((n, n))
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            z = np.zeros_like(on)
            zc = np.zeros_like(col)
            sl = (slice(max(0, dy), n + min(0, dy)), slice(max(0, dx), n + min(0, dx)))
            sr = (slice(max(0, -dy), n + min(0, -dy)), slice(max(0, -dx), n + min(0, -dx)))
            z[sl], zc[sl] = on[sr], col[sr] * on[sr][..., None]
            ring |= z
            acc += zc
            cnt += z
        ring &= ~on
        lay(ring * 1.0, acc / np.maximum(cnt, 1)[..., None] * 0.20 + np.array(DARK) * 0.70)
        lay(on * 1.0, col)
        for a, rgb, k in s.over:
            lay(steps(box(a.astype(float))) * k, np.broadcast_to(rgb, out.shape))
        for x, y, r, rgb in s.sparks:
            px, py = int(x * n / 36.0), int(y * n / 36.0)
            for i in range(-r, r + 1):
                for X, Y in ((px + i, py), (px, py + i)):
                    if 0 <= X < n and 0 <= Y < n:
                        one = np.zeros((n, n))
                        one[Y, X] = 1.0 if abs(i) < max(1, r) else 0.55
                        lay(one, np.broadcast_to(np.array((255, 255, 255) if i == 0 else rgb, float), out.shape))
        a = np.round(np.clip(alpha, 0, 1) * 255)
        return np.dstack([np.clip(np.round(out), 0, 255), a]).astype(np.uint8)

    def noise(s, cell, amp, seed):
        g = np.random.default_rng(seed).random((int(36 / cell) + 3, int(36 / cell) + 3))
        u, v = s.X / cell, s.Y / cell
        i, j = u.astype(int), v.astype(int)
        f, h = u - i, v - j
        f, h = f * f * (3 - 2 * f), h * h * (3 - 2 * h)
        return ((g[j, i] * (1 - f) + g[j, i + 1] * f) * (1 - h) + (g[j + 1, i] * (1 - f) + g[j + 1, i + 1] * f) * h - 0.5) * 2 * amp


# ---------------------------------------------------------------- things several pictures use
def cut_gem(p, cx, cy, r, ramp):
    """A brilliant seen from the front: table, crown facets, pavilion."""
    w, t = r, r * 0.56
    top, mid, bot = cy - r * 0.72, cy - r * 0.18, cy + r * 0.98
    out = [(cx - t, top), (cx + t, top), (cx + w, mid), (cx, bot), (cx - w, mid)]
    p.solid(out, ramp, 0.6, 0.5, 0.2)
    a, b = cx - w * 0.36, cx + w * 0.36
    for pts, S in (([(cx - t, top), (cx - t * 0.1, top), (a, mid)], 0.95), ([(cx - t, top), (a, mid), (cx - w, mid)], 0.72),
                   ([(cx - t * 0.1, top), (cx + t, top), (b, mid), (a, mid)], 0.80), ([(cx + t, top), (cx + w, mid), (b, mid)], 0.42),
                   ([(cx - w, mid), (a, mid), (cx, bot)], 0.62), ([(a, mid), (b, mid), (cx, bot)], 0.46), ([(b, mid), (cx + w, mid), (cx, bot)], 0.20)):
        p.fill(p.m(pts) & p.m(out), ramp, S)
    if not p.s:
        p.mark(bar(cx - t * 0.7, top + r * 0.16, cx - t * 0.1, top + r * 0.16, 0.45), (255, 255, 255), 0.9)


def coin(p, cx, cy, r, mark=True):
    p.solid(oval(cx, cy, r), GOLD, r * 0.35, 0.52, 0.7)
    if p.s and r < 7:
        p.mark(bar(cx, cy - r * 0.35, cx, cy + r * 0.35, r * 0.17), GOLD[1])
        return
    p.solid(oval(cx, cy, r * 0.74), GOLD, 0.7, 0.50, -0.55, edge=False)
    if mark:                                                # a pickaxe struck into it
        a = [oval(cx, cy + r * 0.42, r * 0.62, r * 0.80, 0, 205, 335, 20) + oval(cx, cy + r * 0.56, r * 0.62, r * 0.66, 0, 335, 205, 20)]
        a += [bar(cx, cy - r * 0.36, cx, cy + r * 0.46, r * 0.11)]
        p.mark([turn(q, cx + 0.5, cy + 0.6, 0) for q in a], GOLD[5])
        p.mark(a, GOLD[1])


def flames(p, tongues, front=False, cols=FIRE3):
    """tongues: (foot x, foot y, tip x, tip y, half width)."""
    for i, c in enumerate(cols):
        k = 1 - i * 0.30
        sh = []
        for fx, fy, tx, ty, w in tongues:
            dx, dy = (tx - fx) * k, (ty - fy) * k
            L = math.hypot(dx, dy) + 1e-6
            ux, uy, px, py = dx / L, dy / L, -dy / L, dx / L
            w *= k
            sh.append(curve((fx - ux * w * 0.6, fy - uy * w * 0.6), (fx + px * w, fy + py * w),
                            (fx + dx * 0.45 + px * w * 0.72, fy + dy * 0.45 + py * w * 0.72), (fx + dx, fy + dy),
                            (fx + dx * 0.5 - px * w * 0.42, fy + dy * 0.5 - py * w * 0.42), (fx - px * w, fy - py * w)))
        if front:
            p.light(sh, c)
        else:
            p.light(sh, c, 1.0, False)


def steam(p, x, y, h, rgb=(236, 240, 250), a=0.7):
    pts = [(x + math.sin(i / 9 * math.pi * 1.8) * 1.3, y - h * i / 9) for i in range(10)]
    p.light(rope(pts, 1.0 if p.s else 0.75, 0.5), rgb, a)


def cap(p, cx, cy, rx, ry, ramp, spots, stem=None, tilt=0):
    """A toadstool: stem down to stem = (x, y), its cap and spots."""
    if stem:
        p.solid(curve((cx - rx * 0.26, cy), (cx + rx * 0.26, cy), (stem[0] + rx * 0.34, stem[1]), (stem[0], stem[1] + 0.6), (stem[0] - rx * 0.34, stem[1])), PAPER[1:], rx * 0.3, 0.62, 0.7)
    a = turn(oval(cx, cy, rx, ry, 0, 180, 360, 30) + oval(cx, cy, rx, ry * 0.34, 0, 0, 180, 20), cx, cy, tilt)
    q = p.solid(a, ramp, min(rx, ry) * 0.9, 0.50, 0.75)
    p.mark(turn(oval(cx, cy + ry * 0.10, rx * 0.86, ry * 0.22), cx, cy, tilt), PAPER[1], 0.85, q)
    for sx, sy, r in spots:
        p.mark(turn(oval(cx + sx * rx, cy - sy * ry, r, r * 0.8), cx, cy, tilt), (255, 246, 226), 1, q)


def hand(p, ramp, cuff):
    """An open palm seen from its side of the wrist, cupped, at the bottom of the picture."""
    p.solid(turn(rbox(12.5, 29, 23.5, 37, 1), 18, 30, 0), cuff, 1.6, 0.5, 0.7)
    for a in (bar(8.2, 24.5, 4.6, 16.5, 2.3, 1.9), bar(27.8, 24.5, 31.4, 16.5, 2.3, 1.9)):
        p.solid(a, ramp, 2.2, 0.52, 0.7)
    p.solid(curve((6.5, 21), (11, 24), (18, 25), (25, 24), (29.5, 21), (30, 26), (25.5, 31), (18, 32), (10.5, 31), (6, 26)), ramp, 3.6, 0.52, 0.75)


# ---------------------------------------------------------------- every Shop: MINING
def damage(p):
    """A steel pickaxe biting into rock."""
    p.light(star(8.5, 25, 10.5, 0.42, 8, 10), (255, 150, 40), 1, False)
    p.light(star(8.5, 25, 7.5, 0.42, 8, 10), (255, 232, 130), 1, False)
    p.solid(bar(30.5, 30.5, 14, 13, 1.9 if not p.s else 2.6), WOOD, 1.8, 0.55, 0.75)
    if not p.s:
        for t in (0.02, 0.10, 0.18):
            x, y = 30.5 - 16.5 * t, 30.5 - 17.5 * t
            p.mark(bar(x - 1.6, y + 1.5, x + 1.6, y - 1.5, 0.45), RED[2])
    head = curve((3.2, 26.5), (5.5, 15), (12.0, 8.2), (21, 4.6), (33.6, 6.2), (24.5, 9.0), (16.5, 13.4), (10.6, 18.6)) if not p.s else \
        curve((2.5, 27), (4.5, 14), (11.0, 6.5), (21, 3.0), (34, 5.5), (25, 10.5), (17.5, 14.8), (12, 20))
    q = p.solid(head, STEEL, 2.6, 0.52, 0.85)
    p.mark(curve((6.2, 21), (8.2, 14.6), (13, 10), (20.5, 6.6), (28, 6.2), (20.5, 7.9), (13.6, 11.4), (9, 15.8)), (255, 255, 255), 0.75, q)
    if not p.s:
        p.solid(turn(rbox(10.4, 9.4, 17.4, 16.4, 1), 14, 13, 45), GOLD, 1.2, 0.5, 0.7)
    for x, y, r in ((3.5, 33, 1.5), (15.5, 31.5, 1.8), (10.5, 34, 1.1)):
        if not p.s:
            p.solid(star(x, y, r, 0.8, 3, 20 * x), ROCK, 0.7, 0.62, 0.7)


def speed(p):
    """A lightning bolt striking through tap rings."""
    for r, a in (((15.5, 0.55), (10.5, 0.9)) if not p.s else ((14, 0.9),)):
        w = 1.0 if not p.s else 1.6
        ring = p.m(oval(18, 26, r, r * 0.46)) & ~p.m(oval(18, 26, r - w, (r - w) * 0.46 - 0.35))
        p.light(ring, (120, 214, 255), a, False)
    bolt = [(21.5, 1.6), (8.0, 19.6), (16.0, 19.6), (12.0, 33.6), (28.4, 13.4), (19.8, 13.4), (26.4, 1.6)]
    q = p.solid(bolt, GOLD, 1.9, 0.60, 0.75, 0.15)
    p.mark([(21.9, 3.0), (11.0, 18.0), (13.8, 18.0), (23.4, 3.0)], (255, 255, 236), 0.9, q)
    p.mark([(19.0, 19.6), (13.6, 30.4), (26, 14.8), (22.5, 14.8)], GOLD[2], 0.75, q)
    if not p.s:
        for a in ((4.5, 8.5, 8.0, 10.0), (3.5, 14.5, 6.2, 14.5), (29.5, 22.5, 32.5, 24.2), (31.0, 17.5, 34.0, 17.2)):
            p.light(bar(*a, 0.6), (255, 236, 150))


def crit(p):
    """A golden arrow dead in the middle of a target."""
    c = (15.8, 19.8)
    for i, (r, ramp) in enumerate(((14.2, RED), (10.6, FUR), (7.0, RED), (3.4, GOLD))):
        if p.s and i == 2:
            continue
        r = r if not p.s else (15, 10.4, 0, 5.4)[i]
        p.solid(oval(*c, r), ramp, 1.6 if i else 2.2, 0.54, 0.6 if i == 0 else 0.35, edge=i == 0)
    p.shadow(bar(c[0], c[1], 28, 9, 1.0), 1.4, 2.2)
    p.solid(bar(c[0], c[1], 29.5, 7.5, 0.95 if not p.s else 1.7), WOOD, 0.9, 0.62, 0.7)
    for f in ([(25.6, 9.6), (26.2, 4.4), (30.6, 1.2), (30.4, 6.4)], [(27.2, 11.2), (32.4, 10.6), (35.2, 5.8), (30.4, 6.4)]):
        p.solid(f, BLUE, 1.0, 0.60 if f[0][0] < 26 else 0.42, 0.6)
    if not p.s:
        p.spark(12, 15.5, 2, (255, 246, 190))


def critpow(p):
    """An iron gauntlet punching out of a comic-book burst."""
    p.solid(star(18, 18, 17.2, 0.60, 10, -90), RED, 2.6, 0.62, 0.6)
    q = p.solid(star(18, 18, 14.2, 0.62, 10, -90), LAVA, 2.0, 0.70, 0.4, edge=False)
    p.mark(star(18, 18, 11.4, 0.66, 10, -90), (255, 246, 190), 1, q)
    if p.s:
        p.mark(star(18, 18, 7.0, 0.7, 10, -72), (255, 255, 255), 1, q)
        return
    f = lambda s: turn(s, 18, 18, -8)
    p.solid(f(curve((9.6, 19), (11, 12.6), (18, 11.4), (25.4, 12.6), (26.6, 19), (24.8, 25.6), (18, 27.2), (11, 25.6))), STEEL, 3.6, 0.42, 0.8)
    for i in range(4):                                              # the fingers, then the thumb across them
        p.solid(f(rbox(9.5 + i * 4.25, 10.4 + (0.9 if i in (0, 3) else 0), 13.55 + i * 4.25, 19.8, 1.8)), STEEL, 1.8, 0.56, 0.95)
        p.solid(f(oval(11.6 + i * 4.25, 12.8, 1.35)), GOLD, 1.2, 0.60, 0.9)
    p.solid(f(bar(12.4, 23.4, 20.6, 21.2, 2.7, 2.2)), STEEL, 2.2, 0.60, 0.9)
    p.solid(f(rbox(12.0, 26.0, 24.0, 29.4, 0.9)), GOLD, 1.4, 0.52, 0.8)


def steady(p):
    """An open hand keeping the combo's flame alive."""
    flames(p, ((18, 19, 17, 1.5, 7.2), (13.0, 19.5, 9.6, 8.5, 4.0), (23.4, 19.5, 26.8, 6.8, 4.2)))
    p.light(curve((15.6, 20), (18, 13.0), (20.4, 20), (18, 21.6)), (255, 255, 236))
    hand(p, SKIN, BLUE)
    if not p.s:
        p.mark(bar(11.5, 27.6, 24.5, 27.6, 0.45), SKIN[1], 0.7)
        p.mark(rbox(12, 32.6, 24, 33.8), GOLD[4])
    p.glow(18, 20, 13, (255, 130, 30), 0.55)
    if not p.s:
        for x, y in ((8, 5), (28.5, 2.8), (31.5, 9.5)):
            p.light(oval(x, y, 0.75), (255, 196, 70))


def slayer(p):
    """A sword driven into a boss rock with burning eyes."""
    rock = [(5, 34), (2.2, 25), (6.0, 17.4), (12, 14.6), (23, 14.2), (30.4, 17.0), (33.8, 24), (31.4, 34)]
    q = p.solid(rock, ROCK, 5.0, 0.52, 0.8, 0.2, p.noise(3.4, 0.10, 4))
    p.mark([(6.5, 21.5), (14.0, 24.2), (13.2, 28), (8.2, 27.0)], (18, 8, 16), 0.9, q)
    p.mark([(29.5, 21.5), (22.0, 24.2), (22.8, 28), (27.8, 27.0)], (18, 8, 16), 0.9, q)
    p.mark([(7.6, 23.0), (13.2, 25.0), (12.4, 27.2), (8.8, 26.4)], (255, 84, 30), 1, q)
    p.mark([(28.4, 23.0), (22.8, 25.0), (23.6, 27.2), (27.2, 26.4)], (255, 84, 30), 1, q)
    if not p.s:
        p.mark([oval(10.8, 25.4, 0.95), oval(25.2, 25.4, 0.95)], (255, 240, 160), 1, q)
        p.mark(rope([(9, 31.2), (12.5, 30.0), (15.5, 31.6), (18.5, 30.0), (21.5, 31.6), (24, 30.0), (27, 31.2)], 0.6), (18, 8, 16), 0.9, q)
        p.mark(rope([(15.6, 15.6), (13.0, 18.4), (15.2, 20.6), (13.6, 23)], 0.7, 0.3), (18, 8, 16), 0.9, q)
        p.mark(rope([(20.4, 16), (23.4, 18.4), (21.8, 21.6)], 0.6, 0.3), (18, 8, 16), 0.9, q)
    w = 2.5 if not p.s else 3.2
    b = p.solid([(18 - w, 7), (18 + w, 7), (18 + w, 17), (18, 20.4), (18 - w, 17)], STEEL, w, 0.52, 0.85, 0)
    p.mark([(18 - w, 7), (18 - w * 0.1, 7), (18 - w * 0.1, 20), (18 - w, 17)], (255, 255, 255), 0.55, b)
    p.solid(rbox(18 - 7.2, 5.4, 18 + 7.2, 8.6, 1.3), GOLD, 1.3, 0.55, 0.8)
    p.solid(rbox(18 - 1.4, 1.6, 18 + 1.4, 5.4, 0.6), HIDE, 1.0, 0.6, 0.7)
    if not p.s:
        p.solid(oval(18, 1.9, 1.7), RED, 1.4, 0.6, 0.7)
    p.glow(10.8, 25, 6, (255, 60, 10), 0.35)
    p.glow(25.2, 25, 6, (255, 60, 10), 0.35)


# ---------------------------------------------------------------- every Shop: LOOT
def pack_body(p, ramp, dark, flap, strap):
    p.solid([oval(5.4, 25, 3.8, 6.0), oval(30.6, 25, 3.8, 6.0)], dark, 3.0, 0.55, 0.7)
    p.solid(curve((8, 11), (18, 8.5), (28, 11), (30.4, 23), (28.6, 32.4), (18, 34.4), (7.4, 32.4), (5.6, 23)), ramp, 5.0, 0.48, 0.75)
    if not p.s:
        p.solid(rbox(10.6, 23.0, 25.4, 32.2, 2.6), ramp, 1.6, 0.52, 0.7)
    f = curve((7.4, 11), (18, 8), (28.6, 11), (30.4, 18.0), (25, 21.8), (18, 23.0), (11, 21.8), (5.6, 18.0))
    p.shadow(f, 0.3, 1.6)
    p.solid(f, flap, 3.4, 0.56, 0.75)
    for x in ((13, 23) if not p.s else (18,)):
        r = 1.35 if not p.s else 2.0
        p.solid(rbox(x - r, 9.0, x + r, 26.0, 0.8), strap, 0.9, 0.55, 0.6)
        p.solid(rbox(x - r - 1.0, 19.6, x + r + 1.0, 24.0, 0.8), GOLD, 1.0, 0.62, 0.8)
        if not p.s:
            p.mark(rbox(x - 0.9, 21.0, x + 0.9, 22.8), strap[0])


def pack(p):
    """A leather miner's pack with a bedroll strapped on top."""
    p.solid(rbox(5.6, 3.0, 30.4, 10.6, 3.6), RED, 3.2, 0.50, 0.85)
    if not p.s:
        for x in (6.8, 29.2):
            p.mark(oval(x, 6.8, 1.0, 2.2), RED[5], 0.7)
        for x in (13, 23):
            p.solid(rbox(x - 1.3, 2.4, x + 1.3, 11, 0.6), HIDE, 0.9, 0.55, 0.6)
    pack_body(p, LEATHER, HIDE, LEATHER, HIDE)


def value(p):
    """Stacks of gold, worth more every level."""
    def stack(x, foot, n, r):
        for i in range(n):
            y = foot - i * 2.9
            p.solid(curve((x - r, y - 1.8), (x, y - 3.2), (x + r, y - 1.8), (x + r, y + 0.6), (x, y + 2.6), (x - r, y + 0.6)), GOLD, 1.2, 0.36, 0.8)
            q = p.solid(oval(x, y - 1.7, r, r * 0.36), GOLD, 1.0, 0.70, 0.5, edge=False)
            if i == n - 1:
                p.mark(oval(x, y - 1.7, r * 0.6, r * 0.19), GOLD[2], 0.8, q)
    if p.s:
        p.solid(oval(12.6, 21.6, 12.0), GOLD, 3.0, 0.60, 0.8)
        p.solid(oval(12.6, 21.6, 7.8), GOLD, 1.0, 0.54, -0.4, edge=False)
        p.mark(bar(12.6, 18.4, 12.6, 24.8, 1.3), GOLD[1])
        p.solid([(27.0, 0.6), (36.0, 11.4), (30.6, 11.4), (30.6, 21.6), (23.4, 21.6), (23.4, 11.4), (18, 11.4)], GREEN, 2.4, 0.66, 0.8)
        return
    stack(9.0, 31, 4, 7.0)
    stack(25.6, 31, 3, 7.4)
    coin(p, 17.6, 25.6, 8.2)
    p.solid([(25.6, 1.6), (33.8, 10.4), (29.0, 10.4), (29.0, 18.6), (22.2, 18.6), (22.2, 10.4), (17.4, 10.4)], GREEN, 2.0, 0.60, 0.85, 0.15)
    p.mark([(25.6, 3.4), (20.4, 9.2), (22.4, 9.2), (26.2, 5.0)], GREEN[6], 0.85)
    p.spark(12.6, 21.8, 2, (255, 246, 190))


def cart(p):
    """The Mine Cart, heaped with ore, rolling along its rail."""
    p.solid(rbox(0.6, 32.4, 35.4, 34.6, 0.4), IRON, 0.9, 0.58, 0.7)
    if not p.s:
        for x in (4, 13, 22, 31):
            p.solid(rbox(x - 1.8, 34.0, x + 1.8, 36.4), WOOD, 0.8, 0.5, 0.6)
    ore = ((9.6, 11.0, 4.6, GOLD), (26.6, 11.2, 4.6, RED), (18.0, 8.2, 6.0, CYAN))
    for x, y, r, ramp in ore:
        if p.s:
            p.solid(oval(x, y, r * 1.05), ramp, r * 0.9, 0.60, 0.9)
        elif ramp is CYAN:
            cut_gem(p, x, y, r * 1.1, ramp)
        else:
            a = [(x + r * c, y + r * d) for c, d in ((-1, 0.2), (-0.6, -0.7), (0.2, -1.0), (0.9, -0.5), (1, 0.4), (0.3, 1), (-0.6, 0.9))]
            p.solid(a, ramp, r * 0.75, 0.56, 0.95, 0.1, shine=0.35)
    body = [(3.2, 13.4), (32.8, 13.4), (29.2, 28.2), (6.8, 28.2)]
    p.solid(body, WOOD, 1.6, 0.46, 0.75, tex=np.where((p.Y * 10 % 47) < 5, -0.22, 0) if not p.s else None)
    p.shadow(rbox(2.0, 11.6, 34.0, 15.2, 1.4), 0, 1.5)
    p.solid(rbox(1.8, 11.8, 34.2, 15.4, 1.4), STEEL, 1.4, 0.48, 0.85)
    if not p.s:
        for a in ([(7.0, 15.4), (9.8, 15.4), (11.8, 28.2), (9.2, 28.2)], [(26.2, 15.4), (29.0, 15.4), (26.8, 28.2), (24.2, 28.2)]):
            p.solid(a, IRON, 0.9, 0.58, 0.7)
        for x, y in ((8.8, 18), (10.2, 25.6), (27.2, 18), (25.8, 25.6)):
            p.mark(oval(x, y, 0.7), STEEL[5])
        coin(p, 18, 21.6, 4.0, False)
    p.solid(rbox(5.8, 26.8, 30.2, 29.4, 0.6), IRON, 1.0, 0.56, 0.7)
    for x in (10.6, 25.4):
        p.solid(oval(x, 29.6, 4.2 if not p.s else 4.8), IRON, 1.6, 0.52, 0.8)
        p.solid(oval(x, 29.6, 1.7), STEEL if not p.s else GOLD, 1.3, 0.58, 0.8)
    if not p.s:
        p.spark(14.2, 4.8, 2, (210, 255, 255))


def luck(p):
    """A four-leaf clover with a drop of dew."""
    p.solid(rope(curve((18.0, 17.0), (18.4, 25), (20.4, 30.4), (24.6, 34.0), closed=False), 1.7 if not p.s else 2.4, 1.0 if not p.s else 1.8), GREEN[:-1], 1.4, 0.42, 0.7)
    for i, (dx, dy) in enumerate(((-1, -1), (1, -1), (-1, 1), (1, 1))):
        c = (18.0, 16.0)
        # a heart with its tip at the clover's middle
        h = curve((0, 0.4), (4.6, -4.6), (6.9, -9.4), (5.0, -13.4), (1.7, -13.4), (0, -11.0), (-1.7, -13.4), (-5.0, -13.4), (-6.9, -9.4), (-4.6, -4.6))
        rot = {(-1, -1): -45, (1, -1): 45, (-1, 1): -135, (1, 1): 135}[(dx, dy)]
        k = 1.12 if not p.s else 1.18
        a = [(x * k + c[0], y * k + c[1]) for x, y in h]
        a = turn(a, c[0], c[1], rot)
        q = p.solid(a, GREEN, 3.4, 0.56 - (0.06 if dy > 0 else 0), 0.8)
        if not p.s:
            v = turn([(c[0] - 0.4, c[1] - 3), (c[0] + 0.4, c[1] - 3), (c[0] + 0.15, c[1] - 11), (c[0] - 0.15, c[1] - 11)], c[0], c[1], rot)
            p.mark(v, GREEN[5], 0.8, q)
            for sd in (-1, 1):
                v = turn(bar(c[0], c[1] - 6.0, c[0] + sd * 3.4, c[1] - 10.0, 0.35, 0.2), c[0], c[1], rot)
                p.mark(v, GREEN[5], 0.45, q)
    if not p.s:
        p.solid(oval(25.6, 9.4, 1.9, 2.1), CYAN, 1.8, 0.66, 0.9)
        p.mark(oval(25.0, 8.7, 0.6), (255, 255, 255))
        p.spark(8, 7, 2, (240, 255, 200))
        p.spark(30.5, 27.0, 1, (255, 240, 150))


def chest(p):
    """A treasure chest thrown open, gold light pouring out."""
    lid = curve((3.8, 14.8), (4.4, 7.2), (9.4, 3.8), (18, 2.8), (26.6, 3.8), (31.6, 7.2), (32.2, 14.8), (18, 15.6))
    p.solid(lid, HIDE, 2.4, 0.50, 0.75)
    p.mark(curve((6.4, 14.8), (7.2, 9.0), (11, 6.6), (18, 5.8), (25, 6.6), (28.8, 9.0), (29.6, 14.8), (18, 15.4)), (52, 18, 20), 0.95)
    if not p.s:
        for x in (6.6, 29.4):
            p.solid(curve((x - 1.5, 15), (x - 1.3, 7.4), (x, 5.0), (x + 1.3, 7.4), (x + 1.5, 15)), GOLD, 0.9, 0.50, 0.7)
    for i, (x, y, r) in enumerate(((8.4, 16.0, 3.4), (27.6, 16.0, 3.4), (13.4, 14.0, 4.0), (22.8, 14.0, 4.0), (18.0, 12.6, 4.4))):
        p.solid(oval(x, y, r, r * 0.9), GOLD, r * 0.7, 0.66, 0.6)
    if not p.s:
        cut_gem(p, 12.6, 12.2, 3.6, RED)
        cut_gem(p, 23.6, 11.6, 3.8, CYAN)
    p.solid(rbox(3.2, 17.2, 32.8, 33.2, 1.4), WOOD, 1.8, 0.48, 0.75, tex=np.where(np.abs((p.Y - 17.2) % 5.4 - 5.1) < 0.35, -0.25, 0) if not p.s else None)
    for x in ((5.0, 31.0) if not p.s else ()):
        p.solid(rbox(x - 1.8, 17.2, x + 1.8, 33.2, 0.6), GOLD, 1.0, 0.50, 0.75)
    p.solid(rbox(2.6, 16.2, 33.4, 19.8, 0.9), GOLD, 1.3, 0.55, 0.8)
    p.solid(rbox(14.4, 17.8, 21.6, 25.8, 1.6), STEEL if p.s else GOLD, 1.5, 0.58, 0.85)
    p.mark([oval(18, 20.8, 1.35), [(17.3, 21), (18.7, 21), (19.2, 24), (16.8, 24)]], (58, 22, 14))
    p.glow(18, 14, 14, (255, 190, 60), 0.35)
    if not p.s:
        p.spark(17.6, 9.4, 2, (255, 250, 200))
        p.spark(30.5, 13.4, 1, (255, 250, 200))


def haggle(p):
    """A price tag with the price struck down, and the coins you keep."""
    T = lambda s: turn(s, 18, 15, 22, -0.2, 0.8)
    if p.s:                                                         # just the tag, standing up
        q = p.solid([(18, 0.6), (31, 9.6), (31, 35.4), (5, 35.4), (5, 9.6)], PAPER, 2.0, 0.72, 0.7)
        p.mark(oval(18, 7.4, 2.4), RED[2], 1, q)
        p.solid([(14.4, 13), (21.6, 13), (21.6, 20.6), (28.4, 20.6), (18, 32.0), (7.6, 20.6), (14.4, 20.6)], GREEN, 1.8, 0.52, 0.75)
        return
    p.solid(rope(curve((8.8, 9.8), (4.0, 9.2), (2.6, 5.0), (6.4, 2.4), (10.6, 4.4), (10.4, 9.4), closed=False), 0.75), RED, 0.7, 0.62, 0.6)
    q = p.solid(T([(3.0, 15.2), (8.4, 6.6), (31.0, 6.6), (33.0, 8.6), (33.0, 21.8), (31.0, 23.8), (8.4, 23.8)]), PAPER, 1.8, 0.68, 0.7)
    hx, hy = T([(8.6, 15.2)])[0]
    p.solid(oval(hx, hy, 2.6), GOLD, 1.0, 0.56, 0.8)
    p.mark(oval(hx, hy, 1.3), (40, 22, 22))
    dn = T([(19.3, 8.6), (24.1, 8.6), (24.1, 14.6), (28.6, 14.6), (21.7, 22.0), (14.8, 14.6), (19.3, 14.6)])
    p.solid(dn, GREEN, 1.6, 0.58, 0.75, 0.15)
    coin(p, 12.4, 28.4, 6.2)
    coin(p, 5.4, 30.4, 4.4, False)


def bounty(p):
    """A wanted poster and the purse that comes with it."""
    a = [(4.0, 3.4), (26.6, 2.4), (28.0, 30.6), (22, 31.8), (16.4, 30.6), (10, 32.2), (5.4, 31.0)]
    q = p.solid(a, PAPER, 1.6, 0.70, 0.6, tex=p.noise(5, 0.07, 3))
    if not p.s:
        p.mark(rbox(7.6, 7.4, 23.8, 9.6), PAPER[0], 0.95, q)                       # WANTED
        for x in (10.0, 12.6, 15.2, 17.8, 20.6):
            p.mark(rbox(x - 0.35, 7.2, x + 0.35, 9.8), PAPER[4], 1, q)
        p.mark(rbox(8.4, 11.6, 23.2, 24.0), PAPER[1], 0.55, q)
    c = (15.8, 18.2) if not p.s else (15.0, 14.0)
    k = 1.0 if not p.s else 1.5                                                    # a boss's face
    f = lambda pts: [(c[0] + (x - 15.8) * k, c[1] + (y - 18.2) * k) for x, y in pts]
    p.mark(f([(10.8, 23.4), (10.4, 17), (13.4, 13.6), (18.6, 13.4), (21.4, 17), (20.8, 23.4)]), ROCK[1], 1, q)
    p.mark(f([(12.0, 17.2), (15.0, 18.6), (14.6, 20.0), (12.4, 19.4)]), RED[3], 1, q)
    p.mark(f([(19.6, 17.2), (16.8, 18.6), (17.2, 20.0), (19.2, 19.4)]), RED[3], 1, q)
    if not p.s:
        p.mark(rbox(8.0, 26.0, 16.0, 27.0), PAPER[0], 0.8, q)
        p.mark(rbox(8.0, 28.2, 13.6, 29.2), PAPER[0], 0.6, q)
    p.solid(oval(15.4, 3.4, 2.2 if not p.s else 3.2), RED, 1.9, 0.60, 0.9)
    bag = curve((20.6, 23.6), (17.6, 29.6), (19.2, 34.0), (26.4, 35.0), (33.4, 34.0), (35.0, 29.6), (31.8, 23.6), (26.2, 22.6)) if not p.s else \
        curve((20, 22), (15.6, 29.0), (17.4, 34.4), (25.6, 35.4), (33.6, 34.4), (35.2, 29.0), (31, 22), (25.5, 20.6))
    p.shadow(bag, -0.8, 0.8)
    p.solid(curve((21.6, 17.4), (26.2, 19.4), (30.8, 17.4), (30.0, 23), (22.4, 23)), LEATHER, 1.6, 0.56, 0.7)
    p.solid(bag, LEATHER, 5.0, 0.52, 0.8)
    p.solid(rbox(21.6, 21.8, 30.8, 24.0, 1.0), GOLD if p.s else RED, 1.0, 0.55, 0.7)
    if not p.s:
        coin(p, 26.4, 29.4, 3.6, False)
        p.mark(bar(26.4, 28.0, 26.4, 30.8, 0.6), GOLD[1])


# ---------------------------------------------------------------- every Shop: EXTRAS
def paw(cx, cy, k=1.0):
    return [curve(*[(cx + x * k, cy + y * k) for x, y in ((0, -1.6), (3.6, 0.6), (5.2, 4.4), (2.8, 6.2), (0, 5.4), (-2.8, 6.2), (-5.2, 4.4), (-3.6, 0.6))]),
            oval(cx - 5.9 * k, cy - 1.0 * k, 1.8 * k, 2.4 * k, -24), oval(cx - 2.3 * k, cy - 4.8 * k, 1.9 * k, 2.6 * k, -8),
            oval(cx + 2.3 * k, cy - 4.8 * k, 1.9 * k, 2.6 * k, 8), oval(cx + 5.9 * k, cy - 1.0 * k, 1.8 * k, 2.4 * k, 24)]


def petdmg(p):
    """A champion's medal with a paw on it."""
    for a, S in (([(9.0, 0.6), (17.0, 0.6), (21.4, 13.0), (15.4, 15.0)], 0.44), ([(27.0, 0.6), (19.0, 0.6), (14.6, 13.0), (20.6, 15.0)], 0.60)):
        p.solid(a, BLUE, 1.2, S, 0.6)
        if not p.s:
            x0, x1 = (a[0][0] + a[1][0]) / 2, (a[2][0] + a[3][0]) / 2
            p.mark(bar(x0, 0, x1, 14.6, 0.9), (244, 248, 255), 0.95, p.m(a))
    if not p.s:
        p.solid(star(18, 23.0, 13.0, 0.88, 14), GOLD, 1.4, 0.44, 0.75)
    p.solid(oval(18, 23.0, 11.2 if not p.s else 12.6), GOLD, 2.2, 0.56, 0.8)
    p.solid(oval(18, 23.0, 8.8 if not p.s else 9.8), RED, 1.0, 0.44, -0.5)
    if p.s:
        p.solid(paw(18, 23.0, 1.10), PAPER[2:], 1.0, 0.85, 0.4, edge=False)
    else:
        p.shadow(paw(18, 23.0, 1.0), 0.5, 0.8, 0.5)
        p.solid(paw(18, 23.0, 1.0), GOLD, 1.3, 0.78, 0.55, edge=False)
        p.spark(10.4, 16.0, 2, (255, 250, 200))


def walk(p):
    """A traveler's boot with wings, already leaving."""
    for x0, x1, y in (((0.6, 8.0, 14.0), (2.4, 8.4, 20.0), (0.6, 7.4, 26.0)) if not p.s else ((0, 8, 13), (0, 7, 24))):
        p.light(bar(x0, y, x1, y, 0.65 if not p.s else 1.1), (190, 230, 255), 0.9)
    boot = curve((11.8, 6.8), (22.2, 6.2), (22.6, 14), (23.8, 19.6), (30.6, 22.6), (33.4, 26.8), (32.8, 30.2), (11.4, 30.4), (9.8, 26), (11.8, 16))
    p.solid(boot, LEATHER, 4.0, 0.50, 0.8)
    p.solid(rbox(9.6, 29.0, 34.0, 32.8, 1.6), HIDE, 1.4, 0.46, 0.8)
    if not p.s:
        p.solid(rbox(9.6, 31.4, 15.6, 35.0, 0.8), HIDE, 1.2, 0.38, 0.7)
        for i in range(4):
            p.mark(bar(20.4 + i * 1.7, 12.6 + i * 3.2, 23.8 + i * 1.5, 11.8 + i * 2.9, 0.5), PAPER[5])
        p.mark(curve((26.0, 27.6), (28.6, 25.4), (32.4, 27.8), (32.6, 28.8), (26.4, 28.8)), LEATHER[1], 0.55)
    p.solid(rbox(10.6, 4.2, 23.4, 9.0, 2.2), RED, 1.9, 0.56, 0.8)
    for i, (L, rot) in enumerate(((14.4, -34), (12.0, -14), (9.2, 8))):               # three feathers
        bx, by = 16.0, 19.2 - i * 0.2
        L *= 1.0 if not p.s else 1.1
        q = turn(curve((bx + 1.4, by - 2.0), (bx - L * 0.5, by - 3.4), (bx - L, by - 0.6), (bx - L * 0.5, by + 1.8), (bx + 1.4, by + 2.0)), bx, by, rot + 52)
        p.solid(q, FUR, 1.7, 0.80 - i * 0.04, 0.7, edge=not p.s)
    p.solid(oval(16.4, 19.0, 2.4), GOLD, 1.8, 0.60, 0.9)


def brew(p):
    """A potion with a clock in it: it lasts."""
    p.solid(rbox(14.6, 1.2, 21.4, 6.4, 1.0), WOOD, 1.4, 0.56, 0.7)
    p.solid(rbox(14.2, 6.0, 21.8, 14.0, 0.8), CYAN, 2.2, 0.60, 0.6)
    glass = curve((14.6, 11.6), (21.4, 11.6), (27.4, 15.0), (31.0, 22.4), (28.2, 30.6), (18, 34.4), (7.8, 30.6), (5.0, 22.4), (8.6, 15.0))
    q = p.solid(glass, PURPLE, 6.5, 0.46, 0.75, 0.6)
    p.mark(p.m(glass) & (p.Y < 18.2 + 0.7 * np.sin(p.X * 0.9)), (206, 220, 250), 0.62, q)
    p.mark(p.m(glass) & (np.abs(p.Y - 18.6 - 0.7 * np.sin(p.X * 0.9)) < 0.6), PURPLE[5], 1, q)
    p.solid(rbox(12.6, 5.4, 23.4, 8.6, 1.4), CYAN, 1.3, 0.66, 0.7)
    r = 7.4 if not p.s else 8.8
    p.solid(oval(18, 24.6, r), GOLD, 1.5, 0.54, 0.85)
    p.solid(oval(18, 24.6, r - 1.8), FUR, 1.0, 0.86, -0.3)
    if not p.s:
        for i in range(12):
            a = math.radians(i * 30)
            p.mark(oval(18 + 4.5 * math.cos(a), 24.6 + 4.5 * math.sin(a), 0.5 if i % 3 == 0 else 0.25), (60, 50, 90))
    p.mark([bar(18, 24.6, 18, 20.8 if not p.s else 19.8, 0.6 if not p.s else 1.1), bar(18, 24.6, 21.2, 26.0, 0.6 if not p.s else 1.1)], (60, 26, 80))
    if not p.s:
        p.mark(curve((8.2, 19.6), (10.2, 15.8), (12.6, 14.6), (10.0, 18.2), (8.2, 23.0), closed=True), (255, 255, 255), 0.85, q)
        for x, y, r in ((26.4, 27.4, 0.9), (28.2, 23.4, 0.7), (10.2, 28.8, 0.8)):
            p.mark(oval(x, y, r), PURPLE[5], 0.9, q)


def tackle(p):
    """A bobber on the water and a worm on the hook."""
    p.light(p.m(oval(12.0, 28.6, 11.4, 4.4)) & ~p.m(oval(12.0, 28.6, 9.8, 3.1)), (150, 220, 255), 0.9, False)
    if not p.s:
        p.light(p.m(oval(12.0, 29.0, 7.8, 2.6)), (98, 168, 238), 0.7, False)
    if p.s:
        p.solid(rbox(10.4, 2, 13.8, 10, 0.8), GOLD, 0.8, 0.62, 0.7)
    else:
        p.solid(rbox(11.2, 2.4, 13.2, 9.4, 0.8), WOOD, 0.8, 0.62, 0.7)
    b = oval(12.2, 18.0, 9.0)
    q = p.solid(b, FUR, 7.0, 0.62, 0.9, 0.6)
    p.fill(p.m(b) & (p.Y < 17.8 + 1.2 * np.cos((p.X - 12.2) / 6)), RED, 0.62 - (p.X - 12.2) * 0.022 - (p.Y - 14) * 0.028)
    p.mark(p.m(b) & (np.abs(p.Y - 18.2 - 1.2 * np.cos((p.X - 12.2) / 6)) < 0.55), DARK, 0.8, q)
    p.mark(oval(8.8, 13.0, 1.7, 2.3, 30), (255, 226, 214), 0.95, q)
    p.solid(rbox(9.6, 7.8, 14.8, 10.8, 1.2), GOLD, 1.1, 0.6, 0.8)
    if p.s:
        p.solid(rope(curve((31.4, 6), (31.4, 14), (31.2, 23), (27.4, 28.0), (23.6, 23.6), closed=False), 1.6), STEEL, 0.9, 0.66, 0.8)
        return
    p.light(rope(curve((12.2, 2.6), (18, 1.0), (26, 1.4), (31.2, 4.6), closed=False), 0.4), (232, 240, 250), 0.9)
    p.solid(rope(curve((31.2, 8.4), (31.2, 15), (31.2, 24.4), (29.6, 29.6), (25.8, 31.0), (22.6, 28.0), (22.6, 24.0), closed=False), 1.1), STEEL, 1.0, 0.64, 0.8)
    p.solid([(21.4, 27.0), (22.4, 20.6), (25.6, 26.0), (23.6, 25.4)], STEEL, 0.9, 0.70, 0.5, edge=False)
    p.solid(p.m(oval(31.2, 6.6, 2.5)) & ~p.m(oval(31.2, 6.6, 1.15)), STEEL, 0.9, 0.64, 0.7)
    p.solid(rope(curve((34.2, 21.6), (33.2, 25.6), (29.6, 25.4), (28.6, 29.0), (30.6, 32.6), (27.4, 34.4), (23.4, 32.8), closed=False), 1.7, 1.3), PINK, 1.5, 0.60, 0.8)
    p.mark([oval(33.8, 22.6, 0.45)], (60, 20, 40))


# ---------------------------------------------------------------- Haven: The Shop (Barnaby)
def note(p, x, y, k, ramp=GOLD):
    p.solid([oval(x - 3.8 * k, y + 3.0 * k, 2.5 * k, 1.9 * k, -20), oval(x + 3.6 * k, y + 1.8 * k, 2.5 * k, 1.9 * k, -20),
             rbox(x - 2.4 * k, y - 6.4 * k, x - 1.2 * k, y + 3 * k), rbox(x + 5.0 * k, y - 7.6 * k, x + 6.2 * k, y + 1.8 * k),
             [(x - 2.4 * k, y - 6.6 * k), (x + 6.2 * k, y - 8.0 * k), (x + 6.2 * k, y - 4.8 * k), (x - 2.4 * k, y - 3.4 * k)]], ramp, 0.9, 0.66, 0.6)


def rhythm(p):
    """Leather gloves that keep the beat."""
    g = LEATHER
    if not p.s:                                                     # the second glove, behind
        for i, (x, y0) in enumerate(((21.4, 12.6), (25.2, 11.6), (28.8, 13.0))):
            p.solid(turn(bar(x, 22, x, y0, 1.9), 25, 26, 16), HIDE, 1.8, 0.60, 0.7)
        p.solid(turn(rbox(19.4, 18.4, 31.0, 30.8, 3.2), 25, 26, 16), HIDE, 3.0, 0.56, 0.7)
    dx = 0 if not p.s else 3.6
    for i, (x, y0) in enumerate(((7.4, 10.8), (11.4, 8.6), (15.4, 8.6), (19.2, 11.0))):
        p.solid(turn(bar(x + dx, 22, x + dx, y0, 2.05), 13 + dx, 28, -6), g, 2.0, 0.56, 0.8)
    p.solid(turn(bar(20.2 + dx, 24.6, 25.0 + dx, 18.0, 2.6, 2.1), 13 + dx, 28, -6), g, 2.2, 0.56, 0.8)
    q = p.solid(turn(rbox(5.2 + dx, 18.0, 21.4 + dx, 30.6, 3.6), 13 + dx, 28, -6), g, 3.4, 0.54, 0.75)
    p.solid(turn(rbox(4.6 + dx, 28.4, 21.6 + dx, 34.2, 1.4), 13 + dx, 28, -6), RED, 1.7, 0.54, 0.8)
    if not p.s:
        for x in (7.4, 11.4, 15.4, 19.0):                           # brass knuckle studs
            p.solid(turn(oval(x, 19.8, 1.3), 13, 28, -6), GOLD, 1.1, 0.62, 0.9)
        p.mark(turn(rbox(6, 30.6, 20.4, 31.8), 13, 28, -6), GOLD[4])
        note(p, 26.6, 9.4, 1.0)
        for a in ((20.6, 3.4, 18.6, 1.6), (34.6, 13.8, 35.4, 16.0), (33.6, 1.8, 35, 0.4)):
            p.light(bar(*a, 0.5), (255, 236, 150))
    else:
        p.mark(turn(rbox(6 + dx, 30.0, 24 + dx, 32.0), 13 + dx, 28, -6), GOLD[4])


def polish(p):
    """A diamond coming up brilliant under the cloth."""
    cut_gem(p, 17.4, 14.4, 13.4, CYAN)
    cloth = curve((3.0, 24.4), (9.6, 23.0), (15.6, 26.4), (22.4, 22.4), (29.0, 20.6), (34.4, 24.0), (33.0, 30.6), (34.0, 34.2), (24, 33.0), (17, 35.0), (9, 33.2), (2.4, 34.6), (4.0, 29.6))
    p.shadow(cloth, 0, -1.2, 0.35)
    fold = p.X * 0.52 + 1.4 * np.sin(p.Y * 0.16) + p.Y * 0.10
    q = p.solid(cloth, PAPER, 2.4, 0.66, 0.7, tex=0.20 * np.sin(fold) if not p.s else None)
    y = 31.0 + 0.8 * np.sin(p.X * 0.5)
    p.mark(p.m(cloth) & (np.abs(p.Y - y) < (1.0 if not p.s else 1.6)), RED[3], 0.95, q)
    if not p.s:
        p.mark(p.m(cloth) & (np.abs(p.Y - y + 2.1) < 0.4), RED[3], 0.95, q)
        p.spark(28.4, 6.0, 3, (214, 252, 255))
        p.spark(5.4, 5.6, 2, (214, 252, 255))
        p.spark(32.6, 14.8, 1, (214, 252, 255))
    else:
        p.spark(31, 5, 1, (214, 252, 255))


def treasmap(p):
    """An old map: the dotted trail, and the X."""
    a = curve((3.2, 7.2), (10.6, 4.4), (18, 6.6), (26.2, 4.2), (33.0, 6.6), closed=False) + curve((33.4, 28.8), (26, 27.2), (18, 30.2), (10.4, 27.4), (2.8, 30.2), closed=False)
    q = p.solid(a, PAPER, 1.8, 0.68, 0.6, tex=0.10 * np.cos((p.X - 3) / 15 * 2 * math.pi) + p.noise(4, 0.06, 8))
    if not p.s:
        p.mark(curve((5.0, 9.6), (11.8, 8.2), (14.8, 11.6), (11.6, 16.4), (5.4, 15.6)), GREEN[4], 0.65, q)       # land and sea
        p.mark(curve((22.0, 24.8), (27.2, 21.8), (33, 23.0), (33, 28), (25, 27.6)), BLUE[4], 0.55, q)
        for x, y in ((7.6, 11.8), (11.0, 11.2)):
            p.mark([(x - 1.8, y + 2.2), (x, y - 1.6), (x + 1.8, y + 2.2)], GREEN[1], 0.9, q)
        for x in (10.6, 18, 26.0):
            p.mark(rbox(x - 0.3, 3, x + 0.3, 31), PAPER[1], 0.5, q)
    for x, y in (((8.0, 23.6), (11.4, 22.0), (14.6, 20.0), (17.2, 17.2), (20.0, 15.0)) if not p.s else ((8, 23), (14, 20), (19, 15.5))):
        p.mark(oval(x, y, 0.95 if not p.s else 1.6), PAPER[0], 1, q)
    c, r = (26.0, 12.0), 3.8 if not p.s else 5.2
    w = 1.25 if not p.s else 2.0
    X = [bar(c[0] - r, c[1] - r, c[0] + r, c[1] + r, w), bar(c[0] + r, c[1] - r, c[0] - r, c[1] + r, w)]
    p.shadow(X, 0.5, 0.7, 0.4)
    p.solid(X, RED, 1.2, 0.62, 0.7, edge=False)
    for y0, y1 in ((3.2, 31.0),):                                                   # rolled ends
        for x in (3.0, 33.0):
            p.solid(rbox(x - 2.1, y0, x + 2.1, y1, 2.0), PAPER, 1.9, 0.50, 0.8)
    if not p.s:                                                                     # a brass compass on the corner
        p.solid(oval(12.4, 29.0, 6.2), GOLD, 1.6, 0.54, 0.85)
        p.solid(oval(12.4, 29.0, 4.5), FUR, 0.9, 0.84, -0.3)
        p.mark([(12.4 + 2.6, 29.0 - 3.0), (12.4 + 1.0, 29.6), (12.4 - 0.8, 28.2)], RED[3])
        p.mark([(12.4 - 2.6, 29.0 + 3.0), (12.4 + 1.0, 29.6), (12.4 - 0.8, 28.2)], BLUE[1])


# ---------------------------------------------------------------- Crimson: The Ember Forge (Cinda)
def anvil(p, y=22.0):
    p.solid([(10.4, y + 5.0), (25.6, y + 5.0), (23.4, y + 9.0), (29.0, 35.0), (7.0, 35.0), (12.6, y + 9.0)], IRON, 2.0, 0.44, 0.75)
    top = [(1.0, y + 0.6), (8.0, y), (33.0, y), (33.0, y + 5.2), (26, y + 6.6), (10, y + 6.6), (5.4, y + 4.4)]
    q = p.solid(top, IRON, 1.8, 0.56, 0.85)
    p.mark(rbox(5, y + 0.2, 33, y + 1.3), IRON[6], 0.75, q)


def temper(p):
    """A blade glowing on the anvil, sparks off the last hammer blow."""
    anvil(p, 22.4)
    blade = turn([(2.0, 15.6), (6.6, 12.8), (25.6, 12.8), (25.6, 18.4), (6.6, 18.4)], 18, 16, -16, 1.0, 1.6)
    q = p.solid(blade, LAVA, 2.4, 0.66, 0.75, 0.1)
    p.mark(turn([(3.6, 15.6), (7.2, 14.4), (25, 14.4), (25, 16.8), (7.2, 16.8)], 18, 16, -16, 1.0, 1.6), (255, 246, 186), 0.9, q)
    p.solid(turn(rbox(24.6, 10.6, 27.4, 20.6, 0.9), 18, 16, -16, 1.0, 1.6), GOLD, 1.1, 0.55, 0.8)
    p.solid(turn(rbox(27.2, 13.8, 34.0, 17.4, 1.0), 18, 16, -16, 1.0, 1.6), HIDE, 1.4, 0.58, 0.8)
    p.glow(16, 21, 12, (255, 90, 10), 0.6)
    s = ((7.4, 11.0, 4.0, 5.4), (13.0, 9.0, 12.4, 2.6), (19.0, 8.0, 22.6, 2.2), (4.4, 14.6, 1.4, 12.6))
    for a in (s if not p.s else s[:3]):
        p.light(bar(*a, 0.9 if not p.s else 1.6, 0.35 if not p.s else 0.9), (255, 206, 90))
    if not p.s:
        for x, y in ((8.6, 4.6), (17.6, 4.4), (27.4, 4.2), (1.8, 7.4), (25.0, 7.6)):
            p.light(oval(x, y, 0.6), (255, 150, 40))


def molten(p):
    """A star of black rock, split open and dripping lava."""
    flames(p, ((9.0, 14, 5.0, 2.6, 3.6), (18.0, 12, 18.6, -1.0, 4.4), (27.0, 14, 31.0, 2.6, 3.6)))
    a = star(18, 18.4, 16.2, 0.54, 5, -90)
    q = p.solid(a, ROCK, 3.4, 0.44, 0.8, 0.15)
    hot = p.m(*[bar(18, 18.4, 18 + r * math.cos(math.radians(t)), 18.4 + r * math.sin(math.radians(t)), 1.5 if not p.s else 2.4, 0.5)
                for t, r in ((-90, 12.0), (-18, 11.6), (54, 11.8), (126, 11.8), (198, 11.6))])
    core = p.m(star(18, 18.4, 7.8, 0.6, 5, -90))
    p.fill((hot | core) & q, LAVA, 0.52)
    p.fill(p.m(star(18, 18.4, 5.2, 0.6, 5, -90)) & q, LAVA, 0.95)
    if not p.s:
        for x0, y0, x1, y1 in ((12.0, 13.8, 9.0, 12.8), (24.0, 13.8, 26.4, 12.4), (11.6, 24.0, 9.6, 27.8), (24.6, 23.6, 26.4, 27.4)):
            p.mark(bar(x0, y0, x1, y1, 0.5, 0.25), (255, 136, 32), 1, q)
    for x, y0, y1, r in ((8.6, 30.4, 33.8, 1.3), (27.6, 30.2, 34.6, 1.5)):
        p.solid(bar(x, y0, x, y1, r * 0.7, r), LAVA, 1.0, 0.72, 0.5, edge=False)
    p.glow(18, 18.4, 12, (255, 80, 10), 0.4)


def bellows(p):
    """The forge's bellows, blowing the fire white."""
    flames(p, ((9.0, 20.6, 2.6, 11.6, 3.8), (9.6, 23.0, 0.6, 22.8, 4.6), (9.0, 25.4, 2.8, 33.8, 3.8)), cols=((214, 48, 18), (255, 138, 28), (255, 236, 150)))
    p.solid([(8.6, 20.6), (15.6, 18.8), (15.6, 27.2), (8.6, 25.4)], IRON, 2.6, 0.54, 0.9)
    r = lambda s: turn(s, 15, 23, 0)
    # handles, then the two boards with the folded leather between
    p.solid(r(bar(27.0, 11.6, 34.4, 8.0, 1.6, 1.9)), WOOD, 1.6, 0.56, 0.8)
    p.solid(r(bar(27.0, 34.0 - 2.4, 34.4, 32.6, 1.6, 1.9)), WOOD, 1.6, 0.50, 0.8)
    bag = [(14.6, 20.2), (20, 14.0), (30.0, 12.0), (31.4, 22.0), (30.0, 32.0), (20, 30.4), (14.6, 25.8)]
    fold = np.arctan2(p.Y - 23, p.X - 11.0)
    p.solid(bag, RED, 1.2, 0.46, 0.5, tex=0.24 * np.cos(fold * (26 if not p.s else 13)))
    p.solid(curve((14.0, 20.6), (18.0, 12.6), (26, 9.0), (31.0, 9.4), (31.0, 12.2), (24, 14.6), (17.6, 20.6)), WOOD, 1.6, 0.60, 0.8)
    p.solid(curve((14.0, 25.4), (17.6, 25.4), (24, 30.4), (31.0, 32.2), (31.0, 34.6), (26, 34.4), (18, 32.0)), WOOD, 1.6, 0.48, 0.8)
    if not p.s:
        for x, y in ((18.6, 16.2), (22.4, 12.9), (27.2, 10.8), (18.6, 28.9), (22.6, 31.6), (27.4, 33.3)):
            p.mark(oval(x, y, 0.65), GOLD[5])
        for x, y in ((4.0, 7.6), (1.6, 28.6), (9.4, 12.0)):
            p.light(oval(x, y, 0.65), (255, 196, 70))
    p.glow(8, 23, 9, (255, 120, 20), 0.5)


# ---------------------------------------------------------------- Frost: Frostbite Outfitters (Sigrid)
def flake(cx, cy, r, w):
    out = []
    for i in range(6):
        a = math.radians(i * 60 - 90)
        c, s = math.cos(a), math.sin(a)
        out.append(bar(cx, cy, cx + r * c, cy + r * s, w))
        for sd in (-1, 1):
            b = a + sd * math.radians(48)
            x, y = cx + r * 0.52 * c, cy + r * 0.52 * s
            out.append(bar(x, y, x + r * 0.36 * math.cos(b), y + r * 0.36 * math.sin(b), w * 0.85))
    return out


def fluff(pts, r, seed=1):
    g = np.random.default_rng(seed)
    return [oval(x, y, r * (0.85 + 0.4 * g.random())) for x, y in pts]


def furpack(p):
    """A blue pack lined with thick white fur."""
    pack_body(p, BLUE, BLUE[:-1], BLUE, HIDE)
    n = 9 if not p.s else 6
    top = fluff([(5.8 + (24.4) * i / (n - 1), 8.6 - 3.4 * math.sin(math.pi * i / (n - 1))) for i in range(n)], 3.0 if not p.s else 3.6)
    p.solid(top, FUR, 2.2, 0.66, 0.75)
    if not p.s:
        low = fluff([(5.6 + 24.8 * i / 9, 18.6 + 3.8 * math.sin(math.pi * i / 9)) for i in range(10)], 1.7, 4)
        p.solid(low, FUR, 1.4, 0.66, 0.75)
        p.solid(oval(18, 26.6, 4.9), STEEL, 1.2, 0.50, 0.8)
        p.solid(oval(18, 26.6, 3.8), BLUE, 0.8, 0.28, -0.4, edge=False)
        p.mark(flake(18, 26.6, 3.4, 0.42), (236, 250, 255))


def warmers(p):
    """Knitted mittens, warm enough to steam."""
    def mitt(cx, ramp, tilt, k=1.0):
        T = lambda s: turn([(cx + x - 10, y) for x, y in s], cx, 20, tilt, 0, 0, k)
        p.solid(T(bar(15.0, 21.4, 19.4, 15.0, 3.0, 2.6)), ramp, 2.4, 0.54, 0.8)
        q = p.solid(T(curve((2.8, 24), (3.0, 13), (5.8, 6.6), (10.0, 5.0), (14.2, 6.6), (16.8, 13), (16.8, 24), (10, 25.4))), ramp, 3.8, 0.56, 0.8)
        if not p.s:
            for y in (9.8, 21.0):
                z = [(2.4 + i * 1.7, y + (0.9 if i % 2 else -0.9)) for i in range(10)]
                p.mark(T(z + [(x, yy + 1.3) for x, yy in reversed(z)]), (255, 240, 226), 0.95, q)
            p.mark([T(s) for s in flake(9.9, 15.6, 3.7, 0.46)], (255, 248, 240), 1, q)
        else:
            p.mark(T(rbox(2.0, 13.4, 17.4, 16.6)), (255, 240, 226), 1, q)
        n = 5 if not p.s else 4
        p.solid([T(s) for s in fluff([(3.6 + 12.8 * i / (n - 1), 27.0) for i in range(n)], 3.0, 3)], FUR, 2.2, 0.66, 0.75)
    if p.s:
        mitt(16.0, RED, -8, 1.10)
        return
    mitt(24.4, RED[:-1], 15, 0.90)
    mitt(11.8, RED, -9)
    for x, y, h in ((17.4, 5.8, 5.4), (31.8, 6.6, 5.6)):
        steam(p, x, y, h, (255, 224, 190), 0.85)


def skates(p):
    """A skate with a mirror-bright blade, ice flying off it."""
    p.light(oval(18, 34.6, 16.5, 1.4), (150, 214, 250), 0.9, False)
    blade = curve((1.6, 28.6), (3.0, 31.8), (8, 32.8), (30, 32.8), (33.6, 31.2), (30.0, 30.4), (6.6, 30.2), closed=True)
    for x in (12.0, 26.0):
        p.solid([(x - 2.4, 26.4), (x + 2.4, 26.4), (x + 1.2, 31.6), (x - 1.2, 31.6)], STEEL, 1.0, 0.44, 0.8)
    q = p.solid(blade, STEEL, 1.0, 0.68, 0.8, 0.1)
    boot = curve((12.6, 4.4), (22.4, 3.8), (22.4, 11), (23.2, 16.4), (29.6, 18.8), (32.6, 22.6), (32.0, 26.4), (10.8, 26.6), (9.8, 22), (12.4, 14))
    p.solid(boot, FUR, 3.8, 0.62, 0.8)
    p.solid(rbox(9.6, 24.6, 32.8, 27.6, 1.2), BLUE, 1.2, 0.42, 0.8)
    if not p.s:
        for i in range(4):
            y = 8.6 + i * 3.0
            p.solid(bar(18.4 + i * 0.7, y + 0.6, 23.4 + i * 1.3, y - 0.2, 0.65), BLUE, 0.6, 0.62, 0.6)
        p.mark(curve((25.2, 24.0), (27.4, 21.8), (31.4, 23.4), (31.8, 24.6), (25.6, 24.8)), FUR[1], 0.6)
    else:
        p.mark([bar(18, 10, 24, 9, 1.0), bar(19, 15, 25, 14, 1.0)], BLUE[2])
    p.solid(fluff([(12.6 + 9.6 * i / 3, 4.6) for i in range(4)], 2.4, 7), FUR, 1.8, 0.72, 0.7)
    if not p.s:
        for x, y, r in ((3.4, 24.6, 1.4), (6.4, 20.8, 1.0), (1.8, 20.0, 0.8), (6.8, 26.0, 0.8)):
            p.solid(star(x, y, r, 0.5, 4, 15 * x), CYAN, 0.6, 0.85, 0.3)
        p.spark(29.6, 31.2, 2, (230, 250, 255))


# ---------------------------------------------------------------- Fungal: Spore & Sprout (Granny Morel)
def spores(p, pts, cols=((146, 242, 176), (214, 164, 252))):
    for i, (x, y, r) in enumerate(pts):
        c = cols[i % len(cols)]
        p.light(oval(x, y, r * 1.9), c, 0.35)
        p.light(oval(x, y, r), c)
        if not p.s:
            p.light(oval(x - r * 0.25, y - r * 0.3, r * 0.45), (255, 255, 240))


def sporefeed(p):
    """A pet's bowl, brimming with glowing spores."""
    c = ((10.4, 17.4, 4.2, SPORE), (25.8, 17.4, 4.2, PURPLE), (18.0, 14.6, 5.4, SPORE), (14.4, 18.2, 3.6, PURPLE), (22.0, 18.4, 3.8, SPORE))
    for x, y, r, ramp in c:
        p.solid(oval(x, y, r), ramp, r * 0.9, 0.62, 0.8)
        if not p.s:
            p.mark(oval(x - r * 0.35, y - r * 0.4, r * 0.24), (255, 255, 255), 0.9)
    bowl = curve((3.0, 19.0), (18, 21.8), (33.0, 19.0), (32.4, 27), (28.6, 33.6), (18, 34.8), (7.4, 33.6), (3.6, 27))
    p.solid(bowl, RED, 4.2, 0.50, 0.8)
    rim = p.m(oval(18, 19.6, 16.0, 4.6)) & ~p.m(oval(18, 18.6, 13.4, 2.8)) & (p.Y > 18.8)
    p.solid(rim, RED, 1.3, 0.70, 0.7)
    q = [turn(s, 18, 28.4, 0) for s in paw(18, 28.0, 0.72 if not p.s else 0.95)]
    p.solid(q, PAPER[1:], 1.0, 0.90, 0.3, edge=False)
    p.glow(18, 16, 11, (60, 200, 130), 0.28)
    s = ((7.2, 8.6, 1.3), (14.0, 5.2, 1.0), (22.6, 6.2, 1.5), (29.4, 9.4, 1.1), (18.2, 2.4, 0.8), (31.6, 4.0, 0.7))
    spores(p, s if not p.s else ((9, 5, 2.0), (24, 4.4, 2.2)))


def truffle(p):
    """Granny's truffle pig, nose to the ground, and what it found."""
    P = PINK
    for a in ([(5.6, 11.4), (4.4, 1.8), (12.8, 5.2)], [(30.4, 11.4), (31.6, 1.8), (23.2, 5.2)]):
        a = curve(*a)
        p.solid(a, P, 2.0, 0.46, 0.8)
    q = p.solid(curve((18, 3.6), (27.0, 5.8), (31.2, 13.6), (28.6, 22.4), (18, 26.0), (7.4, 22.4), (4.8, 13.6), (9.0, 5.8)), P, 7.0, 0.60, 0.8, 0.8)
    if not p.s:
        p.mark([oval(8.6, 17.6, 2.4, 1.6), oval(27.4, 17.6, 2.4, 1.6)], (240, 96, 116), 0.55, q)
    e = 1.45 if not p.s else 2.0
    p.mark([oval(11.2, 12.2, e, e * 1.2), oval(24.8, 12.2, e, e * 1.2)], (38, 18, 30), 1, q)
    if not p.s:
        p.mark([oval(10.8, 11.6, 0.55), oval(24.4, 11.6, 0.55)], (255, 255, 255), 1, q)
        p.mark([bar(9.0, 9.0, 12.6, 8.4, 0.45), bar(27.0, 9.0, 23.4, 8.4, 0.45)], P[0], 0.9, q)
    sn = oval(18, 18.6, 7.0, 5.2)
    p.shadow(sn, 0.2, 1.4, 0.3)
    s = p.solid(sn, P, 1.8, 0.74, 0.7)
    r = 1.25 if not p.s else 1.7
    p.mark([oval(15.4, 18.6, r, r * 1.5), oval(20.6, 18.6, r, r * 1.5)], P[0], 1, s)
    tr = [(8.6, 31.4), (10.6, 27.4), (15.6, 25.6), (21.4, 25.4), (26.2, 27.8), (27.6, 32.2), (24.0, 35.0), (12.4, 35.0)]
    q = p.solid(curve(*tr), HIDE, 3.4, 0.50, 0.9, tex=p.noise(2.0, 0.22, 5))
    if not p.s:
        for x, y in ((13.4, 29.4), (18.0, 28.0), (22.6, 30.0), (16.4, 32.4), (21.0, 33.0)):
            p.mark(oval(x, y, 0.75), HIDE[5], 0.9, q)
        for a in ((4.8, 30.6, 2.6, 28.8), (31.2, 30.6, 33.4, 28.8), (4.4, 33.8, 1.6, 33.8), (31.6, 33.8, 34.4, 33.8)):
            p.light(bar(*a, 0.55), (255, 226, 120))


def stew(p):
    """A cauldron of mushroom stew on the simmer."""
    if not p.s:
        steam(p, 9.0, 9.0, 8)
        steam(p, 27.0, 8.4, 8)
    cap(p, 12.4, 14.4, 7.4, 7.2, RED, ((-0.35, 0.35, 1.3), (0.25, 0.6, 1.2), (0.55, 0.15, 0.9)) if not p.s else ((-0.2, 0.4, 1.8),), (12.8, 21), -12)
    cap(p, 24.2, 13.0, 6.2, 6.4, PURPLE, ((-0.3, 0.45, 1.1), (0.35, 0.3, 1.0)) if not p.s else ((0.0, 0.4, 1.6),), (23.8, 21), 10)
    p.solid(p.m(oval(18, 20.0, 14.8, 4.4)), GOLD[:5], 1.0, 0.62, 0.4)
    if not p.s:
        for x, y, r in ((9.0, 19.6, 1.3), (18.4, 21.2, 1.6), (26.8, 19.8, 1.2)):
            p.solid(oval(x, y, r, r * 0.8), GOLD, 1.0, 0.80, 0.6, edge=False)
        p.solid([(17.6, 18.6), (20.0, 17.6), (20.8, 19.2), (18.4, 20.2)], GREEN, 0.7, 0.6, 0.6)
    pot = curve((3.0, 21), (18, 24.0), (33.0, 21), (32.2, 28.6), (27.4, 33.6), (18, 34.6), (8.6, 33.6), (3.8, 28.6))
    pot = p.m(pot) & ~p.m(oval(18, 19.6, 14.4, 4.0))
    p.solid(pot, IRON, 5.0, 0.48, 0.85)
    rim = p.m(oval(18, 20.4, 16.4, 5.4)) & ~p.m(oval(18, 19.6, 14.4, 3.9)) & (p.Y > 19.6)
    p.solid(rim, IRON, 1.2, 0.68, 0.8)
    for x in (2.6, 33.4):
        p.solid(p.m(oval(x, 26, 2.8, 3.4)) & ~p.m(oval(x, 26, 1.3, 1.9)) & ~p.m(rbox(5, 20, 31, 32)), STEEL, 0.9, 0.52, 0.8)
    if not p.s:
        p.glow(18, 36, 14, (255, 110, 30), 0.35)
        p.spark(11.0, 27.4, 1, (190, 190, 210))


# ---------------------------------------------------------------- Celestial: Starfall Emporium (Astra)
def starchart(p):
    """A night-blue chart on gold rollers, a constellation drawn across it."""
    q = p.solid(rbox(5.4, 5.4, 30.6, 30.6, 0.4), NIGHT, 1.6, 0.42, 0.5, tex=0.16 * np.sin(p.X * 0.19 + p.Y * 0.16) + p.noise(5, 0.08, 6))
    pts = ((9.4, 23.8), (13.4, 16.6), (18.6, 19.4), (23.4, 12.6), (27.4, 15.8)) if not p.s else ((10, 23.6), (17, 13.6), (26, 19.6))
    p.mark(rope(list(pts), 0.42 if not p.s else 0.9), (150, 200, 255), 1, q)
    for i, (x, y) in enumerate(pts):
        r = (1.9, 2.4, 1.8, 3.1, 1.9)[i] if not p.s else (3.2, 4.4, 3.4)[i]
        p.mark(star(x, y, r, 0.42, 4), (255, 236, 150), 1, q)
        p.mark(oval(x, y, r * 0.32), (255, 255, 255), 1, q)
    if not p.s:
        moon = p.m(oval(12.0, 11.0, 2.7)) & ~p.m(oval(13.4, 10.0, 2.5))
        p.mark(moon, (255, 244, 200), 1, q)
        for x, y in ((8.2, 14.6), (17.6, 10.4), (27.6, 22.8), (20.6, 25.4), (15.4, 26.4), (28.2, 9.8), (23.4, 21.2)):
            p.mark(oval(x, y, 0.45), (206, 220, 255), 1, q)
        frame = p.m(rbox(6.6, 7.6, 29.4, 28.4)) & ~p.m(rbox(7.3, 8.3, 28.7, 27.7))
        p.mark(frame, GOLD[3], 0.8, q)
    for y in (4.6, 31.4):
        p.solid(rbox(4.0, y - 2.4, 32.0, y + 2.4, 2.2), GOLD, 2.0, 0.52, 0.85)
        for x in (2.6, 33.4):
            p.solid(oval(x, y, 2.3), PURPLE if not p.s else GOLD, 1.8, 0.62, 0.9)
    if not p.s:
        p.spark(23.4, 12.6, 3, (255, 240, 170))


def meteor(p):
    """A war hammer with a falling star for a head."""
    flames(p, ((21.0, 14.0, 34.0, 1.6, 7.6), (15.0, 9.6, 24.0, 1.0, 4.6), (25.6, 19.4, 34.8, 11.4, 4.8)),
           cols=((150, 46, 190), (255, 112, 60), (255, 220, 120)))
    p.solid(bar(4.6, 33.0, 15.0, 20.0, 1.8 if not p.s else 2.6), NIGHT, 1.7, 0.66, 0.8)
    if not p.s:
        for t in (0.0, 0.40):
            x, y = 4.6 + 10.4 * t, 33.0 - 13 * t
            p.solid(turn(rbox(x - 1.4, y - 2.5, x + 1.4, y + 2.5, 0.7), x, y, -52), GOLD, 1.0, 0.58, 0.8)
    rock = [(6.0, 15.8), (7.8, 9.6), (13.6, 6.6), (20.4, 8.0), (25.8, 13.4), (26.8, 20.0), (22.4, 25.6), (15.6, 25.6), (9.4, 22.0)]
    q = p.solid(rock, ROCK, 5.0, 0.52, 0.95, 0.2, p.noise(3.2, 0.10, 9))
    for x, y, r in ((12.4, 12.8, 2.5), (19.0, 18.0, 2.9), (13.4, 19.8, 1.5), (20.6, 11.6, 1.4)) if not p.s else ((13, 13, 3.0), (20, 19, 3.0)):
        p.mark(oval(x + 0.4, y + 0.5, r, r * 0.9), ROCK[4], 0.8, q)
        p.fill(p.m(oval(x, y, r * 0.86, r * 0.76)) & q, LAVA, 0.66 + (p.Y - y) * 0.09)
    if not p.s:
        p.mark(rope([(14.4, 14.2), (16.2, 15.2), (16.6, 16.8)], 0.5), LAVA[3], 1, q)
        p.mark(rope([(13.4, 18.2), (15.0, 17.2)], 0.4), LAVA[3], 1, q)
        for x, y in ((4.0, 8.4), (8.2, 3.6), (30.0, 27.0)):
            p.light(star(x, y, 1.8, 0.4, 4), (255, 236, 160))
        p.spark(12.6, 30.2, 2, (220, 200, 255))


def nebula(p):
    """A pouch with a whole galaxy inside, stars slipping out."""
    p.solid(curve((8.8, 10.4), (13.2, 13.4), (18, 11.6), (22.8, 13.4), (27.2, 10.4), (24.6, 17.2), (11.4, 17.2)), PURPLE, 2.0, 0.66, 0.8)
    p.mark(curve((11.0, 11.6), (18, 13.0), (25.0, 11.6), (22, 14.2), (14, 14.2)), (52, 16, 84), 0.9)
    bag = curve((12.4, 15.6), (23.6, 15.6), (30.6, 21.6), (32.6, 28.6), (28.0, 34.0), (18, 35.0), (8.0, 34.0), (3.4, 28.6), (5.4, 21.6))
    q = p.solid(bag, PURPLE, 6.0, 0.36, 0.7, 0.8)
    a, r = np.arctan2((p.Y - 26) * 1.5, p.X - 18), np.hypot(p.X - 18, (p.Y - 26) * 1.5)
    arm = np.clip(np.cos(2 * (a - r * 0.30)), 0, 1) ** 1.6 * np.clip(1 - r / 13.5, 0, 1)
    n = np.array((255, 120, 214)) * np.clip(1 - r / 13, 0, 1)[..., None] + np.array((90, 200, 255)) * np.clip(r / 13, 0, 1)[..., None]
    k = np.round(np.clip(arm * 1.7, 0, 1) * 4) / 4
    p.c = np.where(q[..., None], p.c * (1 - k[..., None] * 0.9) + n * k[..., None] * 0.9, p.c)
    p.mark(oval(18, 26, 2.4, 1.7), (255, 240, 250), 1, q)
    p.solid(rbox(10.4, 14.0, 25.6, 17.4, 1.6), GOLD, 1.5, 0.58, 0.85)
    if not p.s:
        for x, y in ((8.8, 27.4), (12.2, 31.4), (24.6, 31.0), (27.8, 25.2), (22.2, 20.4), (13.0, 21.0), (29.0, 30.2)):
            p.mark(oval(x, y, 0.5), (255, 255, 255), 1, q)
        p.solid(bar(23.8, 16.6, 27.4, 21.4, 0.8), GOLD, 0.7, 0.56, 0.7)
        p.solid(star(28.0, 23.0, 2.6, 0.5, 5), GOLD, 1.0, 0.70, 0.7)
        p.light(star(10.6, 5.6, 2.8, 0.42, 5), (255, 226, 110))
        p.light(star(26.0, 4.0, 2.2, 0.42, 5), (150, 226, 255))
        p.light(star(18.2, 7.4, 1.8, 0.42, 5, -70), (255, 190, 240))
        p.spark(31.6, 10.0, 1, (255, 240, 200))
        p.spark(4.6, 12.6, 1, (200, 230, 255))
    else:
        p.light(star(11, 5.6, 4.4, 0.42, 5), (255, 226, 110))
        p.light(star(25, 6.0, 3.6, 0.42, 5), (150, 226, 255))


# name: (painter, the color that glows behind the big one)
ICONS = {
    "PACK": (pack, (255, 170, 90)), "DAMAGE": (damage, (255, 160, 60)), "SPEED": (speed, (110, 200, 255)), "CRIT": (crit, (255, 110, 90)),
    "VALUE": (value, (255, 210, 90)), "CART": (cart, (120, 220, 235)), "LUCK": (luck, (120, 230, 110)), "CRITPOW": (critpow, (255, 130, 50)),
    "PETDMG": (petdmg, (110, 170, 255)), "CHEST": (chest, (255, 210, 100)), "WALK": (walk, (150, 210, 255)),
    "RHYTHM": (rhythm, (255, 200, 90)), "POLISH": (polish, (120, 235, 245)),
    "TEMPER": (temper, (255, 120, 40)), "MOLTEN": (molten, (255, 90, 30)),
    "FURPACK": (furpack, (150, 210, 255)), "WARMERS": (warmers, (255, 150, 110)),
    "SPOREFEED": (sporefeed, (110, 240, 170)), "TRUFFLE": (truffle, (255, 170, 160)),
    "STARCHART": (starchart, (130, 150, 255)), "METEOR": (meteor, (255, 130, 90)),
    "STEADY": (steady, (255, 150, 50)), "SLAYER": (slayer, (255, 80, 50)), "HAGGLE": (haggle, (140, 230, 120)), "BOUNTY": (bounty, (255, 200, 110)),
    "BREW": (brew, (190, 120, 255)), "TACKLE": (tackle, (110, 190, 255)),
    "TREASMAP": (treasmap, (255, 214, 130)), "BELLOWS": (bellows, (255, 130, 40)), "SKATES": (skates, (170, 230, 255)),
    "STEW": (stew, (190, 230, 110)), "NEBULA": (nebula, (200, 110, 255)),
}


# ---------------------------------------------------------------- the tabs, 14 x 14
def tab_mining(p):
    damage(p)


def tab_loot(p):
    p.solid(curve((11.0, 4.6), (18, 8), (25.0, 4.6), (22.8, 13), (13.2, 13)), LEATHER, 2.0, 0.60, 0.7)
    p.solid(curve((12, 12), (24, 12), (32.0, 21), (33.0, 29.6), (27, 34), (9, 34), (3.0, 29.6), (4.0, 21)), LEATHER, 5.0, 0.54, 0.85)
    p.solid(rbox(10.4, 10.6, 25.6, 14.2, 1.4), RED, 1.4, 0.56, 0.6)
    coin(p, 18, 23.6, 6.9)


def tab_extras(p):
    walk(p)


def tab_tools(p):
    """Hammer and pick, crossed."""
    p.solid(bar(6, 31, 27, 9, 2.5), WOOD, 2.0, 0.56, 0.8)
    p.solid(turn(rbox(20.6, 2.6, 34.4, 13.0, 1.4), 27.5, 8, 45), IRON[1:], 2.6, 0.60, 0.9)
    p.solid(bar(30, 31, 10, 10, 2.5), WOOD, 2.0, 0.56, 0.8)
    p.solid(curve((1.4, 19.6), (3.2, 9.0), (10.0, 3.4), (20.4, 1.8), (12.6, 8.8), (7.6, 13.4)), STEEL, 2.6, 0.60, 0.9)


def tab_special_haven(p):
    """A miner's lantern."""
    p.solid(p.m(oval(18, 6.4, 5.4)) & ~p.m(oval(18, 6.4, 2.6)), GOLD, 1.4, 0.55, 0.8)
    p.solid(curve((9, 12.6), (12.4, 7.4), (23.6, 7.4), (27, 12.6)), GOLD, 2.2, 0.56, 0.85)
    p.solid(rbox(9.4, 11.6, 26.6, 29.4, 1.0), GOLD, 1.4, 0.44, 0.7)
    p.mark(rbox(11.6, 13.6, 24.4, 28.0), (255, 176, 50))
    p.mark(curve((18, 13.4), (22.4, 21.6), (18, 27.4), (13.6, 21.6)), (255, 246, 180))
    p.solid(rbox(7.4, 28.4, 28.6, 33.6, 1.4), GOLD, 1.8, 0.54, 0.85)


def tab_special_crimson(p):
    """A forge flame."""
    q = p.solid(curve((18, 34), (7.0, 28.6), (5.6, 19), (10.6, 11.6), (12.8, 15.4), (16.4, 8.6), (16.0, 1.6), (24.0, 8.0), (26.0, 14.4), (27.8, 11.2), (31.0, 20.6), (28.4, 29.4)), LAVA, 3.0, 0.42, 0.5)
    p.mark(curve((18, 32), (10.6, 26.8), (11.4, 20.6), (15.4, 18.6), (18.6, 12.4), (23.2, 18.4), (25.8, 24.6), (23.4, 30.2)), LAVA[3], 1, q)
    p.mark(curve((18, 32.4), (13.8, 28.4), (18.0, 20.4), (22.4, 28.2)), LAVA[5], 1, q)


def tab_special_frost(p):
    p.solid(flake(18, 18, 14.8, 1.9), CYAN, 1.8, 0.80, 0.5)
    p.mark(oval(18, 18, 2.8), (255, 255, 255))


def tab_special_fungal(p):
    cap(p, 18, 19.6, 15.6, 15.6, SPORE, ((-0.42, 0.34, 2.6), (0.12, 0.62, 2.7), (0.56, 0.24, 2.2)), (18, 32.4))


def tab_special_celestial(p):
    moon = p.m(oval(16.6, 18.6, 14.8)) & ~p.m(oval(22.4, 14.6, 11.6))
    p.solid(moon, GOLD, 2.8, 0.66, 0.7)
    p.solid(star(24.6, 14.2, 8.6, 0.46, 5), CYAN, 2.0, 0.84, 0.5)


TABS = {
    "TAB_MINING": tab_mining, "TAB_LOOT": tab_loot, "TAB_EXTRAS": tab_extras, "TAB_TOOLS": tab_tools,
    "TAB_HAVEN": tab_special_haven, "TAB_CRIMSON": tab_special_crimson, "TAB_FROST": tab_special_frost,
    "TAB_FUNGAL": tab_special_fungal, "TAB_CELESTIAL": tab_special_celestial,
}


def picture(fn, size):
    p = Paint(size, size < 20)
    fn(p)
    return p.pixels()
