// SampleFreestyleMath.h
// Header-only math for SampleFreestyleScript (a freestyle keepy-uppy loop on one Y Bot).
// No engine / D3D dependency, so the Linux unit test (tests/sample_freestyle_math_test.cpp)
// can compile it.
//
// The routine is text (the script's "routine" field, editable in the scene JSON):
//
//   routine := step (';' step)*
//   step    := clip [':' touch (',' touch)*]
//   touch   := spot '@' start ['-' end] ['+' up]
//
// clip is a clip name of the player's Visual, played once per step in order. Each touch
// puts the ball on a body spot at `start` seconds into that clip and keeps it there until
// `end` (no end: a tap, released at once); `up` (metres) raises the ball above the spot's
// default. Spots: LT / RT (left / right toe), LI / RI (instep: between foot and toe), LK /
// RK (thigh just above the knee), H (top of the head). Between touches the ball flies
// (Ballistic towards where the next spot was at release, pulled onto the live spot as it
// arrives). Before the first touch the ball slides from its rest spot onto the first spot;
// after the last one it drops back to the rest spot and bounces.
//
// Conventions: world +Y up; V3 as SamplePenaltyShotMath.h.

#pragma once

#include "SamplePenaltyShotMath.h"

#include <cctype>
#include <cstdlib>
#include <string>
#include <vector>

namespace freestyle {

using penalty::V3;
using penalty::Ease;
using penalty::Lerp;
using penalty::Clamp01;

// --- Body spots ------------------------------------------------------------------------

struct Spot {
    const char* alias;
    const char* boneA;  // Mixamo bone names without the namespace prefix
    const char* boneB;  // nullptr: boneA only
    float weightB;      // position = lerp(A, B, weightB)
    float up;           // default ball centre above that point (m)
};

inline const Spot* FindSpot(const std::string& alias) {
    static const Spot kSpots[] = {
        {"LT", "LeftToeBase", nullptr, 0.0f, 0.12f},
        {"RT", "RightToeBase", nullptr, 0.0f, 0.12f},
        {"LI", "LeftFoot", "LeftToeBase", 0.6f, 0.15f},
        {"RI", "RightFoot", "RightToeBase", 0.6f, 0.15f},
        {"LK", "LeftUpLeg", "LeftLeg", 0.75f, 0.17f},
        {"RK", "RightUpLeg", "RightLeg", 0.75f, 0.17f},
        {"H", "HeadTop_End", nullptr, 0.0f, 0.11f},
    };
    for (const Spot& s : kSpots)
        if (alias == s.alias)
            return &s;
    return nullptr;
}

// --- Routine text ----------------------------------------------------------------------

struct Touch {
    std::string spot;  // alias (FindSpot)
    float start = 0.0f;
    float end = 0.0f;  // == start for a tap
    float up = 0.0f;   // extra height (m)
};

struct Step {
    std::string clip;
    std::vector<Touch> touches;
};

inline std::string Trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
    while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
    return s.substr(a, b - a);
}

inline std::vector<std::string> Split(const std::string& s, char sep) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == sep) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    out.push_back(cur);
    return out;
}

// Whole-string non-negative finite number.
inline bool ParseNumber(const std::string& text, float& out) {
    const std::string t = Trim(text);
    if (t.empty()) return false;
    char* endp = nullptr;
    const float v = std::strtof(t.c_str(), &endp);
    if (!endp || *endp != '\0' || !std::isfinite(v) || v < 0.0f) return false;
    out = v;
    return true;
}

inline bool ParseTouch(const std::string& text, Touch& out) {
    const std::string t = Trim(text);
    const size_t at = t.find('@');
    if (at == std::string::npos) return false;
    Touch touch;
    touch.spot = Trim(t.substr(0, at));
    if (!FindSpot(touch.spot)) return false;
    std::string times = t.substr(at + 1);
    const size_t plus = times.find('+');
    if (plus != std::string::npos) {
        if (!ParseNumber(times.substr(plus + 1), touch.up)) return false;
        times = times.substr(0, plus);
    }
    const size_t dash = times.find('-');
    if (!ParseNumber(times.substr(0, dash), touch.start)) return false;
    touch.end = touch.start;
    if (dash != std::string::npos && !ParseNumber(times.substr(dash + 1), touch.end)) return false;
    if (touch.end < touch.start) return false;
    out = touch;
    return true;
}

