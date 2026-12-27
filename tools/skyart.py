#!/usr/bin/env python3
"""The sky, the horizon and the air of every world, painted here and drawn by source/worldsky.c and skythings.c.

  python3 tools/skyart.py haven|crimson|frost|fungal|celestial|all [picture folder]

writes source/skyart_<world>.c and source/skyart.h. Needs numpy and Pillow, takes 10 to 20 s a world. What each world
looks like is in tools/skyart_<world>.py; this file has the brushes they share. Three pictures a world:
  DOME     1024 x 256  the sky all the way round (across: 0 = north, then east; down: straight up -> the horizon).
                       Celestial: the colors. The others: four amounts from 0 to 1, so the same painting works at noon, at
                       sunset and at night: how brightly the sun shines on the cloud here, how much cloud there is, and two
                       kinds of night light (the Milky Way, the northern lights...). worldsky.c gives them their colors
  RIDGE    1024 x 128  the mountains on the horizon, all the way round, see-through above. Alpha up to a half = how much
                       they cover, over it = how much they shine by themselves (lava, windows)
  SPRITES   512 x 256  what moves up there and what's in the air. Premultiplied: color + (1 - alpha) x what's behind, so
                       light can be added on top
"""
import sys, os, zlib, importlib
from multiprocessing import Pool
from concurrent.futures import ProcessPoolExecutor
import numpy as np

DOME_W, DOME_H = 1024, 256
RIDGE_W, RIDGE_H = 1024, 128
SPR_W, SPR_H = 512, 256
RIDGE_COLS = 128                      # it's drawn in this many upright strips, each only as tall as its mountains
WORLDS = ("haven", "crimson", "frost", "fungal", "celestial")
# In the same place on every world's SPRITES (worldsky.c's stars and skythings.c use them everywhere): x, y, w, h
SHARED = {"SUN": (432, 0, 80, 80), "MOON": (432, 80, 56, 56), "COMET": (176, 128, 112, 24), "DOT": (96, 120, 8, 8),
          "SPARK": (104, 120, 16, 16), "FLARE": (120, 120, 32, 32), "ORB": (152, 120, 16, 16)}


# ---------------------------------------------------------------- noise
def _grad(seed):
    r = np.random.default_rng(seed)
    g = r.normal(size=(4096, 3))
    return (g / np.linalg.norm(g, axis=1, keepdims=True)).astype(np.float32), r.permutation(4096).astype(np.int32)


_G = {}


def noise3(p, seed=0):
    """Gradient noise, about -1..1. p = (..., 3)."""
    if seed not in _G:
        _G[seed] = _grad(seed)
    g, perm = _G[seed]
    i = np.floor(p).astype(np.int32)
    f = (p - i).astype(np.float32)
    u = f * f * f * (f * (f * 6 - 15) + 10)
    out = 0
    for c in range(8):
        d = np.array([c & 1, c >> 1 & 1, c >> 2 & 1])
        q = i + d
        h = perm[(q[..., 0] + perm[(q[..., 1] + perm[q[..., 2] & 4095]) & 4095]) & 4095]
        dot = np.sum(g[h] * (f - d), axis=-1)
        w = 1
        for a in range(3):
            w = w * (u[..., a] if d[a] else 1 - u[..., a])
        out = out + w * dot
    return out * 1.6


def fbm(p, octaves=5, seed=0, gain=0.5, ridged=False):
    s, a, tot = 0, 1.0, 0
    for o in range(octaves):
        n = noise3(p * (2.03 ** o) + o * 17.31, seed)
        if ridged:
            n = 1 - np.abs(n) * 2
        s = s + a * n
        tot += a
        a *= gain
    return s / tot


