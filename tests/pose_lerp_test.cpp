// pose_lerp_test.cpp
// Linux-runnable unit tests for engine/rendering/model/pose_lerp.h (bone rotation
// blending between baked clip samples, clip crossfade weight).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/pose_lerp_test tests/pose_lerp_test.cpp
//   /tmp/pose_lerp_test

#include "engine/rendering/model/pose_lerp.h"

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

static const double kPi = 3.14159265358979323846;

// Rotation of deg degrees about a unit axis.
static void AxisAngle(double ax, double ay, double az, double deg, double q[4]) {
    const double h = deg * kPi / 360.0;
    q[0] = ax * std::sin(h);
    q[1] = ay * std::sin(h);
    q[2] = az * std::sin(h);
    q[3] = std::cos(h);
}

// Angle in degrees between two rotations (q and -q equal).
static double AngleBetween(const double a[4], const double b[4]) {
    double d = std::fabs(a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]);
    if (d > 1.0) d = 1.0;
    return 2.0 * std::acos(d) * 180.0 / kPi;
}

static void TestEndpoints() {
    double a[4], b[4], q[4];
    AxisAngle(0, 1, 0, 30, a);
    AxisAngle(1, 0, 0, 70, b);
    pose_lerp::QuatSlerpShortest(a, b, 0.0, q);
    Expect(AngleBetween(q, a) < 1e-6, "t = 0 gives the first pose");
    pose_lerp::QuatSlerpShortest(a, b, 1.0, q);
    Expect(AngleBetween(q, b) < 1e-6, "t = 1 gives the second pose");
    pose_lerp::QuatSlerpShortest(a, b, -3.0, q);
    Expect(AngleBetween(q, a) < 1e-6, "t below 0 is clamped");
    pose_lerp::QuatSlerpShortest(a, b, std::numeric_limits<double>::quiet_NaN(), q);
    Expect(AngleBetween(q, a) < 1e-6, "NaN t is clamped");
}

// The kick-clip case: a bone's global Euler Z goes +179 -> -179 between two samples
// (2 degrees of real motion). The blend must stay near 180, never swing through 0.
static void TestWrapAround180() {
    double a[4], b[4], q[4], mid[4];
    AxisAngle(0, 0, 1, 179, a);
    AxisAngle(0, 0, 1, -179, b);
    AxisAngle(0, 0, 1, 180, mid);
    for (int i = 0; i <= 10; ++i) {
        pose_lerp::QuatSlerpShortest(a, b, i / 10.0, q);
        Expect(AngleBetween(q, a) <= 2.0 + 1e-6 && AngleBetween(q, mid) <= 1.0 + 1e-6,
               "blend across the 180-degree wrap stays on the short 2-degree arc");
    }
}

static void TestSignIndependent() {
    double a[4], b[4], nb[4], q1[4], q2[4];
    AxisAngle(0, 1, 0, 10, a);
    AxisAngle(0, 1, 0, 50, b);
    for (int i = 0; i < 4; ++i) nb[i] = -b[i];
    pose_lerp::QuatSlerpShortest(a, b, 0.25, q1);
    pose_lerp::QuatSlerpShortest(a, nb, 0.25, q2);
    Expect(AngleBetween(q1, q2) < 1e-6, "q and -q blend to the same rotation");
    double expect[4];
    AxisAngle(0, 1, 0, 20, expect);
    Expect(AngleBetween(q1, expect) < 1e-6, "constant angular speed (slerp)");
}

static void TestUnitAndDegenerate() {
    double a[4] = {0, 0, 0, 2.0}, b[4], q[4];
    AxisAngle(0.6, 0.0, 0.8, 1e-4, b); // nearly parallel: lerp path
    pose_lerp::QuatSlerpShortest(a, b, 0.5, q);
    const double len = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    Expect(std::fabs(len - 1.0) < 1e-12, "result is unit length (unnormalised input)");
    const double zero[4] = {0, 0, 0, 0};
    pose_lerp::QuatSlerpShortest(zero, b, 0.5, q);
    Expect(q[0] == 0.0 && q[1] == 0.0 && q[2] == 0.0 && q[3] == 1.0, "degenerate input -> identity");
}

static void TestCrossFade() {
    using namespace pose_lerp;
    Expect(SanitizeFadeSeconds(0.25) == 0.25, "fade time kept");
    Expect(SanitizeFadeSeconds(0.0) == 0.0 && SanitizeFadeSeconds(-1.0) == 0.0, "no / negative fade -> instant");
    Expect(SanitizeFadeSeconds(std::numeric_limits<double>::quiet_NaN()) == 0.0
               && SanitizeFadeSeconds(std::numeric_limits<double>::infinity()) == 0.0,
           "non-finite fade -> instant");
    Expect(SanitizeFadeSeconds(60.0) == kMaxCrossFadeSec, "long fade clamped");

    Expect(CrossFadeWeight(0.0, 0.25) == 0.0, "fade starts on the old pose");
    Expect(CrossFadeWeight(0.25, 0.25) == 1.0 && CrossFadeWeight(1.0, 0.25) == 1.0, "fade ends on the new clip");
    Expect(std::fabs(CrossFadeWeight(0.125, 0.25) - 0.5) < 1e-12, "half way -> 0.5");
    Expect(CrossFadeWeight(0.05, 0.25) < 0.2, "smoothstep starts slowly");
    double prev = 0.0;
    bool rising = true;
    for (int i = 1; i <= 100; ++i) {
        const double w = CrossFadeWeight(0.0025 * i, 0.25);
        if (w < prev) rising = false;
        prev = w;
    }
    Expect(rising && prev == 1.0, "weight never goes back");
    Expect(CrossFadeWeight(0.1, 0.0) == 1.0, "no duration -> new clip only");
    Expect(CrossFadeWeight(-0.1, 0.25) == 0.0, "negative elapsed -> old pose");
    Expect(CrossFadeWeight(std::numeric_limits<double>::quiet_NaN(), 0.25) == 0.0, "NaN elapsed -> old pose");
}

int main() {
    TestEndpoints();
    TestWrapAround180();
    TestSignIndependent();
    TestUnitAndDegenerate();
    TestCrossFade();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("pose_lerp_test: all checks passed\n");
    return 0;
}
