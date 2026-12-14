// SampleSweep2DScript.h
// Declares SampleSweep2DScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <DirectXMath.h>

// Demo: moves a kinematic 2D body back and forth: start +- (moveX, moveY), one cycle
// per `period` seconds.
class SampleSweep2DScript : public Script {
public:
#define SAMPLE_SWEEP2D_FIELDS(X) \
    X(float, period, 4.0f) \
    X(float, moveX, 3.0f) \
    X(float, moveY, 0.0f)

    SAMPLE_SWEEP2D_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_SWEEP2D_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;

private:
    DirectX::XMFLOAT2 m_start{};
    float m_time = 0.0f;
};
