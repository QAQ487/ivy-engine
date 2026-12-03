// cloth_instance_test.cpp
// Linux-runnable unit tests for engine/cloth/cloth_instance.{h,cpp} (ADR 0012).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/cloth_instance_test tests/cloth_instance_test.cpp engine/cloth/cloth_instance.cpp engine/cloth/cloth_settings.cpp engine/cloth/cloth_sim.cpp engine/cloth/cloth_goal_net.cpp
//   /tmp/cloth_instance_test

#include "engine/cloth/cloth_instance.h"

#include <cmath>
#include <cstdio>

using namespace cloth;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static constexpr float kDt = 1.0f / 60.0f;

static Settings SmallNet() {
    Settings s;
    s.net.cellSize = 0.4f; // fast tests
    return SanitizeSettings(s);
}

static bool AtRest(const ClothInstance& inst, const Placement& pl) {
    const Cloth& c = inst.GetCloth();
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        const Vec3 want = PlacePoint(pl, c.rest[i]);
        const Vec3 d = c.position[i] - want;
        if (Length(d) > 1e-4f) return false;
    }
    return true;
}

static void TestEditModeRestsAndFollows() {
    ClothInstance inst;
    Settings s = SmallNet();
    Placement pl;
    pl.origin = {1.0f, 0.0f, 2.0f};
    inst.Tick(s, pl, kDt, false);
    Expect(inst.IsBuilt() && !inst.IsSimulating(), "edit tick builds without simulating");
    Expect(AtRest(inst, pl), "edit mode rests at the placement");
    const auto version = inst.PositionsVersion();
    inst.Tick(s, pl, kDt, false);
    Expect(inst.PositionsVersion() == version, "unchanged edit tick does not touch positions");
    pl.yawRadians = 0.5f;
    inst.Tick(s, pl, kDt, false);
    Expect(AtRest(inst, pl) && inst.PositionsVersion() != version, "moving the object moves the resting net");
}

static void TestPlaySimulatesAndStopResets() {
    ClothInstance inst;
    Settings s = SmallNet();
    Placement pl;
    inst.Tick(s, pl, kDt, false);
    for (int i = 0; i < 30; ++i) inst.Tick(s, pl, kDt, true);
    Expect(inst.IsSimulating(), "play simulates");
    Expect(!AtRest(inst, pl), "gravity moves the net in play");
    inst.Tick(s, pl, kDt, false);
    Expect(!inst.IsSimulating() && AtRest(inst, pl), "leaving play returns to rest");
}

static void TestPinsFollowInPlay() {
    ClothInstance inst;
    Settings s = SmallNet();
    Placement pl;
    for (int i = 0; i < 5; ++i) inst.Tick(s, pl, kDt, true);
    pl.origin = {0.0f, 0.0f, 3.0f};
    inst.Tick(s, pl, kDt, true);
    const Cloth& c = inst.GetCloth();
    bool pinsOk = true;
    for (size_t i = 0; i < c.ParticleCount(); ++i) {
        if (c.invMass[i] != 0.0f) continue;
        pinsOk = pinsOk && Length(c.position[i] - PlacePoint(pl, c.rest[i])) < 1e-4f;
    }
    Expect(pinsOk, "pinned particles follow the object in play");
}

static void TestRebuildOnNetChange() {
    ClothInstance inst;
    Settings s = SmallNet();
    Placement pl;
    inst.Tick(s, pl, kDt, false);
    const auto topology = inst.TopologyVersion();
    const size_t before = inst.GetCloth().ParticleCount();
    inst.Tick(s, pl, kDt, false);
    Expect(inst.TopologyVersion() == topology, "same settings do not rebuild");
    s.stiffness = 100.0f; // simulation-only change
    inst.Tick(s, pl, kDt, false);
    Expect(inst.TopologyVersion() == topology, "simulation fields do not rebuild");
    s.net.cellSize = 0.3f;
    s = SanitizeSettings(s);
    inst.Tick(s, pl, kDt, false);
    Expect(inst.TopologyVersion() != topology, "net change rebuilds");
    Expect(inst.GetCloth().ParticleCount() > before, "finer cells -> more particles");
}

static void TestResetAndSpheres() {
    ClothInstance inst;
    Settings s = SmallNet();
    Placement pl;
    Sphere ball;
    ball.center = {0.0f, 1.2f, -1.0f};
    ball.velocity = {0.0f, 0.0f, 20.0f};
    int contacts = 0;
    for (int i = 0; i < 20; ++i) contacts += inst.Tick(s, pl, kDt, true, &ball, 1).sphereContacts;
    Expect(contacts > 0, "spheres reach the simulation");
    inst.Reset();
    Expect(AtRest(inst, pl), "reset returns to rest");
}

// A shot: 20 frames of a ball flying into the middle of the net from 1 m out.
static Vec3 ShootFrames(ClothInstance& inst, const Settings& s, const Placement& pl, int frames) {
    Sphere ball;
    ball.center = {0.0f, 1.2f, -1.0f};
    ball.velocity = {0.0f, 0.0f, 20.0f};
    for (int i = 0; i < frames; ++i) inst.Tick(s, pl, kDt, true, &ball, 1); // Step moves the sphere
    return ball.center;
}

static bool SamePositions(const ClothInstance& a, const ClothInstance& b) {
    const Cloth& ca = a.GetCloth();
    const Cloth& cb = b.GetCloth();
    if (ca.ParticleCount() != cb.ParticleCount()) return false;
    for (size_t i = 0; i < ca.ParticleCount(); ++i)
        if (Length(ca.position[i] - cb.position[i]) > 1e-5f) return false;
    return true;
}

static bool HasContactMemory(const ClothInstance& inst) {
    for (const Vec3& m : inst.GetCloth().contactMemory)
        if (Dot(m, m) > 0.5f) return true;
    return false;
}

// ScriptApi_ClothReset (v54) for a title-screen loop: reset mid-Play keeps simulating
// from rest, and every shot after a reset plays out like the first one.
static void TestResetLoopRepeats() {
    Settings s = SmallNet();
    Placement pl;
    pl.origin = {0.5f, 0.0f, 0.25f};

    ClothInstance unbuilt;
    unbuilt.Reset();
    Expect(!unbuilt.IsBuilt(), "reset before the first tick builds nothing");

    ClothInstance first;
    const Vec3 firstBall = ShootFrames(first, s, pl, 20);

    ClothInstance looped;
    ShootFrames(looped, s, pl, 20); // the ball ends pressed into the net
    Expect(HasContactMemory(looped), "the net remembers touching the ball");
    looped.Reset();
    Expect(!HasContactMemory(looped), "reset forgets remembered contacts");
    Expect(looped.IsSimulating() && AtRest(looped, pl), "reset mid-Play: at rest, still simulating");
    const auto version = looped.PositionsVersion();
    const Vec3 loopBall = ShootFrames(looped, s, pl, 20);
    Expect(looped.PositionsVersion() > version, "simulation continues after the reset");
    Expect(SamePositions(first, looped), "a shot after a reset moves the net like the first shot");
    Expect(Length(firstBall - loopBall) < 1e-5f, "and the ball ends in the same place");
}

int main() {
    TestEditModeRestsAndFollows();
    TestPlaySimulatesAndStopResets();
    TestPinsFollowInPlay();
    TestRebuildOnNetChange();
    TestResetAndSpheres();
    TestResetLoopRepeats();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("cloth_instance_test: all checks passed\n");
    return 0;
}
