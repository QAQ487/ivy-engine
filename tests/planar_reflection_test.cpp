// Planar reflection: mirror camera, clip plane and settings (settings.render.reflection).
// Build from the repo root:
//   g++ -std=c++17 -Wall -Wextra -I. -o /tmp/planar_reflection_test tests/planar_reflection_test.cpp

#include "engine/rendering/environment/planar_reflection_math.h"
#include "engine/scene/reflection_settings.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

using nlohmann::json;

static int g_failed = 0;

static void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::fprintf(stderr, "FAIL: %s\n", msg);
        ++g_failed;
    }
}

static bool Near(float a, float b, float eps = 1e-4f) { return std::fabs(a - b) < eps; }

struct V4 { float x, y, z, w; };

static V4 Mul(const V4& v, const float m[16]) {
    return { v.x * m[0] + v.y * m[4] + v.z * m[8] + v.w * m[12],
             v.x * m[1] + v.y * m[5] + v.z * m[9] + v.w * m[13],
             v.x * m[2] + v.y * m[6] + v.z * m[10] + v.w * m[14],
             v.x * m[3] + v.y * m[7] + v.z * m[11] + v.w * m[15] };
}

// Clip space divided by w.
static V4 Project(float x, float y, float z, const float view[16], const float proj[16]) {
    const V4 c = Mul(Mul({ x, y, z, 1.0f }, view), proj);
    return { c.x / c.w, c.y / c.w, c.z / c.w, c.w };
}

// LH look-at with the layout of XMMatrixLookAtLH.
static void LookAt(const float e[3], const float at[3], float out[16]) {
    float f[3] = { at[0] - e[0], at[1] - e[1], at[2] - e[2] };
    const float fl = std::sqrt(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
    for (float& v : f) v /= fl;
    float r[3] = { f[2], 0.0f, -f[0] };  // up x forward
    const float rl = std::sqrt(r[0] * r[0] + r[2] * r[2]);
    for (float& v : r) v /= rl;
    const float u[3] = { f[1] * r[2] - f[2] * r[1], f[2] * r[0] - f[0] * r[2], f[0] * r[1] - f[1] * r[0] };
    const float m[16] = { r[0], u[0], f[0], 0, r[1], u[1], f[1], 0, r[2], u[2], f[2], 0,
        -(r[0] * e[0] + r[1] * e[1] + r[2] * e[2]), -(u[0] * e[0] + u[1] * e[1] + u[2] * e[2]),
        -(f[0] * e[0] + f[1] * e[1] + f[2] * e[2]), 1 };
    for (int i = 0; i < 16; ++i) out[i] = m[i];
}

static void Check(const float proj[16], const char* name) {
    const float eye[3] = { 3.0f, 4.0f, -6.0f }, at[3] = { 1.0f, 1.5f, 2.0f };
    const float h = 0.5f;
    float view[16], mirror[16], clipped[16];
    LookAt(eye, at, view);
    planar_reflection::MirrorView(view, h, mirror);

    const float det = mirror[0] * (mirror[5] * mirror[10] - mirror[6] * mirror[9])
        - mirror[1] * (mirror[4] * mirror[10] - mirror[6] * mirror[8])
        + mirror[2] * (mirror[4] * mirror[9] - mirror[5] * mirror[8]);
    Expect(Near(det, 1.0f), "the mirrored view is a rotation (winding kept)");
    const V4 mirroredEye = Mul({ eye[0], 2.0f * h - eye[1], eye[2], 1.0f }, mirror);
    Expect(Near(mirroredEye.x, 0) && Near(mirroredEye.y, 0) && Near(mirroredEye.z, 0),
        "the mirrored camera sits below the plane");

    // A point above the plane appears where its mirror image is in the main view.
    const V4 seen = Project(0.5f, 2.0f, 3.0f, mirror, proj);
    const V4 image = Project(0.5f, 2.0f * h - 2.0f, 3.0f, view, proj);
    Expect(Near(seen.x, image.x) && Near(seen.y, -image.y), "same screen x, opposite screen y");

    Expect(planar_reflection::ClipBelow(mirror, proj, h, clipped), "the plane is a valid near plane");
    const V4 on = Project(0.5f, h, 3.0f, mirror, clipped);
    const V4 above = Project(0.5f, h + 1.0f, 3.0f, mirror, clipped);
    const V4 below = Project(0.5f, h - 0.1f, 3.0f, mirror, clipped);
    Expect(Near(on.z, 0.0f), "depth 0 on the plane");
    Expect(above.z > 0.0f && above.z < 1.0f, "above the plane is kept");
    Expect(below.z < 0.0f, "below the plane is clipped");
    Expect(Near(above.x, Project(0.5f, h + 1.0f, 3.0f, mirror, proj).x), "screen position is unchanged");

    // Everything of the old frustum above the plane stays in front of the new far plane.
    bool farOk = true;
    for (float x = -20.0f; x <= 20.0f; x += 2.0f)
        for (float y = h; y <= 20.0f; y += 1.5f)
            for (float z = -10.0f; z <= 40.0f; z += 2.5f) {
                const V4 p = Project(x, y, z, mirror, proj);
                if (p.w <= 0.0f || std::fabs(p.x) > 1 || std::fabs(p.y) > 1 || p.z < 0 || p.z > 1) continue;
                farOk = farOk && Project(x, y, z, mirror, clipped).z <= 1.0001f;
            }
    Expect(farOk, "the far plane cuts nothing off");
    if (g_failed) std::fprintf(stderr, "  (%s)\n", name);
}

int main() {
    const float n = 0.1f, f = 50.0f;
    const float perspective[16] = { 1.3f, 0, 0, 0, 0, 2.3f, 0, 0, 0, 0, f / (f - n), 1, 0, 0, -n * f / (f - n), 0 };
    const float ortho[16] = { 0.1f, 0, 0, 0, 0, 0.18f, 0, 0, 0, 0, 1 / (f - n), 0, 0, 0, -n / (f - n), 1 };
    Check(perspective, "perspective");
    Check(ortho, "orthographic");

    using reflection_settings::Parse;
    const auto def = Parse(json::object());
    Expect(!def.enabled && def.height == 0.0f && def.resolutionScale == 0.5f, "defaults: off");
    const auto s = Parse(json::parse(R"({"enabled":true,"height":-2.5,"resolutionScale":9})"));
    Expect(s.enabled && s.height == -2.5f && s.resolutionScale == 1.0f, "values read, scale clamped");
    Expect(Parse(json::parse(R"({"resolutionScale":0})")).resolutionScale == 0.1f, "scale lower bound");
    const auto back = Parse(reflection_settings::ToJson(s));
    Expect(back.enabled && back.height == s.height && back.resolutionScale == s.resolutionScale, "round trip");
    bool threw = false;
    try { Parse(json::parse("true")); } catch (const std::runtime_error&) { threw = true; }
    Expect(threw, "not an object is an error");

    if (g_failed == 0)
        std::printf("planar_reflection_test: all passed\n");
    return g_failed == 0 ? 0 : 1;
}
