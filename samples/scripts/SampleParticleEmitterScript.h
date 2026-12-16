// SampleParticleEmitterScript.h
// Declares SampleParticleEmitterScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <DirectXMath.h>
#include <cstdint>
#include <string>
#include <vector>

// Teaching / verification script: owns one particle emitter at the object's world
// position. The defaults drift particles outward (particle-culling scene); the
// optional fields build game effects such as fire, smoke, bursts and orbiting trails.
class SampleParticleEmitterScript : public Script {
public:
#define SAMPLE_PARTICLE_FIELDS(X) \
    X(float, emissionRate, 20.0f) \
    X(float, lifetime, 5.0f) \
    X(float, startSpeed, 1.5f) \
    X(float, startSize, 0.35f) \
    X(float, spawnRadius, 0.4f) \
    X(float, colorR, 1.0f) \
    X(float, colorG, 0.6f) \
    X(float, colorB, 0.2f) \
    X(int, maxParticles, 128) \
    X(std::string, texture, "") /* sprite of each particle; "" = plain quad */ \
    X(float, coneAngle, 0.0f) /* >0: emit upward in a cone of this half angle */ \
    X(float, boxX, 0.0f) /* any box size >0: spawn inside a box of these half extents */ \
    X(float, boxY, 0.0f) \
    X(float, boxZ, 0.0f) \
    X(float, gravity, 0.0f) /* 1 = falls like a body, negative = rises */ \
    X(float, endSizeScale, 0.4f) \
    X(float, endR, 1.0f) /* colour multipliers reached at end of life */ \
    X(float, endG, 1.0f) \
    X(float, endB, 1.0f) \
    X(float, alpha, 1.0f) \
    X(int, alphaBlend, 0) /* 0 = additive glow, 1 = alpha (smoke, debris) */ \
    X(int, burstCount, 0) /* with burstInterval: repeated bursts, no steady stream */ \
    X(float, burstInterval, 0.0f) \
    X(float, burstDelay, 0.0f) \
    X(float, orbitRadius, 0.0f) /* >0: the emitter circles the object */ \
    X(float, orbitPeriod, 2.0f) \
    X(float, orbitPhase, 0.0f) /* degrees */ \
    X(int, orbitVertical, 0) /* 0 = horizontal circle, 1 = circle facing +/-Z */

    SAMPLE_PARTICLE_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_PARTICLE_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    void OnDestroy(engine::GameObject& self) override;

private:
    DirectX::XMFLOAT3 EmitterPosition(engine::GameObject& self) const;
    std::uint32_t CreateEmitter(const DirectX::XMFLOAT3& position) const;

    std::uint32_t m_emitterId = 0;
    std::vector<std::uint32_t> m_oldBursts;  // still fading out
    float m_time = 0.0f;
    float m_nextBurst = 0.0f;
};
