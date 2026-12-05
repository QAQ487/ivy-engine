// SampleCrossHeaderMath.h
// Header-only math for SampleCrossHeaderScript (testbed scene_football_cross_header.json):
// which play runs, where the cross meets the striker or the keeper, when each player has
// to start a clip so the touches line up, and the camera shots. No engine / D3D
// dependency, so the Linux unit test (tests/sample_cross_header_math_test.cpp) can
// compile it.
//
// Clip numbers below are clip units (Mixamo: cm, character facing +Z, +X = his left),
// measured on the testbed clips with tools/soccer_clip_probe.py: the time into the clip
// of the touch, and where the ball centre is then, relative to the object's origin.

#pragma once

#include "SamplePenaltyOutcomeMath.h"

#include <cctype>
#include <string>
#include <vector>

namespace cross {

using penalty::Pose;
using penalty::RigFrame;
using penalty::V3;

enum class Play {
    Header,     // cross, the striker heads it into the net
    Scissor,    // cross, the striker (back to goal) scores with an overhead kick
    Claim,      // the keeper comes out and catches the cross above the striker
    HeaderSave, // header on target, the keeper dives and pushes it round the post
    Tackle,     // low cross, the striker shapes to shoot, a defender slides in and clears it
};

inline const char* PlayName(Play p) {
    switch (p) {
    case Play::Header: return "header";
    case Play::Scissor: return "scissor";
    case Play::Claim: return "claim";
    case Play::HeaderSave: return "headerSave";
    case Play::Tackle: return "tackle";
    }
    return "header";
}

inline bool ParsePlay(const std::string& token, Play& out) {
    for (Play p : {Play::Header, Play::Scissor, Play::Claim, Play::HeaderSave, Play::Tackle}) {
        if (token == PlayName(p)) {
            out = p;
            return true;
        }
    }
    return false;
}

// Comma / space separated names, case-sensitive; unknown names skipped. Nothing usable ->
// one header.
inline std::vector<Play> ParsePlayList(const std::string& text) {
    std::vector<Play> plays;
    std::string token;
    const auto flush = [&]() {
        Play p;
        if (ParsePlay(token, p))
            plays.push_back(p);
        token.clear();
    };
    for (char c : text) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c)))
            flush();
        else
            token += c;
    }
    flush();
    if (plays.empty())
        plays.push_back(Play::Header);
    return plays;
}

inline bool PlayScores(Play p) { return p == Play::Header || p == Play::Scissor; }
// The striker's touch decides where the cross goes (the claim goes to the keeper's hands,
// the tackle to the defender's boot).
inline bool StrikerTouches(Play p) { return p != Play::Claim && p != Play::Tackle; }
// Someone else gets there first: the striker's clip starts late.
inline bool StrikerBeaten(Play p) { return p == Play::Claim || p == Play::Tackle; }
// The striker turns his back to the goal for the overhead kick.
inline bool BackToGoal(Play p) { return p == Play::Scissor; }

struct ClipTouch {
    float time = 0.0f; // seconds into the clip
    V3 point;          // ball centre there (clip units)
};

// Kick_Soccerball_2: the ball in front of the right toe as it strikes.
inline ClipTouch CrossKickTouch() { return {0.42f, {-7.5f, 11.0f, 38.0f}}; }
// Header_Soccerball: the forehead coming forward after the head is drawn back.
inline ClipTouch HeaderTouch() { return {0.94f, {-1.5f, 168.0f, -3.0f}}; }
// Scissor_Kick: the right instep high in front of him, swinging up and back.
inline ClipTouch ScissorTouch() { return {0.75f, {-39.5f, 142.0f, 58.0f}}; }
// Soccer_Tackle_2: a slide from a sprint, the right boot along the grass in front of him
// (the clip slides ~4 m: it keeps its root motion while it plays).
inline ClipTouch SlideTouch() { return {0.50f, {7.0f, 11.0f, 340.0f}}; }
// Goalkeeper_Catch_3: he runs out ~3 m and takes the ball above his head.
inline penalty::KeeperMove ClaimMove() { return {1.50f, {23.0f, 221.0f, 296.0f}}; }

// Yaw (degrees) that turns an attacker's clip forward (+Z) to face the horizontal
// direction dir in the world, given the importer frame of the clips. dir ~0 -> f.yawDeg.
inline float FacingYaw(const RigFrame& f, V3 dir) {
    if (!(dir.x * dir.x + dir.z * dir.z > 1.0e-8f) || !penalty::IsFinite(dir))
        return f.yawDeg;
    const float a = std::atan2(dir.x, dir.z) * 180.0f / penalty::kPi;
    float yaw = f.yawDeg + a;
    while (yaw >= 360.0f) yaw -= 360.0f;
    while (yaw < 0.0f) yaw += 360.0f;
    return yaw;
}

