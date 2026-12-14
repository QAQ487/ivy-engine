// SamplePostFxScript.h
// Declares SamplePostFxScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

#include <string>

// Demo: steps through post-processing looks (ScriptApi_PostFX_Set), one every `period`
// seconds, and writes the current name into the canvas text `textElement`.
class SamplePostFxScript : public Script {
public:
#define SAMPLE_POSTFX_FIELDS(X) \
    X(float, period, 3.0f) \
    X(std::string, textElement, "Effect")

    SAMPLE_POSTFX_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_POSTFX_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;

private:
    void Apply();

    float m_timer = 0.0f;
    int m_step = 0;
};
