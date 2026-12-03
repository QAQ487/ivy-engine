/*****************************************************
 * File: engine/ecs/cloth_system.cpp
 * Description: See cloth_system.h (ADR 0012).
 *****************************************************/
#include "cloth_system.h"
#include "cloth_component.h"
#include "game_object.h"
#include "engine/scene/scene_loader.h"

namespace {

void TickTree(GameObject* node, float dt, bool playing) {
    if (!node || !node->IsActive())
        return;
    if (ClothComponent* cc = node->GetComponent<ClothComponent>()) {
        if (cc->settings.enabled)
            cc->Instance().Tick(cc->settings, cc->OwnerPlacement(), dt, playing);
    }
    for (const auto& child : node->GetChildren())
        TickTree(child.get(), dt, playing);
}

} // namespace

void ClothSystem_Update(double elapsedTime, bool playing) {
    const float dt = static_cast<float>(elapsedTime);
    for (const auto& root : SceneLoader_GetSceneNodes())
        TickTree(root.get(), dt, playing);
}
