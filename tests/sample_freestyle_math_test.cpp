// sample_freestyle_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SampleFreestyleMath.h (the routine text,
// timeline and ball paths of SampleFreestyleScript).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_freestyle_math_test tests/sample_freestyle_math_test.cpp
//   /tmp/sample_freestyle_math_test

#include "samples/scripts/SampleFreestyleMath.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace freestyle;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps) { return std::fabs(a - b) <= eps; }
static bool Near(V3 a, V3 b, float eps) { return penalty::Length(a - b) <= eps; }

static void TestSpots() {
    for (const char* a : {"LT", "RT", "LI", "RI", "LK", "RK", "H"}) {
        const Spot* s = FindSpot(a);
        Expect(s && s->boneA && s->up > 0.0f && s->up < 0.3f, "known spot");
        if (s && s->boneB) Expect(s->weightB > 0.0f && s->weightB < 1.0f, "two-bone spot blends");
    }
    Expect(!FindSpot("lt") && !FindSpot("") && !FindSpot("Head"), "aliases are exact");
}

static void TestParseTouch() {
    Touch t;
    Expect(ParseTouch("LT@0.5-0.7", t) && t.spot == "LT" && Near(t.start, 0.5f, 1e-6f) && Near(t.end, 0.7f, 1e-6f),
           "hold");
    Expect(ParseTouch(" RK @ 0.3 ", t) && t.spot == "RK" && t.start == t.end && t.up == 0.0f, "tap");
    Expect(ParseTouch("H@1-2+0.05", t) && Near(t.up, 0.05f, 1e-6f) && Near(t.end, 2.0f, 1e-6f), "extra height");
    Expect(ParseTouch("H@1+0.05", t) && t.start == t.end && Near(t.up, 0.05f, 1e-6f), "tap with height");
    Expect(!ParseTouch("XX@0.5", t), "unknown spot");
    Expect(!ParseTouch("LT0.5", t), "no @");
    Expect(!ParseTouch("LT@0.7-0.5", t), "end before start");
    Expect(!ParseTouch("LT@abc", t), "not a number");
    Expect(!ParseTouch("LT@0.5-", t), "empty end");
    Expect(!ParseTouch("LT@nan", t) && !ParseTouch("LT@inf", t), "non-finite");
    Expect(!ParseTouch("LT@-1", t), "negative");
}

static void TestParseRoutine() {
    int bad = -1;
    const auto steps = ParseRoutine(" kickUp: LT@1.1, LT@0.5-0.7 ; stall : LI@0.4-2.6,bogus ; idle ;; :LT@1 ", &bad);
    Expect(steps.size() == 3, "three steps (empty / clip-less skipped)");
    Expect(bad == 2, "bogus touch and clip-less step counted");
    if (steps.size() == 3) {
        Expect(steps[0].clip == "kickUp" && steps[0].touches.size() == 2, "first step");
        Expect(steps[0].touches[0].start < steps[0].touches[1].start, "touches sorted by time");
        Expect(steps[1].clip == "stall" && steps[1].touches.size() == 1 && steps[1].touches[0].spot == "LI",
               "second step keeps its good touch");
        Expect(steps[2].clip == "idle" && steps[2].touches.empty(), "a step without touches");
    }
    Expect(ParseRoutine("").empty() && ParseRoutine(" ; ;").empty(), "empty routine");
}

static Timeline Sample() {
    const auto steps = ParseRoutine("a: LT@0.5-0.7, LT@1.1; b: LI@0.4-2.6; c: RK@0.3");
    return BuildTimeline(steps, {1.3f, 3.0f, 0.6f}, 1.5f);
}

static void TestTimeline() {
    const Timeline tl = Sample();
    Expect(tl.stepStart.size() == 3 && Near(tl.stepStart[1], 1.3f, 1e-5f) && Near(tl.stepStart[2], 4.3f, 1e-5f),
           "step starts accumulate");
    Expect(Near(tl.routineEnd, 4.9f, 1e-5f) && Near(tl.loopLength, 6.4f, 1e-5f), "loop = routine + rest");
    Expect(tl.touches.size() == 4, "all touches");
    Expect(Near(tl.touches[2].start, 1.7f, 1e-5f) && Near(tl.touches[2].end, 3.9f, 1e-5f), "absolute times");
    Expect(StepAt(tl, 0.0f) == 0 && StepAt(tl, 1.31f) == 1 && StepAt(tl, 4.5f) == 2 && StepAt(tl, 6.0f) == 2,
           "step lookup");

    // Clamped to the clip, overlaps dropped, bad durations -> 1 s.
    const auto steps = ParseRoutine("a: LT@0.2-5, LT@0.5; b: LT@0.1");
    const Timeline c = BuildTimeline(steps, {1.0f, std::numeric_limits<float>::quiet_NaN()}, -3.0f);
    Expect(c.touches.size() == 2, "overlapping touch dropped");
    Expect(Near(c.touches[0].end, 1.0f, 1e-6f), "hold clamped to its clip");
    Expect(Near(c.routineEnd, 2.0f, 1e-6f) && Near(c.loopLength, 2.0f, 1e-6f), "NaN duration -> 1 s, no negative rest");
}

