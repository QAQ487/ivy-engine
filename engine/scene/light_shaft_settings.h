// light_shaft_settings.h
// Scene light shafts (JSON "settings.render.lightShafts"): screen-space beams from the
// shadow-casting sun. Every key is optional; numbers are clamped.
// Pure logic: unit-testable without D3D (tests/light_shaft_settings_test.cpp).

#pragma once

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "libraries/nlohmann/json.hpp"

namespace light_shaft_settings {

struct Settings {
    float intensity = 0.0f;  // 0 = off
    float threshold = 0.6f;  // only pixels brighter than this feed the beams
    float length = 0.9f;
    float radius = 0.7f;     // viewport heights around the sun
    float color[3] = {1.0f, 0.95f, 0.82f};
};

// Reads an object over `base`. Throws std::runtime_error when j is not an object.
inline Settings Parse(const nlohmann::json& j, Settings base = {}) {
    if (!j.is_object())
        throw std::runtime_error("settings.render.lightShafts must be an object");
    auto number = [&j](const char* key, float def, float lo, float hi) {
        const float v = j.value(key, def);
        return std::isfinite(v) ? (std::min)((std::max)(v, lo), hi) : def;
    };
    base.intensity = number("intensity", base.intensity, 0.0f, 10.0f);
    base.threshold = number("threshold", base.threshold, 0.0f, 0.99f);
    base.length = number("length", base.length, 0.0f, 1.0f);
    base.radius = number("radius", base.radius, 0.05f, 4.0f);
    const auto color = j.find("color");
    if (color != j.end() && color->is_array() && color->size() >= 3) {
        for (int i = 0; i < 3; ++i)
            base.color[i] = (*color)[i].get<float>();
    }
    return base;
}

inline nlohmann::json ToJson(const Settings& s) {
    return {
        {"intensity", s.intensity},
        {"threshold", s.threshold},
        {"length", s.length},
        {"radius", s.radius},
        {"color", {s.color[0], s.color[1], s.color[2]}},
    };
}

}  // namespace light_shaft_settings
