#!/usr/bin/env python3
# Miner's Haven - bakes the game font into source/font_data.c (run on a PC).
#
#   python3 tools/make_font.py tools/fonts/Nunito.ttf source/font_data.c
#
# Every text size the game uses is pre-rendered at its exact pixel size, smooth
# (anti-aliased), with the dark outline, drop shadow and a light top-to-bottom
# shine already baked in. The 3DS then draws each letter as one textured quad at
# 1:1 scale, so text is crisp instead of a shrunken, blocky system font, and an
# outlined letter costs 1 draw instead of 5.
#
# Two styles are baked into the same atlas:
#   FONT_GLYPHS     - outlined: white fill, thin dark outline, drop shadow. For
#                     text over the 3D world, HUD and dark panels (tinted).
#   FONT_GLYPHS_INK - ink: plain letters, no outline or shadow. For dark text on
#                     light panels (the NPC dialogue parchment), where an outline
#                     would smear the letters together (fontDrawInk in font.c).
# Dec 7 2026 readability pass: small sizes use a lighter weight so the outlines
# of neighbouring letters no longer glue together, and the shine is softer.
# Dec 10 2026 (chase): ALL text now uses the letters of Barnaby's dialogue (the
# ink style): same weight, same smooth un-hinted shapes, flat fill, no shine.
# The outlined style is just those letters with a thin dark edge so they stay
# readable over the 3D world. Sizes up to SMALL get a soft halo + solid drop
# shadow instead of a solid outline (the heavier letters sit close together).
#
# Font: Nunito (SIL Open Font License 1.1, see tools/fonts/OFL.txt).
import sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont

INK_WEIGHT = 750                 # Nunito's weight axis: 200 ExtraLight .. 1000 Black
SIZES = [9, 10, 11, 12, 13, 14, 15, 16, 18, 22]   # em sizes in pixels (see fontPick in font.c)
FIRST, LAST = 32, 126            # printable ASCII
ATLAS_W, ATLAS_H = 512, 1024     # 2 styles x 10 sizes; 1 MB LA8 texture
BASELINE = 0.95                  # baseline sits this many ems below the draw y
SHADOW_ALPHA = 0.55
SHINE = 0.0                      # flat fill like Barnaby's ink letters (was 0.12)
HALO_ALPHA = 0.6                 # outline strength at sizes <= SMALL
SMALL = 12                       # outlined sizes up to this get the small-text treatment


def spacing(px, ch, ink):
    # Extra pen advance for the outlined style. Each outlined letter is 1 px
    # wider on both sides than its advance, so at small sizes neighbours'
    # outlines touched (hardware photos, Dec 7: "Mine cart" read as
    # "Mine cait", "2:01" as "201", "60 Iron" as "60Iron").
    # +1 px per letter at 10 px and below, and a minimum word gap, fix that.
    if ink or px > SMALL:
        return 0
    if ch == " ":
        return None                # handled in main: minimum gap
    return 1 if px <= 10 else 0


def outline_weight(px):
    # Dec 10: the same weight as Barnaby's dialogue letters at every size
    # (was 600..800 by size), so all game text is one font.
    return INK_WEIGHT


def outline_radius(px):
    return 1 if px < 18 else 2


def dilate(a, r):
    out = a.copy()
    h, w = a.shape
    for dy in range(-r, r + 1):
        for dx in range(-r, r + 1):
            if dx * dx + dy * dy > r * r + r:      # round-ish pen
                continue
            sh = np.zeros_like(a)
            ys, yd = (slice(0, h - dy), slice(dy, h)) if dy >= 0 else (slice(-dy, h), slice(0, h + dy))
            xs, xd = (slice(0, w - dx), slice(dx, w)) if dx >= 0 else (slice(-dx, w), slice(0, w + dx))
            sh[yd, xd] = a[ys, xs]
            out = np.maximum(out, sh)
    return out


def shift(a, dx, dy):
    out = np.zeros_like(a)
    h, w = a.shape
    out[dy:h, dx:w] = a[0:h - dy, 0:w - dx]
    return out


def render_glyph(font, ch, px, ink=False):
    r = 0 if ink else outline_radius(px)
    pad = r + 3
    base = round(px * BASELINE)
    adv = font.getlength(ch)
    W = int(adv + px) + pad * 2
    H = int(px * 1.6) + pad * 2
    img = Image.new("L", (W, H), 0)
    ImageDraw.Draw(img).text((pad, pad + base), ch, font=font, fill=255, anchor="ls")
    fill = np.asarray(img, dtype=np.float32) / 255.0
    if ink:                       # plain letter: white, so the tint is the ink color
        a = fill
        L = np.ones_like(fill)
        return crop(L, a, pad, adv)
    outl = dilate(fill, r)
    shad = shift(outl, 1, 1) * SHADOW_ALPHA
    if px <= SMALL:
        # Barnaby's letters leave only ~1 px between neighbours at small sizes,
        # so a solid outline would glue them together. A soft halo plus a solid
        # drop shadow (down-right) keeps the gaps light and the edges dark.
        shad = np.maximum(shift(fill, 1, 1) * 0.95, shad * 0.6)
        outl = outl * HALO_ALPHA

    # light shine: white at cap top, a little darker at the baseline
    cap_top = pad + base - px * 0.72
    rows = np.arange(H, dtype=np.float32)[:, None]
    t = np.clip((rows - cap_top) / (px * 0.72), 0, 1)
    shine = 1.0 - SHINE * t

    # composite (premultiplied): shadow, then black outline, then the fill
    a = shad
    c = np.zeros_like(a)
    a = outl + a * (1 - outl)
    c = c * (1 - outl)
    c = fill * shine + c * (1 - fill)
    a = fill + a * (1 - fill)
    L = np.where(a > 0.001, c / np.maximum(a, 1e-6), 0)
    return crop(L, a, pad, adv)


