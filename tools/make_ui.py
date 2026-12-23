#!/usr/bin/env python3
# Miner's Haven - paints the menu art into source/ui_data.c (run on a PC).
#
#   python3 tools/make_ui.py source/ui_data.c source/ui_data.h [preview.png]
#
# Every menu is built from the pieces painted here (ui.c puts them together):
# one 256x256 sheet per world (frame, sign, buttons, rows, tabs, sockets...) in
# that world's own materials, and one shared 512x256 sheet with the cast-metal
# title letters, the icons and the button caps. The pieces are painted as height
# maps, lit from the top left like a lantern would, then snapped to a short color
# ramp, so wood, iron, ice, bark and marble all get real relief at 1:1 pixels.
#
#   Haven      a mine face framed in oak, brass brackets
#   Crimson    riveted black iron over basalt, ember seams
#   Frost      frosted beams under snow, icicles, deep blue ice
#   Fungal     gnarled roots with moss and glowing caps
#   Celestial  midnight marble with gold inlay over a starry sky
#
# Font for the titles: Nunito (the game font, SIL OFL 1.1, tools/fonts).
import math
import os
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
THEMES = ["haven", "crimson", "frost", "fungal", "celestial"]
HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL = range(5)

R = {   # ramps, dark to light
    HAVEN: dict(
        beam=[(30, 18, 12), (56, 35, 22), (86, 55, 32), (118, 77, 43), (150, 102, 58), (184, 132, 77), (222, 176, 108)],
        metal=[(52, 28, 12), (104, 62, 20), (158, 102, 32), (206, 148, 48), (238, 190, 76), (255, 226, 128), (255, 248, 204)],
        body=[(15, 12, 15), (22, 18, 21), (29, 24, 27), (35, 29, 31), (43, 36, 37), (55, 46, 45), (74, 61, 56)],
        face=[(48, 28, 16), (84, 52, 28), (116, 74, 40), (142, 94, 50), (166, 114, 62), (196, 142, 82), (236, 192, 124)],
        glow=(255, 206, 96), fleck=(214, 160, 56)),
    CRIMSON: dict(
        beam=[(14, 10, 12), (32, 26, 30), (50, 42, 48), (68, 58, 65), (90, 78, 85), (122, 107, 112), (172, 152, 152)],
        metal=[(60, 14, 8), (120, 30, 12), (184, 58, 20), (232, 98, 34), (255, 144, 60), (255, 196, 110), (255, 238, 190)],
        body=[(14, 7, 9), (21, 11, 14), (29, 16, 18), (36, 20, 22), (46, 26, 28), (60, 34, 34), (80, 46, 43)],
        face=[(26, 14, 16), (54, 32, 34), (80, 48, 48), (104, 64, 60), (128, 82, 74), (160, 108, 94), (212, 156, 130)],
        glow=(255, 132, 48), fleck=(255, 110, 36)),
    FROST: dict(
        beam=[(24, 34, 54), (44, 62, 92), (68, 92, 128), (96, 126, 164), (132, 166, 202), (180, 210, 236), (234, 248, 255)],
        metal=[(38, 58, 92), (74, 106, 148), (118, 156, 198), (164, 200, 232), (206, 232, 250), (236, 248, 255), (255, 255, 255)],
        body=[(11, 19, 37), (16, 27, 51), (21, 36, 65), (27, 46, 80), (35, 57, 96), (50, 77, 122), (82, 118, 168)],
        face=[(26, 44, 76), (46, 76, 118), (66, 104, 152), (88, 132, 182), (114, 160, 206), (154, 196, 232), (216, 240, 255)],
        glow=(170, 226, 255), fleck=(120, 170, 220)),
    FUNGAL: dict(
        beam=[(22, 19, 14), (42, 36, 24), (64, 54, 34), (88, 76, 46), (114, 102, 60), (146, 136, 82), (188, 184, 120)],
        metal=[(24, 48, 18), (42, 80, 28), (62, 116, 40), (92, 156, 56), (132, 198, 80), (182, 232, 120), (230, 255, 180)],
        body=[(11, 17, 13), (16, 25, 18), (22, 34, 24), (28, 43, 30), (36, 54, 37), (50, 73, 49), (76, 104, 68)],
        face=[(28, 36, 18), (50, 64, 30), (72, 92, 42), (94, 118, 54), (118, 144, 68), (152, 180, 92), (206, 228, 140)],
        glow=(150, 255, 190), fleck=(96, 220, 170)),
    CELESTIAL: dict(
        beam=[(12, 12, 38), (24, 24, 66), (37, 37, 95), (54, 52, 126), (80, 74, 162), (120, 110, 204), (184, 174, 246)],
        metal=[(72, 44, 20), (124, 84, 30), (180, 132, 46), (226, 180, 74), (250, 216, 116), (255, 240, 170), (255, 253, 228)],
        body=[(8, 8, 26), (12, 11, 35), (16, 15, 46), (21, 19, 57), (28, 25, 72), (42, 36, 96), (68, 58, 134)],
        face=[(28, 24, 70), (46, 40, 106), (64, 56, 138), (84, 74, 168), (108, 96, 196), (146, 134, 226), (208, 198, 255)],
        glow=(255, 226, 130), fleck=(236, 232, 255)),
}
SNOW = [(120, 150, 190), (160, 190, 222), (196, 220, 242), (222, 238, 252), (240, 249, 255), (250, 254, 255), (255, 255, 255)]
OUT = {HAVEN: (18, 10, 8), CRIMSON: (10, 5, 6), FROST: (10, 18, 36), FUNGAL: (10, 14, 9), CELESTIAL: (6, 6, 22)}

BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16.0 - 0.47


# ---------------------------------------------------------------- basics
def noise(w, h, px, py, seed):
    """Tileable value noise, 0..1: lattice cells px x py pixels."""
    nx, ny = max(1, round(w / px)), max(1, round(h / py))
    g = np.random.default_rng(seed).random((ny, nx))
    X = (np.arange(w) + 0.5) * nx / w
    Y = (np.arange(h) + 0.5) * ny / h
    x0, y0 = np.floor(X).astype(int), np.floor(Y).astype(int)
    fx, fy = X - x0, Y - y0
    fx, fy = fx * fx * (3 - 2 * fx), (fy * fy * (3 - 2 * fy))[:, None]
    a, b = g[y0 % ny][:, x0 % nx], g[y0 % ny][:, (x0 + 1) % nx]
    c, d = g[(y0 + 1) % ny][:, x0 % nx], g[(y0 + 1) % ny][:, (x0 + 1) % nx]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def shade(H, k=0.16, amb=0.46):
    """Light a height map from the top left (wraps, so tiles stay seamless)."""
    gx = (np.roll(H, -1, 1) - np.roll(H, 1, 1)) * 0.5
    gy = (np.roll(H, -1, 0) - np.roll(H, 1, 0)) * 0.5
    return amb + k * (0.62 * gx + 0.95 * gy)


