// letterbox_test.cpp
// Unit tests for engine/rendering/letterbox.h.
//
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/letterbox_test tests/letterbox_test.cpp
//   /tmp/letterbox_test

#include "engine/rendering/letterbox.h"

#include <cstdio>

static int g_failed = 0;

static void Expect(float w, float h, float x, float y, float rw, float rh, const char* msg) {
    const letterbox::Rect r = letterbox::Fit(w, h);
    if (r.x != x || r.y != y || r.width != rw || r.height != rh) {
        std::fprintf(stderr, "FAIL: %s: got %g,%g %gx%g\n", msg, r.x, r.y, r.width, r.height);
        ++g_failed;
    }
}

int main() {
    Expect(1920, 1080, 0, 0, 1920, 1080, "16:9 fills the buffer");
    Expect(2560, 1600, 0, 80, 2560, 1440, "16:10 gets top and bottom bars");
    Expect(2560, 1080, 320, 0, 1920, 1080, "21:9 gets side bars");
    Expect(0, 0, 0, 0, 0, 0, "empty buffer is passed through");
    return g_failed ? 1 : 0;
}
