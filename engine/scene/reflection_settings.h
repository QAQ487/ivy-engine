// reflection_settings.h
// Scene planar reflection (JSON "settings.render.reflection"): one horizontal mirror plane.
// Which surfaces show it, and how strongly, is per object (visual.reflection).
// Every key is optional; numbers are clamped.
// Pure logic: unit-testable without D3D (tests/planar_reflection_test.cpp).

#pragma once

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "libraries/nlohmann/json.hpp"

namespace reflection_settings {

struct Settings {
    bool enabled = false;
    float height = 0.0f;           // world Y of the mirror plane
    float resolutionScale = 0.5f;  // of the game viewport
};

inline float ClampScale(float v) { return (std::min)((std::max)(v, 0.1f), 1.0f); }

// Reads an object over `base`. Throws std::runtime_error when j is not an object.
inline Settings Parse(const nlohmann::json& j, Settings base = {}) {
    if (!j.is_object())
        throw std::runtime_error("settings.render.reflection must be an object");
    base.enabled = j.value("enabled", base.enabled);
    const float height = j.value("height", base.height);
    if (std::isfinite(height))
        base.height = height;
    const float scale = j.value("resolutionScale", base.resolutionScale);
    if (std::isfinite(scale))
        base.resolutionScale = ClampScale(scale);
    return base;
}

inline nlohmann::json ToJson(const Settings& s) {
    return {
        {"enabled", s.enabled},
        {"height", s.height},
        {"resolutionScale", s.resolutionScale},
    };
}

}  // namespace reflection_settings
