// anim_cull_view.cpp
// Animation culling debug view. See anim_cull_view.h.

#include "anim_cull_view.h"

#include "engine/core/engine_gui.h"
#include "engine/debug_draw/debug_text.h"
#include "engine/rendering/culling/frustum_cull.h"
#include "engine/rendering/culling/fx_cull.h"
#include "engine/rendering/culling/lod_state.h"
#include "engine/rendering/culling/shadow_cascade_cull.h"
#include "engine/rendering/d3d11/renderer.h"
#include "engine/rendering/d3d11/shader.h"
#include "engine/rendering/sprite/sprite.h"
#include "engine/rendering/sprite/texture.h"
#include "engine/scene/render_settings.h"
#include "engine/scene/scene_loader.h"
#include "src/app/camera/camera.h"

#include <cmath>
#include <cstdio>
#include <string>

using namespace DirectX;

namespace {
// Design pixels at a 1080 px high viewport.
constexpr float kMargin = 16.0f;
constexpr float kCameraW = 560.0f;
constexpr float kCameraH = 420.0f;
constexpr float kCameraViewHeight = 20.0f;  // metres
constexpr float kCameraAhead = 11.5f;       // view centre, metres ahead (+Z) of the main camera
constexpr float kCameraPitchDeg = 55.0f;    // tilted, so the poses stay readable
constexpr float kCameraDistance = 50.0f;

void DrawImage(int id, float centreX, float centreY, float width, float height,
               float angleDeg = 0.0f) {
    if (id < 0) return;
    Sprite_Draw(id, centreX - width * 0.5f, centreY - height * 0.5f, width, height, 0, 0,
        static_cast<int>(TextureGetWidth(id)), static_cast<int>(TextureGetHeight(id)), angleDeg);
}

// Looked up once per overlay draw: TextureLoad resolves the path on every call.
struct Images {
    int camera, edge, frame, legend;
};
Images LoadImages() {
    const auto load = [](const wchar_t* name) {
        return TextureLoad((std::wstring(L"rom/texture/anim_cull/") + name).c_str());
    };
    return { load(L"camera.png"), load(L"edge.png"), load(L"pip_frame.png"),
             load(L"legend.png") };
}

XMMATRIX TopView() {
    const XMFLOAT3 cam = GetCamera().position;
    const float pitch = XMConvertToRadians(kCameraPitchDeg);
    const XMVECTOR target = XMVectorSet(cam.x, 0.0f, cam.z + kCameraAhead, 1.0f);
    const XMVECTOR back = XMVectorSet(0.0f, std::sin(pitch), -std::cos(pitch), 0.0f);
    return XMMatrixLookAtLH(XMVectorAdd(target, XMVectorScale(back, kCameraDistance)), target,
        XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
}

XMMATRIX TopProjection() {
    return XMMatrixOrthographicLH(kCameraViewHeight * kCameraW / kCameraH, kCameraViewHeight,
        0.1f, 100.0f);
}

void DrawLine(int image, XMFLOAT2 from, XMFLOAT2 to, float thickness) {
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    DrawImage(image, (from.x + to.x) * 0.5f, (from.y + to.y) * 0.5f,
        std::sqrt(dx * dx + dy * dy), thickness, XMConvertToDegrees(std::atan2(dy, dx)));
}
}  // namespace

bool AnimCullView_IsActive() {
    return RenderSettings_GetConst().animCullingDebugView && !SceneLoader_Is2D()
        && EngineGUI_IsPlaying();
}

bool AnimCullView_BeginCamera(float viewportX, float viewportY, float viewportWidth, float viewportHeight) {
    if (!AnimCullView_IsActive() || viewportHeight <= 0.0f) return false;

    ID3D11DepthStencilView* depth = nullptr;
    GetDeviceContext()->OMGetRenderTargets(0, nullptr, &depth);
    if (!depth) return false;
    GetDeviceContext()->ClearDepthStencilView(depth, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    depth->Release();

    const float scale = viewportHeight / 1080.0f;
    SetRenderViewport(viewportX + kMargin * scale, viewportY + kMargin * scale,
        kCameraW * scale, kCameraH * scale);

    Shader3D_Begin(RenderSettings_GetDefaultShader());
    SetDepthEnable(true);
    Shader_SetViewMatrix(TopView());
    Shader_SetProjectionMatrix(TopProjection());
    Shader_SetUseExternalVP(true);  // otherwise model draws load the main camera
    Lod_SetObserverPass(true);
    return true;
}

void AnimCullView_EndCamera() {
    Lod_SetObserverPass(false);
    Shader_SetUseExternalVP(false);
}

void AnimCullView_DrawOverlay() {
    if (!AnimCullView_IsActive()) return;
    float viewportX, viewportY, viewportWidth, viewportHeight;
    EngineGUI_GetGameViewportRect(viewportX, viewportY, viewportWidth, viewportHeight);
    if (viewportWidth <= 0.0f || viewportHeight <= 0.0f) return;

    const Images images = LoadImages();
    XMFLOAT4X4 view;
    XMStoreFloat4x4(&view, GetCamera().GetViewMatrix());
    const float yaw = std::atan2(view._13, view._33);
    const XMFLOAT3 cam = GetCamera().position;
    const float halfFov = std::atan(Lod_GetTanHalfFov() * viewportWidth / viewportHeight);
    const float scale = viewportHeight / 1080.0f;
    const float icon = 30.0f * scale;

    // Top-down camera: frame, field of view and camera icon over the 3D picture.
    const float viewX = viewportX + kMargin * scale;
    const float viewY = viewportY + kMargin * scale;
    const float viewW = kCameraW * scale;
    const float viewH = kCameraH * scale;
    // Project ground points so the field of view lies on the floor of the tilted picture.
    const XMMATRIX topViewProj = TopView() * TopProjection();
    const auto onPicture = [&](float worldX, float worldZ) {
        XMFLOAT3 ndc;
        XMStoreFloat3(&ndc, XMVector3TransformCoord(XMVectorSet(worldX, 0.0f, worldZ, 1.0f), topViewProj));
        return XMFLOAT2{ viewX + (ndc.x * 0.5f + 0.5f) * viewW, viewY + (0.5f - ndc.y * 0.5f) * viewH };
    };
    const XMFLOAT2 viewCam = onPicture(cam.x, cam.z);
    for (const float side : { -halfFov, halfFov }) {
        // Shortened until the far end is inside the picture.
        float length = 24.0f;
        XMFLOAT2 end{};
        for (; length > 1.0f; length -= 1.0f) {
            end = onPicture(cam.x + std::sin(yaw + side) * length, cam.z + std::cos(yaw + side) * length);
            if (end.x >= viewX && end.x <= viewX + viewW && end.y >= viewY && end.y <= viewY + viewH)
                break;
        }
        DrawLine(images.edge, viewCam, end, 8.0f * scale);
    }
    DrawImage(images.camera, viewCam.x, viewCam.y, icon, icon,
        XMConvertToDegrees(yaw));
    DrawImage(images.frame, viewX + viewW * 0.5f,
        viewY + viewH * 0.5f, viewW, viewH);

    const float legendY = viewY + viewH + 6.0f * scale;
    const float legendH = 162.0f * scale;
    DrawImage(images.legend, viewX + viewW * 0.5f, legendY + legendH * 0.5f, viewW, legendH);

    hal::DebugText text(GetDevice(), GetDeviceContext(),
        static_cast<UINT>(GetBackBufferWidth()), static_cast<UINT>(GetBackBufferHeight()),
        0.0f, 0.0f, 0, 0, 20.0f * scale, 11.0f * scale);
    const auto put = [&](float x, float y, const char* value,
                         XMFLOAT4 color = { 0.95f, 0.97f, 1.0f, 1.0f }) {
        float w = 0.0f, h = 0.0f;
        text.MeasureText(value, w, h);
        text.SetOffset(x, y - h * 0.5f);
        text.SetText(value, color);
        text.Draw();
        text.Clear();
    };
    put(viewX + 34.0f * scale, viewY + 22.0f * scale, "TOP CAMERA");

    const FrustumCullStats frustum = FrustumCull_GetLastStats();
    const ShadowCascadeCullStats shadow = ShadowCascadeCull_GetLastStats();
    const LodStats lod = Lod_GetLastStats();
    const AnimCullStats anim = Lod_GetLastAnimStats();
    const FxCullStats fx = FxCull_GetLastStats();
    int lodFar = 0;
    for (int level = 2; level < kLodMaxLevels; ++level)
        lodFar += lod.drawn[level];

    const float left = viewX + 14.0f * scale;
    const float right = viewX + 290.0f * scale;
    const auto row = [&](int index) { return legendY + (22.0f + 24.0f * index) * scale; };
    char value[64];
    const auto count = [&](float x, int line, const char* format, int a, int b) {
        std::snprintf(value, sizeof(value), format, a, b);
        put(x, row(line), value);
    };
    count(left, 0, "frustum culled %d/%d", frustum.culled, frustum.considered);
    count(right, 0, "distance culled %d/%d", lod.culledByDistance, lod.considered);
    count(left, 1, "anim skipped %d/%d", anim.skipped, anim.skipped + anim.updated);
    count(right, 1, "shadow culled %d/%d", shadow.culled, shadow.considered);
    count(left, 2, "billboards cut %d/%d", fx.billboardCulled, fx.billboardConsidered);
    count(right, 2, "particles cut %d/%d", fx.particleCulled, fx.particleConsidered);
    std::snprintf(value, sizeof(value), "LOD drawn  L0 %d  L1 %d  L2+ %d",
        lod.drawn[0], lod.drawn[1], lodFar);
    put(left, row(3), value);

    // Colours of the top camera's picture.
    put(left, row(4), "drawn L0", { 0.3f, 1.0f, 0.45f, 1.0f });
    put(left + 130.0f * scale, row(4), "L1", { 1.0f, 0.95f, 0.2f, 1.0f });
    put(left + 180.0f * scale, row(4), "L2+", { 1.0f, 0.6f, 0.15f, 1.0f });
    put(right, row(4), "shadow only", { 0.4f, 0.65f, 1.0f, 1.0f });
    put(left, row(5), "frustum culled", { 1.0f, 0.3f, 0.3f, 1.0f });
    put(right, row(5), "distance culled", { 0.95f, 0.45f, 1.0f, 1.0f });
}
