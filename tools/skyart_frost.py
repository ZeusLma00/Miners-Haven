"""Frost's sky, for tools/skyart.py: lens clouds over ice peaks and glaciers; curtains of northern lights by night"""
from skyart import *


def curtains(d):
    """The northern lights: curtains hung all round the sky. Each is followed along its hem, which winds and doubles back;
    wherever it goes it adds a thin upright ray, so it's brightest where it folds. -> low down (green) and high up (violet)"""
    low, high = np.zeros(d.AZ.shape), np.zeros(d.AZ.shape)
    e = d.EL[:, 0][:, None]
    n = 24000
    s = (np.arange(n) + 0.5) / n
    ring = lambda k, seed, o=3: fbm(np.stack([np.cos(s * 2 * np.pi) * k, np.sin(s * 2 * np.pi) * k, s * 0 + seed], -1), o, 700)      # (it joins up)
    for hem, sway, fold, turns, tall, k, seed in ((21, 13, 15, 5, 15, 1.0, 1.7), (40, 13, 19, 4, 17, 0.55, 5.1)):
        deep = 2 * np.pi * (turns * s + 0.55 * ring(1.6, seed))
        az = 360 * s + fold * np.sin(deep) + 5 * ring(4, seed + 1)
        at = hem + sway * ring(1.5, seed + 2, 2) * 1.6 + 5.5 * np.cos(deep) + 0.8 * ring(16, seed + 3)
        ray = np.clip(0.62 + 0.95 * ring(75, seed + 4, 3), 0.12, 2) * sstep(-0.42, 0.12, ring(1.3, seed + 5, 2) + 0.12) * k
        far = tall * (0.75 + 0.5 * ring(30, seed + 6, 2))
        x = (az / 360 * DOME_W) % DOME_W
        for c in range(0, n, 2000):
            i = slice(c, c + 2000)
            t = e - at[None, i]
            up = np.clip(t, 0, 90) / far[None, i]
            g = sstep(-0.9, 0.7, t) * np.exp(-up * 1.9) * ray[None, i]
            v = np.exp(-((up - 0.95) / 0.55) ** 2) * (t > 0) * ray[None, i]
            for q, w in ((np.floor(x[i]).astype(int), 1 - x[i] % 1), (np.floor(x[i]).astype(int) + 1, x[i] % 1)):
                np.add.at(low.T, q % DOME_W, (g * w).T); np.add.at(high.T, q % DOME_W, (v * w).T)
    fade = (1 - sstep(64, 84, d.EL)) * DOME_W / n
    soft = lambda a: (np.roll(a, 1, 1) + 2 * a + np.roll(a, -1, 1)) / 4
    return 1 - np.exp(-2.7 * soft(low) * fade), 1 - np.exp(-1.5 * soft(high) * fade)


