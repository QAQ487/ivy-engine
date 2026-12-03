// cloth_renderer.cpp
// See cloth_renderer.h (ADR 0012).

#include "engine/cloth/cloth_renderer.h"

#include "engine/ecs/cloth_component.h"
#include "engine/core/content_path.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "engine/rendering/culling/frustum_cull.h"
#include "engine/rendering/culling/shadow_cascade_cull.h"
#include "engine/rendering/d3d11/renderer.h"
#include "engine/rendering/d3d11/shader.h"
#include "engine/rendering/lighting/shadow.h"
#include "engine/rendering/lighting/shadow_volume.h"
#include "engine/rendering/sprite/texture.h"
#include "engine/scene/render_settings.h"
#include "camera.h"

#include <d3d11.h>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

using namespace DirectX;

namespace {

// Must match ClothPixelBuffer in ClothCommon.hlsli.
struct ClothPixelCB {
    float alphaCutoff;
    float mipAlphaScale;
    float pad[2];
};
static_assert(sizeof(ClothPixelCB) % 16 == 0, "ClothPixelCB must be 16-byte aligned");

constexpr UINT kClothPixelCBSlot = 7;
constexpr float kMipAlphaScale = 0.35f;

ID3D11PixelShader* s_ps = nullptr;
ID3D11PixelShader* s_psShadow = nullptr;
ID3D11Buffer* s_cb = nullptr;
bool s_sharedFailed = false;
// Two-sided copies of the rasterizer states the passes bind (camera, shadow bias, ...).
std::vector<std::pair<D3D11_RASTERIZER_DESC, ID3D11RasterizerState*>> s_twoSided;

std::vector<cloth::Vec3> s_normals; // scratch
std::vector<VERTEX_3D> s_vertices;  // scratch

template <class T> void SafeRelease(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}

bool LoadPixelShader(ID3D11Device* dev, const char* romPath, ID3D11PixelShader** out) {
    std::ifstream f(content_path::ReadableFileCurrent(romPath), std::ios::binary | std::ios::ate);
    std::vector<char> code;
    if (f) {
        code.resize(static_cast<size_t>(f.tellg()));
        f.seekg(0, std::ios::beg);
        f.read(code.data(), static_cast<std::streamsize>(code.size()));
    }
    if (!f || code.empty() || FAILED(dev->CreatePixelShader(code.data(), code.size(), nullptr, out))) {
        hal::DebugWriteA((std::string("[Cloth] cannot load ") + romPath +
                          " (build the project to generate .cso files); cloth is not drawn\n").c_str());
        return false;
    }
    return true;
}

bool EnsureShared() {
    if (s_ps && s_psShadow && s_cb)
        return true;
    if (s_sharedFailed)
        return false;
    ID3D11Device* dev = GetDevice();
    if (!dev)
        return false;
    D3D11_BUFFER_DESC cbd {};
    cbd.ByteWidth = sizeof(ClothPixelCB);
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    const bool ok = LoadPixelShader(dev, "rom/shader/PixelShaderCloth.cso", &s_ps)
        && LoadPixelShader(dev, "rom/shader/PixelShaderClothShadow.cso", &s_psShadow)
        && SUCCEEDED(dev->CreateBuffer(&cbd, nullptr, &s_cb));
    if (!ok) {
        SafeRelease(s_ps);
        SafeRelease(s_psShadow);
        SafeRelease(s_cb);
        s_sharedFailed = true;
        return false;
    }
    return true;
}

// The bound rasterizer state with culling off (cached per source description).
ID3D11RasterizerState* TwoSidedState(ID3D11RasterizerState* current) {
    D3D11_RASTERIZER_DESC desc {};
    if (current) {
        current->GetDesc(&desc);
    } else {
        desc.FillMode = D3D11_FILL_SOLID;
        desc.CullMode = D3D11_CULL_BACK;
        desc.DepthClipEnable = TRUE;
    }
    desc.CullMode = D3D11_CULL_NONE;
    for (auto& entry : s_twoSided) {
        if (std::memcmp(&entry.first, &desc, sizeof(desc)) == 0)
            return entry.second;
    }
    ID3D11Device* dev = GetDevice();
    ID3D11RasterizerState* state = nullptr;
    if (!dev || FAILED(dev->CreateRasterizerState(&desc, &state)))
        return nullptr;
    s_twoSided.emplace_back(desc, state);
    return state;
}

// Index buffer (on rebuild) and vertex positions / normals (when they changed).
bool Upload(ClothComponent& cc) {
    const cloth::ClothInstance& inst = cc.Instance();
    const cloth::Cloth& c = inst.GetCloth();
    ID3D11Device* dev = GetDevice();
    ID3D11DeviceContext* ctx = GetDeviceContext();
    if (!dev || !ctx || c.indices.empty() || c.vertexParticle.empty())
        return false;

    if (cc.uploadedTopology != inst.TopologyVersion() || !cc.vertexBuffer || !cc.indexBuffer) {
        cc.ReleaseGpu();
        D3D11_BUFFER_DESC ibd {};
        ibd.ByteWidth = static_cast<UINT>(c.indices.size() * sizeof(std::uint32_t));
        ibd.Usage = D3D11_USAGE_IMMUTABLE;
        ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;
        D3D11_SUBRESOURCE_DATA init {};
        init.pSysMem = c.indices.data();
        D3D11_BUFFER_DESC vbd {};
        vbd.ByteWidth = static_cast<UINT>(c.vertexParticle.size() * sizeof(VERTEX_3D));
        vbd.Usage = D3D11_USAGE_DYNAMIC;
        vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        vbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(dev->CreateBuffer(&ibd, &init, &cc.indexBuffer)) ||
            FAILED(dev->CreateBuffer(&vbd, nullptr, &cc.vertexBuffer))) {
            cc.ReleaseGpu();
            hal::DebugWriteA("[Cloth] creating the cloth buffers failed\n");
            return false;
        }
        cc.vertexCapacity = static_cast<std::uint32_t>(c.vertexParticle.size());
        cc.indexCount = static_cast<std::uint32_t>(c.indices.size());
        cc.uploadedTopology = inst.TopologyVersion();
        cc.uploadedPositions = ~0ull;
    }