def paint(S, ramp, dither=0.35):
    """Snap a 0..1 shade map to a color ramp, with a whisper of ordered dither."""
    h, w = S.shape
    n = len(ramp)
    B = np.tile(BAYER, (h // 4 + 1, w // 4 + 1))[:h, :w]
    i = np.clip(np.round(S * (n - 1) + B * dither), 0, n - 1).astype(int)
    return np.array(ramp, float)[i]


def cut_box(w, h, x0, y0, x1, y1, c):
    """Distance in from the edge of a box with cut corners (negative = outside)."""
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    dx = np.minimum(X - x0, x1 - X)
    dy = np.minimum(Y - y0, y1 - Y)
    return np.minimum(np.minimum(dx, dy), (dx + dy - c) * 0.7071)


def poly(w, h, pts, ss=4):
    im = Image.new("L", (w * ss, h * ss))
    ImageDraw.Draw(im).polygon([(x * ss, y * ss) for x, y in pts], fill=255)
    return np.asarray(im.resize((w, h), Image.BOX), float) / 255


def disc(w, h, cx, cy, r):
    X, Y = np.meshgrid(np.arange(w) + 0.5, np.arange(h) + 0.5)
    return np.clip(r + 0.5 - np.hypot(X - cx, Y - cy), 0, 1)


class Pic:
    """An RGBA picture in floats, painted back to front."""
    def __init__(s, w, h):
        s.w, s.h = w, h
        s.c, s.a = np.zeros((h, w, 3)), np.zeros((h, w))

    def put(s, rgb, a):
        rgb = np.broadcast_to(np.asarray(rgb, float), s.c.shape)
        a = np.clip(np.broadcast_to(a, s.a.shape), 0, 1)
        o = a + s.a * (1 - a)
        s.c = np.where(o[..., None] > 0, (rgb * a[..., None] + s.c * (s.a * (1 - a))[..., None]) / np.maximum(o, 1e-6)[..., None], s.c)
        s.a = o

    def outline(s, rgb, mask):
        m = mask > 0.5
        g = m.copy()
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            q = np.zeros_like(m)
            q[max(0, dy):s.h + min(0, dy), max(0, dx):s.w + min(0, dx)] = m[max(0, -dy):s.h + min(0, -dy), max(0, -dx):s.w + min(0, -dx)]
            g |= q
        s.put(rgb, (g & ~m) * 1.0)

    def img(s):
        a = np.round(np.clip(s.a, 0, 1) * 255)
        return np.dstack([np.clip(s.c, 0, 255), a]).astype(np.uint8)


def rivet(p, th, cx, cy, r=2.0, ramp="metal"):
    X, Y = np.meshgrid(np.arange(p.w) + 0.5 - cx, np.arange(p.h) + 0.5 - cy)
    d = np.hypot(X, Y)
    p.put(OUT[th], np.clip(r + 1.1 - np.hypot(X - 0.5, Y - 0.6), 0, 1) * 0.75)
    S = 0.62 - 0.26 * (X * 0.6 + Y * 0.9) / max(r, 1)
    p.put(paint(S, R[th][ramp], 0), np.clip(r + 0.5 - d, 0, 1))


# ---------------------------------------------------------------- materials (height maps)
def grain(w, h, seed, along="x"):
    if along == "y":
        return grain(h, w, seed).T
    warp = noise(w, h, 24, 8, seed + 1) * 3.0
    y = np.arange(h)[:, None] + warp
    rings = np.sin(y * 2.1 + noise(w, h, 16, 5, seed + 2) * 5.0)
    fine = noise(w, h, 12, 1, seed + 3)
    return rings * 0.55 + fine * 2.2


def beam_height(th, w, h, seed, along):
    if th == HAVEN:
        return grain(w, h, seed, along)
    if th == CRIMSON:
        return noise(w, h, 3, 3, seed) * 0.9 + noise(w, h, 12, 12, seed + 1) * 1.4
    if th == FROST:
        return grain(w, h, seed, along) * 0.7 + noise(w, h, 4, 4, seed + 5) * 1.6
    if th == FUNGAL:
        g = grain(w, h, seed, along) * 1.2
        t = np.arange(w if along == "x" else h)
        n = len(t)
        tw = np.sin(t * 2 * math.pi * 2 / n) * 1.3 + np.sin(t * 2 * math.pi * 5 / n + 1) * 0.8
        return g + (tw[None, :] if along == "x" else tw[:, None])
    v = noise(w, h, 16, 16, seed) * 4 + noise(w, h, 6, 6, seed + 1) * 1.5
    return np.abs(np.sin(v * 1.9)) * 1.0


def veins(w, h, seed, n, spread, tile=True):
    """Thin branching cracks: 1 on the line, fading out over a couple of pixels (tileable)."""
    rng = np.random.default_rng(seed)
    D = np.full((h, w), 99.0)
    X, Y = np.meshgrid(np.arange(w), np.arange(h))
    for _ in range(n):
        x, y, a = rng.random() * w, rng.random() * h, rng.random() * 6.283
        for k in range(int(spread * (0.6 + rng.random()))):
            a += (rng.random() - 0.5) * 0.9
            x, y = x + math.cos(a) * 1.4, y + math.sin(a) * 1.4
            dx = np.abs(X - x % w); dy = np.abs(Y - y % h)
            D = np.minimum(D, np.hypot(np.minimum(dx, w - dx), np.minimum(dy, h - dy)))
    return D


def body_tile(th, n=96):
    """The rock behind the text: quiet, but clearly that world's rock."""
    ramp = R[th]["body"]
    if th == HAVEN:          # rough-hewn slate: chisel facets, a few gold flecks
        H = np.zeros((n, n))
        rng = np.random.default_rng(5)
        X, Y = np.meshgrid(np.arange(n), np.arange(n))
        P = rng.random((26, 2)) * n
        tilt = (rng.random((26, 2)) - 0.5) * 0.9
        d = np.stack([np.hypot((X - x + n / 2) % n - n / 2, ((Y - y + n / 2) % n - n / 2) * 1.5) for x, y in P])
        near = d.argmin(0)
        two = np.sort(d, 0)
        S = 0.42 + tilt[near][..., 0] * 0.22 + tilt[near][..., 1] * 0.22 + (noise(n, n, 3, 3, 8) - 0.5) * 0.14
        S -= np.clip(1.3 - (two[1] - two[0]), 0, 1) * 0.17
        img = paint(S, ramp, 0.5)
        for k in range(9):
            x, y = rng.integers(2, n - 3, 2)
            img[y, x:x + 2] = R[th]["metal"][2]
            img[y, x] = R[th]["metal"][3]
        return img
    if th == CRIMSON:        # cooled lava: dark plates, embers deep in the cracks
        rng = np.random.default_rng(11)
        X, Y = np.meshgrid(np.arange(n), np.arange(n))
        P = rng.random((17, 2)) * n
        wx, wy = (noise(n, n, 12, 12, 3) - 0.5) * 9, (noise(n, n, 12, 12, 4) - 0.5) * 9
        d = np.sort(np.stack([np.hypot((X + wx - x + n / 2) % n - n / 2, (Y + wy - y + n / 2) % n - n / 2) for x, y in P]), 0)
        e = d[1] - d[0]
        H = np.minimum(e, 5) * 0.8 + noise(n, n, 4, 4, 6) * 1.6
        S = shade(H, 0.17, 0.40)
        img = paint(S, ramp, 0.5)
        hot = np.clip(1.5 - e, 0, 1) * (noise(n, n, 20, 20, 9) > 0.46)
        img = img * (1 - hot[..., None] * 0.75) + np.array((168, 48, 16)) * hot[..., None] * 0.75
        return img
    if th == FROST:          # clear blue ice: long fractures, trapped bubbles
        S = 0.40 + (noise(n, n, 32, 32, 2) - 0.5) * 0.35 + (noise(n, n, 5, 5, 3) - 0.5) * 0.07
        X, Y = np.meshgrid(np.arange(n), np.arange(n))
        for sl, off, amp in ((1, 10, .20), (1, 58, .13), (-1, 30, .16), (2, 70, .10)):
            q = (X * sl + Y + off + np.round((noise(n, n, 24, 24, off) - .5) * 6)) % n
            S += np.where(q == 0, amp, 0) - np.where(q == 1, amp * 0.5, 0)
            S += np.clip(12 - q, 0, 12) / 12 * 0.05
        rng = np.random.default_rng(3)
        img = paint(S, ramp, 0.6)
        for k in range(12):
            x, y = rng.integers(2, n - 3, 2)
            img[y, x] = ramp[6]
        return img
    if th == FUNGAL:         # soft loam: root threads, glowing spores
        H = noise(n, n, 5, 5, 2) * 2.4 + noise(n, n, 14, 14, 3) * 5
        S = shade(H, 0.15, 0.42)
        D = veins(n, n, 21, 7, 34)
        S += np.clip(1.2 - D, 0, 1) * 0.24 - np.clip(1 - np.abs(D - 2), 0, 1) * 0.10
        img = paint(S, ramp, 0.5)
        rng = np.random.default_rng(6)
        for k in range(11):
            x, y = rng.integers(2, n - 3, 2)
            img[y, x] = (92, 190, 140)
            img[y + 1, x] = (44, 92, 64)
        return img
    S = 0.24 + noise(n, n, 48, 48, 2) * 0.30 + noise(n, n, 16, 16, 3) * 0.14        # night sky: nebula and stars
    S += np.exp(-((np.sin((np.arange(n)[None, :] + np.arange(n)[:, None]) * 2 * math.pi / n)) * 1.6) ** 2) * 0.16
    img = paint(S, ramp, 0.9)
    pink = np.clip(noise(n, n, 32, 32, 7) - 0.55, 0, 1)[..., None]
    img = img * (1 - pink * 0.6) + np.array((70, 34, 96)) * pink * 0.6
    rng = np.random.default_rng(9)
    for k in range(30):
        x, y = rng.integers(2, n - 3, 2)
        b = rng.random()
        img[y, x] = (np.array((236, 232, 255)) * (0.45 + 0.5 * b))
        if b > 0.86:
            for q in ((0, 1), (0, -1), (1, 0), (-1, 0)):
                img[y + q[0], x + q[1]] = (104, 96, 168)
    return img


# ---------------------------------------------------------------- the frame (one 104x104 panel, cut into nine)
C, E = 28, 48            # corner size, edge length
F = 2 * C + E
MX, T = 4, 9             # room outside the beam for things that stick out, beam thickness


def frame(th):
    p = Pic(F, F)
    X, Y = np.meshgrid(np.arange(F) + 0.5, np.arange(F) + 0.5)
    d = cut_box(F, F, MX, MX, F - MX, F - MX, 3)
    # soft shadow under everything, then the inner shadow the frame throws on the rock
    p.put((0, 0, 0), np.clip((cut_box(F, F, MX + 1, MX + 2, F - MX + 3, F - MX + 4, 4) + 3) / 4, 0, 1) * (d < 0) * 0.45)
    inner = cut_box(F, F, MX + T, MX + T, F - MX - T, F - MX - T, 0)
    ish = np.clip(1 - np.maximum(np.minimum(X - (MX + T) + 1, Y - (MX + T) - 2), 0) / 7, 0, 1) * 0.62
    ish = np.maximum(ish, np.clip(1 - np.maximum(inner, 0) / 3, 0, 1) * 0.35)
    p.put((0, 0, 0), np.where(inner > 0, ish, 0))
    # the beams: long grain along each side, tiling every E pixels
    side = np.minimum(X, F - X) < np.minimum(Y, F - Y)
    gh = np.tile(beam_height(th, E, 24, 40 + th, "x"), (6, 3))
    gv = np.tile(beam_height(th, 24, E, 60 + th, "y"), (3, 6))
    Hh = np.roll(gh, C, 1)[:F, :F]
    Hv = np.roll(gv, C, 0)[:F, :F]
    prof = np.minimum(np.minimum(d, T - d) * (1.5 if th != CRIMSON else 1.0), 3.2 if th != CRIMSON else 1.6)
    H = np.where(side, Hv, Hh) * (0.8 if th != CELESTIAL else 0.35) + prof * 2.1
    m = (d >= 0) & (d < T)
    amb = {HAVEN: 0.50, CRIMSON: 0.42, FROST: 0.55, FUNGAL: 0.48, CELESTIAL: 0.42}[th]
    S = shade(H, 0.105, amb)
    S = np.where((X + Y) > F * 1.0, S * 0.86, S)           # right and bottom sides sit in the shade
    p.put(paint(S, R[th]["beam"]), m)
    p.put(OUT[th], ((d >= 0) & (d < 1)) | ((d >= T - 1) & (d < T)))
    if th == HAVEN:                                         # a thin brass line inside the oak
        p.put(R[th]["metal"][3], (d >= T) & (d < T + 1))
        p.put(R[th]["metal"][5], ((d >= T) & (d < T + 1) & (Y > F / 2)) * 0.6)
    if th == CRIMSON:                                       # the seam between iron and rock still glows
        flick = np.where(side, np.tile(noise(1, E, 1, 9, 5), (6, 1))[(np.arange(F) - C) % E][:, :1], np.tile(noise(E, 1, 9, 1, 5), (1, 3))[:, (np.arange(F) - C) % E])
        for k, a in ((0, 1.0), (1, 0.55), (2, 0.28), (3, 0.12)):
            p.put((255, 150 - k * 26, 56 - k * 12), ((d >= T + k) & (d < T + k + 1)) * a * (0.45 + 0.55 * flick))
        for q in range(C + 12, F - C, 24):                  # rivets along the iron
            for x, y in ((q, MX + T / 2), (q, F - MX - T / 2), (MX + T / 2, q), (F - MX - T / 2, q)):
                rivet(p, th, x, y, 1.6, "beam")
    if th == FROST:
        p.put((206, 236, 255), ((d >= T) & (d < T + 1)) * 0.8)
        e = np.arange(E)
        snow = 4 + np.round(1.4 * np.sin(e * 2 * math.pi / E * 2) + 1.2 * np.sin(e * 2 * math.pi / E * 5 + 1))
        ice = np.zeros(E, int)
        for x, l in ((3, 6), (9, 10), (14, 5), (21, 8), (26, 4), (33, 11), (38, 6), (44, 8)):
            ice[x] = l
            ice[(x + 1) % E] = max(ice[(x + 1) % E], l - 3)
            ice[x - 1] = max(ice[x - 1], l - 5)
        for x in range(MX + 2, F - MX - 2):
            s, l = int(snow[(x - C) % E]), int(ice[(x - C) % E])
            for y in range(MX - 2, MX - 2 + s + 1):
                p.c[y, x] = SNOW[6 if y < MX else 4 if y < MX - 2 + s else 2]; p.a[y, x] = 1
            for k in range(l):
                y = MX + T + k
                p.c[y, x] = R[th]["metal"][5 if k < 2 else 4 if k < l - 2 else 6]; p.a[y, x] = 0.92 if k < l - 1 else 0.7
    if th == FUNGAL:
        p.put(R[th]["metal"][1], ((d >= T) & (d < T + 1)) * 0.9)
        e = np.arange(E)
        moss = 4 + np.round(1.6 * np.sin(e * 2 * math.pi / E * 3) + 1.5 * np.sin(e * 2 * math.pi / E * 7 + 2))
        rng = np.random.default_rng(4)
        col = rng.integers(0, 3, (8, E))
        for x in range(MX + 1, F - MX - 1):
            s = int(moss[(x - C) % E])
            for y in range(MX - 2, MX - 1 + s):
                k = 2 + col[(y + 4) % 8, (x - C) % E] + (1 if y < MX else 0) - (1 if y > MX - 4 + s else 0)
                p.c[y, x] = R[th]["metal"][min(5, k)]; p.a[y, x] = 1
        for x, l in ((8, 7), (22, 11), (37, 6)):            # hanging tendrils
            for k in range(l):
                q = C + x + (1 if k % 5 > 2 else 0)
                p.put(R[th]["metal"][2 if k < l - 1 else 5], (np.floor(X) == q) & (np.floor(Y) == MX + T + k))
    if th == CELESTIAL:                                     # gold inlay down the middle of the marble, gold lip inside
        p.put(paint(np.where(side, 0.62 + 0.25 * np.sin(Y * 2 * math.pi / E), 0.62 + 0.25 * np.sin(X * 2 * math.pi / E)), R[th]["metal"], 0), (d >= 4) & (d < 5))
        p.put(R[th]["metal"][1], (d >= 5) & (d < 6))
        p.put(R[th]["metal"][4], (d >= T) & (d < T + 1))
        p.put(R[th]["metal"][1], ((d >= T + 1) & (d < T + 2)) * 0.7)
    corners(p, th)
    return p.img()


def corners(p, th):
    """The four corner pieces: what holds each world's frame together."""
    X, Y = np.meshgrid(np.arange(F) + 0.5, np.arange(F) + 0.5)
    for fx in (0, 1):
        for fy in (0, 1):
            U, V = (F - X if fx else X), (F - Y if fy else Y)       # from this corner
            L, W = 22, 13
            if th in (HAVEN, CRIMSON):                              # an L-shaped bracket, bolted on
                o = MX - 2
                q = np.minimum(np.minimum(U - o, V - o), np.maximum(np.minimum(o + L - U, o + W - V), np.minimum(o + W - U, o + L - V)))
                q = np.minimum(q, (U + V - 2 * o - 4) * 0.7071)
                q = np.minimum(q, np.maximum((o + L + W - 4 - U - V) * 0.7071 + 2.2, 0) + 0)
                m = q > 0
                p.put((0, 0, 0), np.roll(np.roll(m, 1, 0), 1, 1) * 0.5)
                H = np.minimum(q, 2.2) * 2.6 + noise(F, F, 3, 3, 7) * 0.8
                p.put(paint(shade(H, 0.12, 0.52 if th == HAVEN else 0.5), R[th]["metal" if th == HAVEN else "beam"]), m)
                p.put(OUT[th], m & (q < 1))
                cx, cy = (F - o - 6.5 if fx else o + 6.5), (F - o - 6.5 if fy else o + 6.5)
                if th == CRIMSON:                                   # an ember set in the corner
                    g = 4.6 - (np.abs(X - cx) + np.abs(Y - cy))
                    p.put(OUT[th], g > -1.2)
                    p.put(paint(0.72 - 0.10 * ((X - cx) + (Y - cy)), R[th]["metal"], 0), g > 0)
                else:
                    rivet(p, th, cx, cy, 2.8)
                e = 11.5
                rivet(p, th, cx + (-e if fx else e), cy, 1.5, "metal" if th == HAVEN else "beam")
                rivet(p, th, cx, cy + (-e if fy else e), 1.5, "metal" if th == HAVEN else "beam")
            elif th == FROST:                                       # a cluster of ice crystals
                for ax, ay, bx, by, w in ((3, 12, 21, 7, 3.6), (12, 3, 7, 21, 3.6), (2.5, 2.5, 18, 18, 4.6)):
                    q = [(ax, ay), (bx, by)]
                    if fx: q = [(F - a, b) for a, b in q]
                    if fy: q = [(a, F - b) for a, b in q]
                    (x0, y0), (x1, y1) = q
                    ln = math.hypot(x1 - x0, y1 - y0)
                    ux, uy = (x1 - x0) / ln, (y1 - y0) / ln
                    t = (X - x0) * ux + (Y - y0) * uy
                    s = -(X - x0) * uy + (Y - y0) * ux
                    wd = np.minimum(np.minimum(w, t * 1.2 + 0.8), (ln - t) * 0.85)
                    m = (np.abs(s) < wd) & (t > 0)
                    p.put(OUT[th], (np.abs(s) < wd + 1.1) & (t > -1) & (t < ln + 1))
                    lit = (s * (-uy) * 0.62 + s * ux * 0.95) < 0
                    S = np.where(np.abs(s) < 0.6, 0.98, np.where(lit, 0.80, 0.46)) - t / ln * 0.12
                    p.put(paint(S, R[th]["metal"], 0.2), m)
            elif th == FUNGAL:                                      # knotted root with a little glowing mushroom
                cx, cy = (F - 9 if fx else 9), (F - 9 if fy else 9)
                r = np.hypot(X - cx, Y - cy)
                m = r < 9.2 + 0.8 * np.sin(np.arctan2(Y - cy, X - cx) * 5)
                p.put(OUT[th], r < 10.6)
                H = np.sqrt(np.maximum(81 - r * r, 0)) * 0.9 + np.sin(r * 1.9) * 0.7
                p.put(paint(shade(H, 0.12, 0.5), R[th]["beam"]), m)
                mx, my = cx + (-2 if fx else 2), cy + (2 if not fy else 1)
                cap = ((X - mx) / 6.2) ** 2 + ((Y - my) / 5.0) ** 2
                p.put(OUT[th], (cap < 1.45) & (Y < my + 1.6))
                p.put((222, 214, 184), (np.abs(X - mx) < 1.8) & (Y >= my) & (Y < my + 5.5))
                p.put((150, 140, 110), (X - mx > 0.6) & (X - mx < 1.8) & (Y >= my) & (Y < my + 5.5))
                teal = [(16, 74, 66), (26, 112, 94), (44, 156, 126), (74, 204, 160), (124, 240, 192), (190, 255, 224), (240, 255, 248)]
                p.put(paint(0.62 - 0.09 * (X - mx) * 0.6 - 0.11 * (Y - my + 2), teal, 0.2), (cap < 1) & (Y < my + 0.8))
                for sx, sy in ((-2.5, -2), (1.5, -3), (3.2, -0.8)):
                    p.put((244, 255, 240), np.hypot(X - mx - sx, Y - my - sy) < 0.95)
            else:                                                   # a gold plate with a star
                cx, cy = (F - 10.5 if fx else 10.5), (F - 10.5 if fy else 10.5)
                a, b = np.abs(X - cx), np.abs(Y - cy)
                q = np.minimum(8.6 - np.maximum(a, b), (12.4 - a - b) * 0.7071)
                m = q > 0
                p.put((0, 0, 0), np.roll(np.roll(m, 1, 0), 1, 1) * 0.5)
                p.put(paint(shade(np.minimum(q, 2) * 2.6, 0.12, 0.42), R[th]["beam"]), m)
                p.put(paint(shade(np.minimum(q, 2) * 2.6, 0.12, 0.55), R[th]["metal"]), m & (q < 2.2))
                p.put(OUT[th], m & (q < 0.8))
                star = 7.2 / (1 + 0) - (a + b + 2.6 * np.minimum(a, b))
                p.put(R[th]["metal"][1], star > -1.3)
                p.put(paint(0.86 - 0.05 * ((X - cx) + (Y - cy)), R[th]["metal"], 0), star > 0)


# ---------------------------------------------------------------- buttons, rows, signs
def slab(p, th, x0, y0, x1, y1, ramp, seed, cut=3, amb=0.50, k=0.10, rough=0.55, lift=2.0):
    """A cut-cornered slab of the world's material, lit and beveled. Returns the distance map."""
    d = cut_box(p.w, p.h, x0, y0, x1, y1, cut)
    H = beam_height(th, p.w, p.h, seed, "x") * rough + np.minimum(np.maximum(d, 0), 2.6) * lift
    p.put(paint(shade(H, k, amb), ramp), d > 0)
    return d


def button(th, state):
    """72x36: caps 12, a face 30 high standing on a 4 px thick side. States: 0 idle, 1 picked, 2 pressed, 3 off."""
    W, Hh = 72, 36
    p = Pic(W, Hh)
    r = R[th]
    up = 3 if state == 2 else 0
    ramp = r["face"] if state in (1, 2) else r["beam"]
    if state == 3:
        ramp = [tuple(int(v * 0.42 + 0.30 * sum(c) / 3 * 0.42 + 8) for v in c) for c in r["beam"]]
    p.put((0, 0, 0), np.clip(cut_box(W, Hh, 1, 3, W - 1, Hh, 4) + 0.5, 0, 1) * 0.55)
    p.put(OUT[th], cut_box(W, Hh, 0, up, W, Hh - 1, 4) > 0)
    side = cut_box(W, Hh, 1, up + 1, W - 1, Hh - 2, 4)
    p.put(paint(0.20 + 0 * side, ramp, 0), side > 0)
    p.put(ramp[0], (side > 0) & (np.arange(Hh)[:, None] >= Hh - 4))
    face = slab(p, th, 1, up + 1, W - 1, Hh - 6 + up * 0.9, ramp, 80 + th, 3, 0.52 if state != 3 else 0.42, 0.10, {HAVEN: 1.25, CRIMSON: 1.3, FROST: 1.0, FUNGAL: 1.2, CELESTIAL: 1.6}[th] if state != 3 else 0.5, 2.2)
    Y = np.arange(Hh)[:, None] + 0.5
    X = np.arange(W)[None, :] + 0.5
    y0, y1 = up + 1, Hh - 6 + up * 0.9
    # end caps in the world's metal, one bolt each
    if state != 3:
        cap = np.minimum(np.minimum(X, W - X) - 1, 99) * np.ones_like(face)
        m = (face > 0) & (cap < 7)
        met = r["metal"] if th != CRIMSON else (r["metal"] if state in (1, 2) else r["beam"])
        mm = np.minimum(face, 7 - cap)
        p.put(paint(shade(np.minimum(mm, 2) * 2.4, 0.12, 0.50 if state in (1, 2) else 0.36), met), m)
        p.put(OUT[th], (face > 0) & (cap >= 7) & (cap < 8))
        for cx in (4.8, W - 4.8):
            rivet(p, th, cx, (y0 + y1) / 2, 1.7, "metal" if th != CRIMSON or state in (1, 2) else "beam")
    if state in (1, 2):                                      # a lit rim
        p.put(r["glow"], ((face > 0) & (face < 1)) * 1.0)
        p.put((255, 255, 255), ((face > 0) & (face < 1) & (Y < y0 + 1)) * 0.55)
        p.put(r["glow"], np.clip((y1 - 10 - Y) / 18, 0, 1) * (face > 1) * 0.20)
    if th == FROST and state != 3:                           # snow settles on the top edge
        for x in range(4, W - 4):
            s = 1 + (1 if math.sin(x * 2 * math.pi / 24 * 1.0) > 0.1 else 0)
            for q in range(s):
                p.c[up + q, x] = SNOW[6 if q == 0 else 3]; p.a[up + q, x] = 1
    if th == FUNGAL and state != 3:
        for x in range(4, W - 4):
            s = 1 + (1 if math.sin(x * 2 * math.pi / 24 * 2) > 0.2 else 0) + (1 if x % 8 == 3 else 0)
            for q in range(s):
                p.c[up + q, x] = r["metal"][4 if q == 0 else 3 if x % 3 else 2]; p.a[up + q, x] = 1
    return p.img()


def row(th, sel):
    """48x24 list row, corners 8: a plate let into the rock; picked = lit from inside."""
    W, Hh = 48, 24
    p = Pic(W, Hh)
    r = R[th]
    d = cut_box(W, Hh, 0, 0, W, Hh, 3)
    Y = np.arange(Hh)[:, None] + 0.5
    p.put(OUT[th], d > 0)
    q = cut_box(W, Hh, 1, 1, W - 1, Hh - 1, 2.5)
    if sel:
        base = np.array(r["face"][2], float) * (1.12 - 0.42 * Y / Hh)[..., None]
        n = noise(W, Hh, 12, 1.5, 90 + th)[..., None] * 16 - 8
        p.put(np.clip(base + n, 0, 255), q > 0)
        p.put(r["glow"], (q > 0) & (q < 1))
        p.put(r["face"][0], ((q >= 1) & (q < 2)) * 0.9)
        p.put(r["glow"], ((Y > 2) & (Y < 4) & (q > 2)) * 0.35)
    else:
        base = np.array(r["body"][4], float) * 1.12 * (1.10 - 0.26 * Y / Hh)[..., None] + 4
        n = noise(W, Hh, 12, 1.5, 90 + th)[..., None] * 8 - 4
        p.put(np.clip(base + n, 0, 255), q > 0)
        p.put(r["body"][6], ((q > 0) & (q < 1) & (Y < 2.1)) * 1.0)
        p.put(r["body"][0], ((q > 0) & (q < 1) & (Y > Hh - 2.1)) * 1.0)
    return p.img()


def well(th):
    """32x32, corners 8: a dark recess for values, lists and pictures."""
    W = 32
    p = Pic(W, W)
    d = cut_box(W, W, 0, 0, W, W, 3)
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(W) + 0.5)
    dark = np.array(R[th]["body"][0], float) * 0.72
    p.put(R[th]["body"][6], ((d > 0) & (X + Y > W)) * 0.85)
    p.put((0, 0, 0), ((d > 0) & (X + Y <= W)) * 0.95)
    q = cut_box(W, W, 1, 1, W - 1, W - 1, 2.5)
    p.put(dark, (q > 0) * 1.0)
    p.put((0, 0, 0), (q > 0) * np.clip(1 - np.minimum(X - 1, Y - 1) / 5, 0, 1) * 0.55)
    return p.img()


def socket(th):
    """32x32, corners 12: the metal-rimmed niche an icon sits in."""
    W = 32
    p = Pic(W, W)
    d = cut_box(W, W, 0, 0, W, W, 6)
    p.put(OUT[th], d > 0)
    met = R[th]["metal"] if th != CRIMSON else R[th]["beam"]
    H = np.minimum(np.maximum(np.minimum(d - 1, 4.4 - d), 0), 1.4) * 3.6
    p.put(paint(shade(H, 0.13, 0.46), met), (d > 1) & (d < 4.2))
    p.put(OUT[th], (d >= 4.2) & (d < 5.2))
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(W) + 0.5)
    fill = np.array(R[th]["body"][2], float) * (0.72 + 0.5 * Y / W)[..., None]
    p.put(fill, d >= 5.2)
    p.put((0, 0, 0), ((d >= 5.2) * np.clip(1 - (np.minimum(X, Y) - 5) / 4, 0, 1)) * 0.5)
    return p.img()


