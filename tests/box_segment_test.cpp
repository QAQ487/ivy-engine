// Capsule-axis against box tests.
// Build from the repo root:
//   g++ -std=c++20 -Wall -Wextra -I. -o /tmp/box_segment_test tests/box_segment_test.cpp

#include "engine/physics/collider/box_segment.h"

#include <cmath>
#include <cstdio>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

int main() {
    // A wide floor with its top at y = +0.25.
    const float floor[3] = { 20.0f, 0.25f, 20.0f };

    const float inside[3] = { 7.0f, 0.2f, 0.0f };
    Expect(Near(Box_SignedDistance(inside, floor), -0.05f), "inside is negative, to the nearest face");
    const float above[3] = { 7.0f, 1.25f, 0.0f };
    Expect(Near(Box_SignedDistance(above, floor), 1.0f), "outside is the distance to the surface");

    // Tilted capsule far from the floor's centre: the end nearer the centre is
    // the HIGH one. The deepest point must still be the low end.
    const float high[3] = { 7.0f, 1.0f, 0.0f };
    const float low[3] = { 7.5f, 0.4f, 0.0f };
    Expect(Near(Box_DeepestSegmentT(high, low, floor), 1.0f), "low end wins over the end nearer the centre");
    Expect(Near(Box_DeepestSegmentT(low, high, floor), 0.0f), "order of the ends does not matter");

    // Segment crossing a narrow box: the deepest point is in the middle.
    const float peg[3] = { 0.5f, 0.5f, 0.5f };
    const float left[3] = { -3.0f, 0.6f, 0.0f };
    const float right[3] = { 3.0f, 0.6f, 0.0f };
    const float t = Box_DeepestSegmentT(left, right, peg);
    const float x = left[0] + (right[0] - left[0]) * t;
    Expect(std::fabs(x) <= 0.5f + 1e-3f, "middle of the segment reaches the box");

    if (g_failed) return 1;
    std::puts("box_segment_test: all passed");
    return 0;
}
