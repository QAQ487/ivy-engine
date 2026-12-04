#!/usr/bin/env python3
"""Generate the testbed football: a sphere mesh and its panel texture.

Original procedural content (no third-party assets), used by
testbed/rom/scene/scene_penalty_cinematic.json:

  testbed/rom/model/object/football.obj   cube-sphere, radius 0.5 (same size as
                                          rom/model/primitives/Sphere.fbx), smooth normals
  testbed/rom/model/object/football.mtl   one material, map_Kd football.png
  testbed/rom/model/object/football.png   1536 x 1024 RGB atlas, 3 x 2 cube faces

The pattern is the classic truncated icosahedron projected onto the sphere: 12 black
pentagons, 20 white hexagons, thin stitched seams with a shallow groove. Each texel is
coloured from the direction it maps to on the mesh, so the panels meet across the cube
faces without seams; every face cell has a few texels of padding for filtering.

Run from the repo root:

    python3 tools/gen_football.py           # write the files
    python3 tools/gen_football.py --check   # fail if the files differ from the generator
"""
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT_DIR = ROOT / "testbed/rom/model/object"
OBJ_PATH = OUT_DIR / "football.obj"
MTL_PATH = OUT_DIR / "football.mtl"
PNG_PATH = OUT_DIR / "football.png"

RADIUS = 0.5
GRID = 16                 # quads per cube-face side (~5.6 degrees per quad)
CELL = 512                # atlas pixels per cube face
PAD = 8                   # padding pixels inside each cell
COLS, ROWS = 3, 2
WIDTH, HEIGHT = CELL * COLS, CELL * ROWS

WHITE = (238, 238, 232)
BLACK = (24, 24, 28)
SEAM = (88, 88, 88)
SEAM_HALF = 0.0045        # radians: half width of the stitch line
GROOVE = 0.028            # radians: groove shading width beside the seam
GROOVE_DARKEN = 0.18      # white panels darken this much at the seam

# Cube faces: outward normal n and in-face axes (u, v) with u x v = n (right-handed), so
# quads (i, j) -> (i+1, j) -> (i+1, j+1) -> (i, j+1) wind counter-clockwise from outside.
FACES = [
    ((1, 0, 0), (0, 0, -1), (0, 1, 0)),
    ((-1, 0, 0), (0, 0, 1), (0, 1, 0)),
    ((0, 1, 0), (1, 0, 0), (0, 0, -1)),
    ((0, -1, 0), (1, 0, 0), (0, 0, 1)),
    ((0, 0, 1), (1, 0, 0), (0, 1, 0)),
    ((0, 0, -1), (-1, 0, 0), (0, 1, 0)),
]


def norm(v):
    l = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2])
    return (v[0] / l, v[1] / l, v[2] / l)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def face_dir(face, s, t):
    """Direction for face coords (s, t) in [-1, 1] (equal-angle cube map)."""
    n, u, v = FACES[face]
    a = math.tan(s * math.pi / 4.0)
    b = math.tan(t * math.pi / 4.0)
    return norm((n[0] + a * u[0] + b * v[0], n[1] + a * u[1] + b * v[1], n[2] + a * u[2] + b * v[2]))