// Clip point (clip units) of an attacker at origin turned to yawDeg -> world.
inline V3 AttackerClipToWorld(const RigFrame& f, float yawDeg, V3 origin, V3 clipPoint, float scale) {
    RigFrame g = f;
    g.yawDeg = yawDeg;
    return origin + penalty::ClipToWorldOffset(g, clipPoint, scale);
}

// Initial velocity that carries the ball from `from` to `to` in exactly `seconds`.
inline V3 VelocityFor(V3 from, V3 to, float seconds, float gravity) {
    if (!(seconds > 1.0e-4f) || !std::isfinite(seconds))
        return {};
    return {(to.x - from.x) / seconds, (to.y - from.y) / seconds + 0.5f * gravity * seconds,
            (to.z - from.z) / seconds};
}

// --- Timeline -------------------------------------------------------------------------
// All times are seconds after the loop starts. The winger kicks at kickStart; the cross
// takes crossFlight; the receiver's clip starts so its touch lands on the arrival.

struct Timing {
    float kickStart = 0.0f;   // winger's kick clip starts
    float crossTime = 0.0f;   // his foot meets the ball
    float arrival = 0.0f;     // the cross reaches the touch point
    float strikerClip = 0.0f; // header / scissor clip starts
    float runStart = 0.0f;    // striker starts his run (jog clip)
    float keeperClip = 0.0f;  // keeper's claim clip starts (Claim only)
};

// strikerLate: extra delay of the striker's clip when someone else reaches the cross first
// (claim, tackle). runSeconds: wanted run length; shorter when the loop has no room for it.
inline Timing PlanTiming(Play play, float kickStart, float crossFlight, float strikerTouchTime, float runSeconds,
                         float strikerLate) {
    Timing t;
    const auto safe = [](float v, float fallback) { return std::isfinite(v) && v >= 0.0f ? v : fallback; };
    t.kickStart = safe(kickStart, 0.0f);
    t.crossTime = t.kickStart + CrossKickTouch().time;
    t.arrival = t.crossTime + std::max(safe(crossFlight, 1.0f), 0.2f);
    const float late = StrikerBeaten(play) ? safe(strikerLate, 0.0f) : 0.0f;
    t.strikerClip = std::max(t.arrival - safe(strikerTouchTime, 0.0f) + late, 0.0f);
    t.runStart = std::max(t.strikerClip - safe(runSeconds, 0.0f), 0.0f);
    t.keeperClip = play == Play::Claim ? std::max(t.arrival - ClaimMove().contactTime, 0.0f) : -1.0f;
    return t;
}

// Where the striker starts his run so that, moving at runVelocity (m/s, from the jog clip's
// root motion) from runStart to strikerClip, he stands on spot when the jump starts.
inline V3 RunStart(V3 spot, V3 runVelocity, const Timing& t) {
    const float d = std::max(t.strikerClip - t.runStart, 0.0f);
    V3 s = spot - V3{runVelocity.x, 0.0f, runVelocity.z} * d;
    s.y = spot.y;
    return penalty::IsFinite(s) ? s : spot;
}

// Striker position at loop time `time`: still at the start, then running, then on spot.
inline V3 StrikerAt(V3 start, V3 spot, const Timing& t, float time) {
    const float d = t.strikerClip - t.runStart;
    if (!(d > 1.0e-4f)) return time < t.strikerClip ? start : spot;
    return penalty::Lerp(start, spot, penalty::Clamp01((time - t.runStart) / d));
}

// Aims for the shot after the striker's touch: high corners away from the keeper (he dives
// under them), alternating sides; on target near the keeper's dive for a save.
inline V3 GoalAim(int shot, float halfWidth, float highY, float goalZ) {
    const float side = (shot % 2 == 0) ? 1.0f : -1.0f;
    return {side * halfWidth, highY, goalZ};
}

// --- Sprint ---------------------------------------------------------------------------
// An in-place sprint clip (no root motion) moves the object at a fixed speed. The touch
// clip starts standing, so the runner keeps his momentum into it: from brakeStart he slows
// down linearly to a stop over carrySeconds, ending on the mark.

// Horizontal unit direction of a run that comes in angleDeg off `facing`.
inline V3 RunDirection(V3 facing, float angleDeg) {
    const V3 f = penalty::Normalize(V3{facing.x, 0.0f, facing.z});
    return penalty::RotateY(f, std::isfinite(angleDeg) ? angleDeg : 0.0f);
}

struct Sprint {
    V3 mark;                 // where he stops
    V3 dir = {0.0f, 0.0f, 1.0f}; // horizontal unit run direction
    float speed = 0.0f;      // m/s while sprinting
    float carry = 0.0f;      // seconds of braking
    float runStart = 0.0f;   // loop time the sprint starts
    float brakeStart = 0.0f; // loop time the braking starts (the touch clip starts)
};

// Distance covered after tau seconds of braking (tau clamped to the carry).
inline float BrakeDistance(const Sprint& s, float tau) {
    const float c = std::max(s.carry, 0.0f);
    if (!(c > 1.0e-4f)) return 0.0f;
    const float t = std::clamp(tau, 0.0f, c);
    return s.speed * (t - t * t / (2.0f * c));
}

