"""The finish on every mine back wall (V1.8.3, chase: "refresh ALL of the cave types ... but keep their
original designs"). blockart_gen.py paints a wall as before (same painter, same seed, so everything
stays where it was); finish() then works on the light and shade only:

  tone    every stone / brick / plate gets its own slightly lighter or darker shade
  bevel   stones are rounded: lighter toward the top left, darker toward the bottom right (< 0: hollows)
  macro   big soft light and dark patches, so no wall is one flat color
  smooth  the steps between two shades are softened
  halo    how much light the glow that stays put throws on the rock round it (%, blockart.c)
  round   glowing shapes get a dim edge at the bottom right
  glints  how many sparkles wander over the wall at once (blockart.c)

Letters after this: 0 n 1 o 2 p 3 q 4 r = the 5 palette shades with a half step after each (r = a
highlight), b a A = glow: dim, normal, bright, y z = rock lit by the glow: strong, faint."""
import math

T = 64
STEPS = "0n1o2p3q4r"
SHADE = {c: i / 2.0 for i, c in enumerate(STEPS)}
GLOW = "abA"

DEFAULT = dict(tone=0.0, bevel=0.0, macro=0.35, smooth=0.15, halo=26, glints=2, round=True)
FINISH = {
    # Haven
    "Topsoil":           dict(macro=0.6, bevel=0.3, halo=0, glints=2, round=False),
    "Stone Layer":       dict(tone=0.5, bevel=0.5, glints=2),
    "Crystal Caverns":   dict(macro=0.8, bevel=0.3, halo=34, glints=3),
    "Magma Depths":      dict(tone=0.4, bevel=0.5, halo=36, glints=1),
    # Crimson
    "Ashen Gate":        dict(smooth=0.35, macro=0.4, halo=30, glints=1),
    "Crimson Depths":    dict(macro=0.9, halo=22, glints=1),
    "Bloodstone Hollow": dict(tone=0.5, bevel=0.6, halo=16, glints=2),
    "Obsidian Fault":    dict(macro=0.5, smooth=0.1, halo=30, glints=3),
    "The Void":          dict(macro=0.5, smooth=0.3, halo=0, glints=3),
    "Hellforge Core":    dict(tone=0.5, bevel=0.6, halo=20, glints=1),
    # Frost
    "Frozen Deep":       dict(tone=0.4, bevel=0.6, glints=2),
    "Snowdrift Grotto":  dict(smooth=0.45, macro=0.4, glints=3),
    "Icicle Gallery":    dict(macro=0.4, smooth=0.1, glints=3),
    "Glacier Heart":     dict(smooth=0.4, macro=0.7, glints=3),
    "Rime Catacombs":    dict(tone=0.5, bevel=0.5, halo=22, glints=2),
    "Aurora Vault":      dict(macro=0.5, halo=30, glints=2),
    "Permafrost Tomb":   dict(smooth=0.35, macro=0.5, halo=0, glints=2, round=False),
    "Absolute Zero":     dict(macro=0.7, smooth=0.1, glints=3),
    # Fungal
    "Fungal Hollows":    dict(macro=0.9, bevel=0.2, halo=0, glints=2, round=False),
    "Mossy Burrows":     dict(macro=0.5, bevel=0.6, glints=2),
    "Spore Caverns":     dict(macro=0.9, bevel=0.2, glints=1),
    "Toxic Bloom":       dict(macro=0.9, halo=30, glints=2),
    "Rootwood Tangle":   dict(macro=0.7, bevel=0.0, halo=30, glints=2),
    "Glowcap Grotto":    dict(macro=0.8, halo=30, glints=2),
    "Hive Chambers":     dict(bevel=-0.7, macro=0.2, halo=12, glints=2),
    "Lichen Ruins":      dict(tone=0.5, bevel=0.5, halo=18, glints=1),
    "Rot Marrow":        dict(smooth=0.35, macro=0.4, halo=16, glints=1),
    "Mother Mycelium":   dict(macro=0.8, halo=12, glints=2),
    # Celestial
    "Celestial Rift":    dict(macro=0.3, smooth=0.2, halo=0, glints=3),
    "Moonstone Halls":   dict(smooth=0.25, macro=0.4, glints=2),
    "Comet Trail":       dict(macro=0.7, halo=0, glints=2),
    "Starforge":         dict(smooth=0.5, macro=0.3, glints=3),
    "Prism Spire":       dict(tone=0.7, bevel=0.5, halo=9, glints=3),
    "Gravity Well":      dict(smooth=0.35, halo=18, glints=2),
    "Constellation Vault": dict(macro=0.4, halo=0, glints=3, smooth=0.2),
    "Solar Furnace":     dict(tone=0.4, bevel=0.6, halo=18, glints=2),
    "Cosmic Reef":       dict(macro=0.9, bevel=0.2, glints=2),
    "Eclipse Chamber":   dict(macro=0.5, smooth=0.1, halo=30, glints=2),
    "Quasar Core":       dict(macro=0.8, halo=26, glints=3),
    "Event Horizon":     dict(smooth=0.4, macro=0.2, halo=26, glints=2),
    # Finales
    "Heart of the Haven":   dict(tone=0.3, bevel=0.0, macro=0.4, smooth=0.0, halo=16, glints=3),
    "Throne of Cinders":    dict(tone=0.3, bevel=0.0, macro=0.4, smooth=0.0, halo=16, glints=1),
    "Crown of Winter":      dict(tone=0.3, bevel=0.0, macro=0.4, smooth=0.0, halo=14, glints=3),
    "The Elder Bloom":      dict(tone=0.2, bevel=0.0, macro=0.3, smooth=0.0, halo=16, glints=3),
    "Throne of the Cosmos": dict(tone=0.0, bevel=0.0, macro=0.5, smooth=0.1, halo=10, glints=3),
}


