"""Haven's sky, for tools/skyart.py: heaps of sunny white cloud over green hills and snowy mountains; the Milky Way by night"""
from skyart import *


def make_dome():
    d = Dome()
    rg = np.random.default_rng(11)
    # far banks sink in the haze at the horizon, then heaps of cloud, bigger and clearer the higher they stand
    for i in range(30):
        w = rg.uniform(9, 20)
        d.cloud(i * 12 + rg.uniform(-5, 5), rg.uniform(8, 15), w, w * rg.uniform(0.22, 0.34), 100 + i, 0.62, puffs=34)
    for i in range(13):
        w = rg.uniform(20, 33)
        d.cloud(i * 27.7 + rg.uniform(-7, 7), rg.uniform(17, 27), w, w * rg.uniform(0.28, 0.40), 200 + i, 0.92, puffs=60)
    for i, (az, el, w, h) in enumerate([(38, 21, 50, 19), (112, 27, 42, 15), (176, 19, 56, 21), (246, 25, 46, 17), (318, 20, 52, 18)]):
        d.cloud(az, el, w, h, 300 + i, 1.0, puffs=110)
    for i in range(9):
        w = rg.uniform(16, 30)
        d.cloud(i * 40 + rg.uniform(-12, 12), rg.uniform(44, 62), w, w * 0.30, 400 + i, 0.85, puffs=46)
    # high thin streaks, combed by the wind
    a = np.radians(d.AZ)
    p = np.stack([np.sin(a) * 1.4, np.cos(a) * 1.4, d.EL / 5.0], -1)
    warp = fbm(d.D * 2.4, 3, 21)[..., None]
    comb = sstep(0.12, 0.75, fbm(p * 2.2 + warp * 0.9, 5, 22)) * sstep(24, 40, d.EL) * (1 - sstep(70, 88, d.EL)) * sstep(-0.1, 0.35, fbm(d.D * 1.6 + 5, 3, 23))
    thin = 0.42 * comb * (1 - d.cover)
    d.light = np.where(d.cover + thin > 0.01, (d.light * d.cover + 1.0 * thin), d.light)
    d.cover = d.cover + thin
    d.light = np.where(d.cover > 0.01, np.clip(d.light, 0, 1), 0)

    # the Milky Way: a tilted band with a bright heart, dark lanes, and the dust of stars
    P = d.D + 0.30 * np.stack([fbm(d.D * 1.9 + 9 * k, 3, 31 + k) for k in range(3)], -1)
    wide = np.degrees(np.arcsin(np.clip(d.D @ direc(222, 34), -1, 1))) + 6 * fbm(d.D * 1.7, 3, 35)
    along = d.D @ direc(300, 22)
    band = np.exp(-(wide / 10.5) ** 2) * (0.42 + 0.85 * fbm(P * 5, 5, 36)) * (0.62 + 0.45 * np.clip(along, 0, 1))
    core = np.exp(-(wide / 5.0) ** 2) * (0.16 + 0.9 * sstep(0.1, 1.0, along)) * (0.7 + 0.6 * fbm(P * 7, 4, 37))
    lane = sstep(0.12, 0.72, fbm(P * 6 + 5, 6, 38, 0.52, ridged=True) - 0.03 * np.abs(wide + 1.5)) * np.exp(-(wide / 8) ** 2)
    d.one = np.clip(0.85 * np.clip(band, 0, 1) + 0.25 * core, 0, 1) * (1 - 0.80 * lane) * sstep(3, 20, d.EL)
    dust = (rg.random(d.AZ.shape) < (0.006 + 0.09 * np.clip(band, 0, 1)) * np.cos(np.radians(d.EL))) * (0.25 + 0.75 * rg.random(d.AZ.shape) ** 3)
    d.two = np.clip(0.80 * core * (1 - 0.85 * lane) + dust, 0, 1) * sstep(4, 18, d.EL)
    return d.done(), pick_stars(d.cover, 0.30 + 0.70 * np.clip(band * 1.5, 0, 1), 430, 12)


