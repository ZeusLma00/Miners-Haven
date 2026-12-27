#!/usr/bin/env python3
"""The Celestial World's galaxy sky, painted here and drawn by source/celsky.c.

  python3 tools/celsky_gen.py source/celsky_data.c [picture folder]

Needs numpy and Pillow. Four pictures, each 1 byte a pixel + a palette:
  DOME     1024 x 256  the sky all the way round (across: 0 = north, then east; down: straight up -> the horizon)
  RIDGE    1024 x 128  the crystal mountains on the horizon, all the way round, see-through above
  SPRITES   512 x 256  planets, the spiral galaxy, the black hole, the moon, stars, comets, asteroids
  WISPS     256 x 128  gray, repeats both ways: drifts over the dome so the nebulae glow and dim
SPRITES is premultiplied: color + (1 - alpha) x what's behind, so light can be added on top. RIDGE has plain alpha.
"""
import sys, os
from multiprocessing import Pool
import numpy as np

RNG = np.random.default_rng(4242)
DOME_W, DOME_H = 1024, 256
RIDGE_W, RIDGE_H = 1024, 128
SPR_W, SPR_H = 512, 256
WISP_W, WISP_H = 256, 128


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
    """Row (0 = straight up .. 1 = the horizon) -> degrees up. More rows low down, where you look. Same as celsky.c domeEl."""
    t = 1 - v
    return 90 * (0.62 * t + 0.38 * t * t)


PINK = [(0, (0, 0, 0)), (0.25, (44, 9, 92)), (0.5, (118, 22, 150)), (0.72, (214, 56, 184)), (0.88, (255, 134, 212)), (1, (255, 220, 240))]
BLUE = [(0, (0, 0, 0)), (0.25, (18, 14, 92)), (0.5, (40, 38, 164)), (0.72, (62, 100, 232)), (0.88, (112, 190, 255)), (1, (220, 246, 255))]
VIOL = [(0, (0, 0, 0)), (0.25, (38, 11, 98)), (0.5, (82, 26, 172)), (0.72, (140, 62, 240)), (0.88, (200, 138, 255)), (1, (246, 226, 255))]
ROSE = [(0, (0, 0, 0)), (0.25, (58, 8, 78)), (0.5, (140, 22, 116)), (0.72, (232, 70, 130)), (0.88, (255, 156, 150)), (1, (255, 232, 206))]
CLOUDS = [  # az, el, reach (degrees), how flat, colors, strength, seed
    (350, 22, 38, 1.8, PINK, 1.00, 41), (30, 40, 28, 1.2, BLUE, 0.78, 42), (72, 15, 27, 1.8, VIOL, 0.95, 43),
    (112, 30, 30, 1.3, ROSE, 0.88, 44), (158, 20, 35, 2.0, BLUE, 1.00, 45), (198, 36, 27, 1.2, PINK, 0.86, 46),
    (236, 15, 28, 1.7, VIOL, 0.92, 47), (270, 32, 30, 1.4, BLUE, 0.90, 48), (306, 16, 24, 1.8, ROSE, 0.86, 49),
    (88, 62, 30, 1.0, PINK, 0.66, 51), (230, 66, 34, 1.0, BLUE, 0.66, 52),
]


def _space():
    az = (np.arange(DOME_W) + 0.5) / DOME_W * 360
    el = dome_el((np.arange(DOME_H) + 0.5) / DOME_H)
    AZ, EL = np.meshgrid(az, el)
    D = direc(AZ, EL)
    warp = np.stack([fbm(D * 1.7 + 9.1 * k, 3, 11 + k) for k in range(3)], -1)
    fine = np.stack([fbm(D * 5.0 + 3.3 * k, 3, 21 + k) for k in range(3)], -1)
    return AZ, EL, D, warp, fine, D + warp * 0.34 + fine * 0.07


def _cloud(i):
    """How dense nebula i is, everywhere (0..1)"""
    AZ, EL, D, warp, fine, P = _SPACE
    a, e, reach, flat, _, k, seed = CLOUDS[i]
    da = (AZ - a + 180) % 360 - 180                    # distance in the cloud's own across / up, so it can lie flat
    dist = np.sqrt((da * np.cos(np.radians(EL)) / flat) ** 2 + (EL - e) ** 2 * 1.35) + warp[..., 0] * 16 + fine[..., 1] * 5
    body = fbm(P * 3.1 + seed, 6, seed, 0.56)
    fil = fbm(P * 4.2 + seed * 2, 5, seed + 100, 0.55, ridged=True)              # bright threads
    x = np.clip(1 - dist / reach, 0, 1) ** 0.8 * (0.50 + 1.05 * body + 0.42 * fil) * k
    return np.where(np.sum(D * direc(a, e), -1) > 0, np.clip(x, 0, 1), 0) ** 1.12


def _band(_):
    AZ, EL, D, warp, fine, P = _SPACE
    s = np.sum(D * direc(205, 40), -1)
    wide = np.degrees(np.arcsin(np.clip(s, -1, 1))) + warp[..., 1] * 7
    along = np.sum(D * direc(286, 9), -1)
    band = np.exp(-(wide / 9.5) ** 2) * (0.42 + 0.95 * fbm(P * 5, 5, 61)) * (0.55 + 0.5 * np.clip(along, 0, 1))
    core = np.exp(-(wide / 4.6) ** 2) * (0.10 + 0.95 * sstep(0.35, 1.0, along)) * (0.70 + 0.6 * fbm(P * 7, 4, 62))
    dust = sstep(0.12, 0.74, fbm(P * 6.3 + 5, 6, 63, 0.52, ridged=True) - 0.030 * np.abs(wide + 1.5)) * np.exp(-(wide / 9) ** 2)
    return np.clip(band, 0, 1), np.clip(core, 0, 1), dust