def make_dome():
    d = Dome()
    rg = np.random.default_rng(71)
    # low banks heavy with snow
    for i in range(26):
        w = rg.uniform(14, 28)
        d.cloud(i * 14 + rg.uniform(-5, 5), rg.uniform(7, 13), w, w * rg.uniform(0.17, 0.25), 700 + i, 0.60, puffs=38, rough=0.10, soft=0.16, dark=0.45)
    for i in range(8):
        w = rg.uniform(26, 40)
        d.cloud(i * 45 + rg.uniform(-12, 12), rg.uniform(15, 21), w, w * rg.uniform(0.20, 0.27), 740 + i, 0.88, puffs=70, rough=0.10, soft=0.16, dark=0.50)

    # lens clouds: smooth, terraced caps of cloud that stand still over the peaks
    def lens(az, el, w, h, seed, k=1.0):
        a = d.near(az, el, w * 0.62, h * 0.9, h * 1.3)
        if a is None:
            return
        ix, x, y = a
        r = np.random.default_rng(seed)
        n = r.integers(2, 4)
        wob = fbm(np.stack([x / w * 4, y / h * 1.5, x * 0 + seed], -1), 4, 711)
        wisp = fbm(np.stack([x / w * 7, y / h * 6, x * 0 + seed], -1), 4, 712)
        L, C = np.zeros(x.shape), np.zeros(x.shape)
        for i in range(n):                                                        # terraces, from the lowest up, each smaller
            pw = w * 0.5 * (1 - 0.13 * i) * r.uniform(0.92, 1.05)
            u = (x - (r.uniform(-0.08, 0.08) + 0.05 * i) * w) / pw + 0.05 * wob
            v = (y - (i - (n - 1) / 2) * h * 0.34) / (h * 0.46)
            dome = np.clip(1 - u * u, 0, 1)
            top, low = dome ** 1.35 * (1 + 0.12 * wob), -0.36 * dome ** 1.1
            c = np.clip(np.minimum(top - v, v - low) / (0.10 + 0.16 * np.abs(u)) + 0.3 * wisp * np.abs(u), 0, 1) * (np.abs(u) < 1)
            t = np.clip((v - low) / np.maximum(top - low, 1e-3), 0, 1)               # its rounded lip is bright, its underside in shade
            l = 0.34 + 0.62 * sstep(0.10, 0.62, t) - 0.14 * sstep(0.7, 1.0, t) - 0.12 * u + 0.10 * wisp + 0.05 * np.sin(t * 22 + 3 * wob)
            L = L * (1 - c) + np.clip(l, 0, 1) * c
            C = 1 - (1 - C) * (1 - c)
        C = C * k
        d.light[ix] = d.light[ix] * (1 - C) + L * C
        d.cover[ix] = 1 - (1 - d.cover[ix]) * (1 - C)
    for i, (az, el, w, h) in enumerate([(27, 29, 46, 9), (92, 24, 34, 7), (134, 37, 40, 7), (183, 28, 56, 11), (246, 34, 40, 7), (298, 25, 48, 9), (340, 43, 38, 6), (212, 52, 44, 6)]):
        lens(az, el, w, h, 760 + i, 0.96 if el < 38 else 0.75)

    # feathers of ice very high up, their ends combed out by the wind
    a = np.radians(d.AZ)
    warp = fbm(d.D * 2.0, 3, 721)[..., None]
    p = d.D @ np.array([[0.9, 0.2, 0.4], [-0.2, 0.9, 0.35], [-0.42, -0.32, 0.85]]) * np.array([1.6, 9.0, 2.6]) + warp * 1.3
    comb = sstep(-0.10, 0.62, fbm(p * 1.4, 6, 722, 0.58)) * sstep(20, 36, d.EL) * sstep(-0.35, 0.25, fbm(d.D * 1.8 + 5, 3, 723))
    thin = 0.66 * comb * (1 - d.cover)
    d.light = d.light + 0.95 * thin                                               # (both x cover)
    d.cover = d.cover + thin

    low, high = curtains(d)
    d.one = low
    dust = (rg.random(d.AZ.shape) < 0.010 * np.cos(np.radians(d.EL))) * (0.25 + 0.75 * rg.random(d.AZ.shape) ** 3)
    d.two = np.clip(0.9 * high + dust * sstep(6, 20, d.EL), 0, 1)
    return d.done(0.42), pick_stars(d.cover, 0.75 + 0 * d.EL, 330, 72, (0, 0, 3, 3, 4, 0))


# ---------------------------------------------------------------- the horizon
ICE = [(0, (34, 92, 160)), (0.3, (74, 156, 214)), (0.62, (150, 218, 246)), (0.85, (216, 246, 255)), (1, (255, 255, 255))]
PEAKS = [(0.075, 196, 118, -0.10), (0.190, 168, 96, 0.14), (0.338, 212, 126, 0.10), (0.470, 172, 100, -0.16), (0.612, 200, 116, 0.12), (0.735, 178, 104, -0.08), (0.885, 206, 122, 0.06)]     # across, tall, half as wide, leaning
FOOT = 226


