// SampleAutoAnimScript.h
// Declares SampleAutoAnimScript.

#pragma once
#include "engine/scripting/Script.h"
#include "engine/scripting/script_fields.h"

// Demo: cycles the object's Visual through idle -> run -> idle -> jump with a crossfade
// of `blendSeconds` (0 = hard cut), one step per `period` seconds. timeScale < 1 plays
// the whole scene in slow motion.
class SampleAutoAnimScript : public Script {
public:
#define SAMPLE_AUTO_ANIM_FIELDS(X) \
    X(float, period, 1.5f) \
    X(float, blendSeconds, 0.3f) \
    X(float, timeScale, 1.0f)

    SAMPLE_AUTO_ANIM_FIELDS(SCRIPT_DECLARE_FIELD)
    SCRIPT_SERIALIZE_METHODS(SAMPLE_AUTO_ANIM_FIELDS)

    void OnCreate(engine::GameObject& self) override;
    void OnUpdate(engine::GameObject& self, float dt) override;

private:
    float m_timer = 0.0f;
    int m_step = 0;
};
