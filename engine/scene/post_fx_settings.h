// post_fx_settings.h
// Scene post-process look (settings.render.postFx): JSON keys, clamps and the
// PostFXParams conversion. Pure, header-only; Linux-tested by tests/post_fx_settings_test.cpp.
//
// Every key is optional; a scene without "postFx" (or a key it leaves out) gets the
// neutral value, so loading a scene never keeps the previous scene's look. Keys match
// the PostFXParams members (engine/rendering/d3d11/post_process.h):
//   rgbShift 0..0.1, mosaicBlocks 0..512, posterize 0..256, noise / grayscale / vignette /
//   scanline / flicker 0..1, contrast 0..4 (0 = off, 1 = neutral), bloomIntensity 0..10
//   (0 = off), bloomThreshold 0..4 (default 0.8), bloomSpread 0.1..8 (default 1).
#pragma once

#include "engine/rendering/d3d11/post_process.h"
#include "libraries/nlohmann/json.hpp"

#include <cmath>
#include <stdexcept>
#include <string>

namespace post_fx_settings {

struct Field {
    const char* key;
    float PostFXParams::* member;
    float minValue;
    float maxValue;
};

inline const Field* Fields(int& count) {
    static const Field kFields[] = {
        { "rgbShift",       &PostFXParams::rgbShift,       0.0f, 0.1f },
        { "mosaicBlocks",   &PostFXParams::mosaicBlocks,   0.0f, 512.0f },
        { "posterize",      &PostFXParams::posterize,      0.0f, 256.0f },
        { "noise",          &PostFXParams::noise,          0.0f, 1.0f },
        { "grayscale",      &PostFXParams::grayscale,      0.0f, 1.0f },
        { "contrast",       &PostFXParams::contrast,       0.0f, 4.0f },
        { "vignette",       &PostFXParams::vignette,       0.0f, 1.0f },
        { "scanline",       &PostFXParams::scanline,       0.0f, 1.0f },
        { "flicker",        &PostFXParams::flicker,        0.0f, 1.0f },
        { "bloomIntensity", &PostFXParams::bloomIntensity, 0.0f, 10.0f },
        { "bloomThreshold", &PostFXParams::bloomThreshold, 0.0f, 4.0f },
        { "bloomSpread",    &PostFXParams::bloomSpread,    0.1f, 8.0f },
    };
    count = static_cast<int>(sizeof(kFields) / sizeof(kFields[0]));
    return kFields;
}

// Clamp every field to its range; non-finite values fall back to the neutral default.
inline PostFXParams Clamp(PostFXParams p) {
    const PostFXParams defaults{};
    int count = 0;
    const Field* fields = Fields(count);
    for (int i = 0; i < count; ++i) {
        float& v = p.*(fields[i].member);
        if (!std::isfinite(v)) v = defaults.*(fields[i].member);
        if (v < fields[i].minValue) v = fields[i].minValue;
        if (v > fields[i].maxValue) v = fields[i].maxValue;
    }
    return p;
}

// Parse a "postFx" object over the neutral defaults. Throws std::runtime_error when it is
// not an object or a known key is not a number; unknown keys are ignored.
inline PostFXParams Parse(const nlohmann::json& j) {
    if (!j.is_object()) throw std::runtime_error("settings.render.postFx must be an object");
    PostFXParams p{};
    int count = 0;
    const Field* fields = Fields(count);
    for (int i = 0; i < count; ++i) {
        const auto it = j.find(fields[i].key);
        if (it == j.end()) continue;
        if (!it->is_number())
            throw std::runtime_error(std::string("Invalid type: settings.render.postFx.") + fields[i].key);
        p.*(fields[i].member) = it->get<float>();
    }
    return Clamp(p);
}

inline nlohmann::json ToJson(const PostFXParams& p) {
    nlohmann::json j = nlohmann::json::object();
    int count = 0;
    const Field* fields = Fields(count);
    for (int i = 0; i < count; ++i)
        j[fields[i].key] = p.*(fields[i].member);
    return j;
}

inline bool Equal(const PostFXParams& a, const PostFXParams& b) {
    int count = 0;
    const Field* fields = Fields(count);
    for (int i = 0; i < count; ++i)
        if (a.*(fields[i].member) != b.*(fields[i].member)) return false;
    return true;
}

} // namespace post_fx_settings