def face_pixel(face, s, t):
    """Atlas pixel (x right, y down) of face coords (s, t); t = +1 is the cell's top."""
    cx = (face % COLS) * CELL
    cy = (face // COLS) * CELL
    inner = CELL - 2 * PAD
    return (cx + PAD + (s + 1.0) * 0.5 * inner, cy + PAD + (1.0 - t) * 0.5 * inner)


# --- Truncated icosahedron panels --------------------------------------------------------

def panels():
    """[(scaled normal n / h)]: a direction belongs to the panel with the largest dot."""
    phi = (1.0 + math.sqrt(5.0)) / 2.0
    verts = []
    for a in (-1.0, 1.0):
        for b in (-phi, phi):
            verts += [norm((0.0, a, b)), norm((a, b, 0.0)), norm((b, 0.0, a))]
    edge = min(math.dist(verts[0], v) for v in verts[1:])
    faces = []
    for i in range(12):
        for j in range(i + 1, 12):
            for k in range(j + 1, 12):
                if all(abs(math.dist(verts[x], verts[y]) - edge) < 1e-6 for x, y in ((i, j), (j, k), (i, k))):
                    faces.append((i, j, k))
    out = []
    for i, v in enumerate(verts):  # pentagons: the corners cut a third of each edge off
        nb = next(w for w in verts if abs(math.dist(v, w) - edge) < 1e-6)
        cut = tuple(v[c] + (nb[c] - v[c]) / 3.0 for c in range(3))
        h = dot(cut, v)
        out.append(((v[0] / h, v[1] / h, v[2] / h), True))
    for i, j, k in faces:  # hexagons: the icosahedron's own face planes
        c = norm(tuple(verts[i][x] + verts[j][x] + verts[k][x] for x in range(3)))
        h = dot(verts[i], c)
        out.append(((c[0] / h, c[1] / h, c[2] / h), False))
    return out


PANELS = panels()


def shade(d):
    """RGB for unit direction d, plus the angular distance to the nearest seam."""
    best = second = -1e9
    bi = si = 0
    for idx, (p, _) in enumerate(PANELS):
        s = d[0] * p[0] + d[1] * p[1] + d[2] * p[2]
        if s > best:
            second, si = best, bi
            best, bi = s, idx
        elif s > second:
            second, si = s, idx
    p1, p2 = PANELS[bi][0], PANELS[si][0]
    g = (p1[0] - p2[0], p1[1] - p2[1], p1[2] - p2[2])
    gt = dot(g, d)  # tangential part of the gradient of (score1 - score2)
    gl = math.sqrt(max(dot(g, g) - gt * gt, 1e-12))
    dist = (best - second) / gl
    if dist < SEAM_HALF:
        return SEAM, dist
    base = BLACK if PANELS[bi][1] else WHITE
    if dist < GROOVE:
        k = 1.0 - GROOVE_DARKEN * (1.0 - dist / GROOVE) ** 2
        base = tuple(c * k for c in base)
    return base, dist


def texture_rows():
    inner = CELL - 2 * PAD
    px_angle = (math.pi / 2.0) / inner  # radians per texel, roughly
    rows = []
    for y in range(HEIGHT):
        row = bytearray()
        face_row = y // CELL
        t_center = 1.0 - ((y - face_row * CELL - PAD) + 0.5) / inner * 2.0
        for x in range(WIDTH):
            face = face_row * COLS + x // CELL
            s = ((x - (x // CELL) * CELL - PAD) + 0.5) / inner * 2.0 - 1.0
            rgb, dist = shade(face_dir(face, s, t_center))
            if abs(dist - SEAM_HALF) < 1.5 * px_angle:
                acc = [0.0, 0.0, 0.0]  # anti-alias the seam edges (4 x 4 samples)
                for sy in range(4):
                    for sx in range(4):
                        ss = s + ((sx + 0.5) / 4.0 - 0.5) * 2.0 / inner
                        tt = t_center + ((sy + 0.5) / 4.0 - 0.5) * 2.0 / inner
                        c, _ = shade(face_dir(face, ss, tt))
                        acc = [acc[i] + c[i] for i in range(3)]
                rgb = tuple(a / 16.0 for a in acc)
            row += bytes(int(round(min(255.0, max(0.0, c)))) for c in rgb)
        rows.append(row)
    return rows


def png_rgb_bytes(width, height, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body) & 0xFFFFFFFF)

    raw = b"".join(b"\x00" + bytes(row) for row in rows)
    return (b"\x89PNG\r\n\x1a\n"
            + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(raw, 9))
            + chunk(b"IEND", b""))


# --- Mesh --------------------------------------------------------------------------------

def obj_text():
    lines = [
        "# football.obj - generated by tools/gen_football.py (do not edit)",
        "# Cube-sphere, radius %.2f, %d x %d quads per face; texture atlas football.png" % (RADIUS, GRID, GRID),
        "mtllib football.mtl",
        "o Football",
    ]
    v_lines, vt_lines, vn_lines, f_lines = [], [], [], []
    base = 0
    for face in range(6):
        for j in range(GRID + 1):
            for i in range(GRID + 1):
                s = -1.0 + 2.0 * i / GRID
                t = -1.0 + 2.0 * j / GRID
                d = face_dir(face, s, t)
                x, y = face_pixel(face, s, t)
                v_lines.append("v %.6f %.6f %.6f" % (d[0] * RADIUS, d[1] * RADIUS, d[2] * RADIUS))
                vn_lines.append("vn %.6f %.6f %.6f" % d)
                vt_lines.append("vt %.6f %.6f" % (x / WIDTH, 1.0 - y / HEIGHT))
        for j in range(GRID):
            for i in range(GRID):
                a = base + j * (GRID + 1) + i + 1  # OBJ indices start at 1
                b, c, d = a + 1, a + GRID + 2, a + GRID + 1
                f_lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, b, b, b, c, c, c))
                f_lines.append("f %d/%d/%d %d/%d/%d %d/%d/%d" % (a, a, a, c, c, c, d, d, d))
        base += (GRID + 1) * (GRID + 1)
    lines += v_lines + vt_lines + vn_lines + ["usemtl Football", "s 1"] + f_lines
    return "\n".join(lines) + "\n"


MTL_TEXT = """# football.mtl - generated by tools/gen_football.py (do not edit)
newmtl Football
Ka 0.000000 0.000000 0.000000
Kd 1.000000 1.000000 1.000000
Ks 0.250000 0.250000 0.250000
Ns 32.000000
d 1.000000
illum 2
map_Kd football.png
"""


def main(argv):
    check = "--check" in argv
    outputs = [
        (OBJ_PATH, obj_text().encode("ascii")),
        (MTL_PATH, MTL_TEXT.encode("ascii")),
        (PNG_PATH, png_rgb_bytes(WIDTH, HEIGHT, texture_rows())),
    ]
    stale = []
    for path, data in outputs:
        if check:
            if not path.exists() or path.read_bytes() != data:
                stale.append(path)
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(data)
            print("wrote %s (%d bytes)" % (path.relative_to(ROOT), len(data)))
    if stale:
        for path in stale:
            print("STALE: %s (run python3 tools/gen_football.py)" % path.relative_to(ROOT), file=sys.stderr)
        return 1
    if check:
        print("football assets match the generator")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
