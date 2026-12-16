#!/usr/bin/env python3
"""Generate the sakura (cherry blossom trail) showcase scene.

Writes:
  testbed/rom/terrain/sakura.r16 / .splat     257 x 257 heightmap and layer weights
  testbed/rom/scene/scene_appeal_17_sakura.json

Assets come from tools/gen_sakura_textures.py and tools/convert_sakura_tree.py
(see testbed/rom/model/sakura/CREDITS.md).

Run from the repo root:  python3 tools/gen_sakura_scene.py
"""
import json
import math
import random
import struct
from pathlib import Path

from gen_komorebi_scene import node, smoothstep, wobble, xf

ROOT = Path(__file__).resolve().parents[1]
ROM = ROOT / "testbed/rom"

RES = 257
SIZE = 192.0
ORIGIN_X, ORIGIN_Z = -96.0, -40.0
HEIGHT_SCALE, HEIGHT_OFFSET = 8.0, -4.0
ROAD_HALF = 2.7
ROW_X = 5.1            # trunk distance from the road centre
TREE_SPACING = 5.4
FIRST_Z, LAST_Z = -14.0, 96.0

SUN_AZIMUTH, SUN_ELEVATION = 58.0, 38.0


def road_x(z):
    """Straight trail that bends gently left far away."""
    return -max(z - 48.0, 0.0) ** 2 * 0.0045


def height(x, z):
    """A raised bank: flat road and verges, falling to the fields beyond the trees."""
    d = abs(x - road_x(z))
    return -2.2 * smoothstep(7.0, 14.0, d) + 0.12 * wobble(x, z) * smoothstep(ROAD_HALF, ROAD_HALF + 1.5, d)


def write_terrain():
    cell = SIZE / (RES - 1)
    heights, splat = [], bytearray()
    for zi in range(RES):
        for xi in range(RES):
            x, z = ORIGIN_X + xi * cell, ORIGIN_Z + zi * cell
            t = (height(x, z) - HEIGHT_OFFSET) / HEIGHT_SCALE
            heights.append(int(round(min(max(t, 0.0), 1.0) * 65535)))
            d = abs(x - road_x(z))
            edge = d + 0.12 * wobble(x * 3, z * 3) - ROAD_HALF
            road = 1.0 - smoothstep(-0.2, 0.25, edge)
            # Petals pile up along both edges of the asphalt.
            drift = road * smoothstep(-1.3, -0.25, edge) * (0.55 + 0.45 * smoothstep(-0.6, 0.8, wobble(x * 2, z)))
            road -= drift
            rest = 1.0 - road - drift
            meadow = rest * smoothstep(-0.3, 0.9, wobble(x * 1.4, z * 1.1))
            w = [rest - meadow, road, drift, meadow]
            q = [int(255 * max(v, 0.0) / sum(w)) for v in w]
            q[0] += 255 - sum(q)
            splat += bytes(q)
    (ROM / "terrain/sakura.r16").write_bytes(struct.pack("<%dH" % len(heights), *heights))
    (ROM / "terrain/sakura.splat").write_bytes(bytes(splat))


def tree(model, x, z, rng, scale, lean):
    """A cherry tree leaning `lean` degrees towards the road."""
    yaw = rng.uniform(0, 360)
    toward = -1.0 if x > road_x(z) else 1.0
    lx, lz = toward * lean, rng.uniform(-4.0, 4.0)
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    visual = {"model": "rom/model/sakura/%s.fbx" % model, "animate": False,
              "alphaCutoff": 0.1, "translucency": 0.55}
    if model != "sakura_far":
        visual["lodMode"] = "distance"
        visual["lods"] = [{"model": "rom/model/sakura/sakura_far.fbx", "maxDistance": 48.0}]
    return node(model, {"SceneTransform": xf(x, height(x, z) - 0.12, z, lx * s + lz * c, yaw,
                                             -lx * c + lz * s, scale),
                        "visual": visual})


def trees():
    rng = random.Random(403)
    out = []
    # The two rows that make the tunnel.
    for side in (-1, 1):
        z = FIRST_Z + (0.0 if side < 0 else TREE_SPACING * 0.4)
        while z < LAST_Z:
            x = road_x(z) + side * (ROW_X + rng.uniform(-0.25, 0.45))
            out.append(tree("sakura_a", x, z, rng,
                            rng.uniform(1.05, 1.28), rng.uniform(5.0, 11.0)))
            z += TREE_SPACING + rng.uniform(-0.7, 0.7)
    # A looser second row behind, then scattered crowns out to the horizon.
    for side in (-1, 1):
        z = FIRST_Z + 3.0
        while z < LAST_Z + 10.0:
            x = road_x(z) + side * rng.uniform(10.5, 13.5)
            out.append(tree("sakura_far", x, z, rng, rng.uniform(0.75, 1.0), rng.uniform(-3.0, 6.0)))
            z += 9.5 + rng.uniform(-1.5, 1.5)
        for _ in range(16):
            z = rng.uniform(0.0, 135.0)
            x = road_x(z) + side * rng.uniform(26.0, 60.0)
            out.append(tree("sakura_far", x, z, rng, rng.uniform(0.6, 1.0), 0.0))
    # Close the far end of the tunnel.
    for i in range(9):
        z = LAST_Z + 12.0 + rng.uniform(-5.0, 9.0)
        out.append(tree("sakura_far", road_x(LAST_Z) + (i - 4) * 6.0, z, rng, rng.uniform(0.9, 1.15), 0.0))
    return out


