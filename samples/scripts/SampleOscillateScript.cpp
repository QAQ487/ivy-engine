// SampleOscillateScript.cpp
// Sample script: SampleOscillateScript implementation.

#include "SampleOscillateScript.h"

#include "engine/ecs/transform.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleOscillateScript)

void SampleOscillateScript::OnCreate(engine::GameObject& self) {
    m_position = self.GetPosition();
    m_rotation = self.GetRotation();
    m_time = 0.0f;
}

void SampleOscillateScript::OnUpdate(engine::GameObject& self, float dt) {
    m_time += dt;
    const float s = std::sin(m_time * 6.2831853f / std::max(period, 0.1f));
    const DirectX::XMFLOAT3 pos = { m_position.x + moveX * s, m_position.y + moveY * s,
                                    m_position.z + moveZ * s };
    const DirectX::XMFLOAT3 rot = { m_rotation.x, m_rotation.y + yawDegrees * s, m_rotation.z };
    self.SetPosition(pos);
    self.SetRotation(rot);
    if (engine::Transform* t = ScriptApi_FindTransform(self)) {
        t->localPosition = pos;
        t->localRotation = rot;
    }
}

bool SampleOscillateScript::Update_IsParallelSafe() const {
    // Audited: only mutates the owning object's transform.
    return true;
}