# ---------------------------------------------------------------- the horizon
def make_ridge():
    L = Land(21)
    rg, W = L.rg, L.W
    # snowy mountains far away, two ranges of them
    def range_(num, base, tall, half, lit, dark, mist, line, seed, misty):
        order = list(range(num)); rg.shuffle(order)
        for i in order:
            big = rg.uniform(0.5, 1.0)
            L.peak((i + rg.uniform(0.1, 0.9)) / num * W, base, tall * big, half * (0.6 + 0.5 * big) * rg.uniform(0.85, 1.2), lit, dark, mist, seed + i,
                   cap=((255, 255, 255), (178, 198, 232)), line=line * (0.4 + 0.75 * big), rim=(255, 255, 255), rimk=0.35, misty=misty)
    range_(13, 212, 138, 104, (146, 168, 214), (104, 126, 184), (178, 206, 238), 0.52, 40, 0.85)
    range_(15, 222, 102, 84, (112, 140, 178), (72, 96, 146), (138, 176, 206), 0.40, 60, 0.75)
    # wooded hills, bluer the farther
    def hills(level, rough, seed, rate, top, bottom, trees, tall, lit, dark, rim=None):
        h = L.outline(level, rough, seed, rate)
        L.ground(h, top, bottom, rim=rim)
        for cx in np.sort(rg.uniform(0, W, trees)):
            n = fbm(np.array([[np.cos(cx / W * 2 * np.pi) * 7, np.sin(cx / W * 2 * np.pi) * 7, seed * 1.0]]), 2, 71)[0]
            if n < -0.12:
                continue                                                          # (woods and clearings)
            foot = h[int(cx) % W] + rg.uniform(1, 16)
            L.pine(cx, foot, tall * rg.uniform(0.7, 1.25), lit, dark)
        return h
    hills(188, 26, 81, 4, (92, 144, 132), (108, 162, 138), 420, 19, (84, 138, 122), (56, 104, 104))
    h = hills(200, 26, 82, 5, (92, 158, 92), (112, 178, 96), 300, 24, (70, 134, 82), (40, 94, 68), (40, 50, 20))

    # fields, a village with a church, two windmills and a castle on that hill: their windows shine at night
    def field(cx, w, c0, c1):
        cols = np.arange(int(cx - w), int(cx + w) + 1)
        y = np.arange(150, 250)
        yy, xx = np.meshgrid(y + 0.5, cols, indexing="ij")
        top = h[cols % W][None, :] + 5
        t = (yy - top) / 13
        a = (np.abs((xx - cx) / w - 0.25 * (t - 0.5)) < 0.8) * np.clip((yy - top) * 1.0, 0, 1) * np.clip(top + 13 - yy, 0, 1)
        row = (np.floor((xx - cx) * 0.24 + t * 1.5) % 2)[..., None]
        L.lay(slice(150, 250), cols, np.array(c0, float) * row + np.array(c1, float) * (1 - row), a)
    for i in range(16):
        field(rg.uniform(0, W), rg.uniform(20, 44), *[((226, 200, 96), (208, 176, 78)), ((150, 200, 96), (128, 184, 84)), ((206, 150, 90), (186, 130, 78)), ((186, 160, 214), (164, 136, 196))][i % 4])

    def house(cx, foot, w, hgt, wall, roof, lights=1, tower=False):
        def fn(u, v):
            eave = 0.45 if not tower else 0.62
            body = (np.abs(u) < 0.80) & (v < eave) & (v >= -0.05)
            top = (v >= eave) & (np.abs(u) < (1 - (v - eave) / (1 - eave)) * 1.0)
            col = np.where((u < 0.15)[..., None], np.array(wall, float), np.array(wall, float) * 0.76)
            rc = np.where((u < 0.1)[..., None], np.array(roof, float), np.array(roof, float) * 0.72)
            win = np.zeros(u.shape, bool)
            for k in range(lights):
                x = (k + 0.5) / lights * 1.5 - 0.75
                win |= (np.abs(u - x) < 0.20 / lights ** 0.5) & (np.abs(v - eave * 0.55) < 0.12)
            col = np.where(win[..., None], np.array([255, 214, 120.0]), col)
            return np.where(top[..., None], rc, col), (body | top) * 1.0, win * 1.0
        L.stamp(cx, foot, w, hgt, fn, 0.05)
    WALL, ROOF = [(246, 236, 214), (232, 214, 184), (240, 224, 226)], [(196, 84, 66), (176, 96, 60), (92, 104, 158), (150, 74, 70)]
    for vx, num in ((330, 17), (905, 12), (1425, 19), (1830, 11)):
        for i in range(num):
            cx = vx + rg.normal() * 48
            foot = h[int(cx) % W] + rg.uniform(4, 22)
            house(cx, foot, rg.uniform(4.2, 6.6), rg.uniform(11, 15), WALL[rg.integers(0, 3)], ROOF[rg.integers(0, 4)], rg.integers(1, 3))
        f = h[vx % W] + 9
        house(vx + 5, f, 8, 14, WALL[0], ROOF[2], 2)
        house(vx - 3, f, 3.6, 34, WALL[0], ROOF[2], 1, True)
    def windmill(cx, turn):
        f = h[int(cx) % W] + 5
        def fn(u, v):
            wide = 0.30 - 0.12 * np.clip(v / 0.6, 0, 1)
            body = (np.abs(u) < wide) & (v < 0.60) & (v > -0.03)
            cap = (v >= 0.58) & (np.hypot(u / 0.20, (v - 0.58) / 0.10) < 1)
            x, y = u * 17, (v - 0.62) * 46 * L.FLAT
            r, a = np.hypot(x, y), np.arctan2(y, x) - turn
            k = np.abs((a / (np.pi / 2) + 0.5) % 1 - 0.5) * (np.pi / 2) * r
            sail = (r < 15) & (k < 1.0) | (r > 4) & (r < 14.5) & (((a / (np.pi / 2) + 0.5) % 1) > 0.5) & (k < 3.6)
            win = (np.abs(u) < 0.06) & (np.abs(v - 0.30) < 0.03)
            col = np.where((u < 0.05)[..., None], np.array([250, 244, 230.0]), np.array([200, 190, 196.0]))
            col = np.where(cap[..., None], np.array([172, 84, 62.0]), col)
            col = np.where(win[..., None], np.array([255, 210, 110.0]), col)
            return np.where(sail[..., None], np.array([255, 250, 236.0]) * np.where(k < 1.0, 0.62, 0.98)[..., None], col), (body | cap | sail) * 1.0, (win & ~sail) * 1.0
        L.stamp(cx, f, 17, 46, fn, 0.03)
    windmill(560, 0.35); windmill(1180, 0.9); windmill(1660, 0.1)
    def castle(cx):
        f = h[int(cx) % W] + 9
        for x, w, t in ((0, 20, 26), (-20, 6, 46), (20, 6, 42), (-7, 5.5, 66), (9, 5, 56)):
            def fn(u, v, w=w, t=t):
                tower = w < 10
                eave = 1 - 13 / t if tower else 1.0
                notch = (v > eave - 3.2 / t) & (np.floor(u * w / 2.2) % 2 == 0) & ~np.bool_(tower)
                body = (np.abs(u) < (0.78 if tower else 1)) & (v < eave) & (v > -0.05) & ~notch
                roof = tower & (v >= eave) & (np.abs(u) < 1.1 * (1 - (v - eave) / (1 - eave + 1e-6)))
                win = (np.abs(u) < 0.22) & ((np.floor(v * t / 9) % 2 == 1) & (np.abs((v * t / 9) % 1 - 0.5) < 0.24)) if tower else (np.abs((u * 3) % 1 - 0.5) < 0.12) & (np.abs(v - 0.5) < 0.12)
                win &= body
                stone = np.where((u < 0.2)[..., None], np.array([222, 216, 222.0]), np.array([164, 160, 182.0])) * (0.94 + 0.06 * (np.floor(v * t / 3) % 2))[..., None]
                col = np.where(win[..., None], np.array([255, 206, 110.0]), stone)
                return np.where(roof[..., None], np.where((u < 0)[..., None], np.array([92, 116, 186.0]), np.array([62, 78, 144.0])), col), (body | roof) * 1.0, win * 1.0
            L.stamp(cx + x, f, w, t, fn, 0.05)
        L.stamp(cx - 7, f - 64, 6, 9, lambda u, v: (np.zeros(u.shape + (3,)) + np.array([226, 70, 70.0]), ((np.abs(u + 0.1) < 0.12) | (u > -0.1) & (v > 0.35) & (u < 1.6 * (v - 0.2) * 0.9)) * 1.0, 0.0))
    castle(740)
    # the near hill: a sunny meadow with round trees and pines
    g = L.outline(224, 15, 83, 6)
    L.ground(g, (126, 192, 86), (86, 150, 70), rim=(60, 60, 10))
    for cx in np.sort(rg.uniform(0, W, 230)):
        foot = g[int(cx) % W] + rg.uniform(1, 10)
        if rg.random() < 0.55:
            L.pine(cx, foot, rg.uniform(22, 40), (72, 142, 74), (34, 88, 58))
        else:
            c = [((136, 196, 84), (62, 130, 62)), ((118, 184, 78), (50, 116, 60)), ((226, 176, 92), (168, 110, 60)), ((244, 178, 200), (196, 116, 156))][rg.choice(4, p=[0.42, 0.36, 0.12, 0.10])]
            L.tree(cx, foot, rg.uniform(7, 12), *c, (104, 74, 52))
    return L.done()


