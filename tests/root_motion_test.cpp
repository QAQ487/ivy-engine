// root_motion_test.cpp
// Linux-runnable unit tests for engine/rendering/model/root_motion.h (visual.rootMotion
// parsing, script ABI values, in-place shift).
//
// Build from the repo root:
//   g++ -std=c++17 -O2 -Wall -Wextra -I. -o /tmp/root_motion_test tests/root_motion_test.cpp
//   /tmp/root_motion_test

#include "engine/rendering/model/root_motion.h"

#include <cmath>
#include <cstdio>
#include <string>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(double a, double b) { return std::fabs(a - b) < 1e-9; }

int main() {
    using root_motion::Mode;

    // JSON spellings round-trip; anything else is rejected and leaves out alone.
    Mode m = Mode::InPlace;
    Expect(root_motion::ParseMode("clip", m) && m == Mode::Clip, "parse clip");
    Expect(root_motion::ParseMode("inPlace", m) && m == Mode::InPlace, "parse inPlace");
    m = Mode::Clip;
    Expect(!root_motion::ParseMode("inplace", m) && m == Mode::Clip, "case-sensitive");
    Expect(!root_motion::ParseMode("", m) && m == Mode::Clip, "empty rejected");
    Expect(!root_motion::ParseMode("in_place", m), "other spelling rejected");
    Expect(std::string(root_motion::ModeName(Mode::Clip)) == "clip", "name clip");
    Expect(std::string(root_motion::ModeName(Mode::InPlace)) == "inPlace", "name inPlace");
    for (Mode mode : {Mode::Clip, Mode::InPlace}) {
        Mode back = Mode::Clip;
        Expect(root_motion::ParseMode(root_motion::ModeName(mode), back) && back == mode,
               "name parses back");
    }

    // Script ABI: 1 = inPlace, everything else = clip.
    Expect(root_motion::FromInt(0) == Mode::Clip, "int 0");
    Expect(root_motion::FromInt(1) == Mode::InPlace, "int 1");
    Expect(root_motion::FromInt(2) == Mode::Clip, "int 2 falls back");
    Expect(root_motion::FromInt(-1) == Mode::Clip, "int -1 falls back");

    // Shift puts the sampled root back over the first-frame root.
    const root_motion::Shift s = root_motion::InPlaceShift(-14.0, 30.0, -92.0, 319.0);
    Expect(Near(s.x, 78.0) && Near(s.z, -289.0), "shift values");
    Expect(Near(-92.0 + s.x, -14.0) && Near(319.0 + s.z, 30.0), "shift lands on start");
    const root_motion::Shift zero = root_motion::InPlaceShift(5.0, 6.0, 5.0, 6.0);
    Expect(Near(zero.x, 0.0) && Near(zero.z, 0.0), "first frame unshifted");

    if (g_failed) {
        std::fprintf(stderr, "%d failure(s)\n", g_failed);
        return 1;
    }
    std::printf("root_motion_test: all passed\n");
    return 0;
}
