// SampleHudScript.h
// Declares SampleHudScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <string>

// Demo: animates two canvas bars (a health and an energy gauge).
class SampleHudScript : public Script {
public:
#define SAMPLE_HUD_FIELDS(X) \
    X(std::string, healthBar, "Health") \
    X(std::string, energyBar, "Energy") \
    X(float, period, 6.0f)

    SAMPLE_HUD_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_HUD_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;

private:
    float m_time = 0.0f;
};
