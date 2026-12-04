// bone_retarget_test.cpp
// Linux-runnable unit tests for engine/rendering/model/bone_retarget.h (binding and
// retargeting a clip made for another skeleton).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/bone_retarget_test tests/bone_retarget_test.cpp
//   /tmp/bone_retarget_test

#include "engine/rendering/model/bone_retarget.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

using namespace bone_retarget;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static void TestNames() {
    Expect(std::strcmp(StripNamespace("mixamorig5:Hips"), "Hips") == 0, "namespace stripped");
    Expect(std::strcmp(StripNamespace("a:b:LeftHand"), "LeftHand") == 0, "last namespace wins");
    Expect(std::strcmp(StripNamespace("Hips"), "Hips") == 0, "no namespace -> whole name");
    Expect(std::strcmp(StripNamespace(nullptr), "") == 0, "null -> empty");
    Expect(SameBoneName("mixamorig5:Hips", "mixamorig:Hips"), "other namespace matches");
    Expect(SameBoneName("Hips", "mixamorig:Hips"), "no namespace matches");
    Expect(!SameBoneName("mixamorig:LeftHand", "mixamorig:LeftHandIndex1"), "prefix of a name does not match");
    Expect(!SameBoneName("mixamorig:", "other:"), "empty bone names never match");
    Expect(!SameBoneName(nullptr, "Hips") && !SameBoneName("Hips", nullptr), "null never matches");
}

static void TestSameSkeletonKeepsClip() {
    SkeletonCompare c;
    c.Add(9.92, 9.92);
    c.Add(27.40, 27.40 * 1.005); // within tolerance (float noise, rounding)
    Expect(!c.NeedsRetarget(), "a clip for this skeleton is not retargeted");
    Expect(std::fabs(c.Scale() - 1.0) < 0.01, "same skeleton -> scale 1");
}

static void TestOtherSkeletonRetargets() {
    // Y Bot (metres) vs the goalkeeper clip's character (centimetres, shorter forearm).
    SkeletonCompare c;
    c.Add(0.2740, 27.72);
    c.Add(0.2761, 21.26);
    c.Add(0.4060, 35.84);
    Expect(c.NeedsRetarget(), "other bone lengths -> retarget");
    Expect(std::fabs(c.Scale() - (0.2740 + 0.2761 + 0.4060) / (27.72 + 21.26 + 35.84)) < 1e-12, "scale = length ratio");

    SkeletonCompare uniform; // the same character in other units still needs the scale
    uniform.Add(0.5, 50.0);
    uniform.Add(0.25, 25.0);
    Expect(uniform.NeedsRetarget() && std::fabs(uniform.Scale() - 0.01) < 1e-12, "units differ -> retarget, scale 0.01");
}

static void TestBadInput() {
    SkeletonCompare c;
    Expect(!c.NeedsRetarget() && c.Scale() == 1.0, "nothing measured -> no retarget, scale 1");
    const double nan = std::numeric_limits<double>::quiet_NaN();
    c.Add(nan, 1.0);
    c.Add(1.0, std::numeric_limits<double>::infinity());
    c.Add(-1.0, 1.0);
    Expect(!c.NeedsRetarget() && c.Scale() == 1.0, "non-finite / negative lengths ignored");
    c.Add(0.0, 0.0);
    Expect(!c.NeedsRetarget(), "zero-length bones never differ");
}

static void TestRootPosition() {
    const double bind[3] = {0.0, 1.0, 0.0};
    const double rest[3] = {0.0, 93.0, 0.0};
    const double now[3] = {150.0, 78.0, 120.0};
    double out[3];
    RootPosition(bind, rest, now, 0.01, out);
    Expect(std::fabs(out[0] - 1.5) < 1e-12 && std::fabs(out[1] - 0.85) < 1e-12 && std::fabs(out[2] - 1.2) < 1e-12,
           "root = bind + scaled clip motion");
    RootPosition(bind, rest, rest, 0.01, out);
    Expect(out[0] == 0.0 && out[1] == 1.0 && out[2] == 0.0, "clip at rest -> bind position");
}

int main() {
    TestNames();
    TestSameSkeletonKeepsClip();
    TestOtherSkeletonRetargets();
    TestBadInput();
    TestRootPosition();
    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("bone_retarget_test: all checks passed\n");
    return 0;
}
