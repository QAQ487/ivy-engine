// cloth_settings_test.cpp
// Linux-runnable unit tests for engine/cloth/cloth_settings.{h,cpp} (ADR 0012).
//
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/cloth_settings_test tests/cloth_settings_test.cpp engine/cloth/cloth_settings.cpp engine/cloth/cloth_sim.cpp engine/cloth/cloth_goal_net.cpp
//   /tmp/cloth_settings_test

#include "engine/cloth/cloth_settings.h"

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

static void TestDefaults() {
    const Settings s = SettingsFromJson(nlohmann::json::object());
    Expect(s.preset == kPresetGoalNet, "default preset");
    Expect(s.net.width == 7.32f && s.net.height == 2.44f, "FIFA goal by default");
    Expect(s.texture == kDefaultNetTexture, "default texture is the generated net");
    Expect(s.substeps == Params{}.substeps, "default substeps match the simulation");
    Expect(s.castShadows && s.enabled && s.ground, "default toggles on");
    Expect(s.collideBalls && s.ballTag == kAnyBallTag, "balls collide, any tag, by default");
    const Settings fromNull = SettingsFromJson(nlohmann::json());
    Expect(fromNull.net.width == 7.32f, "non-object JSON gives defaults");
}

static void TestRoundTrip() {
    Settings s;
    s.net.width = 5.0f;
    s.net.height = 2.0f;
    s.net.depthTop = 0.8f;
    s.net.depthBottom = 1.5f;
    s.net.cellSize = 0.2f;
    s.net.mass = 3.0f;
    s.net.pinBackTop = false;
    s.net.uvTileSize = 0.25f;
    s.stiffness = 300.0f;
    s.shearStiffness = 150.0f;
    s.bendStiffness = 10.0f;
    s.damping = 0.1f;
    s.airDrag = 0.5f;
    s.wind = {1.0f, 0.0f, -2.0f};
    s.gravityScale = 0.5f;
    s.maxStretch = 1.2f;
    s.stretchIterations = 4;
    s.substeps = 16;
    s.ground = false;
    s.collideBalls = false;
    s.ballTag = 5;
    s.texture = "rom/texture/other.png";
    s.alphaCutoff = 0.3f;
    s.colorR = 0.9f;
    s.colorG = 0.8f;
    s.colorB = 0.7f;
    s.roughness = 0.4f;
    s.castShadows = false;
    s.enabled = false;
    const Settings r = SettingsFromJson(nlohmann::json::parse(SettingsToJson(s).dump()));
    Expect(SameNet(r.net, s.net), "net round trips");
    Expect(r.stiffness == s.stiffness && r.shearStiffness == s.shearStiffness && r.bendStiffness == s.bendStiffness,
           "stiffness round trips");
    Expect(r.damping == s.damping && r.airDrag == s.airDrag, "damping round trips");
    Expect(r.wind.x == 1.0f && r.wind.z == -2.0f, "wind round trips");
    Expect(r.gravityScale == 0.5f && r.maxStretch == 1.2f, "gravity / stretch round trip");
    Expect(r.stretchIterations == 4 && r.substeps == 16, "iterations round trip");
    Expect(!r.ground && !r.castShadows && !r.enabled, "toggles round trip");
    Expect(!r.collideBalls && r.ballTag == 5, "ball fields round trip");
    Expect(r.texture == s.texture && r.alphaCutoff == 0.3f, "texture round trips");
    Expect(r.colorR == 0.9f && r.colorG == 0.8f && r.colorB == 0.7f && r.roughness == 0.4f, "surface round trips");
}

static void TestClamping() {
    nlohmann::json j = {
        {"preset", "flag"},       {"width", -5.0},        {"cellSize", 0.0},
        {"substeps", 1000},       {"stretchIterations", -1}, {"alphaCutoff", 3.0},
        {"gravityScale", 1e9},    {"color", {{"r", -1.0}, {"g", 2.0}, {"b", "x"}}},
        {"stiffness", "stiff"},   {"texture", 5},         {"ground", 1},
        {"ballTag", -7},          {"collideBalls", "yes"},
    };
    const Settings s = SettingsFromJson(j);
    Expect(s.preset == kPresetGoalNet, "unknown preset -> goalNet");
    Expect(s.net.width == 0.5f, "width clamped");
    Expect(s.net.cellSize >= 0.03f, "cell size clamped");
    Expect(s.substeps == kMaxSubsteps, "substeps clamped");
    Expect(s.stretchIterations == 0, "iterations clamped");
    Expect(s.alphaCutoff == 1.0f, "alpha cutoff clamped");
    Expect(s.gravityScale == kMaxGravityScale, "gravity scale clamped");
    Expect(s.colorR == 0.0f && s.colorG == 1.0f && s.colorB == 1.0f, "color clamped / wrong type ignored");
    Expect(s.stiffness == Params{}.stiffness, "wrong-type stiffness keeps default");
    Expect(s.texture == kDefaultNetTexture, "wrong-type texture keeps default");
    Expect(s.ground, "wrong-type ground keeps default");
    Expect(s.ballTag == kAnyBallTag, "ball tag clamped to -1 (any)");
    Expect(s.collideBalls, "wrong-type collideBalls keeps default");
}

static void TestToParams() {
    Settings s;
    s.gravityScale = 2.0f;
    s.ground = true;
    const Params p = ToParams(s, 1.5f);
    Expect(std::fabs(p.gravity.y + 19.62f) < 1e-4f, "gravity scaled");
    Expect(p.groundEnabled && p.groundY == 1.5f, "ground at the given height");
    Expect(p.substeps == s.substeps && p.maxStretch == s.maxStretch, "simulation fields copied");
}

static void TestSameNet() {
    GoalNetDesc a, b;
    Expect(SameNet(a, b), "equal nets");
    b.cellSize = 0.2f;
    Expect(!SameNet(a, b), "cell size change needs a rebuild");
    b = a;
    b.pinBackTop = !a.pinBackTop;
    Expect(!SameNet(a, b), "pin change needs a rebuild");
}

int main() {
    TestDefaults();
    TestRoundTrip();
    TestClamping();
    TestToParams();
    TestSameNet();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("cloth_settings_test: all checks passed\n");
    return 0;
}
