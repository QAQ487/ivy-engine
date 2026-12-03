/*****************************************************
 * File: engine/ecs/cloth_component.h
 * Description: ClothComponent - mass-spring cloth on a GameObject (ADR 0012).
 *
 * Registered with ComponentFactory as "Cloth". JSON fields: see
 * engine/cloth/cloth_settings.h. The object's world position, rotation about Y and
 * scale X place the cloth. ClothSystem_Update (engine/ecs/cloth_system.h) ticks it
 * every frame on the main thread: simulated in Play, at rest in Edit mode. Drawn by
 * engine/cloth/cloth_renderer.cpp from GameObject::DrawVisual, in the camera pass and
 * the CSM depth passes.
 *****************************************************/
#pragma once
#include "component.h"
#include "engine/cloth/cloth_instance.h"
#include "engine/cloth/cloth_settings.h"

#include <DirectXMath.h>
#include <cstdint>
#include <string>

struct ID3D11Buffer;
struct ID3D11ShaderResourceView;

class ClothComponent : public Component {
public:
    cloth::Settings settings;

    ClothComponent() = default;
    ~ClothComponent() override;
    ClothComponent(const ClothComponent&) = delete;
    ClothComponent& operator=(const ClothComponent&) = delete;

    const char* GetTypeName() const override { return "Cloth"; }

    std::string Serialize() const override;
    void Deserialize(const std::string& jsonStr) override;
    // Back to rest (Play stop / reset).
    void OnReset() override { m_instance.Reset(); }

    // Placement from the owner's world transform (position, yaw, scale X).
    cloth::Placement OwnerPlacement() const;

    cloth::ClothInstance& Instance() { return m_instance; }
    const cloth::ClothInstance& Instance() const { return m_instance; }

    // Tiled net texture (settings.texture); null when empty or unloadable.
    ID3D11ShaderResourceView* GetTextureSRV();
    void InvalidateTexture() { m_textureAttempted = false; }

    // --- GPU copy (renderer only) -------------------------------------------------
    // Buffers are owned here and created by the renderer; versions record what they
    // hold (see ClothInstance::PositionsVersion / TopologyVersion).
    ID3D11Buffer* vertexBuffer = nullptr;
    ID3D11Buffer* indexBuffer = nullptr;
    std::uint32_t vertexCapacity = 0;
    std::uint32_t indexCount = 0;
    std::uint64_t uploadedPositions = ~0ull;
    std::uint64_t uploadedTopology = ~0ull;
    // World bounds of the uploaded positions (culling).
    bool boundsValid = false;
    DirectX::XMFLOAT3 boundsMin{};
    DirectX::XMFLOAT3 boundsMax{};
    void ReleaseGpu();

private:
    cloth::ClothInstance m_instance;
    std::string m_texturePathLoaded;
    int m_textureId = -1;
    bool m_textureAttempted = false;
};
