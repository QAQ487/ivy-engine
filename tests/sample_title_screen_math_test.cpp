// sample_title_screen_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SampleTitleScreenMath.h (timing and menu
// navigation of SampleTitleScreenScript).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_title_screen_math_test tests/sample_title_screen_math_test.cpp
//   /tmp/sample_title_screen_math_test

#include "samples/scripts/SampleTitleScreenMath.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace title_screen;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

int main() {
    // Progress with delay / duration.
    Expect(Near(Progress(0.0f, 0.2f, 0.5f), 0.0f), "before delay: 0");
    Expect(Near(Progress(0.45f, 0.2f, 0.5f), 0.5f), "half way");
    Expect(Near(Progress(2.0f, 0.2f, 0.5f), 1.0f), "done: 1");
    Expect(Near(Progress(0.3f, 0.2f, 0.0f), 1.0f), "zero duration jumps to 1");
    Expect(Near(Progress(std::numeric_limits<float>::quiet_NaN(), 0.0f, 1.0f), 0.0f), "NaN time: 0");

    // Ease and slide.
    Expect(Near(EaseOutCubic(0.0f), 0.0f) && Near(EaseOutCubic(1.0f), 1.0f), "ease endpoints");
    Expect(EaseOutCubic(0.5f) > 0.5f, "ease-out front-loaded");
    Expect(Near(SlideOffset(0.0f, 0.0f, 0.35f, 500.0f), 500.0f), "slide starts off screen");
    Expect(Near(SlideOffset(1.0f, 0.0f, 0.35f, 500.0f), 0.0f), "slide ends in place");
    Expect(SlideOffset(0.1f, 0.0f, 0.35f, 500.0f) > SlideOffset(0.2f, 0.0f, 0.35f, 500.0f), "slide decreases");
    Expect(Near(SlideOffset(0.05f, 0.08f, 0.35f, 500.0f), 500.0f), "staggered button waits");

    // Blink stays within [min, 1] and peaks at the start of each period.
    {
        bool inRange = true;
        for (int i = 0; i < 100; ++i) {
            const float a = Blink(i * 0.037f, 1.2f, 0.25f);
            inRange = inRange && a >= 0.25f - 1e-4f && a <= 1.0f + 1e-4f;
        }
        Expect(inRange, "blink in range");
        Expect(Near(Blink(0.0f, 1.2f, 0.25f), 1.0f) && Near(Blink(1.2f, 1.2f, 0.25f), 1.0f, 1e-3f), "blink peaks");
        Expect(Near(Blink(0.6f, 1.2f, 0.25f), 0.25f), "blink trough");
        Expect(Near(Blink(0.3f, 0.0f, 0.25f), 1.0f), "no period: steady");
    }

    // Flash.
    Expect(Flash(0.0f, 0.2f) && !Flash(0.15f, 0.2f) && Flash(0.21f, 0.2f), "flash on / off");

    // Navigation wraps both ways.
    Expect(Navigate(0, 1, 3) == 1 && Navigate(2, 1, 3) == 0, "down wraps");
    Expect(Navigate(0, -1, 3) == 2 && Navigate(1, -1, 3) == 0, "up wraps");
    Expect(Navigate(1, 0, 3) == 1, "no move");
    Expect(Navigate(2, 1, 0) == 0, "empty menu");

    if (g_failed) {
        std::fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("sample_title_screen_math_test: all passed\n");
    return 0;
}
