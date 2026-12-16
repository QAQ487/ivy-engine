#!/usr/bin/env python3
"""Paint the textures of the cherry blossom showcase scene (needs Pillow and numpy).

Writes the falling petal sprite and grass textures into testbed/rom/model/sakura/ and the
terrain layers into testbed/rom/texture/terrain/sakura_*.jpg.

    python tools/gen_sakura_textures.py <poly-haven-downloads-dir>

The downloads directory holds <asset>/diff.jpg for asphalt_02 and
leafy_grass (CC0, https://polyhaven.com).
"""
import math
import random
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
ROM = ROOT / "testbed/rom"
MODEL = ROM / "model/sakura"
TERRAIN = ROM / "texture/terrain"


def mix(a, b, t):
    return tuple(int(round(p + (q - p) * t)) for p, q in zip(a, b))


def petal_shape(length, width):
    """Outline of one sakura petal pointing along +x from the flower centre, notched tip."""
    pts = []
    for side in (1, -1):
        half = []
        for i in range(0, 13):
            t = i / 12.0
            w = width * math.sin(math.pi * min(t * 0.82, 1.0)) ** 0.8
            half.append((length * t, side * w))
        pts += half if side == 1 else [(length * 0.86, 0.0)] + half[::-1]
    return pts


def bleed(img, colour):
    """Give clear texels a petal colour so mipmaps do not darken the cut-out edges."""
    a = np.asarray(img).copy()
    a[a[..., 3] == 0, :3] = colour
    return Image.fromarray(a, "RGBA")


def petal_sprite():
    s = 256
    img = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    draw = ImageDraw.Draw(img)
    for step in range(10):
        f = step / 9.0
        poly = [(30 + x * (1 - 0.6 * f), s / 2 + y * (1 - 0.75 * f)) for x, y in petal_shape(196, 82)]
        draw.polygon(poly, fill=mix((255, 232, 242), (238, 160, 192), max(0.0, f - 0.3) * 1.4) + (255,))
    img = img.resize((64, 64), Image.LANCZOS)
    bleed(img, (250, 220, 234)).save(MODEL / "petal.png")


def tiled_stamp(img, tile, x, y):
    """Paste with wrap-around so the texture still tiles."""
    w, h = img.size
    for dx in (-w, 0, w):
        for dy in (-h, 0, h):
            px, py = int(x + dx), int(y + dy)
            if -tile.width < px < w and -tile.height < py < h:
                img.alpha_composite(tile, (max(px, 0), max(py, 0)),
                                    (max(-px, 0), max(-py, 0)))


def scatter_petals(img, count, seed, size):
    rng = random.Random(seed)
    tiles = []
    for _ in range(48):
        k = rng.uniform(*size)
        tile = Image.new("RGBA", (int(k * 3), int(k * 3)), (0, 0, 0, 0))
        colour = mix((248, 224, 234), (222, 166, 194), rng.random())
        ImageDraw.Draw(tile).polygon(
            [(k * 0.5 + x, k * 1.5 + y) for x, y in petal_shape(k * 2, k * 0.75)],
            fill=colour + (rng.randint(190, 245),))
        tiles.append(tile.rotate(rng.uniform(0, 360), Image.BICUBIC))
    for _ in range(count):
        tiled_stamp(img, rng.choice(tiles), rng.uniform(0, img.width), rng.uniform(0, img.height))


def levels(img, mean, contrast, floor=-255.0):
    """Recolour to a mean RGB, keeping the photo's luminance detail."""
    a = np.asarray(img.convert("RGB")).astype(np.float32)
    lum = a @ np.array([0.299, 0.587, 0.114], np.float32)
    detail = np.maximum(lum - lum.mean(), floor) * contrast  # floor hides cracks
    out = np.asarray(mean, np.float32) + detail[..., None]
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), "RGB")


def ground(downloads):
    asphalt = Image.open(downloads / "asphalt_02/diff.jpg").resize((1024, 1024), Image.LANCZOS)
    road = levels(asphalt, (170, 142, 134), 0.55, -14.0).convert("RGBA")
    scatter_petals(road, 2600, 5, (2.5, 5.0))
    road.convert("RGB").save(TERRAIN / "sakura_road.jpg", quality=90)

    drift = levels(asphalt, (178, 150, 144), 0.5, -14.0).convert("RGBA")
    scatter_petals(drift, 17000, 9, (3.0, 6.0))
    drift.convert("RGB").save(TERRAIN / "sakura_drift.jpg", quality=90)

    photo = Image.open(downloads / "leafy_grass/diff.jpg").convert("RGB").resize((1024, 1024), Image.LANCZOS)
    a = np.asarray(photo).astype(np.float32)
    lum = a @ np.array([0.299, 0.587, 0.114], np.float32)
    k = (lum / lum.mean())[..., None]
    grass = Image.fromarray((np.array([128, 158, 66], np.float32) * (0.25 + 0.75 * k)).clip(0, 255).astype(np.uint8))
    grass = grass.convert("RGBA")
    meadow = grass.copy()
    scatter_petals(grass, 500, 13, (2.0, 4.0))
    grass.convert("RGB").save(TERRAIN / "sakura_grass.jpg", quality=90)
    scatter_petals(meadow, 3600, 21, (2.5, 4.5))
    meadow.convert("RGB").save(TERRAIN / "sakura_meadow.jpg", quality=90)


def grass_tufts():
    """Spring-green version of the komorebi grass blades."""
    src = Image.open(ROM / "model/komorebi/grass_medium_01_main.png").convert("RGBA")
    a = np.asarray(src).astype(np.float32)
    lum = a[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32)
    k = lum / lum[a[..., 3] > 128].mean()
    a[..., :3] = np.array([122, 160, 62], np.float32) * (0.45 + 0.55 * k)[..., None]
    Image.fromarray(a.clip(0, 255).astype(np.uint8), "RGBA").save(MODEL / "grass_spring.png", optimize=True)
    for name in ("grass_a", "grass_b"):
        text = (ROM / "model/komorebi" / (name + ".fbx")).read_text(encoding="utf-8")
        (MODEL / (name + ".fbx")).write_text(text.replace("grass_medium_01_main.png", "grass_spring.png"),
                                             encoding="utf-8", newline="\n")


if __name__ == "__main__":
    downloads = Path(sys.argv[1])
    MODEL.mkdir(parents=True, exist_ok=True)
    petal_sprite()
    ground(downloads)
    grass_tufts()
    print("textures written")
