"""Crimson's sky, for tools/skyart.py: black ash lit from below, volcanoes with rivers of lava, a blood moon"""
from skyart import *

BELOW = (-0.15, -0.90, 0.42)                            # the light on the ash comes from the fires
# where (across, 0..1), how high and how wide (rows and columns of the painting, 2 x as big), how wide its crater
VOLCANOES = [(0.206, 196, 330, 34), (0.408, 132, 230, 24), (0.575, 214, 370, 40), (0.795, 162, 270, 28)]
BASE = 236


def make_dome():
    d = Dome()
    rg = np.random.default_rng(51)
    a = np.radians(d.AZ)
    # a ragged ceiling of ash high up, torn open in places, its folds glowing
    warp = np.stack([fbm(d.D * 1.6 + 7 * k, 3, 61 + k) for k in range(3)], -1)
    P = d.D * np.array([1.5, 3.2, 1.5]) + warp * 0.8
    f = fbm(P * 1.5, 6, 64, 0.55)
    roof = sstep(-0.10, 0.34, f + 0.55 * sstep(22, 62, d.EL) - 0.42) * sstep(14, 34, d.EL)
    fold = fbm(P * 2.6 + 3, 5, 65, 0.55, ridged=True)
    d.cover = 0.94 * roof
    d.light = d.cover * np.clip(0.42 * sstep(0.42, 0.90, fold) * (1 - 0.6 * sstep(30, 75, d.EL)) + 0.50 * sstep(0.55, 0.05, roof), 0, 1)
    # banks of it lower down
    for i in range(26):
        w = rg.uniform(12, 24)
        d.cloud(i * 14 + rg.uniform(-5, 5), rg.uniform(7, 15), w, w * rg.uniform(0.20, 0.30), 500 + i, 0.72, puffs=34, sun=BELOW, under=True, rough=0.24)
    for i in range(12):
        w = rg.uniform(24, 40)
        d.cloud(i * 30 + rg.uniform(-9, 9), rg.uniform(16, 27), w, w * rg.uniform(0.24, 0.34), 540 + i, 0.96, puffs=64, sun=BELOW, under=True, rough=0.26, foot=0.16)
    for i, (az, el, w, h) in enumerate([(74, 25, 58, 20), (148, 30, 46, 15), (208, 27, 62, 22), (286, 26, 54, 19)]):       # over the volcanoes
        d.cloud(az, el, w, h, 580 + i, 1.0, puffs=110, sun=BELOW, under=True, rough=0.26, foot=0.18)
    # the fires' light: rising off the volcanoes onto the ash, and glowing cracks in it
    low = np.exp(-(d.EL / 17.0) ** 1.3)
    near = sum(np.exp(-(((d.AZ - u * 360 + 180) % 360 - 180) / (0.085 * w)) ** 2) * np.exp(-((d.EL - 10) / 26.0) ** 2) * h / 214 for u, h, w, _ in VOLCANOES)
    lit = d.light                                                                 # (x cover)
    d.one = np.clip(0.30 * low * (1 - 0.6 * d.cover) + 0.62 * near * (0.25 + 1.1 * lit) + 0.25 * lit, 0, 1) * (0.80 + 0.5 * fbm(P * 2 + 9, 4, 66))
    crack = np.exp(-np.abs(fbm(P * 1.9 + 21, 5, 67)) / 0.030) * sstep(0.35, 0.9, roof) * sstep(20, 34, d.EL) * (1 - sstep(62, 84, d.EL))
    d.two = np.clip(0.75 * crack * sstep(-0.05, 0.35, fbm(d.D * 2.1 + 3, 3, 68)) + 0.25 * near, 0, 1)
    return d.done(1.0), pick_stars(d.cover, 0.8 + 0 * d.EL, 150, 52, (0, 4, 4, 6, 6, 2))


# ---------------------------------------------------------------- the horizon
LAVA = [(0, (120, 14, 6)), (0.35, (232, 64, 12)), (0.65, (255, 150, 34)), (0.88, (255, 224, 110)), (1, (255, 250, 206))]