def sign(th):
    """72x32, caps 26: the title sign that hangs over the frame's top beam."""
    W, Hh = 72, 32
    p = Pic(W, Hh)
    r = R[th]
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    ex = np.minimum(X, W - X)
    # arrow-headed ends, a straight middle
    def shape(g):
        return np.minimum(np.minimum(Y - 1 - g, Hh - 4 - g - Y), (ex - 1 - g - np.abs(Y - (Hh - 3) / 2) * 0.55) * 0.876)
    d = shape(0)
    p.put((0, 0, 0), np.clip(np.roll(d, 2, 0) + 0.5, 0, 1) * 0.5)
    p.put(OUT[th], d > 0)
    met = r["metal"]
    H = np.minimum(np.maximum(np.minimum(d - 1, 4.2 - d), 0), 1.4) * 3.4
    p.put(paint(shade(H, 0.13, 0.50), met), (d > 1) & (d < 4))
    p.put(OUT[th], (d >= 4) & (d < 5))
    G = beam_height(th, W, Hh, 120 + th, "x") * 0.6 + np.minimum(np.maximum(d - 5, 0), 2) * 1.6
    dk = [tuple(int(v * 0.80) for v in c) for c in r["beam"]]
    p.put(paint(shade(G, 0.09, 0.32), dk), d >= 5)
    p.put((0, 0, 0), ((d >= 5) & (d < 7) & (Y < 12)) * 0.35)
    for cx in (15, W - 15):
        gem(p, th, cx, (Hh - 3) / 2, 4.6)
    if th == FROST:
        for x in range(9, W - 9):
            s = 2 + int(round(math.sin((x - 26) * 2 * math.pi / 20) * 0.9))
            for q in range(s + 1):
                p.c[q, x] = SNOW[6 if q < s else 3]; p.a[q, x] = 1
    if th == FUNGAL:
        for x in range(9, W - 9):
            s = 2 + int(round(math.sin((x - 26) * 2 * math.pi / 10) * 0.9))
            for q in range(s + 1):
                p.c[q, x] = met[5 if q == 0 else 3 if (x + q) % 3 else 2]; p.a[q, x] = 1
    return p.img()


