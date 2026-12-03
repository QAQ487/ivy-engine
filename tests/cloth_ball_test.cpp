// cloth_ball_test.cpp
// Linux-runnable unit tests for engine/cloth/cloth_ball.{h,cpp} (ADR 0012, step 3): the
// physics ball <-> cloth hand-off, and shots into the goal net driven the way the engine
// drives them (physics moves the ball with gravity and a ground bounce, then the cloth).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/cloth_ball_test tests/cloth_ball_test.cpp engine/cloth/cloth_ball.cpp engine/cloth/cloth_instance.cpp engine/cloth/cloth_settings.cpp engine/cloth/cloth_sim.cpp engine/cloth/cloth_goal_net.cpp
//   /tmp/cloth_ball_test

#include "engine/cloth/cloth_ball.h"
#include "engine/cloth/cloth_instance.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

using namespace cloth;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static constexpr float kDt = 1.0f / 60.0f;

static bool Near(Vec3 a, Vec3 b, float eps) { return Length(a - b) <= eps; }

static void TestMakeBallSphere() {
    BallBody b;
    b.center = {1.0f, 2.0f, 3.0f};
    b.velocity = {0.0f, 0.0f, 30.0f};
    b.radius = 0.2f;
    b.mass = 0.5f;
    Sphere s = MakeBallSphere(b, kDt);
    Expect(Near(s.center, {1.0f, 2.0f, 3.0f - 0.5f}, 1e-5f), "sphere starts where the ball was dt ago");
    Expect(Near(s.velocity, b.velocity, 1e-6f) && s.radius == 0.2f && std::fabs(s.invMass - 2.0f) < 1e-6f,
           "velocity, radius and inverse mass copied");
    s = MakeBallSphere(b, 1.0f);
    Expect(Near(s.center, b.center - b.velocity * kMaxFrameDt, 1e-5f), "long frames clamped like Step");
    b.mass = 0.0f;
    Expect(MakeBallSphere(b, kDt).invMass == 0.0f, "mass 0 -> kinematic sphere");
    b.velocity.x = std::numeric_limits<float>::quiet_NaN();
    s = MakeBallSphere(b, kDt);
    Expect(Near(s.center, b.center, 0.0f) && Near(s.velocity, {}, 0.0f), "bad velocity -> at rest at the centre");
}

static void TestBallNearCloth() {
    Bounds bounds;
    bounds.min = {-1.0f, 0.0f, 0.0f};
    bounds.max = {1.0f, 2.0f, 2.0f};
    bounds.valid = true;
    BallBody b;
    b.radius = 0.1f;
    b.center = {0.0f, 1.0f, -5.0f};
    Expect(!BallNearCloth(bounds, b, kDt, 0.01f), "far ball is not near");
    b.center = {0.0f, 1.0f, -0.05f};
    Expect(BallNearCloth(bounds, b, kDt, 0.01f), "ball within its radius is near");
    b.center = {0.0f, 1.0f, 3.0f};
    b.velocity = {0.0f, 0.0f, 200.0f}; // went through the whole box this frame
    Expect(BallNearCloth(bounds, b, kDt, 0.01f), "the path, not just the end, is checked");
    bounds.valid = false;
    Expect(!BallNearCloth(bounds, b, kDt, 0.01f), "invalid bounds -> never near");
}

static void TestUntouchedBallUnchanged() {
    ClothInstance inst;
    Settings s;
    s.net.cellSize = 0.4f;
    s = SanitizeSettings(s);
    Placement pl;
    BallBody b;
    b.center = {0.0f, 1.0f, -8.0f};
    b.velocity = {0.0f, 0.0f, 10.0f};
    Sphere sphere = MakeBallSphere(b, kDt);
    inst.Tick(s, pl, kDt, true, &sphere, 1);
    const BallUpdate u = BallAfterStep(b, sphere);
    Expect(!u.touched, "a ball the cloth did not touch is left alone");
    Expect(Near(sphere.center, b.center, 1e-4f), "untouched sweep ends where physics put the ball");
}

// The engine's order each frame: physics integrates the ball (gravity, ground bounce),
// then the cloth sweeps it and writes back position and velocity when it touched.
struct ShotResult {
    bool touched = false;
    float maxZ = -1.0e9f;
    float maxRebound = 0.0f; // fastest speed back out of the goal (-Z) after the first touch
    float finalSpeed = 0.0f;
};