def volcano(L, u, hgt, half, crater, seed):
    """A broad cone, steeper the higher, with a broken rim; lava wells over it and runs down in rivers that fork"""
    cx = u * L.W
    y0 = max(0, int(BASE - hgt - 10))
    xs = np.arange(int(cx - half), int(cx + half))
    y = np.arange(y0, L.H, dtype=np.float32)[:, None]
    dx = xs[None, :] - cx
    e = np.clip((np.abs(dx) - crater) / (half - crater), 0, 1)
    rough = fbm(np.stack([xs / 19, xs * 0 + seed * 3.3, xs * 0], -1), 4, 601)[None, :]
    up = hgt * (1 - e) ** 1.75 + rough * 9 * sstep(0, 0.2, e) * (1 - e) + (np.abs(dx) < crater) * (3.5 * rough - 7 * np.cos(np.clip(dx / crater, -1, 1) * np.pi / 2))
    surf = BASE - up
    cov = np.clip(y - surf + 0.5, 0, 1)
    t = np.clip((y - (BASE - hgt)) / hgt, 0, 1.3)                                 # 0 at the rim .. 1 at the foot
    fan = dx / (crater + (half - crater) * np.clip(1 - (1 - np.clip(t, 0, 1)) ** (1 / 1.75), 0.02, 1))      # -1..1 along the slope at this height
    p = np.stack([fan * 6, t * 2.2 * np.ones_like(fan), np.zeros_like(fan) + seed * 7], -1)
    spur = fbm(p, 5, 603, ridged=True)
    tone = np.floor((0.60 + 0.75 * spur) * 8 + 0.5) / 8
    col = np.where((dx < 0)[..., None], np.array([124, 52, 56.0]), np.array([84, 32, 46.0])) * tone[..., None]
    col = col + (np.array([44, 20, 30.0]) - col) * (np.exp(-t * 5) * 0.7)[..., None]              # scorched round the crater
    col = screen(col, np.array([255, 120, 60.0]) * (np.exp(-((y - surf - 1) / 1.3) ** 2) * 0.45)[..., None])
    glow, heat = np.zeros(cov.shape), np.zeros(cov.shape)
    rg = np.random.default_rng(seed)
    n = max(3, crater // 7)
    for i in range(n):                                                            # rivers
        at, away = (i + 0.5) / n * 1.7 - 0.85, rg.uniform(-0.25, 0.25)
        far = rg.uniform(0.50, 1.25)
        for fork in range(2):
            t0 = 0.0 if not fork else rg.uniform(0.18, 0.4)
            w = np.clip(t - t0, 0, 9)
            line = at * (0.75 + 0.35 * t) + (away + (0.42 * rg.choice((-1, 1)) if fork else 0)) * w ** 1.2 + 0.09 * fbm(np.stack([t * 4.5, t * 0 + seed + i * 3.1 + 0 * fork, t * 0], -1), 4, 605)
            wide = (0.030 + 0.055 * t) * (0.65 if fork else 1.0)
            k = np.exp(-(np.abs(fan - line) / wide) ** 2.2) * (t > t0) * (1 - sstep(far - 0.30, far, t))
            heat = np.maximum(heat, k * (1 - 0.45 * np.clip(t, 0, 1)))
            glow = np.maximum(glow, 0.55 * np.exp(-(np.abs(fan - line) / (wide * 3.4)) ** 1.4) * (t > t0 - 0.02) * (1 - sstep(far - 0.25, far + 0.05, t)))
    rim = np.exp(-((y - surf - 2) / 4.5) ** 2) * (np.abs(dx) < crater * 1.05)
    heat = np.maximum(heat, rim)
    col = screen(col, np.array([255, 74, 16.0]) * (glow * 0.62)[..., None])
    crust = 0.80 + 0.35 * fbm(np.stack([fan * 30, t * 26 + fan * 0, fan * 0 + seed], -1), 3, 607)
    hot = np.clip(heat * 1.25, 0, 1)
    col = col + (ramp(np.clip(heat * crust, 0, 1), LAVA) - col) * hot[..., None]
    mist = np.clip(t, 0, 1) ** 2.2 * 0.50 * (1 - hot)
    col = col + (np.array([150, 50, 40.0]) - col) * mist[..., None]
    L.lay(slice(y0, L.H), xs, np.clip(col, 0, 255), cov, np.clip(np.maximum(hot, glow * 0.75), 0, 1))


def make_ridge():
    L = Land(41)
    rg, W = L.rg, L.W
    # jagged teeth far away, black against the glow
    order = list(range(26)); rg.shuffle(order)
    for i in order:
        big = rg.uniform(0.45, 1.0)
        L.peak((i + rg.uniform(0.1, 0.9)) / 26 * W, 226, 116 * big, 44 * (0.6 + 0.5 * big), (132, 48, 56), (94, 30, 48), (190, 70, 50), 610 + i, rim=(255, 120, 70), rimk=0.55, jag=20, misty=0.80, lean=rg.uniform(-0.2, 0.2))
    for i in np.argsort([v[1] for v in VOLCANOES]):
        volcano(L, *VOLCANOES[i], 640 + int(i))

    # black crags with fire in their cracks
    def burning(k):
        def paint(col, glow, x, t, deep, left, spur):
            p = np.stack([x * 5, t * 5 + x * 0, x * 0 + k * 3.7], -1)
            c = np.exp(-np.abs(fbm(p, 4, 621)) / 0.035) * sstep(0.12, 0.35, t) * sstep(-0.1, 0.25, fbm(p * 0.5 + 9, 2, 622)) * (deep > 2)
            return col + (ramp(np.clip(c, 0, 1), LAVA) - col) * np.clip(c * 1.3, 0, 1)[..., None], np.clip(c * 1.2, 0, 1)
        return paint
    h = L.outline(214, 22, 91, 6)
    L.ground(h, (92, 34, 42), (70, 24, 34), rim=(110, 40, 20))
    for i in range(34):
        cx, big = (i + rg.uniform(0, 1)) / 34 * W, rg.uniform(0.35, 1.0)
        L.peak(cx, h[int(cx) % W] + 12, 62 * big, 15 * (0.7 + 0.5 * big), (98, 60, 74), (50, 26, 44), (120, 36, 34), 660 + i, rim=(255, 140, 90), rimk=0.5, jag=8, misty=0.55, lean=rg.uniform(-0.5, 0.5), paint=burning(i) if rg.random() < 0.6 else None)

    # a dark keep, its windows burning, and the bones of something huge
    def keep(cx):
        f = h[int(cx) % W] + 10
        for x, w, t in ((0, 24, 30), (-25, 7, 60), (25, 7, 52), (-9, 7, 88), (11, 6, 72)):
            def fn(u, v, w=w, t=t):
                tower = w < 10
                eave = 1 - 20 / t if tower else 1.0
                body = (np.abs(u) < (0.72 + 0.10 * (v > eave - 5 / t) if tower else 1)) & (v < eave) & (v > -0.05) & ~((v > eave - 4 / t) & (np.floor(u * w / 2.6) % 2 == 0) & (not tower))
                roof = tower & (v >= eave) & (np.abs(u) < 1.15 * np.clip(1 - (v - eave) / (1 - eave + 1e-6), 0, 1) ** 1.4)
                win = ((np.abs(u) < 0.20) & (np.floor(v * t / 10) % 2 == 1) & (np.abs((v * t / 10) % 1 - 0.5) < 0.30) if tower else (np.abs((u * 3.5) % 1 - 0.5) < 0.12) & (np.abs(v - 0.55) < 0.14)) & body
                col = np.where((u < 0.1)[..., None], np.array([82, 52, 66.0]), np.array([46, 26, 42.0])) * (0.90 + 0.10 * (np.floor(v * t / 3.5) % 2))[..., None]
                col = np.where(roof[..., None], np.where((u < 0)[..., None], np.array([120, 28, 34.0]), np.array([70, 14, 26.0])), col)
                return np.where(win[..., None], np.array([255, 176, 60.0]), col), (body | roof) * 1.0, win * 1.0
            L.stamp(cx + x, f, w, t, fn, 0.05)
    keep(0.335 * W); keep(0.70 * W)
    def ribs(cx, n, flip):
        f = h[int(cx) % W] + 14
        for i in range(n):
            q = i / (n - 1)
            tall, x = 48 * np.sin(np.pi * (0.22 + 0.62 * q)) , cx + flip * (q - 0.5) * 118
            def fn(u, v):
                bow = 0.55 * np.sin(np.clip(v, 0, 1) * 2.5) - 0.25
                wide = 0.17 * (1 - 0.65 * np.clip(v, 0, 1))
                a = np.clip((wide - np.abs(u - bow * flip)) * 13 + 0.5, 0, 1) * (v < 1)
                return np.where((u - bow * flip < 0)[..., None], np.array([238, 206, 178.0]), np.array([172, 118, 108.0])), a, 0.0
            L.stamp(x, f, 13, tall, fn, 0.02)
    ribs(0.255 * W, 9, 1); ribs(0.655 * W, 8, -1)

    # the near ground: black rock, a river of lava, dead trees with leaves like blood
    g = L.outline(228, 14, 93, 7)
    L.ground(g, (74, 26, 36), (46, 16, 26), rim=(130, 44, 20))
    mid = L.outline(243, 7, 94, 5)
    wide = 2.6 + 2.2 * np.sin(L.a * 7) ** 2
    k = np.exp(-(np.abs(L.Y - mid) / wide) ** 2.4)
    crust = 0.72 + 0.6 * fbm(np.stack([np.cos(L.a) * 60 + 0 * L.Y, np.sin(L.a) * 60 + 0 * L.Y, L.Y / 2.2], -1), 3, 631)
    L.lay(slice(0, L.H), np.arange(W), ramp(np.clip(k * crust, 0, 1), LAVA), np.clip(k * 1.3, 0, 1), 1.0)
    halo = 0.45 * np.exp(-(np.abs(L.Y - mid) / 9.0) ** 1.5) * (L.Y > g)
    L.lay(slice(0, L.H), np.arange(W), np.array([210, 60, 24.0]), halo, 0.8)
    def dead(cx, foot, tall):
        seed = int(rg.integers(0, 1 << 30))
        half = tall * 0.42
        def fn(u, v):
            r = np.random.default_rng(seed)
            X, Y = u * half, v * tall * L.FLAT
            T = tall * L.FLAT
            a = stroke(X, Y, [(0, -2), (r.uniform(-1, 1), T * 0.4), (r.uniform(-2, 2), T * 0.72)], [1.9, 1.3, 0.5])
            leaf = np.zeros(u.shape)
            for _ in range(7):
                y0, sd = r.uniform(0.30, 0.68) * T, r.choice((-1, 1))
                x1, y1 = sd * r.uniform(0.35, 0.95) * half, y0 + r.uniform(0.10, 0.34) * T
                a = np.maximum(a, stroke(X, Y, [(0, y0), (x1 * 0.55, y0 + (y1 - y0) * 0.7), (x1, y1)], [0.9, 0.6, 0.25]))
                leaf = np.maximum(leaf, oval(X, Y, x1 * 0.9, y1 + 0.4, r.uniform(2.6, 4.8), r.uniform(1.6, 2.6)))
            lit = np.where((X < 0)[..., None] | (np.sin(X * 1.9) + np.cos(Y * 2.3) > 0.4)[..., None], np.array([206, 48, 54.0]), np.array([132, 20, 40.0]))
            return np.where((leaf > 0.4)[..., None], lit, np.array([44, 24, 32.0])), np.maximum(a, leaf), 0.0
        L.stamp(cx, foot, half, tall, fn, 0.03)
    for cx in np.sort(rg.uniform(0, W, 95)):
        dead(cx, g[int(cx) % W] + rg.uniform(1, 8), rg.uniform(26, 48))
    for _ in range(170):                                                          # embers in the grass
        x = rg.integers(0, W)
        L.light(x, rg.uniform(g[x] + 3, 254), rg.uniform(0.6, 1.1), (255, 170, 70))
    return L.done()


SPOTS = {"CRATER": ("the volcanoes' craters", [(u, 1 - (BASE - h + 3) / 256) for u, h, _, _ in VOLCANOES])}


# ---------------------------------------------------------------- the sprites
SPRITES = {**SHARED,
    "ASH0": (0, 0, 176, 72), "ASH1": (176, 0, 144, 64), "ASH2": (320, 0, 112, 48), "PLUME": (0, 144, 80, 72), "BOLT0": (80, 144, 24, 64), "BOLT1": (104, 152, 24, 64),
    "DRAGON0": (176, 152, 64, 48), "DRAGON1": (240, 152, 64, 48), "DRAGON2": (304, 152, 64, 48), "FOUNT0": (368, 152, 48, 64), "FOUNT1": (416, 152, 48, 64), "FOUNT2": (464, 152, 48, 64),
    "BAT0": (176, 200, 24, 16), "BAT1": (200, 200, 24, 16), "BAT2": (224, 200, 24, 16), "FLAKE0": (248, 200, 16, 16), "FLAKE1": (264, 200, 16, 16),
}


def sun(w, h):
    """Dim and red behind the ash, streaks of it across"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r = np.hypot(X, Y) / (w / 2)
    edge = 1 - sstep(0.70, 1.0, r)
    add(img, (255, 90, 30), edge * 0.85 * np.exp(-r * 2.6))
    add(img, (255, 160, 60), edge * 1.0 * np.exp(-(r / 0.40) ** 3), 0.8)
    band = fbm(np.stack([X / 22, Y / 3.6, X * 0], -1), 4, 151)
    over(img, ramp(np.clip(0.62 + Y / 44 + 0.35 * band, 0, 1), [(0, (214, 40, 22)), (0.5, (255, 112, 40)), (1, (255, 206, 110))]), sstep(0.36, 0.33, r))
    return img


def plume(w, h):
    """One billow of smoke, glowing below"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    l, c = heap(X, Y + h * 0.42, w * 0.80, h * 0.80, 77, sun=(-0.35, -0.7, 0.6), under=True, puffs=60, foot=0.05, rough=0.22)
    edge = sstep(0, 6, w / 2 - np.abs(X)) * sstep(0, 5, h / 2 - np.abs(Y))
    over(img, ramp(l, [(0, (40, 28, 34)), (0.35, (84, 54, 58)), (0.7, (176, 86, 58)), (1, (246, 146, 74))]), c * edge * 0.95)
    return img


def fountain(w, h, k):
    """Lava thrown up out of a crater"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    rg = np.random.default_rng(90 + k)
    x, y = X / (w / 2), Y / h + 0.5
    add(img, (255, 110, 26), 0.8 * np.exp(-((x / (0.16 + 0.40 * y)) ** 2)) * np.clip(1 - y * 1.05, 0, 1) ** 0.8 * sstep(0, 0.05, y))
    add(img, (255, 226, 120), 1.2 * np.exp(-((x / (0.06 + 0.16 * y)) ** 2)) * np.clip(1 - y * 1.25, 0, 1) ** 0.6 * sstep(0, 0.05, y), 0.5)
    for i in range(34):                                                           # gobs on their way up and over
        vx, vy, t = rg.normal() * 0.42, rg.uniform(1.6, 2.7), rg.uniform(0.15, 1.0)
        px, py = vx * t, vy * t * 0.72 - 1.25 * t * t
        ux, uy = vx, vy * 0.72 - 2.5 * t
        if py < 0.02:
            continue
        s = rg.uniform(0.7, 1.7)
        k_ = stroke(X, Y, [((px - ux * 0.05) * w / 2, (py - uy * 0.05 - 0.5) * h), (px * w / 2, (py - 0.5) * h)], [0.3, s])
        add(img, (255, 150, 44), k_ * 0.9, 0.6)
        add(img, (255, 240, 160), oval(X, Y, px * w / 2, (py - 0.5) * h, s * 0.8, s * 0.8) * 0.8, 0.6)
    return img * (sstep(0, 2, w / 2 - np.abs(X)) * sstep(0, 3, h / 2 - Y))[..., None]


def bolt(w, h, k):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    rg = np.random.default_rng(130 + k)
    pts = [(rg.uniform(-3, 3), h / 2 - 3)]
    while pts[-1][1] > -h / 2 + 5:
        pts.append((np.clip(pts[-1][0] + rg.uniform(-6, 6), -w / 2 + 3, w / 2 - 3), pts[-1][1] - rg.uniform(4, 9)))
    lines = [(pts, 1.1)]
    for j in (len(pts) // 3, len(pts) // 2 + 1):
        b = [pts[j]]
        for _ in range(3):
            b.append((np.clip(b[-1][0] + rg.choice((-1, 1)) * rg.uniform(1, 5), -w / 2 + 2, w / 2 - 2), b[-1][1] - rg.uniform(3, 7)))
        lines.append((b, 0.6))
    for p, s in lines:
        d = np.full(X.shape, 99.0)
        for (x0, y0), (x1, y1) in zip(p, p[1:]):
            t = np.clip(((X - x0) * (x1 - x0) + (Y - y0) * (y1 - y0)) / ((x1 - x0) ** 2 + (y1 - y0) ** 2 + 1e-9), 0, 1)
            d = np.minimum(d, np.hypot(X - x0 - (x1 - x0) * t, Y - y0 - (y1 - y0) * t))
        add(img, (255, 110, 90), 0.55 * s * np.exp(-(d / 2.6) ** 2))
        add(img, (255, 250, 244), 1.3 * s * np.exp(-(d / 0.75) ** 2))
    return img * sstep(0, 2, w / 2 - np.abs(X))[..., None]


def dragon(w, h, k):
    """Flying right: wings up, level, down. Dark, with the fire's light on its belly"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1.0, 0.18, -0.72)[k]
    dark, skin, belly = np.array([52, 18, 30.0]), np.array([96, 30, 38.0]), np.array([214, 92, 48.0])
    def wing(x0, tone, back):
        tip = (x0 - 9 + back, 2 + 18.5 * up)
        wrist = (x0 + 1 + back, 2 + 12.0 * up + 2.5 * (1 - abs(up)))
        root = (x0, 2.0)
        ribs = [tip, (x0 - 15 + back, 1 + 9.5 * up), (x0 - 15 + back, 1 + 2.5 * up - 1.5), (x0 - 9, 0.5)]
        mem = np.zeros(X.shape)                                                   # the skin: triangles from the wrist to its fingers
        for a, b in zip(ribs, ribs[1:]):
            A, B, C = wrist if b != ribs[-1] else root, a, b
            for q in (0, 1):
                A = wrist if q == 0 else root
                area = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])
                if abs(area) < 1e-3:
                    continue
                w0 = ((B[0] - X) * (C[1] - Y) - (B[1] - Y) * (C[0] - X)) / area
                w1 = ((C[0] - X) * (A[1] - Y) - (C[1] - Y) * (A[0] - X)) / area
                w2 = 1 - w0 - w1
                sag = np.minimum(np.minimum(w0 - 0.16 * 4 * np.clip(w1, 0, 1) * np.clip(w2, 0, 1), w1), w2)
                mem = np.maximum(mem, np.clip(sag * 26 + 0.5, 0, 1))
        over(img, (skin * 0.55 + belly * 0.45) * tone, mem)
        for r in ribs[:3]:
            over(img, dark * tone, stroke(X, Y, [wrist, r], [0.85, 0.35]))
        over(img, skin * tone, stroke(X, Y, [root, wrist], [1.5, 1.0]))
        over(img, np.array([240, 200, 160.0]) * tone, stroke(X, Y, [wrist, (wrist[0] + 1.6, wrist[1] + 1.6)], [0.6, 0.2]))
    wing(6, 0.62, 5)
    tail = [(-6, 0.5), (-14, -1.2), (-22, 1.6), (-28, 0.2)]
    over(img, skin, stroke(X, Y, tail, [2.6, 1.7, 0.9, 0.3]))
    over(img, dark, stroke(X, Y, [(-27.5, 0.2), (-30, 2.6)], [1.4, 0.3]))
    over(img, skin, oval(X, Y, 1, 0.4, 9.5, 3.7, -0.06))
    over(img, belly, oval(X, Y, 2, -1.7, 8.0, 1.7, -0.06))
    over(img, skin, stroke(X, Y, [(8, 1.2), (14, 3.6), (19, 4.4)], [2.9, 1.9, 1.7]))
    over(img, belly, stroke(X, Y, [(9, -0.6), (14.5, 2.2)], [1.1, 0.7]))
    over(img, skin, oval(X, Y, 21.5, 4.6, 4.2, 2.2, -0.12))
    over(img, dark, stroke(X, Y, [(19.6, 6.2), (15.4, 9.4)], [0.9, 0.25]))        # horns
    over(img, dark, stroke(X, Y, [(20.6, 6.2), (17.8, 9.8)], [0.8, 0.2]))
    over(img, belly * 0.8, stroke(X, Y, [(21, 3.0), (25, 2.8)], [0.7, 0.5]))
    over(img, np.array([255, 226, 90.0]), oval(X, Y, 21.4, 5.3, 0.9, 0.7))
    for i in range(7):                                                            # spines
        x = -10 + i * 3.4
        over(img, dark, stroke(X, Y, [(x, 3.0 - 0.02 * x * x), (x - 1.4, 5.6 - 0.025 * x * x)], [0.8, 0.15]))
    over(img, skin * 0.8, stroke(X, Y, [(-3, -2), (-7, -5), (-10, -4.6)], [1.4, 0.9, 0.4]))
    wing(2, 1.0, 0)
    return img