GEMS = {   # each world's stone, dark to light
    HAVEN: [(110, 62, 8), (168, 104, 16), (220, 152, 30), (250, 196, 60), (255, 226, 120), (255, 246, 190), (255, 255, 240)],
    CRIMSON: [(90, 6, 16), (140, 14, 26), (194, 28, 40), (236, 58, 58), (255, 112, 96), (255, 178, 156), (255, 236, 224)],
    FROST: [(20, 70, 130), (36, 110, 180), (66, 156, 222), (112, 200, 248), (166, 228, 255), (216, 246, 255), (255, 255, 255)],
    FUNGAL: [(10, 84, 62), (20, 126, 92), (40, 172, 124), (78, 216, 158), (136, 246, 196), (196, 255, 228), (244, 255, 250)],
    CELESTIAL: [(70, 28, 140), (104, 52, 190), (146, 88, 234), (184, 132, 255), (214, 178, 255), (238, 220, 255), (255, 255, 255)],
}


def gem(p, th, cx, cy, r):
    """A faceted stone in a claw setting."""
    X, Y = np.meshgrid(np.arange(p.w) + 0.5 - cx, np.arange(p.h) + 0.5 - cy)
    g = r - (np.abs(X) * 1.05 + np.abs(Y) * 0.9)
    p.put(OUT[th], g > -2.0)
    p.put(paint(0.55 - 0.09 * (X + Y), R[th]["metal"], 0), (g > -1.1) & (g <= 0.1))
    S = np.where(Y < 0, np.where(X < 0, 0.86, 0.60), np.where(X < 0, 0.50, 0.26))
    S = np.where(g > r * 0.52, 0.72, S)
    p.put(paint(S, GEMS[th], 0), g > 0)
    p.put((255, 255, 255), ((np.floor(X + 0.5) == -1) & (np.floor(Y + 0.5) == -1)) * 0.95)


