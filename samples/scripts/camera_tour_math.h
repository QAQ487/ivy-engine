// camera_tour_math.h
// Pure camera-tour math for SampleCameraTourScript: shots of eye / look-at keys,
// Catmull-Rom inside a shot, hard cuts between shots, looping.
// Unit-tested by tests/camera_tour_math_test.cpp.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

namespace camera_tour {

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

struct Key {
    Vec3 eye;
    Vec3 look;
};

struct Shot {
    float duration = 0.0f;  // seconds
    std::vector<Key> keys;  // evenly spaced in time
};

inline bool Playable(const Shot& s) { return s.duration > 0.0f && !s.keys.empty(); }

// Passes through b at t = 0 and c at t = 1.
inline Vec3 CatmullRom(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, float t) {
    auto axis = [t](float p0, float p1, float p2, float p3) {
        return 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t
                       + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
    };
    return {axis(a.x, b.x, c.x, d.x), axis(a.y, b.y, c.y, d.y), axis(a.z, b.z, c.z, d.z)};
}

// Mostly constant speed with a soft start and stop.
inline float Ease(float t) {
    t = std::min(std::max(t, 0.0f), 1.0f);
    return 0.4f * t + 0.6f * t * t * (3.0f - 2.0f * t);
}

// Eye / look at `time` seconds into the looping tour. False when nothing is playable.
inline bool Sample(const std::vector<Shot>& shots, float time, Key& out) {
    float total = 0.0f;
    for (const Shot& s : shots)
        if (Playable(s)) total += s.duration;
    if (total <= 0.0f)
        return false;
    time = std::fmod(std::max(time, 0.0f), total);

    const Shot* shot = nullptr;
    for (const Shot& s : shots) {
        if (!Playable(s)) continue;
        shot = &s;
        if (time < s.duration) break;
        time -= s.duration;
    }
    const std::vector<Key>& k = shot->keys;
    const std::size_t n = k.size();
    if (n == 1) {
        out = k[0];
        return true;
    }
    const float u = Ease(time / shot->duration) * static_cast<float>(n - 1);
    const std::size_t i = std::min(static_cast<std::size_t>(u), n - 2);
    const float t = u - static_cast<float>(i);
    const Key& a = k[i > 0 ? i - 1 : 0];
    const Key& d = k[std::min(i + 2, n - 1)];
    out.eye = CatmullRom(a.eye, k[i].eye, k[i + 1].eye, d.eye, t);
    out.look = CatmullRom(a.look, k[i].look, k[i + 1].look, d.look, t);
    return true;
}

// SceneTransform rotX / rotY (degrees) that point local +Z from eye to look.
// Transform composes yaw before pitch, so these are not the usual spherical angles.
inline void AimAngles(const Vec3& eye, const Vec3& look, float& pitchDeg, float& yawDeg) {
    const float dx = look.x - eye.x, dy = look.y - eye.y, dz = look.z - eye.z;
    const float sign = dz < 0.0f ? -1.0f : 1.0f;
    const float toDeg = 57.2957795f;
    yawDeg = std::atan2(dx, sign * std::sqrt(dy * dy + dz * dz)) * toDeg;
    pitchDeg = std::atan2(-dy * sign, dz * sign) * toDeg;
}

}  // namespace camera_tour
