#!/usr/bin/env python3
"""Generate the komorebi (sunlight through leaves) showcase scene.

Writes:
  testbed/rom/terrain/komorebi.r16 / .splat     257 x 257 heightmap and layer weights
  testbed/rom/scene/scene_appeal_16_komorebi.json

The models and textures it places (testbed/rom/model/komorebi/, komorebi_*.jpg) are
CC0 assets from Poly Haven, see testbed/rom/model/komorebi/CREDITS.md.

Run from the repo root:  python3 tools/gen_komorebi_scene.py
"""
import json
import math
import random
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ROM = ROOT / "testbed/rom"

RES = 257
SIZE = 128.0
ORIGIN_X, ORIGIN_Z = -64.0, -24.0   # terrain object position; the camera is at x=0, z=0
HEIGHT_SCALE, HEIGHT_OFFSET = 16.0, -2.0
ROAD_HALF = 2.9

CAMERA_POS = (-0.6, 1.9, -1.0)
CAMERA_PITCH, CAMERA_YAW = -8.0, 4.0   # negative pitch looks up
# Where the sun is seen: the canopy gap in the upper right.
SUN_AZIMUTH, SUN_ELEVATION = 27.0, 32.0


def road_x(z):
    return 0.4 + max(z - 9.0, 0.0) ** 2 * 0.0145


def road_distance(x, z):
    """Horizontal distance from the road centre line."""
    slope = max(z - 9.0, 0.0) * 0.029
    return abs(x - road_x(z)) / math.sqrt(1.0 + slope * slope)


def smoothstep(a, b, v):
    t = min(max((v - a) / (b - a), 0.0), 1.0)
    return t * t * (3.0 - 2.0 * t)


def wobble(x, z):
    return (math.sin(x * 0.41 + z * 0.23) * 0.5 + math.sin(x * 0.13 - z * 0.37 + 1.7)
            + math.sin(x * 0.89 + z * 0.71 + 0.3) * 0.2)


def height(x, z):
    """World-space ground height. Flat road; a steep bank on the left, gentle on the right."""
    d = road_distance(x, z) - ROAD_HALF
    if x < road_x(z):
        bank = 4.5 * smoothstep(0.3, 11.0, d)
    else:
        bank = 1.6 * smoothstep(2.0, 16.0, d)
    return bank + 0.22 * wobble(x, z) * smoothstep(0.0, 1.5, d)


def write_terrain():
    cell = SIZE / (RES - 1)
    heights, splat = [], bytearray()
    for zi in range(RES):
        for xi in range(RES):
            x, z = ORIGIN_X + xi * cell, ORIGIN_Z + zi * cell
            t = (height(x, z) - HEIGHT_OFFSET) / HEIGHT_SCALE
            heights.append(int(round(min(max(t, 0.0), 1.0) * 65535)))
            d = road_distance(x, z) - ROAD_HALF
            road = 1.0 - smoothstep(-0.25, 0.35, d + 0.12 * wobble(x * 3, z * 3))
            litter = (1.0 - road) * (1.0 - smoothstep(0.6, 3.0, d + 0.8 * wobble(x, z)))
            moss = (1.0 - road - litter) * smoothstep(0.0, 1.0, wobble(x * 1.7, z * 1.3))
            ground = max(1.0 - road - litter - moss, 0.0)
            w = [ground, litter, road, moss]
            q = [int(255 * v / sum(w)) for v in w]
            q[0] += 255 - sum(q)
            splat += bytes(q)
    (ROM / "terrain/komorebi.r16").write_bytes(struct.pack("<%dH" % len(heights), *heights))
    (ROM / "terrain/komorebi.splat").write_bytes(bytes(splat))


def xf(x, y, z, rx=0.0, ry=0.0, rz=0.0, s=1.0):
    r = lambda v: round(v, 3)
    return {"posX": r(x), "posY": r(y), "posZ": r(z), "rotX": r(rx), "rotY": r(ry), "rotZ": r(rz),
            "scaleX": r(s), "scaleY": r(s), "scaleZ": r(s)}


def node(name, components, children=(), tag=0):
    return {"name": name, "tag": tag, "components": components, "children": list(children)}