def _dark(_):
    P = _SPACE[5]
    return fbm(P * 2.2, 4, 31), fbm(P * 2.6 + 40, 6, 71, 0.55)


def _job(j):
    return globals()[j[0]](j[1])


def screen(img, light):
    return 255 - (255 - np.clip(img, 0, 255)) * (255 - np.clip(light, 0, 255)) / 255


def make_dome():
    global _SPACE
    _SPACE = _space()
    AZ, EL, D, warp, fine, P = _SPACE
    with Pool(4) as pool:
        res = pool.map(_job, [("_band", 0), ("_dark", 0)] + [("_cloud", i) for i in range(len(CLOUDS))], 1)
    (band, core, dust), (deep, smoke), clouds = res[0], res[1], res[2:]

    # deep space: never quite black, bluer up high, violet lower down
    base = ramp(EL / 90, [(0, (44, 14, 92)), (0.16, (30, 11, 74)), (0.45, (19, 8, 54)), (1, (11, 5, 38))])
    img = base * (0.80 + 0.6 * deep)[..., None]
    heat = np.zeros(AZ.shape)
    for c, x in zip(CLOUDS, clouds):
        img = screen(img, ramp(x, c[4]))
        heat += x
    # the Milky Way: a tilted band of dust and packed stars, its bright heart in the west
    light = band[..., None] * np.array([112, 58, 190]) + core[..., None] * np.array([255, 178, 206])
    img = screen(img, light * (1 - 0.85 * dust)[..., None])
    murk = np.array([20, 7, 52.0])                                               # lanes of dust, and dark smoke in front of it all
    img += (murk - img) * (0.62 * dust)[..., None]
    img += (murk - img) * (0.58 * sstep(0.08, 0.55, smoke) * sstep(0.02, 0.4, heat))[..., None]

    # the brightest clouds keep their color instead of going white
    lum = img @ np.array([0.34, 0.50, 0.16])
    over_ = np.clip((lum - 92) / 100, 0, 1)[..., None]
    img *= (np.where(lum > 92, 92 + (lum - 92) * 0.60, lum) / np.maximum(lum, 1))[..., None]
    img = np.clip(img * (1 + over_ * np.array([0.16, -0.24, 0.26])), 0, 255)

    # star dust: thousands of tiny suns, thickest in the band and round the clouds
    dens = (0.008 + 0.05 * band + 0.006 * np.clip(heat, 0, 1)) * (np.cos(np.radians(EL)) * 0.96 + 0.04)
    hit = RNG.random(AZ.shape) < dens
    mag = RNG.random(AZ.shape) ** 3.6
    tint = np.array([(255, 246, 255), (214, 220, 255), (255, 214, 240), (200, 240, 255), (255, 232, 196)])[RNG.integers(0, 5, AZ.shape)]
    img = np.where(hit[..., None], np.maximum(img, img * 0.5 + tint * (0.24 + 0.70 * mag)[..., None]), img)

    # far galaxies: little tilted smudges
    for _ in range(22):
        a, e = RNG.uniform(0, 360), RNG.uniform(8, 62)
        L, W, t = RNG.uniform(1.3, 3.0), RNG.uniform(0.45, 1.0), RNG.uniform(0, np.pi)
        da = ((AZ - a + 180) % 360 - 180) * np.cos(np.radians(e)); de = EL - e
        u, v = da * np.cos(t) + de * np.sin(t), -da * np.sin(t) + de * np.cos(t)
        d = np.sqrt((u / L) ** 2 + (v / W) ** 2)
        k = np.clip(np.exp(-d * d * 2.2) * 0.5 + np.exp(-d * d * 14) * 0.6, 0, 1)[..., None]
        img = screen(img, np.array([(255, 200, 236), (196, 208, 255), (255, 226, 190)][RNG.integers(0, 3)]) * k)
    return np.clip(img, 0, 255)