def make_ridge():
    L = Land(61)
    rg, W = L.rg, L.W
    WHITE, BLUE = (252, 254, 255), (156, 190, 236)
    order = list(range(24)); rg.shuffle(order)
    for i in order:                                                               # a wall of white teeth, far off
        big = rg.uniform(0.55, 1.0)
        L.peak((i + rg.uniform(0.1, 0.9)) / 24 * W, 216, 122 * big, 58 * (0.6 + 0.5 * big), (170, 192, 232), (126, 152, 210), (192, 216, 246), 810 + i, cap=((240, 247, 255), (168, 192, 236)), line=0.80, rim=(255, 255, 255), rimk=0.4, jag=15, misty=0.88)
    for i in np.argsort([p[1] for p in PEAKS]):                                   # the great peaks: steep blades, ice and bare rock
        u, tall, half, lean = PEAKS[i]
        def facets(col, glow, x, t, deep, left, spur, i=i):
            p = np.stack([x * 3.4 + t * 2.2, (t * 3.0 - x * 1.6) * np.ones_like(x), x * 0 + i * 5.1], -1)
            f = fbm(p, 4, 731, ridged=True)
            rock = sstep(0.44, 0.58, f) * sstep(0.06, 0.24, t) * sstep(-0.45, 0.05, fbm(p * 0.6 + 3, 3, 732))
            stone = np.where(left[..., None], np.array([98, 116, 164.0]), np.array([54, 70, 122.0])) * (0.82 + 0.35 * f)[..., None]
            col = col + (stone - col) * (rock * 0.9)[..., None]
            blue = np.exp(-(np.abs(fbm(p * 1.7 + 8, 3, 733)) / 0.05) ** 1.5) * (1 - rock) * 0.45                      # ice in the folds
            return col + (np.array([92, 170, 232.0]) - col) * blue[..., None], glow
        for dx, k, wide, sd in ((-0.62, 0.52, 0.50, 40), (0.58, 0.60, 0.52, 60), (0.24, 0.80, 0.52, 80), (0, 1, 0.92, 0)):       # its shoulders, then itself
            L.peak(u * W + dx * half, FOOT, tall * k, half * wide, (232, 242, 255), (124, 156, 214), (184, 212, 242), 840 + int(i) + sd, cap=(WHITE, (144, 180, 232)), line=1.6, rim=(255, 255, 255), rimk=0.6,
                   jag=20, misty=0.45, lean=lean, paint=facets, steps=11)

    pass_ = L.outline(184, 40, 197, 4)                                             # snowfields between them
    L.ground(pass_, (246, 251, 255), (188, 214, 248), grainy=0.20, deep=40.0, rim=(24, 20, 12))

    # glaciers: rivers of ice down between the peaks, cracked across
    def glacier(cx, wide, seed):
        top = pass_[int(cx) % W] - 2
        xs, y = np.arange(int(cx - wide * 1.9), int(cx + wide * 1.9)), np.arange(int(top), 250, dtype=np.float32)[:, None]
        t = np.clip((y - top) / (246 - top), 0, 1.1)
        mid = cx + wide * 0.55 * np.sin(t * 4.2 + seed) * t ** 0.6
        half = wide * (0.16 + 0.84 * t ** 1.5) * (1 + 0.10 * fbm(np.stack([t * 6, t * 0 + seed, t * 0], -1), 3, 741))
        u = (xs[None, :] - mid) / half
        cov = np.clip((1 - np.abs(u)) * half * 0.6 + 0.5, 0, 1) * sstep(0, 0.08, t)
        p = np.stack([u * 2.5, t * 10 * np.ones_like(u), u * 0 + seed], -1)
        bow = t ** 0.8 * 17 - 0.85 * (1 - u * u) + 0.55 * fbm(p, 4, 742)               # it flows faster in the middle: bows of ice
        crack = np.exp(-(np.abs((bow % 1) - 0.5) / 0.11) ** 1.6) * (0.35 + 0.65 * sstep(-0.2, 0.3, fbm(p * 0.7 + 4, 3, 743)))
        lane = np.exp(-((np.abs(u) - 0.45) / 0.05) ** 2) * 0.25                          # rubble it carries along
        k = np.clip(0.86 - 0.62 * crack + 0.12 * fbm(p * 2, 3, 744) - 0.20 * sstep(0.7, 1, np.abs(u)) - 0.08 * u, 0, 1)
        col = ramp(k, ICE) * (1 - lane)[..., None]
        col = col + (np.array([184, 212, 242.0]) - col) * (0.30 * t)[..., None]
        L.lay(slice(int(top), 250), xs, col, cov, 0.10 * crack)
    for i, (u, w) in enumerate([(0.132, 44), (0.268, 56), (0.545, 52), (0.812, 56), (0.972, 42)]):
        glacier(u * W, w, i * 1.7 + 0.4)

    # spires of clear ice, glowing a little when it's dark
    def spire(cx, foot, tall, half, tilt, glow):
        def fn(u, v):
            x = u - tilt * (v - 0.2)
            point = 0.72
            wide = np.where(v < point, 0.56 + 0.10 * v, 0.63 * np.clip((1 - v) / (1 - point), 0, 1))
            a = np.clip((wide - np.abs(x)) * half + 0.5, 0, 1) * (v < 1)
            face = np.where(x < -0.20 * wide / 0.6, 0.80, np.where(x < 0.28 * wide / 0.6, 0.62, 0.36)) + 0.16 * (v > point) * (x < 0.1) + 0.18 * np.exp(-((v - 0.35 - 0.5 * x) / 0.04) ** 2)
            edge = np.exp(-((wide - np.abs(x)) * half / 1.1) ** 2) * 0.35
            return ramp(np.clip(face + edge - 0.18 * (1 - v), 0, 1), ICE), a, glow * (0.4 + 0.6 * v)
        L.stamp(cx, foot, half, tall, fn, 0.02)
    def spires(cx, n, big, foot):
        for t in sorted(rg.uniform(-1, 1, n), key=lambda q: -abs(q)):
            spire(cx + t * 30 * big, foot + rg.uniform(-2, 5), 74 * big * (1 - 0.55 * abs(t)) * rg.uniform(0.75, 1.1), 8.5 * big, t * 0.75, 0.34)

    # snowy hills with woods on them
    def hills(level, rough, seed, rate, top, bottom, trees, tall, lit, dark, snow, bare):
        h = L.outline(level, rough, seed, rate)
        L.ground(h, top, bottom, grainy=0.12, rim=(30, 26, 18))
        for cx in np.sort(rg.uniform(0, W, trees)):
            n = fbm(np.array([[np.cos(cx / W * 2 * np.pi) * 7, np.sin(cx / W * 2 * np.pi) * 7, seed * 1.0]]), 2, 751)[0]
            if n > bare:
                L.pine(cx, h[int(cx) % W] + rg.uniform(1, 15), tall * rg.uniform(0.7, 1.3), lit, dark, snow)
        return h
    h = hills(206, 22, 191, 4, (226, 238, 254), (186, 210, 242), 330, 22, (96, 142, 156), (62, 104, 132), (232, 242, 255), -0.10)

    # an ice palace: crystal towers with light in their windows
    def palace(cx):
        f = h[int(cx) % W] + 12
        for x, w, t in ((-34, 6, 44), (34, 6, 48), (0, 27, 30), (-21, 7, 70), (21, 7, 62), (-9, 7, 98), (10, 6, 82)):
            def fn(u, v, w=w, t=t):
                tower = w < 10
                eave = 1 - 26 / t if tower else 0.86
                body = (np.abs(u) < (0.70 + 0.12 * (np.abs(v - eave + 3 / t) < 2.5 / t) if tower else 1)) & (v < eave) & (v > -0.05)
                roof = (v >= eave) & (np.abs(u) < 0.95 * np.clip(1 - (v - eave) / (1 - eave + 1e-6), 0, 1) ** (1.0 if tower else 0.6))
                if tower:
                    win = (np.abs(u) < 0.24) & (np.floor(v * t / 10) % 2 == 1) & (np.abs((v * t / 10) % 1 - 0.5) < 0.33)
                else:
                    win = (np.abs((u * 3.5) % 1 - 0.5) < 0.16) & (np.abs(v - 0.46) < 0.18) | (np.abs(u) < 0.10) & (v < 0.36)
                win = win & body
                k = np.where(u < -0.2, 0.84, np.where(u < 0.3, 0.68, 0.42)) + 0.05 * (np.floor(v * t / 4) % 2) + 0.14 * roof
                return np.where(win[..., None], np.array([255, 226, 150.0]), ramp(np.clip(k, 0, 1), ICE)), (body | roof) * 1.0, np.where(win, 1.0, 0.30)
            L.stamp(cx + x, f, w, t, fn, 0.05)
    palace(0.415 * W); palace(0.055 * W)
    for u, n, big in ((0.235, 7, 0.9), (0.375, 6, 0.8), (0.52, 8, 1.0), (0.66, 6, 0.8), (0.765, 8, 0.95), (0.93, 7, 0.85)):
        spires(u * W, n, big, h[int(u * W) % W] + 16)

    # log cabins, warm light in them, deep in the snow
    def cabin(cx, foot, w):
        def fn(u, v):
            body = (np.abs(u) < 0.78) & (v < 0.48) & (v > -0.05)
            roof = (v >= 0.40) & (np.abs(u) < 1.06 - (v - 0.40) * 1.55) & (v < 0.94)
            pipe = (np.abs(u - 0.42) < 0.10) & (v > 0.5) & (v < 1.0)
            win = (np.abs(np.abs(u) - 0.38) < 0.16) & (np.abs(v - 0.25) < 0.10) & body
            log = np.where((np.floor(v * 16) % 2 == 0)[..., None], np.array([150, 100, 66.0]), np.array([116, 74, 52.0])) * np.where(u < 0.2, 1.0, 0.78)[..., None]
            col = np.where(win[..., None], np.array([255, 206, 110.0]), log)
            col = np.where(pipe[..., None], np.array([120, 116, 138.0]), col)
            snow = np.where((u < 0)[..., None], np.array([255, 255, 255.0]), np.array([190, 212, 246.0]))
            return np.where(roof[..., None], snow, col), (body | roof | pipe) * 1.0, (win & ~roof) * 1.0
        L.stamp(cx, foot, w, w * 2.5, fn, 0.05)
    g = L.outline(224, 13, 193, 6)
    L.ground(g, (246, 250, 255), (196, 218, 248), grainy=0.10, rim=(30, 26, 18))
    mid = L.outline(240, 5, 194, 5)                                                # a frozen lake
    wide = 5.5 * np.clip(np.sin(L.a * 4 + 0.6) + 0.35, 0, 1)
    k = np.clip((wide - np.abs(L.Y - mid)) + 0.5, 0, 1)
    shine = fbm(np.stack([np.cos(L.a) * 26 + 0 * L.Y, np.sin(L.a) * 26 + 0 * L.Y, L.Y / 1.6], -1), 3, 761)
    L.lay(slice(0, L.H), np.arange(W), ramp(np.clip(0.60 + 0.45 * shine, 0, 1), ICE), k)
    for vx in (0.155, 0.31, 0.59, 0.70, 0.86):
        for _ in range(5):
            cx = vx * W + rg.normal() * 34
            cabin(cx, g[int(cx) % W] + rg.uniform(3, 12), rg.uniform(7.5, 10))
    for cx in np.sort(rg.uniform(0, W, 210)):
        n = fbm(np.array([[np.cos(cx / W * 2 * np.pi) * 9, np.sin(cx / W * 2 * np.pi) * 9, 5.0]]), 2, 752)[0]
        if n > -0.15:
            L.pine(cx, g[int(cx) % W] + rg.uniform(1, 9), rg.uniform(26, 46), (62, 124, 120), (34, 78, 96), (250, 253, 255))
    return L.done()


