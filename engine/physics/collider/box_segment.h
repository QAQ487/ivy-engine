// box_segment.h
// Where a segment comes closest to (or deepest into) a box. Pure; box-local space.

#pragma once

#include <algorithm>
#include <cmath>

// Signed distance from a point to an origin-centred box: negative inside.
inline float Box_SignedDistance(const float p[3], const float half[3]) {
    float outsideSq = 0.0f;
    float inside = -1e30f;
    for (int i = 0; i < 3; ++i) {
        const float d = std::fabs(p[i]) - half[i];
        inside = (std::max)(inside, d);
        if (d > 0.0f) outsideSq += d * d;
    }
    return outsideSq > 0.0f ? std::sqrt(outsideSq) : inside;
}

// Parameter t in [0, 1] of the point on a->b with the smallest signed distance.
// That distance is convex along a segment (the box is convex), so a ternary
// search finds it.
inline float Box_DeepestSegmentT(const float a[3], const float b[3], const float half[3]) {
    const auto distanceAt = [&](float t) {
        const float p[3] = { a[0] + (b[0] - a[0]) * t,
                             a[1] + (b[1] - a[1]) * t,
                             a[2] + (b[2] - a[2]) * t };
        return Box_SignedDistance(p, half);
    };
    float lo = 0.0f, hi = 1.0f;
    for (int i = 0; i < 32; ++i) {
        const float m1 = lo + (hi - lo) / 3.0f;
        const float m2 = hi - (hi - lo) / 3.0f;
        if (distanceAt(m1) < distanceAt(m2)) hi = m2;
        else lo = m1;
    }
    return 0.5f * (lo + hi);
}
