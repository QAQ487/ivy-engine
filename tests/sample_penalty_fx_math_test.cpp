// sample_penalty_fx_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SamplePenaltyFxMath.h (the camera
// post-process look of SamplePenaltyDirectorScript, cameraFx).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_penalty_fx_math_test tests/sample_penalty_fx_math_test.cpp
//   /tmp/sample_penalty_fx_math_test

#include "samples/scripts/SamplePenaltyFxMath.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace penalty_fx;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

int main() {
    // Neutral beat adds nothing: the composed look is the scene look.
    {
        ScriptPostFx scene{};
        scene.bloomIntensity = 0.4f;
        scene.vignette = 0.2f;
        const ScriptPostFx out = Compose(scene, TargetLook(Beat::Neutral), 1.0f);
        Expect(Near(out.bloomIntensity, 0.4f) && Near(out.vignette, 0.2f), "neutral keeps scene");
        Expect(Near(out.contrast, 0.0f), "neutral leaves contrast off");
    }

    // The build-up tightens: vignette grows from spot to strike, strike is the most dramatic.
    {
        Expect(TargetLook(Beat::Spot).vignette < TargetLook(Beat::RunUp).vignette, "run-up tighter than spot");
        Expect(TargetLook(Beat::RunUp).vignette < TargetLook(Beat::Strike).vignette, "strike tightest");
        Expect(TargetLook(Beat::Strike).grayscale > 0.0f, "strike desaturates");
        Expect(TargetLook(Beat::Chase).rgbShift > 0.0f, "chase splits RGB");
        Expect(Near(TargetLook(Beat::Net).grayscale, 0.0f), "net back to colour");
    }

    // Contrast: scene off (0) counts as neutral 1; a scene contrast is added to.
    {
        Look l;
        l.contrast = 0.1f;
        ScriptPostFx scene{};
        Expect(Near(Compose(scene, l, 1.0f).contrast, 1.1f), "contrast from off -> 1 + add");
        scene.contrast = 1.2f;
        Expect(Near(Compose(scene, l, 1.0f).contrast, 1.3f), "contrast added to scene");
        Expect(Near(Compose(scene, l, 0.0f).contrast, 1.2f), "strength 0 keeps scene contrast");
    }

    // Strength scales and clamps.
    {
        Look l;
        l.vignette = 0.6f;
        l.grayscale = 0.8f;
        ScriptPostFx scene{};
        scene.vignette = 0.5f;
        const ScriptPostFx half = Compose(scene, l, 0.5f);
        Expect(Near(half.vignette, 0.8f), "strength 0.5 halves the add");
        const ScriptPostFx full = Compose(scene, l, 2.0f);
        Expect(Near(full.vignette, 1.0f) && Near(full.grayscale, 1.0f), "clamped to 1");
        const ScriptPostFx nan = Compose(scene, l, std::numeric_limits<float>::quiet_NaN());
        Expect(Near(nan.vignette, 0.5f), "NaN strength adds nothing");
        Look neg;
        neg.bloom = -5.0f;
        Expect(Near(Compose(scene, neg, 1.0f).bloomIntensity, 0.0f), "bloom not below 0");
    }

    // Approach: frame-rate independent, converges, ignores bad dt.
    {
        const Look target = TargetLook(Beat::Strike);
        Look a, b;
        for (int i = 0; i < 60; ++i) a = Approach(a, target, 3.0f, 1.0f / 60.0f);
        for (int i = 0; i < 30; ++i) b = Approach(b, target, 3.0f, 1.0f / 30.0f);
        Expect(Near(a.vignette, b.vignette, 1e-3f), "same after 1 s at 60 / 30 Hz");
        Expect(Near(a.vignette, target.vignette * (1.0f - std::exp(-3.0f)), 1e-3f), "exponential ease");
        Look c;
        for (int i = 0; i < 600; ++i) c = Approach(c, target, 12.0f, 1.0f / 60.0f);
        Expect(Near(c.vignette, target.vignette) && Near(c.grayscale, target.grayscale), "converges");
        const Look same = Approach(c, Look{}, 3.0f, std::numeric_limits<float>::quiet_NaN());
        Expect(Near(same.vignette, c.vignette), "NaN dt holds");
        Expect(Near(Approach(c, Look{}, 3.0f, -1.0f).vignette, c.vignette), "negative dt holds");
    }

    // Goal flash envelope.
    {
        Expect(Near(FlashEnvelope(0.0f, 0.7f), 1.0f), "flash starts at 1");
        Expect(FlashEnvelope(0.35f, 0.7f) < 0.5f && FlashEnvelope(0.35f, 0.7f) > 0.0f, "flash eases out");
        Expect(Near(FlashEnvelope(0.7f, 0.7f), 0.0f) && Near(FlashEnvelope(5.0f, 0.7f), 0.0f), "flash over");
        Expect(Near(FlashEnvelope(0.1f, 0.0f), 0.0f), "zero duration: no flash");
        Expect(Near(FlashEnvelope(-0.1f, 0.7f), 0.0f), "negative time: no flash");
        const Look withFlash = Add(Look{}, GoalFlash(), 1.0f);
        Expect(withFlash.bloom > 0.5f, "goal flash adds bloom");
    }

    if (g_failed) {
        std::fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("sample_penalty_fx_math_test: all passed\n");
    return 0;
}
