#!/usr/bin/env python3
"""Generate the FOOTBALL FEVER title-screen UI textures (TV-broadcast sports style).

Original procedural artwork (no third-party assets or fonts), used by
testbed/rom/scene/scene_football_title.json. Every file is an RGBA PNG whose
width and height are multiples of 4 (packages cook them to BC7):

  testbed/rom/texture/title/logo_football_fever.png  1024 x 416  logo: metallic
                                                       "FOOTBALL", gold rule, "FEVER" on a
                                                       slanted red-orange band
  testbed/rom/texture/title/button_plate.png           512 x 96   lower-third button plate;
                                                       grey body + white accent / highlight,
                                                       meant to be tinted by the button colour
  testbed/rom/texture/title/select_chevron.png          64 x 96   selection chevron (white, tinted)
  testbed/rom/texture/title/press_start_band.png      1024 x 64   slanted band, alpha fading
                                                       towards both ends (white, tinted)
  testbed/rom/texture/title/live_bug.png               192 x 64   red "LIVE" corner bug

The lettering is a chunky block face drawn from polygons on a 10-unit grid, sheared
for italics. Shapes are rasterised with 4 x 4 supersampling (one Python int of bits
per sample row), outlines are a disc dilation of those bits, and the layers are
composited with straight-alpha "over". Pure Python: no Pillow / numpy needed.

Run from the repo root:

    python3 tools/gen_title_ui.py           # write the files
    python3 tools/gen_title_ui.py --check   # fail if the files differ from the generator
"""
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "testbed/rom/texture/title"

SS = 4            # supersamples per pixel side
SLANT = 0.2       # italic shear (x per unit of height)

NAVY = (14, 24, 52)
GOLD = (255, 196, 40)


# --------------------------------------------------------------------------- PNG

def png_rgba_bytes(width, height, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9))
            + chunk(b"IEND", b""))


# --------------------------------------------------------------------------- masks

LO_COUNT = bytes(bin(b & 0x0F).count("1") for b in range(256))
HI_COUNT = bytes(bin(b >> 4).count("1") for b in range(256))


