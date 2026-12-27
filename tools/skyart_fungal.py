"""Fungal's sky, for tools/skyart.py: veils of spores and curling mist, forests of giant mushrooms that glow at night"""
from skyart import *


def make_dome():
    d = Dome()
    rg = np.random.default_rng(91)
    # curling mist: noise folded into itself, in long strands
    w = np.stack([fbm(d.D * 1.3 + 7 * k, 3, 901 + k) for k in range(3)], -1)
    w2 = np.stack([fbm(d.D * 2.4 + w * 1.6 + 5 * k, 3, 905 + k) for k in range(3)], -1)
    P = d.D * np.array([1.2, 3.4, 1.2]) + w * 0.9 + w2 * 0.55
    f = fbm(P * 1.7, 6, 909, 0.52)
    fold = fbm(P * 2.3 + 4, 5, 910, 0.5, ridged=True)
    mist = sstep(-0.02, 0.46, f + 0.12 * np.cos(np.radians(d.EL * 3))) * sstep(12, 26, d.EL) * (1 - 0.55 * sstep(55, 85, d.EL))
    d.cover = 0.80 * mist
    d.light = d.cover * np.clip(0.30 + 0.75 * sstep(0.30, 0.95, fold) + 0.25 * sstep(0.7, 0.0, mist), 0, 1)

    # clouds shaped like caps of mushrooms, their gills in shade
    def cap(az, el, w, h, seed, k=1.0):
        a = d.near(az, el, w * 0.62, h * 0.7, h * 1.2)
        if a is None:
            return
        ix, x, y = a
        n = fbm(np.stack([x / h * 2.2, y / h * 2.2, x * 0 + seed], -1), 4, 915)
        fine = fbm(np.stack([x / h * 6, y / h * 6, x * 0 + seed], -1), 3, 916)
        u = x / (w * 0.5) + 0.05 * n
        dome = np.sqrt(np.clip(1 - u * u, 0, 1))
        v = y / h
        top, low = dome * (0.86 + 0.20 * n), -0.20 * dome ** 0.5 + 0.05 * n
        c = np.clip(np.minimum(top - v, v - low) / 0.10 + 0.30 * fine, 0, 1) * (np.abs(u) < 1)
        lit = 0.52 + 0.46 * sstep(0.0, 0.8, v / np.maximum(top, 0.05)) - 0.18 * u + 0.20 * n
        gill = (v < 0.05 + 0.04 * n)
        lit = np.where(gill, 0.16 + 0.16 * np.cos(u * 40 + 3 * n), lit)
        spots = np.zeros(x.shape)
        r = np.random.default_rng(seed)
        for _ in range(9):
            sx, sy = r.uniform(-0.75, 0.75), r.uniform(0.18, 0.75)
            sy *= np.sqrt(1 - sx * sx)
            rr = r.uniform(0.07, 0.15)
            spots = np.maximum(spots, sstep(1.15, 0.85, np.hypot((u - sx) * w * 0.5 / h, v - sy) / rr))
        lit = np.clip(lit + 0.25 * spots * ~gill, 0, 1)
        c = c * k
        d.light[ix] = d.light[ix] * (1 - c) + lit * c
        d.cover[ix] = 1 - (1 - d.cover[ix]) * (1 - c)
        d.two[ix] = np.maximum(d.two[ix], c * spots * ~gill * 0.75)                 # its spots glow at night
    for i in range(22):
        w_ = rg.uniform(12, 24)
        d.cloud(i * 16.4 + rg.uniform(-5, 5), rg.uniform(7, 14), w_, w_ * rg.uniform(0.18, 0.28), 920 + i, 0.60, puffs=34, rough=0.14, soft=0.2)
    for i, (az, el, w_, h) in enumerate([(22, 20, 32, 12), (68, 31, 24, 9), (108, 22, 38, 14), (152, 33, 26, 9), (196, 21, 34, 13), (240, 30, 28, 10), (282, 20, 40, 15), (330, 32, 26, 9)]):
        cap(az, el, w_, h, 950 + i, 0.92)

    # night: two veils of glowing spores that wind round each other, and more in the mist's folds
    a = np.radians(d.AZ)
    n1, n2 = fbm(d.D * 1.7, 4, 931), fbm(d.D * 1.7 + 9, 4, 932)
    def veil(mid, wide, n):
        t = (d.EL - mid - 15 * n) / wide
        return np.exp(-t * t) * (0.35 + 1.0 * sstep(0.35, 1.0, fold)) * (0.55 + 0.9 * fbm(P * 4, 4, 934))
    spores = lambda dense: (rg.random(d.AZ.shape) < dense * np.cos(np.radians(d.EL))) * (0.30 + 0.70 * rg.random(d.AZ.shape) ** 2)
    v1, v2 = veil(33 + 11 * np.sin(2 * a + 0.6), 8.5, n1), veil(33 - 11 * np.sin(2 * a + 0.6), 7.0, n2)
    d.one = np.clip(0.85 * v1 + spores(0.012 + 0.10 * np.clip(v1, 0, 1)), 0, 1) * sstep(5, 20, d.EL)
    d.two = np.clip(np.maximum(d.two, 1.0 * v2 + spores(0.012 + 0.08 * np.clip(v2, 0, 1))), 0, 1) * sstep(5, 20, d.EL)
    return d.done(0.65), pick_stars(d.cover, 0.6 + 0 * d.EL, 170, 92, (0, 3, 3, 5, 4, 1))


