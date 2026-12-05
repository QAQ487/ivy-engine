#!/usr/bin/env python3
"""Probe Mixamo animation FBX clips for the football sample scripts.

Reads binary FBX files (standard library only, no FBX SDK), evaluates the skeleton
(forward kinematics with Lcl Translation / Rotation / Scaling, Pre / PostRotation and the
Euler rotation order) and prints, per clip:

  - duration (last key time) and the hips root displacement (start, end) in clip units
    (Mixamo: centimetres, Y up, character facing +Z), so a script knows whether the clip
    moves the character and how far;
  - for each probed bone (default: both feet / toes, both knees, the head and both
    hands) the frame where it moves fastest and the frame where it is lowest, with its
    position there: the first guess for a script's contact time / ball position (a kick
    is the toe's fastest frame, a header the head's).

The sample scripts read clip axes at runtime (SamplePenaltyDirectorScript measures the
hips), so these numbers are starting values, not a substitute for checking the scene in
the editor.

Usage (from the repo root):

    python3 tools/soccer_clip_probe.py testbed/rom/model/player/soccer/*.fbx
    python3 tools/soccer_clip_probe.py --bones RightToeBase,Head --track 0.2 clip.fbx
    python3 tools/soccer_clip_probe.py --json clip.fbx        # machine-readable

--track STEP prints the probed bones' positions every STEP seconds.
"""
import argparse
import json
import math
import os
import struct
import sys
import zlib

KTIME_PER_SECOND = 46186158000
DEFAULT_BONES = [
    "RightToeBase", "LeftToeBase", "RightFoot", "LeftFoot",
    "RightLeg", "LeftLeg", "Head", "RightHand", "LeftHand",
]
SAMPLE_FPS = 60.0


# ----------------------------------------------------------------------------- FBX file

def read_fbx(path):
    """Top-level node list: (name, props, children)."""
    with open(path, "rb") as f:
        data = f.read()
    if not data.startswith(b"Kaydara FBX Binary"):
        raise ValueError("not a binary FBX: %s" % path)
    version = struct.unpack_from("<I", data, 23)[0]
    wide = version >= 7500
    head = 25 if wide else 13

    def node(off):
        if wide:
            end, nprops, _ = struct.unpack_from("<QQQ", data, off)
            off += 24
        else:
            end, nprops, _ = struct.unpack_from("<III", data, off)
            off += 12
        nlen = data[off]
        name = data[off + 1:off + 1 + nlen].decode("latin1")
        off += 1 + nlen
        if end == 0:
            return None, off
        props = []
        for _ in range(nprops):
            t = chr(data[off])
            off += 1
            if t == "Y":
                props.append(struct.unpack_from("<h", data, off)[0]); off += 2
            elif t == "C":
                props.append(data[off]); off += 1
            elif t == "I":
                props.append(struct.unpack_from("<i", data, off)[0]); off += 4
            elif t == "F":
                props.append(struct.unpack_from("<f", data, off)[0]); off += 4
            elif t == "D":
                props.append(struct.unpack_from("<d", data, off)[0]); off += 8
            elif t == "L":
                props.append(struct.unpack_from("<q", data, off)[0]); off += 8
            elif t in "fdlib":
                n, enc, clen = struct.unpack_from("<III", data, off)
                off += 12
                raw = data[off:off + clen]
                off += clen
                if enc:
                    raw = zlib.decompress(raw)
                fmt = {"f": "f", "d": "d", "l": "q", "i": "i", "b": "b"}[t]
                props.append(list(struct.unpack("<%d%s" % (n, fmt), raw)))
            elif t in "SR":
                n = struct.unpack_from("<I", data, off)[0]
                off += 4
                raw = data[off:off + n]
                off += n
                props.append(raw.decode("latin1") if t == "S" else raw)
            else:
                raise ValueError("unknown FBX property type %r" % t)
        children = []
        while off < end - head:
            child, off = node(off)
            if child is None:
                break
            children.append(child)
        return (name, props, children), end

    nodes = []
    off = 27
    while off < len(data) - head:
        n, off = node(off)
        if n is None:
            break
        nodes.append(n)
    return nodes


def child(node, name):
    for c in node[2]:
        if c[0] == name:
            return c
    return None


def props70(node):
    out = {}
    p = child(node, "Properties70")
    if p:
        for entry in p[2]:
            out[entry[1][0]] = entry[1][4:]
    return out


# ----------------------------------------------------------------------------- math

def mat_identity():
    return [[1.0 if i == j else 0.0 for j in range(4)] for i in range(4)]


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def mat_translate(t):
    m = mat_identity()
    m[0][3], m[1][3], m[2][3] = t
    return m