def tab(th, on):
    """40x26, caps 10: on = joins the panel under it, off = set back and dark."""
    W, Hh = 40, 26
    p = Pic(W, Hh)
    r = R[th]
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    y0 = 0 if on else 3
    d = np.minimum(np.minimum(np.minimum(X, W - X), Y - y0), (np.minimum(X, W - X) + Y - y0 - 5) * 0.7071)
    p.put(OUT[th], d > 0)
    q = d - 1
    if on:
        H = beam_height(th, W, Hh, 140 + th, "x") * 0.5 + np.minimum(np.maximum(q, 0), 2) * 2.2
        p.put(paint(shade(H, 0.10, 0.50), r["face"]), q > 0)
        p.put(r["glow"], (q > 0) & (q < 1))
        p.put(r["glow"], (q >= 1) * np.clip((14 - Y) / 14, 0, 1) * 0.22)
    else:
        H = beam_height(th, W, Hh, 140 + th, "x") * 0.5 + np.minimum(np.maximum(q, 0), 2) * 1.6
        dk = [tuple(int(v * 0.62) for v in c) for c in r["beam"]]
        p.put(paint(shade(H, 0.10, 0.38), dk), q > 0)
        p.put((0, 0, 0), (q > 0) * np.clip((Y - Hh + 7) / 7, 0, 1) * 0.5)
    return p.img()


def pointer(th):
    p = Pic(18, 18)
    gem(p, th, 9, 9, 6.6)
    return p.img()


def bar(th):
    """24x14, caps 6: the empty tube of a progress bar."""
    W, Hh = 24, 14
    p = Pic(W, Hh)
    d = cut_box(W, Hh, 0, 0, W, Hh, 4)
    p.put(OUT[th], d > 0)
    met = R[th]["metal"] if th != CRIMSON else R[th]["beam"]
    p.put(paint(shade(np.minimum(np.maximum(np.minimum(d - 1, 3 - d), 0), 1) * 3, 0.16, 0.44), met), (d > 1) & (d < 2.7))
    p.put(np.array(R[th]["body"][0], float) * 0.6, d >= 2.7)
    return p.img()


def fill(th):
    """32x8 tile: what runs through it (white-ish, tinted by ui.c)."""
    W, Hh = 32, 8
    Y = np.arange(Hh)[:, None]
    lv = np.array([0.80, 1.0, 0.98, 0.86, 0.80, 0.74, 0.66, 0.52])[Y[:, 0]][:, None] * np.ones((1, W))
    X = np.arange(W)[None, :]
    lv = lv * (1 + 0.10 * (((X + Y) % 16) < 6))
    p = Pic(W, Hh)
    p.put(np.repeat((np.clip(lv, 0, 1) * 255)[..., None], 3, 2), 1.0)
    return p.img()


def plate(th):
    """72x24, corners 12 x 8: the small see-through plaque that floats over the 3D world (top screen)."""
    W, Hh = 72, 24
    p = Pic(W, Hh)
    r = R[th]
    d = cut_box(W, Hh, 0, 0, W, Hh, 4)
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    p.put(OUT[th], (d > 0) * 0.92)
    q = cut_box(W, Hh, 2, 2, W - 2, Hh - 2, 3)
    base = np.array(r["body"][2], float) * np.clip(1.5 - 0.9 * Y / Hh, 0.6, 1.5)[..., None]
    p.c = np.where((q > 0)[..., None], base, p.c)
    p.a = np.where(q > 0, 0.86, p.a)
    met = r["metal"]
    corner = (np.minimum(X, W - X) < 9) & (np.minimum(Y, Hh - Y) < 7)
    rim = (d > 1) & (d < 2.1)
    p.put(r["beam"][4], rim * 1.0)
    p.put(met[2], (rim & (Y > Hh / 2)) * 0.35)
    p.put(met[4], (rim & corner) * 1.0)
    p.put(met[5], (rim & corner & (Y < Hh / 2)) * 0.8)
    p.put(met[3], ((d >= 2.1) & (d < 3.1) & (np.minimum(X, W - X) < 6) & (np.minimum(Y, Hh - Y) < 6)) * 0.9)
    p.put((255, 255, 255), ((q > 0) & (Y > 3) & (Y < 4)) * 0.10)
    return p.img()


CARD_HEAD = 16


def card(th, sel):
    """56x84, corners 12 x 18: a small framed card, its title strip on top (the bottom screen's boxes)."""
    W, Hh = 56, 84
    p = Pic(W, Hh)
    r = R[th]
    d = cut_box(W, Hh, 0, 0, W, Hh, 3)
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    p.put(OUT[th], d > 0)
    q = d - 1
    H = beam_height(th, W, Hh, 170 + th, "x") * 0.25 + np.minimum(np.minimum(np.maximum(q, 0), 2.4 - np.minimum(q, 2.4)) * 1.4, 1.5) * 2.0
    rim = (q > 0) & (q < 2)
    p.put(paint(shade(H, 0.14, 0.62 if sel else 0.50), r["metal"] if sel else r["beam"]), rim)
    body = np.array(r["body"][1], float) * (1.18 - 0.30 * np.clip((Y - CARD_HEAD) / 12, 0, 1))[..., None]
    p.put(body, q >= 2)
    head = (q >= 2) & (Y < CARD_HEAD - 1)
    strip = beam_height(th, W, Hh, 180 + th, "x") * 0.5
    p.put(paint(shade(strip, 0.10, 0.40), [tuple(int(v * 0.86) for v in c) for c in r["face"]]), head)
    p.put((0, 0, 0), head * np.clip((Y - 8) / 12, 0, 1) * 0.35)
    p.put((255, 255, 255), (head & (Y < 4)) * 0.14)
    met = r["metal"]
    p.put(met[3], (q >= 2) & (Y > CARD_HEAD - 1) & (Y < CARD_HEAD))
    p.put((0, 0, 0), ((q >= 2) & (Y > CARD_HEAD) & (Y < CARD_HEAD + 1)) * 0.6)
    ex, ey = np.minimum(X, W - X), np.minimum(Y, Hh - Y)
    p.put(met[4], (q > 0) & (q < 1.4) & (ex < 7) & (ey < 7))
    p.put(met[5], ((q > 0) & (q < 1.4) & (ex < 5) & (Y < 5)) * 0.9)
    return p.img()


def head(th):
    """72x22: the beam a page's title is carved into. Tiles sideways."""
    W, Hh = 72, 22
    p = Pic(W, Hh)
    r = R[th]
    Y = np.arange(Hh)[:, None] + 0.5
    prof = np.minimum(np.minimum(Y, 20 - Y), 2.5) * np.ones((1, W))
    H = beam_height(th, W, Hh, 190 + th, "x") * (0.7 if th != CELESTIAL else 0.35) + prof * 2.0
    p.put(paint(shade(H, 0.11, 0.40), r["face"]), 1.0)
    p.put((0, 0, 0), np.clip((Y - 6) / 16, 0, 1) * 0.30)
    p.put(r["metal"][4], (Y > 19) & (Y < 20))
    p.put(r["metal"][2], (Y > 20) & (Y < 21))
    p.put(OUT[th], Y > 21)
    p.put(r["glow"], (Y < 1) * 0.5)
    return p.img()


def rail(th):
    """8x48: the upright beam between the page and its tabs. Tiles downward."""
    W, Hh = 8, 48
    p = Pic(W, Hh)
    X = np.arange(W)[None, :] + 0.5
    H = beam_height(th, W, Hh, 200 + th, "y") * 0.6 + np.minimum(np.minimum(X, W - X), 2.5) * np.ones((Hh, 1)) * 2.0
    p.put(paint(shade(H, 0.12, 0.46), R[th]["beam"]), 1.0)
    p.put(OUT[th], (X < 1) | (X > W - 1))
    p.put(R[th]["metal"][4], ((X > 1) & (X < 2)) * 0.9)
    return p.img()


def divider(th):
    W, Hh = 64, 9
    p = Pic(W, Hh)
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    fade = np.clip(np.minimum(X, W - X) / 22, 0, 1)
    p.put(R[th]["metal"][3], (np.floor(Y) == 4) * fade)
    p.put(OUT[th], (np.floor(Y) == 5) * fade * 0.8)
    gem(p, th, W / 2, 4.5, 3.4)
    return p.img()


def switch(th, on):
    """34x18: a lever switch, brass knob left (off) or right (on)."""
    W, Hh = 34, 18
    p = Pic(W, Hh)
    d = cut_box(W, Hh, 0, 1, W, Hh - 1, 7)
    p.put(OUT[th], d > 0)
    met = R[th]["metal"] if th != CRIMSON else R[th]["beam"]
    p.put(paint(shade(np.minimum(np.maximum(np.minimum(d - 1, 3.2 - d), 0), 1) * 3, 0.16, 0.42), met), (d > 1) & (d < 2.9))
    X, Y = np.meshgrid(np.arange(W) + 0.5, np.arange(Hh) + 0.5)
    c = np.array((74, 178, 84) if on else (66, 56, 62), float)
    p.put(np.clip(c * (0.62 + 0.55 * Y / Hh)[..., None], 0, 255), d >= 2.9)
    cx = W - 9 if on else 9
    r = np.hypot(X - cx, Y - 9)
    p.put((0, 0, 0), np.clip(8.6 - np.hypot(X - cx - 0.6, Y - 10), 0, 1) * 0.6)
    p.put(OUT[th], np.clip(8.4 - r, 0, 1))
    ramp = R[th]["metal"] if on else [(40, 38, 46), (74, 72, 82), (108, 106, 118), (140, 138, 150), (170, 168, 180), (204, 202, 212), (240, 240, 246)]
    p.put(paint(0.60 - 0.055 * ((X - cx) * 0.6 + (Y - 9) * 0.95), ramp, 0.2), np.clip(7.4 - r, 0, 1))
    p.put(paint(0.50 + 0.07 * ((X - cx) * 0.6 + (Y - 9) * 0.95), ramp, 0.2), np.clip(4.0 - r, 0, 1))
    return p.img()


