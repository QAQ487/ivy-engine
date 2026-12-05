// root_motion.h
// Root motion modes of a Visual (JSON visual.rootMotion, ScriptApi_Visual_SetRootMotion
// v57). Pure helpers (no FBX SDK / D3D), unit-tested on Linux (tests/root_motion_test.cpp).
//
// "clip" (default): the clip moves the character as authored, so a looping clip with root
// motion (a Mixamo jog) snaps back to its start every loop.
// "inPlace": Model3D::SampleBakedClip keeps the root bone over its first-frame position
// in model-space X / Z (Y, the hips bob, stays). Every bone gets the same horizontal
// shift, so the pose is unchanged; the script moves the object instead, e.g. by the
// clip's root delta (ScriptApi_Visual_GetClipRootDelta) per clip length.
#pragma once

#include <string>

namespace root_motion {

enum class Mode : int { Clip = 0, InPlace = 1 };

inline const char* ModeName(Mode mode) {
    return mode == Mode::InPlace ? "inPlace" : "clip";
}

// Exact JSON spellings only; anything else is false (the caller keeps the default).
inline bool ParseMode(const std::string& text, Mode& out) {
    if (text == "clip") { out = Mode::Clip; return true; }
    if (text == "inPlace") { out = Mode::InPlace; return true; }
    return false;
}

// Script ABI value: unknown values fall back to Clip.
inline Mode FromInt(int value) {
    return value == static_cast<int>(Mode::InPlace) ? Mode::InPlace : Mode::Clip;
}

struct Shift {
    double x = 0.0;
    double z = 0.0;
};

// Horizontal shift that puts a root sampled at (nowX, nowZ) back over the clip's
// first-frame root (startX, startZ). Model space is Y up.
inline Shift InPlaceShift(double startX, double startZ, double nowX, double nowZ) {
    return {startX - nowX, startZ - nowZ};
}

} // namespace root_motion
