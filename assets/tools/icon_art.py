#!/usr/bin/env python3
"""HOME Menu icon (48x48) and banner picture (256x128), rendered from the game's own
voxel models: Max with his Diamond Pickaxe, the ore blocks and the Mine Cart.

  python3 icon_art.py <dump dir> <assets dir>

dump dir: miner.txt, cart.txt, ores.rgba from tools/home_art_dump.c. Needs numpy + Pillow.
make_home_art.sh does both steps.
Everything is drawn 8x too big and shrunk, so the edges come out smooth.
"""
import math
import os
import sys

import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter

SS = 8                                       # how much bigger things are drawn before shrinking


# ---------------------------------------------------------------- a small 3D renderer
def rot(axis, a):
    c, s = math.cos(a), math.sin(a)
    return np.array({"x": [[1, 0, 0], [0, c, -s], [0, s, c]], "y": [[c, 0, s], [0, 1, 0], [-s, 0, c]], "z": [[c, -s, 0], [s, c, 0], [0, 0, 1]]}[axis])


class Scene:
    """Quads with a color or a picture. Camera looks along -z; x right, y up."""

    def __init__(self, light=(-0.45, 0.75, 0.62)):
        self.q = []
        self.light = np.array(light) / np.linalg.norm(light)

    def quad(self, p, rgb=None, tex=None, glow=False):
        self.q.append((np.asarray(p, float), rgb, tex, glow))

    def box(self, lo, hi, m=np.eye(3), t=(0, 0, 0), rgb=None, tex=None):
        (a, b, c), (d, e, f) = lo, hi
        for p in ([(d, b, f), (d, b, c), (d, e, c), (d, e, f)], [(a, b, c), (a, b, f), (a, e, f), (a, e, c)],
                  [(a, e, f), (d, e, f), (d, e, c), (a, e, c)], [(a, b, c), (d, b, c), (d, b, f), (a, b, f)],
                  [(a, b, f), (d, b, f), (d, e, f), (a, e, f)], [(d, b, c), (a, b, c), (a, e, c), (d, e, c)]):
            self.quad(np.array(p, float) @ m.T + t, rgb, tex)

    def render(self, w, h, cam, scale, view=np.eye(3), persp=0.0):
        """cam = the point at the middle of the picture, scale = pixels per unit, persp = 1 / distance"""
        w, h, scale = w * SS, h * SS, scale * SS
        img = np.zeros((h, w, 4), np.uint8)
        zb = np.full((h, w), -1e9, np.float32)
        for p, rgb, tex, glow in self.q:
            v = (p - cam) @ view.T
            n = np.cross(v[1] - v[0], v[2] - v[0])
            ln = np.linalg.norm(n)
            if ln < 1e-12:
                continue
            n /= ln
            k = 1.0 / np.maximum(0.05, 1 - v[:, 2] * persp)
            s = np.stack([w / 2 + v[:, 0] * k * scale, h / 2 - v[:, 1] * k * scale, v[:, 2]], 1)
            area = (s[1, 0] - s[0, 0]) * (s[2, 1] - s[0, 1]) - (s[2, 0] - s[0, 0]) * (s[1, 1] - s[0, 1])
            if area >= 0:                                            # facing away
                continue
            d = float(n @ (view @ self.light))
            sh = 1.0 if glow else 0.50 + 0.62 * max(0, d) + 0.05 * n[1]
            hl = 0.0 if glow else max(0.0, d - 0.86) * 1.5
            x0, x1 = max(0, int(s[:, 0].min())), min(w, int(s[:, 0].max()) + 2)
            y0, y1 = max(0, int(s[:, 1].min())), min(h, int(s[:, 1].max()) + 2)
            if x0 >= x1 or y0 >= y1:
                continue
            X, Y = np.meshgrid(np.arange(x0, x1) + 0.5, np.arange(y0, y1) + 0.5)
            # flat quad: solve position along its two edges (affine, fine for small faces)
            e1, e2 = s[1] - s[0], s[-1] - s[0]                       # (3 corners = a triangle)
            det = e1[0] * e2[1] - e1[1] * e2[0]
            if abs(det) < 1e-9:
                continue
            u = ((X - s[0, 0]) * e2[1] - (Y - s[0, 1]) * e2[0]) / det
            t = (e1[0] * (Y - s[0, 1]) - e1[1] * (X - s[0, 0])) / det
            z = s[0, 2] + u * e1[2] + t * e2[2]
            box = zb[y0:y1, x0:x1]
            ok = (u >= -1e-6) & (u <= 1 + 1e-6) & (t >= -1e-6) & (t <= 1 + 1e-6) & (z > box)
            if len(s) == 3:
                ok &= u + t <= 1 + 1e-6
            if not ok.any():
                continue
            box[ok] = z[ok]
            if tex is not None:
                th, tw = tex.shape[:2]
                c = tex[np.clip(((1 - t[ok]) * th).astype(int), 0, th - 1), np.clip((u[ok] * tw).astype(int), 0, tw - 1)].astype(float)
            else:
                c = np.array(rgb, float)[None]
            c = c * min(sh, 1.0) + (255 - c) * max(0.0, sh - 1.0) + (255 - c) * hl
            out = img[y0:y1, x0:x1]
            out[ok, :3] = np.clip(c, 0, 255)
            out[ok, 3] = 255
        return Image.fromarray(img, "RGBA")


