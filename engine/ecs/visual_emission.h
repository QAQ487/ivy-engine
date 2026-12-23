// visual_emission.h
// JSON rules for visual.emission (no D3D; Linux-tested by tests/visual_emission_test.cpp).
// [r, g, b] added to the lit colour; values above 1 are allowed so bloom picks the glow up.
#pragma once

#include "libraries/nlohmann/json.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace visual_emission {

constexpr float kMaxChannel = 10.0f;
using Rgb = std::array<float, 3>;

// Missing or malformed -> no glow; each channel is clamped to 0..kMaxChannel.
inline Rgb Parse(const nlohmann::json& visual) {
    Rgb out{};
    if (!visual.is_object() || !visual.contains("emission"))
        return out;
    const nlohmann::json& e = visual["emission"];
    if (!e.is_array() || e.size() < 3 || !e[0].is_number() || !e[1].is_number() || !e[2].is_number())
        return out;
    for (std::size_t i = 0; i < 3; ++i) {
        const float v = e[i].get<float>();
        out[i] = std::isfinite(v) ? (std::min)((std::max)(v, 0.0f), kMaxChannel) : 0.0f;
    }
    return out;
}

// Writes the key only when the object glows.
inline void Save(nlohmann::json& visual, const Rgb& rgb) {
    if (rgb[0] > 0.0f || rgb[1] > 0.0f || rgb[2] > 0.0f)
        visual["emission"] = rgb;
}

} // namespace visual_emission
