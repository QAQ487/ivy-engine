// patrol_route_test.cpp
// Linux-runnable unit tests for engine/ai/patrol_route.h.
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/patrol_route_test tests/patrol_route_test.cpp
#include "engine/ai/patrol_route.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <vector>

static int g_failed = 0;
#define CHECK(cond) \
    do { if (!(cond)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #cond); ++g_failed; } } while (0)

using namespace patrol;

// Walks a mover along the route at `speed` and returns the points in the order reached.
static std::vector<int> Walk(const std::vector<Point>& pts, Settings s, float speed, float dt,
                             int frames, Cursor& cursor) {
    std::vector<int> reached;
    float x = pts[0].x - 3.0f, z = pts[0].z;
    for (int f = 0; f < frames; ++f) {
        const Step step = Update(cursor, pts.data(), (int)pts.size(), s, x, z, dt);
        if (step.arrivedAt >= 0) reached.push_back(step.arrivedAt);
        if (!step.move) continue;
        const float dx = step.target.x - x, dz = step.target.z - z;
        const float d = std::sqrt(dx * dx + dz * dz);
        if (d <= 0.0f) continue;
        const float m = std::fmin(speed * dt, d);
        x += dx / d * m;
        z += dz / d * m;
    }
    return reached;
}

int main() {
    const std::vector<Point> pts = {{0, 0, 0, 0}, {4, 5, 0, 0}, {4, 0, 4, 0}};

    for (Mode m : {Mode::Loop, Mode::PingPong, Mode::Once})
        CHECK(ModeFromId(ModeId(m)) == m);
    CHECK(ModeFromId("nonsense") == Mode::Loop && ModeFromId("") == Mode::Loop);

    // Order of points; the height difference (point 1 is 5 m up) does not block arrival.
    {
        Cursor c;
        const std::vector<int> r = Walk(pts, {Mode::Loop, 0.3f}, 3.0f, 1.0f / 60.0f, 1500, c);
        CHECK(r.size() >= 6);
        for (size_t i = 0; i < r.size(); ++i) CHECK(r[i] == (int)(i % 3));
        CHECK(!c.finished);
    }
    {
        Cursor c;
        const std::vector<int> r = Walk(pts, {Mode::PingPong, 0.3f}, 3.0f, 1.0f / 60.0f, 1500, c);
        const int expected[] = {0, 1, 2, 1, 0, 1, 2};
        CHECK(r.size() >= 7);
        for (size_t i = 0; i < 7 && i < r.size(); ++i) CHECK(r[i] == expected[i]);
    }
    {
        Cursor c;
        const std::vector<int> r = Walk(pts, {Mode::Once, 0.3f}, 3.0f, 1.0f / 60.0f, 1500, c);
        CHECK((r == std::vector<int>{0, 1, 2}));
        CHECK(c.finished);
        CHECK(!Update(c, pts.data(), 3, {Mode::Once, 0.3f}, 0, 0, 0.1f).move);
    }

    // Waiting: stands for waitSeconds, frozen while dt is 0, then goes to the next point.
    {
        const std::vector<Point> w = {{0, 0, 0, 1.0f}, {5, 0, 0, 0}};
        const Settings s;
        Cursor c;
        Step step = Update(c, w.data(), 2, s, 0, 0, 0.25f);
        CHECK(step.arrivedAt == 0 && !step.move && c.waiting);
        for (int i = 0; i < 100; ++i) CHECK(!Update(c, w.data(), 2, s, 0, 0, 0.0f).move);
        for (int i = 0; i < 3; ++i) {
            step = Update(c, w.data(), 2, s, 0, 0, 0.25f);
            CHECK(!step.move && step.arrivedAt == -1);  // arrival is reported once
        }
        step = Update(c, w.data(), 2, s, 0, 0, 0.25f);
        CHECK(step.move && c.index == 1 && step.target.x == 5.0f);
    }

    // A one-point route is reached once and stays reached, in every mode.
    for (Mode m : {Mode::Loop, Mode::PingPong, Mode::Once}) {
        Cursor c;
        const std::vector<Point> one = {{1, 0, 1, 0}};
        const std::vector<int> r = Walk(one, {m, 0.3f}, 3.0f, 1.0f / 60.0f, 300, c);
        CHECK(r.size() == 1 && c.finished);
    }

    // A tiny or zero radius still lets the mover arrive.
    {
        Cursor c;
        CHECK(Walk(pts, {Mode::Once, 0.0f}, 20.0f, 1.0f / 30.0f, 300, c).size() == 3);
    }

    // Empty routes and routes that lost points while being walked.
    {
        Cursor c;
        CHECK(!Update(c, nullptr, 0, {}, 0, 0, 0.1f).move && !c.finished);
        c.index = 9;
        const Step step = Update(c, pts.data(), 3, {}, 50, 50, 0.1f);
        CHECK(step.move && c.index == 2);
        c.index = -4;
        CHECK(Update(c, pts.data(), 3, {}, 50, 50, 0.1f).move && c.index == 0);
    }

    CHECK(NearestPoint(pts.data(), 3, 3.9f, 3.0f) == 2);
    CHECK(NearestPoint(pts.data(), 3, -9.0f, 0.0f) == 0);
    CHECK(NearestPoint(nullptr, 0, 0, 0) == -1);

    CHECK(ClampFinite(std::numeric_limits<float>::quiet_NaN(), 0, 1, 0.5f) == 0.5f);
    CHECK(ClampFinite(-3, 0, 1, 0.5f) == 0.0f && ClampFinite(9, 0, 1, 0.5f) == 1.0f);

    if (g_failed == 0) std::printf("patrol_route_test: all passed\n");
    return g_failed ? 1 : 0;
}