// Steps with a clip name; a malformed touch is skipped and counted in *badTouches.
// Touches are kept in time order within their step.
inline std::vector<Step> ParseRoutine(const std::string& text, int* badTouches = nullptr) {
    std::vector<Step> steps;
    int bad = 0;
    for (const std::string& part : Split(text, ';')) {
        const std::string p = Trim(part);
        if (p.empty()) continue;
        const size_t colon = p.find(':');
        Step step;
        step.clip = Trim(p.substr(0, colon));
        if (step.clip.empty()) {
            ++bad;
            continue;
        }
        if (colon != std::string::npos) {
            for (const std::string& t : Split(p.substr(colon + 1), ',')) {
                if (Trim(t).empty()) continue;
                Touch touch;
                if (ParseTouch(t, touch)) {
                    // insertion keeps them sorted by start
                    auto it = step.touches.begin();
                    while (it != step.touches.end() && it->start <= touch.start) ++it;
                    step.touches.insert(it, touch);
                } else {
                    ++bad;
                }
            }
        }
        steps.push_back(step);
    }
    if (badTouches) *badTouches = bad;
    return steps;
}

// --- Timeline --------------------------------------------------------------------------

struct TimedTouch {
    std::string spot;
    float start = 0.0f;  // seconds since the loop began
    float end = 0.0f;
    float up = 0.0f;
};

struct Timeline {
    std::vector<float> stepStart;   // per step
    std::vector<TimedTouch> touches;
    float routineEnd = 0.0f;        // last step finished (the rest pose starts)
    float loopLength = 0.0f;        // routineEnd + rest
};

// durations: each step's clip length (s, <= 0 -> 1 s). A touch past its clip's end is
// clamped to it. Touches that would overlap the previous one are dropped.
inline Timeline BuildTimeline(const std::vector<Step>& steps, const std::vector<float>& durations,
                              float restSeconds) {
    Timeline tl;
    float t = 0.0f;
    for (size_t i = 0; i < steps.size(); ++i) {
        float d = i < durations.size() ? durations[i] : 1.0f;
        if (!(d > 0.0f) || !std::isfinite(d)) d = 1.0f;
        tl.stepStart.push_back(t);
        for (const Touch& touch : steps[i].touches) {
            TimedTouch tt;
            tt.spot = touch.spot;
            tt.start = t + std::min(touch.start, d);
            tt.end = t + std::min(touch.end, d);
            tt.up = touch.up;
            if (!tl.touches.empty() && tt.start <= tl.touches.back().end) continue;
            tl.touches.push_back(tt);
        }
        t += d;
    }
    tl.routineEnd = t;
    tl.loopLength = t + std::max(std::isfinite(restSeconds) ? restSeconds : 0.0f, 0.0f);
    return tl;
}

// Index of the step playing at time t (0 if none / before the first).
inline int StepAt(const Timeline& tl, float t) {
    int idx = 0;
    for (size_t i = 0; i < tl.stepStart.size(); ++i)
        if (t >= tl.stepStart[i]) idx = static_cast<int>(i);
    return idx;
}

enum class BallMode { Rest, Approach, Held, Flight, Drop };

struct BallPhase {
    BallMode mode = BallMode::Rest;
    int touch = -1;      // Held: this touch. Flight: from touch-1 to touch. Approach: to 0.
    float from = 0.0f;   // phase start time
    float to = 0.0f;     // phase end time
    float u = 0.0f;      // 0..1 through the phase
};

// What the ball does at loop time t. approachSeconds: slide onto the first spot.
// dropSeconds: fall from the last release back to the rest spot.
inline BallPhase PhaseAt(const Timeline& tl, float t, float approachSeconds, float dropSeconds) {
    BallPhase p;
    const auto& ts = tl.touches;
    if (ts.empty()) return p;
    const auto through = [](float a, float b, float x) { return b > a ? Clamp01((x - a) / (b - a)) : 1.0f; };
    const float approach = std::max(approachSeconds, 0.0f);
    if (t < ts[0].start) {
        const float a = std::max(ts[0].start - approach, 0.0f);
        if (t < a) return p; // resting
        p.mode = BallMode::Approach;
        p.touch = 0;
        p.from = a;
        p.to = ts[0].start;
        p.u = through(a, ts[0].start, t);
        return p;
    }
    for (size_t i = 0; i < ts.size(); ++i) {
        if (t <= ts[i].end) {
            if (t >= ts[i].start) {
                p.mode = BallMode::Held;
                p.touch = static_cast<int>(i);
                p.from = ts[i].start;
                p.to = ts[i].end;
                p.u = through(ts[i].start, ts[i].end, t);
                return p;
            }
        }
        if (i + 1 < ts.size() && t > ts[i].end && t < ts[i + 1].start) {
            p.mode = BallMode::Flight;
            p.touch = static_cast<int>(i + 1);
            p.from = ts[i].end;
            p.to = ts[i + 1].start;
            p.u = through(p.from, p.to, t);
            return p;
        }
    }
    const float release = ts.back().end;
    const float drop = std::max(dropSeconds, 0.05f);
    p.touch = static_cast<int>(ts.size());
    p.from = release;
    if (t < release + drop) {
        p.mode = BallMode::Drop;
        p.to = release + drop;
        p.u = through(release, release + drop, t);
    } else {
        p.mode = BallMode::Rest; // bouncing out on the rest spot (BounceHeight)
        p.to = release + drop;
        p.u = 1.0f;
    }
    return p;
}

