// SamplePostFxScript.cpp
// Sample script: SamplePostFxScript implementation.

#include "SamplePostFxScript.h"

#include "engine/scripting/script_dll_register.h"
#include "engine/scripting/script_runtime_api.h"
#include <algorithm>

REGISTER_SCRIPT(SamplePostFxScript)

void SamplePostFxScript::OnCreate(engine::GameObject& /*self*/) {
    m_timer = 0.0f;
    m_step = 0;
    Apply();
}

void SamplePostFxScript::OnUpdate(engine::GameObject& /*self*/, float dt) {
    m_timer += dt;
    if (m_timer < std::max(period, 0.5f))
        return;
    m_timer = 0.0f;
    ++m_step;
    Apply();
}

void SamplePostFxScript::Apply() {
    static const char* const kNames[] = { "ORIGINAL", "BLOOM", "VIGNETTE + GRAYSCALE", "CRT SCANLINES",
                                          "POSTERIZE", "MOSAIC", "RGB SHIFT" };
    const int i = m_step % 7;
    ScriptPostFx fx;
    if (i == 1) { fx.bloomIntensity = 1.6f; fx.bloomThreshold = 0.55f; fx.bloomSpread = 2.0f; }
    if (i == 2) { fx.grayscale = 1.0f; fx.vignette = 0.9f; fx.contrast = 1.2f; }
    if (i == 3) { fx.scanline = 0.6f; fx.noise = 0.12f; fx.flicker = 0.05f; fx.vignette = 0.5f; }
    if (i == 4) { fx.posterize = 4.0f; }
    if (i == 5) { fx.mosaicBlocks = 120.0f; }
    if (i == 6) { fx.rgbShift = 0.012f; }
    ScriptApi_PostFX_Set(fx);

    UICanvas* canvas = ScriptApi_SceneCanvasGetCanvas();
    if (!canvas)
        return;
    if (auto* text = dynamic_cast<UIText*>(ScriptApi_UICanvasGetElement(*canvas, textElement.c_str())))
        ScriptApi_UITextSetText(*text, kNames[i]);
}
