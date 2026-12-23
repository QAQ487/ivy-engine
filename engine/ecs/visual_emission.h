// visual_emission.h
// JSON rules for visual.emission and visual.emissionMap (no D3D; Linux-tested by tests/visual_emission_test.cpp).
// [r, g, b] added to the lit colour; values above 1 are allowed so bloom picks the glow up.
#pragma once

#include "libraries/nlohmann/json.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>

namespace visual_emission {

constexpr float kMaxChannel = 10.0f;
using Rgb = std::array<float, 3>;

// Texture path multiplied into the emission; missing or malformed -> "" (flat colour).
inline std::string ParseMap(const nlohmann::json& visual) {
    if (!visual.is_object() || !visual.contains("emissionMap") || !visual["emissionMap"].is_string())
        return {};
    return visual["emissionMap"].get<std::string>();
}

// Missing -> white with a map (shown as painted), else no glow. Malformed -> no glow.
// Each channel is clamped to 0..kMaxChannel.
inline Rgb Parse(const nlohmann::json& visual) {
    Rgb out{};
    if (!visual.is_object())
        return out;
    if (!visual.contains("emission"))
        return ParseMap(visual).empty() ? out : Rgb{ 1.0f, 1.0f, 1.0f };
    const nlohmann::json& e = visual["emission"];
    if (!e.is_array() || e.size() < 3 || !e[0].is_number() || !e[1].is_number() || !e[2].is_number())
        return out;
    for (std::size_t i = 0; i < 3; ++i) {
        const float v = e[i].get<float>();
        out[i] = std::isfinite(v) ? (std::min)((std::max)(v, 0.0f), kMaxChannel) : 0.0f;
    }
    return out;
}

// Writes the keys only when used. With a map the colour is always written: black (off)
// must not come back as white.
inline void Save(nlohmann::json& visual, const Rgb& rgb, const std::string& map = {}) {
    if (!map.empty())
        visual["emissionMap"] = map;
    if (!map.empty() || rgb[0] > 0.0f || rgb[1] > 0.0f || rgb[2] > 0.0f)
        visual["emission"] = rgb;
}

} // namespace visual_emission