# ---------------------------------------------------------------- the horizon
def make_ridge():
    """Crystal mountains in three depths, far (misty, violet) to near (indigo, lit veins), all the way round.
    Painted 2 x as big across and up; a row is only 0.6 as tall on screen as a column is wide (celsky.c RIDGE_*).
    Every crystal and peak has a lit side, a dark side and a bright edge."""
    k = 2
    W, H = RIDGE_W * k, RIDGE_H * k
    img = np.zeros((H, W, 4))
    rg = np.random.default_rng(5151)
    Y, X = np.mgrid[0:H, 0:W].astype(np.float32)
    n = fbm(np.stack([np.cos(X / W * 2 * np.pi) * 9, np.sin(X / W * 2 * np.pi) * 9, Y / H * 3.5], -1), 5, 201)

    def shard(cx, top, base, half, lean, lit, dark, edge, vein, glow):
        x0, x1 = int(cx - half * 2 - abs(lean) - 2), int(cx + half * 2 + abs(lean) + 2)
        xs = np.arange(x0, x1)
        y = np.arange(H, dtype=np.float32)[:, None]
        t = np.clip((y - top) / max(base - top, 1), 0, 1)                         # 0 at the tip .. 1 at the foot
        shoulder = 0.24
        wide = np.where(t < shoulder, t / shoulder, 1.0 + 0.12 * (t - shoulder)) * half
        mid = cx + lean * (1 - t)
        d = xs[None, :] - mid
        cov = np.clip(wide - np.abs(d) + 0.5, 0, 1) * (y >= top)
        ridge = -0.18 * half + 0.10 * half * np.sin(t * 7)                        # where the two faces meet
        left = d < ridge
        q = xs % W
        tone = 0.88 + 0.22 * n[:, q] - 0.10 * (np.floor((y + d * 0.7) / (half * 1.5 + 6)) % 2)
        col = np.where(left[..., None], lit, dark) * tone[..., None]
        fade = np.clip(t * 1.15, 0, 1)[..., None]                                  # the foot sinks in the mist
        col = col + (np.array(glow) - col) * fade ** 2.2 * 0.55
        rim = np.exp(-((np.abs(d) - wide + 1.0) / 1.0) ** 2) * (d < 0) * (1 - 0.7 * t)
        crest = np.exp(-((d - ridge) / 0.9) ** 2) * (1 - 0.8 * t)
        col = screen(col, np.array(edge) * np.clip(0.75 * rim + 0.55 * crest, 0, 1)[..., None])
        if vein is not None:                                                      # light inside
            f = np.exp(-((d - ridge * 0.2 - half * 0.25 * np.sin(y * 0.13 + cx)) / (0.10 * half + 0.8)) ** 2) * sstep(0.05, 0.3, t) * (1 - sstep(0.55, 0.95, t))
            col = screen(col, np.array(vein) * (f * 0.85)[..., None])
        part = img[:, q]
        a = cov[..., None]
        part[..., :3] = col * a + part[..., :3] * (1 - a)
        part[..., 3:] = 255 * a + part[..., 3:] * (1 - a)
        img[:, q] = part

    def ground(level, rough, seed, top, bottom):
        a = X[0] / W * 2 * np.pi
        h = level + rough * fbm(np.stack([np.cos(a) * 5, np.sin(a) * 5, a * 0], -1), 5, seed)
        a = np.clip(Y - h + 0.5, 0, 1)
        t = np.clip((Y - h) / (H - level), 0, 1)[..., None]
        col = (np.array(top) + (np.array(bottom) - np.array(top)) * t) * (0.92 + 0.25 * n[..., None])
        over(img, col, a)
        return h

    def clusters(num, base, tall, wide, cols, edge, veins, glow, step):
        for i in range(num):
            cx = (i + rg.uniform(0.15, 0.85)) / num * W
            big = rg.random() ** 1.6
            for j in sorted(range(rg.integers(3, 7)), key=lambda _: rg.random()):
                off = rg.uniform(-1, 1)
                hgt = (tall * (0.38 + 0.62 * big)) * (1 - 0.55 * abs(off)) * rg.uniform(0.7, 1.05)
                half = wide * (0.55 + 0.6 * big) * rg.uniform(0.5, 1.0) * (1 - 0.35 * abs(off))
                c = cols[rg.integers(0, len(cols))]
                v = veins[rg.integers(0, len(veins))] if veins and rg.random() < 0.55 else None
                shard(cx + off * wide * 2.6, base - hgt, H, half, off * hgt * 0.22, np.array(c[0]), np.array(c[1]), edge, v, glow)

    def peaks(num, base, tall, half, lit, dark, mist, cap, seed):
        """Whole mountains: jagged triangles of rock, split by a crooked crest, the highest with starlight on top"""
        order = list(range(num))
        rg.shuffle(order)
        for i in order:
            cx, big = (i + rg.uniform(0.1, 0.9)) / num * W, rg.uniform(0.45, 1.0)
            hgt, hw = tall * big, half * (0.6 + 0.5 * big) * rg.uniform(0.85, 1.2)
            xs = np.arange(int(cx - hw * 1.1), int(cx + hw * 1.1))
            y = np.arange(H, dtype=np.float32)[:, None]
            top = base - hgt
            t = (y - top) / hgt
            zig = fbm(np.stack([y / 17, y * 0 + i * 9.0, y * 0], -1), 4, seed)
            crest = cx + zig * hw * 0.26 * np.clip(t, 0, 1) + hw * 0.10 * t
            d = xs[None, :] - crest
            jag = fbm(np.stack([xs / 15, xs * 0 + i * 5.0, xs * 0], -1), 4, seed + 1)[None, :] * 13
            left = d < 0
            surf = top + np.abs(xs[None, :] - cx) / hw * hgt * (0.92 + 0.2 * np.abs(xs[None, :] - cx) / hw) + jag * np.clip(np.abs(xs[None, :] - cx) / 14, 0, 1)
            cov = np.clip(y - surf + 0.5, 0, 1)
            q = xs % W
            spur = fbm(np.stack([(d / hw * 5 + t * 1.6) * np.ones_like(d), t * 2.2 * np.ones_like(d), np.zeros_like(d) + i * 3.0], -1), 4, seed + 2, ridged=True)
            tone = np.where(left, 0.92, 0.95) + 0.36 * (spur - 0.45)                                    # spurs and gullies
            tone = np.floor(tone * 9 + 0.5) / 9
            col = np.where(left[..., None], lit, dark) * tone[..., None]
            if cap is not None and big > 0.62:
                k = sstep(0.36, 0.10, t + 0.10 * spur - 0.05 + 0.10 * ~left) * np.where(left, 1.0, 0.45)
                col = col + (np.array(cap) - col) * (k * 0.85)[..., None]
            col = col + (np.array(mist) - col) * (np.clip(t, 0, 1) ** 1.7 * 0.72)[..., None]
            rim = np.exp(-((y - surf - 1.0) / 1.0) ** 2) * left
            col = screen(col, np.array([220, 170, 255]) * (rim * 0.42 * (1 - np.clip(t, 0, 1)))[..., None])
            part = img[:, q]
            part[..., :3] = col * cov[..., None] + part[..., :3] * (1 - cov[..., None])
            part[..., 3:] = 255 * cov[..., None] + part[..., 3:] * (1 - cov[..., None])
            img[:, q] = part

    peaks(15, 214, 150, 92, np.array((112, 70, 200)), np.array((76, 44, 160)), (130, 72, 198), (236, 190, 255), 231)
    peaks(17, 228, 112, 74, np.array((86, 42, 176)), np.array((46, 21, 116)), (92, 42, 164), (255, 160, 236), 241)
    clusters(16, 228, 132, 11, [((104, 52, 196), (54, 24, 128)), ((146, 50, 184), (76, 22, 122)), ((66, 60, 206), (34, 28, 132))], (232, 184, 255),
             [(255, 120, 230), (110, 220, 255), (190, 130, 255)], (92, 42, 160), 0)
    ground(224, 16, 212, (66, 30, 134), (70, 32, 138))
    clusters(30, 247, 74, 7, [((72, 34, 150), (32, 13, 84)), ((104, 30, 136), (46, 12, 84)), ((44, 44, 158), (22, 18, 92))], (224, 170, 255),
             [(255, 140, 235), (120, 235, 255), (255, 214, 140)], (44, 18, 98), 0)
    ground(243, 9, 213, (38, 16, 92), (34, 14, 86))
    # lights among the near rocks, and islands adrift over the far peaks
    for _ in range(150):
        x, y = rg.integers(0, W), rg.integers(236, H - 4)
        c = [(255, 226, 150), (150, 236, 255), (255, 170, 240)][rg.integers(0, 3)]
        img[y:y + 2, x:x + 2, :3] = c
    for i in range(8):
        cx, cy, half = (i + rg.uniform(0.2, 0.8)) / 8 * W, rg.uniform(34, 70), rg.uniform(10, 25)
        q = np.arange(int(cx - half), int(cx + half) + 1)
        d = (q - cx) / half
        rockn = fbm(np.stack([d * 2.6, d * 0 + i * 7.0, d * 0], -1), 3, 221)
        deep = np.clip(1 - np.abs(d) ** 1.25, 0, 1) * half * 1.7 * (0.95 + 0.7 * rockn)
        mound = np.sqrt(np.clip(1 - d * d, 0, 1)) * half * 0.42 + rockn * 3
        for x, dp, up, dd in zip(q % W, deep, mound, d):
            y0, y1 = int(cy - max(up, 1)), int(cy + max(dp, 1))
            t = (np.arange(y0, y1) - cy) / max(dp, 1)
            side = 1.1 if dd < -0.15 + 0.25 * np.sin(i) else 0.70
            col = np.where(t[:, None] < 0.05, np.array([156, 86, 226]) * (1.0 if dd < 0.2 else 0.8), np.array([112, 66, 180]) * (1.0 - 0.55 * np.clip(t, 0, 1)[:, None]) * side)
            col = col * (0.88 + 0.35 * n[y0:y1, x][:, None])
            col[:2] = (226, 170, 255)
            img[y0:y1, x] = np.concatenate([col, np.full((y1 - y0, 1), 255.0)], -1)
        for j in range(rg.integers(2, 4)):                                        # crystals on top
            off = rg.uniform(-0.5, 0.5)
            foot = int(cy - half * 0.30)
            save = img[foot:].copy()
            shard(cx + off * half, foot - half * rg.uniform(1.0, 2.6) * (1 - 0.7 * abs(off)), foot + 2, half * rg.uniform(0.10, 0.18), off * 5, np.array((150, 214, 255)) if j & 1 else np.array((240, 150, 250)),
                  np.array((84, 104, 226)) if j & 1 else np.array((146, 66, 210)), (255, 240, 255), None, (150, 90, 220))
            img[foot:] = save
    return img.reshape(RIDGE_H, k, RIDGE_W, k, 4).mean((1, 3))


