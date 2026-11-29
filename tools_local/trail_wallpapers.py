#!/usr/bin/env python3
"""TrailPoint sleep wallpapers: outdoor art for the X4 Pro's 480x800 panel.

Each piece is drawn in grayscale at 4x, reduced to 480x800, then turned into
black and white with an 8x8 ordered dither (tones become even patterns, lines
stay crisp). Saved as Pillow 1-bit BMPs, the exact format the Wallpapers app
reads from /wallpapers (48,062 bytes each; see site/wallpapers/convert.js).

    python3 tools_local/trail_wallpapers.py <out-dir> [--preview sheet.png]
"""
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H = 480, 800
S = 4  # supersample
SW, SH = W * S, H * S
FONT_DIR = Path("/usr/share/fonts/opentype/inter")


def font(size, weight="SemiBold"):
    for name in (f"Inter-{weight}.otf", "Inter-Regular.otf"):
        p = FONT_DIR / name
        if p.exists():
            return ImageFont.truetype(str(p), size * S)
    return ImageFont.load_default()


BAYER8 = (np.array([
    [0, 32, 8, 40, 2, 34, 10, 42], [48, 16, 56, 24, 50, 18, 58, 26],
    [12, 44, 4, 36, 14, 46, 6, 38], [60, 28, 52, 20, 62, 30, 54, 22],
    [3, 35, 11, 43, 1, 33, 9, 41], [51, 19, 59, 27, 49, 17, 57, 25],
    [15, 47, 7, 39, 13, 45, 5, 37], [63, 31, 55, 23, 61, 29, 53, 21]]) + 0.5) / 64.0