# ---------------------------------------------------------------- the sprites
SPRITES = {**SHARED,
    "CLOUD0": (0, 0, 176, 72), "CLOUD1": (176, 0, 144, 64), "CLOUD2": (320, 0, 112, 48), "CLOUD3": (176, 64, 176, 48),
    "BIRD0": (0, 144, 24, 16), "BIRD1": (24, 144, 24, 16), "BIRD2": (48, 144, 24, 16), "SEED0": (72, 144, 16, 16), "SEED1": (88, 144, 16, 16),
    "EAGLE0": (0, 160, 48, 24), "EAGLE1": (48, 160, 48, 24), "EAGLE2": (96, 160, 48, 24), "RAINBOW": (400, 152, 32, 16),
    "BALLOON0": (176, 152, 40, 56), "BALLOON1": (216, 152, 40, 56), "BALLOON2": (256, 152, 40, 56), "BALLOON3": (296, 152, 40, 56), "BURST": (336, 152, 64, 64),
}


def sun(w, h):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2), np.arctan2(Y, X)
    edge = 1 - sstep(0.66, 1.0, r)
    add(img, (255, 214, 130), edge * 0.70 * np.exp(-r * 3.2))
    ray = 0.5 + 0.5 * np.cos(a * 12 + 0.6 * np.sin(a * 5))
    add(img, (255, 236, 176), edge * ray ** 3 * np.exp(-((r - 0.42) / 0.26) ** 2) * 0.42)
    add(img, (255, 244, 200), edge * 1.1 * np.exp(-(r / 0.36) ** 4), 0.9)
    over(img, np.array([255, 253, 236.0]), sstep(0.32, 0.29, r))
    return img