def bat(w, h, k):
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    up = (1.0, 0.1, -0.8)[k]
    ink = np.array([38, 14, 26.0])
    for sd in (-1, 1):
        a = stroke(X, Y, [(sd * 0.8, 0.4), (sd * 4.5, 3.4 * up + 1.2), (sd * 10.4, 5.4 * up - 0.2)], [1.5, 1.7, 0.3])
        a = np.maximum(a, stroke(X, Y, [(sd * 4.4, 3.4 * up + 0.8), (sd * 5.6, 3.6 * up - 2.6)], [1.2, 0.2]))
        a = np.maximum(a, stroke(X, Y, [(sd * 7.2, 4.4 * up + 0.5), (sd * 8.4, 4.6 * up - 2.4)], [1.0, 0.2]))
        over(img, ink * (1.25 if sd < 0 else 0.9), a)
        over(img, ink, stroke(X, Y, [(sd * 0.7, 2.0), (sd * 1.2, 3.6)], [0.6, 0.2]))
    over(img, ink * 1.15, oval(X, Y, 0, 0.2, 1.5, 2.3))
    over(img, np.array([255, 120, 60.0]), np.maximum(oval(X, Y, -0.6, 1.2, 0.4, 0.4), oval(X, Y, 0.6, 1.2, 0.4, 0.4)))
    return img


