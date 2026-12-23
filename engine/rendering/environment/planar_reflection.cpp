// planar_reflection.cpp
// See planar_reflection.h.

#include "planar_reflection.h"

#include "camera.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "engine/rendering/d3d11/renderer.h"
#include "engine/rendering/d3d11/shader.h"
#include "engine/rendering/environment/planar_reflection_math.h"
#include "engine/rendering/lighting/lighting.h"
#include "engine/scene/render_settings.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;

namespace {
constexpr UINT kSrvSlot = 10;     // t10
constexpr UINT kCbSlot = 9;       // b9
constexpr UINT kSamplerSlot = 3;  // s3
constexpr UINT kMipLevels = 6;    // the blurriest reflection reads the last one
// Clip a little above the plane: flat decals lying on the ground must not cover the picture.
constexpr float kClipLift = 0.02f;

struct ReflectionCB {
    float origin[2];
    float invSize[2];
    float strength;
    float blur;
    float height;
    float maxMip;
};
static_assert(sizeof(ReflectionCB) == 32, "ReflectionCB must match LightingCommon.hlsli");

ID3D11Device* g_dev = nullptr;
ID3D11DeviceContext* g_ctx = nullptr;
ID3D11Buffer* g_cb = nullptr;
ID3D11SamplerState* g_sampler = nullptr;
ID3D11Texture2D* g_color = nullptr;
ID3D11RenderTargetView* g_rtv = nullptr;
ID3D11ShaderResourceView* g_srv = nullptr;
ID3D11Texture2D* g_depth = nullptr;
ID3D11DepthStencilView* g_dsv = nullptr;
UINT g_width = 0;
UINT g_height = 0;

ID3D11RenderTargetView* g_savedRtv = nullptr;
ID3D11DepthStencilView* g_savedDsv = nullptr;
bool g_passActive = false;
bool g_ready = false;  // the picture belongs to this frame
ReflectionCB g_frame {};

template <class T>
void Release(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

void ReleaseTargets() {
    Release(g_dsv);
    Release(g_depth);
    Release(g_srv);
    Release(g_rtv);
    Release(g_color);
    g_width = g_height = 0;
}

bool EnsureTargets(UINT width, UINT height) {
    if (g_color && width == g_width && height == g_height)
        return true;
    ReleaseTargets();

    D3D11_TEXTURE2D_DESC td {};
    td.Width = width;
    td.Height = height;
    td.MipLevels = kMipLevels;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    td.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    D3D11_TEXTURE2D_DESC dd = td;
    dd.MipLevels = 1;
    dd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    dd.MiscFlags = 0;
    if (FAILED(g_dev->CreateTexture2D(&td, nullptr, &g_color))
        || FAILED(g_dev->CreateRenderTargetView(g_color, nullptr, &g_rtv))
        || FAILED(g_dev->CreateShaderResourceView(g_color, nullptr, &g_srv))
        || FAILED(g_dev->CreateTexture2D(&dd, nullptr, &g_depth))
        || FAILED(g_dev->CreateDepthStencilView(g_depth, nullptr, &g_dsv))) {
        ReleaseTargets();
        return false;
    }
    g_width = width;
    g_height = height;
    return true;
}
} // namespace

namespace PlanarReflection {

bool Initialize(ID3D11Device* device, ID3D11DeviceContext* context) {
    Finalize();
    g_dev = device;
    g_ctx = context;
    if (!g_dev || !g_ctx) return false;

    D3D11_BUFFER_DESC bd {};
    bd.Usage = D3D11_USAGE_DEFAULT;
    bd.ByteWidth = sizeof(ReflectionCB);
    bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SAMPLER_DESC sd {};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.MaxLOD = D3D11_FLOAT32_MAX;
    if (FAILED(g_dev->CreateBuffer(&bd, nullptr, &g_cb))
        || FAILED(g_dev->CreateSamplerState(&sd, &g_sampler))) {
        hal::DebugWriteA("[PlanarReflection] cannot create D3D objects; reflections disabled\n");
        Finalize();
        return false;
    }
    return true;
}

void Finalize() {
    if (g_passActive) EndPass();
    g_ready = false;
    ReleaseTargets();
    Release(g_sampler);
    Release(g_cb);
    g_dev = nullptr;
    g_ctx = nullptr;
}

bool BeginPass(const Camera& camera, float x, float y, float width, float height, PassView& out) {
    g_ready = false;
    const auto& settings = RenderSettings_GetConst().reflection;
    if (!g_cb || g_passActive || !settings.enabled || camera.position.y <= settings.height + kClipLift)
        return false;

    XMFLOAT4X4 mainView, mainProj, view, proj;
    XMStoreFloat4x4(&mainView, camera.GetViewMatrix());
    XMStoreFloat4x4(&mainProj, camera.GetProjMatrix(width, height));
    planar_reflection::MirrorView(&mainView.m[0][0], settings.height, &view.m[0][0]);
    if (!planar_reflection::ClipBelow(&view.m[0][0], &mainProj.m[0][0],
            settings.height + kClipLift, &proj.m[0][0]))
        return false;

    const float w = std::floor((std::max)(width * settings.resolutionScale, 32.0f));
    const float h = std::floor((std::max)(height * settings.resolutionScale, 32.0f));
    if (!EnsureTargets(static_cast<UINT>(w), static_cast<UINT>(h)))
        return false;

    g_frame = { { x, y }, { 1.0f / width, 1.0f / height }, 0.0f, 0.0f, settings.height,
        static_cast<float>(kMipLevels - 1) };

    g_ctx->OMGetRenderTargets(1, &g_savedRtv, &g_savedDsv);
    g_ctx->OMSetRenderTargets(1, &g_rtv, g_dsv);
    const XMFLOAT4& cc = RenderSettings_GetConst().clearColor;
    const float clear[4] = { cc.x, cc.y, cc.z, 1.0f };
    g_ctx->ClearRenderTargetView(g_rtv, clear);
    g_ctx->ClearDepthStencilView(g_dsv, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
    SetRenderViewport(0.0f, 0.0f, w, h);

    out.view = XMLoadFloat4x4(&view);
    out.proj = XMLoadFloat4x4(&proj);
    Shader_SetViewMatrix(out.view);
    Shader_SetProjectionMatrix(out.proj);
    Shader_SetUseExternalVP(true);  // otherwise model draws load the main camera
    const XMFLOAT3 eye = { camera.position.x, 2.0f * settings.height - camera.position.y, camera.position.z };
    Lighting::SetEyeOverride(&eye);
    g_passActive = true;
    return true;
}

void EndPass() {
    if (!g_passActive) return;
    g_passActive = false;
    Shader_SetUseExternalVP(false);
    Lighting::SetEyeOverride(nullptr);
    g_ctx->OMSetRenderTargets(1, &g_savedRtv, g_savedDsv);
    Release(g_savedRtv);
    Release(g_savedDsv);
    g_ctx->GenerateMips(g_srv);
    g_ready = true;
}

bool IsPassActive() { return g_passActive; }

void EndFrame() { g_ready = false; }

bool BindSurface(float strength, float blur) {
    if (!g_ready || strength <= 0.0f) return false;
    ReflectionCB cb = g_frame;
    cb.strength = strength;
    cb.blur = blur;
    g_ctx->UpdateSubresource(g_cb, 0, nullptr, &cb, 0, 0);
    g_ctx->PSSetConstantBuffers(kCbSlot, 1, &g_cb);
    g_ctx->PSSetSamplers(kSamplerSlot, 1, &g_sampler);
    g_ctx->PSSetShaderResources(kSrvSlot, 1, &g_srv);
    return true;
}

void UnbindSurface() {
    // An unbound buffer reads as 0: strength 0, no reflection.
    ID3D11Buffer* noBuffer = nullptr;
    ID3D11ShaderResourceView* noSrv = nullptr;
    g_ctx->PSSetConstantBuffers(kCbSlot, 1, &noBuffer);
    g_ctx->PSSetShaderResources(kSrvSlot, 1, &noSrv);
}

} // namespace PlanarReflection
