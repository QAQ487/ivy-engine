// visual.emission parse / clamp / save tests.
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/visual_emission_test tests/visual_emission_test.cpp

#include "engine/ecs/visual_emission.h"

#include <cstdio>

using nlohmann::json;
using visual_emission::Parse;
using visual_emission::Rgb;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

int main() {
    const Rgb none{};
    Expect(Parse(json::object()) == none, "missing key: no glow");
    Expect(Parse(json::parse(R"({"emission":"red"})")) == none, "wrong type: no glow");
    Expect(Parse(json::parse(R"({"emission":[1,2]})")) == none, "too short: no glow");
    Expect(Parse(json::parse(R"({"emission":[1,"x",0]})")) == none, "non-number channel: no glow");
    Expect(Parse(json::parse(R"({"emission":[2.5,-1,99]})")) == Rgb{ 2.5f, 0.0f, 10.0f },
        "values above 1 are kept, channels are clamped");

    json j = json::object();
    visual_emission::Save(j, none);
    Expect(!j.contains("emission"), "no glow is not written");
    visual_emission::Save(j, { 0.0f, 1.5f, 0.25f });
    Expect(Parse(j) == Rgb{ 0.0f, 1.5f, 0.25f }, "round trip");

    Expect(visual_emission::ParseMap(json::parse(R"({"emissionMap":5})")).empty(), "map of the wrong type: none");
    Expect(Parse(json::parse(R"({"emissionMap":"rom/a.png"})")) == Rgb{ 1.0f, 1.0f, 1.0f }, "map alone: white");
    Expect(Parse(json::parse(R"({"emissionMap":""})")) == none, "empty map: no glow");
    json m = json::object();
    visual_emission::Save(m, none, "rom/a.png");
    Expect(Parse(m) == none && visual_emission::ParseMap(m) == "rom/a.png", "map with black glow stays off");

    if (g_failed == 0)
        std::printf("visual_emission_test: all passed\n");
    return g_failed == 0 ? 0 : 1;
}