def finish(img):
    """4x grayscale -> 480x800 1-bit via ordered dither."""
    small = img.resize((W, H), Image.LANCZOS)
    a = np.asarray(small, dtype=np.float32) / 255.0
    th = np.tile(BAYER8, (H // 8, W // 8))
    bw = (a > th).astype(np.uint8) * 255
    return Image.fromarray(bw, "L").convert("1", dither=Image.NONE)


def canvas(bg=255):
    img = Image.new("L", (SW, SH), bg)
    return img, ImageDraw.Draw(img)


def label(d, text, sub=None, fill=0, y=None):
    """Small map-legend caption near the bottom."""
    f = font(15, "SemiBold")
    y = SH - 70 * S if y is None else y
    spaced = " ".join(text)  # letter-spaced
    tw = d.textlength(spaced, font=f)
    d.text(((SW - tw) / 2, y), spaced, font=f, fill=fill)
    if sub:
        f2 = font(11, "Medium")
        sw = d.textlength(sub, font=f2)
        d.text(((SW - sw) / 2, y + 24 * S), sub, font=f2, fill=fill)


def ridge(rng, n, rough, y0, amp, seed_pts=None):
    """1-D midpoint displacement ridgeline: returns y for each x in [0, SW]."""
    size = 2 ** n + 1
    ys = np.zeros(size)
    ys[0], ys[-1] = (seed_pts or (rng.uniform(-1, 1), rng.uniform(-1, 1)))
    step, scale = size - 1, 1.0
    while step > 1:
        half = step // 2
        for i in range(half, size, step):
            ys[i] = (ys[i - half] + ys[i + half]) / 2 + rng.uniform(-1, 1) * scale
        scale *= rough
        step = half
    xs = np.linspace(0, SW, size)
    return np.interp(np.arange(SW + 1), xs, y0 - ys * amp)


def fill_below(d, ys, tone):
    pts = [(x, ys[x]) for x in range(0, SW + 1, 2)] + [(SW, SH), (0, SH)]
    d.polygon(pts, fill=tone)


def sky_gradient(img, top, bottom, y1=None):
    y1 = SH if y1 is None else y1
    a = np.asarray(img, dtype=np.float32)
    g = np.linspace(top, bottom, y1)[:, None]
    a[:y1, :] = g
    return Image.fromarray(a.astype(np.uint8), "L")


# --------------------------------------------------------------------------
def topo():
    img, d = canvas(255)
    rng = np.random.default_rng(7)
    n = 220
    yy, xx = np.mgrid[0:n, 0:int(n * 0.6)]
    h = np.zeros_like(xx, dtype=float)
    # two summits and a saddle, plus noise
    for cx, cy, a, s in [(0.62, 0.33, 1.0, 0.16), (0.30, 0.62, 0.75, 0.14), (0.75, 0.80, 0.45, 0.12)]:
        h += a * np.exp(-(((xx / (n * 0.6)) - cx) ** 2 + ((yy / n) - cy) ** 2) / (2 * s * s))
    noise = rng.normal(0, 1, h.shape)
    from scipy.ndimage import gaussian_filter  # noqa: E402
    h += gaussian_filter(noise, 9) * 0.9
    h = gaussian_filter(h, 2)
    from skimage import measure
    levels = np.linspace(h.min(), h.max(), 34)[1:-1]
    sx = SW / (h.shape[1] - 1)
    sy = SH / (h.shape[0] - 1)
    for i, lv in enumerate(levels):
        bold = i % 5 == 0
        for c in measure.find_contours(h, lv):
            pts = [(p[1] * sx, p[0] * sy) for p in c]
            if len(pts) > 2:
                d.line(pts, fill=0, width=(5 if bold else 2) * S // 2, joint="curve")
    # summit marker
    iy, ix = np.unravel_index(np.argmax(h), h.shape)
    px, py = ix * sx, iy * sy
    r = 11 * S
    d.polygon([(px, py - r), (px - r, py + r * 0.8), (px + r, py + r * 0.8)], fill=0)
    # legend band
    d.rectangle([0, SH - 112 * S, SW, SH], fill=255)
    d.line([(40 * S, SH - 112 * S), (SW - 40 * S, SH - 112 * S)], fill=0, width=2 * S)
    label(d, "TOPO", "40 ft contour interval · TrailPoint")
    return img


def front_range():
    img, d = canvas(255)
    img = sky_gradient(img, 250, 212, int(SH * 0.62))
    d = ImageDraw.Draw(img)
    rng = random.Random(14)
    # low sun
    cx, cy, r = SW * 0.70, SH * 0.36, 46 * S
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255, outline=0, width=3 * S)
    tones = [196, 160, 118, 70, 0]
    for i, tone in enumerate(tones):
        y0 = SH * (0.40 + i * 0.075)
        ys = ridge(rng, 9, 0.56, y0, (150 - i * 18) * S)
        fill_below(d, ys, tone)
        if tone:  # crisp edge on every layer
            d.line([(x, ys[x]) for x in range(0, SW + 1, 3)], fill=max(0, tone - 90), width=2 * S)
    # birds
    for bx, by, s in [(0.22, 0.20, 1.0), (0.30, 0.17, 0.8), (0.27, 0.24, 0.7)]:
        x, y, k = SW * bx, SH * by, 14 * S * s
        d.line([(x - k, y), (x - k / 3, y - k / 2.5), (x, y)], fill=0, width=3 * S)
        d.line([(x, y), (x + k / 3, y - k / 2.5), (x + k, y)], fill=0, width=3 * S)
    label(d, "FRONT RANGE", "Colorado", fill=255)
    return img


def flatirons():
    img, d = canvas(255)
    img = sky_gradient(img, 255, 226, int(SH * 0.66))
    d = ImageDraw.Draw(img)
    base = SH * 0.70
    # Wide slabs leaning back to the west (left): long gentle east face on the
    # right, short steep back on the left. (x_left, x_peak, x_right, peak_y)
    slabs = [(-0.12, 0.10, 0.40, 0.38), (0.22, 0.42, 0.74, 0.30), (0.58, 0.76, 1.08, 0.40)]
    for xl, xp, xr, py in slabs:
        a, b, c = (SW * xl, base), (SW * xp, SH * py), (SW * xr, base)
        mask = Image.new("L", (SW, SH), 0)
        ImageDraw.Draw(mask).polygon([a, b, c], fill=255)
        tex = Image.new("L", (SW, SH), 170)
        td = ImageDraw.Draw(tex)
        # strata run parallel to the long east face (b -> c)
        dx, dy = c[0] - b[0], c[1] - b[1]
        L = math.hypot(dx, dy)
        nx, ny = -dy / L, dx / L
        for k in range(-80, 80):
            off = k * 11 * S
            p0 = (b[0] + nx * off - dx, b[1] + ny * off - dy)
            p1 = (b[0] + nx * off + dx * 2, b[1] + ny * off + dy * 2)
            td.line([p0, p1], fill=70 if k % 3 == 0 else 125, width=(3 if k % 3 == 0 else 2) * S)
        # steep back face in shadow
        td.polygon([a, b, (b[0] + (a[0] - b[0]) * 0.1 + 30 * S, base)], fill=35)
        img.paste(tex, (0, 0), mask)
        d = ImageDraw.Draw(img)
        d.line([a, b, c], fill=0, width=4 * S, joint="curve")
    # dark foothill band with a fringe of small pines along its top
    rr = random.Random(8)
    ys = ridge(rr, 9, 0.5, base + 6 * S, 14 * S)
    fill_below(d, ys, 0)
    for i in range(70):
        x = rr.uniform(-10, SW + 10)
        h = rr.uniform(26, 58) * S
        y = ys[int(min(max(x, 0), SW))] + 6 * S
        w = h * 0.32
        d.polygon([(x, y - h), (x - w, y), (x + w, y)], fill=0)
    d.rectangle([0, SH * 0.80, SW, SH], fill=255)
    d.line([(40 * S, SH * 0.80), (SW - 40 * S, SH * 0.80)], fill=0, width=2 * S)
    label(d, "FLATIRONS", "Boulder, Colorado")
    return img


def night_sky():
    img, d = canvas(14)
    rng = np.random.default_rng(21)
    a = np.asarray(img, dtype=np.float32)
    # Milky Way: a soft diagonal band of mottled light
    yy, xx = np.mgrid[0:SH, 0:SW]
    dist = np.abs((xx - SW * 0.15) * 0.8 - (yy - SH * 0.05) * 0.6) / (SW * 0.22)
    from scipy.ndimage import gaussian_filter
    mott = gaussian_filter(rng.normal(0, 1, (SH // 8, SW // 8)), 3)
    mott = np.kron(mott, np.ones((8, 8)))[:SH, :SW]
    a += np.clip(1 - dist, 0, 1) ** 1.6 * (70 + mott * 60)
    img = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "L")
    d = ImageDraw.Draw(img)
    for _ in range(900):
        x, y = rng.uniform(0, SW), rng.uniform(0, SH * 0.72)
        r = rng.choice([1, 1, 1, 2, 2, 3]) * S * 0.6
        d.ellipse([x - r, y - r, x + r, y + r], fill=255)
    for _ in range(14):  # bright stars with glints
        x, y = rng.uniform(0, SW), rng.uniform(0, SH * 0.6)
        k = 9 * S
        d.line([(x - k, y), (x + k, y)], fill=255, width=2 * S)
        d.line([(x, y - k), (x, y + k)], fill=255, width=2 * S)
    rr = random.Random(5)
    ys = ridge(rr, 9, 0.55, SH * 0.78, 90 * S)
    fill_below(d, ys, 0)
    # glowing tent
    tx, ty, tw, th = SW * 0.5, SH * 0.80, 120 * S, 96 * S
    tent = [(tx - tw, ty + th * 0.35), (tx, ty - th * 0.65), (tx + tw, ty + th * 0.35)]
    d.polygon(tent, fill=150, outline=255)
    d.line(tent + [tent[0]], fill=255, width=4 * S)
    d.polygon([(tx - 26 * S, ty + th * 0.35), (tx, ty - th * 0.05), (tx + 26 * S, ty + th * 0.35)], fill=235)
    d.line([(tx, ty - th * 0.65), (tx, ty - th * 0.85)], fill=255, width=3 * S)
    label(d, "BACKCOUNTRY", "Leave no trace", fill=255)
    return img


def skin_track():
    img, d = canvas(255)
    img = sky_gradient(img, 205, 248, int(SH * 0.5))
    d = ImageDraw.Draw(img)
    peak = (SW * 0.56, SH * 0.16)
    left, right = (-SW * 0.1, SH * 0.86), (SW * 1.1, SH * 0.80)
    d.polygon([left, peak, right, (SW * 1.1, SH), (-SW * 0.1, SH)], fill=255)
    # shaded right face, with a broken ridge between light and shade
    rr = random.Random(9)
    spine = [peak]
    x, y = peak
    while y < SH * 0.84:
        y += rr.uniform(30, 55) * S
        x += rr.uniform(-6, 30) * S
        spine.append((x, y))
    d.polygon(spine + [right, peak], fill=150)
    d.line([left, peak, right], fill=0, width=4 * S, joint="curve")
    d.line(spine, fill=0, width=3 * S, joint="curve")
    # skin track: dotted switchbacks up the sunny face
    pts, xl, xr = [], SW * 0.10, SW * 0.44
    y = SH * 0.82
    flip = False
    while y > SH * 0.30:
        span = (y - peak[1]) / (SH * 0.82 - peak[1])
        a = peak[0] - (peak[0] - xl) * span * 0.95
        b = peak[0] - (peak[0] - xr) * span * 0.55
        pts.append((b if flip else a, y))
        flip = not flip
        y -= 52 * S
    pts.append((peak[0] - 18 * S, SH * 0.24))
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        L = math.hypot(x1 - x0, y1 - y0)
        n = int(L / (13 * S))
        for k in range(n):
            t = k / n
            cx, cy = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
            r = 3 * S
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=0)
    # ski line: S-turns down the shaded face
    cx, cy = peak[0] + 18 * S, SH * 0.25
    line = []
    for i in range(240):
        t = i / 240
        line.append((cx + math.sin(t * 7 * math.pi) * 26 * S + t * 150 * S, cy + t * SH * 0.55))
    d.line(line, fill=255, width=6 * S, joint="curve")
    d.line(line, fill=0, width=2 * S, joint="curve")
    label(d, "SKIN TRACK", "Up the sunny side, down the shade")
    return img


def golden_hour():
    img, d = canvas(255)
    cx, cy = SW / 2, SH * 0.60
    # rays
    for i in range(36):
        if i % 2:
            continue
        a0, a1 = math.radians(180 + i * 5), math.radians(180 + (i + 1) * 5)
        R = SW * 1.3
        d.polygon([(cx, cy), (cx + R * math.cos(a0), cy + R * math.sin(a0)), (cx + R * math.cos(a1), cy + R * math.sin(a1))], fill=200)
    r = 120 * S
    d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=255, outline=0, width=4 * S)
    # retro sun stripes
    for k in range(7):
        y = cy - r * 0.15 + k * 18 * S
        d.rectangle([cx - r, y, cx + r, y + (3 + k * 1.6) * S], fill=0)
    d.rectangle([0, cy, SW, SH], fill=255)
    rr = random.Random(2)
    ys = ridge(rr, 9, 0.5, cy + 30 * S, 80 * S)
    fill_below(d, ys, 0)
    # horizon reflections on a lake
    d.rectangle([0, SH * 0.74, SW, SH * 0.86], fill=0)
    for k in range(9):
        y = SH * 0.745 + k * 11 * S
        w = (r * 1.1) * (1 - k / 11)
        d.rectangle([cx - w, y, cx + w, y + 3 * S], fill=255)
    label(d, "GOLDEN HOUR", "The best light is the last light")
    return img


def on_belay():
    img, d = canvas(255)
    # rope: a thick lazy S from top to bottom, with twist strokes
    path = []
    for i in range(400):
        t = i / 399
        path.append((SW * (0.5 + 0.30 * math.sin(t * math.pi * 2.2 + 0.3)), -40 * S + t * (SH + 80 * S)))
    d.line(path, fill=0, width=42 * S, joint="curve")
    # the lay: short white strands slanting across the rope, like a kernmantle sheath
    for i in range(3, len(path) - 3, 3):
        (x0, y0), (x1, y1) = path[i - 3], path[i + 3]
        dx, dy = x1 - x0, y1 - y0
        L = math.hypot(dx, dy) or 1
        ux, uy, nx, ny = dx / L, dy / L, -dy / L, dx / L
        cx, cy = path[i]
        k, t = 16 * S, 9 * S
        d.line([(cx - nx * k - ux * t, cy - ny * k - uy * t), (cx + nx * k + ux * t, cy + ny * k + uy * t)], fill=255, width=4 * S)
    # carabiner (D shape) clipped over the rope near the middle
    cx, cy = SW * 0.48, SH * 0.45
    w, h = 130 * S, 230 * S
    shape = []
    for i in range(181):  # rounded D: semicircle top and bottom, straight spine
        a = math.radians(180 + i)
        shape.append((cx + w * 0.5 * math.cos(a) * 0.9, cy - h * 0.32 + w * 0.5 * math.sin(a)))
    for i in range(181):
        a = math.radians(i)
        shape.append((cx + w * 0.5 * math.cos(a), cy + h * 0.30 + w * 0.6 * math.sin(a)))
    shape.append(shape[0])
    d.line(shape, fill=0, width=26 * S, joint="curve")
    d.line(shape, fill=200, width=16 * S, joint="curve")
    # gate (straight bar on the right), screwgate sleeve
    gx = cx + w * 0.5
    d.line([(gx, cy - h * 0.30), (gx, cy + h * 0.28)], fill=255, width=30 * S)
    d.line([(gx, cy - h * 0.28), (gx, cy + h * 0.26)], fill=0, width=12 * S)
    d.rounded_rectangle([gx - 14 * S, cy - h * 0.06, gx + 14 * S, cy + h * 0.16], radius=6 * S, fill=0)
    for k in range(5):
        y = cy - h * 0.04 + k * 9 * S
        d.line([(gx - 12 * S, y), (gx + 12 * S, y)], fill=255, width=2 * S)
    d.rectangle([0, SH - 112 * S, SW, SH], fill=255)
    d.line([(40 * S, SH - 112 * S), (SW - 40 * S, SH - 112 * S)], fill=0, width=2 * S)
    label(d, "ON BELAY", "Climb on")
    return img


def timberline():
    img, d = canvas(255)
    img = sky_gradient(img, 248, 225, int(SH * 0.45))
    d = ImageDraw.Draw(img)
    rng = random.Random(11)
    rows = [(0.42, 205, 0.55), (0.52, 165, 0.75), (0.63, 115, 1.0), (0.76, 60, 1.35), (0.92, 0, 1.9)]
    for y0, tone, sc in rows:
        y = SH * y0
        d.rectangle([0, y, SW, SH], fill=tone)
        x = -30 * S
        while x < SW + 30 * S:
            h = rng.uniform(70, 130) * S * sc
            w = h * rng.uniform(0.22, 0.3)
            # layered pine: three stacked triangles
            for k in range(3):
                top = y - h + k * h * 0.28
                ww = w * (0.55 + k * 0.25)
                d.polygon([(x, top), (x - ww, top + h * 0.45), (x + ww, top + h * 0.45)], fill=tone)
            d.rectangle([x - w * 0.08, y - h * 0.15, x + w * 0.08, y + 4 * S], fill=tone)
            x += rng.uniform(0.6, 1.4) * w * 1.3
        # mist above the next row
        mist = Image.new("L", (SW, SH), 0)
        ImageDraw.Draw(mist).rectangle([0, y + 20 * S, SW, y + 70 * S * sc], fill=90)
        mist = mist.filter(ImageFilter.GaussianBlur(30 * S))
        img = Image.composite(Image.new("L", (SW, SH), 255), img, mist)
        d = ImageDraw.Draw(img)
    d.rectangle([0, SH - 112 * S, SW, SH], fill=0)
    label(d, "TIMBERLINE", "11,500 ft and up", fill=255)
    return img


PIECES = [
    ("Topo", topo), ("Front Range", front_range), ("Flatirons", flatirons), ("Night Sky", night_sky),
    ("Skin Track", skin_track), ("Golden Hour", golden_hour), ("On Belay", on_belay), ("Timberline", timberline),
]


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "wallpapers")
    out.mkdir(parents=True, exist_ok=True)
    made = []
    for name, fn in PIECES:
        bw = finish(fn())
        path = out / f"{name}.bmp"
        bw.save(path, "BMP")
        size = path.stat().st_size
        assert size == 48062, f"{path} is {size} bytes, expected 48062"
        made.append((name, bw))
        print(f"wrote {path} ({size} bytes)")
    if "--preview" in sys.argv:
        sheet_path = sys.argv[sys.argv.index("--preview") + 1]
        cols, gap = 4, 16
        rows = (len(made) + cols - 1) // cols
        sheet = Image.new("L", (cols * W + (cols + 1) * gap, rows * (H + 34) + (rows + 1) * gap), 60)
        sd = ImageDraw.Draw(sheet)
        f = ImageFont.truetype(str(FONT_DIR / "Inter-SemiBold.otf"), 20)
        for i, (name, bw) in enumerate(made):
            x = gap + (i % cols) * (W + gap)
            y = gap + (i // cols) * (H + 34 + gap)
            sheet.paste(bw.convert("L"), (x, y))
            sd.text((x, y + H + 6), name, font=f, fill=235)
        sheet.save(sheet_path)
        print(f"preview {sheet_path}")


if __name__ == "__main__":
    main()