def knob(th):
    """16x20 slider grip."""
    W, Hh = 16, 20
    p = Pic(W, Hh)
    p.put((0, 0, 0), np.clip(cut_box(W, Hh, 1, 2, W, Hh, 5), 0, 1) * 0.5)
    p.put(OUT[th], cut_box(W, Hh, 0, 0, W - 1, Hh - 1, 5) > 0)
    d = cut_box(W, Hh, 1, 1, W - 2, Hh - 2, 4.5)
    p.put(paint(shade(np.minimum(np.maximum(d, 0), 3) * 2.2, 0.12, 0.55), R[th]["metal"]), d > 0)
    gem(p, th, 7.5, 9.5, 3.2)
    return p.img()


def emblem(th):
    """The world's sign, 32x32."""
    W = 32
    p = Pic(W, W)
    X, Y = np.meshgrid(np.arange(W) + 0.5 - 16, np.arange(W) + 0.5 - 16)
    g = GEMS[th]
    if th == HAVEN:            # crossed pickaxes over a nugget
        for s in (1, -1):
            U, V = (X * s + Y) * 0.7071, (-X * s + Y) * 0.7071       # handle runs along V... head at the top
            hd = (np.abs(U) < 1.7) & (V > -11) & (V < 13)
            head = (np.abs(np.hypot(U, V - 5) - 15.5) < 2.0 - np.abs(U) * 0.09) & (V < -4)
            p.put(OUT[th], (np.abs(U) < 2.8) & (V > -12) & (V < 14) | (np.abs(np.hypot(U, V - 5) - 15.5) < 3.2 - np.abs(U) * 0.09) & (V < -3))
            p.put(paint(0.55 - 0.14 * U * s, R[th]["beam"], 0), hd)
            st = [(52, 56, 70), (84, 90, 108), (118, 126, 146), (152, 160, 180), (186, 194, 210), (220, 226, 238), (250, 252, 255)]
            p.put(paint(0.55 - 0.10 * (V + 10.5), st, 0.2), head)
        r = np.hypot(X * 0.9, (Y - 5) * 1.05) + 0.5 * np.sin(np.arctan2(Y - 5, X) * 6)
        p.put(OUT[th], r < 7.0)
        p.put(paint(0.60 - 0.055 * X - 0.075 * (Y - 5) + 0.1 * np.sin(X * 1.7) * np.sin(Y * 1.9), g, 0.3), r < 5.9)
    elif th == CRIMSON:        # a flame
        def fl(k, oy):
            t = np.clip((Y - oy + 13 * k) / (24 * k), 0, 1)
            wd = 9.6 * k * np.sin(np.minimum(t * 1.25, 1) * math.pi * 0.62) ** 1.6 * np.sqrt(np.clip((1 - t) * 3.2, 0, 1))
            return wd - np.abs(X + 2.4 * k * np.sin(t * 5.2 + 0.6) * (1 - t))
        p.put(OUT[th], fl(1.16, 2) > 0)
        for k, oy, c in ((1.0, 2, 2), (0.80, 4, 3), (0.60, 6.5, 4), (0.38, 9, 6)):
            p.put(R[th]["metal"][c], fl(k, oy) > 0)
    elif th == FROST:          # a snowflake
        m = np.zeros((W, W), bool)
        for a in range(6):
            t = a * math.pi / 3 + math.pi / 6
            U, V = X * math.cos(t) + Y * math.sin(t), -X * math.sin(t) + Y * math.cos(t)
            m |= (U > 0) & (U < 14) & (np.abs(V) < 1.15)
            for q, l in ((6, 4.5), (10, 3.2)):
                e = U - q
                m |= (e > 0) & (e < l) & (np.abs(np.abs(V) - e * 0.9) < 1.0)
        m |= np.hypot(X, Y) < 3.4
        p.outline(OUT[th], m)
        p.put(paint(0.80 - 0.018 * (X + Y * 1.4), g, 0.2), m)
        p.put(g[3], np.hypot(X, Y) < 1.8)
    elif th == FUNGAL:         # a glowing mushroom
        cap = (X / 13.5) ** 2 + ((Y + 0.5) / 11.5) ** 2
        p.put(OUT[th], (cap < 1.18) & (Y < 3.2) | (np.abs(X) < 5.2) & (Y > 0) & (Y < 14))
        p.put(paint(0.62 - 0.08 * X, [(96, 88, 66), (126, 116, 88), (156, 146, 112), (186, 176, 140), (212, 204, 168), (234, 228, 198), (250, 248, 228)], 0.2), (np.abs(X) < 4.2) & (Y > 0) & (Y < 13))
        p.put((70, 62, 46), (np.abs(X) < 4.2) & (Y > 2) & (Y < 4))
        p.put(paint(0.66 - 0.030 * X - 0.045 * (Y + 3), g, 0.3), (cap < 1) & (Y < 2.2))
        for sx, sy, r in ((-5, -4, 2.2), (3, -7, 1.7), (6.5, -1.5, 1.9), (-0.5, -1, 1.3), (-9.5, 0, 1.2)):
            p.put(g[6], np.hypot(X - sx, Y - sy) < r)
    else:                      # a star with a halo
        a, b = np.abs(X), np.abs(Y)
        r = np.hypot(X, Y)
        p.put(R[th]["metal"][3], (np.abs(r - 9.5) < 0.8) * 1.0)
        s1 = 14.5 - (a + b + 3.2 * np.minimum(a, b))
        u, v = np.abs(X + Y) * 0.7071, np.abs(X - Y) * 0.7071
        s2 = 9.0 - (u + v + 2.6 * np.minimum(u, v))
        s = np.maximum(s1, s2)
        p.put(OUT[th], s > -2.2)
        lit = ((X > 0) ^ (Y > 0)) ^ (a > b)
        p.put(paint(np.where(lit, 0.92, 0.62), R[th]["metal"], 0), s > 0)
    return p.img()


def shelf(th):
    """48x12: a trophy shelf's front edge, 48 px that repeat: a lit top board and its shadow."""
    W, Hh = 48, 12
    p = Pic(W, Hh)
    Y = np.arange(Hh)[:, None] * np.ones((1, W))
    top = paint(shade(beam_height(th, W, Hh, 90 + th, "x") * (0.6 if th != CELESTIAL else 0.3), 0.10, 0.70), R[th]["beam"])
    face = paint(shade(beam_height(th, W, Hh, 95 + th, "x") * (0.6 if th != CELESTIAL else 0.3), 0.10, 0.38), R[th]["beam"])
    p.put(top, Y < 3)
    p.put(face, (Y >= 3) & (Y < 7))
    p.put(R[th]["metal"][4], Y == 3)
    p.put(OUT[th], Y == 7)
    p.put((0, 0, 0), np.where(Y > 7, 0.5 - (Y - 8) * 0.13, 0))
    return p.img()


def theme_sheet(th):
    b = Pic(96, 96)
    b.put(body_tile(th), 1.0)
    f = frame(th)
    P = [("BODY", b.img())]
    cuts = [0, C, C + E, F]
    names = ["TL", "T", "TR", "L", None, "R", "BL", "B", "BR"]
    for i, n in enumerate(names):
        if n:
            y, x = divmod(i, 3)
            P.append(("FR_" + n, f[cuts[y]:cuts[y + 1], cuts[x]:cuts[x + 1]]))
    P += [("BTN", button(th, 0)), ("BTN_ON", button(th, 1)), ("BTN_DOWN", button(th, 2)), ("BTN_OFF", button(th, 3)),
          ("ROW", row(th, 0)), ("ROW_ON", row(th, 1)), ("WELL", well(th)), ("SOCKET", socket(th)), ("SIGN", sign(th)),
          ("TAB", tab(th, 0)), ("TAB_ON", tab(th, 1)), ("GEM", pointer(th)), ("BAR", bar(th)), ("FILL", fill(th)),
          ("DIVIDER", divider(th)), ("SW_OFF", switch(th, 0)), ("SW_ON", switch(th, 1)), ("KNOB", knob(th)), ("EMBLEM", emblem(th)),
          ("SHELF", shelf(th)),
          ("PLATE", plate(th)), ("CARD", card(th, 0)), ("CARD_ON", card(th, 1)), ("HEAD", head(th)), ("RAIL", rail(th))]
    return P


# ---------------------------------------------------------------- the shared sheet
TITLE_SIZES = [(20, 2, "".join(chr(c) for c in range(32, 127))),           # em size, how deep the letters are cast, letters
               (34, 3, " !'&-.,:?0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ")]