SPOTS = {"PEAK": ("the highest peaks, snow blowing off them", [(u, 1 - (FOOT - t + 5) / 256) for u, t, _, _ in PEAKS if t > 190])}


# ---------------------------------------------------------------- the sprites
SPRITES = {**SHARED,
    "CLOUD0": (0, 0, 176, 72), "CLOUD1": (176, 0, 144, 64), "CLOUD2": (320, 0, 112, 48), "GOOSE0": (0, 144, 24, 16), "GOOSE1": (24, 144, 24, 16), "GOOSE2": (48, 144, 24, 16),
    "OWL0": (0, 160, 48, 32), "OWL1": (48, 160, 48, 32), "OWL2": (96, 160, 48, 32), "HALO": (400, 152, 32, 16), "PILLAR": (176, 152, 16, 64), "RAY": (192, 152, 16, 64), "DRIFT": (208, 152, 64, 32),
    "FLAKE0": (288, 152, 16, 16), "FLAKE1": (304, 152, 16, 16), "FLAKE2": (320, 152, 16, 16),
}


def sun(w, h):
    """Small, white and cold"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2), np.arctan2(Y, X)
    edge = 1 - sstep(0.62, 1.0, r)
    add(img, (220, 236, 255), edge * 0.62 * np.exp(-r * 3.0))
    add(img, (255, 248, 226), edge * (np.exp(-(Y / 1.6) ** 2) + np.exp(-(X / 1.6) ** 2)) * np.exp(-r * 2.6) * 0.55)
    add(img, (255, 252, 240), edge * 1.1 * np.exp(-(r / 0.27) ** 4), 0.9)
    over(img, np.array([255, 255, 250.0]), sstep(0.24, 0.21, r))
    return img


def halo(w, h):
    """Across: from its red inner edge to its pale outer one"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    t = X / w + 0.5
    add(img, ramp(t, [(0.10, (255, 150, 110)), (0.30, (255, 226, 180)), (0.48, (255, 255, 255)), (0.75, (200, 226, 255)), (1, (170, 200, 255))]), sstep(0.03, 0.30, t) * np.exp(-np.clip(t - 0.32, 0, 1) * 4.0) * sstep(0.98, 0.75, t))
    return img


