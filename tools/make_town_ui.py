#!/usr/bin/env python3
# Miner's Haven - paints the town menus' pictures into source/townart_data.c (run on a PC with gcc).
#
#   python3 tools/make_town_ui.py source/townart_data.c source/townart_data.h [preview.png]
#
# The menu kit (make_ui.py) has the frames, buttons and rows; this has what is special to the
# Marketplace, the Alchemist, the Shop's forge, the traveling merchant and Willow's Pet Corner:
# one 512x256 sheet of stall awnings, the scales, coins, the cauldron and the scenes behind them,
# and one 512x256 sheet per world for the Pet Corner: that world's pen and its three pets, which
# are pictures of the real 3D models (tools/pet_portraits.c renders them).
import math
import os
import subprocess
import sys
import tempfile
import numpy as np
from PIL import Image
from make_ui import (R, OUT, SNOW, THEMES, HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL, Pic, noise, shade, paint, poly, disc,
                     grain, veins, pack, palettize, rle, emit_bytes)

HERE = os.path.dirname(os.path.abspath(__file__))
WOOD, IRON, BRASS = R[HAVEN]["beam"], R[CRIMSON]["beam"], R[HAVEN]["metal"]
STONE = [(20, 19, 24), (36, 35, 42), (54, 53, 61), (74, 73, 80), (98, 96, 101), (128, 125, 127), (168, 164, 160)]
GOLD = [(92, 48, 14), (150, 92, 22), (206, 146, 38), (244, 194, 62), (255, 224, 110), (255, 246, 190)]
MARBLE = [(70, 66, 112), (108, 104, 156), (148, 144, 194), (188, 184, 224), (222, 220, 244), (248, 247, 255)]
LEAF = [(18, 44, 30), (30, 70, 38), (50, 100, 46), (78, 136, 56), (116, 172, 72), (166, 208, 102)]
DARK = (18, 11, 12)


# ---------------------------------------------------------------- painting
def grid(p):
    return np.meshgrid(np.arange(p.w) + 0.5, np.arange(p.h) + 0.5)


def over(p, q, x=0, y=0):
    """Lay picture q on p with its top left at x, y."""
    x0, y0, x1, y1 = max(0, x), max(0, y), min(p.w, x + q.w), min(p.h, y + q.h)
    if x1 <= x0 or y1 <= y0:
        return
    t = Pic(p.w, p.h)
    t.c[y0:y1, x0:x1] = q.c[y0 - y:y1 - y, x0 - x:x1 - x]
    t.a[y0:y1, x0:x1] = q.a[y0 - y:y1 - y, x0 - x:x1 - x]
    p.put(t.c, t.a)


def thing(p, draw, edge=DARK):
    """Paint something on its own layer, give it a dark edge, then lay it on p."""
    q = Pic(p.w, p.h)
    draw(q)
    if edge is not None:
        q.outline(edge, q.a)
    over(p, q)


def ball(p, cx, cy, rx, ry, ramp, amb=0.42, k=0.62, top=None):
    X, Y = grid(p)
    u, v = (X - cx) / rx, (Y - cy) / ry
    r2 = u * u + v * v
    n = np.sqrt(np.clip(1 - r2, 0, 1))
    m = r2 <= 1
    if top is not None:
        m &= Y >= top
    p.put(paint(amb + k * (-0.45 * u - 0.6 * v + 0.35 * n - 0.15), ramp, 0.3), m)


def box(p, x0, y0, x1, y1, ramp, tex=None, amb=0.5, bevel=2.0, cut=0, k=0.12):
    X, Y = grid(p)
    d = np.minimum(np.minimum(X - x0, x1 - X), np.minimum(Y - y0, y1 - Y))
    if cut:
        d = np.minimum(d, (np.minimum(X - x0, x1 - X) + np.minimum(Y - y0, y1 - Y) - cut) * 0.7071)
    H = np.minimum(np.maximum(d, 0), bevel) * 2.0
    if tex is not None:
        H = H + tex[:p.h, :p.w]
    p.put(paint(shade(H, k, amb), ramp), d >= 0)


def tube(p, x0, y0, x1, y1, ramp, across="x", amb=0.45):
    X, Y = grid(p)
    u = ((X - x0) / (x1 - x0) if across == "x" else (Y - y0) / (y1 - y0)) * 2 - 1
    S = amb + 0.42 * (-0.55 * u + 0.8 * np.sqrt(np.clip(1 - u * u, 0, 1)) - 0.35)
    p.put(paint(S, ramp, 0.3), (X >= x0) & (X < x1) & (Y >= y0) & (Y < y1))


def shape(p, pts, ramp, S=0.5, dither=0.35):
    S = np.broadcast_to(np.asarray(S, float), (p.h, p.w))
    p.put(paint(S, ramp, dither), poly(p.w, p.h, pts) > 0.5)


def line(p, x0, y0, x1, y1, rgb, w=1.0, a=1.0):
    X, Y = grid(p)
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / max(1e-6, dx * dx + dy * dy), 0, 1)
    p.put(rgb, (np.hypot(X - x0 - t * dx, Y - y0 - t * dy) <= w / 2 + 0.2) * a)


def glow(p, cx, cy, rx, ry, rgb, a):
    X, Y = grid(p)
    d = np.clip(1 - np.hypot((X - cx) / rx, (Y - cy) / ry), 0, 1)
    k = d * d * a
    p.c = np.clip(p.c + np.array(rgb, float) * k[..., None], 0, 255)