# ---------------------------------------------------------------- the horizon
HUES = {"pink": ((250, 112, 186), (168, 44, 142)), "violet": ((164, 116, 246), (92, 56, 178)), "teal": ((72, 206, 208), (28, 116, 154)), "orange": ((250, 168, 76), (196, 92, 48)),
        "red": ((240, 78, 76), (164, 30, 66)), "lime": ((182, 226, 88), (92, 150, 60)), "blue": ((98, 150, 250), (48, 74, 178))}


def make_ridge():
    L = Land(81)
    rg, W = L.rg, L.W

    def shroom(cx, foot, tall, r, hue, kind, misty=0.0, mist=(96, 116, 158), glow=0.55, bend=0.0):
        """A mushroom `tall` high whose cap is r (half) wide. kind: 0 round, 1 a bell, 2 flat, 3 a cone with a curl"""
        lit, dark = (np.array(c, float) for c in HUES[hue])
        mist = np.array(mist, float)
        sd = int(rg.integers(0, 1 << 30))
        cap = (0.86, 1.22, 0.52, 1.45)[kind] * r / L.FLAT                               # how tall its cap is
        brim = tall - cap
        y0, y1 = max(0, int(foot - tall - 3)), min(L.H, int(foot + 4))
        cols = np.arange(int(cx - r * 1.15), int(cx + r * 1.15) + 2)
        yy, xx = np.meshgrid(np.arange(y0, y1) + 0.5, cols + 0.5, indexing="ij")
        up = foot - yy                                                            # rows over its foot
        x = xx - cx - bend * r * (np.clip(up / max(brim, 1), 0, 1) ** 2 - 1)
        v = (up - brim) / cap                                                    # 0 at the brim .. 1 on top
        q = np.clip(v, 0, 1)
        out = [np.sqrt(np.clip(1 - q * q, 0, 1)), np.clip(1 - q ** 2.4, 0, 1) ** 0.72 * (0.70 + 0.30 * (1 - q) ** 3), np.clip(1 - q * q, 0, 1) ** 0.42, np.clip(1 - q, 0, 1) ** 0.70 * (0.78 + 0.22 * (1 - q) ** 4)][kind] * r
        if kind == 3:
            x = x - r * 0.22 * q ** 3
        c = np.clip((out - np.abs(x)) + 0.5, 0, 1) * (v >= 0) * (v <= 1)
        u = np.clip(x / np.maximum(out, 0.5), -1, 1)
        l = 0.58 - 0.42 * u + 0.36 * q - 0.10 + 0.12 * fbm(np.stack([xx / 6, yy / 6, xx * 0 + sd % 97], -1), 3, 941)
        l = np.floor(np.clip(l, 0, 1) * 7 + 0.5) / 7
        col = dark + (lit - dark) * l[..., None]
        g = np.full(xx.shape, 0.10)
        rr = np.random.default_rng(sd)
        spots = []
        for _ in range(60):                                                       # its spots: pale, and lamps by night
            su, sv, s = rr.uniform(-0.88, 0.88), rr.uniform(0.08, 0.90), rr.uniform(0.07, 0.155) * (1.25 if r < 20 else 0.85)
            at = np.interp(sv, [0, 1], [r, r * 0.35]) if kind in (1, 3) else np.sqrt(max(0, 1 - sv * sv)) * r
            here = (su * at / r, sv * cap * L.FLAT / r)
            if len(spots) < (7 if r < 20 else 17) and all(np.hypot(here[0] - o[0], here[1] - o[1]) > (s + o[2]) * 1.35 for o in spots):
                spots.append((*here, s, su, sv, at))
        for _, _, s, su, sv, at in spots:
            s = s * r * (1 - 0.35 * abs(su))
            k = np.clip((1 - np.hypot((x - su * at) / s, (up - brim - sv * cap) * L.FLAT / (s * 0.85))) * s + 0.5, 0, 1)
            col = col + (np.array([255, 250, 226.0]) * 0.80 + lit * 0.20 - col) * k[..., None]
            g = np.maximum(g, k * glow * 1.7)
        # under it: gills that shine down on the stem, a ring, the stem
        lip = max(2.0, r * 0.26 / L.FLAT * (0.7 if kind == 1 else 1))
        gv = (brim - up) / lip
        ga = np.clip((np.sqrt(np.clip(1 - gv * gv, 0, 1)) * r * 0.90 - np.abs(x)) + 0.5, 0, 1) * (gv > -0.2) * (gv < 1) * (v < 0)
        rib = 0.5 + 0.5 * np.cos(x / max(r, 1) * 34)
        gc = (dark * 0.55 + np.array([255, 214, 190.0]) * 0.45) * (0.62 + 0.38 * rib)[..., None]
        sw = r * (0.17 + 0.07 * (1 - np.clip(up / max(brim, 1), 0, 1)) ** 2 + 0.05 * np.exp(-up / 6))
        sa = np.clip(sw - np.abs(x) + 0.5, 0, 1) * (up > -3) * (up < brim)
        near = np.exp(-np.clip(brim - up, 0, 999) / (r * 0.9))
        sc = np.where((x < -0.15 * sw)[..., None], np.array([240, 226, 206.0]), np.array([182, 162, 182.0])) * (0.80 + 0.12 * (np.floor(up / 3.0) % 2))[..., None]
        sc = sc + (lit * 0.6 + 90 - sc) * (0.45 * near)[..., None]
        skirt = np.exp(-((up - brim * 0.72) / 2.2) ** 2)
        sa = np.maximum(sa, np.clip(sw * 1.9 - np.abs(x) + 0.5, 0, 1) * (np.abs(up - brim * 0.72) < 2.6) * (r > 9))
        sc = sc + (np.array([255, 246, 230.0]) - sc) * (skirt * 0.5)[..., None]
        for a_, c_, g_ in ((sa, sc, 0.30 * near * glow), (ga, gc, glow * (0.45 + 0.35 * rib)), (c, col, g)):
            deep = np.clip(1 - up / max(tall, 1), 0, 1) ** 1.3 * 0.55
            m = np.clip(misty + deep * misty * 1.2, 0, 0.92)[..., None]
            L.lay(slice(y0, y1), cols, np.clip(c_ + (mist - c_) * m, 0, 255), a_, g_ * (1 - 0.55 * misty))

    # hills far away, furred with tiny mushrooms, then forests of them, each bigger and clearer than the one behind it
    def forest(level, rough, seed, rate, top, bottom, n, tall, r, hues, misty, mist, glow):
        h = L.outline(level, rough, seed, rate)
        L.ground(h, top, bottom, grainy=0.30)
        for cx in rg.permutation(np.linspace(0, W, n, endpoint=False)):
            cx += rg.uniform(-0.6, 0.6) * W / n
            k = rg.uniform(0.6, 1.25)
            shroom(cx, h[int(cx) % W] + rg.uniform(2, 12), tall * k, r * k * rg.uniform(0.8, 1.2), hues[rg.integers(0, len(hues))], rg.choice(4, p=[0.45, 0.25, 0.18, 0.12]), misty, mist, glow, rg.uniform(-0.35, 0.35))
        return h
    far = L.outline(150, 60, 291, 3)
    L.ground(far, (118, 126, 178), (112, 142, 172), grainy=0.35)
    for _ in range(420):
        x = rg.uniform(0, W); f = far[int(x) % W]
        shroom(x, f + rg.uniform(0, 34), rg.uniform(9, 17), rg.uniform(3.2, 6.5), ("violet", "teal", "blue", "pink")[rg.integers(0, 4)], rg.choice((0, 0, 1)), 0.62, (118, 136, 178), 0.55)
    # the giants: they stand over everything
    for u, tall, r, hue, kind in sorted([(0.035, 178, 62, "violet", 0), (0.118, 142, 46, "teal", 1), (0.215, 204, 74, "pink", 0), (0.300, 138, 50, "orange", 2), (0.392, 172, 58, "blue", 0), (0.478, 150, 44, "pink", 1),
                                        (0.560, 196, 70, "teal", 0), (0.640, 140, 52, "red", 2), (0.728, 184, 64, "violet", 0), (0.808, 146, 44, "orange", 1), (0.892, 200, 68, "red", 0), (0.962, 134, 42, "lime", 2)], key=lambda q: q[1]):
        shroom(u * W, 226, tall, r, hue, kind, 0.30, (112, 132, 178), 1.0, rg.uniform(-0.25, 0.25))
    forest(202, 26, 292, 5, (84, 122, 138), (70, 112, 122), 105, 38, 12, ("violet", "teal", "pink", "blue", "orange"), 0.36, (100, 128, 160), 0.65)
    forest(214, 20, 293, 6, (62, 122, 104), (50, 98, 92), 80, 42, 13, ("pink", "orange", "teal", "red", "violet", "lime"), 0.14, (84, 124, 140), 0.75)

    # little houses in stumps and caps, round doors, warm windows
    g = L.outline(228, 13, 294, 6)
    L.ground(g, (74, 158, 106), (38, 92, 80), grainy=0.35, rim=(50, 70, 20))
    def home(cx, foot, w):
        hue = ("red", "orange", "violet")[rg.integers(0, 3)]
        lit, dark = (np.array(c, float) for c in HUES[hue])
        def fn(u, v):
            body = (np.abs(u) < 0.56 + 0.10 * (1 - v)) & (v < 0.52) & (v > -0.05)
            q = np.clip((v - 0.44) / 0.56, 0, 1)
            cap = (v >= 0.44) & (np.abs(u) < np.sqrt(np.clip(1 - q * q, 0, 1)))
            win = (np.hypot((np.abs(u) - 0.36) / 0.13, (v - 0.30) / 0.09) < 1) & body
            door = (np.abs(u) < 0.14) & (v < 0.22 + 0.10 * np.sqrt(np.clip(1 - (u / 0.14) ** 2, 0, 1)))
            spot = (np.hypot((u + 0.35) / 0.16, (v - 0.66) / 0.09) < 1) | (np.hypot((u - 0.28) / 0.19, (v - 0.72) / 0.10) < 1) | (np.hypot((u + 0.02) / 0.12, (v - 0.88) / 0.06) < 1)
            col = np.where((u < 0.1)[..., None], np.array([244, 230, 206.0]), np.array([188, 170, 176.0]))
            col = np.where(door[..., None], np.array([120, 74, 52.0]), np.where(win[..., None], np.array([255, 216, 116.0]), col))
            col = np.where(cap[..., None], np.where(spot[..., None], np.array([255, 250, 232.0]), dark + (lit - dark) * np.clip(0.75 - 0.5 * u, 0, 1)[..., None]), col)
            return col, (body | cap) * 1.0, win * 1.0 * ~cap + 0.35 * (spot & cap)
        L.stamp(cx, foot, w, w * 2.6, fn, 0.05)
    for vx in (0.09, 0.26, 0.43, 0.60, 0.77, 0.93):
        for _ in range(4):
            cx = vx * W + rg.normal() * 30
            home(cx, g[int(cx) % W] + rg.uniform(3, 10), rg.uniform(7, 10))
    # the near ones, ferns between them
    for cx in np.sort(rg.uniform(0, W, 85)):
        k = rg.uniform(0.6, 1.2)
        shroom(cx, g[int(cx) % W] + rg.uniform(3, 12), 40 * k, 12 * k, list(HUES)[rg.integers(0, 7)], rg.choice(4, p=[0.45, 0.25, 0.18, 0.12]), 0.0, (0, 0, 0), 0.85, rg.uniform(-0.5, 0.5))
    def fern(cx, foot, tall):
        def fn(u, v):
            a = np.zeros(u.shape)
            for t in np.linspace(-1.1, 1.1, 7):
                x = np.sin(t) * v * 1.05 + 0.25 * np.sign(t) * v * v
                a = np.maximum(a, np.clip(1 - np.abs(u - x) / (0.16 * (1 - v) + 0.03), 0, 1) * (v < np.cos(t) * 0.95 + 0.05) * (v > -0.05))
            return np.array([60, 150, 96.0]) * (0.55 + 0.6 * np.clip(v, 0, 1))[..., None] * np.where(u < 0, 1.0, 0.8)[..., None], np.clip(a * 3, 0, 1), 0.0
        L.stamp(cx, foot, tall * 0.55, tall, fn, 0.02)
    for cx in rg.uniform(0, W, 150):
        fern(cx, g[int(cx) % W] + rg.uniform(4, 14), rg.uniform(12, 22))
    for _ in range(330):                                                          # glowing things in the moss
        x = rg.integers(0, W)
        L.light(x, rg.uniform(g[x] + 2, 254), rg.uniform(0.6, 1.2), [(120, 255, 210), (255, 150, 230), (230, 255, 130)][rg.integers(0, 3)])
    return L.done()