FOLIAGE = {"cedar": (0.4, 0.35), "broadleaf": (0.4, 1.5), "fern": (0.4, 0.7),
           "shrub": (0.4, 0.8), "grass": (0.4, 0.7)}


def prop(model, x, z, ry, s, sink=0.0, rx=0.0, rz=0.0, y=None, cull=0.0):
    visual = {"model": "rom/model/komorebi/%s.fbx" % model, "animate": False}
    kind = model.split("_")[0]
    if kind in FOLIAGE:
        visual["alphaCutoff"], visual["translucency"] = FOLIAGE[kind]
    if cull:
        visual["cullDistance"] = cull
    base = height(x, z) if y is None else y
    return node(model, {"SceneTransform": xf(x, base - sink, z, rx, ry, rz, s), "visual": visual})


def blocks_sun(x, z, radius, top):
    """True when a crown here would shade more than a little of the near road."""
    dx, dz = math.sin(math.radians(SUN_AZIMUTH)), math.cos(math.radians(SUN_AZIMUTH))
    rise = math.tan(math.radians(SUN_ELEVATION))
    hits = 0
    for i in range(3, 30, 2):
        px, pz = road_x(i), float(i)
        t = (x - px) * dx + (z - pz) * dz
        if t > 0 and abs((x - px) * dz - (z - pz) * dx) < radius and t * rise < top:
            hits += 1
    return hits > 0


def sun_rotation():
    """(rotX, rotY) that make the light shine from SUN_AZIMUTH / SUN_ELEVATION.

    Transform composes yaw before pitch, so the angles are not the sun's own.
    """
    az, el = math.radians(SUN_AZIMUTH), math.radians(SUN_ELEVATION)
    pitch = -math.atan2(math.sin(el), math.cos(az) * math.cos(el))
    yaw = math.pi + math.asin(math.sin(az) * math.cos(el))
    return math.degrees(pitch), math.degrees(yaw)


def vegetation():
    rng = random.Random(1946)
    out = []

    def jittered(x0, x1, z0, z1, step):
        z = z0
        while z < z1:
            x = x0
            while x < x1:
                yield x + rng.uniform(-0.4, 0.4) * step, z + rng.uniform(-0.4, 0.4) * step
                x += step
            z += step

    # Cedar forest: a dense dark wall on the left, sparser to the right of the road.
    cedars = ("cedar_a", "cedar_b", "cedar_c")
    for x, z in jittered(-30, 42, -6, 82, 4.6):
        d = road_distance(x, z) - ROAD_HALF
        left = x < road_x(z)
        if d < (3.2 if left else 6.5):
            continue
        scale = rng.uniform(1.5, 2.4)
        model, turn = rng.choice(cedars), rng.uniform(0, 360)
        # Keep the sun's corridor open so light reaches the road.
        if blocks_sun(x, z, 2.8 * scale, 8.5 * scale):
            continue
        out.append(prop(model, x, z, turn, scale, sink=0.2))

    # Bare tall trunks close to the road on the left (the photo's vertical rhythm).
    for x, z, s in ((-6.8, 13.0, 2.3), (-7.5, 21.0, 2.6), (-4.6, 29.0, 2.2), (-9.0, 8.0, 2.0)):
        out.append(prop("cedar_a", x, z, rng.uniform(0, 360), s, sink=0.2))

    # Sunlit broadleaf canopy, upper right and overhead: the leaves that dapple the road.
    for model, x, z, ry, s in (
            ("broadleaf_a", 9.8, 17.0, 20, 2.3),
            ("broadleaf_a", 16.0, 27.0, 140, 2.8),
            ("broadleaf_b", 8.0, 24.0, 250, 2.7),
            ("broadleaf_b", 6.8, 19.5, 310, 2.4),
            ("broadleaf_b", 13.5, 9.0, 80, 2.9),
            ("broadleaf_a", 21.0, 15.0, 200, 2.6),
            ("broadleaf_a", 25.0, 36.0, 10, 3.0),
            ("broadleaf_b", -9.0, 34.0, 45, 3.0),
            ("broadleaf_a", -11.0, 17.0, 170, 2.4),
            ("broadleaf_b", 28.0, 24.0, 120, 3.0)):
        out.append(prop(model, x, z, ry, s, sink=0.2))
    # The dark leaning trunk in the right foreground.
    out.append(prop("broadleaf_a", 5.6, 10.0, 75, 2.0, sink=0.3, rz=11.0))

    # Undergrowth.
    for x, z in jittered(-20, 26, -1, 48, 1.5):
        d = road_distance(x, z) - ROAD_HALF
        if d < 0.5 or d > 12 or (x > road_x(z) and d > 7):
            continue
        r = rng.random()
        if d > 2.0 and r < 0.30:
            out.append(prop(rng.choice(("shrub_a", "shrub_b")), x, z, rng.uniform(0, 360),
                            rng.uniform(0.8, 1.6), sink=0.1, cull=60.0))
        elif r < 0.75:
            out.append(prop(rng.choice(("fern_a", "fern_b")), x, z, rng.uniform(0, 360),
                            rng.uniform(0.9, 1.9), cull=45.0))
    # Grass along the verges.
    z = -2.0
    while z < 34.0:
        for side in (-1, 1):
            for _ in range(2):
                x = road_x(z) + side * (ROAD_HALF + rng.uniform(-0.05, 1.3))
                out.append(prop(rng.choice(("grass_a", "grass_b")), x, z + rng.uniform(-0.4, 0.4),
                                rng.uniform(0, 360), rng.uniform(1.0, 2.0), cull=35.0))
        z += 0.55

    for model, x, z, ry, s, sink in (
            ("rock_a", -5.2, 6.5, 30, 0.8, 0.2), ("rock_b", -4.4, 15.0, 110, 0.6, 0.2),
            ("rock_a", 5.8, 19.0, 200, 0.7, 0.3), ("rock_b", -6.5, 24.0, 300, 0.9, 0.3),
            ("stump", -4.3, 4.6, 40, 1.0, 0.05), ("log", -5.6, 10.0, 65, 1.7, 0.02)):
        out.append(prop(model, x, z, ry, s, sink=sink))
    return out


