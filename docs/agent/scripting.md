# Scripting

Gameplay scripts are C++ classes that inherit `api:Script` (`engine/scripting/Script.h`) and register by class name for prefab/scene JSON (`"Script": { "scriptClass": "…" }`).

Prefer `ScriptApi_*` wrappers from `engine/scripting/script_runtime_api.h` for host access. The host ABI table is `api:ScriptRuntimeApi`; its `version` field is **59** (constant `kScriptRuntimeApiVersion` in `script_runtime_api.cpp`, not declared in a header — do not use an `api:` marker for it).

## Lifecycle (`api:Script`)

| Method | When |
|--------|------|
| `api:OnCreate` | Once after deserialize, before play updates |
| `api:OnUpdate` | Every frame while the owner is active (`dt` seconds) |
| `api:Update_IsParallelSafe` | Return `true` only after a parallel-safety audit (default `false`) |
| `api:OnDestroy` | Once before teardown |
| `api:OnTriggerEnter` / `api:OnTriggerExit` | Trigger volumes (`IsTrigger` colliders) |
| `api:Serialize` / `api:Deserialize` | Persist/restore fields (`Deserialize` runs before `OnCreate`) |

Optional: `api:GetRuntimePhysicsProxy` for editor play-mode collider overlays.

**Layout check:** the engine refuses to load a `GameScripts.dll` whose `GameObject` / component / STL layout differs from its own (a Debug DLL in a Release editor, or a DLL built against older engine headers) and logs why in the Console. Build GameScripts in the **same configuration** as the editor / runtime that loads it, and rebuild it after updating the engine. Prefer `ScriptApi_*` (for example `api:ScriptApi_RigidbodyAddForce`) over inline engine members where one exists.

**Do not allocate inside engine objects.** The DLL and the host each have their own static CRT heap, so never assign or grow a `std::string` / `std::vector` that belongs to an engine-owned object (UI element, component, `GameObject`) from a script: no `text->SetText(...)`, no `audio->clipPath = ...`. The host frees that memory later and a Debug build stops with `__acrt_first_block == header` (often only on exit). Use the host call (`api:ScriptApi_UITextSetText`, `api:ScriptApi_UISpriteSetTexture`) or, for a component field with no host call, its virtual `Deserialize` (runs in the host and replaces **every** field, so pass all you care about). Plain numbers, bools and enums are fine to assign.

Serialized fields: declare with macros in `script_fields.h` (`SCRIPT_DECLARE_FIELD`, `SCRIPT_SERIALIZE_METHODS`).

## Registration

Place `api:REGISTER_SCRIPT` once in the script `.cpp` (e.g. `REGISTER_SCRIPT(MyScript)`).

| Header | Role |
|--------|------|
| `engine/scripting/script_dll_register.h` | **Preferred for game scripts** (samples use this). Under `SCRIPT_DLL_BUILD` / `_WINDLL` registers into the DLL export table; otherwise uses `api:ScriptFactory` |
| `engine/scripting/script_register.h` | Static-only registration with `api:ScriptFactory` |

UI element scripts use `api:UICanvasScript` + `api:REGISTER_UI_SCRIPT` (`ui_canvas_script_register.h`) — see [`api/ui.md`](api/ui.md).

## Minimal example

Patterned on `samples/scripts/SampleSpinScript`:

```cpp
// MySpinScript.h
#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

class MySpinScript : public Script {
public:
#define MY_SPIN_FIELDS(X) \
    X(float, degreesPerSecond, 45.0f)
    MY_SPIN_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(MY_SPIN_FIELDS)
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override { return true; }
};
```

```cpp
// MySpinScript.cpp
#include "MySpinScript.h"
#include "engine/ecs/transform.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

REGISTER_SCRIPT(MySpinScript)

void MySpinScript::OnUpdate(engine::GameObject& self, float dt) {
    DirectX::XMFLOAT3 rot = self.GetRotation();
    rot.y += degreesPerSecond * dt;
    self.SetRotation(rot);
    if (engine::Transform* t = ScriptApi_FindTransform(self))
        t->localRotation = rot;
}
```

## Common `ScriptApi_*` (see also `api/*.md`)