def grass():
    rng = random.Random(77)
    out = []
    z = -10.0
    while z < 46.0:
        for side in (-1, 1):
            for lo, hi, count in ((-0.05, 0.5, 3), (0.5, 3.2, 4)):
                for _ in range(count):
                    gz = z + rng.uniform(-0.3, 0.3)
                    x = road_x(gz) + side * (ROAD_HALF + rng.uniform(lo, hi))
                    model = rng.choice(("grass_a", "grass_b"))
                    out.append(node(model, {
                        "SceneTransform": xf(x, height(x, gz) - 0.02, gz, 0, rng.uniform(0, 360), 0,
                                             rng.uniform(0.8, 1.5)),
                        "visual": {"model": "rom/model/sakura/%s.fbx" % model, "animate": False,
                                   "alphaCutoff": 0.4, "translucency": 0.5, "cullDistance": 38.0},
                    }))
        z += 0.55
    return out


def petals():
    """Drifting petals: emitters hung in the canopy along the trail."""
    out = []
    for i, z in enumerate((2.0, 12.0, 22.0, 33.0, 45.0)):
        out.append(node("Petals%d" % i, {
            "SceneTransform": xf(road_x(z), 4.6, z),
            "Script": {"scriptClass": "SampleParticleEmitterScript", "properties": {
                "emissionRate": 55.0, "lifetime": 9.0, "startSpeed": 0.45, "startSize": 0.13,
                "boxX": 4.2, "boxY": 1.4, "boxZ": 6.0, "gravity": 0.012, "maxParticles": 512,
                "colorR": 1.0, "colorG": 0.93, "colorB": 0.96, "endSizeScale": 1.0,
                "alphaBlend": 1, "texture": "rom/model/sakura/petal.png"}},
        }))
    return out


def camera_tour():
    """The film SampleCameraTourScript plays: (seconds, [(eye, look-at), ...]) per shot."""
    shots = (
        # Walk into the tunnel: the postcard view.
        (14, [((0.0, 1.75, -6.0), (0.0, 2.9, 30)), ((0.1, 1.7, 2.0), (-0.1, 2.8, 36)),
              ((0.0, 1.65, 10.0), (-0.3, 2.7, 44))]),
        # Skim over the fallen petals.
        (9, [((1.6, 0.28, 3.0), (-0.6, 0.9, 16)), ((0.8, 0.34, 8.0), (-0.4, 1.0, 22)),
             ((0.0, 0.42, 13.0), (0.0, 1.3, 30))]),
        # Tilt from a trunk up into the blossom.
        (10, [((0.8, 1.0, 10.0), (-4.8, 1.4, 17)), ((0.4, 1.3, 11.5), (-4.0, 3.8, 21)),
              ((0.0, 1.6, 13.0), (-1.0, 7.0, 25))]),
        # Track past the trunks.
        (10, [((0.9, 1.2, 6.0), (-5.0, 1.9, 13)), ((0.7, 1.25, 14.0), (-5.0, 2.2, 21)),
              ((0.5, 1.3, 22.0), (-5.0, 2.5, 29))]),
        # Crane up through the arch.
        (11, [((0.0, 1.3, 16.0), (0.0, 2.0, 40)), ((-0.2, 2.0, 21.0), (-0.3, 2.9, 48)),
              ((-0.5, 2.6, 27.0), (-1.6, 3.2, 58))]),
    )
    return [{"duration": seconds, "keys": [{"eye": list(e), "look": list(l)} for e, l in keys]}
            for seconds, keys in shots]


def light(color, intensity, pitch, yaw, shadows):
    return {"SceneTransform": xf(0, 20, 0, rx=pitch, ry=yaw),
            "DirectionalLight": {"enabled": True, "color": color, "intensity": intensity,
                                 "specColor": [0, 0, 0], "specPower": 16, "castShadows": shadows}}


def sun_rotation():
    """(rotX, rotY) that make the light shine from SUN_AZIMUTH / SUN_ELEVATION."""
    az, el = math.radians(SUN_AZIMUTH), math.radians(SUN_ELEVATION)
    pitch = -math.atan2(math.sin(el), math.cos(az) * math.cos(el))
    yaw = math.pi + math.asin(math.sin(az) * math.cos(el))
    return math.degrees(pitch), math.degrees(yaw)