# ---------------------------------------------------------------- the sprites
SPRITES = {**SHARED,
    "MIST0": (0, 0, 176, 64), "MIST1": (176, 0, 144, 56), "POD0": (0, 144, 40, 56), "POD1": (40, 144, 40, 56), "JELLY0": (176, 152, 48, 72), "JELLY1": (224, 152, 48, 72), "JELLY2": (272, 152, 48, 72),
    "MOTH0": (80, 160, 24, 16), "MOTH1": (104, 160, 24, 16), "MOTH2": (128, 160, 24, 16), "CAP": (320, 152, 80, 60), "PUFF": (400, 152, 32, 32), "SPORE0": (80, 176, 16, 16), "SPORE1": (96, 176, 16, 16),
}


def sun(w, h):
    """Pale gold, blurred by the spores in the air: rings round it"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r = np.hypot(X, Y) / (w / 2)
    edge = 1 - sstep(0.72, 1.0, r)
    add(img, (255, 214, 170), edge * 0.62 * np.exp(-r * 2.7))
    for at, col in ((0.52, (255, 170, 210)), (0.60, (190, 255, 200)), (0.68, (150, 220, 255))):
        add(img, col, edge * 0.16 * np.exp(-((r - at) / 0.05) ** 2))
    add(img, (255, 240, 190), edge * 1.05 * np.exp(-(r / 0.34) ** 4), 0.85)
    over(img, np.array([255, 250, 222.0]), sstep(0.31, 0.27, r))
    return img


def mist(w, h, seed):
    """A strand of mist, combed and curled"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    x, y = X / (w / 2), Y / (h / 2)
    q = np.stack([X / 34, Y / 13, X * 0 + seed], -1)
    warp = np.stack([fbm(q * 0.7 + 5 * k, 3, 951 + k) for k in range(2)], -1)
    q[..., 0] += 0.8 * warp[..., 0]; q[..., 1] += 1.3 * warp[..., 1]
    n, f = fbm(q * 1.3, 5, 953), fbm(q * 2.0 + 3, 4, 954, ridged=True)
    env = np.clip(1 - np.abs(x) ** 2.4, 0, 1) * np.exp(-((y - 0.14 * np.sin(x * 4 + seed)) / (0.46 * (1 - 0.35 * x * x))) ** 2)
    c = sstep(0.16, 0.62, env * (0.80 + 0.95 * n)) * 0.86 * sstep(0, 4, h / 2 - np.abs(Y)) * sstep(0, 6, w / 2 - np.abs(X))
    l = np.clip(0.42 + 0.45 * y + 0.45 * (f - 0.5), 0, 1)
    over(img, np.array([178, 176, 214.0]) + (np.array([255, 255, 255.0]) - np.array([178, 176, 214.0])) * l[..., None], c)
    return img


