// sample_penalty_shot_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SamplePenaltyShotMath.h (the math of
// SamplePenaltyDirectorScript: kicker placement from a measured bone, aiming, shots).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_penalty_shot_math_test tests/sample_penalty_shot_math_test.cpp
//   /tmp/sample_penalty_shot_math_test

#include "samples/scripts/SamplePenaltyShotMath.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace penalty;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(V3 a, V3 b, float eps) { return Length(a - b) <= eps; }

// The clip numbers SamplePenaltyDirectorScript uses (Mixamo "Soccer Penalty Kick", cm).
static const V3 kClipBall = {-97.0f, 11.0f, 220.0f};
static const V3 kClipHips = {-14.8f, 90.0f, 32.5f};
static const float kScale = 0.01f;

// An importer that maps clip (x, z) to object-local (sx x, sz z).
static V3 Imported(int sx, int sz, V3 clip) { return {sx * clip.x, clip.y, sz * clip.z}; }

static void TestCalibrationPutsBallUnderFoot() {
    const V3 spot = {0.0f, 0.11f, -11.0f};
    for (int sx : {1, -1}) {
        for (int sz : {1, -1}) {
            // Measured in the kicker's local space (unscaled), placed with rotY 0.
            const V3 hips = Imported(sx, sz, kClipHips);
            const RigFrame f = CalibrateRig(hips.x, hips.z, kClipHips.x, kClipHips.z);
            Expect(f.sx == sx && f.sz == sz, "calibration reads both axes");
            const V3 origin = KickerOrigin(f, spot, kClipBall, kScale, 0.0f);
            Expect(origin.y == 0.0f, "kicker stands on the ground");
            // Where the engine would draw the clip's ball point: object transform (rotY,
            // scale) applied to the imported local point.
            const V3 ballWorld = origin + RotateY(Imported(sx, sz, kClipBall) * kScale, f.yawDeg);
            Expect(Near(V3{ballWorld.x, 0.0f, ballWorld.z}, V3{spot.x, 0.0f, spot.z}, 1e-4f),
                   "the clip's contact point lands on the ball spot");
            // The run-up (clip +Z) heads for the goal (+Z).
            const V3 forward = RotateY(Imported(sx, sz, V3{0.0f, 0.0f, 1.0f}), f.yawDeg);
            Expect(forward.z > 0.99f, "the kicker runs towards the goal");
        }
    }
}

static void TestCalibrationKeepsUnreadableAxes() {
    RigFrame f = CalibrateRig(0.5f, std::numeric_limits<float>::quiet_NaN(), -14.8f, 32.5f);
    Expect(f.sx == 1 && f.sz == 1 && f.yawDeg == 0.0f, "tiny / NaN measurements keep the axes");
    f = CalibrateRig(14.8f, -32.5f, -14.8f, 32.5f);
    Expect(f.sx == -1 && f.sz == -1 && f.yawDeg == 180.0f, "both mirrored -> turned round");
}

static void TestLaunchReachesAim() {
    const V3 from = {0.0f, 0.11f, -11.0f};
    for (float speed : {18.0f, 24.0f, 30.0f}) {
        for (int shot = 0; shot < 6; ++shot) {
            const V3 aim = AimPoint(shot, 3.0f, 0.45f, 2.05f, 0.0f);
            const V3 v = LaunchVelocity(from, aim, speed, 9.81f);
            // Fly with small steps until the goal line.
            V3 p = from, vel = v;
            const float h = 1.0f / 1200.0f;
            for (int i = 0; i < 20000 && p.z < aim.z; ++i) {
                vel.y -= 9.81f * h;
                p = p + vel * h;
            }
            Expect(std::fabs(p.x - aim.x) < 0.05f && std::fabs(p.y - aim.y) < 0.05f, "the shot reaches its aim point");
            Expect(std::fabs(std::sqrt(v.x * v.x + v.z * v.z) - speed) < 1e-3f, "horizontal speed as asked");
        }
    }
    Expect(Near(LaunchVelocity(from, from, 24.0f, 9.81f), V3{}, 0.0f), "no horizontal distance -> no launch");
}

static void TestAimPointsInsideTheGoal() {
    bool left = false, right = false, high = false, low = false;
    for (int shot = -6; shot < 24; ++shot) {
        const V3 a = AimPoint(shot, 3.0f, 0.45f, 2.05f, 0.0f);
        Expect(std::fabs(a.x) <= 3.0f && a.y >= 0.45f && a.y <= 2.05f && a.z == 0.0f, "aim inside the goal mouth");
        left |= a.x < -2.0f;
        right |= a.x > 2.0f;
        high |= a.y > 2.0f;
        low |= a.y < 0.5f;
    }
    Expect(left && right && high && low, "aims cover both corners, high and low");
    Expect(!Near(AimPoint(0, 3, 0.45f, 2.05f, 0), AimPoint(1, 3, 0.45f, 2.05f, 0), 0.1f), "consecutive shots differ");
}

static bool GoodPose(const Pose& p) {
    return IsFinite(p.eye) && IsFinite(p.target) && p.eye.y > 0.04f && Length(p.target - p.eye) > 0.5f;
}