| Area | APIs |
|------|------|
| Transform | `api:ScriptApi_FindTransform` |
| Prefab | `GameObject* ScriptApi_PrefabInstantiate(...)` / `ScriptApi_PrefabDestroy` — see [`api/assets.md`](api/assets.md) (`api:ScriptApi_PrefabInstantiate`, `api:ScriptApi_PrefabDestroy`) |
| Visual | `api:ScriptApi_FindVisualComponent`, `ScriptApi_Visual_PlayClip(VisualComponent*, const char*)`, crossfade `api:ScriptApi_Visual_CrossFadeClip` (v55), root motion in place `api:ScriptApi_Visual_SetRootMotion` / `api:ScriptApi_Visual_GetClipRootDelta` (v57) — [`api/render.md`](api/render.md) |
| Rigidbody 3D (v50) | `api:ScriptApi_RigidbodyGetVelocity`, `api:ScriptApi_RigidbodySetVelocity`, `api:ScriptApi_RigidbodyAddForce`, `api:ScriptApi_RigidbodyAddTorque`, angular velocity get / set — [`api/physics-3d.md`](api/physics-3d.md) |
| Scene search (v50) | `GameObject* ScriptApi_FindGameObjectByName(const char* name, bool includeInactive = false)` (`api:ScriptApi_FindGameObjectByName`), `int ScriptApi_FindGameObjectsByTag(Tag tag, GameObject** out, int capacity, bool includeInactive = false)` (`api:ScriptApi_FindGameObjectsByTag`; returns the total, writes up to `capacity`) — depth-first in scene order, includes spawned prefabs, skips objects pending destroy |
| Input actions (v52) | `api:ScriptApi_InputIsTriggered`, `api:ScriptApi_InputGetAxis`, rebinding with `api:ScriptApi_InputCaptureStart` / `api:ScriptApi_InputSaveBindings` — [`api/input.md`](api/input.md) |
| Cloth reset (v54) | `api:ScriptApi_ClothReset` — put the scene's (or one object's) cloths back to rest; [`api/physics-3d.md`](api/physics-3d.md) |
| Terrain height (v53) | `api:ScriptApi_TerrainSampleHeight` — ground height / normal under a world XZ; [`api/physics-3d.md`](api/physics-3d.md) |
| Save data (v51) | `api:ScriptApi_SaveSetInt` / `api:ScriptApi_SaveGetInt` (+ Float, Bool, String, Json), `api:ScriptApi_SaveCommit` — slots of key-value data, written only on commit; [`api/save.md`](api/save.md) |
| Patrol routes (v60) | `api:ScriptApi_PatrolRouteGetPoints` + `patrol::Update` from `mod:patrol_route` — walk an object along waypoints; [`api/ai.md`](api/ai.md) |
| Time (v50) | `api:ScriptApi_GetTimeScale` (the multiplier on `dt`: F7, pulse and game time scale), `api:ScriptApi_GetRealTimeSeconds` (unscaled wall-clock seconds since engine start) |
| Game time scale (v58) | `void ScriptApi_SetGameTimeScale(float scale)` (`api:ScriptApi_SetGameTimeScale`) / `float ScriptApi_GetGameTimeScale()` (`api:ScriptApi_GetGameTimeScale`): the world's speed until changed, Play stop or scene load. `0` pauses physics, clips, particles and cloth while scripts keep getting `OnUpdate` with `dt` 0 (move a camera through a pause with `ScriptApi_GetRealTimeSeconds`); `1` is normal; clamped 0..1, non-finite = 1. Older hosts: Set does nothing, Get returns 1. Editor F7 overrides it |
| Slow motion pulse | `void ScriptApi_Debug_PulseTimeScale(float scale, unsigned durationMs)` (`api:ScriptApi_Debug_PulseTimeScale`): game time at `scale` (clamped 0..1) for `durationMs` real ms (0 = ignored); a new pulse replaces the running one; multiplies the game time scale; ignored while F7 is not 1 |
| Render settings (v49) | `api:ScriptApi_RenderSettingSetBool`, `api:ScriptApi_RenderSettingSetNumber`, `api:ScriptApi_RenderSettingGetBool`, `api:ScriptApi_RenderSettingGetNumber` — runtime culling / LOD options by name, [`api/render.md`](api/render.md) |
| Audio | `api:ScriptApi_FindAudioComponent`, `api:ScriptApi_Audio_Play`, `api:ScriptApi_Audio_Stop` |
| Physics 3D | `ScriptApi_Physics_Raycast(...)` — [`api/physics-3d.md`](api/physics-3d.md) |
| Physics 2D | full signatures in [`api/physics-2d.md`](api/physics-2d.md) |
| Sprite | `ScriptApi_SpritePlay(GameObject*, const char* clipName, bool restart = false)` — [`api/render.md`](api/render.md) |
| Input (raw) | `api:Keyboard_GetState`, `api:KeyLogger_IsTrigger`, `api:Controller_GetLeftStick`, `api:Controller_IsPressed`, `void ScriptApi_MouseGetPosition(int& x, int& y)` |

Camera follow: `void ThirdPersonCamera_SetTarget(DirectX::XMFLOAT3* positionPtr, float* yawPtr)` / same shape for `FirstPersonCamera_SetTarget` — [`api/camera.md`](api/camera.md) (`api:ThirdPersonCamera_SetTarget`, `api:FirstPersonCamera_SetTarget`).
