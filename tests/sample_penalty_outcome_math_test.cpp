// sample_penalty_outcome_math_test.cpp
// Linux-runnable unit tests for samples/scripts/SamplePenaltyOutcomeMath.h (the shot
// outcomes of SamplePenaltyDirectorScript: parsing, keeper move aims, steering, deflects).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/sample_penalty_outcome_math_test tests/sample_penalty_outcome_math_test.cpp
//   /tmp/sample_penalty_outcome_math_test

#include "samples/scripts/SamplePenaltyOutcomeMath.h"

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

static const Outcome kAll[] = {Outcome::Goal, Outcome::Save, Outcome::Block, Outcome::CatchLow,
                               Outcome::CatchHigh, Outcome::CatchJump, Outcome::KeeperMiss, Outcome::Wide};

static void TestParsing() {
    for (Outcome o : kAll) {
        Outcome back = Outcome::Wide;
        Expect(ParseOutcome(OutcomeName(o), back) && back == o, "name round-trips");
    }
    Outcome o = Outcome::Goal;
    Expect(!ParseOutcome("Save", o) && o == Outcome::Goal, "case-sensitive");

    const auto list = ParseOutcomeList(" goal,save  catchLow,,bogus wide ");
    Expect(list.size() == 4 && list[0] == Outcome::Goal && list[1] == Outcome::Save &&
               list[2] == Outcome::CatchLow && list[3] == Outcome::Wide,
           "list keeps order and skips unknown names");
    const auto empty = ParseOutcomeList("");
    Expect(empty.size() == 1 && empty[0] == Outcome::Goal, "empty -> the original goal loop");
    const auto junk = ParseOutcomeList("nope, , ");
    Expect(junk.size() == 1 && junk[0] == Outcome::Goal, "nothing usable -> goal");
}

static void TestClassification() {
    Expect(OutcomeScores(Outcome::Goal) && OutcomeScores(Outcome::KeeperMiss), "goals score");
    for (Outcome o : {Outcome::Save, Outcome::Block, Outcome::CatchLow, Outcome::CatchHigh,
                      Outcome::CatchJump, Outcome::Wide})
        Expect(!OutcomeScores(o), "everything else does not score");
    for (Outcome o : kAll) {
        Expect(OutcomeTouchesKeeper(o) == (OutcomeIsCatch(o) || o == Outcome::Save || o == Outcome::Block),
               "touch = catch, save or block");
        Expect(!(OutcomeTouchesKeeper(o) && OutcomeScores(o)), "a touched ball never scores");
    }
}

static void TestKeeperMoves() {
    for (Outcome o : kAll) {
        for (bool left : {true, false}) {
            const KeeperMove m = KeeperMoveFor(o, left);
            if (o == Outcome::Goal || o == Outcome::Wide) {
                Expect(m.contactTime == 0.0f, "goal / wide have no move");
                continue;
            }
            Expect(m.contactTime > 0.2f && m.contactTime < 1.0f, "contact early in the clip");
            Expect(m.clipPoint.y > 25.0f && m.clipPoint.y < 230.0f, "hands between ground and bar (cm)");
            Expect(m.clipPoint.z > 0.0f, "hands in front of him");
        }
    }
    Expect(KeeperMoveFor(Outcome::Save, true).clipPoint.x > 0.0f &&
               KeeperMoveFor(Outcome::Save, false).clipPoint.x < 0.0f, "save sides");
    Expect(KeeperMoveFor(Outcome::Block, true).clipPoint.x > 0.0f &&
               KeeperMoveFor(Outcome::Block, false).clipPoint.x < 0.0f, "block sides");
}