def balloon(w, h, k):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    A, B = [((232, 72, 70), (255, 244, 226)), ((250, 196, 62), (238, 104, 62)), ((70, 146, 226), (250, 250, 255)), ((104, 184, 98), (255, 226, 120))][k]
    R, cy = w * 0.455, h * 0.155
    x, y = X / R, (Y - cy) / R
    wide = np.where(y > 0, np.sqrt(np.clip(1 - (y / 0.98) ** 2, 0, 1)), np.clip(np.cos(np.clip(-y / 1.62, 0, 1) ** 1.25 * 1.34), 0, 1))     # round on top, narrowing to its mouth
    a = np.clip((wide - np.abs(x)) * R + 0.5, 0, 1) * (y > -1.42)
    g = np.arcsin(np.clip(x / np.maximum(wide, 1e-3), -1, 1)) / np.pi + 0.5        # which gore
    i = np.floor(g * 8)
    pick = {0: i % 2, 1: (i + np.floor((y + 9) * 2.6)) % 2, 2: (np.floor((y + 9 + 0.22 * np.abs((g * 8) % 1 - 0.5) * 2) * 3.1) % 2), 3: ((np.abs((g * 8) % 1 - 0.5) * 0.7 + np.abs(((y + 9) * 1.5) % 1 - 0.5)) < 0.42) * 1.0}[k]
    N = np.stack([x, np.clip(y, -1, 1) * 0.8, np.sqrt(np.clip(1 - x * x, 0, 1)) * 0.8], -1)
    l = 0.60 + 0.48 * sstep(-0.35, 1.0, N @ SUNDIR)
    col = np.where((pick > 0)[..., None], np.array(A, float), np.array(B, float)) * l[..., None]
    col *= (1 - 0.16 * np.exp(-(((g * 8) % 1 - 0.02) / 0.05) ** 2))[..., None]      # seams
    col = np.where(((y < -1.18) | (np.abs(y - 0.02) < 0.055))[..., None], np.array(A, float) * 0.72 * l[..., None] + 18, col)
    over(img, np.clip(col, 0, 255), a)
    add(img, (255, 255, 255), a * 0.5 * np.exp(-(((x + 0.42) / 0.16) ** 2 + ((y - 0.45) / 0.28) ** 2)))
    by = cy - R * 1.42                                                            # ropes and basket
    for sx in (-1, 1):
        over(img, np.array([96, 74, 58.0]), stroke(X, Y, [(sx * R * 0.24, by), (sx * R * 0.17, by - 5)], [0.35, 0.35]))
    bk = (np.abs(X) < R * 0.20) & (Y < by - 4.4) & (Y > by - 9.6)
    over(img, np.where((((X * 1.1).astype(int) + (Y * 1.1).astype(int)) % 2 == 0)[..., None], np.array([186, 130, 74.0]), np.array([150, 100, 56.0])) * np.where(X < 0, 1.05, 0.8)[..., None], bk * 1.0)
    over(img, np.array([218, 168, 104.0]), ((np.abs(X) < R * 0.23) & (np.abs(Y - by + 4.8) < 0.7)) * 1.0)
    return img


