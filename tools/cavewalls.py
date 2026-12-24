"""More mine back walls: every world gets its own cave type for each 25-floor
band (a new look after every boss). Imported by blockart_gen.py.
Letters as in blockart_gen.py: 0-4 palette shades, a/A glow (animated in blockart.c)."""
import math
import random

from cavefinish import haze

T = 64


def wrapd(ax, ay, bx, by):
    dx = abs(ax - bx); dy = abs(ay - by)
    dx = min(dx, T - dx); dy = min(dy, T - dy)
    return math.hypot(dx, dy)


def voronoi(G, rnd, n, fill="2", edge="0", lit="3", shades=None, edgew=1.0, pts=None):
    pts = pts or [(rnd.uniform(0, T), rnd.uniform(0, T)) for _ in range(n)]
    shades = shades or [fill]
    owner = {}
    for y in range(T):
        for x in range(T):
            ds = sorted((wrapd(x + 0.5, y + 0.5, px, py), i) for i, (px, py) in enumerate(pts))
            owner[(x, y)] = ds[0][1]
            if ds[1][0] - ds[0][0] < edgew:
                G.set(x, y, edge)
            else:
                G.set(x, y, shades[ds[0][1] % len(shades)])
    # light the top-left inner edge of every cell
    if lit:
        for y in range(T):
            for x in range(T):
                if G.get(x, y) != edge and (G.get(x, y - 1) == edge or G.get(x - 1, y) == edge):
                    G.set(x, y, lit)
    return pts, owner


def hexpts(nx, ny, rnd, jitter):
    """Hex cell centers that tile the 64x64 wall exactly (ny must be even)."""
    sx, sy = T / nx, T / ny
    return [((i * sx + (j % 2) * sx / 2 + rnd.uniform(-jitter, jitter)) % T, (j * sy + rnd.uniform(-jitter, jitter)) % T)
            for j in range(ny) for i in range(nx)]


def line(G, ax, ay, bx, by, c, every=1):
    n = int(max(abs(bx - ax), abs(by - ay), 1))
    for i in range(n + 1):
        if i % every == 0:
            G.set(int(round(ax + (bx - ax) * i / n)), int(round(ay + (by - ay) * i / n)), c)


def disc(G, cx, cy, r, c, ring=None):
    for y in range(int(cy - r - 1), int(cy + r + 2)):
        for x in range(int(cx - r - 1), int(cx + r + 2)):
            d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
            if d < r:
                G.set(x, y, c if not ring or d < r - 1 else ring)


def noise(G, rnd, chars, n, on=None):
    for _ in range(n):
        x, y = rnd.randrange(T), rnd.randrange(T)
        if on is None or G.get(x, y) in on:
            G.set(x, y, rnd.choice(chars))


