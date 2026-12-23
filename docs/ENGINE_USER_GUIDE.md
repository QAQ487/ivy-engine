# Ivy Engine — User Guide

A practical guide for humans: how to open the project, build scenes, attach components, write scripts, and ship a playable build. This is the one hand-written doc for people; AI agents read [`AGENTS.md`](../AGENTS.md) instead.

The repo ships a **minimal sample pack** (the in-repo `testbed/` project) instead of a full game. Use those scenes as a starting point.

If you need every function signature, use [`ENGINE_API_REFERENCE.md`](ENGINE_API_REFERENCE.md).  
AI agents in a separate game repo: give them [`docs/agent/`](agent/README.md) (export with `tools/export_agent_docs.py`).

---

## Table of contents

1. [What you are working with](#1-what-you-are-working-with)
2. [Get running in 15 minutes](#2-get-running-in-15-minutes)
3. [Mental model](#3-mental-model)
4. [Editor tour](#4-editor-tour)
5. [Where content lives (`rom/`)](#5-where-content-lives-rom)
6. [Scenes and objects](#6-scenes-and-objects)
7. [Components (what to attach)](#7-components-what-to-attach)
8. [Prefabs](#8-prefabs)
9. [Writing gameplay scripts](#9-writing-gameplay-scripts)
10. [Physics and collision](#10-physics-and-collision)
11. [Cameras](#11-cameras)
12. [Look: lighting, skybox, shaders](#12-look-lighting-skybox-shaders)
13. [UI](#13-ui)
14. [Audio](#14-audio)
15. [VFX: effects, particles, billboards](#15-vfx-effects-particles-billboards)
16. [Input](#16-input)
17. [Play mode, hot reload, shipping](#17-play-mode-hot-reload-shipping)
18. [Common recipes](#18-common-recipes)
19. [Troubleshooting](#19-troubleshooting)
20. [Projects (New / Open / Save)](#20-projects-new--open--save)
21. [External content projects](#21-external-content-projects)

---

## 1. What you are working with

**Ivy Engine** is a Windows / Direct3D 11 game engine with:

- A **scene graph** of `GameObject` nodes
- **Components** serialized to JSON (transform, mesh, lights, colliders, scripts, …)
- An **ImGui editor** for placing content and pressing Play
- **C++ scripts** compiled into `GameScripts.dll` (hot-reloadable)
- A separate **runtime** executable for play without the editor

You do not write a new engine every time you make a game. You:

1. Put assets under `rom/`
2. Build scenes / prefabs (editor or JSON)
3. Write scripts in `game/scripts/`
4. Press Play in the editor, or run `IvyEngineRuntime`

### The three Visual Studio projects

| Project | Where | What it is |
|---------|-------|------------|
| **IvyEngine** | `IvyEngine.sln` | Editor + development app. This is what you run day to day. |
| **IvyEngineRuntime** | `IvyEngine.sln` | Player build without editor UI (`GAME_RUNTIME`). |
| **GameScripts** | Your content project's `<Name>.sln` | Your game logic DLL. Rebuild this when you change scripts. |

Open `IvyEngine.sln` in Visual Studio 2026 (toolset `v145`, x64 Debug or Release).

---

## 2. Get running in 15 minutes

### Prerequisites

- Visual Studio 2026 with the C++ desktop workload (the projects use toolset `v145` and C++20)
- Windows 10/11 x64
- This repository checked out with `libraries/` present (FBX, Effekseer, ImGui, Box2D, etc.)

### Build and run

1. Open `IvyEngine.sln`.
2. Set configuration to **Debug | x64** (or Release | x64).
3. Build **IvyEngine** (shaders compile as part of the build).
4. Set **IvyEngine** as the startup project and run it (F5).
5. When you have a content project with scripts, build its **GameScripts** from that project's own `.sln` (see [§21](#21-external-content-projects)).

You should get a window (design size **1920×1080**). The editor opens a **content project** (folder with `rom/` and `project.json`). Startup prefers:

1. The first **Recent Projects** entry that still has a `rom/` folder
2. Otherwise, a **Debug** build opens the in-repo [`testbed/`](../testbed) project. Release does not. The build output folder also contains `rom/` and is not auto-opened.
3. The scene comes from that project's `project.json` → `lastOpenedScene` (fallback: `defaultScene` / `rom/scene/default_scene.txt`)

`testbed/project.json` points at `scene_sample_menu.json`. Use **File → Save Project** or **Edit → Project Settings → Scenes** to change defaults. See [§20 Projects](#20-projects-new--open--save).

### Try the sample pack

1. Run **IvyEngine**. If a recent external project opens instead, use **File → Open Testbed**. With no recent project, a Debug build opens `testbed/` on its own.
2. The startup scene is the sample menu inside `testbed/rom/scene/`. Its buttons load the terrain demo and the 2D sprite sample; the 2D physics and top-down scenes are in the same folder. The feature showcase scenes (`scene_appeal_*.json`: cloth, terrain, hot reload, culling / LOD, shadows, animation, test bridge and more) are in a separate content project, `ivy-engine-showcase-scene`, not in the testbed.
3. Press **F2** (or the toolbar Play button) and click **Terrain** in the menu to load `scene_terrain_demo.json`.
4. Move with **WASD** / left stick (the character always faces where the camera looks: **W** forward, **D** right, **S** back, **A** left), turn the camera and character with the **mouse** / right stick, **Space** to jump; the cursor is hidden while playing (**F6** toggles it). The testbed has no `GameScripts` of its own: script-driven behavior only runs when a script DLL that contains those classes is loaded. The Debug editor and Debug runtime host additionally compile in `SamplePlayerScript` (WASD / jump / third-person camera) `SampleSpinScript` (spinning objects), `SampleShootBallScript` (the shots in the cloth goal demo), `SampleDropperScript` (drops a body again every `interval` seconds), `SampleOscillateScript` (swings an object such as a camera back and forth), `SamplePatrolScript` (walks an object along a patrol route), `SampleAutoAnimScript` (cycles animation clips, optionally in slow motion), `SamplePostFxScript` (steps through post-processing looks), `SampleSweep2DScript` (moves a kinematic 2D body) and `SampleHudScript` (animates two canvas bars), so the testbed and `ivy-engine-showcase-scene` demo scenes work without any script build; a Release build leaves them still. Reference scripts live in `samples/scripts/`.
5. Press **F2** again to stop Play mode.

### Keys to remember

| Key | Action |
|-----|--------|
| **F2** | Play / stop inside the editor viewport (editor panels stay visible) |
| **F3** | Play / stop fullscreen (16:9 letterboxed in the whole window) |
| **F1** | Toggle debug camera (Maya-style orbit / fly) |
| **F6** | Show / hide the mouse cursor while playing |
| **F7** | Cycle time scale |
| **F8** | Job-system debug overlay |
| **F11** | Collision visualizer (3D and 2D colliders) |
| **F12** | Step one frame |
| **Ctrl+S** / **Ctrl+Shift+S** | Save Scene / Save Project |
| **Ctrl+Z** / **Ctrl+Y** | Undo / Redo |

F1 and F6–F12 are editor-build debug keys; a shipped game never sees them.

---

## 3. Mental model

Think in four layers:

```text
Scene JSON  →  GameObject tree  →  Components  →  Scripts (DLL)
```

### GameObject

Every thing in the world is a `GameObject`:

- Has a **name**, optional **tag** (from the project tag list — see [Tags](#tags))
- Has **position / rotation / scale** (legacy fields + `SceneTransform` component)
- Can have **children** (hierarchy)
- Can have a **rigidbody** and a **collider**
- Can hold any number of **components**

Inactive objects (`SetActive(false)`) skip update and draw.

### Tags

Tags are a **project-wide name list**, not only a fixed C++ enum.

- Built-in names (`NONE`, `PLAYER`, `ENEMY`, `GROUND`, …) keep stable indices that match `enum class Tag` in code.
- You can **add custom tags** in the inspector (Tag list → **New**). They are appended after the builtins.
- The list is stored in `rom/tags.json` and reloads when you open a project or load a scene.
- **Deleting a custom tag** remaps objects in the open scene: that tag → `NONE`, and higher custom ids shift down. Built-ins cannot be deleted.
- Collision ignore lists use the same ids and are remapped the same way.

In scene JSON, `"tag"` is an integer index into this list (0 = `NONE`).

### Components

Components are small data + behavior packs attached to an object. Important ones:

| JSON name | Role |
|-----------|------|
| `SceneTransform` | Local position, rotation (degrees), scale |
| `visual` | FBX/OBJ model, animations, shader |
| `Material` | Color, roughness, metallic, toon params |
| `BoxCollider` / `SphereCollider` / `CapsuleCollider` / `CylinderCollider` / `MeshCollider` | 3D collision shape (one per object) |
| `Rigidbody` | Gravity, mass, drag, kinematic flag (JSON-authored physics body) |
| `Script` | Your C++ class by name (`scriptClass`) |
| `Billboard` | Always-facing sprite in 3D |
| `Terrain` | Heightmap ground (hills and valleys from an `.r16` file) |
| `Cloth` | Simulated cloth (a goal net or a flat sheet) that sags and moves in Play |
| `PatrolRoute` / `Waypoint` | A route for guards and other movers: the waypoints are its child objects |
| `Effect` | Effekseer effect on the node |
| `Camera` | Scene camera |
| `Audio` | Play one WAV clip on this node (bus, loop, spatial 3D) |
| `AudioListener` | Mark this node as the 3D ear (usually on the active camera) |
| `DirectionalLight` / `PointLight` / `SpotLight` | Lights |
| `SpriteRenderer` / `SpriteAnimator` / `Rigidbody2D` / `Collider2D` | 2D sprites, sprite animation, 2D physics |

Names are **case-sensitive**. Use exactly these strings in JSON.

### Scripts

Scripts are **not** engine code. They live in `game/scripts/`, compile to `GameScripts.dll`, and attach via a `Script` component:

```json
"Script": {
  "scriptClass": "SampleSpinScript"
}
```

On Play, the engine creates your class, deserializes properties, then calls:

1. `OnCreate(self)`
2. `OnUpdate(self, dt)` every frame
3. `OnDestroy(self)` when torn down

### Editor vs Play vs Runtime

| Mode | What happens |
|------|----------------|
| **Edit** | Place objects, tweak properties, save scenes. Scripts usually idle. |
| **Play (F2 / F3)** | Scene runs with physics, scripts, cameras. Stop restores edit state. |
| **IvyEngineRuntime** | No editor panels; loads default scene and plays. |

---

## 4. Editor tour

The editor UI is always visible in Edit mode. Panels dock around a central game viewport.

Typical panels and workflows:

1. **Hierarchy** — select objects, expand children, drag to reparent, drop prefabs.
2. **Properties** — edit transform, components, script fields, and **tags** (pick / add / delete custom). **Add** (bottom) opens a searchable, grouped component list that hides components the object already has.
   - The panel always fits its width (no horizontal scrolling). Rows show an icon and a short word; on a narrow panel only the icon. **Hover any icon** for its name and a short description; a yellow ⚠ icon explains a problem, a blue ⓘ icon gives a tip.
   - Each component has a collapsible header with a colored accent (blue transform, green render, amber light, violet camera, orange physics, pink audio, cyan script, magenta effect). The header's toggle turns components with an `enabled` field on / off; its ⋮ menu (or right-click) has **Reset** (defaults, undoable), **Copy JSON** and **Remove**. The Transform menu also holds the mouse-wheel step.
   - Vector fields use red / green / blue **X / Y / Z** chips; click a chip to reset that axis (0, or 1 for scale). On a narrow panel the axes stack one per line.
   - Booleans are icon toggle buttons (highlighted = on). Asset fields accept a drag from the Asset Browser and have an ✕ to clear.
   - The bottom row saves the object as a prefab or deletes it.
3. **Asset Browser (project / prefab browser)** — indexes the open project’s `rom/` and `game/scripts/`. Folder tree + breadcrumb navigate; **Refresh** and **Search** filter the current folder. **Grid / List** toggles the right-hand view; in Grid, a **Tile** size slider (64–160) scales icons. Grid names wrap up to two lines and ellipsize when still too long; hover shows the full file name and `rom/`-relative path; the status line at the bottom shows the selected asset’s name and path. List view is one row per asset (icon + full name, single-line ellipsis only if the panel is narrower than the name). Drag-drop (`ASSET_PATH` / `ASSET_PREFAB`), double-click, and right-click menus (including **Set as > Skybox** for eligible cubemaps) work in both views. View mode and tile size are stored in `project.json` → `editor` and `rom/editor/ui_prefs.json`.
4. **Console** — engine log output (`dout` / debug writes) in a dockable panel, with selection and copy.
5. **Viewport** — game view in the docking central node (fixed **16:9** letterbox/pillarbox; see below); transform gizmo and selection wireframe.
6. **Toolbar** — Play / Stop (F2 viewport / F3 fullscreen), edit mode, and three reload lights on the right: **Scene JSON**, **Content**, **Script DLL** (see [Hot reload](#hot-reload)).
7. **UI edit mode** — switch edit mode to place canvas elements on screen.

### Menus

| Menu | Contents |
|------|----------|
| **File** | New Scene, Save Scene, Clear Scene · New / Open Project, Open Testbed, Recent Projects, Close Project, Save Project · Build Current Project · Exit |
| **Edit** | Undo / Redo · **Project Settings…** · **Preferences…** |
| **GameObject** | Create Empty, 3D Object (primitives), Camera / Debug Camera, Light (Directional / Point / Spot), UI (Button / Text / Sprite / Bar) |
| **View** | Show Grid, Show Gizmos, Show UI Overlay, 2D View, Show FPS When Playing, Collision Visualizer (F11) |
| **Window** | Hierarchy, Properties, Asset Browser, Console, Project Settings, Preferences, PostFX Showcase, Reset Layout |

**Project Settings** (saved with the project) has pages **Rendering** (skybox, fog, shadows, culling, 2D scene / physics toggles), **Physics** (gravity), **Audio** (bus volumes, UI click sound), **Scenes** (default scene) and **Build** (playable package output folder and configuration).

**Preferences** (per project, saved immediately to `rom/editor/ui_prefs.json`) has **Appearance**: UI Scale (100–200 %, multiplied once by the monitor DPI), UI Style (`Trellis` / `Hollow Soft`) and Color Scheme (`Ivy`, `Ivy Dark`, `Classic Dark`, `Neutral Gray`, `Light`).

### Viewport aspect ratio

The editor game viewport is the largest centered **16:9** rectangle inside the ImGui docking central node (passthrough: the D3D scene shows through the game rect; panels dock around the node). Unused gutters are solid black letterbox/pillarbox bars — the image is never stretched. There is no aspect menu or render-setting toggle.

Play mode uses the same 16:9 contract (F2 inside the central node; F3 letterboxed in the full window). Cameras, shadows, picking, gizmos, and UI hit-testing use that rectangle’s width÷height. The shipped runtime (non-editor) still uses the full backbuffer.

The dock layout persists per content project at `rom/editor/imgui_layout.ini`. **Window → Reset Layout** restores the default: Hierarchy left, Properties right, Asset Browser and Console tabbed at the bottom (Asset Browser in front).

### Camera modes in the editor

The editor can drive different camera behaviors (third-person, scene camera node, intro). You can also use **F1** debug camera:

- **Orbit:** Alt + LMB orbit, Alt + MMB pan, Alt + RMB / wheel dolly
- **Fly:** RMB + WASD (+ Shift boost), mouse look

### Saving work

- **Save Scene** (Ctrl+S) — writes the current scene JSON under `rom/scene/`.
- **Save Project** (Ctrl+Shift+S) — saves the scene **and** writes `project.json` (last opened scene, default scene, UI scale / style preset / color scheme, Asset Browser view mode / tile size). Unsaved scene changes still warn before load/exit/project switch. Asset Browser and appearance prefs also update `rom/editor/ui_prefs.json` immediately when changed.

---

## 5. Where content lives (`rom/`)

| Path | Put here |
|------|----------|
| `project.json` | Project name, last/default scene, editor prefs (at project root) |
| `rom/scene/*.json` | Full scenes |
| `rom/scene/default_scene.txt` | Default / play startup scene file name (kept in sync with `project.json`) |
| `rom/tags.json` | Project tag name list (builtins + custom) |
| `rom/prefabs/*.json` | Reusable object templates |
| `rom/model/` | FBX / OBJ meshes and anims |
| `rom/texture/` | Albedo, UI, fonts, sky DDS, etc. |
| `rom/audio/` | WAV (and similar) for BGM / SFX |
| `rom/effect/` | Effekseer effect files |
| `rom/font/` | Font-related assets if used |
| `rom/editor/` | Editor dock layout and UI prefs for this project (generated) |
| `rom/skybox/cache/` | Cooked panorama skyboxes / IBL (generated; do not edit) |

Paths in JSON are relative to the project root, like:

```text
rom/model/object/Box_Green.fbx
rom/texture/UI/title/Main menu_bg.png
```

**Engine defaults** — shaders, editor and UI fonts, branding, primitive models, the default skybox and IBL — live in the engine repo's `resources/` folder (copied beside the exe). When a `rom/<path>` file does not exist in your project, the engine reads `resources/<path>` instead. So `rom/shader/...` or `rom/font/...` work without copying anything; put a file at the same `rom/` path in your project to override a default. The engine **never writes** into `resources/`: scenes, prefs, tags and new assets always go to your project's `rom/`.

Keep assets inside `rom/` so editor, runtime, and deploy layouts stay consistent.

---

## 6. Scenes and objects

### Scene file shape (version 4)

A scene is a JSON document roughly like:

```json
{
  "version": 4,
  "settings": {
    "render": {
      "skyboxEnabled": true,
      "clearColor": { "r": 0.69, "g": 0.77, "b": 0.87, "a": 1.0 }
    }
  },
  "nodes": [
    {
      "name": "Sun",
      "tag": 0,
      "components": { },
      "children": []
    }
  ],
  "canvas": { }
}
```

- **`nodes`** — root GameObjects (and their child trees)
- **`settings.render`** — skybox, clear color, default shader, shadows, fog
- **`canvas`** — 2D UI for that scene

### Adding an object (recommended path)

1. Create or open a prefab (see [Prefabs](#8-prefabs)).
2. Place it from the prefab browser, **or** paste a node into `nodes` with a `prefabAssetPath`.
3. Adjust transform in the inspector.
4. Save the scene.
5. Press **F2** (viewport) or **F3** (fullscreen) to test.

### Minimal hand-authored node

```json
{
  "name": "GreenBox",
  "tag": 0,
  "components": {
    "SceneTransform": {
      "posX": 0.0, "posY": 1.0, "posZ": 0.0,
      "rotX": 0.0, "rotY": 0.0, "rotZ": 0.0,
      "scaleX": 1.0, "scaleY": 1.0, "scaleZ": 1.0
    },
    "visual": {
      "model": "rom/model/object/Box_Green.fbx",
      "shader": "toon"
    }
  },
  "children": []
}
```

That object renders a green box with a toon shader and no gameplay until you add a `Script` or collider.

---

## 7. Components (what to attach)

### Transform — `SceneTransform`

Always attach this for scene objects you place in the editor.

- Position / rotation / scale are **local** to the parent.
- Rotation is **Euler degrees**.
- Play mode snapshots transform so Stop can restore it.

### Mesh — `visual`

| Field (JSON) | Meaning |
|--------------|---------|
| `model` | Main FBX/OBJ path |
| `proxy_model` | Lighter mesh for edit / paused view (optional) |
| `animate` | Play skeletal animation |
| `animations` | Map of clip name → animation FBX path |
| `active_clip` | Which clip is current |
| `shader` | Override: `standard`, `toon`, `rim`, … |
| `lods` | Optional list of `{model, maxDistance}` (or `{model, screenHeight}` with `lodMode: "screenSize"`). Level 0 is `model`; each row switches to that mesh at its camera distance, or when the object drops below that fraction of the screen height (Play / runtime only) |
| `lodMode` | `"distance"` (default) or `"screenSize"` |
| `cullDistance` | Do not draw beyond this camera distance (`0` = never) |
| `shadowVolume` | `true` = cast a stencil shadow volume when the scene's `shadowMode` is `"volume"` (closed FBX meshes only; Inspector **Shadow Vol** toggle) |
| `rootMotion` | `"inPlace"` = clips play on the spot: the character's hips stay over the object horizontally and a script moves the object (Inspector **In Place** toggle, needs **Animate**). Absent = the clip moves the character as authored |

**LOD:** in the Inspector's Visual section use **+ LOD** and drag an FBX/OBJ onto each row's Mesh field; rows stay sorted by distance. The **Mode** choice **Screen** switches levels by projected height instead of distance: each row is a percentage of the viewport height (for example 12 % / 6 % / 3 %), so a big object keeps its detailed mesh much further away than a small one with the same numbers, and a narrower field of view keeps detail further out too. **Force LOD Level** in Rendering (Auto, or L0–L7) puts every LOD mesh on one level so you can compare levels in Play (limited to the levels each object has; never saved into the scene). In the Edit view, **Show LOD Ranges (selected)** draws the selected object's switch distances as wire spheres (yellow / orange / red for L1 / L2 / L3, cyan for the cull distance), including `lodBias`, `cullDistanceScale` and, in Screen mode, the equivalent distances for the editor camera's field of view. Turn on **LOD Debug Labels** in Rendering to see `L<level> <distance>m <screen height>%` above every LOD mesh, coloured green / yellow / orange / red for L0 / L1 / L2 / L3, and a magenta `CULLED <distance>m > <limit>m` label above a mesh that is hidden because it is beyond its `cullDistance` (it only applies while **Mesh LOD (3D)** is on); the screen height is a fraction of the viewport height, so it does not depend on the window or render resolution. Shadows use the same level as the camera pass, levels are ignored while **Animate** is on, and a missing LOD mesh falls back to the base mesh. Keep LOD meshes at the same pivot and scale as the base mesh. Turn **Mesh LOD (3D)** off in Rendering for A/B, or lower **LOD Bias** to keep detail further out. Pick switch distances from the object size (distance = size / (0.83 x screen coverage) at a 45 degree field of view), not one fixed number for every object. Open `scene_appeal_04_culling_lod.json` in the `ivy-engine-showcase-scene` project to try it: a walkable pine and boulder field (meshes from `tools/gen_lod_test_assets.py`) with a side-by-side gallery of the levels in front of the spawn. Walking uses `SamplePlayerScript`, compiled into the editor and the Debug runtime host.

**Clips from another character:** an animation FBX may carry another character's skeleton (for example a Mixamo clip downloaded on a different character: bones named `mixamorig5:Hips` instead of `mixamorig:Hips`, other limb lengths). Its bones are matched by name without the part before `:`, and when the bone lengths differ the clip is retargeted onto your mesh: every limb keeps your mesh's length and turns as in the clip, and the hips move by the clip's motion scaled to your character. Hands and feet land close to, not exactly on, where they were in the clip (a crouch or a foot contact can float or sink a little); for exact contacts download the clip on your own character. Clip names belong to the mesh file: two objects using the same FBX share one clip list, so give their clips different names (`idle` and `keeperIdle`).

From scripts, play a clip with:

```cpp
auto* visual = ScriptApi_FindVisualComponent(self);
ScriptApi_Visual_PlayClip(visual, "Run");
```

`PlayClip` switches pose on the next frame. To blend from the current pose into the new clip instead, crossfade (here over 0.25 s, looping):

```cpp
ScriptApi_Visual_CrossFadeClip(visual, "Run", true, 0.25f);
```

If the script also moves the object to where the old clip left the character (for example under its hips after a dive), pass `true` as the last argument so the fading pose stays where it was instead of moving with the object.

**Vertex Colors** in the Visual section (`visual.vertexColors`) tints a static mesh with the vertex colours stored in its FBX, for example baked light. It is off by default because some art packs keep masks there.

**Glow** in the Visual section (`visual.emission`, `[r, g, b]`, 0–10) makes a mesh shine without using a light slot, e.g. neon signs or lit windows. Values above 1 give stronger bloom. It does not light other objects.

**Glow Map** (`visual.emissionMap`) is a texture multiplied by Glow, so only its bright parts shine and black parts stay normal: use it for sign letters or lit windows. Choosing a map while Glow is black sets Glow to white. The Surface FX shader ignores the map.

**Reflect** (`visual.reflection`, 0–1) shows a mirror image of the scene on the object, for wet streets or polished floors; **Blur** (`visual.reflectionBlur`) makes it rougher. Tick **Planar Reflection** in Rendering first and set **Reflection Height** to the height of the floor: there is one horizontal mirror plane per scene, so only up-facing parts close to that height reflect (a raised pavement shows a slightly shifted image; slopes and walls show none). A normal map in Material makes ripples. It works in the forward shading path with the Standard, PBR and Toon shaders, and draws the scene one more time, so lower **Reflection Resolution** or untick it if the frame rate drops.

### Look — `Material`

Optional PBR / toon tuning on top of the mesh: color, roughness, metallic, normal map, ramp, outline width, rim, etc. Prefer scene default shader for global look; use Material or `visual.shader` for per-object exceptions.

### Collision — `BoxCollider`, `SphereCollider`, `CapsuleCollider`, `CylinderCollider`, `MeshCollider`

Each shape is its own component and only shows that shape's fields (box half extents, radius, height, mesh padding, center offset, trigger). An object can have **one** 3D collider. Enable **Show Debug Collider** (or press **F11** for all colliders) while tuning.

Older scenes may still contain a generic `Collider` with an integer `colliderType` (0 none, 1 box, 2 sphere, 3 capsule, 4 mesh, 5 cylinder). It still loads; saving the scene rewrites it as the matching shape component. Engine builds older than this change cannot read the new names.

### Gameplay — `Script`

```json
"Script": {
  "scriptClass": "MyScript",
  "properties": {
    "moveSpeed": 7.5
  }
}
```

`properties` overrides C++ defaults for that instance. Omit `properties` when defaults are fine.

### 2D — `SpriteRenderer`, `SpriteAnimator`, `Rigidbody2D`, `Collider2D`

2D games use the same content project, scenes, scripts, UI, audio and packaging as 3D.

1. Turn on **2D Scene** in Project Settings → Rendering (`settings.renderPath: "2d"`). The 2D path skips models, shadows, sky, 3D particles, Effekseer and PostFX. Optionally turn on **2D Physics** (`physicsMode: "2d"`, Box2D).
2. Add a **Camera** with **Orthographic** on and a View Height (e.g. 10), placed at Z = -10 looking down +Z with zero rotation. Select it as the Play scene camera.
3. Add **Sprite Renderer** to objects: texture path, source rect, pivot (from bottom-left), Pixels Per Unit (world size = source pixels ÷ PPU), tint, flip, Sorting Layer then Order In Layer.
4. **Sprite Animator**: named clips with per-frame XYWH, FPS, loop, default clip, auto play. **Sheet Metadata JSON** imports `image` + `frames[].x/y/w/h`. Animation only advances in Play; Stop restores the authored state.
5. **Rigidbody2D** (Static / Dynamic / Kinematic, gravity scale defaults to 0 for top-down) + **Collider2D** (Box / Circle, trigger, category / mask bits). Move dynamic bodies by velocity, kinematic bodies with `MovePosition`. Movable bodies must be root objects with uniform XY scale; scale and shape cannot change during Play.

Editor helpers: **View → 2D View** (orthographic XY editing; middle-drag or Alt+LMB pan, wheel zoom, **F** frames the selection), XY-locked 2D gizmo, rectangle picking that respects sorting, drag a PNG/JPG/BMP from the Asset Browser into the viewport to create a sprite at Z = 0, and **New Project → 2D Project** for a starter scene. Sample scenes: `testbed/rom/scene/scene_sprite_2d.json`, `scene_physics_2d.json`, `scene_topdown_2d.json`.

### Lights

Add a light component to an empty (or dedicated) node with a transform:

- **DirectionalLight** — sun; can cast shadows. Only the first Directional Light with **Cast Shadows** casts (CSM and shadow volumes); other directional lights light the scene without shadows, and with no light ticked no shadows are drawn
- **PointLight** — omni with range / attenuation
- **SpotLight** — cone (its **Cast Shadows** checkbox has no effect yet: spot shadows are not implemented)

The scene syncs these into the GPU lighting buffer each frame.

### Camera — `Camera`

Place a camera node with FOV / near / far. Activate it from scripts or editor camera mode by node name.

### Billboard / Effect

- **Billboard** — textured quad that faces the camera (or ground-aligned); see-through, so it never hides billboards or particles behind it
- **Effect** — Effekseer path on the node; play/stop from script

### Terrain — `Terrain`

A ground surface made from a **heightmap**: a square grid of heights stored in a `.r16` file (raw 16-bit, the format World Machine, Gaea and Unity export). Create one with **GameObject → 3D Object → Terrain** (256 × 256 m, centred on the origin, flat at height 0, heights −20 to 80 m), or **Add Component → Terrain** on any object. With no heightmap file it is flat (129 × 129 samples) at height 0 until you sculpt or load one.

- **Height** (heightmap) — drag an `.r16` from the Asset Browser (mountain icon) or type its `rom/` path. The file must be N × N samples with N = 33, 65, 129, 257, 513, 1025, 2049 or 4097. The **Grid** row under the field shows samples / chunks (hover for details), or the error when the file cannot be read; its ⟳ button reloads the file (saving a changed `.r16` also reloads the scene).
- **Size** X / Z (metres) and **Height** (scale) / **Offset**: a sample of 0 is at the offset, the highest sample at offset + height scale.
- **Position** moves the terrain: the node's position is the terrain's corner (sample 0, 0), and the terrain extends along +X and +Z. Rotation and scale have no effect.
- **Chunk** (cells per chunk) / **LOD Bias** — the terrain is drawn in square chunks; far chunks use fewer triangles (the scene's LOD switch and LOD Bias in Rendering apply as well). Larger chunks mean fewer draw calls, smaller chunks finer culling.
- **Layers** — up to 4 ground materials, each a texture repeated every *Tile Size* metres (**+ Layer** / **− Last**). All layers are tinted by **Color**; **Rough / Metal** as on Material. Older scenes with one texture show it as Layer 1. The terrain uses the scene's default shader (Rendering → Default Shader), receives shadows and, with the **Shadows** toggle, casts them in CSM mode. In shadow-volume mode it receives shadows but casts none.
- **Collide** toggle (on by default): objects with a Sphere, Capsule, Box, Cylinder or Mesh collider and a Rigidbody land on the terrain and roll down its slopes, and raycasts (`ScriptApi_Physics_Raycast`, so the sample player's jump check too) hit it. The terrain object needs no collider component; if you give it one, that collider is used instead. Adding collision makes the terrain object's Rigidbody kinematic (it never moves). Boxes and cylinders touch the ground at sample points on their corners, edges and rims, so a sharp peak narrower than the box can poke through its middle.
- From scripts, `ScriptApi_TerrainSampleHeight(x, z, &height, &normal)` (ScriptRuntimeApi v53) returns the ground height under a world position, e.g. to place spawned objects on the ground.
- **Sculpt** (bottom of the Terrain section): pick **Raise** (↑), **Lower** (↓), **Smooth** or **Flatten** in the tool bar (icons; words appear when the panel is wide, hover for names), then left-drag on the terrain in the viewport. A circle shows the brush on the ground (orange while painting; the inner circle is where the falloff starts). **Radius** is in metres; **Strength** is metres per second for Raise / Lower and how quickly Smooth / Flatten blend; **Falloff** 0 is a hard edge, 1 fades from the centre. Flatten levels to the height under the cursor when you start the stroke. Alt + drag still moves the camera, and clicks on the terrain do not change the selection while a tool is on; pick **Off** (pointer icon) to get the move gizmo back. Each stroke is one **Undo** step (Ctrl+Z / Ctrl+Y).
- **Saving sculpt edits:** they live in memory until **Save Scene**, which writes the heightmap first. A terrain that has no file yet gets `rom/terrain/<scene>_<object>.r16` and the scene remembers that path. The section shows a yellow **Unsaved** row while edits are unsaved (hover it for the file it will write). Edits survive Play / Stop.
- **Flat** (expand it at the bottom) replaces the whole map with a flat one at the chosen resolution (33 to 4097 samples per side) and height. It cannot be undone. Use it to start sculpting at a higher resolution than the placeholder.
- **Paint**: the **Paint** tool (next to the sculpt tools) paints the chosen layer with the same brush (radius, strength = how many full layers per second, falloff). Each stroke is one Undo step. The layer mix is stored in a `.splat` file: Save Scene writes `rom/terrain/<scene>_<object>_splat.splat` the first time. A new terrain starts all Layer 1.

Try it: open `scene_terrain_demo.json` in the testbed (512 m of hills with trees and boulders, painted with grass, rock on the steep slopes, sand in the basin and snow on the ridge). Press Play (Debug build): the sample player walks the hills with the third-person camera (WASD / stick, Space to jump) and a sphere, box, capsule and cylinder drop onto the slope in front of it. F1 switches to the fly camera. `python3 tools/gen_terrain_demo.py` regenerates its heightmap, texture and scene.

### Cloth — `Cloth`

A **mass-spring** cloth: a grid of small masses joined by springs, simulated every frame in Play. The **Preset** picks the shape: a **Goal Net** (`preset` goalNet) or a **Sheet** (`preset` sheet), a flat horizontal rectangle held at its four corners (or all edges with **Pin edges**) that catches what falls on it; a sheet uses **Size** (width and height above the object) and **Depth**. **Add Component → Cloth** on an empty object; for a goal net the object's position is the middle of the goal line, the net extends behind it along the object's +Z, **rotation Y** turns it and **scale X** scales it. In Edit mode the net rests in its built shape; in Play it starts from that shape, sags under gravity and moves in the wind, the pinned edges (crossbar, posts, ground and the back bar) follow the object, and Stop puts it back.

- The **Net** row shows how many particles and springs the current settings make.
- **Shape** (goal net): **Size** (mouth width / height, default 7.32 × 2.44 m), **Depth** (at the crossbar / at the ground), **Cell** (spring spacing: smaller = finer net, more particles, slower), **Mass** (whole net, kg).
- **Simulation**: **Stretch / Shear / Bend** (spring stiffness; values the frame rate cannot handle are lowered automatically), **Damping**, **Drag** (air), **Wind** (m/s), **Gravity** (scale), **Max Len** (no spring stretches past this × its rest length), **Substeps** (more = stiffer and catches faster balls, but slower; below 12 a hard shot can pass through), **Passes**.
- **Surface**: **Texture** (its alpha makes the holes; default `rom/texture/cloth/goal_net.png`, an engine default from `resources/` that a project can override with its own file), **Tile** (metres per texture repeat), **Cutoff** (alpha below it is a hole), **Color**, **Rough**. Both sides of the net are lit; holes also show in the shadow.
- Toggles: **Shadows** (casts cascaded shadows), **Ground** (stays above the object's height), **Pin Back** (pins the back top bar), **Balls** (football icon).
- **Balls** (on by default): in Play, any object with a **Sphere Collider** (not a trigger) and a **Rigidbody 3D** that is not kinematic hits the net: the net bulges, slows the ball and catches it; the ball pushes the net and the net pushes back, and the ball's momentum goes into the net (a hard shot drops into the net rather than bouncing far out). **Ball Tag** limits this to objects with one tag (**Any** by default). The scene must use 3D physics, and the ball should be a top-level object. Keep **Substeps** at 12 or more for hard shots.

Try it: open `scene_appeal_01_cloth.json` in the `ivy-engine-showcase-scene` project (a full-size goal with frame, pitch and ball, seen from the penalty area) and press Play: the net settles and ripples in a light wind, and every 3 seconds the ball is shot at a different spot of the goal (corners, low and high middle) and caught by the net (`SampleShootBallScript`, compiled into the editor and the Debug runtime host; a Release runtime leaves the ball on the spot). Before each shot the script puts the net back to rest (its `resetNet` property; set it to 0 to let the net keep moving between shots; that scene does, because a reset would also flatten the sheet beside it). The sheet on the left catches a heavy and a light ball that are dropped again every 8 seconds (`SampleDropperScript`).
- The penalty-kick, freestyle and cross-header loops and the **FOOTBALL FEVER** title screen built on this net are game content: they live in the separate Football Fever content project, not in the testbed.
- From scripts, `ScriptApi_ClothReset(object)` (ScriptRuntimeApi v54) puts the cloths on an object and its children back to rest, or every cloth in the scene with `nullptr`; in Play they keep simulating from there. Use it to restart a looping title-screen shot.

### Patrol route — `PatrolRoute`, `Waypoint`

A path for a guard or any other mover. The route is one object; its points are its **child objects** with a **Waypoint**, walked in Hierarchy order.

1. Create an object, **Add** → **Patrol Route**.
2. Press **Add Point** in Properties: it adds a Waypoint child and selects it. Move it with the gizmo, press **Add Point** again for the next one. Reorder points by dragging them in the Hierarchy.
3. Choose the **Mode**: **Loop** (back to the first point), **Ping-pong** (back and forth) or **Once** (stop at the end). **Arrive** is how close, in metres, counts as reached. A waypoint's **Wait** is the pause there in seconds.

The Edit view draws every route with arrows in walking direction and a ring of the arrive radius; the selected route is brighter and the selected waypoint yellow. Routes are invisible in Play.

The components only hold the path: a script walks it (`ScriptApi_PatrolRouteGetPoints`, ScriptRuntimeApi v60, and `patrol::Update`; see `docs/agent/api/ai.md`). `SamplePatrolScript` is a ready example: set its `route` to the route object's name. Movers walk straight lines and do not avoid obstacles. Try `scene_patrol_demo.json` in the testbed.

---

## 8. Prefabs

Prefabs are reusable GameObject templates under `rom/prefabs/`.

Example (`rom/prefabs/dummy_player.json`):

```json
{
  "name": "SampleProp",
  "components": {
    "SceneTransform": { "posY": 1.0, "scaleX": 1.0, "scaleY": 1.0, "scaleZ": 1.0 },
    "visual": {
      "model": "rom/model/object/Box_Green.fbx",
      "shader": "toon"
    },
    "Collider": {
      "colliderType": 2,
      "radius": 0.5,
      "showDebugCollider": true
    },
    "Script": {
      "scriptClass": "SampleSpinScript"
    }
  },
  "children": []
}
```

### Spawn at runtime

From a script:

```cpp
GameObject* enemy = ScriptApi_PrefabInstantiate(
    "rom/prefabs/enemy_ai.json",
    { 5.0f, 1.0f, 0.0f },   // position
    { 0.0f, 90.0f, 0.0f },  // rotation degrees
    nullptr,                // parent
    true);                  // start active

// Later:
ScriptApi_PrefabDestroy(enemy);
```

Runtime spawns hang under a spawn root managed by the engine. Prefer `ScriptApi_PrefabDestroy` over deleting pointers yourself.

### Workflow tip

Author once as a prefab → place many instances in scenes → override only what differs (transform, a few script properties).

---

## 9. Writing gameplay scripts

### Where files go

```text
game/scripts/
  GameScripts/GameScripts.vcxproj
  <your folders>/  # e.g. player/, enemies/ — copy from samples/scripts/ to start
```

Add your `.h` / `.cpp` under `game/scripts/` (any folder), add them to the **GameScripts** project, then rebuild that project.

### Minimal script

**Header**

```cpp
#pragma once
#include "engine/scripting/Script.h"

class SpinScript : public Script {
public:
    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
};
```

(See also the reference scripts in the engine's `samples/scripts/`: `SamplePlayerScript`, `SampleSpinScript`, `SampleTriggerLogScript`, `SampleCheckpointScript`, `SamplePhysics2DPlayerScript`. Copy them into your project's `game/scripts/` to use them.)

**Source**

```cpp
#include "SpinScript.h"
#include "engine/scripting/script_dll_register.h"

void SpinScript::OnCreate(engine::GameObject& self) {
    (void)self;
}

void SpinScript::OnUpdate(engine::GameObject& self, float dt) {
    auto rot = self.GetRotation();
    rot.y += 90.0f * dt; // degrees per second
    self.SetRotation(rot);
}

REGISTER_SCRIPT(SpinScript)
```

Attach with `"scriptClass": "SpinScript"`. The registration macro name must match the class name string used in JSON.

### Editable fields (inspector + JSON)

```cpp
#include "engine/scripting/script_fields.h"

class SpinScript : public Script {
public:
#define SPIN_FIELDS(X) \
    X(float, degreesPerSecond, 90.0f) \
    X(bool, spinYaw, true)

    SPIN_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SPIN_FIELDS)

    void OnUpdate(engine::GameObject& self, float dt) override {
        auto rot = self.GetRotation();
        if (spinYaw)
            rot.y += degreesPerSecond * dt;
        self.SetRotation(rot);
    }
};
```

Then instances can override in JSON:

```json
"properties": { "degreesPerSecond": 180.0 }
```

### Calling the engine from scripts

Prefer **`ScriptApi_*`** helpers (`engine/scripting/script_runtime_api.h`). Examples:

```cpp
// Input
const ScriptRuntimeApi* api = ScriptRuntimeApi_GetHost();
if (api->keyLoggerIsTrigger(KK_SPACE)) { /* jump */ }
auto stick = api->controllerGetLeftStick(0);

// Camera
ScriptApi_CameraSetPosition({ 0, 5, -10 });
ScriptApi_CameraSetTarget({ 0, 1, 0 });

// UI
if (UICanvas* canvas = ScriptApi_SceneCanvasGetCanvas()) {
    if (auto* text = dynamic_cast<UIText*>(
            ScriptApi_UICanvasGetElement(*canvas, "Score"))) {
        ScriptApi_UITextSetText(*text, "Score: 10");
    }
}

// Scene change
ScriptApi_SceneCanvasRequestSceneFile("rom/scene/scene_lobby.json", true);

// Find objects (v50): first match in scene order; inactive objects skipped unless asked
if (GameObject* door = ScriptApi_FindGameObjectByName("Door")) { /* ... */ }
GameObject* enemies[32];
const int enemyCount = ScriptApi_FindGameObjectsByTag(Tag::TAG_ENEMY, enemies, 32);

// Time (v50): dt multiplier and unscaled wall-clock seconds
const float timeScale = ScriptApi_GetTimeScale();
const double now = ScriptApi_GetRealTimeSeconds();

// Pause the world (v58): physics, clips, particles and cloth stop; scripts still
// update with dt 0, so time a camera move with ScriptApi_GetRealTimeSeconds.
// Back to 1 on Play stop / scene load.
ScriptApi_SetGameTimeScale(0.0f);
ScriptApi_SetGameTimeScale(1.0f);
```

Do **not** link scripts against the full editor. The host table is the supported boundary between DLL and exe.

### Saving game data

Scripts keep progress and settings in **save slots** (v51). A slot is one file named after it (`slot1`, `settings`, `auto` — letters, digits, `_`, `-`, up to 32 characters) and holds key-value data:

```cpp
const long long coins = ScriptApi_SaveGetInt("slot1", "coins", 0);   // default when missing
ScriptApi_SaveSetInt("slot1", "coins", coins + 10);
ScriptApi_SaveSetString("slot1", "level", "forest");
nlohmann::json player = {{"hp", 80}, {"items", {"key"}}};
ScriptApi_SaveSetJson("slot1", "player", player.dump().c_str());     // nested data as JSON text
ScriptApi_SaveCommit("slot1");                                         // only now written to disk
```

- **Set does not write.** Call `ScriptApi_SaveCommit(slot)` at checkpoints. In the editor, **Stop** drops values that were set but not committed.
- **Where:** a packaged game saves to `<your user>\Saved Games\<game name>\` (the name comes from `project.json` → `name`, or `save.folderName` to pick another). Editor **Play** saves to `<content project>\.ivy\saves\` instead, so testing never touches real saves — add `.ivy/` to your game repo's `.gitignore`. The Console prints the folder the first time a script uses saves.
- **Safety:** a commit writes a temporary file and then replaces the slot, keeping the previous version as `<slot>.json.bak`; if the slot file is damaged, the backup is loaded and the Console says so. Files are plain JSON you can open in any editor.
- Other calls: `SaveGetFloat/Bool/String/Json`, `SaveHasKey`, `SaveDeleteKey`, `SaveSlotExists`, `SaveDeleteSlot`, `SaveListSlots`.
- Try it (Debug build): put `SampleSaveScript` on an object, then in Play press **K** to add 1 and save, **L** to delete the slot; Stop and Play again and the numbers are still there.

### UI-only scripts

For canvas elements, inherit `UICanvasScript` and register with `REGISTER_UI_SCRIPT(MyUiScript)`. Attach via the UI element’s script class field in the canvas JSON / UI editor.

### Script reload

With the editor running, rebuild **GameScripts**. The engine watches the DLL, queues a reload, and recreates script instances. Keep `OnCreate` / `OnDestroy` balanced so reloads do not leak resources. See [§17 Hot reload](#hot-reload) for scenes and assets.

Build GameScripts in the **same configuration** as the editor or runtime (Debug with Debug, Release with Release), and rebuild it after you update the engine. The engine compares the DLL's object layout with its own and refuses a DLL that differs; the Console says whether the cause is a Debug / Release mismatch or older engine headers.

Do not set text or paths on engine objects directly from a script (`text->SetText(...)`, `audio->clipPath = ...`): the DLL allocates memory that the engine frees later, and a Debug build stops with `__acrt_first_block == header`, often only when you close the editor. Use the `ScriptApi_*` call (for example `ScriptApi_UITextSetText`).

---

## 10. Physics and collision

### Rigidbody

Every `GameObject` still owns a legacy `GetRigidbody()` body used at runtime. Prefer a **Rigidbody** component in JSON for authored settings:

```json
"Rigidbody": {
  "useGravity": true,
  "isKinematic": false,
  "mass": 1.0,
  "drag": 0.05,
  "restitution": 0.0,
  "friction": 0.0
}
```

From scripts, prefer the host helpers (v50). They work on objects that have a Rigidbody component and return `false` otherwise:

```cpp
ScriptApi_RigidbodyAddForce(self, { 0, 5, 0 }, ForceMode::Impulse);
DirectX::XMFLOAT3 v;
if (ScriptApi_RigidbodyGetVelocity(self, v) && v.y < -20.0f)
    ScriptApi_RigidbodySetVelocity(self, { v.x, -20.0f, v.z });
```

The body is also reachable directly (`self.GetRigidbody().SetUseGravity(true)`), but that compiles engine code into your DLL; the helpers keep working across engine updates.

Force modes: `Force`, `Acceleration`, `Impulse`, `VelocityChange`. Kinematic bodies are not integrated; move them yourself.

Project gravity defaults come from `project.json` → `physics.gravity` (Project Settings → Gravity).

`project.json` → `display.lockAspect16x9` (`true` / `false`, default `false`, edit by hand) makes the runtime keep a 16:9 picture: on other window shapes such as 16:10 it draws black bars instead of stretching the UI. The boot loading screen still fills the window.

The runtime opens in borderless fullscreen (Alt+Enter toggles back to a window). To start in a window, set `project.json` → `display.startFullscreen` to `false` (edit by hand). The editor is not affected.

### Colliders

Prefer a shape collider component (`BoxCollider`, …) in the editor. For runtime boxes from scripts:

```cpp
ScriptApi_CreateBoxCollider(self, { 1, 1, 1 }, { 0, 0.5f, 0 });
```

Collision callbacks live on `GameObject`:

```cpp
// In a GameObject subclass (legacy) or via your script’s physics proxy pattern
virtual void OnCollision(GameObject* other);
virtual void OnCollisionExit(GameObject* other);
```

Tags (`PLAYER`, `ENEMY`, custom names, …) and ignore lists filter who can collide. Built-in C++ constants (`TAG_PLAYER`, …) still match the first entries in `rom/tags.json`.

Triggers: set `IsTrigger` on the collider so you get overlap without resolution.

---

## 11. Cameras

### Global camera

The rendering camera is a global `Camera` (`GetCamera()` / `SetCamera()`). Scripts usually move it through ScriptApi:

```cpp
ScriptApi_CameraSetPosition(eye);
ScriptApi_CameraSetTarget(at);
ScriptApi_CameraSetUp({ 0, 1, 0 });
```

### Third-person follow

```cpp
api->thirdPersonCameraInitialize();
api->thirdPersonCameraSetTarget(&playerPos, &playerYawDegrees);
api->thirdPersonCameraSetMouseSensitivity(0.15f);
api->thirdPersonCameraSetPitchLimits(-40.0f, 70.0f);
```

Magnet modes (push / pull / orbit) are available for game-specific camera feel.

### Scene camera nodes

Place a `Camera` component on a node, then:

```cpp
ScriptApi_ActivateSceneCamera("CutsceneCam");
// or
ScriptApi_SetActiveCameraNodeName("CutsceneCam");
```

### Debug camera

**F1** — free look for level inspection. Does not replace your game camera permanently; use it while editing or debugging.

---

## 12. Look: lighting, skybox, shaders

### Scene render settings

Edit these in **Edit → Project Settings → Rendering** (saved into the current scene's `settings.render`), or directly in the scene JSON:

- Skybox on/off, cubemap path, tint, exposure, Y rotation
- `skyboxCubemap` may be a DDS cubemap or one equirectangular PNG. Width is full 360°. Exactly 2:1 (180° vertical) keeps the previous face rule (`height/2` power of two). Shorter images (height ≤ width/2) are placed by vertical coverage `360*height/width` centered on the horizon with edge-row clamp; optional `skyboxVerticalFov` (degrees, clamped to (0,180], `0` = auto) overrides that. Height > width/2, unloadable, or unsafe paths fail with a clear log line in `content_hot_reload.log` and a **Panorama failed** notice in the Rendering page (not a silent clear-color sky). Face size for non-2:1 is the largest power of two ≤ `width/4` (max 8192×4096 / face 2048). Drag a `.png` / `.dds` from the Asset Browser onto the path field, or right-click the asset → **Set as > Skybox**. A PNG is cooked once into `rom/skybox/cache/` (FOV is part of the stamp). The image center is +Z, the top is toward +Y, and u increases toward +X.
- IBL for a PNG sky is rebaked (irradiance + prefilter). `brdf_lut.png` stays the shared LUT. If the bake cannot run, the Rendering page shows **IBL not matching sky** instead of keeping the previous environment quietly.
- Clear color
- Default shader for objects without override
- Shadow quality (Low / Medium / High)
- Height fog parameters
- `postFx` — **Post FX** in Rendering: the scene's post-process look (bloom intensity / threshold / spread, vignette, contrast, grayscale, noise, scanline, flicker, RGB shift, posterize, mosaic; **Reset Post FX** turns everything off). It is applied when the scene loads and again when you stop Play, so every scene shows its own look and a scene without Post FX shows none. Contrast `0` means off (`1` is neutral); bloom spreads light from pixels brighter than the threshold. Not drawn in 2D scenes. To experiment, open **Window → PostFX Showcase** (live sliders and presets, not saved) and press **Copy To Scene** to keep the result. Scripts can change the look while playing (`ScriptApi_PostFX_Set`, ScriptRuntimeApi v56); it returns to the scene's look on Stop.
- `frustumCullingEnabled` (default `true`) — skip 3D mesh draws fully outside the **main** camera frustum. Does not gate shadow depth passes. Toggle off in the Rendering page for A/B. Counters (considered / culled / drawn) show in the Rendering page, the play FPS overlay, and collision-viz debug text.
- `shadowCascadeCullingEnabled` (default `true`) — per cascade, skip shadow casters whose world AABB is outside that cascade's light-space ortho volume. Near plane is open toward the light (casters between light and cascade still cast). Off-screen casters that still project into a cascade keep their shadows. Counters: frame totals + per-cascade in the Rendering page; frame totals on FPS / collision-viz overlays and bridge `perf.shadowCull`.
- `spriteCullingEnabled` (default `true`) — skip 2D sprite draws whose world AABB (size, pivot, rotation, scale) is fully outside the orthographic camera view rect, with a small margin against edge popping. Does not affect animation, physics, or scripts. Screen-space UI is untouched. Perspective cameras leave sprites unculled. Counters (considered / culled / drawn) show in the Rendering page, FPS overlay `2CULL`, collision-viz, and bridge `perf.spriteCull`.
- `lodEnabled` (default `true`) and `lodBias` (default `1`, 0.1–10) — distance-based mesh LOD from `visual.lods` plus `visual.cullDistance`, Play / runtime only. Bias above 1 switches to lower detail sooner. Counters (considered / culled / drawn per level) show in the Rendering page, FPS overlay `LOD`, collision-viz, and bridge `perf.lod`.
- `shadowLodOffset` (default `0`, 0–3) — **Shadow LOD Offset** in Rendering: shadow casters draw that many LOD levels lower than the camera pass, so distant or heavy meshes cost less in the shadow maps. Shadow outlines get slightly coarser; start with 1. Try it in `scene_appeal_04_culling_lod.json` (`ivy-engine-showcase-scene` project): the forced LOD0 gallery objects cast a LOD3-shaped shadow at offset 3.
- `lodDebugLabels` (default `false`) — **LOD Debug Labels** in Rendering: text above every LOD mesh with its level, distance and projected screen height (a magenta `CULLED` label for meshes hidden by `cullDistance`). A debug aid for judging LOD thresholds; Play / runtime only.
- `animCullingEnabled` (default `true`) — **Off-screen Animation Culling (3D)** in Rendering. An animated Visual that neither the main camera nor any shadow cascade drew last frame skips bone sampling, skinning and palette upload; its clip time still advances so the pose is in phase when it returns (the first frame back can show the old pose for one frame). Scripts that read a bone of an off-screen character (`TryGetBoneLocalMatrix`) see the last evaluated pose; turn the option off if gameplay depends on it. Counters: Rendering page, FPS overlay `ANIM u/s`, collision-viz, bridge `perf.anim`. Try it with `scene_appeal_06b_anim_culling.json` in the `ivy-engine-showcase-scene` project.
- `animCullingDebugView` (default `false`) — **Animation Culling Top View** in Rendering: during Play, a small top-down camera in the top-left corner  coloured by result (green / yellow / orange = drawn at LOD 0 / 1 / 2+, blue = off screen but still a shadow caster, red = frustum culled, magenta = distance culled; culled characters freeze), with yellow lines for the main camera field of view and the cull counters underneath. Shadow casters stay posed while a shadow cascade draws them, even when off screen.
- Scripts can change these options at runtime with `ScriptApi_RenderSetting{Set,Get}{Bool,Number}` (ABI v49); the changes apply to the running scene and are never saved.
- `lightSelectionEnabled` (default `true`) — **Light Selection (3D)** in Rendering. Only 4 lights reach the GPU. When a scene has more enabled lights, directional lights keep their slot and point / spot lights are ranked by how much they matter at the camera (brightness × range² / (range² + distance²)); a light that was in last frame gets a small bonus so borderline lights do not flicker. Scenes with 4 lights or fewer behave exactly as before. The Rendering page shows `lights enabled / used`. Turn it off to get the old first-4-in-scene-order behaviour.
- `billboardCullingEnabled` (default `true`) — **Billboard / Particle Culling (3D)** in Rendering. Billboards and each individual particle whose quad is fully outside the camera frustum are not submitted (simulation, sorting inputs and scripts are unaffected; picture identical). Counters in the Rendering page.
- `effectCullingEnabled` (default `true`) and `effectCullRadius` (default `20` m, 0.5–500) — **Effect Culling (3D)**. Effekseer effects have no authored bounds, so each effect counts as a sphere of `effectCullRadius` × its scale around its position; outside the frustum it is not drawn but keeps simulating. Increase the radius for effects that reach far from their origin (long beams, big explosions), otherwise they can vanish when their origin leaves the screen.
- `cullDistanceScale` (default `1`, 0.1–10) — multiplies every object's `cullDistance`, so one slider raises or lowers how far everything stays visible (bigger = visible longer). Objects with no `cullDistance` are never culled whatever the scale. Like `cullDistance`, it only applies while **Mesh LOD (3D)** is on.
- `shadowDistance` (default `0`, 5–1000) — how far from the camera shadows are drawn. `0` keeps the range of the **Shadow Quality** preset (Low 40 / Medium 70 / High 90); a positive value replaces it. This is the main shadow cost knob: the cascades are fitted over this range, so a shorter range means sharper shadows near the camera and fewer casters. Shadow Distance is shown as "Preset" while it is 0. Shadows fade out over the last 10% of the range instead of ending in a hard line. Orthographic cameras get their own cascade fit (box-shaped slices, even splits).
- `shadowAmbientStrength` (default `0.35`, 0–1) — **Ambient In Shadow** under Shadows in Rendering (CSM only). Inside a shadow, only the light that casts it (the first Directional Light with **Cast Shadows**) is blocked; other lights still light the shadow, and this slider sets how much of the ambient light stays: `1` = ambient unaffected (lightest, most physical), `0` = no ambient (darkest). The light that casts the shadow is fully blocked inside it, so this slider is what decides how dark CSM shadows look; raise it if shadows are too dark. Emissive colour is never darkened. The side of an object that faces away from that light also counts as in shadow, so on round objects (a ball) the darker ambient begins smoothly at the edge of the lit side instead of at a jagged, flickering line.
- `lightShafts` (scene JSON only, off by default) — visible sun beams: `{ "intensity": 2.2, "threshold": 0.55, "length": 0.95, "radius": 1.1, "color": [1.0, 0.95, 0.8] }`. The beams start from bright sky or haze seen near the shadow-casting sun, so put the sun behind a canopy or window in view; they fade out when you turn away. **Foliage:** set **Cutout** (`visual.alphaCutoff`, about 0.4) on a leaf-card model to cut holes by its texture alpha, two-sided and with matching shadows, and **Backlight** (`visual.translucency`) to let the sun shine through the leaves. Try both in `scene_appeal_16_komorebi.json` in the `ivy-engine-showcase-scene` project (menu button **16 Komorebi**; Poly Haven CC0 assets, see `rom/model/komorebi/CREDITS.md`). In Play, its camera runs a looping film of five shots: `SampleCameraTourScript` on the camera node, with the shots listed in the script's `shots` property (seconds per shot and eye / look-at keys); Release runtimes need `IvySampleScripts=true`. `scene_appeal_17_sakura.json` (menu button **17 Sakura**) is a second such film: a cherry blossom trail with falling petals (assets: `rom/model/sakura/CREDITS.md`).
- `shadingPath` (default `"forward"`) — **Shading Path** in Rendering. `"deferred"` first draws opaque models into a G-buffer (albedo, world normal, world position, glow) and then lights the whole screen once, with a per-pixel specular highlight. It uses standard shading only: terrain and cloth are not drawn, and toon / PBR / Surface FX looks and foliage cut-outs are ignored, so keep `"forward"` for scenes that need them. **G-Buffer Preview** (`gbufferPreview`, default `false`) shows the first three G-buffer images down the left third of the screen. Try it: open `scene_deferred.json` in the testbed and press **F2** (or **F3** for fullscreen). `"compare"` splits the screen during Play, forward left and deferred right from the same camera (opaque models and sky only; Edit mode shows deferred): open `scene_forward_vs_deferred.json`. There the forward floor brightens all at once because forward uses one view direction per object, while the deferred highlight moves across it.
- `reflection` (`enabled` default `false`, `height` default `0`, `resolutionScale` default `0.5`) — **Planar Reflection** in Rendering: the mirror plane used by Visuals with **Reflect** above 0.
- `shadowMode` (default `"csm"`) — the first combo under **Shadows** in Rendering. `"csm"` is the cascaded shadow maps above (Shadow Quality and Shadow Distance only apply to it). `"volume"` switches to **stencil shadow volumes**: CSM is not drawn, and every Visual with **Shadow Volume** ticked (`visual.shadowVolume`) casts a pixel-sharp shadow from the first Directional Light with **Cast Shadows**, onto any surface including hills and slopes. `"none"` draws no shadows. Shadow volumes need closed (watertight) FBX meshes: an open mesh logs `[ShadowVolume] <model>: mesh is not closed` once in the Console and casts nothing (the Rendering page counts it under *open meshes skipped*). They have no distance limit and no soft edges, and every caster adds fill cost, so tick only the objects that should cast. Animated Visuals work (GPU and CPU skin). `shadowVolumeStrength` (default `0.55`, 0–1) sets how dark the shadow is. Open `scene_appeal_05_shadows.json` in the `ivy-engine-showcase-scene` project (assets from `tools/gen_shadow_volume_assets.py`): rolling terrain with a standing ring, two pillars, boulders and pines casting volumes, and one blue box that does not cast. In Edit mode, rotate the Directional Light to watch the shadows move across the hills. In F2 / F3 Play the ring and the large boulder spin (`SampleSpinScript`, editor and Debug runtime host) so their shadows change shape every frame: the ring's shadow narrows from a hoop to a bar and back.

Reload skybox after changing the cubemap path (`RenderSettings_ReloadSkybox` / editor path).

Existing `rom/skybox/MySkybox.dds` scenes stay on that DDS. Six-face PNGs under `resources/skybox/source/` and `run.bat` remain the offline `texassemble` fallback.

### Per-object shaders

On `visual`:

```json
"shader": "toon"
```

Available variants include standard, hemisphere, rim, surface FX, toon (plus outline pass), and specialized pixel paths. See the shaders folder and `Shader3DVariant` in the API reference.

### Lights in the scene

1. Create an empty node.
2. Add `DirectionalLight` (or point/spot).
3. Aim it with `SceneTransform` rotation.
4. Enable `castShadows` on the directional light that should cast shadows (spot shadows are not implemented yet).

Keep light count within the engine limit (a handful of active lights — see `Lighting::MAX_LIGHTS`).

---

## 13. UI

UI is a **canvas** of 2D elements (design space **1920×1080**, scaled to the viewport).

### Element types

| Type | Use for |
|------|---------|
| `sprite` | Images, HUD icons, radial fills |
| `text` | Labels, scores |
| `button` | Clickable / navigable actions |
| `bar` | Health / progress |

Anchors: `TOP_LEFT`, `CENTER`, `BOTTOM_RIGHT`, and the other six compass points.

### Scene canvas

Each scene can embed a `canvas` object. See `rom/scene/scene_sample_menu.json` for a minimal menu.

From scripts:

```cpp
UICanvas* canvas = ScriptApi_SceneCanvasGetCanvas();
ScriptApi_SceneCanvasShowCountdown(3);
ScriptApi_SceneCanvasSetTimerSeconds(90.0f);
ScriptApi_SceneCanvasRequestSceneFile("rom/scene/result.json", true);
```

### Buttons and scene changes

Buttons can request another scene file (and optionally auto-play). Register custom button actions in engine/UI setup when you need scripted callbacks beyond “load this scene”.

### UI edit mode

In the editor, switch to **UI** edit mode to select and drag canvas elements with the UI gizmo instead of the 3D transform gizmo.

### Anchor, Position and Pivot

UI Text and Button **Font** (under the Font sub-heading) accepts a `.ttf` / `.otf` (drag one from the Asset Browser) or a PNG atlas. The engine's default UI font is built into the exe, so it is not in your project's `rom/` and the Asset Browser does not list it: click **Built-in** under the Font field (it fills in `builtin:font/IBMPlexMono-Regular.ttf`, a path that never refers to a file in your project). New Text and Buttons already start with it. **Cell** (char width / height) and **Per Row** appear only for a PNG atlas; TTF / OTF fonts use glyph advances. Path fields apply typed text on Enter; dropping an asset or ✕ applies at once.

UI Sprite, Button, Bar, Text and world Sprites share a **Pivot** dropdown: Center, Top Left, Top Center, Top Right, Middle Left, Middle Right, Bottom Left, Bottom Center, Bottom Right, Custom.

- **Anchor** — the reference point on the canvas.
- **Position** — offset of the pivot from the anchor (UI coordinates: X right, Y down).
- **Pivot** — the element's own origin, using the same convention as world sprites: bottom-left `(0,0)`, top-left `(0,1)`, center `(0.5,0.5)`.

Example: Anchor = Center, Position = (0,0), Pivot = Center centers the element. Switching Pivot to Top Left puts the element's top-left corner at the canvas center; Position is kept, so the element moves relative to its origin.

The UI gizmo's move arrows sit on the pivot; scale handles sit on the bounding-box corners and compensate Position while dragging. Rotated UI Sprites rotate around the pivot; resize them with **Size** (W / H) in Properties. For Text, the pivot applies to the whole text block (including multi-line height) and replaces the old **Align** buttons (greyed out while a pivot is set). A Bar's pivot uses the bar body; its label can still show above it.

Compatibility: scenes saved without a `pivot` field keep their original layout and text alignment. Only an explicitly set pivot (`pivot: {x, y}` in the element data) uses the new layout. Undo / Redo and scene saving work as usual.

---

## 14. Audio

### Scene components (preferred for authored content)

Attach an **Audio** component for a clip on a node:

```json
"Audio": {
  "clipPath": "rom/audio/sfx/hit.wav",
  "bus": "SFX",
  "volume": 1.0,
  "loop": false,
  "autoPlay": true,
  "spatial": false,
  "distanceScale": 20.0
}
```

- `bus`: `BGM`, `SFX`, or `VOICE`
- `spatial`: when true, position follows the node's transform for 3D attenuation
- Put **AudioListener** on the active camera (or player) so spatial clips pan correctly
- Clips are **WAV** only: PCM 8/16/24/32-bit, IEEE float, `WAVE_FORMAT_EXTENSIBLE`, and other formats XAudio2 decodes (e.g. MS ADPCM), mono or stereo for spatial clips. File names may use any characters (UTF-8 paths). A clip whose format chunk is malformed is not played and the Console logs `AudioManager: unsupported WAV format chunk`
- Test clips are not checked in: `python3 tools/gen_audio_test_scene.py` writes them and `scene_audio_formats_fly.json` into `testbed/`

Project-wide bus volumes and the UI click sound live in `project.json` → `audio` (see [§20](#20-projects-new--open--save)). Runtime and editor both apply those values at boot.

### AudioManager (scripts and one-offs)

For imperative playback from C++ scripts, use the singleton `AudioManager`:

```cpp
auto& audio = AudioManager::Instance();
audio.LoadSFX("hit", "rom/audio/sfx/hit.wav");
audio.PlaySFX("hit", 1.0f);
audio.SetListener(playerObject);
audio.SetMasterVolume(1.0f);
```

Call `Update()` every frame (the game loop already does this). Stop sounds before destroying tracked GameObjects.

---

## 15. VFX: effects, particles, billboards

### Effekseer (`Effect` component or `EffectObject`)

- Put `.efk` / `.efkefc` under `rom/effect/`
- Attach an **Effect** component, or spawn an `EffectObject`
- From scripts: `ScriptApi_Effect_Play(effectComponent)`

Low-level control exists in `EffectSystem::Play / Stop / SetLocation / …`.

### CPU particles

```cpp
engine::ParticleEmitterConfig cfg;
cfg.emissionRate = 40.0f;
cfg.startLifetimeMin = 0.4f;
cfg.startLifetimeMax = 0.8f;
cfg.texturePath = "rom/texture/fx/spark.png";

std::uint32_t id = ScriptApi_ParticleCreateEmitter(cfg, position);
ScriptApi_ParticleSetEmitterEmitting(id, true);
// …
ScriptApi_ParticleDestroyEmitter(id);
```

### Billboards

Immediate submit (one frame):

```cpp
ScriptApi_BillboardAdd(pos, { 1, 1 }, { 1, 1, 1, 1 }, srv);
```

Or attach a **Billboard** component for persistent setup.

---

## 16. Input

### Input actions (recommended for gameplay)

Give each thing the player does a name — `Jump`, `MoveX`, `Fire` — and bind keys, pad inputs and mouse buttons to it in **Project Settings → Input**. Scripts read the action, so players can rebind it and your code does not change.

- **Add action**, give it a name, pick **Button** (pressed / released) or **Axis** (-1 .. 1).
- **Listen** records the next key, pad button, trigger or stick you press (Esc cancels). On axis actions, **+** / **-** record one side of a pair, e.g. `Key.D/Key.A`. You can also type a binding: `Key.SPACE`, `Pad.A`, `Pad.LT`, `Pad.LeftStickX`, `Pad.LeftStickY+`, `Mouse.Left`. Only the first pad (pad 0) is read.
- Changes are written to `project.json` → `input.actions` straight away when the whole set is valid (no undo, like the other Project Settings pages); problems are shown in red and nothing is written until they are fixed. **Reload from project.json** picks up hand edits.

```cpp
if (ScriptApi_InputIsTriggered("Jump")) { /* jump */ }
const float x = ScriptApi_InputGetAxis("MoveX");   // -1 .. 1
```

**Player rebinding** (an options menu): `ScriptApi_InputCaptureStart("Jump", 0)` waits for the next input, `ScriptApi_InputCaptureState()` tells you when it is done, `ScriptApi_InputResetBindings("Jump")` goes back to your defaults, and `ScriptApi_InputSaveBindings()` saves the player's choices (save slot `ivy_input`, see [Saving game data](#saving-game-data)); they load automatically next time. In editor Play, unsaved rebinding is dropped on Stop. Try `SampleRebindScript` on an object (editor or Debug runtime host): **R** rebinds Jump, **Backspace** restores it, **Enter** saves. The testbed player (`SamplePlayerScript`) moves and jumps with the `MoveX` / `MoveY` / `Jump` actions from the testbed `project.json`.

The raw device calls below still work for things that are not player controls (debug keys, cursor).

### Keyboard

Virtual-key style enum `KK_A`, `KK_SPACE`, `KK_ESCAPE`, …

```cpp
KeyLogger_IsTrigger(KK_E);   // pressed this frame
KeyLogger_IsPressed(KK_W);   // held
KeyLogger_IsRelease(KK_E);   // released this frame
KeyLogger_IsDoubleTap(KK_SPACE);
KeyLogger_IsLongPress(KK_F);
```

From DLL scripts, use the host table (`keyLoggerIsTrigger`, `keyboardGetState`) rather than assuming static linkage.

### Mouse

```cpp
Mouse_IsLeftDown();
Mouse_GetDelta(dx, dy);
Mouse_GetWheelDelta();
```

### Controller (XInput, pads 0–3)

```cpp
Controller_IsConnected(0);
Controller_IsTrigger(ControllerButton::A, 0);
Controller_GetLeftStick(0);   // [-1, 1]
Controller_GetRightTrigger(0); // [0, 1]
Controller_SetVibration(0.5f, 0.5f, 0);
```

---

## 17. Play mode, hot reload, shipping

### Day-to-day loop

1. Edit scene / prefab / script.
2. Rebuild **GameScripts** if C++ changed.
3. **F2** / **F3** Play to test.
4. Press the same key to Stop, tweak, repeat.
5. Save scenes when happy.

### Hot reload

While the editor is open, most content changes apply without restarting. The three lights on the right of the toolbar show the state of each watcher — hover a light for details:

| Light | Watches |
|-------|---------|
| **Scene JSON** | The currently loaded scene file |
| **Content** | Everything under the project's `rom/` |
| **Script DLL** | `GameScripts.dll` |

Colors: **green** watching (briefly brighter after a successful reload), **amber** waiting / processing, **red** a reload failed, **grey** paused or inactive.

- **Scripts** — rebuild **GameScripts**; the editor notices the new DLL, queues a reload and recreates script instances. Keep `OnCreate` / `OnDestroy` balanced so reloads do not leak. The editor never compiles source files itself.
- **Scene JSON edited outside the editor** — checked about every 0.5 s and applied once the file has been stable for 0.3 s. Your own saves and identical content are ignored. Changes wait while Play is running and apply after Stop. If you have unsaved edits, a dialog asks: **Load disk version (discard Editor changes)** or **Keep Editor changes**. The editor camera and edit mode are kept; selection and Undo history are cleared. Invalid JSON keeps the current scene and turns the light red until the file changes again.
- **Textures, fonts, cubemaps** — replaced in place, even during Play. A panorama PNG used as `skyboxCubemap` is re-cooked into `rom/skybox/cache/`.
- **Models, prefabs, UI data, materials, audio, effects** — the scene is rebuilt from disk. In Play, the current scene restarts in the same viewport / fullscreen mode, so gameplay state resets. Broken files keep the previous scene.
- **Deleting a file** that the scene still uses (or that is still loaded) keeps the loaded copy alive and turns **Content** red (`Content removed; existing resources retained`). References are not rewritten for you. Deleting an unused file is just logged.
- **Not hot-reloaded:** files under the engine's `resources/` (restart the editor), shaders, engine code, and the standalone runtime (it never watches files).

Logs: `content_hot_reload.log` (project root, trimmed at 1 MiB) and `editor_scene_loading.log`. File names with non-ASCII characters (e.g. `hp_fill - 複製.png`) are supported.

### Default scene for Runtime

The runtime boots from `rom/scene/default_scene.txt` (the scene JSON file name). In the editor, **Edit → Project Settings → Scenes** and **Save Project** keep that file aligned with `project.json` → `defaultScene`.

### Shipping a playable package

**File → Build Current Project** (output folder and configuration in Project Settings → Build) is the recommended path. It:

1. Builds **IvyEngineRuntime** and your project's **GameScripts**.
2. Copies the runtime host renamed to `<GameName>.exe`, plus `libfbxsdk.dll`, `project.json`, the part of your `rom/` the game actually uses, and `game/scripts/bin/GameScripts.dll` into the chosen folder. "Used" means reachable from the default scene: files named in scenes, prefabs, materials and `project.json`; files named inside `GameScripts.dll` strings; scenes named by buttons or code; textures named inside your FBX / OBJ / Effekseer files. Unreferenced files (old test scenes, unused models and sounds, editor layout files) stay out, and the Build log lists them. `project.json` `lastOpenedScene` does not count.
3. Adds the built shaders and any engine defaults from `resources/` that your content names but does not contain (`rom/skybox/MySkybox.dds` only when used).
4. Cooks panorama PNG skyboxes into `rom/skybox/cache/` so the package contains the DDS.
5. Compresses the packaged textures: every `.png` / `.jpg` / `.jpeg` / `.bmp` under `rom/` becomes a BC7 `.dds` (mipmaps included) and the source image is left out of the package. Your project folder is not touched, and scene / prefab / UI JSON keep naming the original `.png`; the game finds the `.dds` itself. Not compressed (the image stays in the package): `rom/shader`, `rom/font`, `rom/branding`, `rom/skybox`, `rom/editor`, images whose width or height is not a multiple of 4, and images that already have a same-name `.dds`. The Build log lists each skipped file. BC7 is lossy, and a `.dds` can be larger on disk than a flat-colour PNG; the saving is GPU memory and load time. `deploy.bat` does not compress and still copies all of `rom/`.
6. Ships no loose engine files for the fade fill, debug text, boot logo or PBR BRDF lookup table: the fade fill is generated at startup, and the debug text font (IBM Plex Mono, license in `licenses/IBMPlexMono-OFL.txt`), the boot logo and `rom/skybox/ibl/brdf_lut.png` are compiled into the exe. They use `builtin:` paths (`builtin:branding/ivy_logo.png`, `builtin:ibl/brdf_lut.png`) so they are never confused with files in your `rom/`: a `rom/...` path is always a file in your project, a `builtin:...` path never reads the disk. Older scenes that name `rom/branding/ivy_logo.png` or `rom/skybox/ibl/brdf_lut.png` keep working and still let a file at that path override. UI text uses TrueType fonts (`rom/font/LemonSlice.ttf` by default); UI text defaults to the built-in IBM Plex Mono (`builtin:font/IBMPlexMono-Regular.ttf`, no file needed). `LemonSlice.ttf` is no longer shipped: old scenes that still name it, or the retired `rom/texture/consolab_ascii_512.png` bitmap atlas, are read as the default font unless your project has its own copy.

**If something is missing from a package.** The scan cannot see a file name your script builds at runtime (for example `"rom/audio/sfx_" + number + ".wav"` is handled, but a name read from a table or a save file is not), nor a non-ASCII name inside a UTF-16 script string. Add such files to `project.json`:

```json
"build": {
  "alwaysInclude": ["rom/audio/", "rom/texture/icons/"],
  "packAllAssets": false
}
```

`alwaysInclude` entries are files, folders or name prefixes under `rom/`. `"packAllAssets": true` switches back to copying everything. The Build log prints how many files were packed and left out, so check it after adding a new kind of asset.

The package reads gravity and audio bus volumes from its `project.json`. Players never see the editor or the debug hotkeys. Release | x64 is recommended; the runtime is statically linked, so no VC++ redistributable is needed.

Without the editor, an external content project can run `deploy\deploy.bat` instead (see [§21](#21-external-content-projects)).

---

## 18. Common recipes

### “I want a spinning prop”

1. Place mesh with `visual` + `SceneTransform`.
2. Add `SpinScript` ([§9](#9-writing-gameplay-scripts)).
3. Play.

### “I want an enemy I can place many times”

1. Build `rom/prefabs/my_enemy.json` with visual, collider, and your AI `scriptClass`.
2. Instantiate from the editor browser or `ScriptApi_PrefabInstantiate`.
3. Tune `properties` per instance if needed.

### “I want a title menu that opens a level”

1. Author UI in the scene `canvas` (text + buttons), or start from `scene_sample_menu.json`.
2. Set button `onClick` to `LoadScene` with your playground scene and `"play": true`.
3. Set the project default scene (editor **Project Settings → Default Scene**, or `default_scene.txt` / `project.json`) to your menu scene for boot.

### “I want gravity and floor collision”

1. Floor: mesh + mesh or box collider, tag `GROUND` (`TAG_GROUND` in code).
2. Player: sphere/capsule collider + rigidbody with gravity.
3. Movement script applies horizontal force / velocity; let integration handle fall.

### “I want to change level from code”

```cpp
ScriptApi_SceneCanvasRequestSceneFile("rom/scene/scene_training.json", true);
```

### “I want a one-shot explosion VFX”

Use Effekseer via Effect component / `EffectObject::SpawnW`, or a short-lived particle emitter with `StopEmitter(..., true)`.

---

## 19. Troubleshooting

| Symptom | Things to check |
|---------|-----------------|
| Blank / wrong startup | `project.json` last/default scene, `rom/scene/default_scene.txt`, and that the JSON exists |
| Wrong project / missing assets | **File → Open Project** on the folder that contains `rom/`; cwd must be that project root |
| Missing shaders / fonts / branding | These come from the engine `resources/` beside the exe (not copied into projects). Check the exe folder has `resources/`, and that your project does not shadow the path with a broken file |
| Script never runs | `REGISTER_SCRIPT`, matching `scriptClass`, GameScripts built, Play mode on |
| Console: "GameScripts layout does not match this engine build" | Build GameScripts in the same configuration as the editor / runtime (Debug with Debug, Release with Release), or rebuild it after an engine update. The lines below name the mismatched sizes |
| Debug assertion `__acrt_first_block == header` (Stop or exit) | A script wrote a string or list into an engine object (`SetText`, `clipPath = ...`); use the `ScriptApi_*` call and rebuild GameScripts |
| Model missing | Path under `rom/`, FBX SDK DLL beside exe, case of path |
| Collider wrong | Shape fields / center; enable Show Debug Collider or F11; mesh collider needs a model |
| Tag missing / wrong id | `rom/tags.json`; custom tags only after builtins; remapping after delete |
| No hot reload | Check the toolbar lights and `content_hot_reload.log`; rebuild GameScripts; the editor must be the host that loaded the DLL; `resources/` changes need a restart |
| UI wrong scale | Design for 1920×1080 anchors; check letterboxed viewport vs full window |
| 3D audio silent / crash | Listener/emitter GameObject still alive; call Stop before destroy |
| Shadows ugly | Raise shadow quality in Project Settings → Rendering; check light direction |
| Panels lost / layout broken | **Window → Reset Layout** |
| Editor text too small / large | **Edit → Preferences → Appearance → UI Scale** |
| "The graphics device was lost" dialog, then the editor / game closes | The GPU driver was updated, crashed (TDR) or the GPU was removed. The engine cannot rebuild its GPU resources, so it closes; restart it. The dialog and the log (Console / debugger output) name the DXGI reason. Unsaved editor changes are lost |

### Transform gotcha

The engine keeps **legacy** `m_position` / `m_rotation` / `m_scale` and the **`SceneTransform`** component. Editor and serializers sync them; if you write low-level code, call the sync helpers or always go through the same path you started with.

---

## 20. Projects (New / Open / Save)

A **content project** is a folder the editor opens as the working root:

```text
MyGame/
  project.json
  rom/          # scenes, assets, tags, …
  game/scripts/ # optional GameScripts sources
```

The editor calls `SetCurrentDirectory` on that folder so relative paths like `rom/model/...` keep working.

### File menu

| Command | What it does |
|---------|----------------|
| **New Project…** | Pick a parent folder, enter a name → scaffolds `rom/`, blank `scene_main.json`, optional scripts template, `<Name>.sln` + `build_scripts.bat`, and AI-agent docs (`docs/ivy-engine/`, `AGENTS.md`, `CLAUDE.md`; see [§21](#ai-agents-in-the-game-repo)). Engine shaders, fonts, branding, primitives, and IBL stay in `resources/` and are used when the project does not override that `rom/` path |
| **Open Project…** | Pick any folder that contains `rom/` (creates `project.json` if missing), including the in-repo `testbed/` |
| **Open Testbed** | Open `<engine repo>/testbed` when that folder exists. Shown in Debug and Release. Use this when a recent external project is already open |
| **Save Project** (Ctrl+Shift+S) | Saves the current scene + writes `project.json` (and syncs `default_scene.txt`) |
| **Recent Projects** | Reopen up to 12 recent roots (`%AppData%/GameEngine/recent_projects.json`) |

### `project.json` fields

```json
{
  "name": "MyGame",
  "version": 1,
  "lastOpenedScene": "scene_main.json",
  "defaultScene": "scene_main.json",
  "editor": {
    "uiZoomPercent": 100,
    "uiStylePreset": "Trellis",
    "uiColorScheme": "Ivy"
  },
  "physics": {
    "gravity": 9.81
  },
  "audio": {
    "masterVolume": 1.0,
    "bgmVolume": 1.0,
    "sfxVolume": 1.0,
    "voiceVolume": 1.0,
    "uiClickSound": "rom/audio/ui_click.wav"
  },
  "save": {
    "folderName": "MyGame"
  },
  "input": {
    "actions": {
      "Jump": { "type": "button", "bindings": ["Key.SPACE", "Pad.A"] }
    }
  }
}
```

`input.actions` holds the input action defaults ([§16](#16-input)); Project Settings → Input edits it.

`save.folderName` is optional: the Saved Games folder name for the packaged game's saves (default: `name`).

The editor only rewrites the fields it manages when it saves `project.json` (Save Project, Project Settings); keys you add by hand, such as `save.folderName`, stay in the file. If a hand edit leaves `project.json` as invalid JSON (a missing or extra comma, say), the editor refuses to overwrite it: Save Project shows the error with its line number and Project Settings changes log it in the Console. Fix the file and save again.

| Field | Meaning |
|-------|---------|
| `name` | Shown in the window title |
| `lastOpenedScene` | Scene file restored when the project opens |
| `defaultScene` | Play / runtime default (also written to `rom/scene/default_scene.txt`) |
| `editor.uiZoomPercent` | UI Scale percent (100 / 125 / 150 / 175 / 200; Preferences → Appearance), multiplied by monitor DPI |
| `editor.uiStylePreset` | ImGui style preset: `Trellis` (default) or `Hollow Soft` (Preferences → Appearance) |
| `editor.uiColorScheme` | ImGui color scheme: `Ivy` (default), `Ivy Dark`, `Classic Dark`, `Neutral Gray`, or `Light` (Preferences → Appearance) |
| `physics.gravity` | World gravity applied in play and runtime builds |
| `audio.masterVolume` / `bgmVolume` / `sfxVolume` / `voiceVolume` | Bus levels (editor + runtime) |
| `audio.uiClickSound` | WAV played when a UIButton activates (persists across scene loads) |

### Sample vs your game

- **Debug IvyEngine** opens [`testbed/`](../testbed) when no recent project loads. Sample scenes are in `testbed/rom/scene/`; engine defaults come from `resources/` and are not copied in.
- The engine repo root is not a content project. It has `resources/` (read-only defaults) and `testbed/` (the sample content project). `IvyEngineRuntime` started from the engine output folder opens `testbed/` when there is no `rom/scene` beside the exe.
- `testbed/` has no `GameScripts` project, so **Build Current Project** and `deploy.bat` are for your own content project, not for the testbed.
- **File → New Project** creates a separate game folder anywhere on disk (see [§21](#21-external-content-projects)). An existing external project in Recent Projects opens instead of the testbed.

---

## 21. External content projects

Keep each game in its own folder (usually its own git repo). `external_content_template/` in the engine repo is the starter; **File → New Project** creates the same layout for you.

### What the content project owns

- `project.json` — editor session, default scene, gravity, audio
- `<ProjectName>.sln` — **GameScripts only**; open this to build scripts
- `build_scripts.bat` — optional MSBuild helper
- `IvyEngine.props` — `EngineRoot` path to your engine checkout
- `rom/` — assets, `rom/scene/*.json`, `rom/tags.json`
- `game/scripts/` — your script sources and `GameScripts/GameScripts.vcxproj`
- `deploy/deploy.bat` — editor-free packaging
- `docs/ivy-engine/`, `AGENTS.md`, `CLAUDE.md` — docs for AI coding agents (see below)

The engine repo keeps the editor and runtime exes, engine sources and libraries, the shader pipeline (`shaders/` → `resources/shader/*.cso`), and the read-only defaults in `resources/`.

### Setup

1. Use **File → New Project** (tick **2D Project** for a 2D starter), **or** copy `external_content_template/` to a new folder.
2. If you copied the template, set `EngineRoot` in `IvyEngine.props` to your engine repo path.
3. Build **IvyEngineRuntime** in the engine repo first.
4. Put scripts under `game/scripts/` (any sub-folder) and add them to `GameScripts.vcxproj`.
5. Put assets under `rom/`. The starter scene is `rom/scene/scene_main.json`.
6. Open `<ProjectName>.sln` (or run `build_scripts.bat`) and build **GameScripts | x64**. Post-build copies `GameScripts.dll` to the project's `game/scripts/bin/` **and** to the engine output's `game/scripts/bin/`, so the editor and runtime beside the engine exe load it.
7. Open the folder with **File → Open Project** in IvyEngine.
8. Package with **File → Build Current Project**, or run `deploy\deploy.bat Debug` / `Release` and launch `deploy\IvyEngineRuntime.exe`.

### AI agents in the game repo

New Project prepares the game repo so an AI coding agent can build the game **without reading or changing the engine**:

- `docs/ivy-engine/` — the engine's game-facing docs (scripting, scene/prefab JSON, per-system APIs, build, test bridge, bridge scenario schema) and `ENGINE_COMMIT`, the engine version they describe.
- `AGENTS.md` and `CLAUDE.md` — a managed section between `<!-- ivy-engine-docs:begin -->` and `<!-- ivy-engine-docs:end -->` that points the agent at those docs and sets the **engine boundary**: treat the engine as frozen and read-only, never read or edit the `EngineRoot` source, use only documented APIs, and log anything missing in `docs/engine-requests.md` instead of working around the engine.

Write your own game rules **outside** the markers; they are never touched. After the engine changes, refresh the docs (this also removes stale files) from the engine repo:

```bash
python3 tools/export_agent_docs.py --game-repo /path/to/MyGame
```

For a project created another way (copied template, older project), run the same command once. The script still needs the engine checkout on disk to build `GameScripts`; the agent just does not need to open it.

### Startup scene

| Context | Source of truth |
|---------|-----------------|
| Editor | `project.json` → `lastOpenedScene`, then `defaultScene` |
| Runtime / package | `rom/scene/default_scene.txt` (kept in sync by Save Project) |

### `deploy.bat` layout

- `deploy/IvyEngineRuntime.exe` (the editor build names it `<GameName>.exe` instead) and `deploy/libfbxsdk.dll`
- `deploy/rom/**` — your files, plus built `.cso` shaders, branding, and engine defaults your content names but does not already have. `deploy.bat` copies `rom/` as-is and does not cook panorama skies; a missing cache is baked by the runtime on first load.
- `deploy/game/scripts/bin/GameScripts.dll`

---

## Where to go next

| Document | When to open it |
|----------|-----------------|
| **This guide** | Learning workflows |
| [`ENGINE_API_REFERENCE.md`](ENGINE_API_REFERENCE.md) | Looking up a specific function |
| [`RUNTIME_TEST_BRIDGE.md`](RUNTIME_TEST_BRIDGE.md) | Driving a Debug build from automated tests |
| [`adr/`](adr/) | Why a design decision was made |
| [`TODO.md`](TODO.md) | Engine backlog |
| [`AGENTS.md`](../AGENTS.md) | Rules and schemas for AI agents working on the engine |
| `testbed/rom/scene/`, `samples/scripts/` | Real examples to copy |

Happy building.