def pillar(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    y = np.abs(Y) / (h / 2)
    add(img, (255, 244, 220), np.exp(-(X / (1.2 + 1.8 * y)) ** 2) * (1 - y) ** 1.4 * sstep(0, 2, w / 2 - np.abs(X)))
    return img


def ray(w, h):
    """A strip of the northern lights: a bright green hem, blue and violet above it. Strips stand side by side"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    t = Y / h + 0.5
    add(img, ramp(t, [(0.05, (150, 255, 190)), (0.22, (70, 255, 160)), (0.45, (50, 200, 200)), (0.70, (120, 110, 255)), (1, (190, 80, 255))]), sstep(0.02, 0.10, t) * np.exp(-np.clip(t - 0.09, 0, 1) * 2.7) * sstep(1.0, 0.70, t))
    return img


def drift(w, h):
    """Snow blown off a peak, streaming to the right"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    t = X / w + 0.5
    n = fbm(np.stack([X / 15, Y / 3.4 - X * 0.03, X * 0], -1), 5, 771)
    wide = 0.12 + 0.62 * t
    y = (Y + 7 - 8 * t ** 0.8) / (h / 2)
    k = np.exp(-(y / wide) ** 2) * sstep(0.02, 0.14, t) * (1 - t) ** 0.8 * (0.55 + 1.0 * n)
    over(img, np.array([255, 255, 255.0]), np.clip(k, 0, 0.9) * sstep(0, 3, h / 2 - np.abs(Y)))
    return img


def goose(w, h, k):
    """A snow goose flying right: wings up, level, down"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1, 0.12, -0.85)[k]
    ink, white, shade = np.array([52, 58, 86.0]), np.array([255, 255, 255.0]), np.array([188, 202, 232.0])
    def wing(x0, long, tone):
        root, mid, tip = (x0, 0.5), (x0 - 1.6, 3.6 * up + 0.5), (x0 - 4.0 + abs(up), long * up + 0.3)
        over(img, tone, stroke(X, Y, [root, mid], [1.7, 1.5]))
        over(img, ink, stroke(X, Y, [mid, tip], [1.5, 0.3]))
    wing(-0.5, 5.8, shade)
    over(img, white, stroke(X, Y, [(-3, 0), (-7.5, 0.3)], [1.6, 0.6]))
    over(img, white, oval(X, Y, -0.5, -0.1, 5.0, 1.9))
    over(img, shade, oval(X, Y, -0.6, -1.1, 3.9, 0.8))
    over(img, white, stroke(X, Y, [(3, 0.3), (7.4, 0.9)], [1.2, 0.75]))
    over(img, white, oval(X, Y, 8.0, 1.0, 1.4, 1.1))
    over(img, np.array([244, 142, 88.0]), stroke(X, Y, [(9.0, 0.9), (10.8, 0.5)], [0.75, 0.3]))
    wing(1.2, 6.8, white)
    return img


def owl(w, h, k):
    """A snowy owl flying right, its face turned to you"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1.0, 0.22, -0.70)[k]
    white, shade, spot = np.array([255, 255, 255.0]), np.array([186, 200, 230.0]), np.array([112, 118, 150.0])
    def wing(x0, tone, reach):
        tip = (x0 - reach * 0.45, 12.5 * up + 0.5)
        mid = (x0 + 0.5, 6.8 * up + 1.2)
        a = stroke(X, Y, [(x0 + 1, 0.8), mid, tip], [3.6, 4.0, 1.2])
        for q in range(5):
            b = (x0 - 1 - reach * 0.12 * q, (3.4 + 2.2 * q) * up)
            a = np.maximum(a, stroke(X, Y, [b, (b[0] - 5.2 + 0.3 * q, b[1] - 1.4 + 0.2 * q)], [1.6, 0.6]))
        over(img, tone, a)
        for q in range(3):
            for r in range(4):
                x, y = x0 + 1.2 - 2.6 * q - r * 0.7, (2.2 + 2.7 * r) * up + 0.8 - 0.6 * q
                over(img, spot, oval(X, Y, x, y, 0.75, 0.38) * (a > 0.8) * 0.75)
    wing(-3, shade, 14)
    over(img, shade, stroke(X, Y, [(-6, -0.5), (-14.5, -0.6)], [2.6, 3.0]))
    for q in range(3):
        over(img, spot, stroke(X, Y, [(-11.0 - q * 1.7, 1.7), (-11.0 - q * 1.7, -2.9)], [0.35, 0.35]) * 0.7)
    over(img, white, oval(X, Y, 0, -0.4, 9.5, 4.2, 0.05))
    over(img, shade, oval(X, Y, -0.6, -2.7, 7.6, 1.7, 0.05))
    for q in range(9):
        over(img, spot, oval(X, Y, -6 + (q * 1.7) % 11, -0.6 - (q % 3) * 1.1, 0.8, 0.35) * 0.55)
    over(img, white, oval(X, Y, 10.2, 1.6, 4.9, 4.5))
    over(img, shade, np.clip(oval(X, Y, 10.8, 1.4, 4.0, 3.6) - oval(X, Y, 10.8, 1.4, 3.1, 2.8), 0, 1) * 0.6)
    for x in (9.2, 12.6):
        over(img, np.array([255, 208, 58.0]), oval(X, Y, x, 2.1, 1.15, 1.15))
        over(img, np.array([26, 24, 36.0]), oval(X, Y, x + 0.15, 2.1, 0.6, 0.65))
    over(img, np.array([60, 58, 76.0]), stroke(X, Y, [(11, 1.0), (11.1, -0.4)], [0.65, 0.25]))
    wing(1.5, white, 15)
    return img


def flake(w, h, k):
    """A snowflake with six arms, each kind branched its own way"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    a = np.arctan2(Y, X)
    f = np.abs((a / (np.pi / 3) + 0.5) % 1 - 0.5) * np.pi / 3
    r = np.hypot(X, Y)
    u, v = r * np.cos(f), r * np.sin(f)
    R = (4.6, 6.9, 6.7)[k]
    d = np.where(u < R, v, np.hypot(u - R, v))
    for at, far in (((2.6, 1.5),), ((2.4, 1.6), (4.5, 1.9)), ((3.6, 2.5),))[k]:
        x, y = u - at, v
        t = np.clip(x * 0.5 + y * 0.866, 0, far)
        d = np.minimum(d, np.hypot(x - t * 0.5, y - t * 0.866))
    if k == 2:
        d = np.minimum(d, np.abs(u - 2.0) + 0.1 * (v > 1.2))
    a = np.clip(0.75 - d + 0.35, 0, 1)
    over(img, np.array([255, 255, 255.0]), a)
    add(img, (255, 255, 255), 0.22 * np.exp(-(r / (R * 0.75)) ** 2))
    return img


SHADOW = (164, 184, 222)
snowy = lambda seed, **how: lambda w, h: paper_cloud(w, h, seed, (255, 255, 255), SHADOW, rough=0.10, soft=0.15, dark=0.6, **how)
PAINT = {**STARS, "SUN": sun, "MOON": lambda w, h: full_moon(w, h, 19, (246, 252, 255), (92, 120, 176), (130, 190, 255), 147), "HALO": halo, "PILLAR": pillar, "RAY": ray, "DRIFT": drift,
         "CLOUD0": snowy(31, puffs=100), "CLOUD1": snowy(38, puffs=90), "CLOUD2": snowy(45, puffs=70)}
for _n, _f in (("GOOSE", goose), ("OWL", owl), ("FLAKE", flake)):
    for _k in range(3):
        PAINT["%s%d" % (_n, _k)] = lambda w, h, f=_f, k=_k: f(w, h, k)
