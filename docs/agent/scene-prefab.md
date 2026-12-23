# Scene & prefab JSON

## Scene file (version 4)

Saved by `api:SceneLoader_SaveToFile` as:

```json
{
  "version": 4,
  "settings": { },
  "nodes": [ ],
  "canvas": { }
}
```

| Key | Role |
|-----|------|
| `version` | Scene format version; saver writes `4` |
| `settings` | Execution + render + camera (below) |
| `nodes` | Root `GameObject` trees (each node via `api:PrefabSerializer`) |
| `canvas` | Scene UI canvas blob (`SceneCanvas_*`) |

### `settings`

From `api:SceneExecutionPolicy` + `api:RenderSettings_ToJson` / parse:

| Field | Values / notes |
|-------|----------------|
| `renderPath` | `"3d"` (default) or `"2d"` — 2D path disables 3D physics policy |
| `physicsMode` | With 3D path: `"3d"` (default) or `"none"`. With 2D path: `"2d"` or `"none"` (default `"none"`) |
| `render` | Nested render settings object |
| `render.frustumCullingEnabled` | bool — main-pass 3D mesh cull |
| `render.shadowCascadeCullingEnabled` | bool — shadow cascade caster cull |
| `render.spriteCullingEnabled` | bool — 2D ortho sprite view-rect cull |
| `render.lodEnabled` | bool (default `true`) — distance-based mesh LOD and `visual.cullDistance` (Play / runtime only) |
| `render.animCullingEnabled` | bool (default `true`) — animated Visuals that no pass (main camera or shadow cascade) drew last frame skip bone sampling / skinning; clip time still advances (Play / runtime only) |
| `render.lightSelectionEnabled` | bool (default `true`) — only 4 lights reach the GPU. With more enabled lights, directional lights first, then point / spot lights by influence at the camera (brightness × range² / (range² + distance²), with hysteresis); `false` uses the first 4 in scene order. Scenes with ≤ 4 lights are unaffected |
| `render.billboardCullingEnabled` | bool (default `true`) — frustum-cull camera-facing / ground-aligned billboards and individual particles at draw time (simulation unaffected) |
| `render.effectCullingEnabled` | bool (default `true`) — skip drawing Effekseer effects whose bounding sphere is outside the camera frustum; they keep simulating |
| `render.effectCullRadius` | number (default `20`, clamped 0.5–500) — assumed bounding radius in world units of every Effekseer effect (effects carry no bounds); multiplied by the effect's largest scale component. Raise it if large effects pop at the screen edge |
| `render.lodBias` | number (default `1`, clamped 0.1–10) — scales distance for LOD choice; >1 switches to lower detail sooner |
| `render.shadowLodOffset` | integer (default `0`, clamped 0–3) — shadow cascade passes draw a mesh this many LOD levels lower than the camera pass (never past the last level, never while `animate` is on); `0` keeps the old behaviour. Needs `lodEnabled` |
| `render.animCullingDebugView` | bool (default `false`) — debug aid: top-down second camera (top left) tinting meshes by result (green / yellow / orange = drawn at L0 / L1 / L2+, blue = shadow caster only, red = frustum culled, magenta = distance culled), with the main camera field of view and cull counters under it. Play / runtime only; textures are not packaged |
| `render.lodDebugLabels` | bool (default `false`) — debug aid: draws a label above every LOD-tracked mesh the camera drew (`L<level> <distance>m <screen height>%`, green / yellow / orange / red for L0–L3; a magenta `CULLED <distance>m > <limit>m` label marks a mesh hidden by its `cullDistance`). Play / runtime only |
| `render.cullDistanceScale` | number (default `1`, clamped 0.1–10) — multiplies every `visual.cullDistance` (`0` / absent stays "never"); >1 keeps objects visible further out, <1 culls sooner. Needs `lodEnabled` |
| `render.shadowDistance` | number (default `0`, clamped 5–1000 when positive) — shadow range in world units; `0` uses the Shadow Quality preset (Low 40 / Medium 70 / High 90). Map size and cascade count still come from the preset |
| `render.shadingPath` | string (default `"forward"`; unknown ids read as `"forward"`) — `"deferred"` draws opaque Visuals into a G-buffer and lights them in one fullscreen pass. Standard shading only: terrain and cloth are not drawn; toon / PBR / Surface FX looks and `alphaCutoff` are ignored. `"compare"` — Play / runtime: the same camera twice, forward left and deferred right, without billboards, particles or Effekseer effects (Edit mode shows deferred) |
| `render.reflection` | object `{enabled, height, resolutionScale}` (defaults `false`, `0`, `0.5`) — planar reflection: one horizontal mirror plane at world Y `height`, drawn at `resolutionScale` (0.1–1) of the viewport. Objects show it through `visual.reflection`. `shadingPath: "forward"` only; nothing is drawn while no active Visual reflects or the camera is below the plane. Costs about one more camera pass (draw calls) |
| `render.gbufferPreview` | bool (default `false`) — `"deferred"` only: shows albedo, world normal and world position down the left third of the screen |
| `render.shadowMode` | string (default `"csm"`; unknown ids read as `"csm"`) — `"csm"` cascaded shadow maps; `"volume"` stencil shadow volumes cast only by Visuals with `"shadowVolume": true` (closed FBX meshes), from the first DirectionalLight with `castShadows`, CSM off; `"none"` no shadows |
| `render.shadowVolumeStrength` | number (default `0.55`, clamped 0–1) — how much a shadow-volume shadow darkens the image (`"volume"` mode only) |
| `render.shadowAmbientStrength` | number (default `0.35`, clamped 0–1) — `"csm"` only: ambient light kept inside a shadow (1 = unaffected, 0 = black); lights without `castShadows` always light the shadow |
| `render.lightShafts` | object — screen-space sun beams from the DirectionalLight that casts shadows: `intensity` (0–10, default `0` = off), `threshold` (0–0.99, default `0.6`; only pixels brighter than this feed the beams), `length` (0–1, default `0.9`), `radius` (0.05–4 viewport heights around the sun, default `0.7`), `color` `[r,g,b]`. Visible only where bright sky / haze is on screen near the sun; scripts' post FX do not change it |
| `render.postFx` | object (`api:post_fx_settings`; every key optional, missing = neutral) — the scene's post-process look, applied on scene load and editor Play stop (a scene without it gets no post FX, whatever the previous scene had). Keys: `bloomIntensity` (0–10, 0 = off), `bloomThreshold` (0–4, default `0.8`), `bloomSpread` (0.1–8, default `1`), `vignette`, `grayscale`, `noise`, `scanline`, `flicker` (0–1), `contrast` (0–4, `0` = off, `1` = neutral), `rgbShift` (0–0.1), `posterize` (0–256), `mosaicBlocks` (0–512). Not drawn in 2D scenes. Scripts change the live look on top with `ScriptApi_PostFX_Set` (v56) |
| `camera.mode` | JSON strings from `PrepareSceneSettings` in `engine/scene/scene_loader.cpp`: `"thirdPerson"`, `"firstPerson"`, or default `"scene"` (→ `api:CameraMode` `SceneCamera`). C++ also has `CameraMode::Intro`; it is **not** a JSON mode string |
| `camera.node` | Preferred scene camera node name |
| `debugCamera` | Same `.cpp` parser: `mode` (`"orbit"` default / `"fly"`), `enabledOnPlay`, `yawDeg`, `pitchDeg`, optional `position` object `{x,y,z}` |