def bird(w, h, k):
    """A swallow flying right: wings up, level, down"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1, 0.10, -0.8)[k]
    far = stroke(X, Y, [(1, 0.4), (-0.5 + 1.5 * up, 3.2 * up + 0.8), (-5.5 + 1.2 * abs(up), 5.6 * up + 0.4)], [1.3, 1.0, 0.2])
    over(img, np.array([54, 62, 104.0]), far)
    over(img, np.array([56, 66, 118.0]), stroke(X, Y, [(-1, 0), (-6, 0.6), (-10.5, 2.2)], [1.3, 0.7, 0.15]))
    over(img, np.array([56, 66, 118.0]), stroke(X, Y, [(-1, 0), (-6, -0.3), (-10.5, -1.6)], [1.3, 0.7, 0.15]))
    over(img, np.array([66, 78, 136.0]), oval(X, Y, 1, 0, 5.4, 1.9))
    over(img, np.array([236, 236, 246.0]), oval(X, Y, 1.4, -0.9, 3.9, 1.0))
    over(img, np.array([196, 92, 74.0]), oval(X, Y, 5.4, -0.3, 1.2, 0.8))
    near = stroke(X, Y, [(2.2, 0.4), (1.2 + 1.5 * up, 3.8 * up + 0.3), (-4 + 1.2 * abs(up), 6.8 * up - 0.4)], [1.5, 1.3, 0.25])
    over(img, np.array([78, 92, 158.0]), near)
    return img


def eagle(w, h, k):
    """An eagle gliding right, seen a little from below"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1.0, 0.36, -0.55)[k]
    def wing(x0, reach, lift, tone):
        pts = [(x0, 0.6), (x0 - 1 + reach * 0.45, lift * 0.55 * up + 0.8), (x0 - 3 + reach, lift * up)]
        over(img, np.array([92, 62, 40.0]) * tone, stroke(X, Y, pts, [2.6, 2.5, 1.0]))
        for q in range(5):                                                        # fingers at the tip
            over(img, np.array([58, 38, 28.0]) * tone, stroke(X, Y, [(x0 - 3 + reach * (0.72 + 0.07 * q), lift * up * (0.74 + 0.07 * q)), (x0 - 7 + reach * (0.86 + 0.07 * q) , lift * up * (0.86 + 0.05 * q) - 2.6)], [0.9, 0.3]))
    wing(-1, -15, 8.5, 0.72)
    over(img, np.array([244, 240, 232.0]), stroke(X, Y, [(-6, 0), (-13.5, 0.4)], [1.2, 2.6]))
    over(img, np.array([96, 64, 42.0]), oval(X, Y, 0, 0, 8.5, 2.5))
    over(img, np.array([250, 248, 240.0]), oval(X, Y, 8.2, 0.7, 2.9, 1.8))
    over(img, np.array([244, 186, 60.0]), stroke(X, Y, [(10.6, 0.7), (12.4, 0.0)], [0.9, 0.4]))
    over(img, np.array([30, 24, 24.0]), oval(X, Y, 9.2, 1.1, 0.45, 0.45))
    wing(2, 17, 9.5, 1.0)
    return img


