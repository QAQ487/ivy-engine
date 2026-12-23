// planar_reflection_math.h
// Mirror camera for a horizontal plane. Matrices are float[16], row-major, row vectors
// (v * M), i.e. the memory layout of DirectX::XMFLOAT4X4.
// Pure logic: unit-testable without D3D (tests/planar_reflection_test.cpp).

#pragma once

#include <cmath>

namespace planar_reflection {

// View matrix of the mirrored camera: mirror the world at y = height, view it, then flip
// view-space Y. Two flips keep it an ordinary rotation, so triangle winding, billboards
// and frustum culling work unchanged. A point ON the plane lands at the same screen X and
// the opposite screen Y as in the main view: sample the picture with v = 1 - v.
inline void MirrorView(const float view[16], float height, float out[16]) {
    for (int c = 0; c < 4; ++c) {
        const float s = (c == 1) ? -1.0f : 1.0f;
        out[0 + c] = s * view[0 + c];
        out[4 + c] = s * -view[4 + c];
        out[8 + c] = s * view[8 + c];
        out[12 + c] = s * (view[12 + c] + 2.0f * height * view[4 + c]);
    }
}

// Replaces the near plane of a centred LH projection (perspective or orthographic, depth
// 0..1) with the world plane y = height, keeping what is above it. `view` is rigid.
// False (out untouched) when the plane cannot be a near plane for this camera.
inline bool ClipBelow(const float view[16], const float proj[16], float height, float out[16]) {
    // World plane (0, 1, 0, -height) in view space.
    const float n[3] = { view[4], view[5], view[6] };
    const float d = -height - (n[0] * view[12] + n[1] * view[13] + n[2] * view[14]);

    // Far frustum corner furthest inside the plane: the new far plane goes through it, so
    // nothing in the old frustum is lost (Lengyel, oblique near-plane clipping).
    const float x = (n[0] < 0.0f ? -1.0f : 1.0f) / proj[0];
    const float y = (n[1] < 0.0f ? -1.0f : 1.0f) / proj[5];
    const bool perspective = proj[11] != 0.0f;
    const float z = perspective ? 1.0f : (1.0f - proj[14]) / proj[10];
    const float w = perspective ? (1.0f - proj[10]) / proj[14] : 1.0f;
    const float dist = n[0] * x + n[1] * y + n[2] * z + d * w;
    if (!(dist > 1e-6f))
        return false;

    for (int i = 0; i < 16; ++i)
        out[i] = proj[i];
    out[2] = n[0] / dist;
    out[6] = n[1] / dist;
    out[10] = n[2] / dist;
    out[14] = d / dist;
    return true;
}

}  // namespace planar_reflection
