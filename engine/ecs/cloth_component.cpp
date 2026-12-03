/*****************************************************
 * File: engine/ecs/cloth_component.cpp
 * Description: See cloth_component.h (ADR 0012).
 *****************************************************/
#include "cloth_component.h"
#include "game_object.h"
#include "string_utils.h"
#include "transform.h"
#include "engine/debug_draw/debug_ofstream.h"
#include "engine/rendering/sprite/texture.h"
#include "libraries/nlohmann/json.hpp"

#include <d3d11.h>
#include <DirectXMath.h>
#include <cmath>

ClothComponent::~ClothComponent() {
    ReleaseGpu();
}

void ClothComponent::ReleaseGpu() {
    if (vertexBuffer) { vertexBuffer->Release(); vertexBuffer = nullptr; }
    if (indexBuffer) { indexBuffer->Release(); indexBuffer = nullptr; }
    vertexCapacity = 0;
    indexCount = 0;
    uploadedPositions = ~0ull;
    uploadedTopology = ~0ull;
}

std::string ClothComponent::Serialize() const {
    return cloth::SettingsToJson(settings).dump();
}

void ClothComponent::Deserialize(const std::string& jsonStr) {
    nlohmann::json j;
    try {
        j = nlohmann::json::parse(jsonStr);
    } catch (...) {
        hal::DebugWriteA("[ClothComponent] Deserialize: JSON parse error.\n");
        return;
    }
    const std::string oldTexture = settings.texture;
    settings = cloth::SettingsFromJson(j);
    if (settings.texture != oldTexture)
        InvalidateTexture();
}

cloth::Placement ClothComponent::OwnerPlacement() const {
    cloth::Placement placement;
    const engine::Transform* t = owner ? owner->GetTransform() : nullptr;
    if (!t)
        return placement;
    DirectX::XMFLOAT3 position, rotation, scale;
    t->GetWorldPositionRotationScale(position, rotation, scale);
    placement.origin = {position.x, position.y, position.z};
    placement.yawRadians = DirectX::XMConvertToRadians(rotation.y);
    placement.scale = (scale.x > 1.0e-4f && std::isfinite(scale.x)) ? scale.x : 1.0f;
    return placement;
}

ID3D11ShaderResourceView* ClothComponent::GetTextureSRV() {
    if (m_textureAttempted && m_texturePathLoaded == settings.texture)
        return m_textureId >= 0 ? TextureGetSRV(m_textureId) : nullptr;
    m_textureAttempted = true;
    m_texturePathLoaded = settings.texture;
    m_textureId = -1;
    if (settings.texture.empty())
        return nullptr;
    const std::wstring wpath = ToWString(settings.texture);
    if (!wpath.empty())
        m_textureId = TextureLoad(wpath.c_str(), true);
    return m_textureId >= 0 ? TextureGetSRV(m_textureId) : nullptr;
}
