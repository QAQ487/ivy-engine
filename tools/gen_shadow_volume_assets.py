#!/usr/bin/env python3
"""Generate the stencil shadow-volume demo meshes: uneven terrain and closed casters.

Everything here is original procedural content (no third-party assets):

  testbed/rom/model/shadow_volume/Terrain.fbx   closed heightfield slab (hills, receiver only)
  testbed/rom/model/shadow_volume/Torus.fbx     ring (genus 1: tests a volume with a hole)
  testbed/rom/model/shadow_volume/Obelisk.fbx   tapered pillar with a pyramid cap

Meshes are ASCII FBX 7.4 written by gen_lod_test_assets.write_fbx, which refuses
non-manifold or inward-wound meshes, so every caster is closed (what the engine's
shadow-volume builder requires). Needs numpy + Pillow (imported by that module).
Run from the repo root:

    python3 tools/gen_shadow_volume_assets.py
"""
import math
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gen_lod_test_assets as lod  # noqa: E402  (write_fbx, Mesh, validation)

ROOT = lod.ROOT
MODEL_DIR = ROOT / "testbed/rom/model/shadow_volume"

TERRAIN_SIZE = 60.0     # metres, square, centred on the origin
TERRAIN_CELLS = 48      # quads per side on the top surface
TERRAIN_BASE = -4.0     # flat bottom of the closed slab


def terrain_height(x, z):
    """Rolling hills, roughly -2.4 .. +2.4 m. Shared by the mesh and the prop placement."""
    return (1.4 * math.sin(x * 0.17 + 0.6) * math.cos(z * 0.14 - 0.3)
            + 0.7 * math.sin((x + z) * 0.31)
            + 0.35 * math.cos(z * 0.47 - x * 0.22))


def terrain_mesh():
    n = TERRAIN_CELLS
    step = TERRAIN_SIZE / n
    half = TERRAIN_SIZE * 0.5
    top, bottom = [], []
    for j in range(n + 1):
        for i in range(n + 1):
            x, z = -half + i * step, -half + j * step
            top.append((x, terrain_height(x, z), z))
            bottom.append((x, TERRAIN_BASE, z))
    verts = top + bottom
    nb = (n + 1) * (n + 1)

    def t(i, j):
        return j * (n + 1) + i

    def b(i, j):
        return nb + t(i, j)

    polys = []
    for j in range(n):
        for i in range(n):
            # Two triangles per cell (the top is not planar); bottom quads face down.
            polys.append([t(i, j), t(i, j + 1), t(i + 1, j + 1)])
            polys.append([t(i, j), t(i + 1, j + 1), t(i + 1, j)])
            polys.append([b(i, j), b(i + 1, j), b(i + 1, j + 1), b(i, j + 1)])
    # Skirt around the four sides (winding fixed by orient_outward below).
    edge = ([(i, 0) for i in range(n)] + [(n, j) for j in range(n)]
            + [(i, n) for i in range(n, 0, -1)] + [(0, j) for j in range(n, 0, -1)])
    for k, (i, j) in enumerate(edge):
        i2, j2 = edge[(k + 1) % len(edge)]
        polys.append([t(i2, j2), b(i2, j2), b(i, j), t(i, j)])
    mesh = lod.Mesh()
    mesh.add_part(verts, polys, 0)
    mesh.orient_outward()
    return mesh


def torus_mesh(major=1.0, minor=0.32, seg_major=36, seg_minor=14):
    verts = []
    for i in range(seg_major):
        a = 2.0 * math.pi * i / seg_major
        ca, sa = math.cos(a), math.sin(a)
        for k in range(seg_minor):
            b = 2.0 * math.pi * k / seg_minor
            r = major + minor * math.cos(b)
            verts.append((r * ca, minor * math.sin(b), r * sa))
    polys = []
    for i in range(seg_major):
        for k in range(seg_minor):
            i2, k2 = (i + 1) % seg_major, (k + 1) % seg_minor
            polys.append([i * seg_minor + k, i * seg_minor + k2,
                          i2 * seg_minor + k2, i2 * seg_minor + k])
    mesh = lod.Mesh()
    mesh.add_part(verts, polys, 0)
    mesh.orient_outward()
    return mesh


def obelisk_mesh(base=0.45, top=0.28, height=3.2, cap=0.6):
    verts = [(-base, 0.0, -base), (base, 0.0, -base), (base, 0.0, base), (-base, 0.0, base),
             (-top, height, -top), (top, height, -top), (top, height, top), (-top, height, top),
             (0.0, height + cap, 0.0)]
    polys = [[0, 1, 2, 3]]
    for i in range(4):
        j = (i + 1) % 4
        polys.append([i, 4 + i, 4 + j, j])
        polys.append([4 + i, 8, 4 + j])
    mesh = lod.Mesh()
    mesh.add_part(verts, polys, 0)
    mesh.orient_outward()
    return mesh


def generate_meshes():
    MODEL_DIR.mkdir(parents=True, exist_ok=True)
    lod.write_fbx(MODEL_DIR / "Terrain.fbx", "Terrain", terrain_mesh(),
                  [{"name": "Grass", "rgb": (0.46, 0.62, 0.34), "map": "box"}], smooth=True)
    lod.write_fbx(MODEL_DIR / "Torus.fbx", "Torus", torus_mesh(),
                  [{"name": "Red", "rgb": (0.85, 0.22, 0.18), "map": "box"}], smooth=True)
    lod.write_fbx(MODEL_DIR / "Obelisk.fbx", "Obelisk", obelisk_mesh(),
                  [{"name": "Sandstone", "rgb": (0.86, 0.78, 0.6), "map": "box"}], smooth=False)


def main():
    generate_meshes()
    return 0


if __name__ == "__main__":
    sys.exit(main())