def mat_scale(s):
    m = mat_identity()
    m[0][0], m[1][1], m[2][2] = s
    return m


def _axis(axis, deg):
    r = math.radians(deg)
    c, s = math.cos(r), math.sin(r)
    m = mat_identity()
    if axis == 0:
        m[1][1], m[1][2], m[2][1], m[2][2] = c, -s, s, c
    elif axis == 1:
        m[0][0], m[0][2], m[2][0], m[2][2] = c, s, -s, c
    else:
        m[0][0], m[0][1], m[1][0], m[1][1] = c, -s, s, c
    return m


# FBX EulerOrder enum -> axes applied first to last (column vectors: last is leftmost).
EULER_ORDERS = {0: (0, 1, 2), 1: (0, 2, 1), 2: (1, 2, 0), 3: (1, 0, 2), 4: (2, 0, 1), 5: (2, 1, 0)}


def mat_euler(deg, order=0):
    m = mat_identity()
    for axis in EULER_ORDERS.get(order, (0, 1, 2)):
        m = mat_mul(_axis(axis, deg[axis]), m)
    return m


def mat_inverse_rot(m):
    """Inverse of a pure rotation matrix (transpose)."""
    out = mat_identity()
    for i in range(3):
        for j in range(3):
            out[i][j] = m[j][i]
    return out


# ----------------------------------------------------------------------------- skeleton

class Curve:
    def __init__(self, times, values):
        self.times = times
        self.values = values

    def at(self, t):
        ts, vs = self.times, self.values
        if t <= ts[0]:
            return vs[0]
        if t >= ts[-1]:
            return vs[-1]
        lo, hi = 0, len(ts) - 1
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if ts[mid] <= t:
                lo = mid
            else:
                hi = mid
        a = (t - ts[lo]) / (ts[hi] - ts[lo])
        return vs[lo] + (vs[hi] - vs[lo]) * a


class Bone:
    def __init__(self, uid, name, p70):
        self.uid = uid
        self.name = name
        self.short = name.split(":")[-1]
        self.parent = None

        def vec(key, default):
            v = p70.get(key)
            return [float(x) for x in v[:3]] if v and len(v) >= 3 else list(default)

        self.t = vec("Lcl Translation", (0, 0, 0))
        self.r = vec("Lcl Rotation", (0, 0, 0))
        self.s = vec("Lcl Scaling", (1, 1, 1))
        self.pre = vec("PreRotation", (0, 0, 0))
        self.post = vec("PostRotation", (0, 0, 0))
        order = p70.get("RotationOrder")
        self.order = int(order[0]) if order else 0
        self.curves = {}  # ("T"|"R"|"S", axis) -> Curve

    def channel(self, kind, base, t):
        out = list(base)
        for axis in range(3):
            c = self.curves.get((kind, axis))
            if c:
                out[axis] = c.at(t)
        return out

    def local(self, t):
        tr = self.channel("T", self.t, t)
        rot = self.channel("R", self.r, t)
        sc = self.channel("S", self.s, t)
        m = mat_translate(tr)
        m = mat_mul(m, mat_euler(self.pre))
        m = mat_mul(m, mat_euler(rot, self.order))
        m = mat_mul(m, mat_inverse_rot(mat_euler(self.post)))
        return mat_mul(m, mat_scale(sc))


class Clip:
    def __init__(self, path):
        self.path = path
        nodes = read_fbx(path)
        objects = next(n for n in nodes if n[0] == "Objects")
        conns = next(n for n in nodes if n[0] == "Connections")
        by_id = {}
        self.bones = {}
        for o in objects[2]:
            by_id[o[1][0]] = o
            if o[0] == "Model" and o[1][2] in ("LimbNode", "Root", "Null"):
                name = o[1][1].split("\x00")[0]
                self.bones[o[1][0]] = Bone(o[1][0], name, props70(o))
        curve_nodes = {}  # curve node id -> (bone, kind)
        kinds = {"Lcl Translation": "T", "Lcl Rotation": "R", "Lcl Scaling": "S"}
        for c in conns[2]:
            p = c[1]
            if p[0] == "OO" and p[1] in self.bones and p[2] in self.bones:
                self.bones[p[1]].parent = self.bones[p[2]]
            elif p[0] == "OP" and p[2] in self.bones and p[3] in kinds:
                curve_nodes[p[1]] = (self.bones[p[2]], kinds[p[3]])
        self.duration = 0.0
        for c in conns[2]:
            p = c[1]
            if p[0] == "OP" and p[2] in curve_nodes and p[1] in by_id:
                bone, kind = curve_nodes[p[2]]
                axis = {"d|X": 0, "d|Y": 1, "d|Z": 2}.get(p[3])
                curve = by_id[p[1]]
                kt = child(curve, "KeyTime")
                kv = child(curve, "KeyValueFloat")
                if axis is None or not kt or not kv or not kt[1][0]:
                    continue
                times = [x / KTIME_PER_SECOND for x in kt[1][0]]
                bone.curves[(kind, axis)] = Curve(times, kv[1][0])
                self.duration = max(self.duration, times[-1])
        self.by_short = {}
        for b in self.bones.values():
            self.by_short.setdefault(b.short, b)

    def world(self, bone, t):
        m = bone.local(t)
        p = bone.parent
        while p is not None:
            m = mat_mul(p.local(t), m)
            p = p.parent
        return m

    def position(self, short, t):
        bone = self.by_short.get(short)
        if bone is None:
            return None
        m = self.world(bone, t)
        return (m[0][3], m[1][3], m[2][3])


