#!/usr/bin/env python3
"""Generate the deferred shading demo floor (scene_deferred.json).

Original procedural content:
  testbed/rom/model/deferred/StoneFloor.fbx   20 x 0.4 x 20 slab, top at y = 0
  testbed/rom/model/deferred/flagstone.png    tileable flagstone texture

Needs numpy + Pillow. Run from the repo root: python3 tools/gen_deferred_demo.py
"""
import sys

import numpy as np

from gen_lod_test_assets import ROOT, Mesh, _fbm_tex, _save_png, _smoothstep, write_fbx

OUT = ROOT / "testbed/rom/model/deferred"
MATERIALS = [{"name": "Flagstone", "rgb": (1.0, 1.0, 1.0), "map": "box",
              "uv_scale": (0.2, 0.2), "texture": "flagstone.png"}]


def make_flagstone_texture(path, size=512, cells=6):
    """Voronoi stones with dark grout; feature points wrap, so the texture tiles."""
    rng = np.random.default_rng(808)
    gy, gx = np.mgrid[0:cells, 0:cells]
    pts = (np.stack([gx, gy], -1).reshape(-1, 2) + 0.12 + 0.76 * rng.random((cells * cells, 2))) / cells
    tint = rng.random(len(pts))
    axis = (np.arange(size) + 0.5) / size
    warp = 0.02 * (_fbm_tex(size, rng, [8, 16, 32]) - 0.5)
    u, v = axis[None, :] + warp, axis[:, None] - warp

    nearest = np.full((size, size), 9.0)
    second = np.full((size, size), 9.0)
    owner = np.zeros((size, size), int)
    for i, (px, py) in enumerate(pts):
        dx, dy = np.abs(u - px), np.abs(v - py)
        d = np.hypot(np.minimum(dx, 1.0 - dx), np.minimum(dy, 1.0 - dy))
        closer = d < nearest
        second = np.where(closer, nearest, np.minimum(second, d))
        owner[closer] = i
        nearest = np.where(closer, d, nearest)

    stone = _smoothstep(0.006, 0.020, second - nearest)[..., None]
    grain = 0.80 + 0.40 * _fbm_tex(size, rng, [8, 16, 32, 64, 128])
    t = tint[owner][..., None]
    rock = np.array([0.80, 0.50, 0.27]) * (1.0 - t) + np.array([0.76, 0.62, 0.42]) * t
    grout = np.array([0.20, 0.29, 0.25])
    _save_png(path, (rock * stone + grout * (1.0 - stone)) * grain[..., None])


def floor_mesh(half=10.0, depth=0.4):
    verts = [(x, y, z) for y in (-depth, 0.0) for x, z in
             ((-half, -half), (half, -half), (half, half), (-half, half))]
    polys = [(0, 1, 2, 3), (7, 6, 5, 4), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)]
    mesh = Mesh()
    mesh.add_part(verts, polys, 0)
    mesh.orient_outward()
    return mesh


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    make_flagstone_texture(OUT / "flagstone.png")
    write_fbx(OUT / "StoneFloor.fbx", "StoneFloor", floor_mesh(), MATERIALS, False)
    return 0


if __name__ == "__main__":
    sys.exit(main())