class Mask:
    """Coverage bitmap at SS x SS samples per pixel; one int of bits per sample row."""

    def __init__(self, width, height):
        assert width % 2 == 0
        self.w, self.h = width, height
        self.sw, self.sh = width * SS, height * SS
        self.full = (1 << self.sw) - 1
        self.rows = [0] * self.sh

    def _spans(self, poly, sy):
        """Bits of the samples inside one polygon on sample row sy (even-odd)."""
        y = (sy + 0.5) / SS
        xs = []
        n = len(poly)
        for i in range(n):
            x0, y0 = poly[i]
            x1, y1 = poly[(i + 1) % n]
            if (y0 <= y < y1) or (y1 <= y < y0):
                xs.append(x0 + (y - y0) * (x1 - x0) / (y1 - y0))
        xs.sort()
        bits = 0
        for a, b in zip(xs[0::2], xs[1::2]):
            c0 = max(0, math.ceil(a * SS - 0.5))
            c1 = min(self.sw, math.ceil(b * SS - 0.5))
            if c1 > c0:
                bits |= ((1 << (c1 - c0)) - 1) << c0
        return bits

    def add_shape(self, polys):
        """OR in one shape; its polygons combine even-odd, so inner ones cut holes."""
        ys = [p[1] for poly in polys for p in poly]
        r0 = max(0, int(min(ys) * SS) - 1)
        r1 = min(self.sh, int(max(ys) * SS) + 2)
        for sy in range(r0, r1):
            bits = 0
            for poly in polys:
                bits ^= self._spans(poly, sy)
            self.rows[sy] |= bits
        return self

    def copy(self):
        m = Mask(self.w, self.h)
        m.rows = list(self.rows)
        return m

    def dilated(self, radius_px):
        """Disc dilation by radius_px pixels."""
        d = max(1, int(round(radius_px * SS)))
        reach = [int(math.floor(math.sqrt(d * d - dy * dy))) for dy in range(d + 1)]
        # horizontal dilations of every row by 0..d samples
        hd = []
        for row in self.rows:
            cur = row
            steps = [cur]
            for _ in range(d):
                cur = (cur | (cur << 1) | (cur >> 1)) & self.full
                steps.append(cur)
            hd.append(steps)
        out = Mask(self.w, self.h)
        for sy in range(self.sh):
            acc = 0
            for dy in range(-d, d + 1):
                y = sy + dy
                if 0 <= y < self.sh and self.rows[y]:
                    acc |= hd[y][reach[abs(dy)]]
            out.rows[sy] = acc
        return out

    def shifted(self, dx_px, dy_px):
        dx, dy = int(round(dx_px * SS)), int(round(dy_px * SS))
        out = Mask(self.w, self.h)
        for sy in range(self.sh):
            y = sy - dy
            if 0 <= y < self.sh:
                row = self.rows[y]
                out.rows[sy] = ((row << dx) if dx >= 0 else (row >> -dx)) & self.full
        return out

    def coverage(self):
        """Per pixel coverage 0..16 (SS = 4), row-major list of lists."""
        assert SS == 4
        nbytes = self.sw // 8
        out = []
        for y in range(self.h):
            evens = [0] * (self.w // 2)
            odds = [0] * (self.w // 2)
            for k in range(SS):
                row = self.rows[y * SS + k]
                if not row:
                    continue
                bs = row.to_bytes(nbytes, "little")
                lo = bs.translate(LO_COUNT)
                hi = bs.translate(HI_COUNT)
                evens = [a + b for a, b in zip(evens, lo)]
                odds = [a + b for a, b in zip(odds, hi)]
            line = [0] * self.w
            line[0::2] = evens
            line[1::2] = odds
            out.append(line)
        return out


# --------------------------------------------------------------------------- lettering

# Glyphs on a grid 10 units high (y down). Each glyph: (advance width, [polygons]);
# polygons after the first cut holes (even-odd).
GLYPHS = {
    "F": (8, [[(0, 0), (8, 0), (8, 2.6), (3, 2.6), (3, 4), (7, 4), (7, 6.4), (3, 6.4), (3, 10), (0, 10)]]),
    "O": (9, [[(1.4, 0), (7.6, 0), (9, 1.4), (9, 8.6), (7.6, 10), (1.4, 10), (0, 8.6), (0, 1.4)],
              [(3, 2.8), (6, 2.8), (6, 7.2), (3, 7.2)]]),
    "T": (8, [[(0, 0), (8, 0), (8, 2.6), (5.5, 2.6), (5.5, 10), (2.5, 10), (2.5, 2.6), (0, 2.6)]]),
    "B": (9, [[(0, 0), (7.6, 0), (8.8, 1.2), (8.8, 4.2), (8.1, 5), (9, 5.8), (9, 8.8), (7.8, 10), (0, 10)],
              [(3, 2.5), (5.9, 2.5), (5.9, 3.9), (3, 3.9)],
              [(3, 6.1), (6.1, 6.1), (6.1, 7.5), (3, 7.5)]]),
    "A": (9, [[(0, 10), (0, 1.8), (1.8, 0), (7.2, 0), (9, 1.8), (9, 10), (6, 10), (6, 7), (3, 7), (3, 10)],
              [(3, 2.6), (6, 2.6), (6, 4.6), (3, 4.6)]]),
    "L": (8, [[(0, 0), (3, 0), (3, 7.4), (8, 7.4), (8, 10), (0, 10)]]),
    "E": (8, [[(0, 0), (8, 0), (8, 2.5), (3, 2.5), (3, 3.9), (7, 3.9), (7, 6.1), (3, 6.1), (3, 7.5),
               (8, 7.5), (8, 10), (0, 10)]]),
    "V": (9, [[(0, 0), (3, 0), (4.5, 6.2), (6, 0), (9, 0), (6.3, 10), (2.7, 10)]]),
    "R": (9, [[(0, 0), (7.6, 0), (8.8, 1.2), (8.8, 4.9), (7.7, 6), (9, 10), (5.9, 10), (4.9, 6.4),
               (3, 6.4), (3, 10), (0, 10)],
              [(3, 2.5), (5.8, 2.5), (5.8, 3.9), (3, 3.9)]]),
    "I": (3, [[(0, 0), (3, 0), (3, 10), (0, 10)]]),
}
TRACKING = 1.2


def text_units(text):
    return sum(GLYPHS[c][0] for c in text) + TRACKING * (len(text) - 1) + SLANT * 10


def add_text(mask, text, ox, oy, scale):
    """Draw italic text with its unsheared box top-left at (ox, oy) pixels."""
    pen = 0.0
    for c in text:
        adv, polys = GLYPHS[c]
        shape = [[(ox + (pen + gx + SLANT * (10 - gy)) * scale, oy + gy * scale) for gx, gy in poly]
                 for poly in polys]
        mask.add_shape(shape)
        pen += adv + TRACKING
    return mask


def slanted_rect(x0, y0, x1, y1):
    """Parallelogram with the italic shear: the top edge is shifted right."""
    s = SLANT * (y1 - y0)
    return [(x0 + s, y0), (x1 + s, y0), (x1, y1), (x0, y1)]


def circle(cx, cy, r, n=32):
    return [(cx + r * math.cos(2 * math.pi * i / n), cy + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


# --------------------------------------------------------------------------- compositing

def lerp3(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


def clamp01(t):
    return 0.0 if t < 0.0 else (1.0 if t > 1.0 else t)


def smoothstep(e0, e1, x):
    t = clamp01((x - e0) / (e1 - e0))
    return t * t * (3.0 - 2.0 * t)


def solid(rgb, alpha=1.0):
    return lambda x, y: (rgb, alpha)


def compose(width, height, layers):
    """layers: list of (Mask, colour fn (x, y) -> ((r, g, b) 0..255, alpha 0..1)), back to front."""
    covs = [(m.coverage(), fn) for m, fn in layers]
    rows = []
    inv = 1.0 / (SS * SS)
    for y in range(height):
        row = bytearray(width * 4)
        lines = [(cov[y], fn) for cov, fn in covs]
        for x in range(width):
            r = g = b = a = 0.0  # premultiplied
            for line, fn in lines:
                c = line[x]
                if not c:
                    continue
                rgb, alpha = fn(x + 0.5, y + 0.5)
                sa = alpha * c * inv
                if sa <= 0.0:
                    continue
                k = 1.0 - sa
                r = rgb[0] * sa + r * k
                g = rgb[1] * sa + g * k
                b = rgb[2] * sa + b * k
                a = sa + a * k
            if a > 0.0:
                i = x * 4
                row[i] = min(255, int(round(r / a)))
                row[i + 1] = min(255, int(round(g / a)))
                row[i + 2] = min(255, int(round(b / a)))
                row[i + 3] = min(255, int(round(a * 255.0)))
        rows.append(row)
    return png_rgba_bytes(width, height, rows)


# --------------------------------------------------------------------------- assets

def logo():
    W, H = 1024, 416
    # Line 1: FOOTBALL, metallic silver
    s1 = 12.0
    top1 = 26.0
    ox1 = (W - text_units("FOOTBALL") * s1) / 2.0
    football = add_text(Mask(W, H), "FOOTBALL", ox1, top1, s1)
    football_out = football.dilated(0.42 * s1)
    football_shadow = football_out.shifted(7, 7)

    def silver(x, y):
        t = (y - top1) / (10 * s1)
        if t < 0.52:
            return lerp3((255, 255, 255), (208, 220, 238), clamp01(t / 0.52)), 1.0
        return lerp3((140, 160, 192), (238, 244, 252), clamp01((t - 0.52) / 0.48)), 1.0

    # Gold rule under it
    rule = Mask(W, H).add_shape([slanted_rect(52, 160, 1000, 170)])

    # Band, with three slanted "///" bars fading out to its left
    band_top, band_bot = 186.0, 390.0
    band_x0, band_x1 = 100.0, 958.0
    band = Mask(W, H).add_shape([slanted_rect(band_x0, band_top, band_x1, band_bot)])
    bars = []
    for i, alpha in enumerate((0.95, 0.65, 0.35)):
        x1 = band_x0 - 10 - i * 28
        bars.append((Mask(W, H).add_shape([slanted_rect(x1 - 18, band_top, x1, band_bot)]), alpha))
    band_out = band.dilated(4)
    band_shadow = band_out.shifted(8, 8)
    highlight = Mask(W, H).add_shape(
        [slanted_rect(band_x0 + SLANT * 8, band_top, band_x1 + SLANT * 8, band_top + 8)])

    def band_fill(x, y):
        t = clamp01((x - 20) / 980.0)
        base = lerp3((196, 16, 40), (255, 112, 18), t)
        # slightly darker towards the bottom for depth
        return lerp3(base, (base[0] * 0.78, base[1] * 0.7, base[2] * 0.7), clamp01((y - band_top) / (band_bot - band_top))), 1.0

    # Line 2: FEVER, gold, centred on the band
    s2 = 15.0
    fever_w = text_units("FEVER") * s2
    band_mid_x = (band_x0 + band_x1) / 2.0 + SLANT * (band_bot - band_top) / 2.0
    top2 = (band_top + band_bot) / 2.0 - 5 * s2
    ox2 = band_mid_x - fever_w / 2.0
    fever = add_text(Mask(W, H), "FEVER", ox2, top2, s2)
    fever_out = fever.dilated(0.42 * s2)
    fever_shadow = fever_out.shifted(6, 6)

    def gold(x, y):
        t = (y - top2) / (10 * s2)
        if t < 0.55:
            return lerp3((255, 255, 250), (255, 232, 150), clamp01(t / 0.55)), 1.0
        return lerp3((255, 186, 40), (255, 238, 170), clamp01((t - 0.55) / 0.45)), 1.0

    bar_layers = [(m, solid((222, 40, 40), a)) for m, a in bars]
    return compose(W, H, bar_layers + [
        (band_shadow, solid((0, 0, 0), 0.45)),
        (band_out, solid(NAVY)),
        (band, band_fill),
        (highlight, solid((255, 206, 120), 0.85)),
        (football_shadow, solid((0, 0, 0), 0.5)),
        (football_out, solid(NAVY)),
        (football, silver),
        (rule, solid(GOLD)),
        (fever_shadow, solid((70, 0, 10), 0.5)),
        (fever_out, solid(NAVY)),
        (fever, gold),
    ])


def button_plate():
    W, H = 512, 96
    body = Mask(W, H).add_shape([slanted_rect(8, 6, 492, 90)])
    accent = Mask(W, H).add_shape([slanted_rect(8, 6, 34, 90)])
    top_line = Mask(W, H).add_shape([slanted_rect(8 + SLANT * 81, 6, 492 + SLANT * 81, 9)])

    def body_fill(x, y):
        t = clamp01((y - 6) / 84.0)
        v = 200 - 52 * t
        return (v, v, v), 0.94

    return compose(W, H, [
        (body, body_fill),
        (accent, solid((255, 255, 255))),
        (top_line, solid((255, 255, 255), 0.9)),
    ])


def select_chevron():
    W, H = 64, 96
    chevron = Mask(W, H).add_shape([[(6, 6), (30, 6), (58, 48), (30, 90), (6, 90), (34, 48)]])
    return compose(W, H, [(chevron, solid((255, 255, 255)))])


def press_start_band():
    W, H = 1024, 64
    band = Mask(W, H).add_shape([slanted_rect(4, 4, 1008, 60)])

    def fade(x, y):
        return (255, 255, 255), smoothstep(0.0, 240.0, x) * smoothstep(float(W), W - 240.0, x)

    return compose(W, H, [(band, fade)])


def live_bug():
    W, H = 192, 64
    plate = Mask(W, H).add_shape([slanted_rect(4, 4, 180, 60)])
    dot = Mask(W, H).add_shape([circle(36, 32, 8)])
    s = 3.4
    text = add_text(Mask(W, H), "LIVE", 56, 32 - 5 * s, s)

    def red(x, y):
        return lerp3((236, 30, 48), (180, 8, 28), clamp01((y - 4) / 56.0)), 1.0

    return compose(W, H, [
        (plate, red),
        (dot, solid((255, 255, 255))),
        (text, solid((255, 255, 255))),
    ])


ASSETS = {
    "logo_football_fever.png": logo,
    "button_plate.png": button_plate,
    "select_chevron.png": select_chevron,
    "press_start_band.png": press_start_band,
    "live_bug.png": live_bug,
}


def main(argv):
    check = "--check" in argv
    failed = False
    for name, build in ASSETS.items():
        path = OUT_DIR / name
        data = build()
        if check:
            if not path.is_file() or path.read_bytes() != data:
                print(f"STALE: {path.relative_to(ROOT)} (run python3 tools/gen_title_ui.py)")
                failed = True
            else:
                print(f"ok: {path.relative_to(ROOT)}")
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            print(f"wrote {path.relative_to(ROOT)} ({len(data)} bytes)")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
