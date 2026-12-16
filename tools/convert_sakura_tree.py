"""Turn a Mantissa cherry tree (CC0, by Midge Sinnaeve) into the sakura showcase models.

The geometry is only simplified; the blossoms keep the pack's own textures, so their
colours are the author's. Every petal becomes a quad through four of its own vertices.

    blender -b --factory-startup --python tools/convert_sakura_tree.py -- <pack-dir>

<pack-dir> holds Mantissa_Cherry_Tree_001.FBX and Textures/ from
mantissa_cherry_tree_pack.zip (https://www.3dart.it/en/download-free-tree-models-in-fbx-format/).
"""
import shutil
import sys
from pathlib import Path

import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "testbed/rom/model/sakura"
PACK = Path(sys.argv[sys.argv.index("--") + 1])

SCALE = 4.0            # the model is about 2.3 units tall; this makes a 9 m cherry
PETAL_GROW = 1.35      # a little larger than life, to fill the crown at fewer triangles


class Mesh:
    """Triangle arrays of the imported tree."""

    def __init__(self, path):
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.fbx(filepath=str(path))
        obj = next(o for o in bpy.context.scene.objects if o.type == "MESH")
        m = obj.data
        m.calc_loop_triangles()
        n = len(m.loop_triangles)
        self.tris = np.empty(n * 3, np.int32)
        m.loop_triangles.foreach_get("vertices", self.tris)
        self.tris = self.tris.reshape(-1, 3)
        loops = np.empty(n * 3, np.int32)
        m.loop_triangles.foreach_get("loops", loops)
        self.material = np.empty(n, np.int32)
        m.loop_triangles.foreach_get("material_index", self.material)
        verts = np.empty(len(m.vertices) * 3, np.float32)
        m.vertices.foreach_get("co", verts)
        world = np.array(obj.matrix_world, np.float32)
        self.verts = verts.reshape(-1, 3) @ world[:3, :3].T + world[:3, 3]
        uv = np.empty(len(m.loops) * 2, np.float32)
        m.uv_layers.active.data.foreach_get("uv", uv)
        self.uv = uv.reshape(-1, 2)[loops].reshape(-1, 3, 2)
        self.names = [s.name for s in m.materials]
        bpy.data.objects.remove(obj)

        # Stand the trunk's foot on the origin.
        trunk = self.verts[self.tris[self.material == self.names.index("Trunk")]].reshape(-1, 3)
        foot = trunk[np.abs(trunk[:, 2]) < 0.1].mean(axis=0)
        foot[2] = 0.0
        self.verts = (self.verts - foot) * SCALE

        # One UV per vertex is enough for the simplified blossoms.
        self.vertex_uv = np.zeros((len(self.verts), 2), np.float32)
        self.vertex_uv[self.tris.reshape(-1)] = self.uv.reshape(-1, 2)

    def triangles_of(self, name):
        keep = self.material == self.names.index(name)
        return self.tris[keep], self.uv[keep]

    def parts(self, name):
        """(vertex ids, part number of each) for the connected pieces of one material."""
        tris, _ = self.triangles_of(name)
        parent = np.arange(len(self.verts))
        edges = np.concatenate([tris[:, [0, 1]], tris[:, [1, 2]]])
        while True:
            a, b = parent[edges[:, 0]], parent[edges[:, 1]]
            low = np.minimum(a, b)
            before = parent.copy()
            np.minimum.at(parent, a, low)
            np.minimum.at(parent, b, low)
            parent = parent[parent]
            if np.array_equal(before, parent):
                break
        ids = np.unique(tris)
        _, part = np.unique(parent[ids], return_inverse=True)
        return ids, part


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


