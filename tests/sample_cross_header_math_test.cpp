// sample_cross_header_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SampleCrossHeaderMath.h (plays, timing,
// facing and the camera of SampleCrossHeaderScript).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_cross_header_math_test tests/sample_cross_header_math_test.cpp
//   /tmp/sample_cross_header_math_test

#include "samples/scripts/SampleCrossHeaderMath.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace cross;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps) { return std::fabs(a - b) <= eps; }
static bool Near(V3 a, V3 b, float eps) { return penalty::Length(a - b) <= eps; }

static void TestPlays() {
    for (Play p : {Play::Header, Play::Scissor, Play::Claim, Play::HeaderSave}) {
        Play back = Play::Claim;
        Expect(ParsePlay(PlayName(p), back) && back == p, "name round-trips");
    }
    const auto list = ParsePlayList(" header,claim  Scissor,,scissor bogus headerSave ");
    Expect(list.size() == 4 && list[0] == Play::Header && list[1] == Play::Claim && list[2] == Play::Scissor &&
               list[3] == Play::HeaderSave,
           "order kept, unknown / wrong-case names skipped");
    const auto empty = ParsePlayList("");
    Expect(empty.size() == 1 && empty[0] == Play::Header, "empty -> header");
    Expect(PlayScores(Play::Header) && PlayScores(Play::Scissor) && !PlayScores(Play::Claim) &&
               !PlayScores(Play::HeaderSave),
           "scoring plays");
    Expect(!StrikerTouches(Play::Claim) && StrikerTouches(Play::HeaderSave), "who touches the cross");
    Expect(BackToGoal(Play::Scissor) && !BackToGoal(Play::Header), "overhead kick faces away");
}

static void TestClipTouches() {
    Expect(CrossKickTouch().point.y > 5.0f && CrossKickTouch().point.y < 20.0f, "cross from the grass");
    Expect(HeaderTouch().point.y > 150.0f && HeaderTouch().point.y < 190.0f, "header at head height");
    Expect(ScissorTouch().point.y > 100.0f && ScissorTouch().point.z > 0.0f, "scissor high and in front");
    Expect(ClaimMove().clipPoint.y > 200.0f && ClaimMove().clipPoint.z > 200.0f, "claim high and off his line");
}

static void TestFacing() {
    for (int sx : {1, -1}) {
        for (int sz : {1, -1}) {
            RigFrame f;
            f.sx = sx;
            f.sz = sz;
            f.yawDeg = sz > 0 ? 0.0f : 180.0f;
            for (V3 dir : {V3{0.0f, 0.0f, 1.0f}, V3{1.0f, 0.0f, 0.0f}, V3{-0.6f, 0.0f, -0.8f}, V3{0.3f, 0.0f, 0.9f}}) {
                const float yaw = FacingYaw(f, dir);
                Expect(yaw >= 0.0f && yaw < 360.0f, "yaw normalised");
                const V3 fwd = AttackerClipToWorld(f, yaw, V3{}, V3{0.0f, 0.0f, 100.0f}, 0.01f);
                Expect(Near(fwd, penalty::Normalize(dir), 1e-4f), "clip forward faces dir");
            }
        }
    }
    RigFrame f;
    Expect(FacingYaw(f, V3{}) == f.yawDeg, "no direction -> rig yaw");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    Expect(FacingYaw(f, V3{nan, 0.0f, 1.0f}) == f.yawDeg, "NaN direction -> rig yaw");
}

static void TestVelocity() {
    const V3 a = {15.0f, 0.11f, -9.0f};
    const V3 b = {-0.8f, 1.7f, -7.0f};
    const float g = 9.81f;
    const V3 v = VelocityFor(a, b, 1.25f, g);
    Expect(Near(penalty::Ballistic(a, v, 1.25f, g), b, 1e-3f), "arrives on time");
    Expect(v.y > 0.0f, "lofted");
    Expect(Near(VelocityFor(a, b, 0.0f, g), V3{}, 0.0f), "no time -> no velocity");
}

