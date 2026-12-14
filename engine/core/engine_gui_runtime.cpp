// engine_gui_runtime.cpp
// Runtime-facing EngineGUI entry points.

#include "engine/scene/scene_camera.h"
#include "engine_gui.h"
#include "play_fps_overlay.h"
#include "engine/scene/scene_loader.h"
#include "engine/ecs/model_asset_cache.h"
#include "engine/ecs/game_object.h"
#include "engine/scripting/script_component.h"
#include "engine/physics/core/physics_system.h"
#include "src/app/camera/debug_camera.h"
#include "src/app/camera/third_person_camera.h"
#include "src/app/camera/first_person_camera.h"
#include "engine/rendering/d3d11/renderer.h"
#include "engine/input/mouse.h"
#include "engine/rendering/letterbox.h"
#include "libraries/nlohmann/json.hpp"

#include <Windows.h>
#include <atomic>
#include <fstream>

static bool g_runtimePlaying = false;
static std::atomic<bool> g_exitGameRequested{false};
static HWND g_runtimeWindow = nullptr;
static CameraMode g_cameraMode = CameraMode::SceneCamera;
static std::string g_activeCameraNode;
static bool g_letterbox = false;

// A true / false key under project.json "display"; missing or wrong type = fallback.
// The working directory is the executable's folder.
static bool LoadDisplayFlag(const char* key, bool fallback) {
    std::ifstream file("project.json");
    if (!file)
        return fallback;
    const nlohmann::json root = nlohmann::json::parse(file, nullptr, false);
    if (!root.is_object())
        return fallback;
    const auto display = root.find("display");
    if (display == root.end() || !display->is_object())
        return fallback;
    const auto flag = display->find(key);
    return flag != display->end() && flag->is_boolean() ? flag->get<bool>() : fallback;
}

bool EngineGUI_StartsFullscreen() {
    return LoadDisplayFlag("startFullscreen", true);
}

static bool HasThirdPersonPlayerNode(GameObject* node) {
    if (!node) return false;
    if (node->GetTag() == Tag::TAG_PLAYER)
        return true;
    for (const auto& child : node->GetChildren()) {
        if (HasThirdPersonPlayerNode(child.get()))
            return true;
    }
    return false;
}

static bool HasThirdPersonPlayer() {
    for (const auto& node : SceneLoader_GetSceneNodes()) {
        if (node && HasThirdPersonPlayerNode(node.get()))
            return true;
    }
    return false;
}

static void EnterRuntimePlay() {
    SnapshotSceneStartTransforms();
    SyncSceneRuntime();
    // Match editor StartPlay: seed swept-collision previous poses so the first
    // ResolveCollisions after a sync load does not sweep from (0,0,0).
    PhysicsSystem_SavePositions();
    g_runtimePlaying = true;
    DebugCamera_SetEnabled(false);
    SceneCameraBeginPlay();
    const bool hideCursor =
        ((g_cameraMode == CameraMode::ThirdPerson) || (g_cameraMode == CameraMode::FirstPerson))
        && HasThirdPersonPlayer();
    ThirdPersonCamera_ShowCursor(!hideCursor);
}

void EngineGUI_Initialize(HWND hwnd, ID3D11Device* /*device*/,
    ID3D11DeviceContext* /*context*/)
{
    g_runtimeWindow = hwnd;
    g_exitGameRequested.store(false);
    // display.lockAspect16x9: black bars instead of filling other window shapes.
    g_letterbox = LoadDisplayFlag("lockAspect16x9", false);
    PlayFpsOverlay::LoadFromFile();
    ModelAssetCache::Instance().RefreshAssetDirectory();
    SceneLoader_Initialize(false);
}

void EngineGUI_Finalize() {
    SceneLoader_Finalize();
    g_runtimePlaying = false;
    g_activeCameraNode.clear();
}

void EngineGUI_Update(double elapsed_time) {
    if (g_exitGameRequested.exchange(false)) {
        if (g_runtimeWindow) PostMessageW(g_runtimeWindow, WM_APP + 48, 0, 0);
        return;
    }
    if (!g_runtimePlaying) return;

    // In the editor build, engine_gui.cpp owns updating the scene graph while playing.
    // The runtime host must do the same so scripts/components run.
    // TAG_PLAYER roots are updated by GameScene's player batch (after
    // FrameTransformSnapshot_Capture) so they can run on workers.
    for (auto& node : SceneLoader_GetSceneNodes()) {
        if (!node || node->GetTag() == Tag::TAG_PLAYER)
            continue;
        node->Update(elapsed_time);
    }
}