def make_wisps():
    """Tiles both ways: noise on a 4D torus is overkill, so blend the two ends instead."""
    y, x = np.meshgrid(np.arange(WISP_H) / WISP_H, np.arange(WISP_W) / WISP_W, indexing="ij")
    a, b = x * 2 * np.pi, y * 2 * np.pi
    P = np.stack([np.cos(a) * 1.5 + np.cos(b) * 0.9, np.sin(a) * 1.5 + np.sin(b) * 0.9, np.cos(b) * 0.9 - np.sin(a) * 0.4 + np.sin(b)], -1)
    n = fbm(P + 0.35 * np.stack([fbm(P * 1.4 + k * 5, 3, 81 + k) for k in range(3)], -1), 4, 85, 0.5)
    lo, hi = np.percentile(n, 2), np.percentile(n, 98)
    return np.clip((n - lo) / (hi - lo), 0, 1) * 255


# ---------------------------------------------------------------- things in the sky
# name -> (x, y, w, h) in the sheet. celsky.c reads these from celsky_data.h.
SPRITES = {
    "GIANT": (0, 0, 176, 120), "GALAXY": (176, 0, 128, 128), "HOLE": (304, 0, 128, 88), "SUN": (432, 0, 80, 80),
    "MOON": (432, 80, 56, 56), "ICE": (304, 88, 64, 64), "EMBER": (368, 88, 48, 48), "COMET": (176, 128, 112, 24),
    "ROCK0": (0, 120, 24, 24), "ROCK1": (24, 120, 24, 24), "ROCK2": (48, 120, 24, 24), "ROCK3": (72, 120, 24, 24),
    "DOT": (96, 120, 8, 8), "SPARK": (104, 120, 16, 16), "FLARE": (120, 120, 32, 32), "ORB": (152, 120, 16, 16),
    "SWIRL": (0, 144, 32, 32), "TINY": (32, 144, 24, 24),
}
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


