// Time-scale rules (engine/core/time_scale_math.h; ScriptApi_SetGameTimeScale, ScriptRuntimeApi v58).
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/time_scale_math_test tests/time_scale_math_test.cpp

#include "engine/core/time_scale_math.h"

#include <cmath>
#include <cstdio>
#include <limits>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-6f; }

int main() {
    using namespace time_scale;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();

    // Game scale clamp.
    Expect(Near(ClampGameScale(0.0f), 0.0f), "0 pauses");
    Expect(Near(ClampGameScale(0.4f), 0.4f), "in range kept");
    Expect(Near(ClampGameScale(-1.0f), 0.0f), "negative -> 0");
    Expect(Near(ClampGameScale(3.0f), 1.0f), "above 1 -> 1");
    Expect(Near(ClampGameScale(nan), 1.0f) && Near(ClampGameScale(inf), 1.0f), "non-finite -> normal speed");

    // Nothing set: normal speed.
    Expect(Near(Effective(1.0f, false, 1.0f, 1.0f), 1.0f), "defaults -> 1");
    // Script pause.
    Expect(Near(Effective(1.0f, false, 1.0f, 0.0f), 0.0f), "game scale 0 pauses the world");
    Expect(Near(Effective(1.0f, false, 1.0f, 0.5f), 0.5f), "game scale alone");
    // Pulse alone, and pulse times game scale.
    Expect(Near(Effective(1.0f, true, 0.3f, 1.0f), 0.3f), "pulse alone");
    Expect(Near(Effective(1.0f, true, 0.3f, 0.5f), 0.15f), "pulse multiplies the game scale");
    Expect(Near(Effective(1.0f, true, 0.3f, 0.0f), 0.0f), "a pulse does not wake a paused world");
    // Editor F7 wins while it is not 1.
    Expect(Near(Effective(0.5f, true, 0.3f, 0.0f), 0.5f), "F7 0.5 overrides pulse and game scale");
    Expect(Near(Effective(0.0f, false, 1.0f, 1.0f), 0.0f), "F7 freeze stays a freeze");
    // A bad game scale reads as normal speed.
    Expect(Near(Effective(1.0f, false, 1.0f, nan), 1.0f), "non-finite game scale -> 1");

    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("time_scale_math_test: all checks passed\n");
    return 0;
}