def title_glyph(font, ch, px, dep):
    """One letter of the game font cast in metal: lit face, thick side below it, dark edge.
    Painted in greys (ui.c tints it with the world's metal)."""
    adv = font.getlength(ch)
    w, h = int(adv) + 8 + dep, int(px * 1.36) + dep + 4
    ss = 1
    im = Image.new("L", (w, h))
    ImageDraw.Draw(im).text((4, round(px * 0.98) + 2), ch, font=font, fill=255, anchor="ls")
    m = np.asarray(im, float) / 255
    p = Pic(w, h)

    def sh(a, dx, dy):
        q = np.zeros_like(a)
        q[max(0, dy):h + min(0, dy), max(0, dx):w + min(0, dx)] = a[max(0, -dy):h + min(0, -dy), max(0, -dx):w + min(0, -dx)]
        return q
    solid = m.copy()
    for k in range(1, dep + 1):
        solid = np.maximum(solid, sh(m, 0, k))
    edge = solid.copy()
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            edge = np.maximum(edge, sh(solid, dx, dy) * (1.0 if dx == 0 or dy == 0 else 0.7))
    p.put((0, 0, 0), sh(edge, 0, 2) * 0.45)
    p.put((26, 18, 20), edge)
    p.put((124, 112, 110), solid)                                   # the side
    Y = np.arange(h)[:, None] * np.ones((1, w))
    top, base = px * 0.98 + 2 - px * 0.72, px * 0.98 + 2
    t = np.clip((Y - top) / (base - top), 0, 1)
    lv = np.where(t < 0.5, 255 - 24 * t, 236 - 40 * (t - 0.5) * 2)
    p.put(np.repeat(lv[..., None], 3, 2), m)
    hi = np.clip(m - sh(m, 0, 1), 0, 1)                             # the upper edge catches the light
    p.put((255, 255, 255), hi * 0.9)
    lo = np.clip(m - sh(m, 0, -1), 0, 1)
    p.put((150, 140, 138), lo * 0.55)
    img = p.img()
    ys, xs = np.where(img[..., 3] > 3)
    if len(ys) == 0:
        return None, 0, 0, adv
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    return img[y0:y1, x0:x1], x0 - 4, y0, adv


def cap(label, rgb, w=15, dark=False):
    """A console button: A B X Y in their own colors, L R START and the pads as grey keys."""
    h = 15
    p = Pic(w, h)
    c = 6 if w == 15 else 4
    p.put((18, 14, 20), cut_box(w, h, 0, 0, w, h, c) > 0)
    d = cut_box(w, h, 1, 1, w - 1, h - 1, c - 0.5)
    Y = np.arange(h)[:, None] * np.ones((1, w))
    base = np.array(rgb, float) * (1.14 - 0.035 * Y)[..., None]
    p.put(np.clip(base, 0, 255), d > 0)
    p.put(np.array(rgb, float) * 0.52, (d > 0) & (Y > h - 4))
    p.put((255, 255, 255), ((d > 0) & (d < 1) & (Y < 5)) * 0.5)
    if label:
        f = ImageFont.truetype(os.path.join(HERE, "fonts", "Nunito.ttf"), 11, layout_engine=ImageFont.Layout.RAQM)
        f.set_variation_by_axes([950])
        im = Image.new("L", (w, h))
        ImageDraw.Draw(im).text((w / 2, 11), label, font=f, fill=255, anchor="ms")
        m = np.asarray(im, float) / 255
        p.put((30, 24, 34) if dark else (255, 255, 255), m)
    return p


def pad_cap(kind):
    p = Pic(15, 15)
    X, Y = np.meshgrid(np.arange(15) + 0.5 - 7.5, np.arange(15) + 0.5 - 7.5)
    if kind in ("DPAD", "UD", "LR", "UP", "DOWN", "LEFT", "RIGHT"):
        m = ((np.abs(X) < 2.6) & (np.abs(Y) < 6.6)) | ((np.abs(Y) < 2.6) & (np.abs(X) < 6.6))
        p.outline((18, 14, 20), m)
        p.put((206, 208, 220), m)
        p.put((150, 152, 168), m & (Y > 1.2) & ((np.abs(X) >= 2.6) | (Y > 5)))
        hot = {"DPAD": np.zeros_like(m), "UD": (np.abs(X) < 2.6) & (np.abs(Y) > 2.6), "LR": (np.abs(Y) < 2.6) & (np.abs(X) > 2.6),
               "UP": (np.abs(X) < 2.6) & (Y < -2.6), "DOWN": (np.abs(X) < 2.6) & (Y > 2.6), "LEFT": (np.abs(Y) < 2.6) & (X < -2.6), "RIGHT": (np.abs(Y) < 2.6) & (X > 2.6)}[kind]
        p.put((255, 206, 84), m & hot)
        p.put((90, 90, 108), np.hypot(X, Y) < 1.5)
    elif kind == "STICK":
        p.put((18, 14, 20), np.hypot(X, Y) < 7.4)
        p.put((120, 122, 140), np.hypot(X, Y) < 6.4)
        p.put((206, 208, 220), np.hypot(X, Y) < 4.6)
        p.put((150, 152, 168), np.hypot(X - 0.4, Y - 0.6) < 2.8)
    else:                                                          # TOUCH: a stylus on glass
        p.put((18, 14, 20), cut_box(15, 15, 0, 3, 13, 15, 2) > 0)
        p.put((90, 150, 200), cut_box(15, 15, 1, 4, 12, 14, 1.5) > 0)
        p.put((150, 206, 240), (cut_box(15, 15, 1, 4, 12, 14, 1.5) > 0) & (Y < -1))
        t = np.abs(X - 0.0 + (Y - 1.5)) * 0.7071
        s = (X - Y) * 0.7071
        p.put((18, 14, 20), (t < 2.1) & (s > -2.4) & (s < 9))
        p.put((248, 246, 240), (t < 1.2) & (s > -1.4) & (s < 8))
    return p


def glow_img(n=64):
    X, Y = np.meshgrid(np.arange(n) + 0.5 - n / 2, np.arange(n) + 0.5 - n / 2)
    r = np.hypot(X, Y) / (n / 2)
    p = Pic(n, n)
    p.put((255, 255, 255), np.clip(1 - r, 0, 1) ** 2)
    return p.img()


