// SamplePatrolScript.cpp
// Sample script: SamplePatrolScript implementation.

#include "SamplePatrolScript.h"

#include "engine/ecs/game_object.h"
#include "engine/ecs/transform.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SamplePatrolScript)

void SamplePatrolScript::OnCreate(engine::GameObject&) {
    m_points.clear();
    m_cursor = {};
    m_loaded = false;
    m_moving = -1;
}

// On the first update rather than in OnCreate: the route may be created after this object.
void SamplePatrolScript::LoadRoute(engine::GameObject& self) {
    m_loaded = true;
    GameObject* object = ScriptApi_FindGameObjectByName(route.c_str());
    const int count = ScriptApi_PatrolRouteGetPoints(object, &m_settings, nullptr, 0);
    m_points.resize(static_cast<size_t>(count));
    ScriptApi_PatrolRouteGetPoints(object, nullptr, m_points.data(), count);
    if (startAtNearest && count > 0) {
        const DirectX::XMFLOAT3 pos = self.GetPosition();
        m_cursor.index = patrol::NearestPoint(m_points.data(), count, pos.x, pos.z);
    }
}

void SamplePatrolScript::PlayMoving(engine::GameObject& self, bool moving) {
    if (m_moving == static_cast<int>(moving))
        return;
    m_moving = moving;
    VisualComponent* visual = ScriptApi_FindVisualComponent(self);
    for (const auto& child : self.GetChildren()) {
        if (visual) break;
        if (child) visual = ScriptApi_FindVisualComponent(*child);
    }
    const std::string& clip = moving ? moveClip : idleClip;
    if (visual && !clip.empty())
        ScriptApi_Visual_PlayClip(visual, clip.c_str());
}

void SamplePatrolScript::OnUpdate(engine::GameObject& self, float dt) {
    if (!m_loaded)
        LoadRoute(self);

    DirectX::XMFLOAT3 pos = self.GetPosition();
    const patrol::Step step = patrol::Update(m_cursor, m_points.data(),
        static_cast<int>(m_points.size()), m_settings, pos.x, pos.z, dt);
    PlayMoving(self, step.move);
    if (!step.move)
        return;

    const float dx = step.target.x - pos.x, dz = step.target.z - pos.z;
    const float distance = std::sqrt(dx * dx + dz * dz);
    if (distance <= 1.0e-4f)
        return;
    const float travel = std::min(std::max(speed, 0.0f) * dt, distance);
    pos.x += dx / distance * travel;
    pos.z += dz / distance * travel;

    DirectX::XMFLOAT3 rot = self.GetRotation();
    const float wanted = DirectX::XMConvertToDegrees(std::atan2(dx, dz));
    const float delta = std::remainder(wanted - rot.y, 360.0f);
    const float maxTurn = std::max(turnSpeed, 0.0f) * dt;
    rot.y += std::clamp(delta, -maxTurn, maxTurn);

    self.SetPosition(pos);
    self.SetRotation(rot);
    if (engine::Transform* t = ScriptApi_FindTransform(self)) {
        t->localPosition = pos;
        t->localRotation = rot;
    }
}