static void TestShotsStayAboveGround() {
    const V3 spot = {0.0f, 0.11f, -11.0f};
    const V3 chest = {-0.97f, 1.35f, -13.2f};
    for (float side : {1.0f, -1.0f}) {
        for (int i = 0; i <= 20; ++i) {
            const float t = i / 20.0f;
            Expect(GoodPose(ShotBallOnSpot(spot, side, t)), "ball shot above the grass");
            const Pose k = ShotKicker(spot, chest, side, t);
            Expect(GoodPose(k) && Length(k.eye - chest) > 1.5f, "kicker shot keeps its distance");
            Expect(GoodPose(ShotNetReverse(V3{2.5f, 2.0f, 0.0f}, 0.0f, side, t)), "net shot above the grass");
            const Pose w = ShotWide(spot, 0.0f, side, t);
            Expect(GoodPose(w) && w.eye.z < 0.0f, "wide shot in front of the goal");
            const V3 hips = Lerp(V3{-0.85f, 0.9f, -12.9f}, V3{-0.4f, 0.9f, -10.0f}, t);
            const Pose r = ShotRunUp(hips, spot, side);
            Expect(GoodPose(r) && (r.eye.x - spot.x) * side > 2.0f, "run-up camera on the kicking side");
        }
        // The chase camera follows behind a ball skimming the grass.
        const Pose c = ShotBallChase(V3{0.5f, 0.11f, -6.0f}, V3{2.0f, 1.0f, 24.0f}, side);
        Expect(GoodPose(c) && c.eye.z < -6.0f && c.target.z > -6.0f, "chase camera behind the ball, looking ahead");
    }
    Expect(GoodPose(ShotBallOnSpot(spot, 1.0f, std::numeric_limits<float>::quiet_NaN())), "bad t is clamped");
}

static void TestKeeperFacesKickerAndDivesTheRightWay() {
    // Where the "dive to the left" clip puts the keeper's hips at full stretch (clip cm).
    const V3 diveLeftHips = {256.0f, 15.0f, 155.0f};
    for (int sx : {1, -1}) {
        for (int sz : {1, -1}) {
            RigFrame f;
            f.sx = sx;
            f.sz = sz;
            f.yawDeg = sz > 0 ? 0.0f : 180.0f; // as CalibrateRig sets it
            const float yaw = KeeperYaw(f);
            Expect(yaw >= 0.0f && yaw < 360.0f, "keeper yaw in range");
            const V3 forward = RotateY(Imported(sx, sz, V3{0.0f, 0.0f, 1.0f}), yaw);
            Expect(forward.z < -0.99f, "the keeper faces the kicker (-Z)");
            const V3 dive = RotateY(Imported(sx, sz, diveLeftHips) * kScale, yaw);
            Expect((dive.x > 0.0f ? 1.0f : -1.0f) == KeeperLeftWorldX(f), "the left dive goes to KeeperLeftWorldX");
            Expect(dive.z < 0.0f, "the dive comes off the line towards the kicker");
            for (float side : {1.0f, -1.0f}) {
                const V3 hips = KeeperDivesLeft(f, side) ? dive : RotateY(Imported(sx, sz, V3{-256.0f, 15.0f, 155.0f}) * kScale, yaw);
                Expect(hips.x * side > 0.0f, "the chosen clip dives to the asked side");
            }
        }
    }
}

static void TestKeeperGuess() {
    Expect(KeeperDiveSide(V3{3.0f, 2.05f, 0.0f}, 1.6f) == 1.0f, "high shot right: dives right, the ball beats him over the top");
    Expect(KeeperDiveSide(V3{-3.0f, 2.05f, 0.0f}, 1.6f) == -1.0f, "high shot left: dives left");
    Expect(KeeperDiveSide(V3{1.65f, 0.45f, 0.0f}, 1.6f) == -1.0f, "low shot right: sent the wrong way");
    Expect(KeeperDiveSide(V3{-3.0f, 0.45f, 0.0f}, 1.6f) == 1.0f, "low shot left: sent the wrong way");
}

static void TestKeeperDiveTime() {
    const V3 from = {0.0f, 0.11f, -11.0f};
    const V3 aim = {3.0f, 2.05f, 0.0f};
    const float flight = std::sqrt(9.0f + 121.0f) / 24.0f;
    Expect(std::fabs(KeeperDiveTime(0.71f, from, aim, 24.0f, 0.85f) - (0.71f + flight - 0.85f)) < 1e-5f,
           "stretched as the ball arrives");
    Expect(KeeperDiveTime(0.1f, from, aim, 24.0f, 5.0f) == 0.0f, "never before the run-up");
    Expect(KeeperDiveTime(std::numeric_limits<float>::quiet_NaN(), from, aim, 24.0f, 0.85f) == 0.0f, "bad input -> 0");
}

static void TestShakeBounded() {
    float peak = 0.0f;
    for (int i = 0; i < 1000; ++i) peak = std::max(peak, Length(Shake(i * 0.013f, 0.1f)));
    Expect(peak > 0.05f && peak <= 0.1f * std::sqrt(2.0f) + 1e-4f, "shake within its amplitude");
    Expect(Near(Shake(1.0f, 0.0f), V3{}, 0.0f) && Near(Shake(std::numeric_limits<float>::infinity(), 1.0f), V3{}, 0.0f),
           "no amplitude or bad time -> no shake");
}

int main() {
    TestCalibrationPutsBallUnderFoot();
    TestCalibrationKeepsUnreadableAxes();
    TestLaunchReachesAim();
    TestAimPointsInsideTheGoal();
    TestShotsStayAboveGround();
    TestKeeperFacesKickerAndDivesTheRightWay();
    TestKeeperGuess();
    TestKeeperDiveTime();
    TestShakeBounded();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("sample_penalty_shot_math_test: all checks passed\n");
    return 0;
}
