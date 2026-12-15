// SampleDropperScript.cpp
// Sample script: SampleDropperScript implementation.

#include "SampleDropperScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>

REGISTER_SCRIPT(SampleDropperScript)

void SampleDropperScript::OnCreate(engine::GameObject& self) {
    m_spot = self.GetPosition();
    m_rotation = self.GetRotation();
    m_timer = -std::max(delay, 0.0f);
    m_released = false;
}

void SampleDropperScript::OnUpdate(engine::GameObject& self, float dt) {
    m_timer += dt;
    if (m_released && m_timer >= std::max(interval, 0.5f)) {
        m_timer = 0.0f;
        m_released = false;
    }
    if (m_released)
        return;

    const bool drop = m_timer >= 0.0f;
    // Only the first wait has a negative timer; later drops release at once.
    Place(self, !drop && hideUntilDrop >= 0.5f);
    if (drop) {
        m_released = true;
        ScriptApi_RigidbodySetVelocity(self, { vx, vy, vz });
    }
}

// Back to the start without a swept path (physics sweeps from m_previousPosition).
void SampleDropperScript::Place(engine::GameObject& self, bool parked) {
    // Parked far below the floor: unseen by the camera and clear of the bodies in play.
    const DirectX::XMFLOAT3 at{ m_spot.x, parked ? m_spot.y - 100.0f : m_spot.y, m_spot.z };
    self.SetPosition(at);
    self.m_previousPosition = at;
    self.SetRotation(m_rotation);
    ScriptApi_RigidbodySetAngularVelocity(self, { 0.0f, 0.0f, 0.0f });
    ScriptApi_RigidbodySetVelocity(self, { 0.0f, 0.0f, 0.0f });
}

bool SampleDropperScript::Update_IsParallelSafe() const {
    // Audited: only touches the owning object's pose and rigidbody.
    return true;
}
