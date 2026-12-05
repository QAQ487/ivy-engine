// ScriptPostFx (ScriptRuntimeApi v56) size-aware copy tests.
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/script_post_fx_test tests/script_post_fx_test.cpp

#include "engine/scripting/script_post_fx.h"

#include <cmath>
#include <cstdio>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-6f; }

int main() {
    // Defaults mirror the neutral PostFXParams.
    {
        const ScriptPostFx fx{};
        const PostFXParams p = script_post_fx::Apply(fx, PostFXParams{});
        Expect(fx.size == sizeof(ScriptPostFx), "size set by default");
        Expect(Near(p.bloomThreshold, 0.8f) && Near(p.bloomSpread, 1.0f) && Near(p.vignette, 0.0f),
               "defaults neutral");
    }

    // Every PostFXParams member is paired, in the same order.
    {
        int count = 0;
        script_post_fx::Pairs(count);
        Expect(count * sizeof(float) == sizeof(PostFXParams), "pairs cover PostFXParams");
    }

    // Full struct: every field crosses both ways.
    {
        ScriptPostFx fx{};
        fx.vignette = 0.4f;
        fx.bloomIntensity = 1.2f;
        fx.contrast = 1.15f;
        fx.bloomSpread = 2.0f;
        PostFXParams base{};
        base.noise = 0.3f;
        const PostFXParams p = script_post_fx::Apply(fx, base);
        Expect(Near(p.vignette, 0.4f) && Near(p.bloomIntensity, 1.2f) && Near(p.contrast, 1.15f)
                   && Near(p.bloomSpread, 2.0f), "set fields applied");
        Expect(Near(p.noise, 0.0f), "full struct overwrites every field");

        ScriptPostFx out{};
        script_post_fx::Fill(p, out);
        Expect(Near(out.vignette, 0.4f) && Near(out.bloomSpread, 2.0f), "fill copies back");
        Expect(out.size == sizeof(ScriptPostFx), "fill keeps size");
    }

    // An older, shorter struct (fields up to vignette): later fields keep base / are untouched.
    {
        const std::uint32_t shortSize = static_cast<std::uint32_t>(offsetof(ScriptPostFx, vignette) + sizeof(float));
        ScriptPostFx fx{};
        fx.size = shortSize;
        fx.vignette = 0.5f;
        fx.bloomIntensity = 9.0f; // beyond the caller's struct: must be ignored
        PostFXParams base{};
        base.bloomIntensity = 0.7f;
        const PostFXParams p = script_post_fx::Apply(fx, base);
        Expect(Near(p.vignette, 0.5f), "short struct: vignette applied");
        Expect(Near(p.bloomIntensity, 0.7f), "short struct: bloom kept from base");

        ScriptPostFx out{};
        out.size = shortSize;
        out.bloomIntensity = -1.0f;
        PostFXParams live{};
        live.vignette = 0.25f;
        live.bloomIntensity = 3.0f;
        script_post_fx::Fill(live, out);
        Expect(Near(out.vignette, 0.25f), "short struct: vignette filled");
        Expect(Near(out.bloomIntensity, -1.0f), "short struct: memory past size untouched");
    }

    // Too short to hold a field, or null.
    {
        ScriptPostFx fx{};
        fx.size = sizeof(std::uint32_t);
        Expect(!script_post_fx::IsUsable(&fx), "size-only struct unusable");
        Expect(!script_post_fx::IsUsable(nullptr), "null unusable");
        fx.size = sizeof(ScriptPostFx);
        Expect(script_post_fx::IsUsable(&fx), "full struct usable");
    }

    if (g_failed) {
        std::fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("script_post_fx_test: all passed\n");
    return 0;
}
