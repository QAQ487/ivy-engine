// SampleAutoAnimScript.cpp
// Sample script: SampleAutoAnimScript implementation.

#include "SampleAutoAnimScript.h"

#include "engine/ecs/visual_component.h"
#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"

#include <algorithm>

REGISTER_SCRIPT(SampleAutoAnimScript)

void SampleAutoAnimScript::OnCreate(engine::GameObject& self) {
    (void)self;
    m_timer = 0.0f;
    m_step = 0;
}

void SampleAutoAnimScript::OnUpdate(engine::GameObject& self, float dt) {
    if (timeScale < 1.0f)
        ScriptApi_SetGameTimeScale(timeScale); // reset by the host on Play stop / scene load

    m_timer += dt;
    if (m_timer < std::max(period, 0.2f))
        return;
    m_timer = 0.0f;

    VisualComponent* vc = ScriptApi_FindVisualComponent(self);
    if (!vc)
        return;
    static const char* const kClips[] = { "run", "idle", "jump", "idle" };
    const int i = m_step++ % 4;
    ScriptApi_Visual_CrossFadeClip(vc, kClips[i], i != 2, blendSeconds);
}