def cap_island(w, h):
    """A mushroom floating by itself, roots hanging, drops of light on them"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    rg = np.random.default_rng(61)
    for i in range(15):                                                           # roots
        x0 = rg.normal() * 9
        y0, y1 = -7.0, -rg.uniform(13, 28) * (1 - abs(x0) / 40)
        x1 = x0 * 1.3 + rg.uniform(-4, 4)
        over(img, np.array([126, 96, 116.0]) * rg.uniform(0.75, 1.1), stroke(X, Y, [(x0, y0), ((x0 + x1) / 2 + rg.uniform(-2, 2), (y0 + y1) / 2), (x1, y1)], [1.1, 0.7, 0.25]))
        if i % 2 == 0:
            add(img, (140, 255, 220), 0.5 * np.exp(-(np.hypot(X - x1, Y - y1) / 2.6) ** 2)); add(img, (225, 255, 240), 1.1 * np.exp(-(np.hypot(X - x1, Y - y1) / 1.1) ** 2), 0.7)
    clod = np.clip((1 - np.hypot(X / 17, (Y + 6) / 8.5) - 0.16 * fbm(np.stack([X / 6, Y / 6, X * 0], -1), 3, 961)) * 9, 0, 1) * (Y < -2)
    over(img, np.array([112, 82, 92.0]) * (1.0 + 0.28 * fbm(np.stack([X / 3, Y / 3, X * 0], -1), 3, 962) - 0.012 * X)[..., None], clod)
    moss = np.clip((1 - np.hypot(X / 18, (Y + 2.6) / 2.6)) * 6, 0, 1)
    over(img, np.where((X < 2)[..., None], np.array([112, 204, 122.0]), np.array([60, 140, 104.0])), moss)
    def shroom(cx, foot, tall, r, lit, dark, k):
        lit, dark = np.array(lit, float), np.array(dark, float)
        stem = stroke(X, Y, [(cx, foot), (cx + 0.6, foot + tall * 0.7)], [r * 0.25, r * 0.17])
        over(img, np.where((X < cx)[..., None], np.array([248, 236, 218.0]), np.array([190, 170, 190.0])), stem)
        y = (Y - foot - tall * 0.55) / (r * k)
        u = (X - cx) / r
        gill = np.clip((1 - np.hypot(u / 0.94, y / 0.26)) * r * 0.4, 0, 1)
        over(img, np.array([255, 210, 190.0]) * (0.62 + 0.30 * np.cos(u * 30))[..., None], gill)
        body = np.clip((1 - np.hypot(u, y)) * r * 0.9 + 0.5, 0, 1) * (y > 0)
        l = np.clip(0.55 - 0.40 * u + 0.35 * y, 0, 1)
        over(img, dark + (lit - dark) * l[..., None], body)
        for sx, sy, s in ((-0.45, 0.42, 0.17), (0.12, 0.68, 0.19), (0.52, 0.34, 0.14), (-0.08, 0.24, 0.11), (-0.74, 0.16, 0.09)):
            over(img, np.array([255, 250, 232.0]), np.clip((1 - np.hypot((u - sx) / s, (y - sy) / s * 0.9)) * r * s + 0.5, 0, 1) * (body > 0.5))
    shroom(-1, -3, 30, 24, (246, 116, 196), (150, 48, 150), 0.92)
    shroom(-19, -4, 12, 8, (120, 224, 222), (36, 126, 160), 0.95)
    shroom(18, -4, 10, 7, (252, 186, 90), (196, 96, 56), 0.95)
    return img * sstep(0, 3, h / 2 + Y)[..., None]


def pod(w, h, k):
    """A spore pod sinking on its parachute of down"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    col = [((150, 255, 206), (46, 156, 150)), ((255, 178, 226), (170, 66, 160))][k]
    rg = np.random.default_rng(71 + k)
    for i in range(23):                                                           # the down
        a = (i - 11) / 11 * 1.18
        r = 21 + rg.uniform(-1.5, 1.5)
        ex, ey = np.sin(a) * r * 0.84, -3 + np.cos(a) * r * 1.05
        over(img, np.array([255, 255, 255.0]), stroke(X, Y, [(0, -5), (ex * 0.55, (ey - 5) * 0.52 - 2), (ex, ey)], [0.30, 0.28, 0.45]) * 0.62)
        over(img, np.array(col[0]) * 0.4 + 153, oval(X, Y, ex, ey, 1.5, 1.3) * 0.85)
    dome = np.hypot(X / 17.6, (Y + 3) / 22.0)
    over(img, np.array([255, 255, 255.0]), np.exp(-((dome - 0.96) / 0.10) ** 2) * (Y > 1) * 0.30)
    over(img, np.array([226, 214, 196.0]), stroke(X, Y, [(0, -4), (0, -13)], [0.6, 0.7]))
    add(img, col[0], 0.55 * np.exp(-((np.hypot(X, (Y + 18) * 0.85)) / 6.6) ** 2))
    body = oval(X, Y, 0, -18, 5.0, 6.6)
    l = np.clip(0.55 - X * 0.08 + (Y + 18) * 0.05, 0, 1)
    over(img, np.array(col[1], float) + (np.array(col[0], float) - np.array(col[1], float)) * l[..., None], body)
    for q in (-2.4, 0, 2.4):
        over(img, np.array(col[1], float) * 0.8, stroke(X, Y, [(q * 0.6, -12.4), (q * 1.35, -18), (q * 0.5, -23.6)], [0.25, 0.4, 0.2]) * body * 0.7)
    over(img, np.array([255, 255, 244.0]), oval(X, Y, -1.6, -16, 1.0, 1.7))
    return img * sstep(0, 3, h / 2 + Y)[..., None]


