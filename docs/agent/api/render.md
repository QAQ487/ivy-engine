# Render / visuals

Script-facing helpers from `api:ScriptRuntimeApi` / `script_runtime_api.h`. Scene render toggles: [`../scene-prefab.md`](../scene-prefab.md).

## Components

| Find / type | Notes |
|-------------|--------|
| `api:ScriptApi_FindVisualComponent` | Skinned/static mesh + clips (`api:VisualComponent`). Public fields also include the mesh LOD data `lods` (level `i+1` = `lods[i]`, `maxDistance` = switch-to distance, or `screenHeight` when `lodScreenSize` is true) and `cullDistance` (0 = never); see `scene-prefab.md`. LOD applies in Play / runtime only and is skipped while `playAnimation` is on |
| `api:ScriptApi_FindMaterialComponent` | `api:MaterialComponent` |
| `api:ScriptApi_FindEffectComponent` | Effekseer-style `api:EffectComponent` |
| Scene types `visual`, `Billboard`, `SpriteRenderer`, `SpriteAnimator`, lights | Registered in `api:SceneLoader_RegisterComponentTypes` |

## Visual clips

- `void ScriptApi_Visual_PlayClip(VisualComponent* component, const char* clipName)` — `api:ScriptApi_Visual_PlayClip`
- `void ScriptApi_Visual_PlayClipLoop(VisualComponent* component, const char* clipName, bool loop)` — `api:ScriptApi_Visual_PlayClipLoop`
- `float ScriptApi_Visual_GetClipDuration(VisualComponent* component)` — `api:ScriptApi_Visual_GetClipDuration`
- `void ScriptApi_Visual_SetAnimSpeed(VisualComponent* component, float speed)` — `api:ScriptApi_Visual_SetAnimSpeed`
- `void ScriptApi_Visual_CrossFadeClip(VisualComponent* component, const char* clipName, bool loop, float fadeSeconds, bool alignRoot = false)` — `api:ScriptApi_Visual_CrossFadeClip` (v55; older hosts switch instantly like `PlayClipLoop`). `PlayClip` / `PlayClipLoop` switch pose on the next frame; this blends the pose shown now into the new clip over `fadeSeconds` (game time, smoothstep weight, bone rotations on the shortest quaternion arc; `<= 0` = instant, clamped to 10 s). The clip already playing → nothing changes. `alignRoot`: the old pose is shifted horizontally onto the new clip's first-frame root bone — set it when the script moves the object to where the old clip left the character in the same frame (e.g. under its hips bone after a dive), so the fading pose does not jump with the object. Bone reads (`TryGetBoneWorld`) see the blended pose. Example: `SamplePenaltyDirectorScript` (keeper dive and defeated loop)
- `void ScriptApi_Visual_SetRootMotion(VisualComponent* component, bool inPlace)` — `api:ScriptApi_Visual_SetRootMotion` (v57; older hosts do nothing). Same as the scene's `visual.rootMotion`: `true` = every clip of this Visual animates over the object's origin (the root bone's horizontal motion is removed, its height kept), so the script moves the object instead — e.g. a run clip whose root drifts across the pitch. Bone reads see the in-place pose. Not saved by itself; the scene JSON field is the authored value
- `bool ScriptApi_Visual_GetClipRootDelta(VisualComponent* component, const char* clipName, DirectX::XMFLOAT3& outWorldDelta)` — `api:ScriptApi_Visual_GetClipRootDelta` (v57; older hosts return `false` and zero). How far the clip's root bone travels from its first to its last frame, through the object's current rotation and scale (world units, metres for a Mixamo character at scale 0.01). Divide by `ScriptApi_Visual_GetClipDuration` (while that clip plays) for the run speed of an in-place clip. `false`: unknown clip or no skeleton. Example: `SampleCrossHeaderScript` (striker's diagonal jog)
- `bool ScriptApi_Visual_TryGetBoneWorld(VisualComponent* component, const char* boneName, DirectX::XMFLOAT3& outPos, DirectX::XMFLOAT3& outRotDeg)` — `api:ScriptApi_Visual_TryGetBoneWorld`. While off-screen animation culling is on (`render.animCullingEnabled`, default), an animated Visual that no camera / shadow pass drew last frame keeps its clip time but not its bone pose, so this returns the **last evaluated** pose; turn the option off (`ScriptApi_RenderSettingSetBool("animCullingEnabled", false)`) if gameplay reads bones of off-screen characters

## World sprites (2D)

- `bool ScriptApi_SpritePlay(GameObject* object, const char* clipName, bool restart = false)` — `api:ScriptApi_SpritePlay`
- `void ScriptApi_SpritePause(GameObject* object)` / `void ScriptApi_SpriteStop(GameObject* object)` — `api:ScriptApi_SpritePause` / `api:ScriptApi_SpriteStop`
- `void ScriptApi_SpriteSetFlip(GameObject* object, bool flipX, bool flipY)` — `api:ScriptApi_SpriteSetFlip`
- `void ScriptApi_SpriteSetTint(GameObject* object, DirectX::XMFLOAT4 tint)` — `api:ScriptApi_SpriteSetTint`

## Immediate / FX

- `api:ScriptApi_SpriteDraw` — screen-space textured quad (`texId`, x/y/width/height, source rect, angle, color)
- `api:ScriptApi_BillboardAdd` / `api:ScriptApi_BillboardAddUv` — billboards are frustum-culled when drawn (`render.billboardCullingEnabled`); a billboard fully outside the camera view is simply not drawn, so re-submit it every frame as before
- `void ScriptApi_Effect_Play(EffectComponent* component)` — `api:ScriptApi_Effect_Play`. Effects keep simulating off-screen; drawing is skipped while the effect (assumed radius `render.effectCullRadius` × scale) is outside the camera frustum (`render.effectCullingEnabled`)
- `void ScriptApi_PostFX_Burst(float rgbShift, float durationSeconds)` — `api:ScriptApi_PostFX_Burst`: an RGB split that fades out over `durationSeconds`, on top of the look below
- Post-process look (v56; older hosts return `false` and change nothing), `api:ScriptPostFx` (`mod:script_post_fx`): bloom, vignette, contrast, grayscale, noise, scanline, flicker, RGB shift, posterize, mosaic — the fields and ranges of the scene's `settings.render.postFx` (see [`../scene-prefab.md`](../scene-prefab.md)). The struct starts with its `size`; leave it as constructed.
  - `bool ScriptApi_PostFX_Get(ScriptPostFx& outFx)` — `api:ScriptApi_PostFX_Get`: the live look
  - `bool ScriptApi_PostFX_GetScene(ScriptPostFx& outFx)` — `api:ScriptApi_PostFX_GetScene`: the scene's own look (`settings.render.postFx`)
  - `bool ScriptApi_PostFX_Set(const ScriptPostFx& fx)` — `api:ScriptApi_PostFX_Set`: replaces the live look (clamped) until the next `Set`, `ResetToScene`, scene load or editor Play stop. Start from `Get` / `GetScene` and change only what you need; two scripts calling `Set` every frame overwrite each other
  - `bool ScriptApi_PostFX_ResetToScene()` — `api:ScriptApi_PostFX_ResetToScene`: back to the scene's look, cancels a burst. Call it in `OnDestroy` if the script changed the look
  - Example: `SamplePenaltyDirectorScript` with `cameraFx` (per-shot look eased in real time, goal flash; math in `SamplePenaltyFxMath.h`)
- `void ScriptApi_LineSprite_Draw(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b, float thicknessWorld, const DirectX::XMFLOAT4& color)` — `api:ScriptApi_LineSprite_Draw`
- `api:ScriptApi_DebugDrawSphereWire` / `api:ScriptApi_DebugDrawLine`
- Particles (individual particles outside the camera frustum are not drawn, simulation is unaffected — `render.billboardCullingEnabled`): `api:ScriptApi_ParticleCreateEmitter`, `api:ScriptApi_ParticleSetEmitterPosition`, `api:ScriptApi_ParticleSetEmitterEmitting`, `api:ScriptApi_ParticleStopEmitter`, `api:ScriptApi_ParticleDestroyEmitter`, `api:ScriptApi_ParticleSpawnAt`

## Runtime render settings (v49)

Change culling / LOD options of the running scene by name; nothing is written to the scene file, and a host older than v49 simply returns `false`. Numbers are clamped to the same ranges as the scene loader; unknown keys and non-finite numbers return `false` and change nothing.

- `bool ScriptApi_RenderSettingSetBool(const char* key, bool value)` / `bool ScriptApi_RenderSettingGetBool(const char* key, bool& outValue)` — `api:ScriptApi_RenderSettingSetBool` / `api:ScriptApi_RenderSettingGetBool`. Keys: `frustumCullingEnabled`, `shadowCascadeCullingEnabled`, `spriteCullingEnabled`, `lodEnabled`, `animCullingEnabled`, `lightSelectionEnabled`, `billboardCullingEnabled`, `effectCullingEnabled`, `lodDebugLabels`.
- `bool ScriptApi_RenderSettingSetNumber(const char* key, double value)` / `bool ScriptApi_RenderSettingGetNumber(const char* key, double& outValue)` — `api:ScriptApi_RenderSettingSetNumber` / `api:ScriptApi_RenderSettingGetNumber`. Keys: `lodBias` (0.1–10), `cullDistanceScale` (0.1–10), `shadowDistance` (0 = preset, otherwise 5–1000), `shadowLodOffset` (0–3), `effectCullRadius` (0.5–500), `lodForceLevel` (-1 = automatic, 0–7 forces that LOD level on every LOD mesh, limited to the levels the object has).
- Typical use: a quality menu that lowers `lodBias` / `cullDistanceScale`, or a debug key that toggles `lodDebugLabels`. The same keys work in the test bridge `set_setting` verb.

## Viewport / device

- `api:ScriptApi_GetRenderViewportWidth` / `api:ScriptApi_GetRenderViewportHeight`
- `void ScriptApi_GetGameViewportRect(float& x, float& y, float& width, float& height)` — `api:ScriptApi_GetGameViewportRect`
- `api:ScriptApi_GetBackBufferWidth` / `api:ScriptApi_GetBackBufferHeight`
- `api:ScriptApi_GetD3DDevice` / `api:ScriptApi_GetD3DDeviceContext`
- `void ScriptApi_GetCameraViewMatrix(DirectX::XMFLOAT4X4* out)` — `api:ScriptApi_GetCameraViewMatrix`
- `void ScriptApi_GetCameraProjMatrix(float width, float height, DirectX::XMFLOAT4X4* out)` — `api:ScriptApi_GetCameraProjMatrix`