def crop(L, a, pad, adv):
    ys, xs = np.nonzero(a > 0.004)
    if len(xs) == 0:
        return None, round(adv)
    x0, x1, y0, y1 = xs.min(), xs.max() + 1, ys.min(), ys.max() + 1
    la = np.stack([np.clip(L[y0:y1, x0:x1] * 255 + 0.5, 0, 255),
                   np.clip(a[y0:y1, x0:x1] * 255 + 0.5, 0, 255)], axis=-1).astype(np.uint8)
    return (la, x0 - pad, y0 - pad), round(adv)


def main():
    ttf, out_c = sys.argv[1], sys.argv[2]
    atlas = np.zeros((ATLAS_H, ATLAS_W, 2), np.uint8)
    glyphs = []          # per size: list of (x, y, w, h, xoff, yoff, adv); outlined sizes, then ink sizes
    line_h = [round(px * 1.30) for px in SIZES]
    cx = cy = shelf = 0
    for ink, px in [(False, p) for p in SIZES] + [(True, p) for p in SIZES]:
        # Every style and size uses the smooth (un-hinted) RAQM layout of
        # Barnaby's dialogue (small outlined text used hinted BASIC until Dec 10).
        font = ImageFont.truetype(ttf, px, layout_engine=ImageFont.Layout.RAQM)
        try:
            font.set_variation_by_axes([INK_WEIGHT if ink else outline_weight(px)])
        except Exception:
            pass
        row = []
        for code in range(FIRST, LAST + 1):
            g, adv = render_glyph(font, chr(code), px, ink)
            extra = spacing(px, chr(code), ink)
            if extra is None:
                adv = max(adv, round(px * 0.3))
            else:
                adv += extra
            if g is None:
                row.append((0, 0, 0, 0, 0, 0, adv))
                continue
            la, xo, yo = g
            h, w = la.shape[:2]
            if cx + w + 1 > ATLAS_W:
                cx, cy, shelf = 0, cy + shelf + 1, 0
            if cy + h > ATLAS_H:
                sys.exit("atlas full")
            atlas[cy:cy + h, cx:cx + w] = la
            row.append((cx, cy, w, h, xo, yo, adv))
            cx += w + 1
            shelf = max(shelf, h)
        glyphs.append(row)
    used = cy + shelf
    print("atlas rows used: %d / %d" % (used, ATLAS_H))

    with open(out_c, "w") as f:
        f.write("// Generated by tools/make_font.py - do not edit by hand.\n")
        f.write("// Nunito font, SIL Open Font License 1.1 (tools/fonts/OFL.txt).\n")
        f.write('#include "font_data.h"\n\n')
        f.write("const unsigned char FONT_PX[FONT_NUM_SIZES] = { %s };\n" % ", ".join(map(str, SIZES)))
        f.write("const unsigned char FONT_LINE_H[FONT_NUM_SIZES] = { %s };\n\n" % ", ".join(map(str, line_h)))
        n = len(SIZES)
        for name, rows in (("FONT_GLYPHS", glyphs[:n]), ("FONT_GLYPHS_INK", glyphs[n:])):
            f.write("const FontGlyph %s[FONT_NUM_SIZES][FONT_NUM_GLYPHS] = {\n" % name)
            for row in rows:
                f.write("  {\n")
                for i in range(0, len(row), 4):
                    f.write("    " + " ".join("{%d,%d,%d,%d,%d,%d,%d}," % g for g in row[i:i + 4]) + "\n")
                f.write("  },\n")
            f.write("};\n\n")
        flat = atlas.reshape(-1)
        f.write("// %dx%d, 2 bytes per pixel (luminance, alpha), rows top to bottom\n" % (ATLAS_W, ATLAS_H))
        f.write("const unsigned char FONT_ATLAS[FONT_ATLAS_W * FONT_ATLAS_H * 2] = {\n")
        for i in range(0, len(flat), 32):
            f.write(",".join(str(v) for v in flat[i:i + 32]) + ",\n")
        f.write("};\n")

    Image.fromarray(atlas[:, :, 1]).save(out_c.replace(".c", "_atlas_preview.png")) if len(sys.argv) > 3 else None


if __name__ == "__main__":
    main()