def jelly(w, h, k):
    """A sky jellyfish, its bell wide, half drawn in, narrow. Nearly white: it takes any color"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    R, H, trail = ((20.0, 17.0, 33), (17.0, 20.0, 37), (14.0, 23.0, 41))[k]
    y0 = h / 2 - 3 - H                                                            # its rim
    rg = np.random.default_rng(81)
    for i in range(13):                                                           # threads, then frilly arms in the middle
        x0 = (i - 6) / 6 * R * 0.86
        ph, amp = rg.uniform(0, 6.28), rg.uniform(1.0, 2.2)
        ys = np.linspace(y0, y0 - trail * rg.uniform(0.62, 1.0), 9)
        pts = [(x0 * (1 - 0.35 * (y0 - y) / trail) + amp * np.sin((y0 - y) * 0.19 + ph + k * 0.9), y) for y in ys]
        a = stroke(X, Y, pts, list(np.linspace(0.62, 0.15, 9)))
        add(img, (226, 240, 255), a * 0.80, 0.25)
    for i in range(4):
        x0, ph = (i - 1.5) * R * 0.24, i * 1.7
        ys = np.linspace(y0, y0 - trail * 0.62, 8)
        a = stroke(X, Y, [(x0 + 1.9 * np.sin((y0 - y) * 0.33 + ph + k), y) for y in ys], list(np.linspace(1.9, 0.4, 8)))
        add(img, (255, 240, 250), a * (0.62 + 0.3 * np.sin(Y * 1.6 + X)), 0.4)
    v = (Y - y0) / H
    u = X / R
    wide = np.sqrt(np.clip(1 - np.clip(v, 0, 1) ** 2.2, 0, 1)) * (1 - 0.10 * (v < 0.10) * (0.5 + 0.5 * np.cos(u * 20)))
    d = (wide - np.abs(u)) * R
    bell = np.clip(d + 0.5, 0, 1) * (v > -0.02) * (v < 1)
    over(img, np.array([206, 226, 250.0]), bell * 0.42)
    add(img, (255, 255, 255), bell * (0.20 + 0.55 * np.exp(-(d / 1.7) ** 2) + 0.35 * np.exp(-((v - 0.97) / 0.12) ** 2)))
    for q in range(-3, 4):                                                        # lines of light down its bell
        add(img, (255, 255, 255), bell * 0.40 * np.exp(-((u / np.maximum(wide, 0.05) - np.sin(q * 0.42)) / 0.055) ** 2) * (v < 0.86))
    for q in range(4):                                                            # the clover inside
        cx = (q - 1.5) * R * 0.30
        add(img, (255, 250, 255), bell * 0.75 * np.exp(-((np.hypot((X - cx) / (R * 0.15), (Y - y0 - H * 0.45) / (H * 0.17)) - 0.8) / 0.30) ** 2))
    add(img, (255, 255, 255), bell * 0.65 * np.exp(-(((u + 0.42) / 0.14) ** 2 + ((v - 0.66) / 0.13) ** 2)))
    add(img, (255, 255, 255), np.exp(-((v - 0.03) / 0.045) ** 2) * (np.abs(u) < 0.98) * (0.45 + 0.35 * np.cos(u * 26)))
    return img * (sstep(0, 2, w / 2 - np.abs(X)) * sstep(0, 2, h / 2 - np.abs(Y)))[..., None]


def moth(w, h, k):
    """A luna moth flying right: wings up, level, down"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1.0, 0.25, -0.75)[k]
    lit, dark, eye = np.array([206, 255, 206.0]), np.array([118, 204, 168.0]), np.array([232, 120, 190.0])
    def wing(tone, dx):
        over(img, dark * tone, stroke(X, Y, [(-0.8 + dx, 0), (-3.5 + dx, 2.6 * up), (-7.6 + dx, 3.4 * up - 2.6)], [1.5, 1.9, 0.35]))
        over(img, lit * tone, stroke(X, Y, [(0.8 + dx, 0.3), (0.6 + dx, 3.6 * up), (-1.8 + dx, 6.6 * up)], [1.4, 2.5, 0.7]))
        over(img, eye * tone, stroke(X, Y, [(2.0 + dx, 0.6), (2.0 + dx, 3.4 * up), (-0.8 + dx, 6.9 * up)], [0.4, 0.45, 0.3]))
        over(img, np.array([255, 240, 150.0]) * tone, oval(X, Y, 0 + dx, 3.7 * up, 0.8, 0.8))
    wing(0.72, 0.9)
    over(img, np.array([250, 250, 236.0]), oval(X, Y, 1.4, 0, 3.5, 1.15))
    for s in (0.9, 2.1):
        over(img, np.array([240, 214, 150.0]), stroke(X, Y, [(4.4, 0.6), (7.2, 0.4 + s)], [0.4, 0.2]))
    wing(1.0, 0)
    return img


