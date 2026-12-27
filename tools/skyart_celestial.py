"""The Celestial World's galaxy, for tools/skyart.py: deep purple space all round, crystal mountains, a ringed planet"""
from skyart import *

RNG = np.random.default_rng(4242)


# ---------------------------------------------------------------- the dome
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
    return np.clip(img, 0, 255), []                                              # (its stars: worldsky.c buildStars)


# ---------------------------------------------------------------- the horizon
def make_ridge():
    """Crystal mountains in three depths, far (misty, violet) to near (indigo, lit veins), all the way round.
    Painted 2 x as big across and up; a row is only 0.6 as tall on screen as a column is wide (worldsky.c RIDGE_*).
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
    return unmultiply(img.reshape(RIDGE_H, k, RIDGE_W, k, 4).mean((1, 3)))


# ---------------------------------------------------------------- things in the sky
# name -> (x, y, w, h) in the sheet. worldsky.c reads these from worldsky_data.h.
SPRITES = {**SHARED,
    "GIANT": (0, 0, 176, 120), "GALAXY": (176, 0, 128, 128), "HOLE": (304, 0, 128, 88), "ICE": (304, 88, 64, 64), "EMBER": (368, 88, 48, 48),
    "ROCK0": (0, 120, 24, 24), "ROCK1": (24, 120, 24, 24), "ROCK2": (48, 120, 24, 24), "ROCK3": (72, 120, 24, 24),
    "SWIRL": (0, 144, 32, 32), "TINY": (32, 144, 24, 24),
}
PLAIN_RIDGE = True                                      # nothing on its mountains shines by itself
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
    """Face on; worldsky.c lays it down and turns it"""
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


PAINT = {**STARS, "GIANT": giant, "GALAXY": galaxy, "HOLE": hole, "SUN": corona, "MOON": moon, "ICE": ice, "EMBER": ember, "COMET": comet, "SWIRL": swirl, "TINY": tiny}
for _k in range(4):
    PAINT["ROCK%d" % _k] = lambda w, h, k=_k: rock(w, h, k)
