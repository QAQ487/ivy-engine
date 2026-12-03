#!/usr/bin/env python3
"""Generate the goal net texture (ADR 0012, cloth step 1).

Original procedural content (no third-party assets):

  testbed/rom/texture/cloth/goal_net.png   256 x 256 RGBA, tileable

One tile is 4 x 4 square meshes of white twisted rope with a knot at every crossing.
Alpha is the rope coverage (anti-aliased), so the cloth pixel shader can alpha-clip the
holes. With the Cloth component's default uvTileSize (0.5 m per tile) a mesh is 12.5 cm
and the rope about 1.3 cm thick, close to a real goal net.

Run from the repo root:

    python3 tools/gen_goal_net_texture.py           # write the file
    python3 tools/gen_goal_net_texture.py --check   # fail if the file differs from the generator
"""
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
TEXTURE_PATH = ROOT / "testbed/rom/texture/cloth/goal_net.png"

SIZE = 256
MESHES = 4                    # meshes per tile side
PERIOD = SIZE / MESHES        # 64 px per mesh
ROPE_HALF = 3.4               # px, half the rope width
KNOT_RADIUS = 5.2             # px
TWIST_PERIOD = PERIOD / 4.0   # px per strand twist (integer divisor of the tile)


def png_rgba_bytes(width, height, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9))
            + chunk(b"IEND", b""))


def smoothstep(e0, e1, x):
    t = min(max((x - e0) / (e1 - e0), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def distance_to_line(coord):
    """Distance (px) from a pixel-centre coordinate to the nearest rope centre line."""
    d = (coord % PERIOD)
    return min(d, PERIOD - d)


def rope(dist, along):
    """Coverage and shade of one rope at `dist` px from its centre line."""
    coverage = 1.0 - smoothstep(ROPE_HALF - 0.75, ROPE_HALF + 0.75, dist)
    # Round cross-section: brighter in the middle.
    profile = math.sqrt(max(0.0, 1.0 - (dist / (ROPE_HALF + 0.75)) ** 2))
    # Twisted strands: diagonal stripes along the rope.
    twist = 0.5 + 0.5 * math.cos(2.0 * math.pi * (along / TWIST_PERIOD + dist / (2.0 * ROPE_HALF)))
    shade = 0.62 + 0.28 * profile + 0.10 * twist
    return coverage, shade


def texel(x, y):
    cx, cy = x + 0.5, y + 0.5
    dv = distance_to_line(cx)  # vertical rope (runs along y)
    dh = distance_to_line(cy)  # horizontal rope (runs along x)
    cov_v, shade_v = rope(dv, cy)
    cov_h, shade_h = rope(dh, cx)

    # Knot at the crossing: a slightly raised disc.
    knot_dist = math.hypot(dv, dh)
    cov_k = 1.0 - smoothstep(KNOT_RADIUS - 0.75, KNOT_RADIUS + 0.75, knot_dist)
    shade_k = 0.70 + 0.30 * math.sqrt(max(0.0, 1.0 - (knot_dist / (KNOT_RADIUS + 0.75)) ** 2))

    # The upper strand alternates at each crossing (over / under weave look).
    ix = round(cx / PERIOD)  # nearest crossing (MESHES is even, so this tiles)
    iy = round(cy / PERIOD)
    vertical_on_top = (ix + iy) % 2 == 0
    layers = [(cov_h, shade_h), (cov_v, shade_v)] if vertical_on_top else [(cov_v, shade_v), (cov_h, shade_h)]
    layers.append((cov_k, shade_k))

    alpha = 0.0
    shade = 0.0
    for cov, sh in layers:  # "over" compositing, bottom to top
        shade = sh * cov + shade * (1.0 - cov)
        alpha = cov + alpha * (1.0 - cov)
    if alpha > 0.0:
        shade /= alpha  # un-premultiply
    shade = min(max(shade, 0.0), 1.0)
    # Off-white nylon.
    r = round(255 * shade)
    g = round(255 * shade * 0.99)
    b = round(255 * shade * 0.96)
    a = round(255 * alpha)
    if a == 0:
        r = g = b = 255  # keep colour bleed white when mips average the holes
    return r, g, b, a


def build_png():
    rows = []
    for y in range(SIZE):
        row = []
        for x in range(SIZE):
            row.extend(texel(x, y))
        rows.append(row)
    return png_rgba_bytes(SIZE, SIZE, rows)


def main():
    data = build_png()
    if "--check" in sys.argv[1:]:
        if not TEXTURE_PATH.exists() or TEXTURE_PATH.read_bytes() != data:
            print(f"FAIL: {TEXTURE_PATH.relative_to(ROOT)} differs from tools/gen_goal_net_texture.py "
                  "(run it without --check)", file=sys.stderr)
            return 1
        print("goal net texture up to date")
        return 0
    TEXTURE_PATH.parent.mkdir(parents=True, exist_ok=True)
    TEXTURE_PATH.write_bytes(data)
    print(f"wrote {TEXTURE_PATH.relative_to(ROOT)} ({len(data)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