def spec(name):
    s = dict(DEFAULT)
    s.update(FINISH[name])
    return s


def cloud(rnd, cells):
    """Soft tileable noise, about -1..1: [y][x]."""
    out = [[0.0] * T for _ in range(T)]
    for n, amp in cells:
        g = [[rnd.uniform(-1, 1) for _ in range(n)] for _ in range(n)]
        for y in range(T):
            fy = y * n / T; iy = int(fy); fy -= iy; fy = fy * fy * (3 - 2 * fy)
            for x in range(T):
                fx = x * n / T; ix = int(fx); fx -= ix; fx = fx * fx * (3 - 2 * fx)
                a = g[iy][ix] + (g[iy][(ix + 1) % n] - g[iy][ix]) * fx
                b = g[(iy + 1) % n][ix] + (g[(iy + 1) % n][(ix + 1) % n] - g[(iy + 1) % n][ix]) * fx
                out[y][x] += amp * (a + (b - a) * fy)
    return out


def shapes(G, on, lo, hi):
    """Groups of touching pixels whose letter is in on (4 neighbours, wrapping), lo..hi pixels big."""
    seen = set()
    for y0 in range(T):
        for x0 in range(T):
            if (x0, y0) in seen or G.get(x0, y0) not in on:
                continue
            todo, got = [(x0, y0)], []
            seen.add((x0, y0))
            while todo:
                x, y = todo.pop()
                got.append((x, y))
                for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                    p = ((x + dx) % T, (y + dy) % T)
                    if p not in seen and G.get(*p) in on:
                        seen.add(p); todo.append(p)
            if lo <= len(got) <= hi:
                yield got


def round_glow(G):
    """Glowing shapes 2 or more pixels thick get a dim edge at the bottom right: they look round."""
    was = {(x, y): G.get(x, y) for y in range(T) for x in range(T)}
    def lit(x, y): return was[(x % T, y % T)] in GLOW
    for (x, y), c in was.items():
        if c != "a" or (lit(x + 1, y) and lit(x, y + 1)):
            continue
        if any(lit(x + ox, y) and lit(x, y + oy) and lit(x + ox, y + oy) for ox in (-1, 1) for oy in (-1, 1)):
            G.set(x, y, "b")


def finish(G, name, rnd):
    s = spec(name)
    if s["round"]:
        round_glow(G)
    v = [[SHADE.get(G.get(x, y)) for x in range(T)] for y in range(T)]
    rock = [[v[y][x] is not None for x in range(T)] for y in range(T)]
    add = [[0.0] * T for _ in range(T)]
    if s["tone"]:
        for got in shapes(G, "1234", 14, 700):
            d = rnd.uniform(-1, 1) * s["tone"]
            for (x, y) in got:
                add[y][x] += d
    if s["bevel"]:                  # near a crack at the top left: lit, near one at the bottom right: shaded
        def edge(x, y):
            c = G.get(x, y)
            return c == "0" or c in GLOW
        for y in range(T):
            for x in range(T):
                if not rock[y][x] or v[y][x] < 1:
                    continue
                near = 0.0
                for d, k in ((1, 1.0), (2, 0.6), (3, 0.3)):
                    near += k * ((edge(x - d, y) + edge(x, y - d)) - (edge(x + d, y) + edge(x, y + d)))
                add[y][x] += max(-1.0, min(1.0, near * 0.6)) * s["bevel"]
    big = cloud(rnd, ((4, 0.75), (8, 0.45)))
    out = {}
    for y in range(T):
        for x in range(T):
            if not rock[y][x]:
                continue
            c = v[y][x]
            nb = [v[(y + dy) % T][(x + dx) % T] for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))]
            nb = [n for n in nb if n is not None]
            if nb and s["smooth"]:
                c += (sum(nb) / len(nb) - c) * s["smooth"] * 1.4
            elif nb and all(abs(n - c) >= 1 for n in nb):      # a lone speck: softer
                c += (sum(nb) / len(nb) - c) * 0.35
            c += add[y][x]
            c += big[y][x] * s["macro"] * (1.0 if v[y][x] >= 1 else 0.5)
            out[(x, y)] = STEPS[max(0, min(9, int(math.floor(c * 2 + 0.5))))]
    for (x, y), c in out.items():
        G.set(x, y, c)


def sprite(G, x, y, rows):
    """Stamp a little picture: its bottom middle at (x, y), '.' = leave what's there."""
    w = len(rows[0])
    for j, r in enumerate(rows):
        for i, c in enumerate(r):
            if c != ".":
                G.set(x - w // 2 + i, y - len(rows) + 1 + j, c)


def haze(G, rnd, cut=0.1, steps="np34z", on="0123"):
    """A soft cloud across the wall: rock shades that get lighter, its brightest parts in the glow's own color."""
    f = cloud(rnd, ((3, 0.8), (7, 0.45), (13, 0.2)))
    for y in range(T):
        for x in range(T):
            k = (f[y][x] - cut) / 0.13
            if k > 0 and G.get(x, y) in on:
                c = steps[min(len(steps) - 1, int(k))]
                if c not in STEPS or SHADE[c] > SHADE[G.get(x, y)]:
                    G.set(x, y, c)
