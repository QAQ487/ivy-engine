# UI

Scene canvas + element scripts. Canvas blob is the scene JSON `canvas` field.

## Canvas access

- `UICanvas* ScriptApi_SceneCanvasGetCanvas()` — `api:ScriptApi_SceneCanvasGetCanvas` → `api:UICanvas`
- `void ScriptApi_SceneCanvasSetTimerSeconds(float seconds)` — `api:ScriptApi_SceneCanvasSetTimerSeconds`
- `void ScriptApi_SceneCanvasRequestSceneFile(const char* sceneFile, bool playOnLoad)` — `api:ScriptApi_SceneCanvasRequestSceneFile`
- `UIElement* ScriptApi_UICanvasGetElement(UICanvas& canvas, const char* name)` / `UISprite* ScriptApi_UICanvasGetSprite(UICanvas& canvas, const char* name)` — `api:ScriptApi_UICanvasGetElement` / `api:ScriptApi_UICanvasGetSprite`
- `api:ScriptApi_UICanvasAddSprite` / `void ScriptApi_UICanvasRemoveElement(UICanvas& canvas, const char* name)` — `api:ScriptApi_UICanvasRemoveElement`
- `void ScriptApi_UITextSetText(UIText& text, const char* value)` — `api:ScriptApi_UITextSetText` (`api:UIText`) — always use it; the inline `UIText::SetText` allocates in the script DLL (see [`../scripting.md`](../scripting.md))
- `void ScriptApi_UIElementSetVisible(UIElement& element, bool visible)` — `api:ScriptApi_UIElementSetVisible` (`api:UIElement`)
- Sprite helpers: `api:ScriptApi_UISpriteSetTexture`, `api:ScriptApi_UISpriteSetRadial360Fill`, `api:ScriptApi_UISpriteSetFillNone`, `api:ScriptApi_UISpriteSetSourceRect` (`api:UISprite`, `api:UIAnchor`)

## Sprite texture and source rect

- `void ScriptApi_UISpriteSetTexture(UISprite& sprite, const wchar_t* texturePath)` — a `rom/...` path, e.g. `L"rom/texture/logo.png"`.
- `void ScriptApi_UISpriteSetSourceRect(UISprite& sprite, int x, int y, int width, int height)` — draws only this part of the texture. Units are texture pixels (not UV), origin at the top left. It stays set until the next call, including across `SetTexture` and size changes; the sprite's size on screen does not change. `width` or `height` of 0 draws the whole texture. One sprite sheet can be animated by stepping `x` / `y`.

## Screen shapes

The canvas is authored at 1920×1080 and x / y scale separately, so it stretches on other aspect ratios. `project.json` → `display.lockAspect16x9: true` (edit by hand) makes the runtime keep 16:9 with black bars. The runtime opens in borderless fullscreen (Alt+Enter toggles back), so do not send Alt+Enter from a script; `display.startFullscreen: false` starts it in a window.

## `api:UICanvasScript`

Separate base for UI element scripts (`ui_canvas_script.h`):

| Method | Role |
|--------|------|
| `OnCreate` / `OnUpdate` / `OnDestroy` | Element lifecycle (`UIElement& owner`) |
| `OnClick` | Button (or similar) activation |
| `Serialize` / `Deserialize` | Persist fields |

Register with `api:REGISTER_UI_SCRIPT` from `ui_canvas_script_register.h` (DLL vs static paths mirror `api:REGISTER_SCRIPT`).