def puff(w, h):
    """A soft ball of light with spores in it, white: it takes any color"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r = np.hypot(X, Y) / (w / 2)
    n = fbm(np.stack([X / 7, Y / 7, X * 0], -1), 4, 971)
    k = np.exp(-(r / 0.46) ** 2) * (0.62 + 0.55 * n) * (1 - sstep(0.74, 1, r))
    rg = np.random.default_rng(75)
    for _ in range(26):
        a, q = rg.uniform(0, 6.28), rg.uniform(0, 0.72) * w / 2
        k += rg.uniform(0.3, 0.8) * np.exp(-(np.hypot(X - np.cos(a) * q, Y - np.sin(a) * q) / 0.62) ** 2)
    add(img, (255, 255, 255), np.clip(k, 0, 1))
    return img


def spore(w, h, k):
    """A tuft of spores"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    n = 9 if k else 12
    for q in range(n):
        a = q / n * 2 * np.pi
        L_ = 5.6 if (q % 2 or not k) else 4.0
        over(img, np.array([255, 255, 255.0]), stroke(X, Y, [(0, 0), (np.cos(a) * L_, np.sin(a) * L_)], [0.4, 0.2]) * 0.65)
        over(img, np.array([255, 255, 255.0]), oval(X, Y, np.cos(a) * L_, np.sin(a) * L_, 0.95, 0.95) * 0.9)
    over(img, np.array([232, 226, 240.0]), oval(X, Y, 0, 0, 2.3, 2.3))
    over(img, np.array([255, 255, 255.0]), oval(X, Y, -0.6, 0.7, 1.1, 1.0))
    return img


PAINT = {**STARS, "SUN": sun, "MOON": lambda w, h: full_moon(w, h, 20, (206, 255, 226), (46, 122, 122), (90, 255, 200), 149, 5.0), "CAP": cap_island, "PUFF": puff}
for _n, _f, _c in (("MIST", lambda w, h, k: mist(w, h, 3 + k * 4), 2), ("POD", pod, 2), ("JELLY", jelly, 3), ("MOTH", moth, 3), ("SPORE", spore, 2)):
    for _k in range(_c):
        PAINT["%s%d" % (_n, _k)] = lambda w, h, f=_f, k=_k: f(w, h, k)