def sky(p, stops, dither=5):
    ys = np.linspace(0, len(stops) - 1, p.h)
    c = np.array([[np.interp(y, range(len(stops)), [s[i] for s in stops]) for i in range(3)] for y in ys])[:, None, :]
    B = np.tile(np.array([[0, 2], [3, 1]]) / 4.0 - 0.4, (p.h // 2 + 1, p.w // 2 + 1))[:p.h, :p.w]
    c = np.round((c + B[..., None] * dither * 2) / dither) * dither
    p.put(np.broadcast_to(c, p.c.shape), 1.0)


def ridge(w, base, amp, seed, step=22, rough=0.0):
    n = noise(w, 1, step, 1, seed)[0] * 0.75 + noise(w, 1, max(3, step // 3), 1, seed + 1)[0] * 0.25
    y = base - n * amp
    if rough:
        y -= np.random.default_rng(seed).random(w) * rough
    return y


def land(p, y, ramp, S):
    _, Y = grid(p)
    p.put(paint(np.broadcast_to(S, (p.h, p.w)), ramp), Y >= y[None, :])
    return (Y >= y[None, :])


def bricks(w, h, bw, bh, seed):
    """Height map of a rough stone wall."""
    X, Y = np.meshgrid(np.arange(w), np.arange(h))
    row = Y // bh
    x = X + (row % 2) * (bw // 2)
    dx, dy = np.minimum(x % bw, bw - 1 - x % bw), np.minimum(Y % bh, bh - 1 - Y % bh)
    d = np.minimum(dx, dy)
    tone = np.random.default_rng(seed).random((h // bh + 2, w // bw + 3))[row, x // bw]
    return np.minimum(d, 2) * 1.6 + noise(w, h, 3, 3, seed + 1) * 1.6, tone


def vignette(p, a=0.5):
    X, Y = grid(p)
    d = np.minimum(np.minimum(X, p.w - X), np.minimum(Y, p.h - Y))
    p.put((0, 0, 0), np.clip(1 - d / 11, 0, 1) ** 2 * a)


# ---------------------------------------------------------------- small pieces
def awning(a, b, trim):
    """32x26, repeats sideways: a striped market awning with a scalloped edge, lit from above."""
    p = Pic(32, 26)
    X, Y = grid(p)
    u = (X % 16) - 8
    foot = 19 + np.sqrt(np.clip(64 - u * u, 0, 64)) * 0.62
    m = Y < foot
    fold = 0.10 * np.cos(u / 8 * math.pi * 0.5) - 0.05
    lit = np.where(Y < 17, 0.66 + 0.022 * (Y - 8), 0.80 + fold * 1.4)
    lit = np.where((Y >= 17) & (Y < 18), 0.50, lit)
    lit -= 0.10 * (np.abs(u) > 7)
    lit += (noise(32, 26, 4, 2, 9) - 0.5) * 0.10
    for k, col in ((0, a), (1, b)):
        p.put(np.array(col, float)[None, None] * np.clip(lit, 0, 1.1)[..., None], m & ((X // 16) == k))
    p.put(trim, m & (Y > foot - 2.2) & (Y >= 18))
    p.put(DARK, m & (Y > foot - 1) & (Y >= 18))
    p.put((0, 0, 0), np.clip(1 - Y / 7, 0, 1) * 0.55 * m)
    return p.img()


def pan():
    """46x40: a brass scale pan on its chains, hung from the top middle."""
    p = Pic(46, 40)

    def draw(q):
        for x in (4, 42):
            n = 26
            for i in range(n):
                t = i / (n - 1)
                cx, cy = 23 + (x - 23) * t, 2 + 27 * t
                q.put(BRASS[5 if i % 3 == 0 else 3 if i % 3 == 1 else 2], disc(46, 40, cx, cy, 0.75) > 0.4)
        line(q, 23, 2, 23, 27, BRASS[2], 0.8)
        ball(q, 23, 29, 20, 9, BRASS, 0.45, 0.6, top=29)
        X, Y = grid(q)
        q.put(paint(0.75 - (X - 3) / 60, BRASS, 0), (X >= 3) & (X < 43) & (Y >= 28) & (Y < 30))
        ball(q, 23, 2.5, 2.4, 2.4, BRASS)
    thing(p, draw)
    return p.img()


def coins(stacks):
    """36x30: gold coins, stacks = (x, y foot, coins high)."""
    p = Pic(36, 30)
    for x, y, n in stacks:
        def draw(q):
            for i in range(n):
                cy = y - i * 2.4
                X, Y = grid(q)
                m = ((X - x) / 5.6) ** 2 + ((Y - cy) / 2.6) ** 2 <= 1
                q.put(GOLD[1], np.roll(m, 1, 0))
                q.put(paint(0.62 - (X - x) * 0.045, GOLD, 0.2), m)
                q.put(GOLD[2], (((X - x) / 3.4) ** 2 + ((Y - cy) / 1.4) ** 2 <= 1))
            q.put(GOLD[5], (np.abs(grid(q)[0] - x + 2) < 1.2) & (np.abs(grid(q)[1] - (y - (n - 1) * 2.4) + 0.8) < 0.7))
        thing(p, draw, (70, 34, 10))
    return p.img()


def flame(k):
    """34x30, white: ui tints it. Four frames."""
    w, h = 34, 30
    p = Pic(w, h)
    X, Y = grid(p)
    t = k / 4 * 2 * math.pi
    up = 1 - Y / h
    wob = np.sin(up * 6 - t) * 2.6 * up + np.sin(up * 11 + t * 2) * 1.2 * up
    f = np.zeros((h, w))
    for cx, wd, ht, ph in ((17, 9.5, 0.96, 0), (8.5, 5.5, 0.60, 1.7), (25.5, 5.5, 0.66, 3.4)):
        top = ht * (0.90 + 0.10 * math.sin(t + ph))
        f = np.maximum(f, 1 - np.abs(X - cx - wob) / np.maximum(0.1, wd * np.clip(1 - up / top, 0, 1) ** 0.72))
    f = np.clip(f, 0, 1)
    a = np.where(f > 0.03, np.round((0.55 + 0.45 * np.clip(f * 2, 0, 1)) * 5) / 5, 0)
    p.put((255, 255, 255), a)
    return p.img()


def liquid():
    """58x13, white: the brew's surface, tinted by the menu."""
    p = Pic(58, 13)
    X, Y = grid(p)
    r = np.hypot((X - 29) / 28, (Y - 6.5) / 5.8)
    sw = np.sin(np.arctan2((Y - 6.5) * 4.6, X - 29) * 2 + r * 9)
    v = 0.66 + 0.16 * sw - 0.20 * (r > 0.86) + 0.24 * ((r > 0.40) & (r < 0.52) & (sw > 0.3))
    p.put(np.round(np.clip(v, 0, 1) * 7)[..., None] / 7 * np.array((255, 255, 255.0)), r <= 1)
    return p.img()


# ---------------------------------------------------------------- the scenes
def lantern(p, x, y, warm=(255, 190, 90)):
    line(p, x, 0, x, y, IRON[4], 0.9)

    def draw(q):
        box(q, x - 4, y, x + 5, y + 2, IRON, amb=0.6)
        q.put(warm, (np.abs(grid(q)[0] - x - 0.5) < 3.2) & (grid(q)[1] > y + 2) & (grid(q)[1] < y + 10))
        q.put((255, 244, 200), (np.abs(grid(q)[0] - x - 0.5) < 1.4) & (grid(q)[1] > y + 4) & (grid(q)[1] < y + 9))
        line(q, x - 2.5, y + 2, x - 2.5, y + 10, IRON[3], 0.7)
        line(q, x + 3.5, y + 2, x + 3.5, y + 10, IRON[3], 0.7)
        box(q, x - 4, y + 10, x + 5, y + 12, IRON, amb=0.5)
    thing(p, draw)
    glow(p, x + 0.5, y + 6, 46, 40, warm, 0.42)


def planks(w, h, pw, seed, along="y"):
    g = grain(w, h, seed, along)
    X, Y = np.meshgrid(np.arange(w), np.arange(h))
    q = X if along == "y" else Y
    e = np.minimum(q % pw, pw - 1 - q % pw)
    tone = np.random.default_rng(seed).random(max(w, h) // pw + 2)[q // pw]
    return g * 0.8 + np.minimum(e, 1.5) * 2.4, tone


def crate(p, x, y, w, h, seed):
    def draw(q):
        t, _ = planks(q.w, q.h, 7, seed, "x")
        box(q, x, y, x + w, y + h, WOOD, t * 0.8, 0.52)
        for a in (x, x + w - 4):
            box(q, a, y, a + 4, y + h, WOOD, None, 0.66)
        q.put(BRASS[4], (np.abs(grid(q)[0] - x - 2) < 0.6) & (np.abs(grid(q)[1] - y - 3.5) < 0.6))
        q.put(BRASS[4], (np.abs(grid(q)[0] - x - w + 2) < 0.6) & (np.abs(grid(q)[1] - y - 3.5) < 0.6))
    thing(p, draw)


def gemstone(p, cx, cy, r, ramp):
    def draw(q):
        X, Y = grid(q)
        pts = [(cx - r, cy - r * 0.15), (cx - r * 0.5, cy - r * 0.8), (cx + r * 0.5, cy - r * 0.8), (cx + r, cy - r * 0.15), (cx, cy + r)]
        shape(q, pts, ramp, 0.55 - (X - cx) / r * 0.22 - (Y - cy) / r * 0.18, 0.1)
        q.put(ramp[-1], (poly(q.w, q.h, [(cx - r * 0.5, cy - r * 0.7), (cx + r * 0.1, cy - r * 0.7), (cx - r * 0.2, cy - r * 0.15), (cx - r * 0.8, cy - r * 0.15)]) > 0.5) * 0.75)
    thing(p, draw)


def tint_ramp(rgb, n=6):
    c = np.array(rgb, float)
    return [tuple(np.clip(c * k + (255 - c) * max(0, k - 1) * 0.9, 0, 255)) for k in np.linspace(0.30, 1.55, n)]


def market():
    """164x86: the stall's back wall and counter, with the scales' post on it."""
    p = Pic(164, 86)
    t, tone = planks(p.w, p.h, 15, 21)
    p.put(paint(shade(t, 0.10, 0.27) + (tone - 0.5) * 0.10, WOOD), 1.0)
    X, Y = grid(p)
    p.put((12, 6, 8), np.clip(1 - Y / 40, 0, 1) * 0.55)
    # a shelf of ore jars behind the scales
    for sx, cols in ((6, [(210, 110, 50), (90, 225, 235), (200, 60, 60)]), (116, [(120, 220, 110), (150, 120, 255), (240, 200, 70)])):
        thing(p, lambda q: box(q, sx - 2, 39, sx + 44, 43, WOOD, grain(p.w, p.h, 4), 0.62))
        for i, c in enumerate(cols):
            def jar(q, i=i, c=c):
                x = sx + 1 + i * 14
                ball(q, x + 6, 33, 5.4, 6.4, tint_ramp(c), 0.45, 0.5)
                q.put((235, 245, 255), (np.hypot(grid(q)[0] - x - 6, grid(q)[1] - 32) > 5) * 0.25 * (q.a > 0))
                box(q, x + 3, 24, x + 10, 27, WOOD, amb=0.72)
                q.put((255, 255, 255), (np.abs(grid(q)[0] - x - 3.5) < 0.6) & (np.abs(grid(q)[1] - 32) < 2.2))
            thing(p, jar)
    lantern(p, 82, 0)
    # the counter
    def counter(q):
        box(q, -2, 70, 166, 88, WOOD, planks(p.w, p.h, 9, 33, "x")[0], 0.50)
        box(q, -2, 66, 166, 71, WOOD, grain(p.w, p.h, 8), 0.74)
    thing(p, counter)
    p.put((0, 0, 0), ((Y >= 71) & (Y < 74)) * 0.4)
    # the scales' foot and post
    def post(q):
        ball(q, 82, 67, 17, 6, BRASS, 0.42, 0.6)
        ball(q, 82, 62, 10, 4.5, BRASS, 0.46, 0.6)
        tube(q, 79.5, 20, 84.5, 62, BRASS)
        for y in (30, 47):
            ball(q, 82, y, 4.2, 2.6, BRASS, 0.5, 0.6)
        ball(q, 82, 16, 4.5, 4.5, BRASS, 0.5, 0.6)
    thing(p, post)
    vignette(p)
    return p.img()


def lab():
    """174x56: the Alchemist's den. The cauldron's mouth is at 52, 21; the bottle floats around 132, 26."""
    p = Pic(174, 56)
    H, tone = bricks(p.w, p.h, 18, 9, 12)
    p.put(paint(shade(H, 0.10, 0.26) + (tone - 0.5) * 0.12, [(22, 16, 34), (34, 26, 50), (48, 38, 66), (64, 52, 84), (84, 70, 104), (108, 92, 128)]), 1.0)
    X, Y = grid(p)
    # an alcove with a round window behind the bottle
    a = np.hypot((X - 132) / 27, (Y - 30) / 29)
    p.put((14, 9, 26), (a <= 1) | ((np.abs(X - 132) < 27) & (Y > 30)))
    p.put(paint(0.55 - (X - 132) / 90 - (Y - 20) / 80, STONE), (a > 1) & (a <= 1.13) & (Y <= 30))
    # shelves with bottles and books on both sides
    for sx, w in ((88, 16), (161, 14)):
        for sy in (17, 36):
            thing(p, lambda q: box(q, sx - 2, sy, sx + w, sy + 3, WOOD, None, 0.6))
            for i in range(3):
                c = [(214, 84, 96), (110, 214, 150), (120, 150, 255), (250, 196, 80), (210, 120, 240)][(i + sy + sx) % 5]
                x = sx + 1 + i * 5
                thing(p, lambda q: (ball(q, x, sy - 3.6, 2.4, 3.2, tint_ramp(c), 0.5, 0.5), q.put((226, 214, 196), (np.abs(X - x) < 1) & (Y > sy - 9) & (Y < sy - 6.4))))
    # herbs hung up to dry
    for i, x in enumerate((8, 17, 97, 152)):
        line(p, x, 0, x, 4, (120, 96, 60), 0.8)
        for j in range(9):
            r = np.random.default_rng(i * 20 + j)
            ang = 1.57 + (r.random() - 0.5) * 1.3
            line(p, x, 4, x + math.cos(ang) * 9, 4 + math.sin(ang) * (7 + r.random() * 4), LEAF[1 + j % 4], 1.0)
    # floor
    thing(p, lambda q: box(q, -2, 50, 176, 60, STONE, bricks(p.w, p.h, 16, 5, 3)[0], 0.36))
    glow(p, 52, 50, 46, 26, (255, 120, 40), 0.55)
    # the pot, on three stubby legs over the fire
    def pot(q):
        for x in (32, 72):
            box(q, x - 2, 42, x + 3, 53, IRON, None, 0.5)
        ball(q, 52, 31, 30, 18, IRON, 0.40, 0.72, top=20)
        ball(q, 52, 21, 32, 8, IRON, 0.66, 0.3)
        q.put((10, 6, 10), ((X - 52) / 29) ** 2 + ((Y - 21) / 6.2) ** 2 <= 1)
        for x in (22, 82):
            ball(q, x, 29, 2.6, 3.4, BRASS, 0.5)
    thing(p, pot)
    glow(p, 52, 47, 26, 9, (255, 110, 30), 0.35)
    vignette(p)
    return p.img()


def forge():
    """120x78: the Shop's forge. The hearth's fire burns at 60, 52; the anvil waits in front."""
    p = Pic(120, 78)
    H, tone = bricks(p.w, p.h, 20, 10, 31)
    p.put(paint(shade(H, 0.11, 0.30) + (tone - 0.5) * 0.12, STONE), 1.0)
    X, Y = grid(p)
    # the hearth: an arch of wedge stones around a dark mouth
    ang = np.arctan2(40 - Y, X - 60)
    ar = np.hypot(X - 60, (Y - 40))
    ring = ((ar <= 47) & (ar > 38) & (Y <= 40)) | ((np.abs(X - 60) <= 47) & (np.abs(X - 60) > 38) & (Y > 40))
    joint = np.where(Y <= 40, np.abs((ang * 5.1) % 1 - 0.5) > 0.44, (Y % 10) < 1)
    p.put(paint(0.60 + (47 - ar) * 0.012 - (X - 60) / 160, STONE), ring)
    p.put(STONE[1], ring & joint)
    mouth = ((ar <= 38) & (Y <= 40)) | ((np.abs(X - 60) <= 38) & (Y > 40))
    p.put((20, 9, 10), mouth)
    H2, _ = bricks(p.w, p.h, 14, 7, 8)
    p.put(paint(shade(H2, 0.10, 0.22), [(24, 10, 10), (44, 18, 14), (72, 30, 20), (104, 46, 26), (140, 66, 34)]), mouth * 0.9)
    glow(p, 60, 66, 52, 60, (255, 110, 30), 0.50)
    # tongs and a hammer on the wall, chains
    for x in (6, 113):
        for i in range(12):
            p.put(IRON[5 if i % 2 else 3], disc(p.w, p.h, x + (0.6 if i % 2 else 0), i * 2.6, 1.2) > 0.4)
    # coals
    rng = np.random.default_rng(3)
    for i in range(46):
        x, y = 24 + rng.random() * 72, 62 + rng.random() * 8
        c = [(60, 26, 22), (120, 40, 22), (230, 96, 30), (255, 170, 70)][int(rng.random() * 4)]
        p.put(c, disc(p.w, p.h, x, y, 1.6 + rng.random()) > 0.5)
    # the anvil
    def anvil(q):
        box(q, 34, 74, 86, 80, IRON, None, 0.46)
        shape(q, [(48, 68), (72, 68), (78, 76), (42, 76)], IRON, 0.40)
        shape(q, [(18, 62), (38, 60), (92, 60), (92, 67), (76, 70), (44, 70), (36, 67)], IRON, 0.52 - (Y - 64) / 26)
        q.put(IRON[6], (Y >= 60) & (Y < 61.2) & (X > 34) & (X < 92))
    thing(p, anvil)
    vignette(p)
    return p.img()


def wagon():
    """158x78: inside the merchant's wagon at night. The goods lie on the cushion at 112, 50."""
    p = Pic(158, 78)
    sky(p, [(20, 12, 48), (34, 22, 76), (60, 38, 108), (92, 56, 128)])
    X, Y = grid(p)
    n = noise(158, 78, 40, 26, 5) * 0.6 + noise(158, 78, 14, 10, 6) * 0.4
    p.put((150, 80, 190), np.clip(n - 0.52, 0, 1) * 1.1)
    rng = np.random.default_rng(8)
    for i in range(60):
        p.put((255, 250, 225), ((np.floor(X) == int(rng.random() * 158)) & (np.floor(Y) == int(rng.random() * 50))) * (0.4 + 0.6 * rng.random()))
    p.put((255, 244, 206), disc(158, 78, 74, 17, 8.5))
    p.put((60, 40, 104), disc(158, 78, 78, 15, 7.6) * 0.92)
    # velvet curtains with gold cords
    VEL = [(40, 8, 34), (72, 14, 50), (108, 24, 66), (146, 38, 82), (184, 60, 100), (220, 96, 128)]
    for side in (0, 1):
        x = X if side == 0 else 158 - X
        edge = 22 + 10 * np.cos((Y - 4) / 78 * 3.1) + 2 * np.sin(Y / 9)
        edge = np.where(Y > 46, 16 + (Y - 46) * 0.18, edge)
        fold = 0.46 + 0.26 * np.sin(x * 0.95 + Y * 0.03) + 0.05 * np.sin(Y / 5)
        p.put((0, 0, 0), (x < edge + 2) * 0.45)
        p.put(paint(fold, VEL), x < edge)
        p.put(GOLD[3], (x < edge) & (x >= edge - 1.4))
        p.put(paint(0.7 - (Y - 44) / 9, GOLD, 0), (np.abs(Y - 46) < 2) & (x < edge + 1))
    vx = 9 + 4.5 * np.abs(np.sin(X / 158 * math.pi * 5))
    p.put((0, 0, 0), (Y < vx + 3) * 0.4)
    p.put(paint(0.42 + 0.24 * np.sin(X * 0.8) + 0.1, VEL), Y < vx)
    p.put(GOLD[3], (Y < vx) & (Y >= vx - 1.5))
    # the counter, a cloth, the cushion
    def table(q):
        box(q, -2, 62, 160, 82, WOOD, planks(158, 78, 8, 14, "x")[0], 0.48)
        box(q, -2, 59, 160, 63, WOOD, grain(158, 78, 2), 0.70)
    thing(p, table)
    def cloth(q):
        d = 74 + 2.4 * np.cos((X - 112) / 5)
        q.put(paint(0.46 + 0.16 * np.sin(X * 0.7), [(26, 22, 74), (42, 36, 110), (62, 54, 146), (88, 78, 182), (124, 112, 214)]), (np.abs(X - 112) < 33) & (Y > 59) & (Y < d))
        q.put(GOLD[3], (np.abs(X - 112) < 33) & (Y >= d - 1.6) & (Y < d))
    thing(p, cloth)
    def cushion(q):
        ball(q, 112, 58, 27, 7, VEL, 0.52, 0.6)
        for x in (86, 138):
            ball(q, x, 59, 2.6, 2.6, GOLD)
    thing(p, cushion)
    glow(p, 112, 44, 46, 36, (120, 84, 190), 0.6)
    vignette(p)
    return p.img()


# ---------------------------------------------------------------- the Pet Corner's pens, one per world
PW, PH = 168, 104
GY = 66                                                        # where the ground starts


def ground(p, ramp, seed, amb=0.5, y=None, rough=1.6):
    y = np.full(p.w, GY, float) + noise(p.w, 1, 9, 1, seed)[0] * 2 if y is None else y
    n = noise(p.w, p.h, 5, 2, seed + 1) * rough + noise(p.w, p.h, 18, 6, seed + 2) * 2.4
    _, Y = grid(p)
    return land(p, y, ramp, shade(n, 0.16, amb) - (Y - GY) / 260)


def bed(p, ramp, seed, ry=8):
    """What the pet stands on, in the middle of the pen."""
    X, Y = grid(p)
    r = np.hypot((X - 92) / 40, (Y - 92) / ry)
    p.put((0, 0, 0), np.clip(1.25 - r, 0, 1) * 0.35)
    n = noise(p.w, p.h, 6, 2, seed)
    p.put(paint(0.40 + n * 0.45 - (Y - 92) / 60, ramp), r + (n - 0.5) * 0.22 < 0.94)


def pen_haven():
    p = Pic(PW, PH)
    sky(p, [(92, 168, 232), (132, 196, 240), (176, 220, 246), (222, 240, 244)])
    X, Y = grid(p)
    glow(p, 140, 14, 40, 34, (255, 236, 170), 0.5)
    p.put((255, 246, 200), disc(PW, PH, 140, 14, 7))
    for cx, cy, s in ((30, 16, 1.0), (92, 10, 0.8), (118, 27, 0.7)):
        for dx, dy, r in ((-9, 1, 5), (-2, -2, 7), (6, 0, 6), (12, 2, 4)):
            p.put((214, 232, 246), disc(PW, PH, cx + dx * s, cy + dy * s + 1.2, r * s) * (Y < cy + 4 * s))
        for dx, dy, r in ((-9, 1, 5), (-2, -2, 7), (6, 0, 6), (12, 2, 4)):
            p.put((252, 254, 255), disc(PW, PH, cx + dx * s, cy + dy * s, r * s) * (Y < cy + 3 * s))
    land(p, ridge(PW, 56, 20, 3, 50), [(96, 148, 170), (112, 164, 178), (130, 180, 186)], 0.5)
    n = noise(PW, PH, 6, 4, 9)
    land(p, ridge(PW, 66, 18, 8, 34), LEAF[2:], 0.30 + n * 0.45)
    for tx, ty, r in ((60, 46, 11), (148, 42, 14)):
        thing(p, lambda q: box(q, tx - 2, ty, tx + 2, 70, WOOD, None, 0.5), None)
        def crown(q):
            for dx, dy, k in ((-0.6, 0.2, 0.7), (0.6, 0.25, 0.7), (0, -0.3, 0.9), (0.1, 0.35, 0.7)):
                ball(q, tx + dx * r, ty + dy * r, r * k, r * k, LEAF, 0.45 , 0.6)
            q.put(LEAF[5], (noise(PW, PH, 2, 2, 5) > 0.80) * q.a * 0.7)
        thing(p, crown, (20, 46, 30))
    ground(p, LEAF, 11, 0.56)
    def fence(q):
        for y in (57, 65):
            box(q, 44, y, 172, y + 4, WOOD, grain(PW, PH, 2), 0.66)
        for x in range(50, 170, 19):
            shape(q, [(x, 54), (x + 2.5, 51), (x + 5, 54), (x + 5, 74), (x, 74)], WOOD, 0.72 - (X - x) / 12)
    thing(p, fence, (54, 32, 20))
    def kennel(q):                                              # a red-roofed dog house
        t, _ = planks(PW, PH, 6, 3, "x")
        box(q, 6, 46, 46, 78, WOOD, t, 0.60)
        q.put((24, 14, 14), ((X - 26) / 9) ** 2 + ((Y - 64) / 11) ** 2 <= 1)
        q.put((24, 14, 14), (np.abs(X - 26) < 9) & (Y > 64) & (Y < 78))
        RED = [(84, 20, 22), (124, 32, 30), (170, 48, 40), (206, 74, 56), (236, 112, 84)]
        shape(q, [(26, 26), (52, 48), (0, 48)], RED, 0.52 - (X - 26) / 70 + 0.12 * np.sin(Y * 1.6))
        gem = disc(PW, PH, 26, 41, 3)
        q.put(BRASS[4], gem)
    thing(p, kennel)
    bed(p, [(120, 84, 34), (164, 120, 50), (204, 158, 72), (236, 196, 104), (252, 226, 150)], 6)
    rng = np.random.default_rng(6)
    for i in range(34):
        x, y = int(rng.random() * PW), int(74 + rng.random() * 28)
        if ((x - 92) / 42) ** 2 + ((y - 92) / 10) ** 2 < 1 or (x < 50 and y < 80):
            continue
        c = [(255, 240, 120), (255, 255, 255), (255, 150, 170), (150, 180, 255)][i % 4]
        line(p, x, y, x, y + 3, LEAF[1], 0.8)
        p.put(c, (np.hypot(X - x - 0.5, Y - y) < 1.5)); p.put((255, 214, 80), (np.hypot(X - x - 0.5, Y - y) < 0.6))
    vignette(p, 0.4)
    return p.img()


def pen_crimson():
    p = Pic(PW, PH)
    sky(p, [(30, 8, 16), (62, 16, 20), (116, 34, 24), (190, 72, 34)])
    X, Y = grid(p)
    B = R[CRIMSON]["body"]
    smoke = noise(PW, PH, 30, 14, 4) * 0.6 + noise(PW, PH, 10, 7, 5) * 0.4
    p.put((40, 16, 22), np.clip((smoke - 0.45) * 2.2, 0, 0.75) * (Y < 40))
    glow(p, 116, 20, 36, 26, (255, 110, 30), 0.7)
    vol = [(70, 72), (104, 24), (112, 21), (122, 22), (128, 25), (164, 72)]
    shape(p, vol, [(26, 10, 16), (42, 16, 20), (62, 24, 26), (88, 36, 32)], 0.45 - (X - 116) / 110 + (noise(PW, PH, 5, 7, 3) - 0.5) * 0.5)
    for pts in ([(114, 22), (112, 34), (106, 44), (108, 56), (100, 68)], [(118, 23), (122, 36), (128, 46), (126, 58)]):
        for (a, b), (c, d) in zip(pts, pts[1:]):
            line(p, a, b, c, d, (255, 96, 24), 3.2); line(p, a, b, c, d, (255, 206, 96), 1.2)
    p.put((255, 190, 80), ((X - 116) / 9) ** 2 + ((Y - 22.5) / 2) ** 2 <= 1)
    land(p, ridge(PW, 68, 12, 12, 16, 1), [(20, 9, 13), (34, 15, 18), (50, 22, 24)], 0.5)
    ground(p, [(28, 16, 20), (42, 26, 30), (58, 38, 42), (78, 54, 56), (104, 74, 70), (136, 100, 90)], 17, 0.46)
    D = veins(PW, 48, 6, 7, 26)
    g = np.full((PH, PW), 99.0); g[PH - 48:PH] = D
    g[:GY + 5] = 99
    p.put((255, 90, 20), np.clip(1.9 - g, 0, 1) * 0.55); p.put((255, 196, 90), (g < 0.7) * 0.9)
    def pool(q):
        r = ((X - 150) / 22) ** 2 + ((Y - 90) / 6.5) ** 2
        q.put((255, 96, 24), r <= 1); q.put((255, 186, 70), r <= 0.62); q.put((255, 236, 150), (r <= 0.3) & (noise(PW, PH, 5, 2, 7) > 0.45))
    thing(p, pool, (38, 16, 18))
    glow(p, 150, 88, 34, 22, (255, 110, 30), 0.4)
    def fence(q):                                               # iron spikes and chain
        for x in range(56, 170, 22):
            tube(q, x, 54, x + 5, 74, IRON); shape(q, [(x - 1, 55), (x + 2.5, 47), (x + 6, 55)], IRON, 0.72 - (X - x) / 14)
        for x in range(61, 150, 22):
            for i in range(9):
                t = i / 8
                q.put(IRON[5 if i % 2 else 4], disc(PW, PH, x + 17 * t, 59 + 6 * math.sin(t * math.pi), 1.1) > 0.4)
    thing(p, fence)
    def den(q):                                                 # a basalt den, embers inside
        n = noise(PW, PH, 6, 5, 21)
        m = (((X - 26) / 27) ** 2 + ((Y - 78) / 42) ** 2 <= 1 + (n - 0.5) * 0.25) & (Y < 79)
        q.put(paint(0.50 - (X - 26) / 70 - (Y - 55) / 120 + (n - 0.5) * 0.7, IRON), m)
        mouth = (((X - 28) / 12) ** 2 + ((Y - 78) / 20) ** 2 <= 1) & (Y < 79)
        q.put((255, 120, 34), (((X - 28) / 13.4) ** 2 + ((Y - 78) / 21.6) ** 2 <= 1) & (Y < 79))
        q.put((58, 16, 14), mouth); q.put((150, 44, 18), mouth & (Y > 70)); q.put((255, 150, 50), mouth & (Y > 75))
    thing(p, den)
    glow(p, 28, 72, 22, 18, (255, 110, 30), 0.35)
    bed(p, [(40, 26, 30), (66, 44, 48), (96, 68, 68), (128, 96, 92), (160, 126, 116)], 8)
    vignette(p, 0.5)
    return p.img()


def pen_frost():
    p = Pic(PW, PH)
    sky(p, [(12, 22, 58), (24, 48, 98), (56, 98, 154), (134, 182, 216)])
    X, Y = grid(p)
    for i in range(3):                                          # northern lights
        b = 14 + i * 8 + 5 * np.sin(X / 19 + i * 1.8)
        k = np.clip(1 - np.abs(Y - b) / 7, 0, 1) * (0.55 + 0.45 * np.sin(X / 5 + i))
        p.put([(110, 255, 190), (100, 220, 255), (170, 150, 255)][i], np.round(k * 5) / 5 * 0.45)
    rng = np.random.default_rng(4)
    for i in range(34):
        p.put((230, 244, 255), ((np.floor(X) == int(rng.random() * PW)) & (np.floor(Y) == int(rng.random() * 34))) * 0.8)
    for pts, k in (([(40, 70), (74, 24), (108, 70)], 0.0), ([(84, 70), (124, 16), (166, 70)], 0.08), ([(134, 70), (164, 32), (190, 70)], 0.02)):
        px = pts[1][0]; py = pts[1][1]
        shape(p, pts, [(38, 62, 104), (56, 86, 134), (78, 112, 162), (106, 142, 190)], 0.62 + k - (X > px + 3 * np.sin(Y / 3)) * 0.42)
        cap = (poly(PW, PH, pts) > 0.5) & (Y < py + 15 + 4 * np.sin(X * 1.1) + 2 * np.sin(X * 2.3))
        p.put(paint(0.92 - (X > px + 2 * np.sin(Y / 2)) * 0.45, SNOW), cap)
    ground(p, SNOW, 5, 0.66, rough=0.8)
    def pine(q, x, y, s):
        box(q, x - 1.5 * s, y - 4, x + 1.5 * s, y + 1, WOOD, None, 0.4)
        for k in range(4):
            w, t = (11 - k * 2.2) * s, y - 3 - k * 8 * s
            shape(q, [(x - w, t), (x, t - 13 * s), (x + w, t)], [(14, 44, 54), (24, 66, 70), (38, 90, 86), (60, 118, 104)], 0.6 - (X - x) / (w * 3))
            shape(q, [(x - w * 0.62, t - 5 * s), (x, t - 13 * s), (x + w * 0.5, t - 6 * s), (x + w * 0.1, t - 7 * s)], SNOW, 0.85 - (X - x) / (w * 4))
    for x, y, s in ((62, 72, 0.8), (154, 76, 1.05), (136, 71, 0.7)):
        thing(p, lambda q: pine(q, x, y, s), (12, 30, 48))
    def fence(q):                                               # a row of ice crystals
        ICE = R[FROST]["metal"]
        for i, x in enumerate(range(80, 130, 9)):
            h = (14, 19, 12, 17, 13, 18)[i % 6]
            shape(q, [(x - 3.5, 76), (x - 3, 76 - h), (x + 0.5, 72 - h), (x + 3.5, 77 - h), (x + 4, 76)], ICE, 0.66 - (X > x + 0.5) * 0.30 + (Y < 74 - h * 0.6) * 0.2)
    thing(p, fence, (32, 62, 110))
    def igloo(q):
        r = ((X - 28) / 27) ** 2 + ((Y - 79) / 37) ** 2
        m = (r <= 1) & (Y < 80)
        d = np.sqrt(np.clip(1 - r, 0, 1))
        q.put(paint(0.40 + d * 0.42 - (X - 28) / 90, SNOW), m)
        row = np.floor((80 - Y) / 7)
        q.put((128, 160, 200), (m & (((80 - Y) % 7 < 1) | (((X + row * 5.5) % 11) < 1))) * 0.8)
        ball(q, 32, 80, 14, 21, SNOW, 0.60, 0.5, top=None)
        q.a[(Y >= 80)] = 0
        q.put((20, 34, 66), (((X - 33) / 9) ** 2 + ((Y - 80) / 15) ** 2 <= 1) & (Y < 80))
        q.put((255, 196, 110), ((((X - 33) / 6) ** 2 + ((Y - 81) / 8) ** 2 <= 1) & (Y < 80)) * 0.55)
    thing(p, igloo, (46, 76, 122))
    bed(p, [(96, 150, 200), (132, 186, 226), (170, 214, 242), (206, 236, 252), (240, 250, 255)], 3)
    for x0, y0, l in ((70, 90, 16), (96, 94, 20), (82, 87, 10)):
        line(p, x0, y0, x0 + l, y0 - 2, (255, 255, 255), 0.9, 0.8)
    vignette(p, 0.4)
    return p.img()


def pen_fungal():
    p = Pic(PW, PH)
    sky(p, [(8, 20, 24), (14, 40, 40), (28, 70, 60), (62, 116, 84)])
    X, Y = grid(p)
    for i, x in enumerate((30, 84, 126)):                       # shafts of light from the cave roof
        k = np.clip(1 - np.abs(X - x - (Y - 20) * 0.35) / (7 + Y * 0.10), 0, 1)
        p.put((170, 255, 200), np.round(k * 4) / 4 * 0.10)
    CAPS = [[(24, 82, 86), (36, 122, 116), (60, 172, 150), (104, 224, 186), (180, 255, 224)],
            [(74, 26, 84), (112, 42, 122), (156, 64, 158), (204, 100, 196), (246, 164, 234)],
            [(110, 34, 38), (156, 48, 48), (204, 74, 64), (238, 118, 92), (255, 186, 150)]]
    STEM = [(92, 84, 72), (130, 120, 100), (170, 158, 132), (206, 196, 168), (236, 230, 206)]
    def shroom(q, x, y, h, w, c, far=0.0):
        tube(q, x - w * 0.16, y - h, x + w * 0.16, y, STEM, amb=0.42 - far)
        ball(q, x, y - h, w * 0.5, w * 0.36, CAPS[c], 0.44 - far, 0.6)
        q.a[(np.abs(X - x) < w) & (Y > y - h + w * 0.10) & (np.abs(X - x) > w * 0.17) & (Y < y - 1)] = 0
        for dx, dy, r in ((-0.2, -0.16, 0.055), (0.12, -0.22, 0.07), (0.28, -0.07, 0.045)):
            q.put(CAPS[c][4], disc(PW, PH, x + dx * w, y - h + dy * w, max(1, r * w)))
    for a in ((66, 74, 44, 34, 0, 0.12), (104, 72, 36, 26, 1, 0.12), (140, 74, 52, 42, 0, 0.10)):
        q = Pic(PW, PH); shroom(q, *a); q.outline((10, 26, 26), q.a); over(p, q)
        glow(p, a[0], a[1] - a[2], a[3], a[3] * 0.7, CAPS[a[4]][3], 0.32)
    p.put((16, 46, 42), (Y > 40) * 0.25)
    ground(p, [(18, 40, 26), (30, 62, 34), (48, 90, 44), (74, 122, 56), (110, 158, 74), (160, 200, 106)], 29, 0.46)
    def fence(q):                                               # bent roots
        for i, x in enumerate(range(58, 170, 14)):
            for k in range(20):
                t = k / 19
                q.put(R[FUNGAL]["beam"][5 - int(t * 3)], disc(PW, PH, x + 3 * math.sin(t * 3 + i), 74 - t * 18, 2.0 - t) > 0.4)
        for k in range(118):
            q.put(R[FUNGAL]["beam"][4 + (k % 7 == 0)], disc(PW, PH, 54 + k, 63 + 2 * math.sin(k / 7), 1.4) > 0.4)
    thing(p, fence, (14, 20, 12))
    def house(q):                                               # a toadstool house with a round door
        ball(q, 28, 62, 17, 20, STEM, 0.48, 0.5)
        q.a[Y > 80] = 0
        ball(q, 28, 46, 28, 22, CAPS[2], 0.44, 0.62)
        q.a[(Y > 50) & (((X - 28) / 17) ** 2 + ((Y - 62) / 20) ** 2 > 1)] = 0
        for x, y, r in ((14, 40, 3.4), (28, 32, 4.4), (42, 41, 3.2), (24, 46, 2.2)):
            q.put((255, 240, 214), disc(PW, PH, x, y, r))
        q.put(WOOD[3], ((X - 28) / 8.5) ** 2 + ((Y - 70) / 10.5) ** 2 <= 1)
        q.put((26, 18, 14), ((X - 28) / 7) ** 2 + ((Y - 70.6) / 9) ** 2 <= 1)
        q.put((150, 255, 190), (((X - 28) / 4.5) ** 2 + ((Y - 76) / 4) ** 2 <= 1) * 0.6)
        q.a[Y > 80] = 0
    thing(p, house, (24, 18, 14))
    bed(p, [(30, 66, 32), (50, 98, 40), (80, 134, 52), (122, 176, 74), (176, 218, 112)], 13)
    for x, y, h, w, c in ((132, 92, 9, 11, 0), (142, 97, 13, 14, 1), (154, 90, 8, 10, 0), (12, 98, 10, 12, 0), (46, 100, 7, 9, 1)):
        q = Pic(PW, PH); shroom(q, x, y, h, w, c); q.outline((14, 26, 20), q.a); over(p, q)
        glow(p, x, y - h, 13, 10, CAPS[c][3], 0.35)
    vignette(p, 0.5)
    return p.img()


def pen_celestial():
    p = Pic(PW, PH)
    sky(p, [(10, 8, 36), (24, 18, 66), (52, 36, 108), (104, 72, 158)])
    X, Y = grid(p)
    n = noise(PW, PH, 44, 26, 15) * 0.55 + noise(PW, PH, 15, 11, 16) * 0.3 + noise(PW, PH, 5, 5, 17) * 0.15
    p.put((206, 96, 214), np.clip(n - 0.50, 0, 1) * 1.3 * (Y < 70)); p.put((96, 170, 255), np.clip(0.42 - n, 0, 1) * 1.1 * (Y < 70))
    rng = np.random.default_rng(14)
    for i in range(90):
        x, y, b = int(rng.random() * PW), int(rng.random() * 66), rng.random()
        p.put((255, 250, 232), ((np.floor(X) == x) & (np.floor(Y) == y)) * (0.4 + 0.6 * b))
        if b > 0.90:
            p.put((255, 250, 232), ((np.abs(X - x - 0.5) + np.abs(Y - y - 0.5)) < 1.6) * 0.45)
    ball(p, 126, 23, 14, 14, [(60, 42, 108), (108, 66, 146), (164, 98, 172), (218, 146, 188), (252, 204, 206)], 0.45, 0.65)
    u, v = X - 126, Y - 23
    a, b = u * 0.94 + v * 0.34, -u * 0.34 + v * 0.94
    e = np.hypot(a / 24, b / 6)
    p.put(GOLD[4], ((e < 1) & (e > 0.80) & ((b > 0) | (np.hypot(u, v) > 14.2))) * 0.95)
    p.put(GOLD[2], ((e < 0.78) & (e > 0.68) & ((b > 0) | (np.hypot(u, v) > 14.2))) * 0.8)
    for cx, cy, w in ((72, 34, 15), (156, 50, 11)):             # little islands adrift
        thing(p, lambda q: (shape(q, [(cx - w, cy), (cx + w, cy), (cx + w * 0.4, cy + w * 0.6), (cx, cy + w), (cx - w * 0.5, cy + w * 0.5)], R[CELESTIAL]["beam"], 0.55 - (X - cx) / w * 0.25 - (Y - cy) / w * 0.2),
                             ball(q, cx, cy, w, 2.6, [(60, 86, 130), (92, 136, 168), (140, 196, 206), (200, 244, 236)], 0.6, 0.3)), (14, 10, 40))
        gemstone(p, cx + 3, cy - 5, 4, [(80, 50, 160), (130, 90, 220), (180, 140, 255), (225, 205, 255)])
    # marble floor in perspective, gold between the tiles
    f = Y >= GY
    z = 30 / np.maximum(Y - GY + 7, 1)
    tx, tz = (X - 92) * z / 13, z * 5
    chk = (np.floor(tx) + np.floor(tz)) % 2
    vein = np.abs(np.sin(noise(PW, PH, 14, 5, 3) * 9))
    p.put(paint(0.36 + chk * 0.30 + vein * 0.12 - (Y - GY) / 300, MARBLE[:5]), f)
    p.put(GOLD[3], (f & (np.abs(tx - np.round(tx)) < 0.035 * z + 0.012)) * 0.75)
    p.put(GOLD[3], (Y >= GY) & (Y < GY + 1.2))
    p.put((20, 14, 60), f * np.clip(1 - (Y - GY) / 12, 0, 1) * 0.35)
    def rail(q):                                                # a marble balustrade
        for x in range(58, 172, 11):
            ball(q, x, 63, 2.7, 5, MARBLE, 0.5, 0.6); box(q, x - 2, 56, x + 2, 59, MARBLE, None, 0.6)
        box(q, 50, 53, 172, 57, MARBLE, None, 0.70); box(q, 50, 67, 172, 71, MARBLE, None, 0.58)
        q.put(GOLD[3], (Y >= 55.5) & (Y < 56.5) & (X > 50))
    thing(p, rail, (34, 26, 76))
    def shrine(q):                                              # a domed nook with a star on top
        q.put((24, 18, 62), (X > 9) & (X < 47) & (Y > 44) & (Y < 78))
        q.put((255, 226, 130), np.clip(1 - np.hypot((X - 28) / 15, (Y - 70) / 13), 0, 1) * 0.7)
        for x in (8, 41):
            tube(q, x, 46, x + 7, 78, MARBLE)
            box(q, x - 1, 43, x + 8, 47, MARBLE, None, 0.7); box(q, x - 1, 76, x + 8, 80, MARBLE, None, 0.6)
        ball(q, 28, 43, 24, 21, R[CELESTIAL]["face"], 0.46, 0.6)
        q.a[(Y > 43) & (Y < 44)] = 1
        q.a[(Y >= 43) & (Y < 76) & ((X < 7) | (X > 50))] = 0
        q.put(paint(0.7 - (X - 28) / 60, GOLD, 0), (Y >= 40) & (Y < 43.5) & (np.abs(X - 28) < 24))
        for k in (-1, 0, 1):
            q.put(GOLD[3], (np.abs((X - 28) - k * 13 * np.sqrt(np.clip(1 - ((43 - Y) / 21) ** 2, 0, 1))) < 0.7) & (Y < 40) & (Y > 23))
        s = np.abs(X - 28) * np.abs(Y - 16)
        q.put(GOLD[4], (s < 3.0) & (np.abs(X - 28) < 7) & (np.abs(Y - 16) < 7))
    thing(p, shrine, (28, 20, 68))
    glow(p, 28, 16, 14, 14, (255, 220, 120), 0.5)
    bed(p, [(60, 40, 120), (92, 66, 168), (128, 98, 208), (172, 144, 238), (216, 200, 255)], 19)
    p.put(GOLD[3], (np.abs(np.hypot((X - 92) / 37, (Y - 92) / 7.2) - 0.86) < 0.045) * 0.9)
    vignette(p, 0.4)
    return p.img()


# ---------------------------------------------------------------- pictures of the 3D models
def models():
    """Builds and runs tools/pet_portraits.c; returns {name: 240 x 400 x 4 floats, premultiplied}."""
    root = os.path.dirname(HERE)
    src = """cave3d mesh3d vox3d actors3d pets3d portals3d wardrobe3d deco3d wall3d boards3d font_data facades facades_scn facades_riv
             scenery riverside blockart blockart_data blockart_hd blockart_cracks tex3d shopkeep3d shops3d shopkit3d shoptex3d shoprooms3d cart3d fish3d_geom fishart boss3d amb3d
             trophy3d toolmat3d wares3d wx3d bigjob3d room3d room3d_tex rebmods celdeco3d petcorner3d entrance3d bldg3d bldg3d_tex plaza3d plaza3d_tex plaza3d_rim""".split()
    with tempfile.TemporaryDirectory() as d:
        flags = ["-O1", "-w", "-DSCENERY_PREVIEW", "-I" + HERE, "-I" + os.path.join(root, "source")]
        objs, jobs = [], []
        for s in src + [None]:
            c = os.path.join(root, "source", s + ".c") if s else os.path.join(HERE, "pet_portraits.c")
            if os.path.exists(c):
                objs.append(os.path.join(d, (s or "main") + ".o"))
                jobs.append(subprocess.Popen(["gcc", *flags, "-c", c, "-o", objs[-1]]))
        if any(j.wait() for j in jobs):
            raise SystemExit("pet_portraits.c didn't build")
        exe = os.path.join(d, "pp")
        subprocess.run(["gcc", *objs, "-lm", "-o", exe], check=True)
        subprocess.run([exe, d], check=True)
        out = {}
        for f in os.listdir(d):
            if f.endswith(".rgba"):
                a = np.fromfile(os.path.join(d, f), np.uint8).reshape(240, 400, 4).astype(float)
                a[..., :3] *= a[..., 3:] / 255
                out[f[:-5]] = a
    return out


def sprite(frames, w, h, scale=None, edge=(22, 14, 22), foot=True):
    """Shrinks a model's pictures by one common scale into w x h, feet on the bottom edge, with a dark outline."""
    al = np.max([f[..., 3] for f in frames], 0) > 8
    ys, xs = np.where(al)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    s = min((w - 4) / (x1 - x0), (h - 4) / (y1 - y0))
    if scale:
        s = min(s, scale)
    out = []
    for f in frames:
        c = f[y0:y1, x0:x1]
        nw, nh = max(1, round((x1 - x0) * s)), max(1, round((y1 - y0) * s))
        q = np.dstack([np.asarray(Image.fromarray(c[..., k].astype(np.float32), "F").resize((nw, nh), Image.BOX if s < 0.5 else Image.HAMMING)) for k in range(4)])
        p = Pic(w, h)
        ox, oy = (w - nw) // 2, (h - 2 - nh) if foot else (h - nh) // 2
        a = q[..., 3] / 255
        rgb = q[..., :3] / np.maximum(a, 1e-3)[..., None]
        g = rgb.mean(2, keepdims=True)
        rgb = np.clip((rgb - g) * 1.12 + g * 1.10 + 6, 0, 255)      # a touch brighter: the pens are painted light
        p.c[oy:oy + nh, ox:ox + nw] = rgb
        p.a[oy:oy + nh, ox:ox + nw] = (a > 0.42) * 1.0
        p.outline(edge, p.a)
        out.append(p.img())
    return out


PET_W, PET_H, ICO_W, ICO_H = 82, 76, 30, 26


def pet_sheet(w, M):
    P = [("PEN", [pen_haven, pen_crimson, pen_frost, pen_fungal, pen_celestial][w]())]
    for i in range(3):
        fr = [M["%d_%d" % (w * 3 + i, k)] for k in range(4)]
        big = sprite(fr[:3], PET_W, PET_H) + sprite([fr[3]], PET_W, PET_H)
        P += [("PET%d_%d" % (i, k), big[k]) for k in range(4)]
        P.append(("ICO%d" % i, sprite(fr[:1], ICO_W, ICO_H)[0]))
    return P


def common_sheet(M):
    P = [("AWN_HAVEN", awning((236, 226, 204), (198, 62, 54), (240, 196, 84))),
         ("AWN_CRIMSON", awning((74, 58, 62), (206, 74, 34), (255, 150, 60))),
         ("AWN_FROST", awning((232, 244, 252), (76, 132, 190), (208, 240, 255))),
         ("AWN_FUNGAL", awning((222, 218, 180), (84, 146, 68), (170, 236, 130))),
         ("AWN_CELESTIAL", awning((224, 218, 250), (94, 74, 178), (250, 214, 110))),
         ("AWN_WAGON", awning((238, 196, 92), (112, 48, 140), (255, 230, 150))),
         ("PAN", pan()), ("LIQUID", liquid()),
         ("COINS0", coins([(18, 26, 1)])), ("COINS1", coins([(14, 25, 3), (22, 27, 1)])),
         ("COINS2", coins([(18, 23, 5), (11, 26, 3), (25, 27, 2)])),
         ("COINS3", coins([(12, 22, 6), (24, 22, 4), (18, 26, 5), (8, 27, 2), (28, 27, 3)])),
         ("COINS4", coins([(11, 22, 7), (25, 22, 8), (18, 24, 6), (7, 27, 4), (29, 27, 5), (18, 28, 3)]))]
    P += [("FIRE%d" % k, flame(k)) for k in range(4)]
    P += [("MARKET", market()), ("LAB", lab()), ("FORGE", forge()), ("WAGON", wagon())]
    for k, f in enumerate(sprite([M["willow_0"], M["willow_1"]], 54, 60)):
        P.append(("WILLOW%d" % k, f))
    for k, f in enumerate(sprite([M["merchant_0"], M["merchant_1"]], 58, 66)):
        P.append(("MERCHANT%d" % k, f))
    return P


def main():
    M = models()
    common = common_sheet(M)
    sheets = [(common,) + pack(common, 512, 256)]
    for w in range(5):
        P = pet_sheet(w, M)
        sheets.append((P,) + pack(P, 512, 256))
    assert all(s[2] == sheets[1][2] for s in sheets[1:]), "the pens must share one layout"
    with open(sys.argv[2], "w") as f:
        f.write("// Miner's Haven - the town menus' pictures (generated by tools/make_town_ui.py, drawn by townart.c).\n"
                "#ifndef TOWNART_DATA_H\n#define TOWNART_DATA_H\n#include \"ui_data.h\"\n\n#define TOWN_W 512\n#define TOWN_H 256\n\n"
                "// The common sheet\nenum {\n" + "".join("    TA_%s,\n" % n for n, _ in common) + "    NUM_TA\n};\n"
                "// A world's Pet Corner sheet: its pen, and its three pets (frames 0-2: at ease, 3: attacking)\nenum {\n"
                + "".join("    TP_%s,\n" % n for n, _ in sheets[1][0]) + "    NUM_TP\n};\n"
                "extern const UiRect TOWN_PIECE[NUM_TA], PEN_PIECE[NUM_TP];\n"
                "extern const UiSheet TOWN_SHEET[6];              // the common sheet, then the five worlds' pens\n\n#endif\n")
    prev, total = [], 0
    with open(sys.argv[1], "w") as f:
        f.write("// Generated by tools/make_town_ui.py. Don't edit.\n#include \"townart_data.h\"\n")
        for name, s in (("TOWN_PIECE[NUM_TA]", sheets[0]), ("PEN_PIECE[NUM_TP]", sheets[1])):
            f.write("const UiRect %s = {\n" % name + "".join("    { %d, %d, %d, %d },\n" % q for q in s[2]) + "};\n")
        for k, s in enumerate(sheets):
            pal, ix = palettize(s[1])
            b = rle(ix.tobytes())
            total += len(b)
            emit_bytes(f, "PAL%d" % k, pal.tobytes())
            emit_bytes(f, "PIX%d" % k, b)
            prev.append(pal[ix].reshape(s[1].shape))
        f.write("const UiSheet TOWN_SHEET[6] = { " + ", ".join("{ PAL%d, PIX%d, sizeof PIX%d }" % (k, k, k) for k in range(6)) + " };\n")
    print("packed", total, "bytes")
    if len(sys.argv) > 3:
        W = Image.new("RGBA", (1024, 768), (90, 100, 120, 255))
        for k in range(6):
            W.alpha_composite(Image.fromarray(prev[k], "RGBA"), (512 * (k % 2), 256 * (k // 2)))
        W.convert("RGB").save(sys.argv[3])


if __name__ == "__main__":
    main()
