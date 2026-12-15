// SampleDropperScript.h
// Declares SampleDropperScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <DirectXMath.h>

// Demo: drops a physics body from where it starts, again every `interval` seconds
// (held there for `delay` seconds first), launched with velocity (vx, vy, vz).
// hideUntilDrop = 1 keeps it out of sight until its first drop.
class SampleDropperScript : public Script {
public:
#define SAMPLE_DROPPER_FIELDS(X) \
    X(float, interval, 6.0f) \
    X(float, delay, 0.0f) \
    X(float, vx, 0.0f) \
    X(float, vy, 0.0f) \
    X(float, vz, 0.0f) \
    X(float, hideUntilDrop, 0.0f)

    SAMPLE_DROPPER_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_DROPPER_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    void Place(engine::GameObject& self, bool parked);

    DirectX::XMFLOAT3 m_spot{};
    DirectX::XMFLOAT3 m_rotation{};
    float m_timer = 0.0f;
    bool m_released = false;
};
