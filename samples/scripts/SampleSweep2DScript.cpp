// SampleSweep2DScript.cpp
// Sample script: SampleSweep2DScript implementation.

#include "SampleSweep2DScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"
#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleSweep2DScript)

void SampleSweep2DScript::OnCreate(engine::GameObject& self) {
    const DirectX::XMFLOAT3 p = self.GetPosition();
    m_start = { p.x, p.y };
    m_time = 0.0f;
}

void SampleSweep2DScript::OnUpdate(engine::GameObject& self, float dt) {
    m_time += dt;
    const float s = std::sin(m_time * 6.2831853f / std::max(period, 0.1f));
    ScriptApi_Physics2DMovePosition(&self, { m_start.x + moveX * s, m_start.y + moveY * s });
}