def giant(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R, tilt, flat = 39.0, -0.34, 0.27
    c, s = np.cos(tilt), np.sin(tilt)
    u, v = X * c + Y * s, (-X * s + Y * c) / flat                                 # the rings' own plane
    rho = np.sqrt(u * u + v * v) / R
    lane = 0.5 + 0.5 * np.sin(rho * 41) * 0.55 + 0.45 * fbm(np.stack([rho * 9, rho * 0, rho * 0], -1), 4, 101)
    ring = sstep(1.28, 1.36, rho) * (1 - sstep(2.12, 2.20, rho)) * (0.40 + 0.62 * np.clip(lane, 0, 1))
    ring *= 1 - 0.92 * np.exp(-((rho - 1.79) / 0.030) ** 2) - 0.6 * np.exp(-((rho - 1.50) / 0.018) ** 2)
    rcol = ramp(np.clip((rho - 1.3) / 0.9 + 0.08 * lane, 0, 1), [(0, (128, 74, 190)), (0.35, (236, 176, 240)), (0.55, (255, 224, 204)), (0.8, (206, 140, 236)), (1, (120, 84, 214))])
    back = (Y * c - X * s) > 0
    # its shadow falls across the rings: a ring's point in space, and how far it is from the line through the ball
    up = np.sqrt(1 - flat * flat)
    pt = np.stack([u * c - v * s * flat, u * s + v * c * flat, -v * up], -1)
    t = pt @ SUNDIR
    dark = (t < 0) * (1 - sstep(R * 0.90, R * 1.03, np.linalg.norm(pt - t[..., None] * SUNDIR, axis=-1)))
    sx, sy = SUNDIR[0], SUNDIR[1]
    rcol = rcol * (1 - 0.86 * dark)[..., None]
    over(img, rcol, ring * back)
    halo = np.sqrt(X * X + Y * Y) / R
    add(img, (150, 70, 255), 0.55 * np.exp(-np.clip(halo - 1, 0, 9) * 5.5) * (0.35 + 0.65 * sstep(-0.9, 0.9, (X * sx + Y * sy) / R)))
    cov, N, Q = ball(X, Y, 0, 0, R, tilt, 0.6)
    turb = np.stack([fbm(Q * [2.0, 7.0, 2.0] + k * 7, 4, 103 + k) for k in range(2)], -1)
    lat = Q[..., 1] + 0.055 * turb[..., 0] + 0.02 * np.sin(Q[..., 0] * 9 + turb[..., 1] * 5)
    bands = 0.5 + 0.5 * np.sin(lat * 17 + 1.7 * np.sin(lat * 6)) * 0.8 + 0.35 * fbm(np.stack([Q[..., 0] * 2.5, lat * 20, Q[..., 2] * 2.5], -1), 5, 105, 0.6)
    col = ramp(np.clip(bands, 0, 1), [(0, (92, 34, 160)), (0.3, (170, 64, 196)), (0.55, (238, 128, 206)), (0.78, (255, 196, 214)), (1, (255, 236, 226))])
    eye = np.sqrt(((Q[..., 0] + 0.42) / 0.25) ** 2 + ((Q[..., 1] - 0.34) / 0.11) ** 2 + (Q[..., 2] < 0) * 9)          # a great storm
    col += (np.array([120, 236, 255]) - col) * (np.clip(1.1 - eye, 0, 1) * (0.65 + 0.35 * np.sin(eye * 16)))[..., None]
    lit = shade(N, 0.05, 0.12)
    # the rings' shadow on the ball
    k = (N[..., 1] * c - N[..., 0] * s)
    rs = np.exp(-((k - 0.20 - 0.10 * N[..., 2]) / 0.055) ** 2)
    lit = lit * (1 - 0.55 * rs)
    col = col * lit[..., None] * 1.12 + np.array([44, 12, 96]) * (1 - lit)[..., None] * 0.75
    rim = (1 - N[..., 2]) ** 2.4 * (0.25 + 0.75 * np.clip(N @ SUNDIR + 0.35, 0, 1))
    col = screen(col, np.array([190, 150, 255]) * rim[..., None])
    over(img, col, cov)
    over(img, rcol, ring * ~back)
    return img


def galaxy(w, h):
    """Face on; celsky.c lays it down and turns it"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2), np.arctan2(Y, X)
    P = np.stack([X / 13, Y / 13, X * 0], -1)
    n1, n2 = fbm(P, 5, 111, 0.6), fbm(P * 1.7 + 9, 5, 112, 0.6, ridged=True)
    ph = a * 2 - np.log(r + 0.045) * 4.4 + n1 * 0.9
    arm = (0.5 + 0.5 * np.cos(ph)) ** 2.0
    arm2 = (0.5 + 0.5 * np.cos(ph * 1.0 + 2.5)) ** 5
    out = np.clip(1 - r, 0, 1) ** 0.95 * sstep(0.0, 0.14, r)
    dens = out * (0.10 + 1.0 * arm * (0.60 + 0.75 * n2) + 0.30 * arm2)
    dens *= 1 - 0.55 * sstep(0.25, 0.7, n2) * (0.5 + 0.5 * np.cos(ph + 0.95)) ** 3
    col = ramp(r + 0.10 * n1, [(0, (255, 226, 206)), (0.22, (255, 158, 214)), (0.45, (190, 104, 255)), (0.75, (98, 98, 255)), (1, (60, 60, 200))])
    add(img, col, np.clip(dens * 1.25, 0, 1.1), 0.30)
    knots = sstep(0.50, 0.75, fbm(P * 2.6 + 3, 3, 113)) * arm * out
    add(img, (255, 120, 210), knots * 1.6)
    add(img, (255, 214, 232), 0.95 * np.exp(-(r / 0.13) ** 2) + 0.42 * np.exp(-(r / 0.30) ** 2), 0.8)
    q = RNG.random((h, w)).repeat(SS, 0).repeat(SS, 1)
    add(img, (236, 230, 255), (q > 0.962) * np.clip(out * (0.30 + arm), 0, 1) * 0.95)
    return img


def hole(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R, tilt = 14.5, 0.20
    c, s = np.cos(tilt), np.sin(tilt)
    x, y = (X * c + Y * s) / R, (-X * s + Y * c) / R
    r, a = np.hypot(x, y), np.arctan2(y, x)
    HOT = [(0, (0, 0, 0)), (0.25, (96, 20, 170)), (0.5, (226, 54, 190)), (0.75, (255, 158, 160)), (1, (255, 246, 226))]
    beam = 1.0 - 0.42 * x / (np.abs(x) + 1.2)                                    # the side turning toward you is brighter
    add(img, (124, 40, 230), 0.50 * np.exp(-np.clip(r - 1, 0, 9) * 0.95) * (1 - sstep(2.0, 2.95, r)), 0.3)
    # light from the far side of the disk, bent up and round
    n = fbm(np.stack([np.cos(a) * 2, np.sin(a) * 2, r * 7], -1), 4, 121)
    arc = np.exp(-((r - 1.42) / 0.26) ** 2) * (0.74 + 0.4 * n) * (0.42 + 0.58 * sstep(-0.6, 0.6, y))
    add(img, ramp(np.clip(arc * beam, 0, 1), HOT), np.clip(arc * beam * 1.35, 0, 1), 0.9)
    over(img, np.array([3.0, 0, 8]), sstep(0.03, -0.03, r - 1.06))
    add(img, (255, 226, 236), np.exp(-((r - 1.10) / 0.055) ** 2) * beam * 0.95)
    # the disk itself, across the front
    rho = np.hypot(x, y / 0.135)
    n = fbm(np.stack([x * 0.8, y * 5, rho * 4.5], -1), 5, 122, 0.6)
    disk = sstep(1.30, 1.62, rho) * np.clip(1 - (rho - 1.6) / 2.55, 0, 1) ** 1.25 * (0.80 + 0.55 * n)
    front = (y < 0.02) | (r > 1.06)
    d = np.clip(disk * beam * 1.25, 0, 1) * front
    over(img, ramp(d ** 0.85, HOT), np.clip(d * 1.7, 0, 1))
    add(img, (255, 190, 220), 0.5 * np.exp(-(y / 0.13) ** 2) * np.exp(-(x / 2.4) ** 2) * (np.abs(x) > 1.0))
    return img


def corona(w, h):
    """The Celestial sun: a young white star"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2), np.arctan2(Y, X)
    edge = 1 - sstep(0.72, 1.0, r)
    fl = fbm(np.stack([np.cos(a) * 3.2, np.sin(a) * 3.2, r * 1.3], -1), 4, 131)
    add(img, (178, 84, 255), edge * 0.80 * np.exp(-r * 3.0) * (0.9 + 0.7 * fl), 0.3)
    add(img, (255, 150, 214), edge * 1.15 * np.exp(-r * 5.4) * (0.9 + 0.5 * fl), 0.5)
    for k in range(8):                                                            # four long rays, four short
        t = k * np.pi / 4
        u, v = X * np.cos(t) + Y * np.sin(t), -X * np.sin(t) + Y * np.cos(t)
        L = 36 if k % 2 == 0 else 21
        add(img, (255, 220, 244), (u > 0) * np.clip(1 - u / L, 0, 1) ** 1.6 * np.exp(-(v / (0.55 + 1.7 * np.clip(1 - u / L, 0, 1))) ** 2) * 0.9)
    add(img, (255, 236, 214), 1.2 * np.exp(-(r / 0.29) ** 4), 1.0)
    over(img, np.array([255, 252, 246.0]), sstep(0.27, 0.23, r))
    return img


def moon(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R = 21.0
    r = np.hypot(X, Y) / R
    add(img, (190, 130, 255), 0.55 * np.exp(-np.clip(r - 1, 0, 9) * 6.5) * (1 - sstep(1.18, 1.32, r)), 0.2)
    cov, N, Q = ball(X, Y, 0, 0, R)
    sea = sstep(0.02, 0.30, fbm(Q * 1.7 + 4, 5, 141))
    v = 236 - 58 * sea + 18 * fbm(Q * 7, 4, 142)
    rg = np.random.default_rng(77)
    for _ in range(26):                                                           # craters, with a bright lip
        c = rg.normal(size=3); c[2] = abs(c[2]) + 0.15; c /= np.linalg.norm(c)
        cr = rg.uniform(0.05, 0.20)
        d = np.arccos(np.clip(Q @ c, -1, 1)) / cr
        side = np.sum((Q - c) * SUNDIR, -1) / cr
        v = v * (1 - 0.18 * (d < 0.85) * (1 + side)) + 26 * np.exp(-((d - 0.98) / 0.14) ** 2) * (0.6 - side)
        if cr > 0.15:
            v += 16 * np.exp(-((d - 1) / 1.2) ** 2) * (np.sin(np.arctan2(Q[..., 1] - c[1], Q[..., 0] - c[0]) * 11) > 0.55) * (d > 1)
    lit = 0.62 + 0.38 * sstep(-0.35, 0.9, N @ SUNDIR)
    col = np.clip(v, 0, 255)[..., None] / 255 * np.array([255, 240, 255]) * lit[..., None]
    col = col + np.array([70, 26, 120]) * (1 - lit)[..., None] * 0.6
    over(img, col, cov)
    return img


def ice(w, h):
    """A teal world, only its edge in the light, with a moonlet"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R = 23.0
    r = np.hypot(X, Y) / R
    add(img, (70, 190, 255), 0.75 * np.exp(-np.clip(r - 1, 0, 9) * 9) * sstep(-0.2, 0.9, (X * SUNDIR[0] + Y * SUNDIR[1]) / R), 0.2)
    cov, N, Q = ball(X, Y, 0, 0, R, 0.4, 0.3)
    n = fbm(Q * 2.2 + fbm(Q * 3, 3, 151)[..., None] * 0.6, 6, 152, 0.55)
    col = ramp(n * 0.9 + 0.45, [(0, (24, 40, 140)), (0.35, (34, 100, 200)), (0.55, (70, 196, 226)), (0.75, (170, 246, 240)), (1, (250, 255, 255))])
    L = np.array([-0.80, 0.52, 0.10]); L /= np.linalg.norm(L)
    lit = sstep(-0.10, 0.75, N @ L)
    col = col * (0.05 + 1.05 * lit)[..., None] + np.array([26, 10, 74]) * (1 - lit)[..., None] * 0.9
    col = screen(col, np.array([120, 220, 255]) * ((1 - N[..., 2]) ** 2.2 * lit)[..., None])
    over(img, col, cov)
    cov, N, Q = ball(X, Y, 26, -17, 4.2)
    lit = sstep(-0.1, 0.8, N @ L)
    over(img, np.array([232, 200, 255]) * (0.12 + 0.95 * lit)[..., None] + np.array([30, 10, 70]) * (1 - lit)[..., None] * 0.6, cov)
    return img


def ember(w, h):
    """A small dark world, cracked open: light in the cracks"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R = 17.0
    r = np.hypot(X, Y) / R
    add(img, (255, 70, 180), 0.50 * np.exp(-np.clip(r - 1, 0, 9) * 7) * (1 - sstep(1.25, 1.4, r)), 0.2)
    cov, N, Q = ball(X, Y, 0, 0, R, -0.3)
    rock = 0.5 + 0.5 * fbm(Q * 3, 5, 161)
    lit = shade(N, 0.10)
    col = (np.array([70, 34, 104]) + np.array([96, 66, 116]) * rock[..., None]) * lit[..., None] * 1.2 + np.array([20, 6, 46]) * (1 - lit)[..., None]
    crack = sstep(0.62, 0.90, fbm(Q * 2.1 + 2, 4, 162, 0.5, ridged=True))
    col = screen(col, ramp(crack, [(0, (0, 0, 0)), (0.4, (200, 24, 130)), (0.75, (255, 110, 150)), (1, (255, 232, 200))]))
    over(img, col, cov)
    return img


def comet(w, h):
    """Head on the right"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    x = (w / 2 - 9 - X) / (w - 16)                                                # 0 at the head .. 1 at the tail's end
    t = np.clip(x, 0, 1)
    n = fbm(np.stack([X / 22, Y / 1.7, X * 0], -1), 4, 171)
    wide = 1.0 + 6.5 * t ** 0.8
    add(img, (120, 90, 255), (x > 0) * (1 - t) ** 1.5 * np.exp(-((Y - 2.4 * t * t * 3) / wide) ** 2) * (0.75 + 0.6 * n) * 1.05)
    add(img, (150, 226, 255), (x > 0) * (1 - t) ** 2.1 * np.exp(-((Y + 1.5 * t) / (0.9 + 1.8 * t)) ** 2) * 1.1)
    d = np.hypot(X - (w / 2 - 9), Y)
    add(img, (150, 170, 255), 0.75 * np.exp(-(d / 5.2) ** 2))
    add(img, (255, 255, 255), 1.2 * np.exp(-(d / 2.3) ** 2), 0.6)
    return img


def rock(w, h, k):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    x, y = X / 8.6, Y / 8.6
    a = np.arctan2(y, x)
    r = np.hypot(x * (0.86 + 0.1 * k), y * (1.24 - 0.09 * k))
    edge = 1.0 + 0.30 * fbm(np.stack([np.cos(a) * 1.3, np.sin(a) * 1.3, a * 0 + k * 3], -1), 3, 181)
    q = np.clip(r / edge, 0, 1)
    P = np.stack([x * 1.6, y * 1.6, np.sqrt(1 - q * q) * 1.6 + k * 5], -1)
    e = 0.06
    f = lambda p: np.floor(fbm(p, 3, 182 + k) * 6) / 6 + 0.35 * fbm(p * 2.2, 3, 183)     # flat faces
    b = f(P)
    N = np.stack([x + (b - f(P + [e, 0, 0])) * 2.4, y + (b - f(P + [0, e, 0])) * 2.4, np.sqrt(1 - q * q) * 1.1 + 0.05], -1)
    N /= np.linalg.norm(N, axis=-1, keepdims=True)
    lit = shade(N, 0.06, 0.1)
    col = np.array([196, 160, 236]) * lit[..., None] + np.array([40, 14, 86]) * (1 - lit)[..., None]
    gem = sstep(0.36, 0.46, fbm(P * 1.5 + 11, 2, 184 + k))
    col += (np.array([[110, 240, 255], [255, 130, 226], [180, 130, 255], [120, 255, 236]][k]) * (0.6 + 0.4 * lit)[..., None] - col) * gem[..., None]
    over(img, col, np.clip((edge - r) * 8.6 + 0.5, 0, 1))
    return img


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


def swirl(w, h):
    """A galaxy small enough to drift through the plaza"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2), np.arctan2(Y, X)
    arm = (0.5 + 0.5 * np.cos(a * 2 - np.log(r + 0.06) * 4.0)) ** 2.2
    k = np.clip(1 - r, 0, 1) ** 1.1 * (0.14 + 1.05 * arm)
    add(img, ramp(r, [(0, (255, 236, 220)), (0.35, (255, 150, 226)), (0.7, (150, 120, 255)), (1, (90, 120, 255))]), k * 1.15)
    add(img, (255, 240, 236), 1.1 * np.exp(-(r / 0.17) ** 2))
    return img


def tiny(w, h):
    """A ringed planet the size of a lantern"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    u, v = X * 0.94 - Y * 0.34, (X * 0.34 + Y * 0.94) / 0.30
    rho = np.hypot(u, v)
    ring = sstep(7.4, 8.2, rho) * (1 - sstep(10.4, 11.2, rho))
    back = X * 0.34 + Y * 0.94 > 0
    over(img, np.array([255, 214, 130.0]), ring * back)
    cov, N, _ = ball(X, Y, 0, 0, 5.6)
    b = 0.5 + 0.5 * np.sin((Y * 0.94 + X * 0.34) * 1.5)
    col = ramp(b, [(0, (150, 70, 230)), (1, (250, 160, 236))]) * shade(N, 0.35)[..., None] * 1.15
    over(img, col, cov)
    over(img, np.array([255, 230, 160.0]), ring * ~back)
    return img


def make_sprites():
    sheet = np.zeros((SPR_H, SPR_W, 4))
    paint = {"GIANT": giant, "GALAXY": galaxy, "HOLE": hole, "SUN": corona, "MOON": moon, "ICE": ice, "EMBER": ember, "COMET": comet,
             "DOT": lambda w, h: glint(w, h, 1.35, 0), "SPARK": lambda w, h: glint(w, h, 1.5, 7), "FLARE": lambda w, h: glint(w, h, 2.1, 15, 6),
             "ORB": orb, "SWIRL": swirl, "TINY": tiny}
    for name, (x, y, w, h) in SPRITES.items():
        f = paint.get(name) or (lambda w, h, k=int(name[-1]): rock(w, h, k))
        p = np.clip(shrink(f(w, h)), 0, 255)
        p[0, :] = p[-1, :] = 0; p[:, 0] = p[:, -1] = 0                            # nothing bleeds into the neighbours
        sheet[y:y + h, x:x + w] = p
    return sheet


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
    return pal, idx.reshape(h, w)


def pack(idx):
    """Bytes; color 0 comes with how many of it follow each other (1..255)"""
    out, flat, i = bytearray(), idx.ravel().astype(np.uint8).tobytes(), 0
    while i < len(flat):
        if flat[i]:
            j = flat.find(0, i)
            j = len(flat) if j < 0 else j
            out += flat[i:j]
        else:
            j = i
            while j < len(flat) and j - i < 255 and flat[j] == 0:
                j += 1
            out += bytes((0, j - i))
        i = j
    return bytes(out)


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


def emit(path, pics):
    head = "// GENERATED by tools/celsky_gen.py: the Celestial World's sky, painted there. Don't edit.\n"
    with open(path, "w") as f:
        f.write(head + '#include "celsky_data.h"\n\n')
        for name, (pal, idx) in pics.items():
            data = pack(idx)
            data += bytes(-len(data) % 8)
            f.write("static const uint32_t %s_pal[256] = {\n" % name)
            c = [(int(p[0]) << 24 | int(p[1]) << 16 | int(p[2]) << 8 | (int(p[3]) if len(p) > 3 else 255)) for p in np.round(pal).astype(int)]
            c += [0] * (256 - len(c))
            for i in range(0, 256, 12):
                f.write(" " + ",".join("0x%08x" % v for v in c[i:i + 12]) + ",\n")
            words = np.frombuffer(data, "<u8")
            f.write("};\nstatic const uint64_t %s_px[%d] = {\n" % (name, len(words)))
            for i in range(0, len(words), 8):
                f.write(",".join("0x%x" % v for v in words[i:i + 8]) + ",\n")
            f.write("};\n")
        f.write("const CelSkyPic CEL_SKY_PIC[CSKY_PICS] = {\n")
        for name, (pal, idx) in pics.items():
            f.write("    { %s_pal, (const unsigned char*)%s_px, %d, %d },\n" % (name, name, idx.shape[1], idx.shape[0]))
        f.write("};\n")
    with open(os.path.splitext(path)[0] + ".h", "w") as f:
        f.write(head + "#pragma once\n#include <stdint.h>\n\nenum { CSKY_DOME, CSKY_RIDGE, CSKY_SPRITES, CSKY_WISPS, CSKY_PICS };\n"
                "typedef struct { const uint32_t* pal; const unsigned char* px; int w, h; } CelSkyPic;    // pal: 0xRRGGBBAA; px: see celSkyUnpack\n"
                "extern const CelSkyPic CEL_SKY_PIC[CSKY_PICS];\n\n// Where each thing is in SPRITES: x, y, w, h (row 0 = top)\n")
        for name, r in SPRITES.items():
            f.write("#define CSP_%-7s %d, %d, %d, %d\n" % ((name,) + r))


def main():
    from PIL import Image
    pool = Pool(4)
    jobs = {"ridge": pool.apply_async(make_ridge), "sprites": pool.apply_async(make_sprites), "wisps": pool.apply_async(make_wisps)}
    dome = make_dome()
    ridge, sprites, wisps = (jobs[k].get() for k in ("ridge", "sprites", "wisps"))
    q = {"dome": pool.apply_async(quantize, (dome, snap565, 0.9)), "ridge": pool.apply_async(quantize, (unmultiply(ridge), snap8, 0.5)),
         "sprites": pool.apply_async(quantize, (sprites, snap8, 0.7))}
    pics = {k: v.get() for k, v in q.items()}
    g = np.clip(np.round(wisps), 1, 255).astype(int)
    pics["wisps"] = (np.repeat(np.arange(256)[:, None], 3, 1), g)
    emit(sys.argv[1], pics)
    if len(sys.argv) > 2:                                                         # what the game will show, over a plain color
        for k, (pal, idx) in pics.items():
            p = pal[idx]
            if p.shape[-1] == 4:
                a = p[..., 3:] / 255
                p = p[..., :3] * (a if k == "ridge" else 1) + np.array([30, 11, 66]) * (1 - a)
            Image.fromarray(np.clip(p, 0, 255).astype(np.uint8)).save("%s/%s.png" % (sys.argv[2], k))


if __name__ == "__main__":
    main()