inline V3 SprintAt(const Sprint& s, float time) {
    const float speed = std::isfinite(s.speed) ? std::max(s.speed, 0.0f) : 0.0f;
    Sprint k = s;
    k.speed = speed;
    const V3 brakeFrom = s.mark - s.dir * BrakeDistance(k, s.carry);
    const float runTime = std::max(s.brakeStart - s.runStart, 0.0f);
    const V3 start = brakeFrom - s.dir * (speed * runTime);
    if (!std::isfinite(time) || time <= s.runStart) return start;
    if (time < s.brakeStart) return start + s.dir * (speed * (time - s.runStart));
    return brakeFrom + s.dir * BrakeDistance(k, time - s.brakeStart);
}

// Leap: the object rises over `rise` seconds to `height` exactly at the touch, then comes
// down over `fall` seconds (the clip itself is a standing header).
inline float LeapHeight(float time, float touchTime, float rise, float fall, float height) {
    if (!(height > 0.0f) || !std::isfinite(time)) return 0.0f;
    const float kHalfPi = 0.5f * penalty::kPi;
    if (time < touchTime) {
        if (!(rise > 1.0e-4f) || time <= touchTime - rise) return 0.0f;
        return height * std::sin(kHalfPi * (1.0f - (touchTime - time) / rise));
    }
    if (!(fall > 1.0e-4f) || time >= touchTime + fall) return 0.0f;
    return height * std::cos(kHalfPi * (time - touchTime) / fall);
}

// Yaw from `from` to `to` (degrees) along the shorter way, u 0..1.
inline float BlendYaw(float from, float to, float u) {
    float d = std::fmod(to - from, 360.0f);
    if (d > 180.0f) d -= 360.0f;
    if (d < -180.0f) d += 360.0f;
    return from + d * penalty::Clamp01(u);
}

// Ball off a sliding boot: on along the slide, back away from goal, and up.
inline V3 DeflectFromSlide(V3 slideDir, V3 goalDir, float speed) {
    const V3 s = penalty::Normalize(V3{slideDir.x, 0.0f, slideDir.z});
    const V3 g = penalty::Normalize(V3{goalDir.x, 0.0f, goalDir.z});
    return penalty::Normalize(s * 0.7f - g * 0.4f + V3{0.0f, 0.45f, 0.0f}) * std::max(speed, 0.0f);
}

// --- Camera ---------------------------------------------------------------------------

// 1. The winger from behind and above his kicking side, looking at the box he crosses to.
inline Pose ShotCross(V3 ball, V3 target, float t) {
    const float e = penalty::Ease(t);
    const V3 dir = penalty::Normalize(V3{target.x - ball.x, 0.0f, target.z - ball.z});
    Pose p;
    p.eye = ball - dir * (3.6f - 0.8f * e) + V3{-dir.z, 0.0f, dir.x} * 1.2f + V3{0.0f, 1.6f, 0.0f};
    p.target = penalty::Lerp(ball, target, 0.35f + 0.25f * e) + V3{0.0f, 0.8f, 0.0f};
    return penalty::AboveGround(p, 0.3f);
}

// 2. Broadcast angle from the side of the box: high, wide, framing ball and receiver.
inline Pose ShotFlight(V3 ball, V3 receiver, float goalZ) {
    const V3 mid = penalty::Lerp(ball, receiver, 0.55f);
    Pose p;
    p.eye = {mid.x * 0.4f - 9.5f, 5.2f, std::min(mid.z, goalZ - 2.0f) - 7.5f};
    p.target = mid + V3{0.0f, 0.6f, 0.0f};
    return p;
}

// 3. Close on the touch, from in front of the receiver (toward the goal side).
inline Pose ShotTouch(V3 contact, V3 facing, float t) {
    const float e = penalty::Ease(t);
    const V3 f = penalty::Normalize(V3{facing.x, 0.0f, facing.z});
    const V3 across = {f.z, 0.0f, -f.x};
    Pose p;
    p.eye = contact + f * (3.2f - 0.6f * e) + across * 1.4f + V3{0.0f, -0.6f, 0.0f};
    p.target = contact + V3{0.0f, -0.25f, 0.0f};
    return penalty::AboveGround(p, 0.25f);
}

// 4. Low tracking shot behind and beside a runner, looking past him at where he is going.
inline Pose ShotRunner(V3 runner, V3 dir, float side) {
    const V3 f = penalty::Normalize(V3{dir.x, 0.0f, dir.z});
    const V3 across = {f.z * side, 0.0f, -f.x * side};
    Pose p;
    p.eye = runner - f * 3.4f + across * 1.3f + V3{0.0f, 1.05f, 0.0f};
    p.target = runner + f * 5.0f + V3{0.0f, 1.3f, 0.0f};
    return penalty::AboveGround(p, 0.4f);
}

} // namespace cross
