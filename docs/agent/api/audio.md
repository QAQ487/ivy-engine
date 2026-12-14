# Audio

## Scene components

Registered types: `Audio` → `api:AudioComponent`, `AudioListener` → `api:AudioListenerComponent`.

Script helpers:

- `AudioComponent* ScriptApi_FindAudioComponent(engine::GameObject& object)` — `api:ScriptApi_FindAudioComponent`: the object's own `Audio` component (children are not searched), or `nullptr`.
- `void ScriptApi_Audio_Play(AudioComponent* component)` — `api:ScriptApi_Audio_Play`: starts `clipPath` from the beginning, stopping this component's previous playback first. One component plays one sound at a time; use several components to overlap.
- `void ScriptApi_Audio_Stop(AudioComponent* component)` — `api:ScriptApi_Audio_Stop`.

Both accept `nullptr`. Only WAV files load. JSON keys: [`../scene-prefab.md`](../scene-prefab.md) `Audio` fields.

Do not assign `clipPath` from a script (see [`../scripting.md`](../scripting.md)). To change the clip at run time call the component's virtual `Deserialize` with `{"clipPath": ..., "bus": ..., "volume": ..., "loop": ..., "autoPlay": ...}`; fields left out return to their defaults.
- `api:ScriptApi_AudioSetMasterVolume` / `api:ScriptApi_AudioGetMasterVolume`

## Engine singleton

`api:AudioManager` (`engine/audio/audio_manager.h`) owns devices and buses (`api:AudioType`: BGM / SFX / Voice / …). Prefer component + `ScriptApi_*` from gameplay scripts unless you need bus-level APIs (`PlayBGM`, `PlaySFX`, `SetMasterVolume`, …).

Listener sync helpers: `api:AudioListenerSync_Tick`, `api:AudioListenerSync_EnsureOnCamera` in `audio_listener_sync.h`.