def outlines(mesh, ids, part, corners):
    """4 (or 3) extreme vertices of every part along its two longest axes, in ring order."""
    count = np.bincount(part)
    pos = mesh.verts[ids].astype(np.float64)
    centre = np.stack([np.bincount(part, pos[:, i]) for i in range(3)], axis=1) / count[:, None]
    local = pos - centre[part]
    cov = np.stack([np.bincount(part, local[:, i] * local[:, j]) for i in range(3) for j in range(3)],
                   axis=1).reshape(-1, 3, 3)
    axes = np.linalg.eigh(cov)[1]
    major = (local * axes[part, :, 2]).sum(axis=1)
    minor = (local * axes[part, :, 1]).sum(axis=1)
    start = np.concatenate([[0], np.cumsum(count)[:-1]])

    def furthest(value):
        return ids[np.lexsort((value, part))[start + count - 1]]

    picks = [furthest(-major), furthest(minor), furthest(major), furthest(-minor)]
    if corners == 3:
        picks = [picks[0], picks[1], picks[2]]
    return np.stack(picks, axis=1), centre


def blossoms(mesh, name, corners, keep, grow, rng):
    """Simplified blossom parts as (positions, normals, uvs, faces)."""
    ids, part = mesh.parts(name)
    ring, centre = outlines(mesh, ids, part, corners)
    chosen = rng.permutation(len(ring))[: int(len(ring) * keep)]
    ring, centre = ring[chosen], centre[chosen]
    pos = centre[:, None, :] + (mesh.verts[ring] - centre[:, None, :]) * grow
    uv = mesh.vertex_uv[ring]

    # Front faces look down at whoever walks under the tree; the shading normal points up
    # and out of the crown, so the whole crown is lit as one soft volume.
    face = unit(np.cross(pos[:, 1] - pos[:, 0], pos[:, 2] - pos[:, 0]))
    flip = face[:, 2] > 0
    pos[flip] = pos[flip, ::-1]
    uv[flip] = uv[flip, ::-1]
    crown = centre.mean(axis=0) - np.array([0.0, 0.0, 1.0])
    shade = unit(unit(centre - crown) + np.array([0.0, 0.0, 1.1]))
    normals = np.repeat(shade[:, None, :], corners, axis=1)

    base = np.arange(len(pos))[:, None] * corners
    faces = np.concatenate([base + [0, k, k + 1] for k in range(1, corners - 1)])
    return pos.reshape(-1, 3), normals.reshape(-1, 3), uv.reshape(-1, 2), faces


def wood(mesh, names, target):
    """Branches of the given materials decimated to about `target` triangles."""
    tris = np.concatenate([mesh.triangles_of(n)[0] for n in names])
    uv = np.concatenate([mesh.triangles_of(n)[1] for n in names])
    ids, index = np.unique(tris, return_inverse=True)
    data = bpy.data.meshes.new("wood")
    data.from_pydata(mesh.verts[ids].tolist(), [], index.reshape(-1, 3).tolist())
    data.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.reshape(-1).astype(np.float32))
    obj = bpy.data.objects.new("wood", data)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    mod = obj.modifiers.new("decimate", "DECIMATE")
    mod.ratio = min(1.0, target / max(1, len(data.polygons)))
    bpy.ops.object.modifier_apply(modifier=mod.name)

    data = obj.data
    data.calc_loop_triangles()
    tri_v = np.array([t.vertices[:] for t in data.loop_triangles], np.int32)
    tri_l = np.array([t.loops[:] for t in data.loop_triangles], np.int32)
    co = np.array([v.co[:] for v in data.vertices], np.float32)
    normals = np.array([v.normal[:] for v in data.vertices], np.float32)
    loop_uv = np.array([d.uv[:] for d in data.uv_layers.active.data], np.float32)
    corners = np.concatenate([co[tri_v], normals[tri_v], loop_uv[tri_l]], axis=2).reshape(-1, 8)
    unique, index = np.unique(np.round(corners, 4), axis=0, return_inverse=True)
    bpy.data.objects.remove(obj)
    return unique[:, :3], unique[:, 3:6], unique[:, 6:], index.reshape(-1, 3)