static void TestMoveAimsReachTheKeeper() {
    // Keeper on his line facing the kicker; importer variants as in the shot math test.
    const V3 keeper = {0.0f, 0.0f, -0.3f};
    for (int sx : {1, -1}) {
        for (int sz : {1, -1}) {
            RigFrame f;
            f.sx = sx;
            f.sz = sz;
            f.yawDeg = sz > 0 ? 0.0f : 180.0f;
            const V3 forward = KeeperClipToWorld(f, keeper, V3{0.0f, 0.0f, 100.0f}, 0.01f, 1.0f) - keeper;
            Expect(forward.z < -0.99f, "keeper clip forward faces the kicker (-Z)");
            for (Outcome o : {Outcome::CatchLow, Outcome::CatchHigh, Outcome::CatchJump, Outcome::Save,
                              Outcome::Block}) {
                const V3 aim = KeeperMoveAim(f, keeper, KeeperMoveFor(o, true), 0.01f, 1.05f, 0.11f);
                Expect(aim.z < keeper.z, "the ball meets him in front of his line");
                Expect(aim.y >= 0.11f && aim.y < 2.44f, "under the bar, above the grass");
                Expect(std::fabs(aim.x) < 3.66f, "inside the posts");
            }
            // His left (clip +X) is the same world side as the original dive logic says.
            const V3 left = KeeperClipToWorld(f, keeper, V3{100.0f, 0.0f, 0.0f}, 0.01f, 1.0f);
            Expect((left.x > 0.0f ? 1.0f : -1.0f) == KeeperLeftWorldX(f), "left side agrees with KeeperLeftWorldX");
        }
    }
    RigFrame f;
    const V3 a = KeeperClipToWorld(f, {}, V3{100.0f, 50.0f, 0.0f}, 0.01f, std::numeric_limits<float>::quiet_NaN());
    const V3 b = KeeperClipToWorld(f, {}, V3{100.0f, 50.0f, 0.0f}, 0.01f, 1.0f);
    Expect(Near(a, b, 1e-6f), "bad reach -> 1");
}

static void TestWideAimsMissTheGoal() {
    for (int i = -3; i < 9; ++i) {
        const V3 aim = WideAim(i, 3.66f, 0.0f);
        Expect(!InGoalMouth(V3{aim.x, aim.y, 0.01f}, 0.0f, 3.66f, 2.44f), "wide never in the mouth");
        Expect(aim.y > 0.5f, "off the ground");
    }
}

static void TestSteeringAndFlight() {
    const V3 p = {0.0f, 0.11f, -11.0f};
    const V3 aim = {1.0f, 1.2f, -0.6f};
    const float t = FlightTime(p, aim, 24.0f);
    const V3 v = LaunchVelocity(p, aim, 24.0f, 9.81f);
    Expect(Near(Ballistic(p, v, t, 9.81f), aim, 1e-3f), "ballistic matches the launch");
    const V3 hands = {1.2f, 1.1f, -0.7f};
    Expect(Near(SteerBall(aim, hands, 0.0f), aim, 1e-6f), "steer starts on the flight");
    Expect(Near(SteerBall(aim, hands, 1.0f), hands, 1e-6f), "steer ends in the hands");
    Expect(Near(SteerBall(aim, hands, 7.0f), hands, 1e-6f), "steer clamps");
    Expect(FlightTime(p, p, 24.0f) == 0.0f, "no distance -> no time");
    const V3 held = HeldBall({0.0f, 1.0f, 0.0f}, {0.4f, 1.0f, 0.0f}, {0.0f, 0.0f, -1.0f}, 0.11f);
    Expect(Near(held, V3{0.2f, 1.0f, -0.066f}, 1e-5f), "held between the hands, out of the palms");
}

static void TestDeflects() {
    for (float x : {-1.5f, 0.0f, 2.0f}) {
        const V3 c = {x, 1.0f, -0.5f};
        const V3 save = DeflectVelocity(Outcome::Save, c, 8.0f);
        const V3 block = DeflectVelocity(Outcome::Block, c, 8.0f);
        Expect(std::fabs(Length(save) - 8.0f) < 1e-3f && std::fabs(Length(block) - 8.0f) < 1e-3f, "speed kept");
        Expect((save.x > 0.0f) == (x >= 0.0f), "save pushes it outwards");
        Expect(save.z > 0.0f && save.y > 0.0f, "save goes up and on behind the line");
        Expect(block.z < 0.0f && block.y > 0.0f, "block rebounds out");
    }
}

static void TestGoalMouth() {
    Expect(InGoalMouth({0.0f, 1.0f, 0.2f}, 0.0f, 3.66f, 2.44f), "centre of the net");
    Expect(!InGoalMouth({0.0f, 1.0f, -0.2f}, 0.0f, 3.66f, 2.44f), "not over the line");
    Expect(!InGoalMouth({4.0f, 1.0f, 0.2f}, 0.0f, 3.66f, 2.44f), "outside the post");
    Expect(!InGoalMouth({0.0f, 2.6f, 0.2f}, 0.0f, 3.66f, 2.44f), "over the bar");
}

int main() {
    TestParsing();
    TestClassification();
    TestKeeperMoves();
    TestMoveAimsReachTheKeeper();
    TestWideAimsMissTheGoal();
    TestSteeringAndFlight();
    TestDeflects();
    TestGoalMouth();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("sample_penalty_outcome_math_test: all checks passed\n");
    return 0;
}