Other `render.*` keys (skybox, fog, shadows, clear color, …) match `api:RenderSettingsData` / `api:RenderSettings_ParseJson`.

## Registered components

Exact type names from `api:SceneLoader_RegisterComponentTypes`:

JSON type names come from each component's `GetTypeName()` (via `REGISTER_COMPONENT` / explicit `Register`):

| JSON type name | C++ type |
|----------------|----------|
| `SceneTransform` | `api:Transform` |
| `BoxCollider` | `api:BoxColliderComponent` |
| `SphereCollider` | `api:SphereColliderComponent` |
| `CapsuleCollider` | `api:CapsuleColliderComponent` |
| `CylinderCollider` | `api:CylinderColliderComponent` |
| `MeshCollider` | `api:MeshColliderComponent` |
| `Rigidbody2D` | `api:Rigidbody2DComponent` |
| `Collider2D` | `api:Collider2DComponent` |
| `SpriteAnimator` | `api:SpriteAnimatorComponent` |
| `SpriteRenderer` | `api:SpriteRendererComponent` |
| `visual` | `api:VisualComponent` |
| `Billboard` | `api:BillboardComponent` |
| `Material` | `api:MaterialComponent` |
| `Rigidbody` | `api:RigidbodyComponent` |
| `Script` | `api:ScriptComponent` (`scriptClass` + optional `properties`) |
| `Collider` | `api:ColliderComponent` (generic; shape variants above preferred) |
| `Effect` | `api:EffectComponent` |
| `DirectionalLight` | directional light component |
| `PointLight` | point light component |
| `SpotLight` | spot light component |
| `Camera` | `api:CameraComponent` |
| `Audio` | `api:AudioComponent` |
| `AudioListener` | `api:AudioListenerComponent` |
| `Terrain` | `api:TerrainComponent` (heightmap terrain, ADR 0011; fields below) |
| `Cloth` | `api:ClothComponent` (mass-spring goal net or sheet, ADR 0012; fields below) |
| `PatrolRoute` | `api:PatrolRouteComponent` (AI patrol route; its points are child nodes) |
| `Waypoint` | `api:WaypointComponent` (one point of the parent's `PatrolRoute`) |

### `Audio` fields

| Key | Default | Meaning |
|-----|---------|---------|
| `clipPath` | `""` | `rom/...wav`. WAV only (no OGG / MP3) |
| `bus` | `"SFX"` | `"BGM"`, `"SFX"` or `"VOICE"` (case-sensitive; anything else reads as `"SFX"`) |
| `volume` | `1` | 0–1, multiplied by the bus and master volumes |
| `loop` | `false` | Repeat until stopped |
| `autoPlay` | `true` | Play on the first update. Set `false` for sounds a script triggers |
| `spatial` | `false` | 3D sound at the object's position, heard by the `AudioListener` |
| `distanceScale` | `20` | Distance scale for `spatial` sounds |

`AudioListener` has no fields.

### `Billboard` fields

Textured quad at the node's world position (`SceneTransform` rotation and scale are ignored). Unlit, alpha-blended (not additive), drawn far to near after the opaque meshes. It is hidden by meshes in front of it but writes no depth, so it never hides billboards or particles behind it, even where its texture is opaque; particles are drawn after all billboards.

| Key | Default | Meaning |
|-----|---------|---------|
| `texture` | `""` | `rom/...` image; empty = white. Texels with alpha below 0.01 are skipped |
| `sizeX`, `sizeY` | `1` | Metres |
| `color` | white | Object `{ "r", "g", "b", "a" }`, multiplied with the texture |
| `rotation` | `0` | Radians: in the quad's plane, or yaw around Y when `groundAligned` |
| `groundAligned` | `false` | `true` = lies flat on the ground instead of facing the camera |
| `enabled` | `true` | |

### Light fields

The node's world position places a point / spot light. Colours are `[r, g, b]` arrays.

| Key | Types | Default | Meaning |
|-----|-------|---------|---------|
| `enabled` | all | `true` | |
| `color`, `intensity` | all | white, `1` | Light colour = `color × intensity` |
| `specColor`, `specPower` | all | white, `32` | Specular colour and power |
| `castShadows` | directional, spot | `true` directional, `false` spot | Spot shadows are not implemented |
| `range` | point, spot | `10` | Metres; light fades linearly to 0 at this distance |
| `attenuation` | point, spot | point `[1, 0.09, 0.032]`, spot `[1, 0, 1]` | `[constant, linear, quadratic]` |
| `innerAngleDeg`, `outerAngleDeg` | spot | `20`, `30` | Full cone angles: full brightness inside inner, none outside outer |

Brightness at distance d = `1 / (constant + linear·d + quadratic·d²) × (1 − d / range)`. The spot default has a strong quadratic term; lower it for a light far from its target.

**Direction:** directional and spot lights shine along the node's local +Z. `rotY` turns first (0 = +Z), then `rotX` pitches about the X axis (90 = straight down). To aim along a unit vector (dx, dy, dz) with no parent rotation: `rotY = asin(dx)`, `rotX = atan2(-dy, dz)`, in degrees.

**Slots:** only 4 lights are used at once. With more enabled, directional lights come first, then point / spot lights ranked by brightness and range as seen from the camera position (not from the lit object). `render.lightSelectionEnabled: false` takes the first 4 in scene order. Disable lights a shot does not need.

### `Terrain` fields

Heightmap terrain (ADR 0011). The node's position places the terrain's (0, 0) corner; rotation and scale are ignored. Missing or wrong-typed keys keep their defaults; numbers are clamped.

| Key | Default | Meaning |
|-----|---------|---------|
| `heightmap` | `""` | `rom/...r16` file: N×N little-endian `uint16`, N = 2ⁿ+1 (33–4097). Empty = flat 129×129 placeholder at height 0 (editor Save Scene writes sculpted ones to `rom/terrain/<scene>_<object>.r16` and fills this in) |
| `sizeX`, `sizeZ` | `256` | Metres along X / Z (1–100000) |
| `heightScale`, `heightOffset` | `100`, `0` | Height = `heightOffset + sample / 65535 × heightScale` |
| `chunkQuads` | `64` | Cells per chunk side (power of two 8–256, fitted to the map) |
| `lodBias` | `1` | Multiplies `render.lodBias`; > 1 = coarser sooner |
| `texture`, `textureTileSize` | `""`, `8` | Layer 0 texture and metres per repeat (kept equal to `layers[0]`; the only layer when `layers` is absent) |
| `layers` | absent | Up to 4 `{ "texture", "tileSize" }` paint layers |
| `splatmap` | absent / `""` | `rom/...splat`: N×N RGBA8 layer weights (R..A = layers 1..4, sum 255), N = 2ⁿ+1, no header; empty = all layer 1. Editor Save Scene writes painted ones to `rom/terrain/<scene>_<object>_splat.splat` |
| `color` `{r,g,b}`, `roughness`, `metallic` | white, `0.9`, `0` | Material (same mapping as `Material`) |
| `castShadows`, `enabled` | `true`, `true` | CSM caster / draw (and collide) at all |
| `collision` | `true` | Static heightfield collider on this object, unless it has its own collider component; makes its rigidbody kinematic |

Shaded by the scene's `render.defaultShader`. Script height queries: `api:ScriptApi_TerrainSampleHeight` (v53).

### `PatrolRoute` and `Waypoint` fields

The points of a `PatrolRoute` are the node's direct children that have a `Waypoint`, in `children` order; each needs a `SceneTransform`. Nothing moves by itself: a script follows the route ([`api/ai.md`](api/ai.md)).

| Component | Key | Default | Meaning |
|-----------|-----|---------|---------|
| `PatrolRoute` | `mode` | `"loop"` | `loop` (last point → first), `pingPong` (back and forth), `once` (stop at the last point). Anything else reads as `loop` |
| `PatrolRoute` | `arriveRadius` | `0.3` | Metres (horizontal) from a point that count as reached, 0.05–50 |
| `Waypoint` | `wait` | `0` | Seconds to pause after arriving, 0–3600 |

### `Cloth` fields

Mass-spring cloth (ADR 0012): a parametric goal net or a flat sheet. The node's world position, rotation Y and scale X place it. It rests in its built shape in Edit mode and is simulated in Play (from rest; pinned edges follow the node; back to rest on Stop). Missing or wrong-typed keys keep their defaults; numbers are clamped.

| Key | Default | Meaning |
|-----|---------|---------|
| `preset` | `"goalNet"` | `goalNet`, or `sheet`: a flat horizontal rectangle centred on the node, `width` (X) × `depth` (Z) at `height` above it (others read as `goalNet`) |
| `depth` | `4` | `sheet` only: size along local Z (0.3–30) |
| `pin` | `"corners"` | `sheet` only: `corners` or `edges` (all four sides) |
| `width`, `height` | `7.32`, `2.44` | Goal mouth in metres (0.5–30, 0.3–10). The goal line is the node's local z = 0; the net extends along local +Z |
| `depthTop`, `depthBottom` | `1`, `2` | Net depth at the crossbar / ground (0–10, 0.1–10) |
| `cellSize` | `0.12` | Spring spacing (0.03–2); grows when the net would exceed 20000 particles |
| `mass` | `6` | Total net mass in kg, spread by area |
| `pinBackTop` | `true` | Pin the back-top row (the stanchion bar) as well as crossbar, posts and ground |
| `stiffness`, `shearStiffness`, `bendStiffness` | `800`, `400`, `50` | Spring constants (N/m); clamped per spring for stability |
| `damping`, `airDrag` | `0.5`, `0.2` | Spring damping (N s/m), air drag (1/s) |
| `wind` `{x,y,z}` | `0,0,0` | Wind velocity (m/s, world) |
| `gravityScale` | `1` | × 9.81 m/s² down (−10–10) |
| `maxStretch`, `stretchIterations`, `substeps` | `1.1`, `2`, `12` | Stretch limit (× rest length), its passes per substep (0–32), substeps per frame (1–32; fewer lets fast balls through) |
| `ground` | `true` | Particles stay above the node's Y |
| `collideBalls`, `ballTag` | `true`, `-1` | In Play (3D physics), active objects with a non-trigger sphere collider and a dynamic `Rigidbody` component (with tag id `ballTag`; -1 = any) hit the net: after the physics step the net sweeps each ball's path and writes back its position and velocity. Contacts never make a ball faster than it came in. Balls should be root objects |
| `texture`, `uvTileSize` | `rom/texture/cloth/goal_net.png`, `0.5` | Net texture (alpha = holes; the default is an engine file in `resources/`) and metres per repeat |
| `alphaCutoff` | `0.5` | Texels with alpha below this are holes (also in the shadow pass) |
| `color` `{r,g,b}`, `roughness` | white, `0.8` | Tint and roughness (Standard lighting) |
| `castShadows`, `enabled` | `true`, `true` | CSM caster / simulate and draw at all |

Scripts put a cloth back to rest (e.g. before each shot of a title-screen loop) with `api:ScriptApi_ClothReset` (v54).

## Prefab formats (`api:PrefabSerializer`)

Node JSON (recursive), from `prefab_serializer.h`:

```json
{
  "name": "EnemyManager",
  "prefabAssetPath": "assets/Prefabs/EnemyManager.prefab.json",
  "components": {
    "SceneTransform": { },
    "visual": { "model": "…", "proxy_model": "…" }
  },
  "children": [ ]
}
```

`visual` LOD fields (optional; absent = no LOD):

```json
"visual": {
  "model": "rom/model/x.fbx",
  "lods": [
    { "model": "rom/model/x_lod1.fbx", "maxDistance": 30 },
    { "model": "rom/model/x_lod2.fbx", "maxDistance": 70 }
  ],
  "cullDistance": 120
}
```

- Level 0 is `model`; `lods[i]` is level `i+1`. Each `maxDistance` is the camera distance at which rendering switches **to** that level (loaded ascending; at most 7 LOD levels). Distance is camera → world-AABB centre of the base mesh, with 5% hysteresis.
- Optional `"lodMode": "screenSize"` (default `"distance"`): each `lods[i]` then uses `screenHeight` (0–1, fraction of the viewport height) instead of `maxDistance`: the level switches **to** that mesh once the object's projected height falls below it (rows load sorted largest first; `0` = never switches). Projected height = largest side of the base mesh's world AABB / (2 · distance · tan(fov/2)), so the switch distance follows the object's size and the camera's vertical FOV (perspective cameras only; orthographic stays on level 0). Hysteresis, `lodBias` and `cullDistance` behave as in distance mode. Both fields are written on save when set.
- Shadow passes use the same level as the main camera pass (unless `render.shadowLodOffset` > 0).
- Ignored while `animate` is `true` (levels > 0 are skipped); `cullDistance` still applies. LOD only applies in Play / runtime, never to `proxy_model` edit view. A missing LOD mesh falls back to level 0.
- LOD meshes should share the base mesh pivot and scale, or the switch will visibly jump.

`visual.alphaCutoff` (0–1, default `0` = opaque) and `visual.translucency` (0–4, default `0`), written only when > 0: foliage cut-out. With `alphaCutoff` > 0 the mesh is two-sided, uses the standard lit shader whatever `shader` says, and texels whose albedo alpha is below the value are holes in the camera and shadow passes; `translucency` adds back-lit glow from directional lights (to the whole model, trunks included).

`visual.vertexColors` (bool, default `false`, written only when `true`): multiply the first vertex colour set of the FBX into the albedo, e.g. for baked light. RGB only (alpha ignored), values above 1 are kept. Off by default because many art packs store masks there. No effect on OBJ files or skinned meshes. Inspector: **Vertex Colors** toggle.

`visual.emission` (`[r, g, b]`, default `[0, 0, 0]`, written only when a channel is > 0; each clamped 0–10): glow added to the lit colour whatever the lights and ambient are; values above 1 feed bloom more. One flat colour for the whole mesh unless `emissionMap` is set. It lights nothing else. With `shader: "surface_fx"` it is multiplied by `emission_strength`. Inspector: **Glow**.

`visual.emissionMap` (string `rom/...` texture path, default none): multiplied by `emission` with the mesh UVs, so only the bright parts of the texture shine (black = no glow), e.g. sign letters or lit windows. With a map and no `emission` key the colour is white; `[0, 0, 0]` turns the glow off. A map that cannot be loaded gives no glow and one log line. `surface_fx` ignores the map. Inspector: **Glow Map** (choosing one sets a black Glow to white).

`visual.reflection` (0–1, default `0`) and `visual.reflectionBlur` (0–1, default `0.3`; written only with `reflection` > 0): how strongly the object shows the scene's planar reflection (`render.reflection`), e.g. wet asphalt or a polished floor. Only parts that face up and lie within about 0.5 m of `render.reflection.height` reflect; the effect is stronger at grazing angles, and the `Material` normal map bends the image. Shaders: Standard, PBR, Toon. Models, sky, terrain, cloth, billboards and particles are reflected; Effekseer effects and stencil shadow volumes are not. Slopes and walls cannot reflect. Inspector: **Reflect**, **Blur**.

`visual.shadowVolume` (bool, default `false`, written only when `true`): cast a stencil shadow volume when `render.shadowMode` is `"volume"`. The mesh must be a closed (watertight) FBX: vertices split for UV / normal seams are welded by position, but any open or non-manifold edge makes the engine log `[ShadowVolume] <model>: mesh is not closed` once and skip the object. OBJ models cannot cast. The volume uses the base mesh (no LOD, no camera-frustum cull) and follows GPU / CPU skinning. The engine tool `tools/shadow_volume_asset_check.cpp` (arguments: engine root, content project folder) checks that a project's casters are closed.

`visual.rootMotion` (string, default `"clip"`, written only as `"inPlace"`): `"inPlace"` keeps every clip's root bone over the object's origin horizontally (its height still animates), so a run or jog clip plays on the spot and a script moves the object (`api:ScriptApi_Visual_GetClipRootDelta` gives the clip's travel). Unknown values read as `"clip"`. Inspector: **In Place** toggle (needs **Animate**).

**Clip names are shared by every Visual that uses the same `model`**, not per object. The first FBX loaded under a name wins, and it stays loaded until the game exits, including across scene changes. A second Visual mapping `"idle"` to a different file plays the first one. Give different files different names (e.g. `idle`, `freeIdle`); the engine logs `[Visual] clip ... is ignored` when two files claim one name.

Files written by `api:PrefabSerializer` `SaveToFile` use the scene-style wrapper:

```json
{ "version": 4, "nodes": [ { /* node JSON */ } ] }
```

`Load` / `Deserialize` still accept older bare-node prefab files.

Runtime spawn/destroy from scripts: `api:ScriptApi_PrefabInstantiate`, `api:ScriptApi_PrefabDestroy`.

## Bridge scenarios

Automated bridge plans: [`../schemas/runtime_bridge_scenario.v1.schema.json`](../schemas/runtime_bridge_scenario.v1.schema.json). Ops guide: engine `docs/RUNTIME_TEST_BRIDGE.md` (condensed: [`testing-bridge.md`](testing-bridge.md)).
