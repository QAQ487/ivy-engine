// SampleTitleScreenMath.h
// Timing helpers of SampleTitleScreenScript (title-screen UI animation and menu
// navigation). Pure, header-only; Linux-tested by tests/sample_title_screen_math_test.cpp.

#pragma once

#include <cmath>

namespace title_screen {

inline float Clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }

inline float EaseOutCubic(float t) {
    const float u = 1.0f - Clamp01(t);
    return 1.0f - u * u * u;
}

// Progress 0..1 of an animation that starts `delay` seconds after t = 0 and lasts
// `duration` (a non-positive duration jumps straight to 1 once the delay is over).
inline float Progress(float t, float delay, float duration) {
    if (!(t >= delay)) return 0.0f;
    if (!(duration > 0.0f)) return 1.0f;
    return Clamp01((t - delay) / duration);
}

// Horizontal slide-in offset: `distance` at the start, easing out to 0.
inline float SlideOffset(float t, float delay, float duration, float distance) {
    return distance * (1.0f - EaseOutCubic(Progress(t, delay, duration)));
}

// "PRESS START" blink: smooth pulse between minAlpha and 1 with the given period.
inline float Blink(float t, float period, float minAlpha) {
    if (!(period > 0.0f)) return 1.0f;
    const float phase = std::fmod(t, period) / period;          // 0..1
    const float wave = 0.5f + 0.5f * std::cos(phase * 6.2831853f); // 1 -> 0 -> 1
    return minAlpha + (1.0f - minAlpha) * wave;
}

// Hard on / off flash (confirmed button): on for the first half of each period.
inline bool Flash(float t, float period) {
    if (!(period > 0.0f)) return true;
    return std::fmod(t, period) < period * 0.5f;
}

// Move a menu selection by delta (+1 down, -1 up) with wrap-around.
inline int Navigate(int index, int delta, int count) {
    if (count <= 0) return 0;
    int i = (index + delta) % count;
    if (i < 0) i += count;
    return i;
}

} // namespace title_screen
