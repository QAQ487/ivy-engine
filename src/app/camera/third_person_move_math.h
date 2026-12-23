// third_person_move_math.h
// Header-only facing-relative movement helpers for third-person scripts.
// No engine / D3D dependency, so the Linux unit test can compile it.
//
// Convention (matches ThirdPersonCamera): the camera orbits at yaw `cameraYawDeg` behind
// the target and looks along +(sin yaw, cos yaw) in the XZ plane (+Z at yaw 0, +X at 90).
// Input is (x = strafe right, z = forward), each in [-1, 1].

#pragma once

#include <cmath>

namespace tp_move {

constexpr float kDegToRad = 3.14159265358979f / 180.0f;
constexpr float kRadToDeg = 180.0f / 3.14159265358979f;

struct Vec2 {
    float x = 0.0f;
    float z = 0.0f;
};

// World-space XZ direction for WASD input relative to the facing (= camera) yaw:
// W = facing, D = facing + 90 deg, S = facing + 180 deg, A = facing + 270 deg (clockwise
// seen from above).
inline Vec2 CameraRelativeWish(float cameraYawDeg, float inputX, float inputZ) {
    const float yaw = cameraYawDeg * kDegToRad;
    const float fx = std::sin(yaw);
    const float fz = std::cos(yaw);
    const float rx = fz;   // right = (forward.z, -forward.x)
    const float rz = -fx;
    return { rx * inputX + fx * inputZ, rz * inputX + fz * inputZ };
}

// Heading in degrees for a world XZ direction (0 = +Z, 90 = +X).
inline float HeadingDeg(const Vec2& dir) {
    return std::atan2(dir.x, dir.z) * kRadToDeg;
}

// Follow distance to use for a requested one: a non-finite request keeps `current`, and the
// camera never gets closer than kMinFollowDistance.
constexpr float kMinFollowDistance = 0.5f;
inline float FollowDistance(float requested, float current) {
    if (!std::isfinite(requested))
        return current;
    return requested < kMinFollowDistance ? kMinFollowDistance : requested;
}

// Wall avoidance: the camera keeps `fraction` (0..1) of the way from the look-at point to its
// wanted eye. A nearer obstacle pulls it in at once (never a frame inside a wall); it eases
// back out when the way is clear.
constexpr float kAvoidRecoverSpeed = 5.0f;
inline float AvoidFraction(float fraction, float clearFraction, float dt) {
    const float clear = clearFraction < 0.0f ? 0.0f : (clearFraction > 1.0f ? 1.0f : clearFraction);
    if (clear <= fraction)
        return clear;
    const float next = clear + (fraction - clear) * std::exp(-kAvoidRecoverSpeed * dt);
    return clear - next < 1e-3f ? clear : next;
}

} // namespace tp_move
