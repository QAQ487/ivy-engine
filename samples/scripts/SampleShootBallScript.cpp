// SampleShootBallScript.cpp
// Sample script: SampleShootBallScript implementation.

#include "SampleShootBallScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleShootBallScript)

void SampleShootBallScript::OnCreate(engine::GameObject& self) {
    m_spot = self.GetPosition();
    m_timer = 0.0f;
    m_shot = 0;
    Shoot(self);
}

void SampleShootBallScript::OnUpdate(engine::GameObject& self, float dt) {
    m_timer += dt;
    if (m_timer >= std::max(interval, 0.5f)) {
        m_timer = 0.0f;
        Shoot(self);
    }
}

void SampleShootBallScript::Shoot(engine::GameObject& self) {
    // Corners, then low / high middle.
    static const float kAimX[6] = { -1.0f, 1.0f, -1.0f, 1.0f, 0.0f, 0.0f };
    static const bool kAimHigh[6] = { true, false, false, true, false, true };
    const int i = m_shot++ % 6;
    const DirectX::XMFLOAT3 aim = { kAimX[i] * aimHalfWidth, kAimHigh[i] ? aimHighY : aimLowY, goalZ };

    const float dx = aim.x - m_spot.x;
    const float dy = aim.y - m_spot.y;
    const float dz = aim.z - m_spot.z;
    const float dist = std::sqrt(dx * dx + dz * dz);
    const float t = dist / std::max(speed, 1.0f);
    if (!(t > 0.0f))
        return;

    // Back to the spot without a swept path through the goal (physics sweeps from
    // m_previousPosition), then launch so the ball reaches the aim point after t.
    if (resetNet != 0)
        ScriptApi_ClothReset(nullptr); // the net settles before every shot
    self.SetPosition(m_spot);
    self.m_previousPosition = m_spot;
    ScriptApi_RigidbodySetAngularVelocity(self, { 0.0f, 0.0f, 0.0f });
    ScriptApi_RigidbodySetVelocity(self, { dx / t, dy / t + 0.5f * gravity * t, dz / t });
}

bool SampleShootBallScript::Update_IsParallelSafe() const {
    // Audited: only touches the owning object's pose and rigidbody, unless it resets
    // the scene's cloths.
    return resetNet == 0;
}