def camera_tour():
    """The film SampleCameraTourScript plays: (seconds, [(eye, look-at), ...]) per shot."""
    shots = (
        # Push in along the road towards the light.
        (12, [((-0.6, 1.9, -2.0), (0.8, 4.6, 19)), ((-0.3, 1.8, 3.0), (1.5, 4.5, 22)),
              ((0.4, 1.7, 8.5), (3.0, 4.2, 26))]),
        # Rise from the verge into the lit canopy.
        (9, [((-2.0, 0.9, 8.0), (6.0, 4.0, 19)), ((-2.2, 2.0, 8.8), (7.5, 6.0, 21)),
             ((-2.4, 3.4, 9.8), (8.5, 7.5, 22))]),
        # Skim low over the dappled road.
        (9, [((1.4, 0.55, 0.0), (0.0, 0.5, 10)), ((0.6, 0.6, 4.5), (0.8, 0.9, 15)),
             ((0.2, 0.75, 9.0), (2.5, 1.6, 21))]),
        # Track sideways past the ferns.
        (9, [((-3.3, 1.2, 2.0), (3.0, 2.0, 11)), ((-3.0, 1.35, 7.0), (4.5, 2.6, 15)),
             ((-2.6, 1.5, 12.0), (6.0, 3.2, 21))]),
        # Follow the bend into the glow.
        (11, [((0.2, 2.0, 9.0), (3.0, 2.8, 23)), ((1.2, 2.2, 16.0), (6.5, 3.2, 31)),
              ((3.2, 2.4, 23.0), (11.0, 3.6, 39))]),
    )
    return [{"duration": seconds, "keys": [{"eye": list(e), "look": list(l)} for e, l in keys]}
            for seconds, keys in shots]