static void TestTiming() {
    for (Play p : {Play::Header, Play::Scissor, Play::Claim, Play::HeaderSave}) {
        const float touch = p == Play::Scissor ? ScissorTouch().time : HeaderTouch().time;
        const Timing t = PlanTiming(p, 1.0f, 1.25f, touch, 1.6f, 0.2f);
        Expect(Near(t.crossTime, 1.42f, 1e-5f) && Near(t.arrival, 2.67f, 1e-5f), "kick and arrival");
        if (p == Play::Claim) {
            Expect(Near(t.keeperClip + ClaimMove().contactTime, t.arrival, 1e-5f), "keeper's hands on the arrival");
            Expect(Near(t.strikerClip + touch, t.arrival + 0.2f, 1e-5f), "striker late on a claim");
        } else {
            Expect(t.keeperClip < 0.0f, "no claim clip");
            Expect(Near(t.strikerClip + touch, t.arrival, 1e-5f), "striker's touch on the arrival");
        }
        Expect(t.runStart >= 0.0f && t.runStart <= t.strikerClip, "run before the jump");
    }
    const Timing tight = PlanTiming(Play::Header, 0.0f, 0.2f, 0.94f, 5.0f, 0.0f);
    Expect(tight.runStart == 0.0f && tight.strikerClip == 0.0f, "no negative times");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const Timing bad = PlanTiming(Play::Header, nan, nan, nan, nan, nan);
    Expect(std::isfinite(bad.arrival) && std::isfinite(bad.runStart) && bad.arrival > 0.0f, "NaN inputs stay finite");
}

static void TestRun() {
    const Timing t = PlanTiming(Play::Header, 1.0f, 1.25f, 0.94f, 1.6f, 0.0f);
    const V3 spot = {-0.8f, 0.0f, -7.0f};
    const V3 vel = {1.8f, 0.0f, 1.8f};
    const V3 start = RunStart(spot, vel, t);
    Expect(Near(start + vel * (t.strikerClip - t.runStart), spot, 1e-4f), "run ends on the spot");
    Expect(Near(StrikerAt(start, spot, t, 0.0f), start, 1e-6f), "waits at the start");
    Expect(Near(StrikerAt(start, spot, t, t.strikerClip + 1.0f), spot, 1e-6f), "stays on the spot");
    const V3 mid = StrikerAt(start, spot, t, (t.runStart + t.strikerClip) * 0.5f);
    Expect(Near(mid, penalty::Lerp(start, spot, 0.5f), 1e-4f), "constant speed");
    const float nan = std::numeric_limits<float>::quiet_NaN();
    Expect(Near(RunStart(spot, V3{nan, 0.0f, 0.0f}, t), spot, 0.0f), "bad velocity -> on the spot");
}

static void TestAims() {
    for (int i = 0; i < 6; ++i) {
        const V3 a = GoalAim(i, 3.0f, 2.05f, 0.0f);
        Expect(penalty::InGoalMouth(V3{a.x, a.y, 0.01f}, 0.0f, 3.66f, 2.44f), "aim in the mouth");
        Expect((GoalAim(i, 3.0f, 2.05f, 0.0f).x > 0.0f) != (GoalAim(i + 1, 3.0f, 2.05f, 0.0f).x > 0.0f),
               "alternates sides");
    }
}

static void TestCamera() {
    const V3 ball = {15.0f, 0.11f, -9.0f};
    const V3 head = {-0.8f, 1.7f, -7.0f};
    for (float t : {0.0f, 0.5f, 1.0f}) {
        const Pose c = ShotCross(ball, head, t);
        Expect(c.eye.y > 0.3f && penalty::Length(c.eye - ball) < 6.0f, "cross shot near the winger");
        const Pose tp = ShotTouch(head, V3{0.0f, 0.0f, 1.0f}, t);
        Expect(tp.eye.y >= 0.25f && tp.eye.z > head.z, "touch shot from the goal side");
    }
    const Pose f = ShotFlight(ball, head, 0.0f);
    Expect(f.eye.y > 3.0f && f.eye.z < -9.0f, "broadcast from high and behind the box");
}

int main() {
    TestPlays();
    TestClipTouches();
    TestFacing();
    TestVelocity();
    TestTiming();
    TestRun();
    TestAims();
    TestCamera();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("sample_cross_header_math_test: all checks passed\n");
    return 0;
}
