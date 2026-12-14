// SampleOscillateScript.h
// Declares SampleOscillateScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <DirectXMath.h>

// Demo: swings an object (e.g. a scene camera) around its start pose with a sine wave:
// position +- (moveX, moveY, moveZ), yaw +- yawDegrees, one cycle per `period` seconds.
class SampleOscillateScript : public Script {
public:
#define SAMPLE_OSCILLATE_FIELDS(X) \
    X(float, period, 8.0f) \
    X(float, moveX, 0.0f) \
    X(float, moveY, 0.0f) \
    X(float, moveZ, 0.0f) \
    X(float, yawDegrees, 0.0f)

    SAMPLE_OSCILLATE_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_OSCILLATE_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;
    bool Update_IsParallelSafe() const override;

private:
    DirectX::XMFLOAT3 m_position{};
    DirectX::XMFLOAT3 m_rotation{};
    float m_time = 0.0f;
};