    if (cc.uploadedPositions != inst.PositionsVersion()) {
        cloth::ComputeNormals(c, s_normals);
        s_vertices.resize(c.vertexParticle.size());
        for (size_t v = 0; v < c.vertexParticle.size(); ++v) {
            const uint32_t p = c.vertexParticle[v];
            const cloth::Vec3& x = c.position[p];
            const cloth::Vec3& n = s_normals[p];
            VERTEX_3D& out = s_vertices[v];
            out.Position = XMFLOAT3(x.x, x.y, x.z);
            out.Normal = XMFLOAT3(n.x, n.y, n.z);
            out.Diffuse = XMFLOAT4(1.0f, 1.0f, 1.0f, 1.0f);
            out.TexCoord = XMFLOAT2(c.u[v], c.v[v]);
        }
        D3D11_MAPPED_SUBRESOURCE mapped {};
        if (FAILED(ctx->Map(cc.vertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return false;
        std::memcpy(mapped.pData, s_vertices.data(), s_vertices.size() * sizeof(VERTEX_3D));
        ctx->Unmap(cc.vertexBuffer, 0);
        const cloth::Bounds b = cloth::ComputeBounds(c);
        cc.boundsValid = b.valid;
        cc.boundsMin = XMFLOAT3(b.min.x, b.min.y, b.min.z);
        cc.boundsMax = XMFLOAT3(b.max.x, b.max.y, b.max.z);
        cc.uploadedPositions = inst.PositionsVersion();
    }
    return true;
}

MATERIAL ClothMaterial(const cloth::Settings& s, bool hasTexture) {
    MATERIAL m {};
    m.Diffuse = XMFLOAT4(s.colorR, s.colorG, s.colorB, hasTexture ? 1.0f : 0.0f);
    m.Ambient = XMFLOAT4(0.30f, 0.30f, 0.30f, 0.6f);
    // Same roughness mapping as MaterialComponent / terrain; cloth is never metallic.
    m.Shininess = 2.0f + (1.0f - s.roughness) * 254.0f;
    m.Roughness = s.roughness;
    m.Metallic = 0.0f;
    m.Specular = XMFLOAT4(0.04f, 0.04f, 0.04f, 0.5f);
    m.Emission = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
    m.NormalStrength = 0.0f;
    m.ShadeSteps = 3.0f;
    m.ShadeSmoothness = 0.05f;
    m.SpecularThreshold = 0.85f;
    m.OutlineWidth = 0.0f;
    m.OutlineColor = XMFLOAT4(0.05f, 0.05f, 0.08f, 1.0f);
    m.ShadowTint = XMFLOAT4(0.6f, 0.65f, 0.85f, 1.0f);
    m.UseRamp = 0.0f;
    m.RimStrength = 0.0f;
    return m;
}

} // namespace

void ClothRenderer_Draw(ClothComponent& cc) {
    if (!cc.settings.enabled || ShadowVolume::IsPassActive())
        return;
    const bool shadowPass = Shadow::GetRenderingLightIndex() >= 0;
    if (shadowPass && !cc.settings.castShadows)
        return;
    // Drawn before the first ClothSystem_Update tick (e.g. right after a load).
    if (!cc.Instance().EnsureBuilt(cc.settings, cc.OwnerPlacement()) || !EnsureShared() || !Upload(cc))
        return;
    ID3D11DeviceContext* ctx = GetDeviceContext();
    if (!ctx || !cc.boundsValid)
        return;

    // Visibility: camera frustum in the main pass, open-near light frustum per cascade.
    const RenderSettingsData& rs = RenderSettings_GetConst();
    frustum_cull::Aabb box;
    box.min = cc.boundsMin;
    box.max = cc.boundsMax;
    box.valid = true;
    if (!shadowPass && rs.frustumCullingEnabled && FrustumCull_IsMainPassActive()) {
        FrustumCull_RecordConsidered();
        if (!frustum_cull::AabbIntersectsFrustum(box, FrustumCull_GetPlanes())) {
            FrustumCull_RecordCulled();
            return;
        }
        FrustumCull_RecordDrawn();
    }
    if (shadowPass && rs.shadowCascadeCullingEnabled && ShadowCascadeCull_IsCascadePassActive() &&
        !frustum_cull::AabbIntersectsFrustumOpenNear(box, ShadowCascadeCull_GetPlanes()))
        return;

    // Regular 3D state (camera / light matrices, lights, shadows), particles are already
    // in world space; then swap in the cloth pixel shader.
    SetDepthEnable(true);
    if (!Shader_IsExternalVP()) {
        const auto& camera = GetCamera();
        Shader_SetProjectionMatrix(camera.GetProjMatrix(GetRenderViewportWidth(), GetRenderViewportHeight()));
        Shader_SetViewMatrix(camera.GetViewMatrix());
    }
    Shader_SetWorldMatrix(XMMatrixIdentity());
    Shader_SetSkinPalette(nullptr, 0, false);
    Shader3D_Begin(Shader3DVariant::Standard);

    ID3D11ShaderResourceView* texture = cc.GetTextureSRV();
    Shader_SetMaterial(ClothMaterial(cc.settings, texture != nullptr));
    ID3D11ShaderResourceView* albedo = texture ? texture : TextureGetSRV(TextureGetWhiteTexture());
    ctx->PSSetShaderResources(0, 1, &albedo);
    if (!shadowPass) {
        ID3D11ShaderResourceView* nullSrv = nullptr;
        ctx->PSSetShaderResources(5, 1, &nullSrv); // no normal map
        ctx->PSSetShaderResources(6, 1, &nullSrv); // no toon ramp
    }
    ClothPixelCB cb {};
    cb.alphaCutoff = cc.settings.alphaCutoff;
    cb.mipAlphaScale = kMipAlphaScale;
    ctx->UpdateSubresource(s_cb, 0, nullptr, &cb, 0, 0);
    ctx->PSSetConstantBuffers(kClothPixelCBSlot, 1, &s_cb);
    ctx->PSSetShader(shadowPass ? s_psShadow : s_ps, nullptr, 0);

    ID3D11RasterizerState* saved = nullptr;
    ctx->RSGetState(&saved);
    if (ID3D11RasterizerState* twoSided = TwoSidedState(saved))
        ctx->RSSetState(twoSided);

    const UINT stride = sizeof(VERTEX_3D);
    const UINT offset = 0;
    ctx->IASetVertexBuffers(0, 1, &cc.vertexBuffer, &stride, &offset);
    ctx->IASetIndexBuffer(cc.indexBuffer, DXGI_FORMAT_R32_UINT, 0);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->DrawIndexed(cc.indexCount, 0, 0);

    ctx->RSSetState(saved);
    SafeRelease(saved);
    Shader3D_Begin(RenderSettings_GetDefaultShader());
}

void ClothRenderer_Finalize() {
    SafeRelease(s_ps);
    SafeRelease(s_psShadow);
    SafeRelease(s_cb);
    for (auto& entry : s_twoSided) SafeRelease(entry.second);
    s_twoSided.clear();
    s_sharedFailed = false;
    s_normals.clear();
    s_vertices.clear();
}