# ----------------------------------------------------------------------------- report

def probe(path, bones, track_step):
    clip = Clip(path)
    n = max(1, int(round(clip.duration * SAMPLE_FPS)))
    times = [clip.duration * i / n for i in range(n + 1)]
    result = {
        "file": os.path.basename(path),
        "duration": round(clip.duration, 4),
        "hipsStart": None,
        "hipsEnd": None,
        "bones": {},
        "track": [],
    }
    hs = clip.position("Hips", 0.0)
    he = clip.position("Hips", clip.duration)
    if hs:
        result["hipsStart"] = [round(v, 2) for v in hs]
        result["hipsEnd"] = [round(v, 2) for v in he]
    for name in bones:
        pos = [clip.position(name, t) for t in times]
        if pos[0] is None:
            continue
        best_speed, best_i = -1.0, 0
        for i in range(1, len(pos)):
            d = math.dist(pos[i], pos[i - 1]) / (times[i] - times[i - 1])
            if d > best_speed:
                best_speed, best_i = d, i
        low_i = min(range(len(pos)), key=lambda i: pos[i][1])
        result["bones"][name] = {
            "fastestTime": round(times[best_i], 3),
            "fastestSpeed": round(best_speed, 1),
            "fastestPos": [round(v, 1) for v in pos[best_i]],
            "lowestTime": round(times[low_i], 3),
            "lowestPos": [round(v, 1) for v in pos[low_i]],
        }
    if track_step and track_step > 0:
        t = 0.0
        while t <= clip.duration + 1e-6:
            row = {"t": round(t, 3)}
            for name in bones:
                p = clip.position(name, t)
                if p:
                    row[name] = [round(v, 1) for v in p]
            result["track"].append(row)
            t += track_step
    return result


def print_text(r):
    print("%s  %.2f s" % (r["file"], r["duration"]))
    if r["hipsStart"]:
        hs, he = r["hipsStart"], r["hipsEnd"]
        print("  hips      start (%7.1f %7.1f %7.1f)  end (%7.1f %7.1f %7.1f)  "
              "moves %.1f cm in X/Z" % (*hs, *he, math.hypot(he[0] - hs[0], he[2] - hs[2])))
    for name, b in r["bones"].items():
        print("  %-13s fastest %5.2f s %7.1f cm/s at (%7.1f %7.1f %7.1f)   "
              "lowest %5.2f s at (%7.1f %7.1f %7.1f)" % (
                  name, b["fastestTime"], b["fastestSpeed"], *b["fastestPos"],
                  b["lowestTime"], *b["lowestPos"]))
    for row in r["track"]:
        cells = ["%s (%.1f %.1f %.1f)" % (k, *v) for k, v in row.items() if k != "t"]
        print("  t=%5.2f  %s" % (row["t"], "  ".join(cells)))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("files", nargs="+")
    ap.add_argument("--bones", default=",".join(DEFAULT_BONES),
                    help="comma-separated bone names without namespace")
    ap.add_argument("--track", type=float, default=0.0, metavar="STEP",
                    help="also print bone positions every STEP seconds")
    ap.add_argument("--json", action="store_true", help="print JSON")
    args = ap.parse_args(argv)
    bones = [b.strip() for b in args.bones.split(",") if b.strip()]
    results = []
    failed = 0
    for path in args.files:
        try:
            results.append(probe(path, bones, args.track))
        except (OSError, ValueError, StopIteration, struct.error, zlib.error) as e:
            print("error: %s: %s" % (path, e), file=sys.stderr)
            failed += 1
    if args.json:
        json.dump(results, sys.stdout, indent=1)
        print()
    else:
        for r in results:
            print_text(r)
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