// --- Ball paths ------------------------------------------------------------------------

// Launch velocity from p to land on q after T seconds under gravity.
inline V3 VelocityFor(V3 p, V3 q, float T, float gravity) {
    if (!(T > 1.0e-4f)) return {};
    return {(q.x - p.x) / T, (q.y - p.y) / T + 0.5f * gravity * T, (q.z - p.z) / T};
}

// Flight from release point p towards guess (where the next spot was at release), T
// seconds long, tau seconds in; live = where the next spot is now. The offset between the
// guess and the live spot is blended in over the flight, so the ball lands on the spot.
inline V3 FlightPos(V3 p, V3 guess, float T, float gravity, float tau, V3 live) {
    const V3 v = VelocityFor(p, guess, T, gravity);
    const V3 b = {p.x + v.x * tau, p.y + v.y * tau - 0.5f * gravity * tau * tau, p.z + v.z * tau};
    const float u = T > 1.0e-4f ? Clamp01(tau / T) : 1.0f;
    return b + (live - guess) * Ease(u);
}

// Bounce height above the rest spot `t` seconds after landing: hops of h0, h0*r, h0*r^2
// (parabolic), then still.
inline float BounceHeight(float t, float h0, float restitution, float gravity, int hops = 3) {
    if (!(t > 0.0f) || !(h0 > 0.0f) || !(gravity > 0.0f)) return 0.0f;
    float h = h0;
    for (int i = 0; i < hops; ++i) {
        const float d = 2.0f * std::sqrt(2.0f * h / gravity); // hop duration
        if (t < d) {
            const float v0 = 0.5f * gravity * d;
            return std::max(v0 * t - 0.5f * gravity * t * t, 0.0f);
        }
        t -= d;
        h *= Clamp01(restitution);
        if (h < 1.0e-3f) break;
    }
    return 0.0f;
}

// Height of the hop after a fall from `dropHeight`: restitution^2 of it.
inline float FirstBounce(float dropHeight, float restitution) {
    const float r = Clamp01(restitution);
    return std::max(dropHeight, 0.0f) * r * r;
}

// Ball spin (degrees about its local X) for a given distance rolled / flown.
inline float SpinDegrees(float distance, float radius) {
    if (!(radius > 1.0e-4f) || !std::isfinite(distance)) return 0.0f;
    return distance / radius * 57.2957795f;
}

// --- Camera ----------------------------------------------------------------------------

struct Pose {
    V3 eye;
    V3 target;
};

// Three looks, cycled per routine step. chest: the player's chest; ball: the ball;
// front: horizontal unit vector the player faces; t: seconds into the shot.
inline Pose ShotFor(int shot, V3 chest, V3 ball, V3 front, float t) {
    const V3 side = {front.z, 0.0f, -front.x};
    const V3 mid = Lerp(chest, ball, 0.5f);
    Pose p;
    switch (((shot % 3) + 3) % 3) {
    case 0: { // slow orbit, waist height
        const float a = -0.9f + 0.12f * t;
        const V3 dir = front * std::cos(a) + side * std::sin(a);
        p.eye = V3{chest.x, 0.0f, chest.z} + dir * 3.4f + V3{0.0f, 1.25f, 0.0f};
        p.target = mid;
        break;
    }
    case 1: // low in front, looking up at the ball
        p.eye = V3{chest.x, 0.0f, chest.z} + front * 2.3f + side * 0.6f + V3{0.0f, 0.3f, 0.0f};
        p.target = V3{ball.x, std::max(ball.y, 0.6f), ball.z};
        break;
    default: { // close on the ball from the side, drifting
        const float drift = 0.1f * t;
        p.eye = ball + side * (-1.5f) + front * (0.5f + drift) + V3{0.0f, 0.25f, 0.0f};
        p.eye.y = std::max(p.eye.y, 0.35f);
        p.target = Lerp(ball, chest, 0.25f);
        break;
    }
    }
    return p;
}

} // namespace freestyle
