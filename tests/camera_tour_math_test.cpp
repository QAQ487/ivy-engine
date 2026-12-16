// SampleCameraTourScript path math tests.
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/camera_tour_math_test tests/camera_tour_math_test.cpp

#include "samples/scripts/camera_tour_math.h"

#include <cmath>
#include <cstdio>

using namespace camera_tour;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b) { return std::fabs(a - b) < 1e-3f; }

// Forward of local +Z under Transform's yaw-then-pitch order.
static bool Aims(const Vec3& look) {
    float pitch = 0.0f, yaw = 0.0f;
    AimAngles({}, look, pitch, yaw);
    const float p = pitch / 57.2957795f, y = yaw / 57.2957795f;
    const float len = std::sqrt(look.x * look.x + look.y * look.y + look.z * look.z);
    return Near(std::sin(y), look.x / len) && Near(-std::cos(y) * std::sin(p), look.y / len)
        && Near(std::cos(y) * std::cos(p), look.z / len);
}

int main() {
    Key out;
    Expect(!Sample({}, 0.0f, out), "no shots");
    Expect(!Sample({Shot{0.0f, {Key{}}}, Shot{1.0f, {}}}, 0.0f, out), "unplayable shots");

    const Shot a{2.0f, {Key{{0, 0, 0}, {0, 0, 1}}, Key{{4, 0, 0}, {4, 0, 1}}, Key{{8, 0, 0}, {8, 0, 1}}}};
    const Shot b{1.0f, {Key{{100, 0, 0}, {100, 0, 1}}}};
    const std::vector<Shot> tour = {a, b};

    Expect(Sample(tour, 0.0f, out) && Near(out.eye.x, 0.0f), "starts on the first key");
    Expect(Sample(tour, 1.0f, out) && Near(out.eye.x, 4.0f), "middle key at half time");
    Expect(Sample(tour, 1.999f, out) && Near(out.eye.x, 8.0f), "ends on the last key");
    Expect(Sample(tour, 2.5f, out) && Near(out.eye.x, 100.0f), "cuts to the next shot");
    Expect(Sample(tour, 4.0f, out) && Near(out.eye.x, 4.0f), "loops");
    Expect(Sample(tour, -5.0f, out) && Near(out.eye.x, 0.0f), "negative time holds the start");

    Expect(Aims({0, 0, 1}), "aim forward");
    Expect(Aims({1, 2, 3}), "aim up and right");
    Expect(Aims({-3, -1, 0.5f}), "aim down and far left");
    Expect(Aims({1, 2, -3}), "aim behind");

    if (g_failed == 0)
        std::printf("camera_tour_math_test: OK\n");
    return g_failed == 0 ? 0 : 1;
}