def read_dump(path):
    parts, xf, org = {}, [], np.zeros(3)
    for line in open(path):
        w = line.split()
        if w[0] == "part":
            cur = parts.setdefault(int(w[1]), [])
        elif w[0] == "q":
            p, d = np.array(list(map(float, w[6:]))).reshape(4, 3), int(w[5])
            if np.cross(p[1] - p[0], p[2] - p[0])[d // 2] * (-1 if d & 1 else 1) < 0:
                p = p[[1, 0, 3, 2]]                                  # corners counter-clockwise from outside
            cur.append((tuple(map(int, w[1:4])), int(w[4]), p))
        elif w[0] == "x":
            v = np.array(list(map(float, w[3:])))
            xf.append((int(w[1]), int(w[2]), v[:9].reshape(3, 3), v[9:]))
        else:
            org = np.array(list(map(float, w[1:])))
    return parts, xf, org


class Models:
    def __init__(self, d):
        self.miner, self.cart = read_dump(os.path.join(d, "miner.txt")), read_dump(os.path.join(d, "cart.txt"))
        ores = Image.frombytes("RGBA", (256, 192), open(os.path.join(d, "ores.rgba"), "rb").read())
        self.ore = lambda i: np.array(ores.crop((i % 8 * 32, i // 8 * 32, i % 8 * 32 + 32, i // 8 * 32 + 32)).convert("RGB"))

    def add_miner(self, sc, frame, m=np.eye(3), t=(0, 0, 0), only=None):
        """Max as he stands in that frame of the dumped swing (1 unit = 1 block)."""
        parts, xf, _ = self.miner
        for f, i, r, p in xf:
            if f == frame and (only is None or i in only):
                for rgb, glow, q in parts[i]:
                    sc.quad((q @ r.T + p) @ m.T + t, rgb, None, glow == 1)

    def add_cart(self, sc, m, t):
        gems = [(255, 214, 70), (236, 60, 78), (110, 214, 255), (128, 226, 96), (186, 128, 255)]
        parts, xf, org = self.cart
        for _, i, r, p in xf:
            for rgb, glow, q in parts[i]:
                sc.quad((q @ r.T + p - org) @ m.T + t, gems[i * 3 % 5] if i >= 2 else rgb)


ORE = {"dirt": 0, "stone": 1, "ruby": 7, "gold": 8, "diamond": 9, "frost": 24, "spore": 30, "star": 35}


def outline(im, px, col):
    """A solid outline px wide (final pixels) around everything drawn."""
    a = im.getchannel("A").point(lambda v: 255 if v > 127 else 0)
    r = int(px * SS)
    small = a.resize((a.width // 2, a.height // 2), Image.BOX)
    fat = small.filter(ImageFilter.GaussianBlur(r / 2 * 0.6)).point(lambda v: 255 if v > 22 else 0).resize(a.size, Image.BILINEAR)
    base = Image.new("RGBA", im.size, col + (0,))
    base.putalpha(ImageChops.lighter(fat, a))
    base.alpha_composite(im)
    return base


def glow(size, at, r, col, strength):
    """A soft round light."""
    w, h = size
    y, x = np.mgrid[0:h, 0:w]
    d = np.hypot(x - at[0] * SS, y - at[1] * SS) / (r * SS)
    a = (np.clip(1 - d, 0, 1) ** 1.6 * 255 * strength).astype(np.uint8)
    im = Image.new("RGBA", size, col + (0,))
    im.putalpha(Image.fromarray(a))
    return im


def shrink(im, w, h, sharpen=60):
    """Averages 8x8 down to 1 pixel (premultiplied, so cut-out edges keep their color), then crisps it up."""
    a = np.asarray(im, np.float32)
    al = a[..., 3:] / 255
    s = np.concatenate([a[..., :3] * al, al], -1).reshape(h, SS, w, SS, 4).mean((1, 3))
    rgb = s[..., :3] / np.maximum(s[..., 3:], 1e-4)
    out = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8), "RGB").filter(ImageFilter.UnsharpMask(0.7, sharpen, 0)).convert("RGBA")
    out.putalpha(Image.fromarray(np.clip(s[..., 3] * 255 + 0.5, 0, 255).astype(np.uint8)))
    return out


def star(d, x, y, r, col=(255, 255, 240, 255)):
    x, y, r = x * SS, y * SS, r * SS
    k = r * 0.2
    d.polygon([(x, y - r), (x + k, y - k), (x + r, y), (x + k, y + k), (x, y + r), (x - k, y + k), (x - r, y), (x - k, y - k)], fill=col)


# ---------------------------------------------------------------- letters
FONT = {
    "M": ["10001", "11011", "11111", "10101", "10001", "10001", "10001"], "I": ["11111", "00100", "00100", "00100", "00100", "00100", "11111"],
    "N": ["10001", "11001", "10101", "10011", "10001", "10001", "10001"], "E": ["11111", "10000", "10000", "11110", "10000", "10000", "11111"],
    "R": ["11110", "10001", "10001", "11110", "10100", "10010", "10001"], "S": ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    "H": ["10001", "10001", "10001", "11111", "10001", "10001", "10001"], "A": ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    "V": ["10001", "10001", "10001", "10001", "10001", "01010", "00100"], "'": ["1", "1", "0", "0", "0", "0", "0"],
    "3": ["11110", "00001", "00001", "01110", "00001", "00001", "11110"], "D": ["111100", "100010", "100001", "100001", "100001", "100010", "111100"],
}
GOLD = [(255, 244, 160), (255, 226, 96), (252, 208, 62), (244, 190, 46), (232, 168, 38), (214, 144, 32), (194, 120, 28)]
ICE = [(244, 255, 255), (196, 244, 255), (144, 228, 255), (104, 206, 252), (76, 178, 242), (58, 150, 228), (44, 124, 208)]


def text_width(s):
    return sum(len(FONT[c][0]) for c in s) + 1.2 * (len(s) - 1)


def add_text(sc, s, x, y, cell, depth, ramp, side):
    """Extruded pixel letters; (x, y) = top left, in the scene's units."""
    for c in s:
        g = FONT[c]
        for j, row in enumerate(g):
            for i, b in enumerate(row):
                if b != "1":
                    continue
                on = lambda a, d: 0 <= d < 7 and 0 <= a < len(row) and g[d][a] == "1"
                x0, x1, y1, y0 = x + i * cell, x + (i + 1) * cell, y - j * cell, y - (j + 1) * cell
                sc.quad([(x0, y0, 0), (x1, y0, 0), (x1, y1, 0), (x0, y1, 0)], ramp[j], None, True)
                if not on(i, j - 1):                                 # a bright lip along the top of each stroke
                    e = cell * 0.26
                    sc.quad([(x0, y1 - e, 0.01), (x1, y1 - e, 0.01), (x1, y1, 0.01), (x0, y1, 0.01)], (255, 255, 236), None, True)
                    sc.quad([(x0, y1, 0), (x1, y1, 0), (x1, y1, -depth), (x0, y1, -depth)], side)
                if not on(i, j + 1):
                    sc.quad([(x0, y0, -depth), (x1, y0, -depth), (x1, y0, 0), (x0, y0, 0)], side)
                if not on(i + 1, j):
                    sc.quad([(x1, y0, 0), (x1, y0, -depth), (x1, y1, -depth), (x1, y1, 0)], side)
                if not on(i - 1, j):
                    sc.quad([(x0, y0, -depth), (x0, y0, 0), (x0, y1, 0), (x0, y1, -depth)], side)
        x += (len(g[0]) + 1.2) * cell


def crystal(sc, x, y, z, r, h, rgb, lean, turn=0.3):
    m = rot("z", lean) @ rot("y", turn)
    low = [np.array([r * math.cos(math.pi * i / 3), 0, r * math.sin(math.pi * i / 3)]) for i in range(6)]
    put = lambda p, up=0.0: m @ (p + np.array([0, up, 0])) + np.array([x, y, z])
    for i in range(6):
        j = (i + 1) % 6
        k = [0.72, 1.15, 0.92, 0.66, 0.82, 0.86][i]
        c = tuple(min(255, v * k + (30 if k > 1 else 0)) for v in rgb)
        sc.quad([put(low[i]), put(low[i], h), put(low[j], h), put(low[j])], c, None, True)
        tip = put(np.zeros(3), h + r * 1.5)
        c = tuple(min(255, v * (k + 0.15) + 16) for v in rgb)
        sc.quad([put(low[i], h), tip, put(low[j], h)], c, None, True)


# ================================================================ ICON 48x48
def make_icon(M):
    W = 48 * SS
    # a lantern-lit cave wall with light rays behind Max
    bg = Image.new("RGBA", (W, W), (46, 26, 44, 255))
    rays = Image.new("RGBA", (W, W))
    d = ImageDraw.Draw(rays)
    cx, cy = 25 * SS, 20 * SS
    for i in range(12):
        a = 2 * math.pi * (i + 0.25) / 12
        d.polygon([(cx, cy), (cx + 60 * SS * math.cos(a - 0.13), cy + 60 * SS * math.sin(a - 0.13)), (cx + 60 * SS * math.cos(a + 0.13), cy + 60 * SS * math.sin(a + 0.13))], fill=(255, 176, 60, 120))
    bg.alpha_composite(glow((W, W), (25, 20), 36, (236, 112, 38), 1.0))
    bg.alpha_composite(rays)
    bg.alpha_composite(glow((W, W), (25, 18), 25, (255, 214, 96), 1.0))

    # the pickaxe, big, slung behind his head
    parts, _, _ = M.miner
    sc = Scene()
    m = rot("z", -0.62) @ rot("y", math.pi / 2) @ rot("x", math.pi / 2)
    for rgb, g, q in parts[7]:
        sc.quad(q @ m.T, rgb, None, g == 1)
    pick = outline(sc.render(48, 48, np.array([-3.5, 7.6, 0]), 1.42), 1.1, (40, 20, 26))
    bg.alpha_composite(pick)

    # Max: head and shoulders
    sc = Scene(light=(-0.35, 0.62, 0.8))
    M.add_miner(sc, 145, rot("y", -0.93), only=(2, 3, 4))
    pts = np.concatenate([q[0] for q in sc.q])
    top, mid = pts[:, 1].max(), (pts[:, 0].max() + pts[:, 0].min()) / 2
    bust = sc.render(48, 48, np.array([mid, top - 0.56, 0]), 37, rot("x", 0.10), 0.12)
    bg.alpha_composite(outline(bust, 1.1, (40, 20, 26)), (-0 * SS, 1 * SS))

    # a heap of ore in front
    sc = Scene()
    for x, y, z, s, tex, turn in [(-0.62, -0.02, 0.2, 0.62, "gold", 0.5), (0.70, -0.06, 0.1, 0.56, "diamond", -0.45)]:
        sc.box((-s / 2, 0, -s / 2), (s / 2, s, s / 2), rot("y", turn), (x, y, z), tex=np.clip(M.ore(ORE[tex]) * 1.35 + 14, 0, 255))
    heap = outline(sc.render(48, 48, np.array([0, 0.83, 0]), 26, rot("x", 0.42), 0.1), 1.1, (40, 20, 26))
    bg.alpha_composite(heap)
    # the crystal 3D badge
    sc = Scene()
    add_text(sc, "3D", 0, 0, 1.0, 1.6, ICE, (30, 92, 182))
    badge = sc.render(48, 48, np.array([17.9, -17.2, 0]), 1.2, rot("x", -0.2))
    bg.alpha_composite(outline(badge, 1.1, (18, 36, 92)))
    d = ImageDraw.Draw(bg)
    star(d, 8.5, 33.5, 3.6)
    star(d, 41.5, 35.5, 2.8)
    return shrink(bg, 48, 48).convert("RGB")


# ================================================================ BANNER 256x128
def rgba4(im):
    """What bannertool keeps: 4 bits a channel. A light ordered dither hides the steps."""
    a = np.asarray(im, float)
    b = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 - 0.47
    t = np.tile(b, (a.shape[0] // 4, a.shape[1] // 4))[..., None] * 0.75
    c = np.clip(np.round(a[..., :3] / 17 + t), 0, 15) * 17
    al = np.clip(np.round(a[..., 3:] / 17), 0, 15) * 17
    return Image.fromarray(np.concatenate([c, al], -1).astype(np.uint8), "RGBA")


POSE = (150, -1.15)                           # frame of the swing, turn


def make_banner(M):
    W, H = 256, 128
    out = Image.new("RGBA", (W * SS, H * SS))
    ink = (44, 24, 30)
    # the diorama: 1 unit = 1 block, on a floating piece of cave floor with ore of all five worlds
    sc = Scene(light=(-0.35, 0.7, 0.75))
    T = {k: M.ore(v) for k, v in ORE.items()}
    c, n = 0.66, 12
    world = {1: "ruby", 3: "gold", 5: "frost", 7: "diamond", 9: "spore", 10: "star"}
    for i in range(n):
        x = (i - n / 2) * c
        for k in range(3):
            if i in (0, n - 1) and k != 1:
                continue
            z = 0.75 - k * c
            sc.box((x, -c, z - c), (x + c, 0, z), tex=T[world.get(i, "stone") if k == 0 else "stone"])
    M.add_miner(sc, POSE[0], rot("y", POSE[1]) * 1.1, (-2.3, -0.08, 0.3))
    sc.box((-0.55, 0, -0.55), (0.55, 1.1, 0.55), rot("y", 0.35), (-0.72, 0, -0.1), tex=np.clip(T["gold"] * 1.25 + 8, 0, 255))
    M.add_cart(sc, rot("y", math.pi / 2 - 0.3) * 1.12, (1.45, 0, 0.0))
    for x, z, r, h, col, lean in [(-3.5, -0.4, 0.19, 0.8, (190, 130, 255), 0.16), (-3.62, 0.0, 0.12, 0.35, (190, 130, 255), 0.4),
                                  (0.22, -0.8, 0.19, 1.0, (240, 62, 80), 0.10), (0.02, 0.45, 0.10, 0.25, (240, 62, 80), 0.3),
                                  (3.05, -0.4, 0.21, 0.95, (100, 210, 252), -0.10), (3.5, -0.3, 0.14, 0.5, (100, 210, 252), -0.35),
                                  (2.75, 0.4, 0.11, 0.3, (128, 226, 96), 0.2), (3.0, 0.45, 0.09, 0.18, (128, 226, 96), -0.3)]:
        crystal(sc, x, 0, z, r, h, col, lean)
    dio = sc.render(W, H, np.array([0, 1.22, 0]), 26.2, rot("x", 0.20), 0.05)
    out.alpha_composite(outline(dio, 1.5, ink), (0, 9 * SS))

    # the logo
    sc = Scene()
    c1, c2, c3 = 0.118, 0.142, 0.172
    w1, w2, w3 = text_width("MINER'S") * c1, text_width("HAVEN") * c2, text_width("3D") * c3
    total = w2 + 0.42 + w3
    x0 = -total / 2
    add_text(sc, "HAVEN", x0, 1.02, c2, 0.36, GOLD, (184, 108, 28))
    add_text(sc, "MINER'S", x0 + (w2 - w1) / 2, 2.0, c1, 0.36, GOLD, (184, 108, 28))
    gold = sc.render(W, H, np.array([0, 1.0, 0]), 24.5, rot("x", -0.16) @ rot("y", 0.0), 0.10)
    sc = Scene()
    add_text(sc, "3D", x0 + w2 + 0.42, 1.62, c3, 0.5, ICE, (30, 92, 182))
    ice = sc.render(W, H, np.array([0, 1.0, 0]), 24.5, rot("x", -0.16), 0.10)
    logo = outline(gold, 1.6, ink)
    logo.alpha_composite(outline(ice, 1.6, (18, 36, 92)))
    out.alpha_composite(logo, (0, 0), (0, 35 * SS, W * SS, H * SS))
    d = ImageDraw.Draw(out)
    star(d, 64, 9, 6)
    star(d, 199, 13, 5)
    star(d, 119, 74, 5)
    return shrink(out, W, H, 40)


def mock(icon, banner):
    """About what the HOME Menu shows: the banner over its pale top screen, the icon in the grid."""
    top = Image.new("RGBA", (400, 240), (236, 240, 244, 255))
    d = ImageDraw.Draw(top)
    for y in range(240):
        d.line([(0, y), (400, y)], fill=(244 - y // 12, 247 - y // 14, 250 - y // 16, 255))
    top.alpha_composite(banner, (72, 56))
    bot = Image.new("RGBA", (320, 240), (214, 220, 228, 255))
    d = ImageDraw.Draw(bot)
    for j in range(3):
        for i in range(5):
            x, y = 14 + i * 60, 40 + j * 60
            d.rounded_rectangle((x, y, x + 53, y + 53), 7, fill=(238, 242, 246), outline=(186, 194, 206))
    d.rounded_rectangle((132, 98, 189, 155), 9, fill=(255, 255, 255), outline=(40, 170, 220), width=3)
    bot.paste(icon, (137, 103))
    im = Image.new("RGBA", (400, 488), (30, 30, 36, 255))
    im.paste(top, (0, 0))
    im.paste(bot, (40, 248))
    return im


if __name__ == "__main__":
    M, out = Models(sys.argv[1]), sys.argv[2]
    pv = os.path.join(out, "previews")
    os.makedirs(pv, exist_ok=True)
    icon = make_icon(M)
    icon.save(os.path.join(out, "icon.png"))
    icon.resize((384, 384), Image.NEAREST).save(os.path.join(pv, "icon_x8.png"))
    banner = rgba4(make_banner(M))
    banner.save(os.path.join(out, "banner.png"))
    banner.resize((1024, 512), Image.NEAREST).save(os.path.join(pv, "banner_x4.png"))
    m = mock(icon, banner)
    m.resize((m.width * 2, m.height * 2), Image.NEAREST).convert("RGB").save(os.path.join(pv, "home_menu_mock.png"))