def canvas():
    font = {"charHeight": 32, "charWidth": 32, "charsPerRow": 16,
            "texture": "builtin:font/IBMPlexMono-Regular.ttf"}
    white = {"r": 1, "g": 1, "b": 1, "a": 1}
    title = {"alignment": "CENTER", "anchor": "CENTER", "characterSpacing": 40.8,
             "color": {"r": 0.45, "g": 0.2, "b": 0.32, "a": 1}, "font": font, "fontSize": 2.4,
             "name": "Title", "position": {"x": 0, "y": 470}, "text": "17  SAKURA",
             "type": "text", "visible": True}
    menu = {"anchor": "CENTER", "color": {"r": 0.62, "g": 0.34, "b": 0.5, "a": 1}, "font": font,
            "hoverColor": {"r": 0.78, "g": 0.46, "b": 0.64, "a": 1},
            "pressedColor": {"r": 0.5, "g": 0.26, "b": 0.4, "a": 1}, "name": "MenuButton",
            "onClick": {"play": True, "scene": "scene_sample_menu.json", "script": "LoadScene"},
            "position": {"x": 750, "y": -510}, "size": {"width": 170, "height": 52},
            "text": "< MENU", "textColor": white, "textHoverColor": white, "textScale": 0.9,
            "type": "button", "visible": True}
    return {"name": "scene", "elements": [title, menu]}


def scene():
    terrain = {
        "SceneTransform": xf(ORIGIN_X, 0, ORIGIN_Z),
        "Terrain": {
            "enabled": True, "collision": False, "castShadows": False,
            "heightmap": "rom/terrain/sakura.r16", "splatmap": "rom/terrain/sakura.splat",
            "sizeX": SIZE, "sizeZ": SIZE, "heightScale": HEIGHT_SCALE,
            "heightOffset": HEIGHT_OFFSET, "chunkQuads": 32, "lodBias": 2.0,
            "layers": [{"texture": "rom/texture/terrain/sakura_%s.jpg" % n, "tileSize": t}
                       for n, t in (("grass", 2.6), ("road", 3.2), ("drift", 2.4), ("meadow", 3.1))],
            "color": {"r": 1, "g": 1, "b": 1}, "roughness": 0.9, "metallic": 0.0,
        },
    }
    camera = {"SceneTransform": xf(0.0, 1.75, -6.0, rx=-2.0),
              "Camera": {"enabled": True, "fov": 48.0, "nearClip": 0.15, "farClip": 320.0},
              "Script": {"scriptClass": "SampleCameraTourScript",
                         "properties": {"shots": camera_tour(), "sway": 0.012}}}
    haze = [0.87, 0.82, 0.88]
    return {
        "version": 4,
        "settings": {
            "renderPath": "3d", "physicsMode": "none",
            "camera": {"mode": "scene", "node": "Camera"},
            "debugCamera": {"mode": "fly", "enabledOnPlay": False, "yawDeg": 0.0, "pitchDeg": 2.0,
                            "position": {"x": 0.0, "y": 1.75, "z": -6.0}},
            "render": {
                "skyboxEnabled": False, "iblEnabled": False,
                "clearColor": haze + [1.0],
                "shadowQuality": "high", "shadowDistance": 60.0, "shadowAmbientStrength": 1.0,
                "shadowLodOffset": 1,
                "fogEnabled": True, "fogColor": haze, "fogDensity": 0.011, "fogStart": 16.0,
                "fogHeight": 60.0, "fogHeightFalloff": 0.05,
                "lightShafts": {"intensity": 0.0},
                "postFx": {"bloomIntensity": 0.18, "bloomThreshold": 0.88, "bloomSpread": 2.0,
                           "contrast": 1.03, "vignette": 0.16},
            },
        },
        "nodes": [
            node("Sun", light([1.0, 0.92, 0.82], 1.0, *sun_rotation(), True)),
            node("Bounce Fill", light([1.0, 0.86, 0.87], 0.48, -55.0, 15.0, False)),
            node("Front Fill", light([1.0, 0.94, 0.93], 0.18, 12.0, -20.0, False)),
            node("Sky Fill", light([1.0, 0.91, 0.9], 0.3, 75.0, 40.0, False)),
            node("Camera", camera),
            node("Terrain", terrain, tag=2),
            node("Cherry Trees", {"SceneTransform": xf(0, 0, 0)}, trees()),
            node("Grass", {"SceneTransform": xf(0, 0, 0)}, grass()),
            node("Petals", {"SceneTransform": xf(0, 0, 0)}, petals()),
        ],
        "canvas": canvas(),
    }


if __name__ == "__main__":
    write_terrain()
    data = scene()
    path = ROM / "scene/scene_appeal_17_sakura.json"
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8", newline="\n")
    print("wrote", path.name, "with", len(data["nodes"][6]["children"]), "trees,",
          len(data["nodes"][7]["children"]), "grass tufts")