def flake(w, h, k):
    """A flake of ash, one edge still burning"""
    X, Y = plane(w, h)
    img = np.zeros(X.shape + (4,))
    r = np.hypot(X, Y * (1.35 if k else 1.0)) / (4.6 + 2.2 * fbm(np.stack([X / 5, Y / 5, X * 0 + k * 9], -1), 3, 161))
    over(img, np.array([232, 222, 220.0]) * (0.75 + 0.25 * sstep(-4, 4, Y - X))[..., None], np.clip((1 - r) * 4, 0, 1))
    over(img, np.array([255, 140, 60.0]), np.clip((1 - r) * 4, 0, 1) * sstep(0.62, 0.95, r) * (X > 0))
    return img


SMOKE, FIRE = (52, 30, 34), (238, 116, 62)
ash = lambda seed, **how: lambda w, h: paper_cloud(w, h, seed, FIRE, SMOKE, sun=BELOW, under=True, rough=0.24, foot=0.14, **how)
PAINT = {**STARS, "SUN": sun, "MOON": lambda w, h: full_moon(w, h, 20, (255, 116, 84), (104, 10, 22), (255, 60, 40), 143, 5.0), "PLUME": plume,
         "ASH0": ash(5, puffs=100), "ASH1": ash(12, puffs=90), "ASH2": ash(19, puffs=70)}
for _n, _f, _c in (("BOLT", bolt, 2), ("DRAGON", dragon, 3), ("FOUNT", fountain, 3), ("BAT", bat, 3), ("FLAKE", flake, 2)):
    for _k in range(_c):
        PAINT["%s%d" % (_n, _k)] = lambda w, h, f=_f, k=_k: f(w, h, k)
