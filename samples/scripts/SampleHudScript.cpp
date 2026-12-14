// SampleHudScript.cpp
// Sample script: SampleHudScript implementation.

#include "SampleHudScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"
#include "engine/ui/ui_bar.h"
#include <algorithm>
#include <cmath>

REGISTER_SCRIPT(SampleHudScript)

void SampleHudScript::OnCreate(engine::GameObject& /*self*/) {
    m_time = 0.0f;
}

void SampleHudScript::OnUpdate(engine::GameObject& /*self*/, float dt) {
    m_time += dt;
    UICanvas* canvas = ScriptApi_SceneCanvasGetCanvas();
    if (!canvas)
        return;
    const float phase = std::fmod(m_time / std::max(period, 0.5f), 1.0f);
    // Plain float setters: safe to call on host-owned elements from a script DLL.
    if (auto* hp = dynamic_cast<UIBar*>(ScriptApi_UICanvasGetElement(*canvas, healthBar.c_str())))
        hp->SetCurrentValue(hp->GetMaxValue() * (1.0f - phase));
    if (auto* mp = dynamic_cast<UIBar*>(ScriptApi_UICanvasGetElement(*canvas, energyBar.c_str())))
        mp->SetCurrentValue(mp->GetMaxValue() * phase);
}