static void TestPhases() {
    const Timeline tl = Sample();
    Expect(PhaseAt(tl, 0.0f, 0.3f, 0.9f).mode == BallMode::Rest, "rests before the approach");
    BallPhase p = PhaseAt(tl, 0.35f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Approach && p.touch == 0 && Near(p.u, 0.5f, 1e-4f), "slides onto the first spot");
    p = PhaseAt(tl, 0.6f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Held && p.touch == 0 && Near(p.u, 0.5f, 1e-4f), "held");
    p = PhaseAt(tl, 0.9f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Flight && p.touch == 1 && Near(p.from, 0.7f, 1e-5f) && Near(p.to, 1.1f, 1e-5f),
           "flies to the next touch");
    p = PhaseAt(tl, 1.1f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Held && p.touch == 1 && p.u == 1.0f, "a tap is held for an instant");
    p = PhaseAt(tl, 4.7f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Drop && p.touch == 4, "drops after the last touch");
    p = PhaseAt(tl, 6.0f, 0.3f, 0.9f);
    Expect(p.mode == BallMode::Rest && Near(p.to, 5.5f, 1e-4f), "rests (bouncing) after the drop");
    // Every time maps to a phase whose window contains it.
    for (int i = 0; i <= 640; ++i) {
        const float t = i * 0.01f;
        const BallPhase q = PhaseAt(tl, t, 0.3f, 0.9f);
        Expect(q.u >= 0.0f && q.u <= 1.0f, "u in range");
        if (q.mode != BallMode::Rest) Expect(t >= q.from - 1e-5f && t <= q.to + 1e-5f, "inside its window");
    }
    Timeline empty;
    Expect(PhaseAt(empty, 1.0f, 0.3f, 0.9f).mode == BallMode::Rest, "no touches -> rest");
}

static void TestFlight() {
    const float g = 9.81f;
    const V3 p = {0.0f, 0.5f, 0.0f};
    const V3 guess = {0.1f, 0.6f, 0.2f};
    const float T = 0.6f;
    Expect(Near(FlightPos(p, guess, T, g, 0.0f, guess), p, 1e-5f), "starts at the release point");
    Expect(Near(FlightPos(p, guess, T, g, T, guess), guess, 1e-4f), "lands on the guess when it is right");
    const V3 live = {0.3f, 0.9f, 0.1f};
    Expect(Near(FlightPos(p, guess, T, g, T, live), live, 1e-4f), "lands on the live spot");
    // The ball goes up first (a juggle).
    float peak = 0.0f;
    for (int i = 0; i <= 60; ++i) peak = std::max(peak, FlightPos(p, guess, T, g, T * i / 60.0f, guess).y);
    Expect(peak > 0.9f, "rises between touches");
    Expect(Near(VelocityFor(p, guess, 0.0f, g), V3{}, 0.0f), "no time -> no velocity");
}

static void TestBounce() {
    const float g = 9.81f;
    Expect(BounceHeight(0.0f, 0.3f, 0.5f, g) == 0.0f, "lands at 0");
    const float d0 = 2.0f * std::sqrt(2.0f * 0.3f / g);
    Expect(Near(BounceHeight(d0 * 0.5f, 0.3f, 0.5f, g), 0.3f, 1e-4f), "first hop peaks at h0");
    Expect(BounceHeight(d0 * 0.999f, 0.3f, 0.5f, g) < 0.01f, "and comes down");
    const float d1 = 2.0f * std::sqrt(2.0f * 0.15f / g);
    Expect(Near(BounceHeight(d0 + d1 * 0.5f, 0.3f, 0.5f, g), 0.15f, 1e-4f), "second hop lower");
    Expect(BounceHeight(100.0f, 0.3f, 0.5f, g) == 0.0f, "still in the end");
    Expect(BounceHeight(0.1f, 0.0f, 0.5f, g) == 0.0f && BounceHeight(0.1f, 0.3f, 0.5f, 0.0f) == 0.0f, "no hop");
    Expect(Near(FirstBounce(1.0f, 0.5f), 0.25f, 1e-6f) && FirstBounce(-1.0f, 0.5f) == 0.0f, "first bounce");
    Expect(Near(SpinDegrees(0.11f * 3.14159265f, 0.11f), 180.0f, 1e-2f) && SpinDegrees(1.0f, 0.0f) == 0.0f, "spin");
}

static void TestCamera() {
    const V3 chest = {0.0f, 1.35f, 0.0f};
    const V3 ball = {0.1f, 1.0f, 0.4f};
    const V3 front = {0.0f, 0.0f, 1.0f};
    for (int shot = -3; shot < 6; ++shot) {
        for (float t : {0.0f, 1.0f, 4.0f}) {
            const Pose p = ShotFor(shot, chest, ball, front, t);
            Expect(p.eye.y > 0.2f, "camera above the grass");
            const float d = penalty::Length(p.eye - p.target);
            Expect(d > 0.8f && d < 5.0f, "camera near the player");
        }
    }
    Expect(ShotFor(1, chest, ball, front, 0.0f).eye.z > 1.5f, "low shot from the front");
}

int main() {
    TestSpots();
    TestParseTouch();
    TestParseRoutine();
    TestTimeline();
    TestPhases();
    TestFlight();
    TestBounce();
    TestCamera();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("sample_freestyle_math_test: all checks passed\n");
    return 0;
}
