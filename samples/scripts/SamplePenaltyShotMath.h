// SamplePenaltyShotMath.h
// Header-only math for SamplePenaltyDirectorScript (cinematic penalty-kick loop for the
// cloth goal net, ADR 0012). No engine / D3D dependency, so the Linux unit test
// (tests/sample_penalty_shot_math_test.cpp) can compile it.
//
// Conventions: world +Y up; the goal is on the +Z side of the penalty spot. Rotation
// about Y by yaw degrees maps local (x, z) to world (x cos + z sin, -x sin + z cos), as
// DirectX::XMMatrixRotationRollPitchYaw does for a GameObject's rotY.

#pragma once

#include <algorithm>
#include <cmath>

namespace penalty {

constexpr float kPi = 3.14159265358979f;

struct V3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float Dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float Length(V3 a) { return std::sqrt(Dot(a, a)); }
inline V3 Normalize(V3 a, V3 fallback = {0.0f, 0.0f, 1.0f}) {
    const float len = Length(a);
    return len > 1.0e-6f ? a * (1.0f / len) : fallback;
}
inline V3 Lerp(V3 a, V3 b, float t) { return a + (b - a) * t; }
inline bool IsFinite(V3 a) { return std::isfinite(a.x) && std::isfinite(a.y) && std::isfinite(a.z); }

inline float Clamp01(float t) { return std::isfinite(t) ? std::clamp(t, 0.0f, 1.0f) : 0.0f; }
// Slow in, slow out.
inline float Ease(float t) {
    t = Clamp01(t);
    return t * t * (3.0f - 2.0f * t);
}

// Local (x, z) on the ground plane rotated by yaw degrees about +Y.
inline V3 RotateY(V3 local, float yawDeg) {
    const float a = yawDeg * kPi / 180.0f;
    const float c = std::cos(a), s = std::sin(a);
    return {local.x * c + local.z * s, local.y, -local.x * s + local.z * c};
}

// How the engine's import of the clip maps the clip's horizontal axes into the object's
// local space: +1 kept, -1 mirrored. Measured at run time from one bone, so the ball
// lands under the foot whatever axis conversion the importer applied.
struct RigFrame {
    int sx = 1;
    int sz = 1;
    float yawDeg = 0.0f; // kicker rotY that makes the run-up point at the goal (+Z)
};

// clipHipsX / clipHipsZ: where the clip puts the hips just after it starts (clip units,
// non-zero). measuredX / measuredZ: the same bone measured in the object's local space,
// unscaled. A measurement too small to read (or not finite) keeps that axis.
inline RigFrame CalibrateRig(float measuredX, float measuredZ, float clipHipsX, float clipHipsZ) {
    RigFrame f;
    const auto sign = [](float measured, float clip) {
        if (!std::isfinite(measured) || std::fabs(measured) < 0.25f * std::fabs(clip)) return 1;
        return (measured > 0.0f) == (clip > 0.0f) ? 1 : -1;
    };
    f.sx = sign(measuredX, clipHipsX);
    f.sz = sign(measuredZ, clipHipsZ);
    f.yawDeg = f.sz > 0 ? 0.0f : 180.0f;
    return f;
}

// Clip-space point (clip units) -> world offset from the kicker object's origin.
inline V3 ClipToWorldOffset(const RigFrame& f, V3 clipPoint, float scale) {
    const V3 local = {f.sx * clipPoint.x * scale, clipPoint.y * scale, f.sz * clipPoint.z * scale};
    return RotateY(local, f.yawDeg);
}

// Kicker object position that puts the clip's ball point (clip units) on the ball spot.
inline V3 KickerOrigin(const RigFrame& f, V3 ballSpot, V3 clipBallPoint, float scale, float groundY) {
    V3 o = ballSpot - ClipToWorldOffset(f, clipBallPoint, scale);
    o.y = groundY;
    return o;
}

// Initial velocity that carries a body from `from` to `aim` under gravity, with
// horizontal speed `speed` (m/s). Zero when the points coincide horizontally.
inline V3 LaunchVelocity(V3 from, V3 aim, float speed, float gravity) {
    const float dx = aim.x - from.x, dy = aim.y - from.y, dz = aim.z - from.z;
    const float dist = std::sqrt(dx * dx + dz * dz);
    const float t = dist / std::max(speed, 1.0f);
    if (!(t > 1.0e-4f)) return {};
    return {dx / t, dy / t + 0.5f * gravity * t, dz / t};
}

// Aim points across the goal mouth (goal line at goalZ, centred on x = 0): top corners,
// low corners and the middle, so consecutive loops differ.
inline V3 AimPoint(int shot, float halfWidth, float lowY, float highY, float goalZ) {
    static const float kX[6] = {-1.0f, 1.0f, 0.55f, -0.55f, 1.0f, -1.0f};
    static const bool kHigh[6] = {true, true, false, false, false, true};
    const int i = ((shot % 6) + 6) % 6;
    return {kX[i] * halfWidth, kHigh[i] ? highY : lowY, goalZ};
}

// --- Goalkeeper ----------------------------------------------------------------------
// The keeper uses clips from the same importer as the kicker, so the kicker's RigFrame
// also tells how the keeper's clip axes land in the world.

// Keeper rotY: turned round from the kicker, so the clip's forward (+Z) faces the kicker.
inline float KeeperYaw(const RigFrame& f) { return f.yawDeg >= 180.0f ? f.yawDeg - 180.0f : f.yawDeg + 180.0f; }

// World X sign (+1 / -1) of the clip's +X, the keeper's left in a Mixamo clip, for a
// keeper placed with KeeperYaw: the way the "dive to the left" clip carries him.
inline float KeeperLeftWorldX(const RigFrame& f) {
    return RotateY(V3{static_cast<float>(f.sx), 0.0f, 0.0f}, KeeperYaw(f)).x >= 0.0f ? 1.0f : -1.0f;
}

// World X sign of the keeper's dive: towards a high shot (it flies over his hands into
// the top corner), away from a low one (sent the wrong way). The keeper has no collider,
// so he never dives where the ball would pass through him.
inline float KeeperDiveSide(V3 aim, float beatenAboveY) {
    const float towards = aim.x >= 0.0f ? 1.0f : -1.0f;
    return aim.y >= beatenAboveY ? towards : -towards;
}

// True: play the keeper's "dive to the left" clip for a dive to world X sign diveSide.
inline bool KeeperDivesLeft(const RigFrame& f, float diveSide) { return KeeperLeftWorldX(f) * diveSide > 0.0f; }

// Time after the run-up starts at which the keeper leaves his line, so that the dive is
// reachTime into its clip (arms stretched) as the ball arrives: contact, plus the flight
// at horizontal speed `speed`, minus reachTime. Never before the run-up starts.
inline float KeeperDiveTime(float contactTime, V3 from, V3 aim, float speed, float reachTime) {
    const float dx = aim.x - from.x, dz = aim.z - from.z;
    const float t = contactTime + std::sqrt(dx * dx + dz * dz) / std::max(speed, 1.0f) - reachTime;
    return std::isfinite(t) ? std::max(t, 0.0f) : 0.0f;
}

// Small camera shake: smooth pseudo-noise, amplitude in metres.
inline V3 Shake(float time, float amplitude) {
    if (!(amplitude > 0.0f) || !std::isfinite(time)) return {};
    const float x = std::sin(time * 37.0f) * 0.6f + std::sin(time * 61.0f + 1.3f) * 0.4f;
    const float y = std::sin(time * 43.0f + 0.7f) * 0.6f + std::sin(time * 71.0f + 2.1f) * 0.4f;
    return {x * amplitude, y * amplitude, 0.0f};
}

struct Pose {
    V3 eye;
    V3 target;
};

// Keeps a camera above the pitch.
inline Pose AboveGround(Pose p, float minY) {
    p.eye.y = std::max(p.eye.y, minY);
    return p;
}

// --- Shots ---------------------------------------------------------------------------
// side: +1 / -1, the side of the ball opposite the run-up (the kicking foot side), so the
// camera sees the kicker's front and the strike. t: 0..1 through the shot.

// 1. The ball on the spot at grass level, the goal blurred behind it; slow slide.
inline Pose ShotBallOnSpot(V3 ball, float side, float t) {
    const float e = Ease(t);
    Pose p;
    p.eye = ball + Lerp(V3{side * 0.62f, 0.05f, -0.80f}, V3{side * 0.34f, 0.08f, -0.70f}, e);
    p.target = ball + V3{side * -0.05f, 0.22f, 4.0f};
    return p;
}

// 2. The kicker waiting behind the ball, from the front, ball in the foreground; push in.
inline Pose ShotKicker(V3 ball, V3 kickerChest, float side, float t) {
    const float e = Ease(t);
    const V3 toKicker = Normalize(V3{kickerChest.x - ball.x, 0.0f, kickerChest.z - ball.z});
    const V3 across = {toKicker.z * side, 0.0f, -toKicker.x * side};
    Pose p;
    const float back = 1.1f - 0.55f * e; // beyond the ball, away from the kicker
    p.eye = ball - toKicker * back + across * 0.9f + V3{0.0f, 0.55f, 0.0f};
    p.target = kickerChest + V3{0.0f, 0.15f, 0.0f};
    return p;
}

// 3. Run-up: low side camera tracking the hips, ahead of the kicker.
inline Pose ShotRunUp(V3 hips, V3 ball, float side) {
    Pose p;
    p.eye = {ball.x + side * 3.1f, 0.65f, hips.z + 0.25f};
    p.target = {hips.x * 0.6f + ball.x * 0.4f, 0.55f, hips.z + 0.9f};
    return p;
}

// 4. Ball flight: chasing the ball from behind, low and to the side.
inline Pose ShotBallChase(V3 ball, V3 velocity, float side) {
    const V3 dir = Normalize(V3{velocity.x, 0.0f, velocity.z});
    Pose p;
    p.eye = ball - dir * 2.2f + V3{side * 0.55f, 0.3f, 0.0f};
    p.target = ball + dir * 5.0f + V3{0.0f, 0.1f, 0.0f};
    return AboveGround(p, 0.15f);
}

// 5. Reverse angle from outside the net: the net billows towards the camera; push in.
inline Pose ShotNetReverse(V3 aim, float goalZ, float side, float t) {
    const float e = Ease(t);
    Pose p;
    p.eye = Lerp(V3{aim.x * 0.35f + side * 1.9f, 0.85f, goalZ + 4.6f},
                 V3{aim.x * 0.45f + side * 1.4f, 0.95f, goalZ + 3.8f}, e);
    p.target = {aim.x * 0.6f, 1.0f, goalZ + 0.6f};
    return p;
}

// 6. Wide crane past the goal mouth back towards the spot while the net settles.
inline Pose ShotWide(V3 ball, float goalZ, float side, float t) {
    const float e = Ease(t);
    const float a = (side * (-32.0f + 20.0f * e)) * kPi / 180.0f;
    const float radius = 9.5f - 1.0f * e;
    Pose p;
    p.eye = {std::sin(a) * radius, 2.4f + 1.4f * e, goalZ - std::cos(a) * radius};
    p.target = Lerp(V3{0.0f, 1.2f, goalZ}, V3{ball.x * 0.3f, 0.9f, (goalZ + ball.z) * 0.5f}, e);
    return p;
}

} // namespace penalty