def branch(G, rnd, x, y, a, n, c, split=0.12, turn=0.35, depth=0):
    for i in range(n):
        G.set(int(x), int(y), "b" if c == "a" and depth and i > n // 3 else c)
        a += rnd.uniform(-turn, turn)
        x += math.cos(a); y += math.sin(a)
        if depth < 3 and rnd.random() < split:
            branch(G, rnd, x, y, a + rnd.choice([-1, 1]) * rnd.uniform(0.5, 1.1), n // 2, c, split, turn, depth + 1)


# ------------------------------------------------------------- Crimson World
def bw_ash(G, rnd):
    ph = rnd.uniform(0, 6)
    for y in range(T):
        for x in range(T):
            v = y + 3 * math.sin(x * 2 * math.pi / T * 2 + ph) + 1.5 * math.sin(x * 2 * math.pi / T * 5)
            G.set(x, y, "1234321"[int(v / 3) % 7] if int(v) % 9 else "0")
    noise(G, rnd, "01", 400)
    for _ in range(9):  # cinder clusters
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        for _ in range(7):
            G.set(cx + rnd.randrange(-2, 3), cy + rnd.randrange(-1, 2), "a")
        G.set(cx, cy, "A")
    for _ in range(3):
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(8, 16)):
            G.set(x, y, "a"); x += rnd.choice([1, 1, 0]); y += rnd.choice([0, 1])


def bw_bloodstone(G, rnd):
    voronoi(G, rnd, 22, edge="a", shades=["1", "2", "2", "3"], lit="4", edgew=1.4)
    noise(G, rnd, "0", 260, on=("1", "2", "3"))
    noise(G, rnd, "A", 30, on=("a",))
    for _ in range(14):  # dark pits in the stones
        x, y = rnd.randrange(T), rnd.randrange(T)
        if G.get(x, y) in ("2", "3"):
            G.set(x, y, "0"); G.set(x + 1, y, "0")


def bw_obsidian(G, rnd):
    G.rect(0, 0, T, T, "1")
    # big glassy facets: cut the wall with straight lines, each side a little lighter
    for _ in range(9):
        a = rnd.uniform(0, math.pi); ox, oy = rnd.uniform(0, T), rnd.uniform(0, T)
        nx, ny = math.cos(a), math.sin(a)
        for y in range(T):
            for x in range(T):
                d = (x - ox) * nx + (y - oy) * ny
                d = (d + T * 4) % T - T / 2
                if abs(d) < 0.6:
                    G.set(x, y, "4")
                elif 0 < d < 9 and G.get(x, y) in "12":
                    G.set(x, y, str(min(3, int(G.get(x, y)) + 1)))
    noise(G, rnd, "0", 300, on=("1",))
    for _ in range(3):  # glowing fault lines
        x, y = rnd.randrange(T), rnd.randrange(T)
        dx = rnd.choice([1, -1])
        for i in range(rnd.randrange(30, 60)):
            G.set(x, y, "a" if i % 7 else "A")
            if i % 4 < 3: G.set(x + 1, y, "b")
            x += dx if rnd.random() < 0.7 else 0; y += 1


def bw_hexlava(G, rnd):
    pts = hexpts(4, 6, rnd, 1.0)
    voronoi(G, rnd, 0, edge="a", shades=["1", "2", "1", "3"], lit="4", edgew=1.6, pts=pts)
    noise(G, rnd, "0", 300, on=("1", "2", "3"))
    for (px, py) in pts:  # hot junctions + crust cracks
        G.set(int(px), int(py), "2")
    for y in range(T):
        for x in range(T):
            if G.get(x, y) == "a" and sum(G.get(x + dx, y + dy) == "a" for dx in (-1, 0, 1) for dy in (-1, 0, 1)) >= 6:
                G.set(x, y, "A")


# --------------------------------------------------------------- Frost World
def bw_snowdrift(G, rnd):
    ph = rnd.uniform(0, 6)
    for y in range(T):
        for x in range(T):
            v = y * 1.0 + 4 * math.sin(x * 2 * math.pi / T + ph) + 2 * math.sin(x * 2 * math.pi / T * 3 + ph)
            k = int(v) % 16
            G.set(x, y, "4" if k < 2 else "3" if k < 7 else "2" if k < 13 else "1")
    noise(G, rnd, "34", 300)
    for _ in range(7):  # blue ice lenses
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        for x in range(-5, 6):
            h = int(2 * math.sqrt(max(0, 1 - (x / 6) ** 2)))
            for y in range(-h, h + 1):
                G.set(cx + x, cy + y, "0" if abs(y) == h else "1")
        G.set(cx - 2, cy, "a")
    noise(G, rnd, "a", 26)
    noise(G, rnd, "A", 14)


def bw_icicles(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 260)
    for row in range(4):
        y0 = row * 16
        G.rect(0, y0, T, 2, "4"); G.rect(0, y0 + 2, T, 1, "3")
        x = rnd.randrange(4)
        while x < T:
            L = rnd.randrange(4, 13); w = rnd.choice([1, 2, 2, 3])
            for i in range(L):
                ww = max(0, w - i * w // L)
                for k in range(-ww, ww + 1):
                    G.set(x + k, y0 + 3 + i, "3" if k < 0 else "2" if k > 0 else "4")
            G.set(x, y0 + 3 + L, "a")
            G.set(x, y0 + 5 + L, "a")
            if rnd.random() < 0.5:
                G.set(x, y0 + 7 + L, "A")
            x += rnd.randrange(3, 7)


def bw_rime(G, rnd):
    G.rect(0, 0, T, T, "2")
    for row in range(T // 10 + 1):  # frosted stone courses
        y = row * 10
        G.rect(0, y, T, 1, "0"); G.rect(0, y + 1, T, 1, "3")
        x = rnd.randrange(14) + (row % 2) * 7
        while x < T + 14:
            G.rect(x, y, 1, 10, "0"); G.rect(x + 1, y + 1, 1, 9, "3")
            x += 14
    noise(G, rnd, "13", 360, on=("2",))
    for _ in range(9):  # frost ferns growing over it
        branch(G, rnd, rnd.randrange(T), rnd.randrange(T), rnd.uniform(0, 6.28), rnd.randrange(8, 14), "a", 0.25, 0.25)
    noise(G, rnd, "A", 18, on=("a",))


def bw_aurora(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise(G, rnd, "12", 500)
    for k in range(3):  # aurora ribbons through dark ice
        ph = rnd.uniform(0, 6); y0 = k * 21 + rnd.randrange(6)
        for x in range(T):
            yc = y0 + 4 * math.sin(x * 2 * math.pi / T * 2 + ph) + 2 * math.sin(x * 2 * math.pi / T * 3)
            for dy in range(-3, 4):
                c = "A" if dy == 0 else "a" if abs(dy) == 1 else "3" if abs(dy) == 2 else "2"
                if G.get(x, int(yc + dy)) not in ("A",):
                    G.set(x, int(yc + dy), c)
    for _ in range(6):  # ice fractures
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(6, 12)):
            G.set(x, y, "4"); x += 1; y += rnd.choice([0, 1, 1])


def bw_permafrost(G, rnd):
    for y in range(T):
        for x in range(T):
            v = y + 1.5 * math.sin(x * 2 * math.pi / T * 3)
            G.set(x, y, "1232101"[int(v / 4) % 7])
    noise(G, rnd, "0123", 600)
    for _ in range(4):  # ammonite fossils
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        disc(G, cx + 0.7, cy + 0.7, 6.0, "0")
        disc(G, cx, cy, 5.5, "3")
        for i in range(70):
            a = i * 0.18; r = 0.6 + i * 0.07
            G.set(int(cx + r * math.cos(a)), int(cy + r * math.sin(a)), "a" if i % 9 else "A")
    for _ in range(4):  # ice veins
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(10, 24)):
            G.set(x, y, "4"); x += 1; y += rnd.choice([-1, 0, 1])


def bw_lattice(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 400)
    for (cx, cy) in ((16, 16), (48, 48), (48, 16), (16, 48)):  # snowflake crystals
        for k in range(6):
            a = k * math.pi / 3 + 0.26
            for i in range(14):
                x, y = cx + math.cos(a) * i, cy + math.sin(a) * i
                G.set(int(x), int(y), "a")
                if i in (5, 9):
                    for s in (-1, 1):
                        for j in range(1, 5 - i // 5):
                            G.set(int(x + math.cos(a + s * 1.05) * j), int(y + math.sin(a + s * 1.05) * j), "a" if j < 3 else "b")
            G.set(int(cx + math.cos(a) * 14), int(cy + math.sin(a) * 14), "A")
        G.set(cx, cy, "A")
    for y in range(T):  # faint frost grid
        for x in range(T):
            if (x + y) % 16 == 0 and G.get(x, y) in "012":
                G.set(x, y, "3")


# -------------------------------------------------------------- Fungal World
def bw_moss(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 400)
    for _ in range(12):  # moss cushions
        cx, cy, r = rnd.randrange(T), rnd.randrange(T), rnd.uniform(3, 7)
        for y in range(int(cy - r), int(cy + r + 1)):
            for x in range(int(cx - r - 2), int(cx + r + 3)):
                d = math.hypot((x - cx) / 1.3, y - cy)
                if d < r and rnd.random() < 0.9:
                    G.set(x, y, "4" if y < cy - r * 0.4 else "3")
        G.rect(int(cx - r), int(cy + r), int(r * 2), 1, "0")
    for _ in range(5):  # roots
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(12, 24)):
            G.set(x, y, "0"); y += 1; x += rnd.choice([0, 0, 1, -1])
    noise(G, rnd, "a", 30, on=("3", "4"))     # dew drops
    noise(G, rnd, "A", 14, on=("3", "4"))


def bw_spores(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "023", 500)
    for _ in range(16):  # spore pods
        cx, cy, r = rnd.randrange(T), rnd.randrange(T), rnd.uniform(2, 4.5)
        disc(G, cx, cy, r, "3", ring="a")
        disc(G, cx - 0.5, cy - 0.5, max(1, r * 0.45), "A")
        G.set(int(cx + r * 0.4), int(cy + r * 0.5), "2")


def bw_roots(G, rnd):
    G.rect(0, 0, T, T, "0")
    for _ in range(26):  # a dense tangle of roots, light on top, dark under
        x, y = rnd.randrange(T), rnd.randrange(T)
        a = rnd.uniform(0, 6.28); w = rnd.choice([1, 2, 2, 3])
        for i in range(rnd.randrange(30, 60)):
            for k in range(w):
                G.set(int(x), int(y) + k, "3" if k == 0 else "2")
            G.set(int(x), int(y) + w, "0")
            a += rnd.uniform(-0.3, 0.3); x += math.cos(a); y += math.sin(a) * 0.6
    noise(G, rnd, "1", 300, on=("2",))
    noise(G, rnd, "4", 120, on=("3",))
    for y in range(T):          # the tops of the roots catch the light, bark lines run along them
        for x in range(T):
            if G.get(x, y) in "34" and G.get(x, y - 1) in "01" and (x * 5 + y * 3) % 7 < 4: G.set(x, y, "4")
            elif G.get(x, y) == "2" and (x + y * 2) % 5 == 0: G.set(x, y, "1")
    for _ in range(5):  # glowing sap running along some roots
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(8, 20)):
            if G.get(x, y) in ("2", "3"):
                G.set(x, y, "a" if i % 5 else "A")
                if G.get(x, y + 1) in "123": G.set(x, y + 1, "b")
            x += 1; y += rnd.choice([0, 0, 1, -1])


def bw_glowcap(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 450)
    for _ in range(9):  # clusters of glowing caps on short stems
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        for k in range(rnd.randrange(2, 4)):
            x, y, r = cx + rnd.randrange(-4, 5), cy + rnd.randrange(-2, 3), rnd.choice([2, 2, 3, 4])
            G.rect(x, y, 1, r + 2, "3")
            for dy in range(r):
                w = int(r * math.sqrt(1 - (dy / r) ** 2)) if dy else r
                G.rect(x - w, y - dy, w * 2 + 1, 1, "a")
            G.set(x - 1, y - r + 1, "A"); G.set(x + 1, y - 1, "A")
            if r > 2: G.set(x, y - r + 1, "A"); G.set(x - 2, y - 1, "A")
            for i in range(-r + 1, r): G.set(x + i, y + 1, "3" if i == 0 else "b" if (i + r) % 2 else "0")


def bw_hive(G, rnd):
    pts = hexpts(7, 8, rnd, 0.0)
    _, owner = voronoi(G, rnd, 0, edge="4", shades=["1"], lit="3", edgew=1.3, pts=pts)
    full = {i for i in range(len(pts)) if rnd.random() < 0.45}
    for (x, y), i in owner.items():
        if i in full and G.get(x, y) in ("1", "3"):
            G.set(x, y, "a")
    for i in full:  # a shine on each honey cell
        px, py = pts[i]
        G.set(int(px) - 1, int(py) - 1, "A")
    noise(G, rnd, "0", 160, on=("1",))


def bw_lichen(G, rnd):
    G.rect(0, 0, T, T, "2")
    y = 0
    while y < T:  # old ruin blocks
        h = rnd.choice([8, 8, 12])
        x = rnd.randrange(10)
        while x < T + 10:
            w = rnd.randrange(10, 18)
            G.rect(x, y, 1, h, "0"); G.rect(x + 1, y + 1, w - 2, 1, "3")
            x += w
        G.rect(0, y, T, 1, "0")
        y += h
    noise(G, rnd, "13", 400, on=("2",))
    for _ in range(14):  # lichen patches
        cx, cy = rnd.randrange(T), rnd.randrange(T)
        for _ in range(rnd.randrange(10, 26)):
            G.set(cx + rnd.randrange(-3, 4), cy + rnd.randrange(-2, 3), rnd.choice("a4"))
        G.set(cx, cy, "A")


def bw_marrow(G, rnd):
    for y in range(T):
        for x in range(T):  # fleshy ribs
            v = math.sin((x + 3 * math.sin(y * 2 * math.pi / T * 2)) * 2 * math.pi / 8)
            G.set(x, y, "4" if v > 0.85 else "3" if v > 0.4 else "2" if v > -0.3 else "1" if v > -0.8 else "0")
    for _ in range(7):  # veins
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(rnd.randrange(18, 40)):
            G.set(x, y, "a")
            if G.get(x - 1, y) not in "aA": G.set(x - 1, y, "b")
            x += rnd.choice([0, 1, -1]); y += 1
            if rnd.random() < 0.08:
                G.set(x + 1, y, "A")
    noise(G, rnd, "A", 10, on=("a",))


def bw_mycelweb(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 420)
    nodes = [(rnd.randrange(T), rnd.randrange(T)) for _ in range(12)]
    for i, (ax, ay) in enumerate(nodes):  # threads to the nearest nodes (wrapping)
        near = sorted(nodes, key=lambda p: wrapd(ax, ay, p[0], p[1]))[1:4]
        for (bx, by) in near:
            if abs(bx - ax) > T / 2: bx += T if bx < ax else -T
            if abs(by - ay) > T / 2: by += T if by < ay else -T
            mx, my = (ax + bx) / 2 + rnd.uniform(-4, 4), (ay + by) / 2 + rnd.uniform(-4, 4)
            line(G, ax, ay, mx, my, "a"); line(G, mx, my, bx, by, "a")
            for q in (0.42, 0.5, 0.58): G.set(int(round(mx + (bx - ax) * (q - 0.5))), int(round(my + (by - ay) * (q - 0.5))), "b")
    for (x, y) in nodes:
        for dy in range(-2, 3):
            for dx in range(-2, 3):
                m = dx * dx + dy * dy
                if m <= 5: G.set(x + dx, y + dy, "A" if m <= 2 and dx + dy < 2 else "b" if m >= 4 and dx + dy > 0 else "a")


# ----------------------------------------------------------- Celestial World
def bw_moonstone(G, rnd):
    G.rect(0, 0, T, T, "3")
    for row in range(T // 16):  # big pale blocks
        y = row * 16
        G.rect(0, y, T, 1, "0")
        x = (row % 2) * 16
        while x < T + 16:
            G.rect(x, y, 1, 16, "0"); G.rect(x + 1, y + 1, 30, 1, "4")
            x += 32
    noise(G, rnd, "24", 500, on=("3",))
    for _ in range(14):  # small craters
        cx, cy, r = rnd.randrange(T), rnd.randrange(T), rnd.uniform(1.5, 3.5)
        disc(G, cx, cy, r, "2")
        disc(G, cx + 0.6, cy + 0.6, r * 0.6, "1")
        G.set(int(cx - r * 0.6), int(cy - r * 0.6), "4")
    for _ in range(3):  # moon glyphs
        x, y = rnd.randrange(T), rnd.randrange(T)
        for i in range(9):
            a = i * 0.45 - 1
            G.set(int(x + 3 * math.cos(a)), int(y + 3 * math.sin(a)), "a")
        G.set(x - 1, y, "A")


def bw_comets(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise(G, rnd, "12", 360)
    for _ in range(7):  # comet trails running down-left to up-right
        x, y = rnd.randrange(T), rnd.randrange(T)
        L = rnd.randrange(10, 22)
        for i in range(L):
            G.set(x - i, y + i // 2, "a" if i < L * 0.45 else "b" if i < L * 0.7 else "z")
            if i < 4:
                G.set(x - i, y + i // 2 + 1, "a" if i < 2 else "b")
        G.set(x, y, "A"); G.set(x + 1, y, "A")
    noise(G, rnd, "a", 18, on=("0", "1"))


def bw_prism(G, rnd):
    S2 = 16
    for y in range(T):
        for x in range(T):
            cx, cy = x % S2, y % S2
            tri = (cx > cy) ^ ((x // S2 + y // S2) % 2 == 1)
            G.set(x, y, "3" if tri else "1")
            if cx == cy or cx == 0 or cy == 0:
                G.set(x, y, "a" if (x + y) % 6 else "A")
    noise(G, rnd, "24", 300, on=("1", "3"))
    noise(G, rnd, "0", 160, on=("1",))


def bw_gravity(G, rnd):
    for y in range(T):
        for x in range(T):
            d = wrapd(x + 0.5, y + 0.5, 32, 32)
            a = math.atan2(y - 32, x - 32)
            v = d + 2.0 * math.sin(a * 3 + d * 0.15)
            k = int(v) % 6
            G.set(x, y, "a" if k == 0 and d > 4 else "3" if k == 1 else "2" if k < 4 else "1")
    disc(G, 32, 32, 4, "0", ring="A")
    noise(G, rnd, "0", 300, on=("1", "2"))


def bw_constellations(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise(G, rnd, "1", 400)
    noise(G, rnd, "2", 80)
    haze(G, random.Random(6), 0.2, "nn1op")
    for _ in range(5):
        pts = [(rnd.randrange(T), rnd.randrange(T))]
        for _ in range(rnd.randrange(3, 6)):
            px, py = pts[-1]
            pts.append((px + rnd.randrange(-10, 11), py + rnd.randrange(-10, 11)))
        for (ax, ay), (bx, by) in zip(pts, pts[1:]):
            line(G, ax, ay, bx, by, "3", every=2)
        for (x, y) in pts:
            G.set(x, y, "A"); G.set(x + 1, y, "b"); G.set(x - 1, y, "a"); G.set(x, y + 1, "b"); G.set(x, y - 1, "a")
    noise(G, rnd, "a", 30, on=("0", "1"))


def bw_solar(G, rnd):
    voronoi(G, rnd, 30, edge="a", shades=["3", "2", "3", "4"], lit=None, edgew=1.1)
    for y in range(T):
        for x in range(T):
            if G.get(x, y) == "a" and rnd.random() < 0.12:
                G.set(x, y, "A")
    noise(G, rnd, "4", 200, on=("3",))
    noise(G, rnd, "1", 200, on=("2",))


def bw_reef(G, rnd):
    G.rect(0, 0, T, T, "1")
    noise(G, rnd, "02", 400)
    for _ in range(8):  # coral growths from the bottom up
        x, y = rnd.randrange(T), rnd.randrange(T)
        branch(G, rnd, x, y, -math.pi / 2 + rnd.uniform(-0.4, 0.4), rnd.randrange(10, 18), "3", 0.2, 0.3)
    for y in range(T):
        for x in range(T):
            if G.get(x, y) == "3" and G.get(x - 1, y) not in ("3", "4"):
                G.set(x, y, "4")
                if G.get(x + 1, y) in "012": G.set(x + 1, y, "2")
    for y in range(T):          # the ends of the branches catch the light
        for x in range(T):
            if G.get(x, y) in ("3", "4") and G.get(x, y - 1) in "012" and G.get(x - 1, y - 1) in "012" and G.get(x + 1, y - 1) in "012":
                G.set(x, y, "y"); G.set(x, y - 1, "z")
    for _ in range(40):  # glowing polyps on the tips
        x, y = rnd.randrange(T), rnd.randrange(T)
        if G.get(x, y) in ("3", "4", "y"):
            G.set(x, y, rnd.choice("aaA"))


def bw_eclipse(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise(G, rnd, "1", 300)
    for (cx, cy, r) in ((20, 22, 9), (50, 50, 6), (52, 12, 4)):
        for y in range(int(cy - r - 6), int(cy + r + 7)):
            for x in range(int(cx - r - 6), int(cx + r + 7)):
                d = math.hypot(x + 0.5 - cx, y + 0.5 - cy)
                a = math.atan2(y - cy, x - cx)
                corona = r + 1.5 + 2.5 * abs(math.sin(a * 4))
                if d < r:
                    G.set(x, y, "0")
                elif d < r + 1:
                    G.set(x, y, "A")
                elif d < corona:
                    G.set(x, y, "a" if d < r + 1.9 else "b" if d < r + 2.7 else "y")
                elif d < corona + 1.5:
                    G.set(x, y, "z")
    noise(G, rnd, "2", 40, on=("0", "1"))


def bw_quasar(G, rnd):
    G.rect(0, 0, T, T, "0")
    noise(G, rnd, "12", 360)
    for (cx, cy) in ((32, 32), (6, 10)):
        for k in range(2):  # twin jets
            a = rnd.uniform(0, math.pi) + k * math.pi
            for i in range(30):
                for w in (-1, 0, 1):
                    G.set(int(cx + math.cos(a) * i - math.sin(a) * w * (1 + i / 15)),
                          int(cy + math.sin(a) * i + math.cos(a) * w * (1 + i / 15)), "a" if w == 0 and i < 22 else "b" if w == 0 else "y" if i < 16 else "z")
        disc(G, cx, cy, 2.5, "A")
        for i in range(80):  # accretion disc
            a = i * 0.08; r = 5 + 2 * math.sin(i)
            G.set(int(cx + math.cos(a) * r * 1.6), int(cy + math.sin(a) * r * 0.6), "y" if i % 3 else "4")
    noise(G, rnd, "a", 16, on=("0", "1"))


def bw_horizon(G, rnd):
    for y in range(T):
        for x in range(T):
            dx, dy = x + 0.5 - 32, y + 0.5 - 32
            d = math.hypot(dx, dy); a = math.atan2(dy, dx)
            v = math.sin(a * 2 + d * 0.35)
            if d < 6:
                G.set(x, y, "0")
            elif d < 7.2:
                G.set(x, y, "A")
            else:
                G.set(x, y, "a" if v > 0.92 and d < 26 else "b" if v > 0.86 and d < 20 else "y" if v > 0.78 and d < 30 else "4" if v > 0.6 else "3" if v > 0.1 else "2" if v > -0.5 else "1")
    noise(G, rnd, "0", 300, on=("1", "2"))
    noise(G, rnd, "a", 20, on=("1", "2"))


# V1.3.1 (chase: every wall must follow its world): Frost's first cave was plain blue bricks and
# Celestial's Moonstone Halls grey bricks. Now a frozen boulder field with drifting snowflakes, and
# a cratered moonscape with little ringed planets and twinkling stars.
def snowflake(G, cx, cy, r):
    """A small 6-armed flake: arms 'a', tips and center 'A' (blockart.c lets the flakes drift down)."""
    for k in range(6):
        a = k * math.pi / 3 + 0.26
        for i in range(1, r + 1):
            G.set(int(round(cx + math.cos(a) * i)), int(round(cy + math.sin(a) * i)), "a")
        G.set(int(round(cx + math.cos(a) * (r + 1))), int(round(cy + math.sin(a) * (r + 1))), "A")
    G.set(cx, cy, "A")


def bw_frostrock(G, rnd):
    voronoi(G, rnd, 11, fill="2", edge="0", lit="3", shades=["1", "2", "2", "3"], edgew=1.2)
    for y in range(T):          # frost settled on the top of every boulder
        for x in range(T):
            if G.get(x, y) in "123" and G.get(x, y - 1) == "0":
                G.set(x, y, "4")
                if rnd.random() < 0.5:
                    G.set(x, y + 1, "4")
    noise(G, rnd, "34", 220, on=("1", "2"))
    spots = []
    while len(spots) < 9:       # snowflakes, well apart (each one drifts on its own)
        x, y = rnd.randrange(T), rnd.randrange(T)
        if all(wrapd(x, y, a, b) > 15 for a, b in spots):
            spots.append((x, y))
    for i, (x, y) in enumerate(spots):
        snowflake(G, x, y, 2 if i % 3 else 3)
    for _ in range(18):         # fine snow specks
        x, y = rnd.randrange(T), rnd.randrange(T)
        if all(wrapd(x, y, a, b) > 6 for a, b in spots):
            G.set(x, y, "A" if rnd.random() < 0.3 else "a")


def bw_moonscape(G, rnd):
    for y in range(T):          # grey regolith in soft bands
        for x in range(T):
            v = math.sin((x + y * 0.4) * 2 * math.pi / T * 2) + 0.6 * math.sin(y * 2 * math.pi / T * 3)
            G.set(x, y, "2" if v > -0.4 else "1")
    noise(G, rnd, "13", 700)
    for _ in range(12):         # craters: dark bowl, lit rim at the bottom right
        cx, cy, r = rnd.uniform(0, T), rnd.uniform(0, T), rnd.uniform(2.0, 5.0)
        for yy in range(int(cy - r - 2), int(cy + r + 3)):
            for xx in range(int(cx - r - 2), int(cx + r + 3)):
                d = math.hypot(xx + 0.5 - cx, yy + 0.5 - cy)
                if d < r - 1:
                    G.set(xx, yy, "0" if (xx - cx) + (yy - cy) < 0 else "1")
                elif d < r + 0.3:
                    G.set(xx, yy, "4" if (xx - cx) + (yy - cy) > 0 else "3")
    spots = []
    for (r, ring) in ((3.5, True), (2.5, False), (2.0, True)):   # little planets (they slowly circle)
        while True:
            x, y = rnd.uniform(6, T - 6), rnd.uniform(6, T - 6)
            if all(wrapd(x, y, a, b) > 18 for a, b in spots):
                break
        spots.append((x, y))
        if ring:                # the ring first, straight through: the planet is drawn over its middle
            for i in range(-int(r + 3), int(r + 4)):
                G.set(int(x + i), int(y + i * 0.3), "a")
        for yy in range(int(y - r - 1), int(y + r + 2)):
            for xx in range(int(x - r - 1), int(x + r + 2)):
                d = math.hypot(xx + 0.5 - x, yy + 0.5 - y)
                if d < r:
                    G.set(xx, yy, "A" if (xx - x) + (yy - y) < -r * 0.6 else "a")
    for _ in range(26):         # stars glinting in the dust
        x, y = rnd.randrange(T), rnd.randrange(T)
        if all(wrapd(x, y, a, b) > 7 for a, b in spots):
            G.set(x, y, "A")


# V1.3.1: small moving details for the walls that had none (chase: "did you do this for ALL walls?").
# Each shape is put on plain rock, clear of the wall's own glowing veins (so blockart.c lifts it off
# as its own moving shape: blockart.c FMODE says how it moves).
SHAPES = {
    "mote":   [(0, 0, "A")],
    "speck":  [(0, 0, "a"), (1, 0, "A")],
    "drop":   [(0, 0, "a"), (0, 1, "a"), (0, 2, "A")],
    "bubble": [(0, 0, "a"), (1, 0, "a"), (0, 1, "a"), (1, 1, "A")],
    "ring":   [(1, 0, "a"), (0, 1, "a"), (2, 1, "a"), (1, 2, "A")],
    "star":   [(1, 0, "a"), (0, 1, "a"), (1, 1, "A"), (2, 1, "a"), (1, 2, "a")],
    "flare":  [(0, 2, "a"), (1, 1, "a"), (1, 0, "A"), (2, 1, "a")],
}
DETAILS = {  # name: [(shape, count), ...]
    "Stone Layer":       [("drop", 10)],
    "Crimson Depths":    [("bubble", 9), ("speck", 8)],
    "Bloodstone Hollow": [("speck", 12), ("mote", 6)],
    "Obsidian Fault":    [("star", 9), ("mote", 6)],
    "Hellforge Core":    [("bubble", 8), ("speck", 6)],
    "Aurora Vault":      [("mote", 16), ("speck", 6)],
    "Rootwood Tangle":   [("mote", 12), ("speck", 4)],
    "Hive Chambers":     [("drop", 10)],
    "Rot Marrow":        [("ring", 8), ("mote", 8)],
    "Mother Mycelium":   [("speck", 10), ("mote", 8)],
    "Prism Spire":       [("star", 10)],
    "Gravity Well":      [("speck", 10), ("mote", 8)],
    "Solar Furnace":     [("flare", 8), ("mote", 8)],
    "Cosmic Reef":       [("bubble", 8), ("ring", 5)],
    "Event Horizon":     [("mote", 12), ("star", 4)],
}


def add_details(G, name, rnd):
    if name not in DETAILS:
        return
    glow = {(x, y) for y in range(T) for x in range(T) if G.get(x, y) in "aA"}
    placed = []
    for shape, count in DETAILS[name]:
        pts = SHAPES[shape]
        for _ in range(count):
            for _try in range(300):
                x, y = rnd.randrange(T), rnd.randrange(T)
                cells = [((x + dx) % T, (y + dy) % T) for dx, dy, _ in pts]
                # 4+ px clear of any glowing pixel (blockart.c joins pixels up to 2 apart), 7+ from other details
                clear = 4.5 if _try < 150 else 3.1    # (busy walls like Prism Spire: squeeze in, still apart)
                if any(wrapd(cx, cy, gx, gy) < clear for cx, cy in cells for gx, gy in glow):
                    continue
                if any(wrapd(x, y, px, py) < 7 for px, py in placed):
                    continue
                for (dx, dy, c) in pts:
                    G.set(x + dx, y + dy, c)
                placed.append((x, y))
                break


# V1.8.1 finale walls (chase: "own special finale look", every world's last boss floor): one big
# emblem per 4 blocks, as tall as the wall, in a frame that runs on from tile to tile.
def polar(x, y, cx=32, cy=32):
    dx, dy = x + 0.5 - cx, y + 0.5 - cy
    return math.hypot(dx, dy), math.atan2(dy, dx)


def blocks(G, w, h):
    """Fitted stone blocks, lit from the top left."""
    for y in range(T):
        for x in range(T):
            bx, by = (x + (w // 2 if (y // h) % 2 else 0)) % w, y % h
            G.set(x, y, "0" if bx == 0 or by == 0 else "3" if bx == 1 or by == 1 else "1" if bx == w - 1 or by == h - 1 else "2")


def bw_finhaven(G, rnd):          # a treasure vault: a golden heart gem on a round shield, crossed pickaxes behind it
    blocks(G, 16, 8)
    noise(G, rnd, "13", 260, on=("2",))
    for x in range(T):            # timber beams with gold studs, top and bottom
        for y in range(5):
            c = "0" if y in (0, 4) else "4" if y == 1 else "3" if (x * 3 + y * 7) % 11 else "1"
            G.set(x, y, c); G.set(x, T - 1 - y, "0" if y in (0, 4) else "3" if y == 3 else "2")
        if x % 8 == 4:
            for y in (2, T - 3):
                G.set(x, y, "A"); G.set(x + 1, y, "a")
    for side in (-1, 1):          # the pickaxes
        for i in range(-25, 26):
            for w in range(-1, 2):
                G.set(32 + side * i + w, 32 + i, "0" if w == side else "4" if w == -side else "3")
        for i in range(-10, 11):  # the head: a shallow curve across the top of the handle
            hx, hy = 32 + side * 21 + side * i * 0.72, 11 + i * 0.72
            bow = i * i / 24.0
            for w in range(4 - abs(i) // 4):
                G.set(int(hx - side * (bow - w) * 0.7), int(hy + (bow - w) * 0.7), "4" if w > 1 else "2" if w else "0")
    for y in range(T):
        for x in range(T):
            d, a = polar(x, y)
            if d < 19:
                lit = math.cos(a + 2.36)
                if d > 18: G.set(x, y, "0")
                elif d > 16.6: G.set(x, y, "4" if lit > -0.2 else "3")
                elif d > 15.4: G.set(x, y, "a")
                elif d > 14.4: G.set(x, y, "0")
                else: G.set(x, y, "1" if int((a + math.pi) / math.pi * 12) % 2 else "2")
            hx, hy = (x + 0.5 - 32) / 10.5, -(y + 0.5 - 33) / 10.5      # the heart
            v = (hx * hx + hy * hy - 0.62) ** 3 - hx * hx * hy ** 3
            if v < 0:
                table = abs(hx) + abs(hy - 0.12) < 0.46                  # a cut stone: lit top left, a bright table
                edge = abs(abs(hx) + abs(hy - 0.12) - 0.52) < 0.06
                G.set(x, y, "4" if edge else "A" if table or (hx < -0.1 and hy > 0.45) or (hx < -0.62 and hy > 0.1) else "a")
            elif v < 0.10 and d < 14.4:
                G.set(x, y, "0")
    for (x, y) in ((4, 14), (58, 24), (5, 46), (57, 52), (13, 56), (50, 8), (2, 31), (61, 38)):   # nuggets in the mortar
        for (dx, dy, c) in ((0, 0, "A"), (1, 0, "a"), (0, 1, "a"), (1, 1, "4")):
            G.set(x + dx, y + dy, c)


def bw_fincrimson(G, rnd):        # a black throne hall: pointed windows of burning glass between spiked pillars
    blocks(G, 16, 8)
    noise(G, rnd, "01", 420, on=("2", "3"))
    def arch(x, y, r, top):       # how far inside a pointed window: r wide each side of x = 32, its arch starts at y = top
        dx = abs(x + 0.5 - 32)
        if y >= top: return r - dx
        return 2 * r - math.hypot(dx + r, (y + 0.5 - top))
    for y in range(T):
        for x in range(T):
            v = min(arch(x, y, 19, 32), 58 - y)
            if v > 0:
                if v < 1.2: G.set(x, y, "0")
                elif v < 2.6: G.set(x, y, "4" if x < 32 else "3")
                elif v < 3.6: G.set(x, y, "2")
                elif v < 4.6: G.set(x, y, "0")
                else:             # glass: rays of dark red panes round the flame
                    d, a = polar(x, y, 32, 38)
                    k = (a + math.pi) / (2 * math.pi) * 16
                    lead = abs(k - round(k)) * d * 0.39 < 0.45 or abs(d - 13.5) < 0.5 or abs(d - 21) < 0.5
                    G.set(x, y, "0" if lead else "321"[(int(k) + (d > 13.5) + (d > 21)) % 3])
    for y in range(T):            # the flame: three tongues, white hot inside
        for x in range(T):
            for (cx, by, h, w) in ((32, 52, 32, 7.0), (25, 53, 19, 4.4), (39, 53, 19, 4.4)):
                t = (by - y) / h
                if 0 <= t <= 1:
                    mid = cx + math.sin(t * 5.0 + cx) * 1.6 * t
                    hw = w * math.sin(math.pi * min(1, (t * 0.86 + 0.14))) ** 0.8 * (1 - t * 0.45)
                    q = abs(x + 0.5 - mid)
                    if q < hw * 0.55 * (1 - (t / 0.66) ** 2): G.set(x, y, "A")
                    elif q < hw and G.get(x, y) != "A" and (q < hw - 1.1 or G.get(x, y) != "a"): G.set(x, y, "a" if q < hw - 1.1 else "b")
    for x in range(T):            # pillars where the tiles meet, with spikes and ember slits
        dx = min(x + 0.5, T - x - 0.5)
        if dx < 7:
            for y in range(T):
                w = 4.5 + (2.4 if y % 32 in (0, 1, 2, 3) else 0) + (1.2 if y % 32 in (4, 31) else 0)
                if dx < w:
                    G.set(x, y, "0" if dx > w - 1 else "4" if x > 32 and dx > w - 2 else "1" if x < 32 and dx > w - 2 else "3" if dx > 1.5 else "2")
            for y in range(8, 28):
                if dx < 1.0 and y % 16 not in (8, 9):
                    G.set(x, y, "a"); G.set(x, y + 32, "a")
    for x in range(T):            # the sill
        for y in range(58, 62):
            if 8 <= x < 56: G.set(x, y, "4" if y == 58 else "0" if y == 61 else "2")
    for (x, y) in ((12, 10), (51, 10), (20, 5), (43, 5)):
        for (dx, dy, c) in SHAPES["flare"]:
            G.set(x + dx - 1, y + dy, c)


def bw_finfrost(G, rnd):          # an ice palace: pale cut ice and one huge snowflake
    for y in range(T):
        for x in range(T):        # big facets, mirrored, each with its own shade
            mx = x if x < 32 else 63 - x
            my = y if y < 32 else 63 - y
            u, v = (mx + my) // 11, (mx - my + 64) // 11
            G.set(x, y, "12321232"[(u * 3 + v * 5) % 8])
            if (mx + my) % 11 == 0 or (mx - my + 64) % 11 == 0:
                G.set(x, y, "4" if y < 32 else "3")
    noise(G, rnd, "34", 160, on=("2", "3"))
    for y in range(T):
        for x in range(T):
            d, a = polar(x, y)
            if d < 29:            # the dark ice the flake is frozen into
                if d > 28: G.set(x, y, "4")
                elif d > 26.6: G.set(x, y, "0")
                else:
                    k = int((a + math.pi) / math.pi * 6 + 0.5) % 2
                    G.set(x, y, "0" if d > 24.5 and k else "1" if (d + k * 5) % 10 < 7 else "0")
    def arm(a0, r0, r1, c, w=0):
        for i in range(int((r1 - r0) * 3) + 1):
            r = r0 + i / 3.0
            for o in range(-w, w + 1):
                G.set(int(math.floor(32 + math.cos(a0) * r - math.sin(a0) * o * 0.6)), int(math.floor(32 + math.sin(a0) * r + math.cos(a0) * o * 0.6)), c)
    for k in range(6):
        a0 = math.pi / 2 + k * math.pi / 3
        arm(a0, 5, 25, "a", 1)
        for (r, l) in ((10, 6), (15, 8), (20, 5)):
            for s in (-1, 1):
                for i in range(l * 3):
                    q = i / 3.0
                    ang = a0 + s * math.pi / 3
                    G.set(int(math.floor(32 + math.cos(a0) * r + math.cos(ang) * q)), int(math.floor(32 + math.sin(a0) * r + math.sin(ang) * q)), "a")
        arm(a0, 5, 25, "A")
    for y in range(T):
        for x in range(T):
            d, a = polar(x, y)
            hexr = d * max(abs(math.cos(a - k * math.pi / 3)) for k in range(3))
            if hexr < 7: G.set(x, y, "a" if hexr > 5.6 else "4" if hexr > 4 else "A" if hexr < 2.6 else "0")
    for (cx, cy) in ((1, 1), (1, 32), (32, 1)):    # small diamonds where the tiles meet
        for yy in range(-4, 5):
            for xx in range(-4, 5):
                m = abs(xx) + abs(yy)
                if m <= 4: G.set(cx + xx, cy + yy, "0" if m == 4 else "A" if m < 2 else "4")


def bw_finfungal(G, rnd):         # the oldest flower: rings of petals round a glowing heart, vines in the corners
    pts = [(rnd.uniform(0, T), rnd.uniform(0, T)) for _ in range(46)]
    voronoi(G, rnd, 0, edge="0", lit="2", shades=["1", "1", "2"], pts=pts)
    for y in range(T):
        for x in range(T):
            d, a = polar(x, y)
            for (n, r0, r1, off) in ((10, 14, 30.5, 0.0), (10, 9, 22.5, 0.5), (8, 4, 14.5, 0.0)):   # back ring first
                k = (a / (2 * math.pi) * n + off) % 1.0 - 0.5          # across the petal, -0.5..0.5
                t = (d - r0) / (r1 - r0)
                if d >= r1 or d < 3: continue
                tt = max(0.0, min(1.0, t))
                wide = 0.5 * math.sqrt(max(0.0, 1 - tt ** 2.6))        # round tip
                e = (wide - abs(k)) * 2 * math.pi * d / n              # pixels to its edge
                if e <= 0: continue
                if e < 1.0: G.set(x, y, "0")
                elif e < 2.0 and tt > 0.35: G.set(x, y, "a" if n != 10 or off else "4")
                elif abs(k) * 2 * math.pi * d / n < 0.55 and tt < 0.75: G.set(x, y, "1" if n != 8 else "A")
                else: G.set(x, y, "4" if tt > 0.72 else "3" if tt > 0.3 else "2")
            if d < 5.4: G.set(x, y, "0" if d > 4.6 else "A" if d < 3.0 or (x + y) % 2 else "a")
    for (sx, sy) in ((1, 1), (-1, 1), (1, -1), (-1, -1)):              # curling vines
        for i in range(60):
            q = i / 59.0
            ang = 0.3 + q * 5.2
            r = 7.5 * (1 - q * 0.72)
            x, y = 6.5 + math.cos(ang) * r, 6.0 + math.sin(ang) * r
            px, py = int(x if sx > 0 else 63 - x), int(y if sy > 0 else 63 - y)
            if polar(px, py)[0] > 30:
                G.set(px, py, "a")
                if polar(px, py + 1)[0] > 30 and G.get(px, py + 1) not in "aA": G.set(px, py + 1, "0")
        G.set(6 if sx > 0 else 57, 5 if sy > 0 else 58, "A")


def bw_fincelestial(G, rnd):      # a temple of the sky: pale marble, a golden sun with the moon's phases round it
    for y in range(T):
        for x in range(T):        # marble: soft veins
            v = math.sin((x + 7 * math.sin(y * 2 * math.pi / T)) * 2 * math.pi / T * 2 + y * 2 * math.pi / T) + 0.35 * math.sin((x * 3 - y * 5) * 2 * math.pi / T)
            G.set(x, y, "2" if abs(v) < 0.10 else "3" if v < 0.75 else "4")
    noise(G, rnd, "3", 120, on=("4",))
    for i in range(T):            # slab joints and a gold inlay round every slab
        for (o, c) in ((0, "0"), (1, "4"), (63, "1"), (3, "a"), (60, "a")):
            if o in (3, 60) and not 3 <= i <= 60: continue
            G.set(o, i, c); G.set(i, o, c)
    for (cx, cy) in ((3, 3), (60, 3), (3, 60), (60, 60)):
        for (dx, dy, c) in ((0, 0, "A"), (1, 0, "a"), (-1, 0, "a"), (0, 1, "a"), (0, -1, "a")):
            G.set(cx + dx, cy + dy, c)
    for y in range(T):
        for x in range(T):
            d, a = polar(x, y)
            if d > 27.5: continue
            k = (a / (2 * math.pi) * 16) % 1.0
            tri = 1 - abs(k * 2 - 1)                                   # 0 at a ray's edge, 1 on its middle
            big = int(a / (2 * math.pi) * 16 + 16) % 2 == 0
            if d > 26.4: G.set(x, y, "1")
            elif d > 25.2: G.set(x, y, "a")
            elif d > 24.2: G.set(x, y, "0")
            elif d > 17.5: G.set(x, y, "0")                            # night-blue band for the moons
            elif d > 16.4: G.set(x, y, "a")
            elif d < 7: G.set(x, y, "A" if d < 5.2 else "a" if d > 6.2 else "4")
            elif d < 8: G.set(x, y, "0")
            else:
                reach = (d - 8) / (8.4 if big else 5.6)
                G.set(x, y, ("a" if k < 0.5 else "A") if tri > reach else "1")
    for k in range(8):            # the phases: new, growing, full, shrinking
        a = -math.pi / 2 + k * math.pi / 4
        cx, cy = 32 + math.cos(a) * 20.8, 32 + math.sin(a) * 20.8
        for yy in range(-4, 5):
            for xx in range(-4, 5):
                x, y = int(math.floor(cx)) + xx, int(math.floor(cy)) + yy
                dx, dy = x + 0.5 - cx, y + 0.5 - cy
                if math.hypot(dx, dy) >= 2.9: continue
                ph = (k + 4) % 8 / 4.0 - 1                             # -1 new .. 0 full .. 1 new
                lit = abs(ph) < 0.1 or (dx > ph * 0 + (abs(ph) * 2 - 1) * 2.6 if ph < 0 else -dx > (abs(ph) * 2 - 1) * 2.6)
                G.set(x, y, "4" if lit else "1")
        a += math.pi / 8
        G.set(int(math.floor(32 + math.cos(a) * 20.8)), int(math.floor(32 + math.sin(a) * 20.8)), "A")


PAINTERS = {k[3:]: v for k, v in dict(globals()).items() if k.startswith("bw_")}

# Texture animations (blockart.c, BWA_*): what the glow pixels (a/A) do
WORMS, FLOW, TWINKLE, PULSE, DRIP, SHIFT, RIPPLE = "BWA_WORMS", "BWA_FLOW", "BWA_TWINKLE", "BWA_PULSE", "BWA_DRIP", "BWA_SHIFT", "BWA_RIPPLE"

# Every mine section, in order: world by world, one per 25-floor band.
# name, palette 0..4, glow a, glow A, painter, seed (old walls keep theirs), animation
SECTIONS = [
    # Haven World (floors 1-100)
    ("Topsoil",          [(22, 14, 8), (34, 22, 13), (44, 30, 18), (58, 40, 24), (74, 52, 32)], (120, 80, 40), (150, 110, 60), "topsoil", 5, WORMS),
    ("Stone Layer",      [(16, 16, 20), (26, 26, 31), (34, 34, 40), (44, 44, 52), (58, 58, 66)], (90, 150, 190), (170, 220, 255), "bricks", 106, DRIP),
    ("Crystal Caverns",  [(8, 6, 20), (16, 12, 32), (24, 18, 44), (34, 28, 60), (46, 40, 80)], (70, 160, 200), (150, 240, 255), "crystal", 207, TWINKLE),
    ("Magma Depths",     [(14, 6, 4), (24, 10, 8), (34, 16, 12), (46, 22, 16), (58, 30, 22)], (200, 70, 10), (255, 160, 40), "basalt", 308, FLOW),
    # Crimson World (1-150)
    ("Ashen Gate",       [(16, 12, 12), (28, 22, 21), (40, 32, 30), (54, 44, 40), (70, 58, 52)], (210, 80, 20), (255, 170, 60), "ash", 1001, TWINKLE),
    ("Crimson Depths",   [(14, 2, 4), (24, 4, 6), (34, 8, 10), (48, 12, 16), (64, 20, 24)], (150, 20, 30), (230, 60, 70), "veins", 409, PULSE),
    ("Bloodstone Hollow", [(20, 4, 6), (34, 8, 10), (48, 12, 14), (62, 18, 20), (80, 28, 28)], (120, 14, 18), (210, 48, 42), "bloodstone", 1002, FLOW),
    ("Obsidian Fault",   [(6, 3, 8), (12, 7, 16), (20, 12, 26), (30, 20, 40), (52, 40, 70)], (200, 40, 140), (255, 120, 220), "obsidian", 1003, FLOW),
    ("The Void",         [(3, 1, 8), (7, 3, 15), (12, 6, 24), (18, 10, 34), (26, 16, 46)], (110, 60, 170), (210, 150, 255), "void", 510, TWINKLE),
    ("Hellforge Core",   [(18, 8, 6), (30, 14, 10), (42, 20, 14), (56, 28, 18), (72, 38, 24)], (240, 110, 20), (255, 220, 90), "hexlava", 1004, FLOW),
    # Frost World (1-200)
    ("Frozen Deep",      [(10, 18, 28), (16, 28, 42), (24, 40, 58), (34, 54, 76), (48, 72, 98)], (120, 180, 220), (210, 240, 255), "frostrock", 611, DRIP),
    ("Snowdrift Grotto", [(30, 40, 56), (46, 58, 76), (64, 78, 98), (84, 100, 122), (110, 128, 150)], (150, 210, 255), (240, 250, 255), "snowdrift", 1005, TWINKLE),
    ("Icicle Gallery",   [(8, 16, 30), (14, 26, 46), (24, 40, 64), (40, 62, 90), (70, 100, 130)], (110, 190, 240), (220, 245, 255), "icicles", 1006, DRIP),
    ("Glacier Heart",    [(4, 10, 30), (8, 18, 46), (14, 28, 64), (22, 40, 84), (34, 58, 110)], (80, 150, 230), (170, 230, 255), "glacier", 712, TWINKLE),
    ("Rime Catacombs",   [(14, 18, 24), (24, 30, 38), (34, 42, 52), (48, 58, 70), (66, 78, 92)], (160, 220, 240), (235, 252, 255), "rime", 1007, TWINKLE),
    ("Aurora Vault",     [(3, 8, 16), (8, 16, 28), (14, 26, 40), (22, 38, 56), (34, 54, 76)], (60, 220, 150), (190, 120, 255), "aurora", 1008, SHIFT),
    ("Permafrost Tomb",  [(20, 18, 22), (32, 30, 36), (42, 44, 54), (54, 60, 74), (70, 84, 104)], (140, 200, 230), (220, 245, 255), "permafrost", 1009, PULSE),
    ("Absolute Zero",    [(8, 12, 22), (14, 22, 38), (24, 36, 58), (38, 54, 82), (58, 78, 110)], (170, 230, 255), (255, 255, 255), "lattice", 1010, FLOW),
    # Fungal World (1-250)
    ("Fungal Hollows",   [(8, 12, 6), (14, 20, 10), (20, 28, 14), (28, 38, 20), (38, 50, 26)], (130, 120, 90), (210, 200, 170), "mycel", 813, WORMS),
    ("Mossy Burrows",    [(10, 12, 6), (18, 22, 10), (26, 36, 14), (36, 52, 18), (50, 70, 24)], (150, 220, 200), (230, 255, 245), "moss", 1011, TWINKLE),
    ("Spore Caverns",    [(14, 8, 14), (24, 14, 22), (34, 20, 30), (46, 28, 40), (60, 38, 52)], (230, 160, 60), (255, 230, 140), "spores", 1012, PULSE),
    ("Toxic Bloom",      [(4, 10, 6), (8, 16, 10), (12, 24, 14), (18, 32, 20), (24, 42, 26)], (60, 200, 80), (170, 255, 120), "glowshroom", 914, PULSE),
    ("Rootwood Tangle",  [(10, 7, 4), (22, 15, 9), (36, 24, 14), (52, 36, 22), (70, 50, 30)], (230, 190, 60), (255, 240, 150), "roots", 1013, FLOW),
    ("Glowcap Grotto",   [(4, 6, 14), (8, 12, 24), (14, 18, 34), (22, 26, 46), (32, 36, 60)], (60, 150, 255), (170, 230, 255), "glowcap", 1014, PULSE),
    ("Hive Chambers",    [(16, 10, 4), (30, 20, 8), (46, 32, 14), (64, 46, 20), (88, 64, 28)], (220, 140, 20), (255, 210, 80), "hive", 1015, FLOW),
    ("Lichen Ruins",     [(14, 14, 12), (24, 24, 20), (34, 34, 28), (46, 46, 38), (60, 60, 50)], (230, 130, 40), (120, 240, 210), "lichen", 1016, TWINKLE),
    ("Rot Marrow",       [(16, 6, 14), (28, 10, 24), (42, 16, 34), (58, 24, 46), (78, 34, 60)], (190, 60, 200), (255, 140, 255), "marrow", 1017, PULSE),
    ("Mother Mycelium",  [(6, 8, 6), (12, 14, 12), (18, 22, 18), (26, 30, 26), (36, 42, 36)], (200, 255, 210), (255, 255, 255), "mycelweb", 1018, FLOW),
    # Celestial World (1-300)
    ("Celestial Rift",   [(3, 3, 12), (6, 6, 20), (10, 10, 30), (16, 15, 42), (24, 22, 56)], (160, 160, 230), (255, 255, 255), "starsky", 1015 - 0 if False else 1015, TWINKLE),
    ("Moonstone Halls",  [(30, 32, 40), (46, 48, 58), (64, 66, 78), (84, 86, 100), (108, 110, 126)], (150, 190, 255), (230, 240, 255), "moonscape", 1019, PULSE),
    ("Comet Trail",      [(4, 4, 12), (10, 10, 24), (18, 18, 36), (40, 44, 70), (70, 76, 110)], (130, 220, 255), (255, 255, 255), "comets", 1020, FLOW),
    ("Starforge",        [(8, 4, 16), (16, 8, 30), (26, 12, 44), (38, 20, 58), (54, 30, 76)], (200, 160, 70), (255, 230, 140), "nebula", 1116, TWINKLE),
    ("Prism Spire",      [(12, 10, 24), (22, 18, 40), (34, 28, 58), (48, 42, 78), (66, 60, 100)], (255, 120, 200), (120, 230, 255), "prism", 1021, SHIFT),
    ("Gravity Well",     [(4, 2, 12), (12, 8, 28), (22, 14, 44), (34, 24, 62), (50, 36, 84)], (170, 120, 255), (250, 220, 255), "gravity", 1022, RIPPLE),
    ("Constellation Vault", [(2, 3, 10), (6, 8, 20), (12, 14, 32), (30, 34, 60), (60, 64, 100)], (180, 200, 255), (255, 250, 220), "constellations", 1023, TWINKLE),
    ("Solar Furnace",    [(24, 10, 4), (46, 20, 6), (72, 36, 10), (100, 56, 14), (128, 78, 22)], (255, 200, 60), (255, 250, 200), "solar", 1024, FLOW),
    ("Cosmic Reef",      [(4, 6, 18), (8, 14, 32), (14, 24, 48), (30, 50, 80), (50, 80, 110)], (255, 120, 180), (140, 255, 230), "reef", 1025, PULSE),
    ("Eclipse Chamber",  [(2, 2, 4), (8, 6, 12), (16, 12, 22), (40, 30, 30), (80, 60, 40)], (255, 170, 60), (255, 245, 210), "eclipse", 1026, RIPPLE),
    ("Quasar Core",      [(4, 2, 14), (10, 6, 28), (18, 12, 44), (40, 34, 80), (80, 76, 130)], (120, 200, 255), (255, 255, 255), "quasar", 1027, RIPPLE),
    ("Event Horizon",    [(0, 0, 0), (8, 4, 14), (18, 10, 30), (32, 20, 50), (52, 34, 76)], (255, 140, 60), (255, 230, 170), "horizon", 1028, SHIFT),
    # Every world's last boss floor (100, 150, 200, 250, 300)
    ("Heart of the Haven", [(24, 16, 12), (44, 32, 24), (66, 50, 36), (96, 74, 52), (140, 110, 74)], (226, 150, 34), (255, 228, 130), "finhaven", 1101, PULSE),
    ("Throne of Cinders", [(8, 3, 6), (28, 10, 14), (50, 17, 22), (80, 26, 30), (124, 48, 44)], (240, 78, 20), (255, 206, 96), "fincrimson", 1102, FLOW),
    ("Crown of Winter",  [(26, 50, 92), (52, 88, 138), (88, 132, 180), (130, 174, 214), (188, 220, 244)], (120, 232, 255), (255, 255, 255), "finfrost", 1103, RIPPLE),
    ("The Elder Bloom",  [(12, 8, 22), (30, 20, 48), (58, 34, 84), (98, 54, 126), (150, 88, 172)], (90, 226, 140), (226, 255, 190), "finfungal", 1104, PULSE),
    ("Throne of the Cosmos", [(38, 28, 78), (92, 74, 134), (150, 132, 180), (190, 178, 212), (224, 216, 234)], (236, 170, 50), (255, 240, 180), "fincelestial", 1105, RIPPLE),
]
# Old walls keep their old seed (si * 101 + 5 of the old 12-section list)
