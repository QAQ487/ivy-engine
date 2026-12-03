// cloth_ball.h
// Couples physics balls to a cloth (ADR 0012, step 3). Pure, so the hand-off rules are
// unit-testable on Linux (tests/cloth_ball_test.cpp); engine/ecs/cloth_system.cpp
// gathers the balls and applies the results.
//
// The cloth runs after the physics step, so a ball has already moved this frame. The
// cloth sweeps it along the same path again (from center - velocity * dt to center);
// when the cloth touches it, the swept result replaces the ball's position and velocity.
// Untouched balls are left exactly as physics put them.

#pragma once

#include "engine/cloth/cloth_sim.h"

namespace cloth {

struct BallBody {
    Vec3 center{};   // world centre after this frame's physics
    Vec3 velocity{}; // m/s
    float radius = 0.11f;
    float mass = 0.43f; // <= 0: kinematic (pushes the cloth, is never pushed back)
};

// Sphere for Step: starts where the ball was dt ago (dt clamped like Step) and moves
// with its velocity. A non-finite ball gives a sphere at rest at its centre (or origin).
Sphere MakeBallSphere(const BallBody& ball, float dt);

// True when the ball's path this frame comes within its radius + margin of the
// cloth's bounds (cheap pre-check before Step).
bool BallNearCloth(const Bounds& clothBounds, const BallBody& ball, float dt, float margin);

struct BallUpdate {
    bool touched = false; // false: leave the ball alone
    Vec3 centerDelta{};   // add to the ball's position
    Vec3 velocity{};      // new velocity
};

// Result for the ball after Step moved `sphere` (made by MakeBallSphere from `ball`).
BallUpdate BallAfterStep(const BallBody& ball, const Sphere& sphere);

} // namespace cloth