def sstep(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def ramp(x, stops):
    """stops = [(pos, (r, g, b)), ...] in 0..255"""
    xs = [s[0] for s in stops]
    return np.stack([np.interp(x, xs, [s[1][k] for s in stops]) for k in range(3)], -1)


def direc(az, el):
    az, el = np.radians(az), np.radians(el)
    return np.stack([np.sin(az) * np.cos(el), np.sin(el), -np.cos(az) * np.cos(el)], -1)


# ---------------------------------------------------------------- the dome
def dome_el(v):
    """Row (0 = straight up .. 1 = the horizon) -> degrees up. More rows low down, where you look. Same as worldsky.c skyEl."""
    t = 1 - v
    return 90 * (0.62 * t + 0.38 * t * t)


def screen(img, light):
    return 255 - (255 - np.clip(img, 0, 255)) * (255 - np.clip(light, 0, 255)) / 255


# ---------------------------------------------------------------- brushes for the sprites
SS = 4                                                  # painted this much bigger, then shrunk
SUNDIR = np.array([-0.56, 0.50, 0.66]) / np.linalg.norm([-0.56, 0.50, 0.66])      # the light comes from the upper left


def plane(w, h):
    """x to the right, y up, 0 in the middle, in finished pixels"""
    x = (np.arange(w * SS) + 0.5) / SS - w / 2
    y = h / 2 - (np.arange(h * SS) + 0.5) / SS
    return np.meshgrid(x, y)


def shrink(rgba):
    h, w = rgba.shape[:2]
    return rgba.reshape(h // SS, SS, w // SS, SS, 4).mean((1, 3))


def over(dst, rgb, a):
    """rgb 0..255 with coverage a (0..1) on top of a premultiplied picture"""
    a = np.clip(a, 0, 1)[..., None]
    dst[..., :3] = rgb * a + dst[..., :3] * (1 - a)
    dst[..., 3:] = 255 * a + dst[..., 3:] * (1 - a)


def add(dst, rgb, k, veil=0.0):
    """light on top; veil: how much of what's behind it hides"""
    k = np.clip(k, 0, None)[..., None]
    dst[..., :3] = screen(dst[..., :3], np.asarray(rgb) * k)
    dst[..., 3:] = np.maximum(dst[..., 3:], 255 * veil * np.clip(k, 0, 1))


def ball(X, Y, cx, cy, r, tilt=0.0, spin=0.0):
    """-> covered (0..1), normal, point on the turned ball"""
    x, y = (X - cx) / r, (Y - cy) / r
    d2 = x * x + y * y
    z = np.sqrt(np.clip(1 - d2, 0, 1))
    N = np.stack([x, y, z], -1)
    c, s = np.cos(tilt), np.sin(tilt)
    Q = np.stack([x * c + y * s, -x * s + y * c, z], -1)
    c, s = np.cos(spin), np.sin(spin)
    Q = np.stack([Q[..., 0] * c + Q[..., 2] * s, Q[..., 1], -Q[..., 0] * s + Q[..., 2] * c], -1)
    return np.clip((1 - np.sqrt(d2)) * r * 1.2 + 0.5, 0, 1), N, Q


def shade(N, amb=0.10, soft=0.25):
    return amb + (1 - amb) * sstep(-soft, 1.0, N @ SUNDIR)


def glint(w, h, core, ray, wide=0.0):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    d = np.hypot(X, Y)
    k = np.exp(-(d / core) ** 2) * 1.15
    if ray:
        for u, v in ((X, Y), (Y, X)):
            k += np.clip(1 - np.abs(u) / ray, 0, 1) ** 2.2 * np.exp(-(v / 0.75) ** 2) * 0.95
    if wide:
        k += 0.28 * np.exp(-(d / wide) ** 2)
    add(img, (255, 255, 255), np.clip(k, 0, 1))
    return img


def orb(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    d = np.hypot(X, Y)
    add(img, (255, 255, 255), 0.42 * np.exp(-(d / 4.2) ** 2) + 0.85 * np.exp(-(d / 1.9) ** 2))
    add(img, (255, 255, 255), 0.35 * np.exp(-((d - 4.6) / 0.8) ** 2))
    return img


def streak(w, h):
    """A shooting star, its head on the right"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    x = (w / 2 - 9 - X) / (w - 16)                                                # 0 at the head .. 1 at the tail's end
    t = np.clip(x, 0, 1)
    add(img, (190, 206, 255), (x > 0) * (1 - t) ** 1.6 * np.exp(-(Y / (1.0 + 3.0 * t)) ** 2) * 1.05)
    add(img, (255, 250, 240), (x > 0) * (1 - t) ** 3 * np.exp(-(Y / 1.2) ** 2))
    d = np.hypot(X - (w / 2 - 9), Y)
    add(img, (200, 214, 255), 0.75 * np.exp(-(d / 5.2) ** 2))
    add(img, (255, 255, 255), 1.2 * np.exp(-(d / 2.3) ** 2), 0.6)
    return img


def full_moon(w, h, R, face, dark, halo, seed=141, wide=6.5):
    """Seas, craters with a bright lip and rays, a soft shine round it"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r = np.hypot(X, Y) / R
    end = w / 2 / R
    add(img, halo, 0.55 * np.exp(-np.clip(r - 1, 0, 9) * wide) * (1 - sstep(end * 0.86, end, r)))
    cov, N, Q = ball(X, Y, 0, 0, R)
    v = 0.92 - 0.24 * sstep(0.02, 0.30, fbm(Q * 1.7 + seed % 9, 5, seed)) + 0.08 * fbm(Q * 7, 4, seed + 1)
    rg = np.random.default_rng(seed)
    for _ in range(26):
        c = rg.normal(size=3); c[2] = abs(c[2]) + 0.15; c /= np.linalg.norm(c)
        cr = rg.uniform(0.05, 0.20)
        d = np.arccos(np.clip(Q @ c, -1, 1)) / cr
        side = np.sum((Q - c) * SUNDIR, -1) / cr
        v = v * (1 - 0.18 * (d < 0.85) * (1 + side)) + 0.10 * np.exp(-((d - 0.98) / 0.14) ** 2) * (0.6 - side)
        if cr > 0.15:
            v += 0.06 * np.exp(-((d - 1) / 1.2) ** 2) * (np.sin(np.arctan2(Q[..., 1] - c[1], Q[..., 0] - c[0]) * 11) > 0.55) * (d > 1)
    v = np.clip(v, 0, 1) * (0.62 + 0.38 * sstep(-0.35, 0.9, N @ SUNDIR))
    over(img, np.array(dark, float) + (np.array(face, float) - np.array(dark, float)) * v[..., None], cov)
    return img


def stroke(X, Y, pts, wide):
    """A bent line through pts, `wide` (half) at each of them -> coverage"""
    a = np.zeros(X.shape)
    for (x0, y0), (x1, y1), w0, w1 in zip(pts, pts[1:], wide, wide[1:]):
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy + 1e-9), 0, 1)
        a = np.maximum(a, np.clip(w0 + (w1 - w0) * t - np.hypot(X - x0 - dx * t, Y - y0 - dy * t) + 0.5, 0, 1))
    return a


def oval(X, Y, cx, cy, rx, ry, tilt=0.0):
    c, s = np.cos(tilt), np.sin(tilt)
    u, v = (X - cx) * c + (Y - cy) * s, -(X - cx) * s + (Y - cy) * c
    return np.clip((1 - np.hypot(u / rx, v / ry)) * min(rx, ry) + 0.5, 0, 1)


def paper_cloud(w, h, seed, lit, shade, wide=0.92, tall=0.86, **how):
    """A cloud as a picture: a heap() in two colors"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    l, c = heap(X, Y + h * 0.5 - h * 0.09, w * wide, h * tall * 0.94, seed, **how)
    edge = sstep(0, w * 0.05, w / 2 - np.abs(X)) * sstep(0, 3, h / 2 - np.abs(Y))
    over(img, np.array(shade, float) + (np.array(lit, float) - np.array(shade, float)) * l[..., None], c * edge)
    return img


STARS = {"COMET": streak, "DOT": lambda w, h: glint(w, h, 1.35, 0), "SPARK": lambda w, h: glint(w, h, 1.5, 7), "FLARE": lambda w, h: glint(w, h, 2.1, 15, 6), "ORB": orb}


# ---------------------------------------------------------------- the painted sky of four worlds
class Dome:
    """Four amounts (0..1) for every direction: LIGHT on the clouds, COVER of clouds, night lights ONE and TWO"""
    def __init__(self):
        az = (np.arange(DOME_W) + 0.5) / DOME_W * 360
        el = dome_el((np.arange(DOME_H) + 0.5) / DOME_H)
        self.AZ, self.EL = np.meshgrid(az, el)
        self.D = direc(self.AZ, self.EL)
        self.light, self.cover, self.one, self.two = (np.zeros(self.AZ.shape) for _ in range(4))

    def near(self, az, el, reach_az, down, up):
        """The rows and columns of a piece of sky, and where they are from (az, el), in degrees across and up"""
        e = self.EL[:, 0]
        rows = np.nonzero((e > el - down) & (e < el + up))[0]
        if not len(rows):
            return None
        c = np.cos(np.radians(np.clip(el, -80, 80)))
        n = min(DOME_W // 2 - 1, int(reach_az / c / 360 * DOME_W) + 1)
        mid = int(az / 360 * DOME_W)
        cols = np.arange(mid - n, mid + n + 1)
        ix = np.ix_(rows, cols % DOME_W)
        x = ((cols + 0.5) / DOME_W * 360 - az)[None, :] * np.cos(np.radians(self.EL[ix]))
        return ix, x, self.EL[ix] - el

    def cloud(self, az, el, w, h, seed, k=1.0, **how):
        """A heap of cloud on a flat foot: w degrees across, h up. k: how much of it there is (far ones sink in the haze)"""
        a = self.near(az, el, w * 0.72, h * 0.35, h * 1.5)
        if a is None:
            return
        ix, x, y = a
        l, c = heap(x, y, w, h, seed, **how)
        c = c * k
        self.light[ix] = self.light[ix] * (1 - c) + l * c
        self.cover[ix] = 1 - (1 - self.cover[ix]) * (1 - c)

    def done(self, through=0.0):
        """The night's lights are behind the clouds, but for some of it"""
        see = np.maximum(1 - self.cover, through)
        return np.clip(np.stack([self.light / np.maximum(self.cover, 1e-3), self.cover, self.one * see ** 1.5, self.two * see ** 1.5], -1), 0, 1)


def heap(x, y, w, h, seed, sun=(-0.30, 0.80, 0.52), puffs=70, foot=0.10, rough=0.16, soft=0.10, dark=0.55, under=False):
    """A cumulus at the points (x, y), its flat foot at y = 0: -> how lit (0..1), how much of it (0..1).
    Balls of cloud heaped up, big ones first and in the middle, each with a sunny and a shady side and a ragged edge.
    under: the light comes from below (fire)"""
    rg = np.random.default_rng(seed)
    light, cover = np.zeros(x.shape), np.zeros(x.shape)
    s = np.array(sun) / np.linalg.norm(sun)
    p = np.stack([x / h * 2.6, y / h * 2.6, x * 0 + seed * 1.7], -1)
    ragged = fbm(p, 4, 301 + seed % 5)
    fine = fbm(p * 3.1 + 7, 3, 311 + seed % 5)
    top = lambda t: np.clip(1 - np.abs(t) ** 1.7, 0, 1) * (0.62 + 0.38 * np.cos(t * 5 + seed) ** 2)      # its outline: a few towers
    balls = []
    for i in range(puffs):
        q = i / puffs
        t = rg.uniform(-0.92, 0.92) * (1 - 0.15 * q)
        r = h * (0.36 - 0.25 * q ** 0.7) * rg.uniform(0.75, 1.2) * (0.55 + 0.45 * top(t))
        lift = rg.uniform(0, 1) ** 0.8 if i > puffs // 5 else rg.uniform(0, 0.5)
        balls.append((t * w * 0.5, r * 0.35 + lift * max(top(t) * h - r, 0), r, q + 0.25 * (1 - lift) + rg.uniform(0, 0.2)))
    for cx, cy, r, _ in sorted(balls, key=lambda b: b[3]):                         # the low and small ones in front
        dx, dy = (x - cx) / r, (y - cy) / r
        d = np.sqrt(dx * dx + dy * dy) + rough * 1.6 * ragged + rough * 0.8 * fine
        a = np.clip((1 - d) / soft, 0, 1)
        if not a.any():
            continue
        z = np.sqrt(np.clip(1 - dx * dx - dy * dy, 0, 1))
        high = np.clip((cy + dy * r) / h, 0, 1)
        l = 0.30 + 0.70 * sstep(-0.75, 0.75, dx * s[0] + dy * s[1] + z * s[2] + 0.45 * fine)
        if under:
            l = 0.16 * l + (l - 0.10) * np.exp(-(high / 0.30) ** 1.5) + 0.16 * fine * (high < 0.6)          # only its belly glows
        else:
            l = l * (1 - dark * (1 - high) ** 1.6) + 0.22 * (high - 0.35)                         # darker toward the foot
        b = np.where(cover > 0.5, np.clip((1 - d) / 0.42, 0, 1), a)                               # (balls melt into each other)
        light = light * (1 - b) + l * b
        cover = 1 - (1 - cover) * (1 - a)
    cover = cover * sstep(-foot, foot * 0.6, y / h + 0.10 * ragged)
    return np.clip(light, 0, 1), np.clip(cover, 0, 1)


def pick_stars(cover, thick, n, seed, tints=(0, 0, 0, 1, 3, 4)):
    """n stars where there are no clouds, thickest where `thick` says: 4 bytes each (worldsky.c buildStars)"""
    rg = np.random.default_rng(seed)
    out = []
    while len(out) < n:
        el, az = np.degrees(np.arcsin(rg.uniform(0.05, 0.98))), rg.uniform(0, 360)
        y = int(np.argmin(np.abs(dome_el((np.arange(DOME_H) + 0.5) / DOME_H) - el)))
        x = int(az / 360 * DOME_W) % DOME_W
        if cover[max(0, y - 1):y + 2, np.arange(x - 1, x + 2) % DOME_W].max() > 0.12 or rg.random() > thick[y, x]:
            continue
        kind = 2 if len(out) % 34 == 0 else 1 if len(out) % 6 == 0 else 0
        a, e = int(az / 360 * 4096) & 4095, int(el / 90 * 4096) & 4095
        out.append((a >> 4, (a & 15) << 4 | e >> 8, e & 255, kind << 4 | tints[rg.integers(0, len(tints))]))
    return out


# ---------------------------------------------------------------- the horizon of four worlds
class Land:
    """Painted twice as big, far things first. A row is only 0.62 as tall on screen as a column is wide; the horizon
    is at row 230 (worldsky.c buildRidge)"""
    W, H, FLAT, LEVEL = RIDGE_W * 2, RIDGE_H * 2, 0.62, 230

    def __init__(self, seed):
        self.img = np.zeros((self.H, self.W, 4))
        self.glow = np.zeros((self.H, self.W))
        self.rg = np.random.default_rng(seed)
        self.Y, self.X = np.mgrid[0:self.H, 0:self.W].astype(np.float32)
        self.a = self.X[0] / self.W * 2 * np.pi
        self.n = fbm(np.stack([np.cos(self.X / self.W * 2 * np.pi) * 9, np.sin(self.X / self.W * 2 * np.pi) * 9, self.Y / self.H * 3.5], -1), 5, 201)

    def lay(self, ys, cols, rgb, a, glow=0.0):
        """Paint on the rows ys (a slice) and columns cols (any, they wrap round)"""
        q = cols % self.W
        a = np.clip(a, 0, 1)
        part, g = self.img[ys][:, q], self.glow[ys][:, q]
        part[..., :3] = rgb * a[..., None] + part[..., :3] * (1 - a[..., None])
        part[..., 3] = 255 * a + part[..., 3] * (1 - a)
        self.img[ys.start:ys.stop, q] = part
        self.glow[ys.start:ys.stop, q] = g * (1 - a) + glow * a

    def stamp(self, cx, foot, half, tall, fn, below=0.0):
        """fn(u, v) -> rgb, a, glow: u = -1..1 across, v = 0 at the foot .. 1 at the top"""
        cols = np.arange(int(np.floor(cx - half)), int(np.ceil(cx + half)) + 1)
        y0, y1 = max(0, int(np.floor(foot - tall))), min(self.H, int(np.ceil(foot + below * tall)) + 1)
        if y1 <= y0:
            return
        v, u = np.meshgrid((foot - np.arange(y0, y1) - 0.5) / tall, (cols + 0.5 - cx) / half, indexing="ij")
        self.lay(slice(y0, y1), cols, *fn(u, v))

    def light(self, cx, y, r, rgb, k=1.0):
        """A little lamp and its shine"""
        cols, y0, y1 = np.arange(int(cx - 3 * r), int(cx + 3 * r) + 1), max(0, int(y - 3 * r / self.FLAT)), min(self.H, int(y + 3 * r / self.FLAT) + 1)
        yy, xx = np.meshgrid(np.arange(y0, y1) + 0.5, cols + 0.5, indexing="ij")
        d = np.hypot(xx - cx, (yy - y) * self.FLAT) / r
        q = cols % self.W
        a = np.clip(np.exp(-d * d * 1.2) * k, 0, 1) * (self.img[y0:y1][:, q][..., 3] > 200)
        self.lay(slice(y0, y1), cols, np.array(rgb, float), a, 1.0)

    def outline(self, level, rough, seed, rate=5, ridged=False, octaves=5):
        """The top of a stretch of ground: a row for every column"""
        return level + rough * fbm(np.stack([np.cos(self.a) * rate, np.sin(self.a) * rate, self.a * 0], -1), octaves, seed, ridged=ridged)

    def ground(self, h, top, bottom, grainy=0.25, deep=60.0, rim=None):
        t = np.clip((self.Y - h) / deep, 0, 1)[..., None]
        col = (np.array(top, float) + (np.array(bottom, float) - np.array(top, float)) * t) * (1 - grainy * 0.35 + grainy * self.n[..., None])
        if rim is not None:
            col = screen(col, np.array(rim, float) * np.exp(-((self.Y - h - 1) / 1.6) ** 2)[..., None])
        self.lay(slice(0, self.H), np.arange(self.W), col, np.clip(self.Y - h + 0.5, 0, 1))

    def peak(self, cx, base, hgt, hw, lit, dark, mist, seed, cap=None, line=0.36, rim=(255, 255, 255), rimk=0.3, jag=13, misty=0.72, steps=9, lean=0.0, paint=None):
        """One mountain: a jagged triangle of rock split by a crooked crest, spurs and gullies down both faces, snow on top"""
        xs = np.arange(int(cx - hw * 1.15), int(cx + hw * 1.15))
        y0 = max(0, int(base - hgt * 1.12))
        y = np.arange(y0, self.H, dtype=np.float32)[:, None]
        top = base - hgt
        t = (y - top) / hgt
        zig = fbm(np.stack([y / 17, y * 0 + seed * 9.1, y * 0], -1), 4, 231)
        crest = cx + lean * hw * t + zig * hw * 0.26 * np.clip(t, 0, 1)
        d = xs[None, :] - crest
        off = np.abs(xs[None, :] - cx) / hw
        rough = fbm(np.stack([xs / 15, xs * 0 + seed * 5.3, xs * 0], -1), 4, 232)[None, :] * jag
        surf = top + off * hgt * (0.92 + 0.2 * off) + rough * np.clip(off * hw / 14, 0, 1)
        cov = np.clip(y - surf + 0.5, 0, 1)
        left = d < 0
        spur = fbm(np.stack([(d / hw * 5 + t * 1.6) * np.ones_like(d), t * 2.2 * np.ones_like(d), np.zeros_like(d) + seed * 3.0], -1), 4, 233, ridged=True)
        tone = np.where(left, 0.92, 0.95) + 0.40 * (spur - 0.45)
        tone = np.floor(tone * steps + 0.5) / steps
        col = np.where(left[..., None], np.array(lit, float), np.array(dark, float)) * tone[..., None]
        if cap is not None:                                                       # snow lies on the spurs and runs down the gullies
            k = sstep(line + 0.10, line - 0.06, t + 0.20 * (spur - 0.5) + 0.04 * ~left)
            snow = np.where(left[..., None], np.array(cap[0], float), np.array(cap[1], float)) * (0.86 + 0.20 * spur)[..., None]
            col = col + (snow - col) * k[..., None]
        glow = np.zeros(col.shape[:2])
        if paint is not None:
            col, glow = paint(col, glow, d / hw, t, y - surf, left, spur)
        col = col + (np.array(mist, float) - col) * (np.clip(t, 0, 1) ** 1.7 * misty)[..., None]
        col = screen(col, np.array(rim, float) * (np.exp(-((y - surf - 1.0) / 1.0) ** 2) * left * rimk * (1 - np.clip(t, 0, 1)))[..., None])
        self.lay(slice(y0, self.H), xs, np.clip(col, 0, 255), cov, glow)

    def pine(self, cx, foot, tall, lit, dark, snow=None):
        half, lean, tiers = tall * 0.30 * self.FLAT * 1.2, self.rg.uniform(-0.06, 0.06), max(3, int(tall / 9))
        lit, dark = np.array(lit, float), np.array(dark, float)
        def fn(u, v):
            q = (v - 0.08) / 0.92
            wide = np.clip(1 - q, 0, 1) * (0.62 + 0.38 * (1 - (q * tiers) % 1)) * (q > 0)
            x = u - lean * v
            a = np.clip((wide - np.abs(x)) * half + 0.5, 0, 1) * (v < 1)
            trunk = (np.abs(x) < 0.10) & (q <= 0) & (v > -0.02)
            col = np.where(((x < -0.05 * wide) | ((q * tiers) % 1 < 0.25) & (x < 0.3 * wide))[..., None], lit, dark)
            if snow is not None:
                col = np.where((((q * tiers) % 1 < 0.45) & (np.abs(x) > 0.15 * wide - 0.1 * (x < 0)))[..., None], np.array(snow, float) * np.where(x < 0, 1.0, 0.80)[..., None], col)
            return np.where(trunk[..., None], dark * 0.6, col), np.maximum(a, trunk), 0.0
        self.stamp(cx, foot, half + 1, tall, fn, 0.02)

    def tree(self, cx, foot, r, lit, dark, trunk):
        """A round tree"""
        seed = self.rg.integers(0, 1000)
        lit, dark, trunk = (np.array(c, float) for c in (lit, dark, trunk))
        tall = r * 2.5 / self.FLAT
        def fn(u, v):
            x, y = u * 1.25, (v - 0.62) / 0.40
            b = fbm(np.stack([x * 2.2, y * 2.2, x * 0 + seed], -1), 3, 241)
            a = np.clip((1 - np.hypot(x, y) + 0.35 * b) * r * 0.8, 0, 1)
            l = sstep(-0.7, 0.8, -0.5 * x + 0.8 * y + 0.7 * b)[..., None]
            stem = (np.abs(x) < 0.13) & (v > -0.02) & (v < 0.5)
            return np.where((a > 0.3)[..., None], dark + (lit - dark) * np.floor(l * 4 + 0.5) / 4, trunk), np.maximum(a, stem), 0.0
        self.stamp(cx, foot, r * 1.35, tall, fn, 0.02)

    def done(self):
        """-> 1024 x 128: colors and the two-in-one alpha"""
        k = lambda a: a.reshape((RIDGE_H, 2, RIDGE_W, 2) + a.shape[2:]).mean((1, 3))
        img, glow = unmultiply(k(self.img)), k(self.glow)
        a = img[..., 3] / 255
        solid = a > 0.97
        img[..., 3] = np.where(solid, 128 + 127 * np.clip(glow, 0, 1), np.minimum(a, 1) * 128)
        img[img[..., 3] < 2] = 0
        return img


# ---------------------------------------------------------------- 256 colors and out
def nearest(px, pal):
    out = np.empty(len(px), np.int32)
    pp = np.sum(pal * pal, 1)
    for i in range(0, len(px), 16384):
        q = px[i:i + 16384]
        out[i:i + 16384] = np.argmin(pp - 2 * q @ pal.T, 1)
    return out


def palette(px, n, snap):
    """n colors for the pixels px (k-means), rounded to what the 3DS texture can hold"""
    rg = np.random.default_rng(9)
    pick = px[rg.integers(0, len(px), 24000)].astype(np.float32)
    pal = pick[rg.permutation(len(pick))[:n]].copy()
    for _ in range(24):
        near = nearest(pick, pal)
        cnt = np.bincount(near, minlength=n)
        for c in range(px.shape[1]):
            pal[:, c] = np.where(cnt > 0, np.bincount(near, pick[:, c], n) / np.maximum(cnt, 1), pal[:, c])
        gone = np.nonzero(cnt == 0)[0]
        if len(gone):                                                             # unused: start again where the fit is worst
            err = np.sum((pick - pal[near]) ** 2, 1)
            pal[gone] = pick[np.argsort(-err)[:len(gone)]]
    return snap(pal)


def grain(h, w):
    """Even-looking noise, -0.5..0.5: a threshold pattern without visible squares"""
    y, x = np.mgrid[0:h, 0:w]
    return (52.9829189 * ((0.06711056 * x + 0.00583715 * y) % 1)) % 1 - 0.5


def quantize(img, snap, dither):
    """-> (256 colors, index per pixel); color 0 = see-through when the picture has any"""
    h, w = img.shape[:2]
    px = img.reshape(h * w, -1).astype(np.float32)
    clear = px[:, 3] < 1.5 if px.shape[1] == 4 else np.zeros(len(px), bool)
    if px.shape[1] == 4:
        clear &= px[:, :3].max(1) < 1.5
    first = 1 if clear.any() else 0
    pal = palette(px[~clear], 256 - first, snap)
    step = np.sqrt(np.median(np.sort(np.sum((pal[:, None] - pal[None]) ** 2, -1), 1)[:, 1]))        # how far apart the colors are
    g = np.stack([np.roll(grain(h, w), k * 7, 1).ravel() for k in range(px.shape[1])], 1)
    idx = nearest(np.where(clear[:, None], 0, px + g * step * dither).astype(np.float32), pal) + first
    idx[clear] = 0
    if first:
        pal = np.vstack([np.zeros((1, px.shape[1])), pal])
    return pal, idx.reshape(h, w).astype(np.uint8)


def snap565(p):
    p = np.clip(p, 0, 255)
    return np.stack([np.round(p[:, 0] / 255 * 31) * 255 / 31, np.round(p[:, 1] / 255 * 63) * 255 / 63, np.round(p[:, 2] / 255 * 31) * 255 / 31], 1)


def snap8(p):
    return np.clip(np.round(p), 0, 255)


def unmultiply(img):
    """Plain alpha, and the colors carried a little past the edges so nothing dark bleeds in"""
    a = img[..., 3:] / 255
    rgb, w = img[..., :3].copy(), a.copy()
    s, t = rgb, w
    for _ in range(4):
        s = s + 0.02 * sum(np.roll(s, d, ax) for d in (1, -1) for ax in (0, 1)); t = t + 0.02 * sum(np.roll(t, d, ax) for d in (1, -1) for ax in (0, 1))
    rgb = np.where(a > 0.98, rgb, s / np.maximum(t, 1e-6))
    return np.concatenate([np.clip(rgb, 0, 255) * (t > 1e-5), img[..., 3:]], -1)


def deflate(data):
    return min((zlib.compress(data, 9), *(c.compress(data) + c.flush() for c in [zlib.compressobj(9, zlib.DEFLATED, 15, 9, s) for s in (0, 1, 2)])), key=len)


def pack_amounts(img):
    """Four amounts -> 4 bits each, their steps hidden in even-looking noise. A row: light + cover of every pixel, then the lights"""
    h, w = img.shape[:2]
    q = np.stack([np.clip(np.floor(img[..., k] * 15 + 0.5 + (np.roll(grain(h, w), 11 * k, 1) * 0.9 if k != 0 else grain(h, w) * 0.9)), 0, 15) for k in range(4)], -1).astype(np.uint8)
    q[img < 0.004] = 0
    q[..., 0] = np.where(q[..., 1] == 0, 0, q[..., 0])                            # (no cloud: its light doesn't matter)
    return np.stack([q[..., 0] << 4 | q[..., 1], q[..., 2] << 4 | q[..., 3]], 1), q * 17


HEAD = "// GENERATED by tools/skyart.py: %s. Don't edit.\n"


def emit(world, pics, stars):
    """pics: name -> (palette or None, bytes)"""
    size = 0
    with open("source/skyart_%s.c" % world, "w") as f:
        f.write(HEAD % ("the sky of %s, painted in tools/skyart_%s.py" % (world.capitalize(), world)) + '#include "skyart.h"\n\n')
        rows = []
        for name, (pal, px) in pics.items():
            z = deflate(px.tobytes())
            size += len(z)
            words = np.frombuffer(z + bytes(-len(z) % 8), "<u8")
            if pal is not None:
                c = [(int(p[0]) << 24 | int(p[1]) << 16 | int(p[2]) << 8 | (int(p[3]) if len(p) > 3 else 255)) for p in np.round(pal).astype(int)]
                c += [0] * (256 - len(c))
                f.write("static const uint32_t %s_pal[256] = {\n" % name + "".join(" " + ",".join("0x%08x" % v for v in c[i:i + 12]) + ",\n" for i in range(0, 256, 12)) + "};\n")
            f.write("static const uint64_t %s[%d] = {\n" % (name, len(words)) + "".join(",".join("0x%x" % v for v in words[i:i + 8]) + ",\n" for i in range(0, len(words), 8)) + "};\n")
            rows.append("    { (const unsigned char*)%s, %d, %s, %d, %d }," % (name, len(z), "NULL" if pal is None else name + "_pal", px.shape[-1], px.shape[0]))
        pal, idx = pics["ridge"]
        seen, w = pal[idx][..., 3] > 3, RIDGE_W // RIDGE_COLS
        top = [max(0, int(np.argmax(seen[:, np.arange(i * w - 1, i * w + w + 1) % RIDGE_W].any(1))) - 1) for i in range(RIDGE_COLS)]
        f.write("static const unsigned char top[SKYART_RIDGE_COLS] = {\n    " + ",".join("%d" % t for t in top) + ",\n};\n")
        stars = stars[:len(stars) // 2 * 2]
        if stars:
            f.write("static const unsigned char stars[%d][4] = {\n" % len(stars) + "".join("    " + ",".join("{%d,%d,%d,%d}" % tuple(s) for s in stars[i:i + 10]) + ",\n" for i in range(0, len(stars), 10)) + "};\n")
        f.write("const SkyArt SKYART_%s = { {\n%s\n}, top, %s, %d };\n" % (world.upper(), "\n".join(rows), "stars" if stars else "NULL", len(stars)))
    return size


def header():
    with open("source/skyart.h", "w") as f:
        f.write(HEAD % "the skies of the worlds" + """#pragma once
#include <stdint.h>
#include <stddef.h>

// One picture, squeezed (zlib): a byte a pixel with a palette (0xRRGGBBAA), or two rows of bytes a row without one: the
// first has light << 4 | cover of the clouds, the second night light one << 4 | two (see tools/skyart.py)
typedef struct { const unsigned char* z; int bytes; const uint32_t* pal; short w, h; } SkyPic;
enum { SKYART_DOME, SKYART_RIDGE, SKYART_SPRITES, SKYART_PICS };
#define SKYART_RIDGE_COLS %d
#define SKYART_SHEET_W %d
#define SKYART_SHEET_H %d
typedef struct {
    SkyPic pic[SKYART_PICS];
    const unsigned char* ridgeTop;          // the mountains' first row in each strip of RIDGE
    const unsigned char (*stars)[4];        // az (12 bits), el (12 bits), kind << 4 | color
    int nStars;
} SkyArt;
extern const SkyArt %s;

// Where each thing is in SPRITES: x, y, w, h (row 0 = top). SKY_: the same in every world
""" % (RIDGE_COLS, SPR_W, SPR_H, ", ".join("SKYART_" + w.upper() for w in WORLDS)))
        for name, r in SHARED.items():
            f.write("#define SKY_%-6s %d, %d, %d, %d\n" % ((name,) + r))
        for w in WORLDS:
            m = importlib.import_module("skyart_" + w)
            f.write("\n")
            for name, r in m.SPRITES.items():
                if name not in SHARED:
                    f.write("#define %-18s %d, %d, %d, %d\n" % ((w.upper() + "_" + name,) + tuple(r)))
            for name, (what, spots) in getattr(m, "SPOTS", {}).items():           # places on RIDGE: across, up (0..1)
                f.write("#define %s_%sS %d    // %s: across, up from the foot of RIDGE (0..1)\n#define %s_%s_AT %s\n" % (
                    w.upper(), name, len(spots), what, w.upper(), name, ", ".join("{ %.4ff, %.4ff }" % s for s in spots)))


def make_sprites(m):
    sheet = np.zeros((SPR_H, SPR_W, 4))
    for name, (x, y, w, h) in m.SPRITES.items():
        p = np.clip(shrink(m.PAINT[name](w, h)), 0, 255)
        p[0, :] = p[-1, :] = 0; p[:, 0] = p[:, -1] = 0                            # nothing bleeds into the neighbours
        assert not sheet[y:y + h, x:x + w].any(), name
        sheet[y:y + h, x:x + w] = p
    return sheet


def _part(job):
    world, part = job
    m = importlib.import_module("skyart_" + world)
    if part == "sprites":
        return quantize(make_sprites(m), snap8, 0.7)
    if part == "ridge":
        pal, idx = quantize(m.make_ridge(), snap8, 0.5)
        if getattr(m, "PLAIN_RIDGE", False):
            pal[:, 3] = np.round(pal[:, 3] * 128 / 255)
        return pal, idx
    d = m.make_dome()                                                             # -> the picture, the stars
    return quantize(d[0], snap565, 0.9) + (d[1],) if d[0].shape[-1] == 3 else pack_amounts(d[0]) + (d[1],)


def main():
    from PIL import Image
    worlds = WORLDS if sys.argv[1] == "all" else sys.argv[1].split(",")
    header()
    with ProcessPoolExecutor(4) as pool:
        for w in worlds:
            jobs = {k: pool.submit(_part, (w, k)) for k in ("dome", "ridge", "sprites")}
            r = {k: v.result() for k, v in jobs.items()}
            packed = w != "celestial"
            dome = (None, r["dome"][0]) if packed else r["dome"][:2]
            size = emit(w, {"dome": dome, "ridge": r["ridge"], "sprites": r["sprites"]}, r["dome"][2])
            print("%-10s %d KB" % (w, size // 1024))
            if len(sys.argv) > 2:                                                 # what the game will show, over a plain color
                if packed:
                    for i, n in enumerate(("light", "cover", "one", "two")):
                        Image.fromarray(r["dome"][1][..., i]).save("%s/%s_%s.png" % (sys.argv[2], w, n))
                for k in ("dome", "ridge", "sprites")[packed:]:
                    pal, idx = r[k] if k != "dome" else r[k][:2]
                    p = pal[idx]
                    if k == "ridge":
                        a = np.minimum(p[..., 3:] / 127, 1)
                        p = p[..., :3] * a + np.array([120, 160, 210]) * (1 - a)
                    elif k == "sprites":
                        p = p[..., :3] + np.array([70, 90, 130]) * (1 - p[..., 3:] / 255)
                    Image.fromarray(np.clip(p, 0, 255).astype(np.uint8)).save("%s/%s_%s.png" % (sys.argv[2], w, k))


if __name__ == "__main__":
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    main()
