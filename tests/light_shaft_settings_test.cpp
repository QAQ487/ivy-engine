// Scene light shafts (settings.render.lightShafts) parse / clamp / save tests.
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/light_shaft_settings_test tests/light_shaft_settings_test.cpp

#include "engine/scene/light_shaft_settings.h"

#include <cmath>
#include <cstdio>

using nlohmann::json;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-5f; }

int main() {
    using light_shaft_settings::Parse;
    using light_shaft_settings::Settings;

    const Settings off = Parse(json::object());
    Expect(off.intensity == 0.0f, "empty object keeps shafts off");
    Expect(Near(off.threshold, 0.6f) && Near(off.radius, 0.7f), "empty object keeps defaults");

    const Settings high = Parse(json{{"intensity", 99}, {"threshold", 5}, {"length", 2}, {"radius", 100}});
    Expect(Near(high.intensity, 10.0f) && Near(high.threshold, 0.99f) && Near(high.length, 1.0f)
               && Near(high.radius, 4.0f), "values clamp to the maximum");
    const Settings low = Parse(json{{"intensity", -1}, {"threshold", -1}, {"length", -1}, {"radius", 0}});
    Expect(low.intensity == 0.0f && low.threshold == 0.0f && low.length == 0.0f
               && Near(low.radius, 0.05f), "values clamp to the minimum");

    const Settings shortColor = Parse(json{{"color", {0.1, 0.2}}});
    Expect(Near(shortColor.color[1], 0.95f), "a short colour array is ignored");

    bool threw = false;
    try {
        Parse(json(3));
    } catch (const std::runtime_error&) {
        threw = true;
    }
    Expect(threw, "a non-object throws");

    const Settings saved = Parse(json{{"intensity", 2}, {"color", {0.1, 0.2, 0.3}}});
    const Settings loaded = Parse(light_shaft_settings::ToJson(saved));
    Expect(Near(loaded.intensity, 2.0f) && Near(loaded.color[2], 0.3f), "save then load keeps values");

    if (g_failed == 0)
        std::printf("light_shaft_settings_test: OK\n");
    return g_failed == 0 ? 0 : 1;
}
