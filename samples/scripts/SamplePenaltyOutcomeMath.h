// SamplePenaltyOutcomeMath.h
// Header-only math for the shot outcomes of SamplePenaltyDirectorScript (field
// "outcomes"): which keeper clip plays, where the ball is aimed, how it is steered into
// the keeper's hands and what happens after. No engine / D3D dependency, so the Linux
// unit test (tests/sample_penalty_outcome_math_test.cpp) can compile it.
//
// Keeper clip numbers below are clip units (Mixamo: cm, keeper facing +Z, +X = his
// left), measured on the testbed clips with tools/soccer_clip_probe.py: the time into
// the clip when the hands (or body) reach the ball, and the midpoint of the hands there.

#pragma once

#include "SamplePenaltyShotMath.h"

#include <cctype>
#include <string>
#include <vector>

namespace penalty {

enum class Outcome {
    Goal,       // the original loop: the keeper dives (beaten), the ball hits the net
    Save,       // full-length dive, the ball is pushed round the post
    Block,      // low sprawling block, the ball rebounds out
    CatchLow,   // keeper drops and gathers a low shot at his body
    CatchHigh,  // chest / head-height catch
    CatchJump,  // jumping catch under the bar
    KeeperMiss, // he jumps for it and misses: the ball goes in beside his hand
    Wide,       // the kick misses the target
};

inline const char* OutcomeName(Outcome o) {
    switch (o) {
    case Outcome::Goal: return "goal";
    case Outcome::Save: return "save";
    case Outcome::Block: return "block";
    case Outcome::CatchLow: return "catchLow";
    case Outcome::CatchHigh: return "catchHigh";
    case Outcome::CatchJump: return "catchJump";
    case Outcome::KeeperMiss: return "keeperMiss";
    case Outcome::Wide: return "wide";
    }
    return "goal";
}

// Exact (case-sensitive) names from OutcomeName.
inline bool ParseOutcome(const std::string& token, Outcome& out) {
    static const Outcome kAll[] = {Outcome::Goal, Outcome::Save, Outcome::Block, Outcome::CatchLow,
                                   Outcome::CatchHigh, Outcome::CatchJump, Outcome::KeeperMiss,
                                   Outcome::Wide};
    for (Outcome o : kAll) {
        if (token == OutcomeName(o)) {
            out = o;
            return true;
        }
    }
    return false;
}

// "goal, save catchLow" -> list in order (commas and / or spaces separate). Unknown names
// are skipped; nothing usable -> {Goal}, the original loop.
inline std::vector<Outcome> ParseOutcomeList(const std::string& text) {
    std::vector<Outcome> list;
    std::string token;
    const auto flush = [&]() {
        Outcome o;
        if (!token.empty() && ParseOutcome(token, o))
            list.push_back(o);
        token.clear();
    };
    for (char c : text) {
        if (c == ',' || std::isspace(static_cast<unsigned char>(c)))
            flush();
        else
            token.push_back(c);
    }
    flush();
    if (list.empty())
        list.push_back(Outcome::Goal);
    return list;
}

inline bool OutcomeScores(Outcome o) { return o == Outcome::Goal || o == Outcome::KeeperMiss; }
inline bool OutcomeIsCatch(Outcome o) {
    return o == Outcome::CatchLow || o == Outcome::CatchHigh || o == Outcome::CatchJump;
}
// The ball is steered onto the keeper's hands (catch, save, block).
inline bool OutcomeTouchesKeeper(Outcome o) {
    return OutcomeIsCatch(o) || o == Outcome::Save || o == Outcome::Block;
}
// Save and Block have a clip per side (his left / his right).
inline bool OutcomeHasSides(Outcome o) { return o == Outcome::Save || o == Outcome::Block; }

struct KeeperMove {
    float contactTime = 0.0f; // seconds into the keeper clip
    V3 clipPoint;             // hands midpoint there (clip units)
};

// left: his left (clip +X) variant; ignored for outcomes without sides. Goal / Wide have
// no move (the original dive logic plays).
inline KeeperMove KeeperMoveFor(Outcome o, bool left) {
    switch (o) {
    case Outcome::Save: return left ? KeeperMove{0.85f, {144.0f, 96.0f, 151.0f}}
                                    : KeeperMove{0.85f, {-207.0f, 131.0f, 105.0f}};
    case Outcome::Block: return left ? KeeperMove{0.70f, {98.0f, 31.0f, 85.0f}}
                                     : KeeperMove{0.65f, {-93.0f, 30.0f, 84.0f}};
    case Outcome::CatchLow: return {0.70f, {-9.0f, 45.0f, 48.0f}};
    case Outcome::CatchHigh: return {0.40f, {-8.0f, 136.0f, 66.0f}};
    case Outcome::CatchJump: return {0.85f, {-45.0f, 219.0f, 60.0f}};
    case Outcome::KeeperMiss: return {0.72f, {-60.0f, 210.0f, 12.0f}};
    default: return {};
    }
}

// Clip point (clip units) of a keeper placed at keeperPos with KeeperYaw(f) -> world.
// reach scales the point about his origin (a retargeted clip on a bigger skeleton).
inline V3 KeeperClipToWorld(const RigFrame& f, V3 keeperPos, V3 clipPoint, float scale, float reach) {
    const float s = scale * (std::isfinite(reach) && reach > 0.0f ? reach : 1.0f);
    const V3 local = {f.sx * clipPoint.x * s, clipPoint.y * s, f.sz * clipPoint.z * s};
    return keeperPos + RotateY(local, KeeperYaw(f));
}

// Aim for a keeper move: the clip point in the world, never below the ball's radius.
inline V3 KeeperMoveAim(const RigFrame& f, V3 keeperPos, const KeeperMove& move, float scale, float reach,
                        float ballRadius) {
    V3 aim = KeeperClipToWorld(f, keeperPos, move.clipPoint, scale, reach);
    aim.y = std::max(aim.y, ballRadius);
    return aim;
}

// A shot off target, cycling: wide of the left post, over the bar, wide of the right.
inline V3 WideAim(int shot, float mouthHalfWidth, float goalZ) {
    const int i = ((shot % 3) + 3) % 3;
    if (i == 0) return {-(mouthHalfWidth + 1.3f), 0.9f, goalZ};
    if (i == 1) return {0.9f, 3.3f, goalZ};
    return {mouthHalfWidth + 1.1f, 1.6f, goalZ};
}

// Seconds from the strike until the ball reaches aim at horizontal speed `speed`.
inline float FlightTime(V3 from, V3 aim, float speed) {
    const float dx = aim.x - from.x, dz = aim.z - from.z;
    const float t = std::sqrt(dx * dx + dz * dz) / std::max(speed, 1.0f);
    return std::isfinite(t) ? t : 0.0f;
}

// Free flight from p with velocity v after tau seconds (no drag).
inline V3 Ballistic(V3 p, V3 v, float tau, float gravity) {
    return {p.x + v.x * tau, p.y + v.y * tau - 0.5f * gravity * tau * tau, p.z + v.z * tau};
}

// Ball pulled from its free flight onto the live hands as u goes 0 -> 1.
inline V3 SteerBall(V3 ballistic, V3 hands, float u) { return Lerp(ballistic, hands, Ease(u)); }

// Ball held in both hands: their midpoint, pushed a little towards the kicker (out of the
// keeper's palms). keeperForward: horizontal unit vector he faces.
inline V3 HeldBall(V3 leftHand, V3 rightHand, V3 keeperForward, float ballRadius) {
    return Lerp(leftHand, rightHand, 0.5f) + keeperForward * (ballRadius * 0.6f);
}

// Velocity after a save (round the post: outwards, up and on behind the line) or a block
// (rebounds out towards the pitch). contact.x picks the side (x = 0 -> +X).
inline V3 DeflectVelocity(Outcome o, V3 contact, float speed) {
    const float side = contact.x >= 0.0f ? 1.0f : -1.0f;
    const V3 dir = o == Outcome::Save ? V3{side * 0.75f, 0.45f, 0.35f} : V3{side * 0.35f, 0.5f, -0.8f};
    return Normalize(dir) * std::max(speed, 0.0f);
}

// Inside the goal mouth: past the line, between the posts, under the bar.
inline bool InGoalMouth(V3 ball, float goalZ, float mouthHalfWidth, float crossbarY) {
    return ball.z > goalZ && std::fabs(ball.x) < mouthHalfWidth && ball.y < crossbarY;
}

} // namespace penalty
