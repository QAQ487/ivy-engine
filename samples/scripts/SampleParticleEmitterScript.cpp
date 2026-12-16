// SampleParticleEmitterScript.cpp
// Sample script: SampleParticleEmitterScript implementation.

#include "SampleParticleEmitterScript.h"

#include "engine/ecs/transform.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleParticleEmitterScript)

DirectX::XMFLOAT3 SampleParticleEmitterScript::EmitterPosition(engine::GameObject& self) const {
    DirectX::XMFLOAT3 position = self.GetPosition();
    if (const engine::Transform* t = ScriptApi_FindTransform(self))
        position = t->GetWorldPosition();
    if (orbitRadius > 0.0f) {
        const float a = m_time * 6.2831853f / std::max(orbitPeriod, 0.1f)
            + DirectX::XMConvertToRadians(orbitPhase);
        position.x += std::cos(a) * orbitRadius;
        (orbitVertical ? position.y : position.z) += std::sin(a) * orbitRadius;
    }
    return position;
}

std::uint32_t SampleParticleEmitterScript::CreateEmitter(const DirectX::XMFLOAT3& position) const {
    const bool bursts = burstInterval > 0.0f;
    engine::ParticleEmitterConfig cfg;
    cfg.emissionRate = bursts ? 0.0f : std::max(emissionRate, 0.0f);
    cfg.burstCount = bursts ? std::max(burstCount, 0) : 0;
    cfg.shape = engine::ParticleShape::Sphere;
    if (coneAngle > 0.0f) {
        cfg.shape = engine::ParticleShape::Cone;
        cfg.angle = coneAngle;
    }
    if (boxX > 0.0f || boxY > 0.0f || boxZ > 0.0f) {
        cfg.shape = engine::ParticleShape::Box;  // particles still leave in any direction
        cfg.halfExtents = { boxX, boxY, boxZ };
    }
    cfg.gravityModifier = gravity;
    cfg.radius = std::max(spawnRadius, 0.0f);
    cfg.startLifetimeMin = std::max(lifetime * 0.8f, 0.1f);
    cfg.startLifetimeMax = std::max(lifetime, cfg.startLifetimeMin);
    cfg.startSpeedMin = std::max(startSpeed * 0.5f, 0.0f);
    cfg.startSpeedMax = std::max(startSpeed, cfg.startSpeedMin);
    cfg.startSizeMin = std::max(startSize * 0.7f, 0.01f);
    cfg.startSizeMax = std::max(startSize, cfg.startSizeMin);
    cfg.startColorMin = { colorR, colorG, colorB, alpha };
    cfg.startColorMax = { colorR, colorG, colorB, alpha };
    cfg.colorOverLifetimeStart = { 1.0f, 1.0f, 1.0f, 1.0f };
    cfg.colorOverLifetimeEnd = { endR, endG, endB, 0.0f };
    cfg.sizeOverLifetimeStart = 1.0f;
    cfg.sizeOverLifetimeEnd = std::max(endSizeScale, 0.0f);
    cfg.simulationSpace = engine::ParticleSimulationSpace::World;
    cfg.maxParticles = std::clamp(maxParticles, 1, engine::ParticlePool::kMaxParticles);
    cfg.looping = true;
    cfg.texturePath = texture;
    cfg.billboardBlendMode = alphaBlend ? engine::ParticleBillboardBlendMode::Alpha
        : engine::ParticleBillboardBlendMode::Additive;

    return ScriptApi_ParticleCreateEmitter(cfg, position);
}

void SampleParticleEmitterScript::OnCreate(engine::GameObject& self) {
    m_time = 0.0f;
    m_nextBurst = std::max(burstDelay, 0.0f);
    if (burstInterval <= 0.0f)
        m_emitterId = CreateEmitter(EmitterPosition(self));
}

void SampleParticleEmitterScript::OnUpdate(engine::GameObject& self, float dt) {
    m_time += dt;
    if (burstInterval > 0.0f && m_time >= m_nextBurst) {
        m_nextBurst += burstInterval;
        // A burst fires once per emitter, so each round needs a new one. The old
        // one is left to fade out and then removes itself.
        if (m_emitterId != 0) {
            ScriptApi_ParticleStopEmitter(m_emitterId, true);
            m_oldBursts.push_back(m_emitterId);
            if (m_oldBursts.size() > 4)
                m_oldBursts.erase(m_oldBursts.begin());
        }
        m_emitterId = CreateEmitter(EmitterPosition(self));
    } else if (orbitRadius > 0.0f && m_emitterId != 0) {
        ScriptApi_ParticleSetEmitterPosition(m_emitterId, EmitterPosition(self));
    }
}

void SampleParticleEmitterScript::OnDestroy(engine::GameObject& /*self*/) {
    for (const std::uint32_t id : m_oldBursts)
        ScriptApi_ParticleDestroyEmitter(id);
    m_oldBursts.clear();
    if (m_emitterId != 0) {
        ScriptApi_ParticleDestroyEmitter(m_emitterId);
        m_emitterId = 0;
    }
}
