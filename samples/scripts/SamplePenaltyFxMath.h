// SamplePenaltyFxMath.h
// Camera post-process "look" of SamplePenaltyDirectorScript (cameraFx): a target look per
// shot, eased in real time, plus a decaying flash at the goal. Pure, header-only;
// Linux-tested by tests/sample_penalty_fx_math_test.cpp.
//
// A look is added on top of the scene's own post-process (settings.render.postFx, read with
// ScriptApi_PostFX_GetScene), so a scene with bloom keeps its bloom and gets more of it.

#pragma once

#include "engine/scripting/script_post_fx.h"

#include <cmath>

namespace penalty_fx {

// Offsets from the scene look; 0 everywhere = the scene look itself.
struct Look {
    float vignette = 0.0f;
    float grayscale = 0.0f;
    float contrast = 0.0f;  // added to the scene contrast (0 there counts as 1 = neutral)
    float bloom = 0.0f;     // added to bloomIntensity
    float rgbShift = 0.0f;
};

enum class Beat {
    Neutral,  // wide shot, loop start
    Spot,     // ball on the spot
    Kicker,   // kicker waiting
    RunUp,    // side tracking shot
    Strike,   // slow motion at the strike
    Chase,    // camera chasing the ball
    Net,      // reverse angle behind the net
};

inline Look TargetLook(Beat beat) {
    Look l;
    switch (beat) {
    case Beat::Spot:   l.vignette = 0.10f; break;
    case Beat::Kicker: l.vignette = 0.15f; l.contrast = 0.03f; break;
    case Beat::RunUp:  l.vignette = 0.25f; l.contrast = 0.06f; break;
    case Beat::Strike: l.vignette = 0.45f; l.contrast = 0.14f; l.grayscale = 0.35f; break;
    case Beat::Chase:  l.vignette = 0.30f; l.contrast = 0.08f; l.rgbShift = 0.0025f; break;
    case Beat::Net:    l.vignette = 0.35f; l.contrast = 0.10f; break;
    case Beat::Neutral:
    default: break;
    }
    return l;
}

// The flash added at the goal, times FlashEnvelope.
inline Look GoalFlash() {
    Look l;
    l.bloom = 1.2f;
    l.contrast = 0.12f;
    return l;
}

inline Look Add(const Look& a, const Look& b, float bScale = 1.0f) {
    Look r;
    r.vignette = a.vignette + b.vignette * bScale;
    r.grayscale = a.grayscale + b.grayscale * bScale;
    r.contrast = a.contrast + b.contrast * bScale;
    r.bloom = a.bloom + b.bloom * bScale;
    r.rgbShift = a.rgbShift + b.rgbShift * bScale;
    return r;
}

// Exponential ease of current towards target: rate per second, frame-rate independent.
// A non-finite or non-positive dt leaves current as it is.
inline Look Approach(const Look& current, const Look& target, float rate, float dt) {
    if (!(dt > 0.0f) || !std::isfinite(dt) || !(rate > 0.0f))
        return current;
    const float k = 1.0f - std::exp(-rate * dt);
    Look r;
    r.vignette = current.vignette + (target.vignette - current.vignette) * k;
    r.grayscale = current.grayscale + (target.grayscale - current.grayscale) * k;
    r.contrast = current.contrast + (target.contrast - current.contrast) * k;
    r.bloom = current.bloom + (target.bloom - current.bloom) * k;
    r.rgbShift = current.rgbShift + (target.rgbShift - current.rgbShift) * k;
    return r;
}

// 1 at t = 0 easing out to 0 at t = duration (and after); 0 for a non-positive duration.
inline float FlashEnvelope(float t, float duration) {
    if (!(duration > 0.0f) || !(t >= 0.0f) || t >= duration)
        return 0.0f;
    const float u = 1.0f - t / duration;
    return u * u;
}

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

// Scene look + look * strength. Contrast stays off (0) while nothing adds to it.
inline ScriptPostFx Compose(const ScriptPostFx& scene, const Look& look, float strength) {
    if (!(strength > 0.0f) || !std::isfinite(strength))
        strength = 0.0f;
    ScriptPostFx out = scene;
    out.vignette = Clamp01(scene.vignette + look.vignette * strength);
    out.grayscale = Clamp01(scene.grayscale + look.grayscale * strength);
    out.bloomIntensity = scene.bloomIntensity + look.bloom * strength;
    if (out.bloomIntensity < 0.0f) out.bloomIntensity = 0.0f;
    out.rgbShift = scene.rgbShift + look.rgbShift * strength;
    if (out.rgbShift < 0.0f) out.rgbShift = 0.0f;
    const float contrastAdd = look.contrast * strength;
    if (std::fabs(contrastAdd) > 1e-4f) {
        const float base = scene.contrast > 0.0f ? scene.contrast : 1.0f;
        out.contrast = base + contrastAdd;
        if (out.contrast < 0.05f) out.contrast = 0.05f;
    }
    return out;
}

} // namespace penalty_fx