def scene():
    title = {"alignment": "CENTER", "anchor": "CENTER", "characterSpacing": 40.8,
             "color": {"r": 1, "g": 1, "b": 1, "a": 1},
             "font": {"charHeight": 32, "charWidth": 32, "charsPerRow": 16,
                      "texture": "builtin:font/IBMPlexMono-Regular.ttf"},
             "fontSize": 2.4, "name": "Title", "position": {"x": 0, "y": 470},
             "text": "16  KOMOREBI", "type": "text", "visible": True}
    white = {"r": 1, "g": 1, "b": 1, "a": 1}
    menu = {"anchor": "CENTER", "color": {"r": 0.2, "g": 0.42, "b": 0.75, "a": 1},
            "font": title["font"],
            "hoverColor": {"r": 0.35, "g": 0.57, "b": 0.9, "a": 1},
            "pressedColor": {"r": 0.15, "g": 0.35, "b": 0.7, "a": 1},
            "name": "MenuButton",
            "onClick": {"play": True, "scene": "scene_sample_menu.json", "script": "LoadScene"},
            "position": {"x": 750, "y": -510}, "size": {"width": 170, "height": 52},
            "text": "< MENU", "textColor": white, "textHoverColor": white, "textScale": 0.9,
            "type": "button", "visible": True}

    def sun(color, intensity, pitch, yaw, shadows):
        return {"SceneTransform": xf(0, 20, 0, rx=pitch, ry=yaw),
                "DirectionalLight": {"enabled": True, "color": color, "intensity": intensity,
                                     "specColor": [1, 1, 1], "specPower": 24,
                                     "castShadows": shadows}}

    terrain = {
        "SceneTransform": xf(ORIGIN_X, 0, ORIGIN_Z),
        "Terrain": {
            "enabled": True, "collision": False, "castShadows": True,
            "heightmap": "rom/terrain/komorebi.r16", "splatmap": "rom/terrain/komorebi.splat",
            "sizeX": SIZE, "sizeZ": SIZE, "heightScale": HEIGHT_SCALE,
            "heightOffset": HEIGHT_OFFSET, "chunkQuads": 32, "lodBias": 2.0,
            "layers": [{"texture": "rom/texture/terrain/komorebi_%s.jpg" % n, "tileSize": t}
                       for n, t in (("ground", 3.5), ("litter", 2.6), ("road", 3.0), ("moss", 2.2))],
            "color": {"r": 1, "g": 1, "b": 1}, "roughness": 0.75, "metallic": 0.0,
        },
    }
    camera = {"SceneTransform": xf(*CAMERA_POS, rx=CAMERA_PITCH, ry=CAMERA_YAW),
              "Camera": {"enabled": True, "fov": 50.0, "nearClip": 0.2, "farClip": 260.0},
              "Script": {"scriptClass": "SampleCameraTourScript",
                         "properties": {"shots": camera_tour()}}}
    haze = [0.48, 0.57, 0.48]
    return {
        "version": 4,
        "settings": {
            "renderPath": "3d", "physicsMode": "none",
            "camera": {"mode": "scene", "node": "Camera"},
            "debugCamera": {"mode": "fly", "enabledOnPlay": False,
                            "yawDeg": CAMERA_YAW, "pitchDeg": -CAMERA_PITCH,
                            "position": {"x": CAMERA_POS[0], "y": CAMERA_POS[1], "z": CAMERA_POS[2]}},
            "render": {
                "skyboxEnabled": False, "iblEnabled": False,
                "clearColor": [0.78, 0.86, 0.70, 1.0],
                "shadowQuality": "high", "shadowDistance": 55.0, "shadowAmbientStrength": 0.5,
                "fogEnabled": True, "fogColor": haze, "fogDensity": 0.017, "fogStart": 9.0,
                "fogHeight": 40.0, "fogHeightFalloff": 0.05,
                "lightShafts": {"intensity": 2.0, "threshold": 0.6, "length": 0.97,
                                "radius": 1.15, "color": [1.0, 0.95, 0.80]},
                "postFx": {"bloomIntensity": 0.35, "bloomThreshold": 0.8, "bloomSpread": 2.0,
                           "contrast": 1.16, "vignette": 0.38},
            },
        },
        "nodes": [
            node("Sun", sun([1.0, 0.92, 0.72], 2.1, *sun_rotation(), True)),
            node("Sky Fill", sun([0.45, 0.62, 0.70], 0.28, 55.0, 30.0, False)),
            node("Camera", camera),
            node("Terrain", terrain, tag=2),
            node("Forest", {"SceneTransform": xf(0, 0, 0)}, vegetation()),
        ],
        "canvas": {"name": "scene", "elements": [title, menu]},
    }


if __name__ == "__main__":
    write_terrain()
    data = scene()
    path = ROM / "scene/scene_appeal_16_komorebi.json"
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")
    print("wrote", path.name, "with", len(data["nodes"][-1]["children"]), "props")
