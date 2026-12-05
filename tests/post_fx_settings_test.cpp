// Scene post-process look (settings.render.postFx) parse / clamp / save tests.
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/post_fx_settings_test tests/post_fx_settings_test.cpp

#include "engine/scene/post_fx_settings.h"

#include <cmath>
#include <cstdio>
#include <limits>

using nlohmann::json;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

static bool Throws(const json& j) {
    try {
        post_fx_settings::Parse(j);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

int main() {
    // Empty object: the neutral look (what a scene without postFx gets).
    {
        const PostFXParams p = post_fx_settings::Parse(json::object());
        Expect(post_fx_settings::Equal(p, PostFXParams{}), "empty postFx is neutral");
        Expect(Near(p.bloomIntensity, 0.0f) && Near(p.vignette, 0.0f) && Near(p.contrast, 0.0f),
               "neutral: bloom, vignette, contrast off");
        Expect(Near(p.bloomThreshold, 0.8f) && Near(p.bloomSpread, 1.0f), "neutral bloom shape defaults");
    }

    // Values read; missing keys stay neutral; unknown keys ignored.
    {
        const PostFXParams p = post_fx_settings::Parse(json{
            {"bloomIntensity", 0.6}, {"vignette", 0.35}, {"contrast", 1.1}, {"futureKey", 3}});
        Expect(Near(p.bloomIntensity, 0.6f), "bloomIntensity read");
        Expect(Near(p.vignette, 0.35f), "vignette read");
        Expect(Near(p.contrast, 1.1f), "contrast read");
        Expect(Near(p.grayscale, 0.0f) && Near(p.bloomThreshold, 0.8f), "missing keys neutral");
    }

    // Clamped to the documented ranges.
    {
        const PostFXParams p = post_fx_settings::Parse(json{
            {"rgbShift", 5.0}, {"vignette", -1.0}, {"contrast", 9.0}, {"bloomSpread", 0.0},
            {"bloomIntensity", 50.0}, {"mosaicBlocks", 4096}, {"noise", 2}});
        Expect(Near(p.rgbShift, 0.1f), "rgbShift max 0.1");
        Expect(Near(p.vignette, 0.0f), "vignette min 0");
        Expect(Near(p.contrast, 4.0f), "contrast max 4");
        Expect(Near(p.bloomSpread, 0.1f), "bloomSpread min 0.1");
        Expect(Near(p.bloomIntensity, 10.0f), "bloomIntensity max 10");
        Expect(Near(p.mosaicBlocks, 512.0f), "mosaicBlocks max 512");
        Expect(Near(p.noise, 1.0f), "noise max 1");
    }

    // Non-finite values fall back to the neutral default.
    {
        PostFXParams p{};
        p.vignette = std::numeric_limits<float>::quiet_NaN();
        p.bloomThreshold = std::numeric_limits<float>::infinity();
        p = post_fx_settings::Clamp(p);
        Expect(Near(p.vignette, 0.0f), "NaN vignette -> 0");
        Expect(Near(p.bloomThreshold, 0.8f), "inf bloomThreshold -> default 0.8");
    }

    // Type errors.
    Expect(Throws(json::array()), "postFx array rejected");
    Expect(Throws(json{{"vignette", "strong"}}), "string value rejected");
    Expect(Throws(json{{"bloomIntensity", true}}), "bool value rejected");

    // Save / load round trip writes every key.
    {
        PostFXParams p{};
        p.bloomIntensity = 0.55f;
        p.bloomThreshold = 0.7f;
        p.bloomSpread = 1.4f;
        p.vignette = 0.3f;
        p.contrast = 1.08f;
        p.grayscale = 0.1f;
        const json j = post_fx_settings::ToJson(p);
        int count = 0;
        post_fx_settings::Fields(count);
        Expect(static_cast<int>(j.size()) == count, "ToJson writes every field");
        Expect(j.contains("bloomIntensity") && j.contains("mosaicBlocks"), "ToJson key names");
        Expect(post_fx_settings::Equal(post_fx_settings::Parse(j), p), "round trip");
    }

    // Every member of PostFXParams is covered by the table.
    {
        int count = 0;
        post_fx_settings::Fields(count);
        Expect(count * sizeof(float) == sizeof(PostFXParams), "field table covers PostFXParams");
    }

    if (g_failed) {
        std::fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("post_fx_settings_test: all passed\n");
    return 0;
}
