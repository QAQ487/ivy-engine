// settings.render.shadingPath id tests (engine/scene/shading_path.h).
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/shading_path_test tests/shading_path_test.cpp

#include "engine/scene/shading_path.h"

#include <cstdio>
#include <cstring>

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

int main() {
    using namespace shading_path;
    Expect(FromId("forward") == ShadingPath::Forward, "forward id");
    Expect(FromId("deferred") == ShadingPath::Deferred, "deferred id");
    Expect(FromId("compare") == ShadingPath::Compare, "compare id");
    Expect(FromId("") == ShadingPath::Forward, "empty id falls back to forward");
    Expect(FromId("Deferred") == ShadingPath::Forward, "ids are case-sensitive (JSON contract)");
    Expect(FromId("tiled") == ShadingPath::Forward, "unknown id falls back to forward");

    for (ShadingPath p : { ShadingPath::Forward, ShadingPath::Deferred, ShadingPath::Compare }) {
        Expect(FromId(Id(p)) == p, "Id round-trips through FromId");
        Expect(std::strlen(Label(p)) > 0, "every path has a label");
    }

    if (g_failed) {
        std::fprintf(stderr, "%d check(s) failed\n", g_failed);
        return 1;
    }
    std::printf("PASS: shading path ids\n");
    return 0;
}