def paper():
    """64x64, corners 16: an old map sheet, worn at the edges."""
    n = 64
    p = Pic(n, n)
    rng = np.random.default_rng(12)
    X, Y = np.meshgrid(np.arange(n) + 0.5, np.arange(n) + 0.5)
    d = np.minimum(np.minimum(X, n - X), np.minimum(Y, n - Y)) - 2
    side = np.minimum(X, n - X) < np.minimum(Y, n - Y)
    e = np.round(np.repeat(rng.random(n // 2), 2) * 1.6)                # nibbled edge, the same on every side so it tiles
    e[:16] = e[16:32]; e[48:] = e[16:32]
    d = d - np.where(side, e[:, None], e[None, :])
    p.put((0, 0, 0), np.clip(np.roll(d, 2, 0) + 1.5, 0, 1) * 0.45)
    p.put((92, 60, 34), d > -1)
    f = noise(n, n, 32, 32, 3) * 0.5 + noise(n, n, 8, 8, 4) * 0.3 + noise(n, n, 3, 3, 5) * 0.2
    base = np.array((244, 228, 192), float) - (f[..., None] - 0.5) * np.array((22, 26, 34))
    burn = np.clip(1 - np.maximum(d, 0) / 9, 0, 1)[..., None] ** 2
    p.put(base * (1 - burn * 0.55) + np.array((176, 128, 74)) * burn * 0.55, d > 0)
    p.put((255, 246, 220), ((d > 0) & (d < 1) & (Y < n / 2)) * 0.6)
    return p.img()


def medal(won):
    """30x34: a medal on its ribbon, room for a 16x16 icon at (7, 11). Gold when it's won, bare iron before."""
    W, Hh = 30, 34
    p = Pic(W, Hh)
    X, Y = np.meshgrid(np.arange(W) + 0.5 - 15, np.arange(Hh) + 0.5)
    ramp = R[HAVEN]["metal"] if won else [(20, 18, 24), (38, 36, 44), (56, 54, 64), (74, 72, 84), (94, 92, 104), (116, 114, 126), (146, 144, 156)]
    red = [(110, 22, 34), (176, 40, 50), (224, 70, 70)] if won else [(34, 30, 38), (48, 44, 54), (62, 58, 68)]
    rib = (np.abs(X) < 7.5) & (Y < 12)                              # the ribbon: two folds with a pale stripe
    p.put((18, 12, 18), (np.abs(X) < 8.6) & (Y < 12))
    p.put(red[1], rib)
    p.put(red[2], rib & (X < -2.5))
    p.put(red[0], rib & (np.abs(np.abs(X) - 7) < 0.6))
    p.put((250, 236, 200) if won else (84, 80, 92), rib & (np.abs(X) < 1.6))
    r = np.hypot(X, Y - 19)
    rim = r + 0.45 * np.cos(np.arctan2(Y - 19, X) * 16)             # a milled edge
    p.put((0, 0, 0), np.clip(14.6 - np.hypot(X - 0.6, Y - 20.2), 0, 1) * 0.5)
    p.put((26, 16, 14), np.clip(14.3 - r, 0, 1))
    p.put(paint(0.60 - 0.026 * (X * 0.7 + (Y - 19) * 1.1), ramp, 0.25), np.clip(13.4 - rim, 0, 1))
    p.put(ramp[1], np.clip(11.2 - r, 0, 1))
    lv = 0.30 + 0.030 * (X * 0.6 + (Y - 19))                        # the dished middle, dark so icons read on it
    face = [(30, 22, 52), (40, 30, 70), (52, 42, 92), (68, 58, 116), (92, 84, 146)] if won else [(18, 17, 22), (24, 23, 29), (30, 29, 36), (38, 36, 44), (48, 46, 54)]
    p.put(paint(lv, face, 0.3), np.clip(10.3 - r, 0, 1))
    if won:
        p.put((255, 252, 230), ((np.abs(r - 12.2) < 0.7) & (np.abs(np.arctan2(Y - 19, X) + 2.3) < 0.34)) * 0.9)
    return p.img()


def shared_sheet():
    from ui_icons import ICONS, COL
    P, glyphs = [], []
    path = os.path.join(HERE, "fonts", "Nunito.ttf")
    for px, dep, chars in TITLE_SIZES:
        f = ImageFont.truetype(path, px, layout_engine=ImageFont.Layout.RAQM)
        f.set_variation_by_axes([900])
        row = []
        for ch in (chr(c) for c in range(32, 127)):
            use = ch if ch in chars else (ch.upper() if ch.upper() in chars else " ")
            if use != ch:
                row.append(("same", use))
                continue
            img, xo, yo, adv = title_glyph(f, ch, px, dep)
            name = None
            if img is not None:
                name = "G%d_%d" % (px, ord(ch))
                P.append((name, img))
            row.append((name, xo, yo, max(1, round(adv + 0.5))))
        glyphs.append(row)
    for name, rows in ICONS.items():
        p = Pic(16, 16)
        m = np.zeros((16, 16))
        for y, r in enumerate(rows):
            for x, ch in enumerate(r):
                if ch != ".":
                    m[y + 1, x + 1] = 1
                    p.c[y + 1, x + 1] = COL[ch]
                    p.a[y + 1, x + 1] = 1
        p.outline((24, 16, 20), m)
        P.append(("IC_" + name, p.img()))
    for name, rgb in (("A", (214, 62, 66)), ("B", (232, 176, 44)), ("X", (62, 118, 214)), ("Y", (54, 160, 82))):
        P.append(("KEY_" + name, cap(name, rgb).img()))
    P.append(("KEY_L", cap("L", (196, 198, 212), 16, True).img()))
    P.append(("KEY_R", cap("R", (196, 198, 212), 16, True).img()))
    P.append(("KEY_ZL", cap("ZL", (196, 198, 212), 20, True).img()))
    P.append(("KEY_ZR", cap("ZR", (196, 198, 212), 20, True).img()))
    P.append(("KEY_START", cap("START", (196, 198, 212), 40, True).img()))
    P.append(("KEY_SELECT", cap("SELECT", (196, 198, 212), 46, True).img()))
    for k in ("DPAD", "UD", "LR", "UP", "DOWN", "LEFT", "RIGHT", "STICK", "TOUCH"):
        P.append(("KEY_" + k, pad_cap(k).img()))
    P.append(("GLOW", glow_img()))
    P.append(("PAPER", paper()))
    P.append(("MEDAL", medal(True)))
    P.append(("MEDAL_OFF", medal(False)))
    return P, glyphs


# ---------------------------------------------------------------- packing and output
def pack(P, W, H):
    order = sorted(range(len(P)), key=lambda i: (-P[i][1].shape[0], -P[i][1].shape[1]))
    sheet = np.zeros((H, W, 4), np.uint8)
    pos = [None] * len(P)
    free = [(0, 0, W, H)]                                          # guillotine: tallest first into the tightest gap
    for i in order:
        h, w = P[i][1].shape[:2]
        best = None
        for q, (fx, fy, fw, fh) in enumerate(free):
            if w <= fw and h <= fh:
                s = min(fw - w, fh - h)
                if best is None or s < best[0]:
                    best = (s, q)
        if best is None:
            raise SystemExit("sheet full at " + P[i][0])
        fx, fy, fw, fh = free.pop(best[1])
        pos[i] = (fx, fy, w, h)
        sheet[fy:fy + h, fx:fx + w] = P[i][1]
        if fw - w < fh - h:
            free += [(fx + w, fy, fw - w, h), (fx, fy + h, fw, fh - h)]
        else:
            free += [(fx + w, fy, fw - w, fh), (fx, fy + h, w, fh - h)]
        free = [f for f in free if f[2] > 0 and f[3] > 0]
    return sheet, pos


def palettize(sheet, n=256):
    """256 colors with transparency (weighted k-means, seeded from the most used colors)."""
    px = sheet.reshape(-1, 4).astype(float)
    px[px[:, 3] == 0] = 0
    u, inv, cnt = np.unique(px, axis=0, return_inverse=True, return_counts=True)
    inv = inv.ravel()
    if len(u) <= n:
        pal = np.zeros((n, 4)); pal[:len(u)] = u
        return pal.astype(np.uint8), inv.astype(np.uint8)
    q = u.copy(); q[:, :3] *= u[:, 3:4] / 255.0                    # compare the way it will look
    wt = cnt.astype(float) ** 0.6
    idx = [int(np.argmin(u[:, 3]))]
    d = ((q - q[idx[0]]) ** 2).sum(1)
    for _ in range(n - 1):
        k = int(np.argmax(d * wt)); idx.append(k)
        d = np.minimum(d, ((q - q[k]) ** 2).sum(1))
    cen = q[idx].copy()
    for _ in range(12):
        lab = np.argmin((q ** 2).sum(1)[:, None] - 2 * q @ cen.T + (cen ** 2).sum(1)[None], 1)
        s = np.bincount(lab, wt, n)
        for c in range(4):
            v = np.bincount(lab, wt * q[:, c], n)
            cen[:, c] = np.where(s > 0, v / np.maximum(s, 1e-9), cen[:, c])
    cen[0] = 0
    lab = np.argmin((q ** 2).sum(1)[:, None] - 2 * q @ cen.T + (cen ** 2).sum(1)[None], 1)
    lab[u[:, 3] == 0] = 0
    pal = cen.copy(); pal[:, :3] = cen[:, :3] * 255.0 / np.maximum(cen[:, 3:4], 1)
    return np.clip(np.round(pal), 0, 255).astype(np.uint8), lab[inv].astype(np.uint8)


def rle(b):
    """n < 128: n + 1 bytes follow as they are. n >= 128: the next byte, n - 125 times."""
    out, i, lit = bytearray(), 0, bytearray()

    def flush():
        while lit:
            k = lit[:128]
            out.append(len(k) - 1); out.extend(k); del lit[:128]
    while i < len(b):
        j = i
        while j < len(b) and b[j] == b[i] and j - i < 130:
            j += 1
        if j - i >= 3:
            flush(); out.append(j - i + 125); out.append(b[i]); i = j
        else:
            lit.append(b[i]); i += 1
    flush()
    return bytes(out)


def emit_bytes(f, name, b):
    f.write("static const unsigned char %s[%d] = {\n" % (name, len(b)))
    for i in range(0, len(b), 40):
        f.write(",".join(map(str, b[i:i + 40])) + ",\n")
    f.write("};\n")


def main():
    out_c, out_h = sys.argv[1], sys.argv[2]
    sheets = []
    for th in range(5):
        P = theme_sheet(th)
        img, pos = pack(P, 256, 256)
        sheets.append((P, img, pos))
    names = [n for n, _ in sheets[0][0]]
    SP, glyphs = shared_sheet()
    simg, spos = pack(SP, 512, 256)
    snames = [n for n, _ in SP]
    plain = [n for n in snames if not n.startswith(("G20_", "G34_"))]
    with open(out_h, "w") as f:
        f.write("// Miner's Haven - baked menu art (generated by tools/make_ui.py, drawn by ui.c).\n#ifndef UI_DATA_H\n#define UI_DATA_H\n\n"
                "#define UI_THEME_W 256\n#define UI_THEME_H 256\n#define UI_SHARED_W 512\n#define UI_SHARED_H 256\n\n"
                "typedef struct { unsigned short x, y, w, h; } UiRect;\n"
                "typedef struct { unsigned short x, y; unsigned char w, h; signed char xoff, yoff; unsigned char adv; } UiGlyph;\n\n")
        f.write("// Pieces of a world's sheet (the same places in all five)\nenum {\n")
        for n in names:
            f.write("    UIP_%s,\n" % n)
        f.write("    NUM_UIP\n};\n// Pieces of the shared sheet: icons, console buttons, soft light\nenum {\n    UI_IC_NONE = -1,\n")
        for i, n in enumerate(plain):
            f.write("    UI_%s,\n" % n)
        f.write("    NUM_UIS\n};\n\n#define UI_TITLE_SIZES %d\n" % len(TITLE_SIZES))
        f.write("extern const UiRect UI_PIECE[NUM_UIP], UI_SHARED[NUM_UIS];\n"
                "extern const UiGlyph UI_TITLE[UI_TITLE_SIZES][95];\n"
                "typedef struct { const unsigned char* pal; const unsigned char* pix; int len; } UiSheet;   // 256 RGBA colors, run-length packed\n"
                "extern const UiSheet UI_SHEET[6];                // the five worlds, then the shared sheet\n\n#endif\n")
    with open(out_c, "w") as f:
        f.write("// Generated by tools/make_ui.py. Don't edit.\n#include \"ui_data.h\"\n")
        same = all([s[2] == sheets[0][2] for s in sheets])
        assert same, "the worlds' sheets must share one layout"
        f.write("const UiRect UI_PIECE[NUM_UIP] = {\n" + "".join("    { %d, %d, %d, %d },\n" % q for q in sheets[0][2]) + "};\n")
        at = dict(zip(snames, spos))
        f.write("const UiRect UI_SHARED[NUM_UIS] = {\n" + "".join("    { %d, %d, %d, %d },\n" % at[n] for n in plain) + "};\n")
        f.write("const UiGlyph UI_TITLE[UI_TITLE_SIZES][95] = {\n")
        for row in glyphs:
            f.write("  {\n")
            for g in row:
                if g[0] == "same":
                    g = row[ord(g[1]) - 32]
                x, y, w, h = at[g[0]] if g[0] else (0, 0, 0, 0)
                f.write("    { %d, %d, %d, %d, %d, %d, %d },\n" % (x, y, w, h, g[1], g[2], g[3]))
            f.write("  },\n")
        f.write("};\n")
        total = 0
        prev = []
        for k, img in enumerate([s[1] for s in sheets] + [simg]):
            pal, ix = palettize(img)
            b = rle(ix.tobytes())
            total += len(b)
            emit_bytes(f, "PAL%d" % k, pal.tobytes())
            emit_bytes(f, "PIX%d" % k, b)
            prev.append(pal[ix].reshape(img.shape))
        f.write("const UiSheet UI_SHEET[6] = { " + ", ".join("{ PAL%d, PIX%d, sizeof PIX%d }" % (k, k, k) for k in range(6)) + " };\n")
    print("packed", total, "bytes")
    if len(sys.argv) > 3:
        W = Image.new("RGBA", (256 * 5, 512), (90, 100, 120, 255))
        for k in range(5):
            W.alpha_composite(Image.fromarray(prev[k], "RGBA"), (256 * k, 0))
        W.alpha_composite(Image.fromarray(prev[5], "RGBA"), (0, 256))
        W.convert("RGB").save(sys.argv[3])


if __name__ == "__main__":
    main()