void EngineGUI_Draw() {
}

void EngineGUI_OnBackbufferResized() {
}

void EngineGUI_DrawSelectionIndicator() {
}

bool EngineGUI_IsPlaying() {
    return g_runtimePlaying;
}

PlayMode EngineGUI_GetPlayMode() {
    return g_runtimePlaying ? PlayMode::Fullscreen : PlayMode::None;
}

bool EngineGUI_PreferPlayVisuals() {
    return g_runtimePlaying;
}

bool EngineGUI_IsSceneAssetPreloadActive() {
    return false;
}

bool EngineGUI_IsDebugCameraPlayInputActive() {
    return false;
}

bool EngineGUI_IsOnStart() {
    return !g_runtimePlaying;
}

void EngineGUI_StartPlay(PlayMode /*mode*/) {
    EnterRuntimePlay();
}

void EngineGUI_RequestExitGame() { g_exitGameRequested.store(true); }

void EngineGUI_RequestBridgeHostQuit() {
    // Runtime: same confirmed-exit path as in-game ExitGame / bridge quit.
    EngineGUI_RequestExitGame();
}

void EngineGUI_StopPlay() {
    TeardownScenePlaySession(true);
    g_runtimePlaying = false;
    DebugCamera_SetEnabled(false);
    SyncSceneRuntime();
}

void EngineGUI_SetEnabled(bool /*enabled*/) {
}

bool EngineGUI_IsEnabled() {
    return false;
}

void EngineGUI_GetGameViewportRect(float& x, float& y, float& width, float& height) {
    x = 0.0f;
    y = 0.0f;
    width = static_cast<float>(GetBackBufferWidth());
    height = static_cast<float>(GetBackBufferHeight());
    if (g_letterbox) {
        const letterbox::Rect r = letterbox::Fit(width, height);
        x = r.x;
        y = r.y;
        width = r.width;
        height = r.height;
    }
}

bool EngineGUI_SaveToFile(const char* filename) {
    return SceneLoader_SaveToFile(filename);
}

bool EngineGUI_LoadFromFile(const char* filename) {
    if (!SceneLoader_LoadFromFile(filename))
        return false;
    EnterRuntimePlay();
    return true;
}

const std::string& EngineGUI_GetDefaultScenePath() {
    return SceneLoader_GetDefaultScenePath();
}

std::string EngineGUI_ResolveStartupScenePath() {
    return {};
}

CameraMode EngineGUI_GetCameraMode() {
    return g_cameraMode;
}

void EngineGUI_SetCameraMode(CameraMode mode) {
    g_cameraMode = mode;
}

const std::string& EngineGUI_GetActiveCameraNodeName() {
    return g_activeCameraNode;
}

void EngineGUI_SetActiveCameraNodeName(const std::string& name) {
    g_activeCameraNode = name;
}

bool EngineGUI_IsUiOverlayVisible() {
    return true;
}

void EngineGUI_SetUiOverlayVisible(bool /*visible*/) {
}

EditorEditMode EngineGUI_GetEditMode() {
    return EditorEditMode::Scene3D;
}

void EngineGUI_SetEditMode(EditorEditMode /*mode*/) {
}

bool EngineGUI_IsUiEditMode() {
    return false;
}

bool EngineGUI_MouseToViewportLocal(float& x, float& y) {
    int mx = 0;
    int my = 0;
    Mouse_GetPosition(mx, my);
    float vx, vy, vw, vh;
    EngineGUI_GetGameViewportRect(vx, vy, vw, vh);
    x = static_cast<float>(mx) - vx;
    y = static_cast<float>(my) - vy;
    return x >= 0.0f && y >= 0.0f && x <= vw && y <= vh;
}

bool EngineGUI_IsSceneGraphObject(GameObject* obj) {
    return SceneLoader_IsSceneGraphObject(obj);
}

void DrawEditorSceneProxies() {
}