def seed(w, h, k):
    """A dandelion seed on its parachute"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    t = 0.18 if k else -0.12
    x, y = X * np.cos(t) + Y * np.sin(t), -X * np.sin(t) + Y * np.cos(t)
    white = np.array([255, 255, 255.0])
    for q in range(-4, 5):
        a = q * 0.27
        over(img, white, stroke(x, y, [(0, 0.2), (np.sin(a) * 5.6, 0.4 + np.cos(a) * 4.9)], [0.35, 0.42]) * 0.85)
        over(img, white, oval(x, y, np.sin(a) * 5.8, 0.6 + np.cos(a) * 5.0, 0.75, 0.75) * 0.9)
    over(img, np.array([236, 226, 200.0]), stroke(x, y, [(0, 0.4), (0, -4.4)], [0.35, 0.35]))
    over(img, np.array([150, 116, 74.0]), oval(x, y, 0, -5.2, 0.9, 1.6))
    return img


def burst(w, h):
    """One shell of a firework, white: it takes any color"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r, a = np.hypot(X, Y) / (w / 2 - 2), np.arctan2(Y, X)
    k = np.zeros(r.shape)
    for q in range(18):
        t = q / 18 * 2 * np.pi
        far = 0.92 if q % 2 else 0.70
        u, v = (X * np.cos(t) + Y * np.sin(t)) / (w / 2 - 2), (-X * np.sin(t) + Y * np.cos(t))
        k += (u > 0.12) * np.clip(1 - np.abs(u - far) / (far - 0.1) * (u < far), 0, 1) ** 1.7 * (u < far) * np.exp(-(v / 0.55) ** 2) * 0.62
        k += 1.1 * np.exp(-(np.hypot((u - far) * (w / 2 - 2), v) / 1.25) ** 2) + 0.25 * np.exp(-(np.hypot((u - far) * (w / 2 - 2), v) / 2.8) ** 2)
    add(img, (255, 255, 255), np.clip(k, 0, 1))
    return img


def rainbow(w, h):
    """Across: from its inner edge to the outer one"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    t = X / w + 0.5
    col = ramp(t, [(0.08, (96, 40, 160)), (0.24, (110, 70, 255)), (0.40, (60, 170, 255)), (0.54, (70, 235, 110)), (0.68, (250, 240, 70)), (0.80, (255, 150, 50)), (0.93, (255, 60, 60))])
    add(img, col, sstep(0.02, 0.22, t) * sstep(0.98, 0.80, t))
    return img


SHADOW = (178, 188, 214)
PAINT = {**STARS, "SUN": sun, "MOON": lambda w, h: full_moon(w, h, 20, (255, 252, 240), (104, 112, 158), (150, 170, 230)), "BURST": burst, "RAINBOW": rainbow,
         "CLOUD0": lambda w, h: paper_cloud(w, h, 3, (255, 255, 255), SHADOW, puffs=100), "CLOUD1": lambda w, h: paper_cloud(w, h, 8, (255, 255, 255), SHADOW, puffs=90),
         "CLOUD2": lambda w, h: paper_cloud(w, h, 14, (255, 255, 255), SHADOW, puffs=70), "CLOUD3": lambda w, h: paper_cloud(w, h, 23, (255, 255, 255), SHADOW, puffs=110, tall=0.8)}
for _k in range(4):
    PAINT["BALLOON%d" % _k] = lambda w, h, k=_k: balloon(w, h, k)
for _k in range(3):
    PAINT["BIRD%d" % _k] = lambda w, h, k=_k: bird(w, h, k)
    PAINT["EAGLE%d" % _k] = lambda w, h, k=_k: eagle(w, h, k)
for _k in range(2):
    PAINT["SEED%d" % _k] = lambda w, h, k=_k: seed(w, h, k)