static ShotResult Shoot(ClothInstance& inst, const Settings& s, Vec3 from, Vec3 velocity, int frames) {
    const Placement pl;
    BallBody ball;
    ball.center = from;
    ball.velocity = velocity;
    ShotResult r;
    for (int f = 0; f < frames; ++f) {
        ball.velocity.y -= 9.81f * kDt;
        ball.center += ball.velocity * kDt;
        if (ball.center.y < ball.radius) {
            ball.center.y = ball.radius;
            if (ball.velocity.y < 0.0f) ball.velocity.y *= -0.5f;
        }
        Sphere sphere = MakeBallSphere(ball, kDt);
        inst.Tick(s, pl, kDt, true, &sphere, 1);
        const BallUpdate u = BallAfterStep(ball, sphere);
        if (u.touched) {
            r.touched = true;
            ball.center += u.centerDelta;
            ball.velocity = u.velocity;
        }
        if (r.touched) r.maxRebound = std::max(r.maxRebound, -ball.velocity.z);
        r.maxZ = std::max(r.maxZ, ball.center.z);
    }
    r.finalSpeed = Length(ball.velocity);
    return r;
}

static void TestShotsCaughtAndAbsorbed() {
    Settings s; // default goal net, 12 substeps
    ClothInstance settled;
    const Placement pl;
    for (int i = 0; i < 120; ++i) settled.Tick(s, pl, kDt, true);

    const GoalNetDesc& d = s.net;
    int tunnels = 0;
    int untouched = 0;
    float worstShare = 0.0f; // rebound / shot speed
    float sumRebound = 0.0f;
    int shots = 0;
    for (float speed : {18.0f, 30.0f}) {
        for (float x : {-2.5f, 0.0f, 2.5f}) {
            for (float y : {0.5f, 1.8f}) {
                ClothInstance inst = settled;
                // From 11 m out, aimed to reach (x, y) at the goal line (gravity included).
                const Vec3 from = {x * 0.5f, 0.11f, -11.0f};
                const float t = 11.0f / speed;
                const Vec3 v = {(x - from.x) / t, (y - from.y) / t + 0.5f * 9.81f * t, speed};
                const ShotResult r = Shoot(inst, s, from, v, 120);
                if (!r.touched) ++untouched;
                if (r.maxZ > d.depthBottom + 0.6f) ++tunnels;
                if (std::getenv("CLOTH_BALL_VERBOSE"))
                    std::printf("speed %.0f x %.1f y %.1f: rebound %.2f maxZ %.2f\n", speed, x, y, r.maxRebound, r.maxZ);
                worstShare = std::max(worstShare, r.maxRebound / speed);
                sumRebound += r.maxRebound;
                ++shots;
            }
        }
    }
    Expect(untouched == 0, "every shot reaches the net");
    Expect(tunnels == 0, "no shot passes through the net");
    Expect(worstShare < 0.25f, "the net absorbs the ball (rebound under 25% of the shot speed)");
    Expect(sumRebound / static_cast<float>(shots) < 4.0f, "mean rebound under 4 m/s");
}

static void TestBallRestingInNetNotLaunched() {
    // A ball on the ground pressed into the bottom of the back net (wedged against the
    // pinned ground row) must not be thrown out by the contact push.
    Settings s;
    ClothInstance inst;
    const Placement pl;
    for (int i = 0; i < 120; ++i) inst.Tick(s, pl, kDt, true);
    BallBody ball;
    ball.center = {0.0f, 0.11f, s.net.depthBottom - 0.05f};
    ball.velocity = {0.0f, 0.0f, 1.0f};
    float maxSpeed = 0.0f;
    for (int f = 0; f < 120; ++f) {
        ball.velocity.y -= 9.81f * kDt;
        ball.center += ball.velocity * kDt;
        if (ball.center.y < ball.radius) {
            ball.center.y = ball.radius;
            if (ball.velocity.y < 0.0f) ball.velocity.y *= -0.5f;
        }
        Sphere sphere = MakeBallSphere(ball, kDt);
        inst.Tick(s, pl, kDt, true, &sphere, 1);
        const BallUpdate u = BallAfterStep(ball, sphere);
        if (u.touched) {
            ball.center += u.centerDelta;
            ball.velocity = u.velocity;
        }
        maxSpeed = std::max(maxSpeed, Length(ball.velocity));
    }
    Expect(maxSpeed < 3.0f, "a wedged ball is not launched");
    Expect(ball.center.z > 0.5f, "it stays in the goal");
}

int main() {
    TestMakeBallSphere();
    TestBallNearCloth();
    TestUntouchedBallUnchanged();
    TestShotsCaughtAndAbsorbed();
    TestBallRestingInNetNotLaunched();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("cloth_ball_test: all checks passed\n");
    return 0;
}