def numbers(values, fmt):
    return ",".join(fmt % v for v in values)


def write_fbx(path, name, parts):
    """ASCII FBX, one mesh, one material per (texture file, positions, normals, uvs, faces)."""
    pos = np.concatenate([p[1] for p in parts])
    nrm = np.concatenate([p[2] for p in parts])
    uv = np.concatenate([p[3] for p in parts])
    faces, mats, offset = [], [], 0
    for i, p in enumerate(parts):
        faces.append(p[4] + offset)
        mats.append(np.full(len(p[4]), i))
        offset += len(p[1])
    faces, mats = np.concatenate(faces), np.concatenate(mats)
    # Blender is Z up, the file is Y up.
    pos = pos[:, [0, 2, 1]] * [1, 1, -1]
    nrm = nrm[:, [0, 2, 1]] * [1, 1, -1]
    poly = faces.copy()
    poly[:, 2] = -poly[:, 2] - 1
    index = numbers(faces.reshape(-1), "%d")

    def array(key, values, fmt):
        return "\t\t%s: *%d {\n\t\t\ta: %s\n\t\t}\n" % (key, len(values), numbers(values, fmt))

    out = ["""; FBX 7.4.0 project file
; Converted from Poly Haven (CC0)
FBXHeaderExtension:  {
\tFBXHeaderVersion: 1003
\tFBXVersion: 7400
}
GlobalSettings:  {
\tVersion: 1000
\tProperties70:  {
\t\tP: "UpAxis", "int", "Integer", "",1
\t\tP: "UpAxisSign", "int", "Integer", "",1
\t\tP: "FrontAxis", "int", "Integer", "",2
\t\tP: "FrontAxisSign", "int", "Integer", "",1
\t\tP: "CoordAxis", "int", "Integer", "",0
\t\tP: "CoordAxisSign", "int", "Integer", "",1
\t\tP: "UnitScaleFactor", "double", "Number", "",1
\t}
}
Definitions:  {
\tVersion: 100
\tCount: %d
\tObjectType: "GlobalSettings" {\n\t\tCount: 1\n\t}
\tObjectType: "Model" {\n\t\tCount: 1\n\t}
\tObjectType: "Geometry" {\n\t\tCount: 1\n\t}
\tObjectType: "Material" {\n\t\tCount: %d\n\t}
\tObjectType: "Texture" {\n\t\tCount: %d\n\t}
\tObjectType: "Video" {\n\t\tCount: %d\n\t}
}
Objects:  {
""" % ((3 + 3 * len(parts),) + (len(parts),) * 3)]
    out.append('\tGeometry: 100001, "Geometry::%s", "Mesh" {\n\t\tGeometryVersion: 124\n' % name)
    out.append(array("Vertices", pos.reshape(-1), "%.4f"))
    out.append(array("PolygonVertexIndex", poly.reshape(-1), "%d"))
    for layer, key, data, fmt, index_key in (("LayerElementNormal", "Normals", nrm, "%.2f", "NormalsIndex"),
                                             ("LayerElementUV", "UV", uv, "%.4f", "UVIndex")):
        out.append('\t\t%s: 0 {\n\t\t\tVersion: 101\n\t\t\tName: "UVMap"\n'
                   '\t\t\tMappingInformationType: "ByPolygonVertex"\n'
                   '\t\t\tReferenceInformationType: "IndexToDirect"\n' % layer)
        out.append(array(key, data.reshape(-1), fmt))
        out.append("\t\t%s: *%d {\n\t\t\ta: %s\n\t\t}\n\t\t}\n" % (index_key, faces.size, index))
    out.append('\t\tLayerElementMaterial: 0 {\n\t\t\tVersion: 101\n\t\t\tName: ""\n'
               '\t\t\tMappingInformationType: "ByPolygon"\n'
               '\t\t\tReferenceInformationType: "IndexToDirect"\n')
    out.append(array("Materials", mats, "%d"))
    out.append("\t\t}\n\t\tLayer: 0 {\n\t\t\tVersion: 100\n")
    for kind in ("LayerElementNormal", "LayerElementMaterial", "LayerElementUV"):
        out.append('\t\t\tLayerElement:  {\n\t\t\t\tType: "%s"\n\t\t\t\tTypedIndex: 0\n\t\t\t}\n' % kind)
    out.append("\t\t}\n\t}\n")
    out.append('\tModel: 100002, "Model::%s", "Mesh" {\n\t\tVersion: 232\n\t}\n' % name)
    links = ['\tC: "OO",100002,0', '\tC: "OO",100001,100002']
    for i, p in enumerate(parts):
        tex = p[0]
        stem = "%s_%d" % (tex.rsplit(".", 1)[0], i)
        out.append('\tMaterial: %d, "Material::%s", "" {\n\t\tVersion: 102\n\t\tShadingModel: "Phong"\n'
                   '\t\tProperties70:  {\n\t\t\tP: "DiffuseColor", "Color", "", "A",1,1,1\n\t\t}\n\t}\n'
                   % (100100 + i, stem))
        out.append('\tVideo: %d, "Video::%s", "Clip" {\n\t\tType: "Clip"\n\t\tFilename: "%s"\n'
                   '\t\tRelativeFilename: "%s"\n\t}\n' % (300000 + i, tex, tex, tex))
        out.append('\tTexture: %d, "Texture::%s", "" {\n\t\tType: "TextureVideoClip"\n\t\tVersion: 202\n'
                   '\t\tFileName: "%s"\n\t\tRelativeFilename: "%s"\n\t}\n' % (200000 + i, tex, tex, tex))
        links += ['\tC: "OO",%d,100002' % (100100 + i),
                  '\tC: "OP",%d,%d,"DiffuseColor"' % (200000 + i, 100100 + i),
                  '\tC: "OO",%d,%d' % (300000 + i, 200000 + i)]
    out.append("}\nConnections:  {\n%s\n}\n" % "\n".join(links))
    path.write_text("".join(out), encoding="utf-8", newline="\n")
    print("wrote", path.name, len(faces), "triangles,", path.stat().st_size // 1024, "KB")


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    mesh = Mesh(PACK / "Mantissa_Cherry_Tree_001.FBX")
    bark = bpy.data.images.load(str(PACK / "Textures/Cherry_Bark_DIFF.png"))
    bark.scale(1024, 1024)
    bark.file_format = "JPEG"
    bark.save(filepath=str(OUT / "Cherry_Bark_DIFF.jpg"), quality=92)
    for name in ("Petal", "Bud", "Anther"):
        shutil.copyfile(PACK / ("Textures/Cherry_%s_DIFF.jpg" % name), OUT / ("Cherry_%s_DIFF.jpg" % name))

    for name, limbs, twigs, petal, petal_grow, bud, anther in (
            ("sakura_a", 16000, 24000, 1.0, PETAL_GROW, 0.3, 0.09),
            ("sakura_far", 3000, 3000, 0.17, 3.0, 0.0, 0.0)):
        rng = np.random.default_rng(3)
        parts = [("Cherry_Bark_DIFF.jpg",) + wood(mesh, ("Trunk", "Branches_BIG", "Roots"), limbs),
                 ("Cherry_Bark_DIFF.jpg",) + wood(mesh, ("Branches_SMALL", "Twigs"), twigs),
                 ("Cherry_Petal_DIFF.jpg",) + blossoms(mesh, "Petal", 4, petal, petal_grow, rng)]
        if bud:
            parts.append(("Cherry_Bud_DIFF.jpg",) + blossoms(mesh, "Bud", 3, bud, 0.7, rng))
        if anther:
            parts.append(("Cherry_Anther_DIFF.jpg",) + blossoms(mesh, "Anther", 3, anther, 2.5, rng))
        write_fbx(OUT / (name + ".fbx"), name, parts)


main()
