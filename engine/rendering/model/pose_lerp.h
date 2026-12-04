// pose_lerp.h
// Interpolation between two baked bone poses (Model3D::SampleBakedClip) and the weight of
// a clip crossfade (Model3D::CrossFadeAnimation). Pure math (no
// FBX SDK / D3D), so it is unit-testable on Linux (tests/pose_lerp_test.cpp).
//
// Rotations are blended as quaternions on the shortest arc. Blending Euler angles
// component-wise is wrong for bone globals: an angle that wraps from +179 to -179
// degrees between two samples is blended through 0, so the in-between frame turns the
// bone almost 180 degrees the wrong way (one-frame limb flicker, most visible in slow
// motion, where most frames fall between samples).

#pragma once

#include <cmath>

namespace pose_lerp {

// Quaternions as {x, y, z, w} (FbxQuaternion order). Inputs need not be normalised;
// q and -q are the same rotation. t outside [0, 1] is clamped. The result is unit
// length (identity for degenerate input).
inline void QuatSlerpShortest(const double a[4], const double b[4], double t, double out[4]) {
    if (!(t > 0.0)) t = 0.0; // also catches NaN
    if (t > 1.0) t = 1.0;
    double na = std::sqrt(a[0] * a[0] + a[1] * a[1] + a[2] * a[2] + a[3] * a[3]);
    double nb = std::sqrt(b[0] * b[0] + b[1] * b[1] + b[2] * b[2] + b[3] * b[3]);
    if (!(na > 1e-12) || !(nb > 1e-12) || !std::isfinite(na) || !std::isfinite(nb)) {
        out[0] = out[1] = out[2] = 0.0;
        out[3] = 1.0;
        return;
    }
    double qa[4], qb[4];
    for (int i = 0; i < 4; ++i) {
        qa[i] = a[i] / na;
        qb[i] = b[i] / nb;
    }
    double d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
    if (d < 0.0) { // shortest arc
        d = -d;
        for (double& v : qb) v = -v;
    }
    double wa = 1.0 - t, wb = t;
    if (d < 0.9995) { // otherwise nearly parallel: normalised lerp is exact enough
        const double theta = std::acos(d);
        const double s = std::sin(theta);
        wa = std::sin((1.0 - t) * theta) / s;
        wb = std::sin(t * theta) / s;
    }
    double len = 0.0;
    for (int i = 0; i < 4; ++i) {
        out[i] = qa[i] * wa + qb[i] * wb;
        len += out[i] * out[i];
    }
    len = std::sqrt(len);
    for (int i = 0; i < 4; ++i) out[i] /= len;
}

// Clip crossfade (Model3D::CrossFadeAnimation): the pose shown when the new clip starts
// is blended into the new clip's own pose over the fade time.

// Longest fade accepted; longer requests are clamped.
constexpr double kMaxCrossFadeSec = 10.0;

// Fade time from a caller: non-finite or <= 0 -> 0 (switch instantly), clamped to
// kMaxCrossFadeSec.
inline double SanitizeFadeSeconds(double seconds) {
    if (!std::isfinite(seconds) || seconds <= 0.0) return 0.0;
    return seconds > kMaxCrossFadeSec ? kMaxCrossFadeSec : seconds;
}

// Weight of the new clip's pose elapsed seconds into a fade of duration seconds: 0 at
// the start, 1 at the end, smoothstep in between (no velocity jump at either end).
// No duration -> 1 (new clip only).
inline double CrossFadeWeight(double elapsed, double duration) {
    if (!(duration > 0.0)) return 1.0;
    const double x = elapsed / duration;
    if (!(x > 0.0)) return 0.0; // also catches NaN
    if (x >= 1.0) return 1.0;
    return x * x * (3.0 - 2.0 * x);
}

} // namespace pose_lerp
