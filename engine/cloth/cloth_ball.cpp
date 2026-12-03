// cloth_ball.cpp
// See cloth_ball.h (ADR 0012).

#include "engine/cloth/cloth_ball.h"

#include <algorithm>
#include <cmath>

namespace cloth {

namespace {

float FrameDt(float dt) {
    return (std::isfinite(dt) && dt > 0.0f) ? std::min(dt, kMaxFrameDt) : 0.0f;
}

} // namespace

Sphere MakeBallSphere(const BallBody& ball, float dt) {
    Sphere s;
    s.radius = (std::isfinite(ball.radius) && ball.radius > 0.0f) ? ball.radius : 0.0f;
    s.invMass = (std::isfinite(ball.mass) && ball.mass > 0.0f) ? 1.0f / ball.mass : 0.0f;
    if (!IsFinite(ball.center)) return s;
    if (!IsFinite(ball.velocity)) {
        s.center = ball.center;
        return s;
    }
    s.velocity = ball.velocity;
    s.center = ball.center - ball.velocity * FrameDt(dt);
    return s;
}

bool BallNearCloth(const Bounds& clothBounds, const BallBody& ball, float dt, float margin) {
    if (!clothBounds.valid || !IsFinite(ball.center) || !IsFinite(ball.velocity)) return false;
    if (!(ball.radius > 0.0f) || !std::isfinite(ball.radius)) return false;
    const float reach = ball.radius + (std::isfinite(margin) ? std::max(margin, 0.0f) : 0.0f);
    const Vec3 start = ball.center - ball.velocity * FrameDt(dt);
    const float lo[3] = {std::min(start.x, ball.center.x), std::min(start.y, ball.center.y),
                         std::min(start.z, ball.center.z)};
    const float hi[3] = {std::max(start.x, ball.center.x), std::max(start.y, ball.center.y),
                         std::max(start.z, ball.center.z)};
    const float bmin[3] = {clothBounds.min.x, clothBounds.min.y, clothBounds.min.z};
    const float bmax[3] = {clothBounds.max.x, clothBounds.max.y, clothBounds.max.z};
    for (int a = 0; a < 3; ++a) {
        if (hi[a] + reach < bmin[a] || lo[a] - reach > bmax[a]) return false;
    }
    return true;
}

BallUpdate BallAfterStep(const BallBody& ball, const Sphere& sphere) {
    BallUpdate u;
    if (sphere.contacts <= 0 || !IsFinite(sphere.center) || !IsFinite(sphere.velocity) ||
        !IsFinite(ball.center))
        return u;
    u.touched = true;
    u.centerDelta = sphere.center - ball.center;
    u.velocity = sphere.velocity;
    return u;
}

} // namespace cloth
