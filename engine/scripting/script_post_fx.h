// script_post_fx.h
// ScriptPostFx: the post-process look as it crosses the script DLL boundary
// (ScriptRuntimeApi v56, ScriptApi_PostFX_Set / Get / GetScene / ResetToScene).
// Pure, header-only; Linux-tested by tests/script_post_fx_test.cpp.
//
// The struct starts with its own size so it can grow: new fields go at the END only,
// and the host reads / writes just the fields that fit in the caller's `size`, so a
// script built against an older, shorter struct keeps working. Field meaning and
// ranges are those of settings.render.postFx (engine/scene/post_fx_settings.h);
// the host clamps what it is given.
#pragma once

#include "engine/rendering/d3d11/post_process.h"

#include <cstddef>
#include <cstdint>

struct ScriptPostFx {
    std::uint32_t size = sizeof(ScriptPostFx);
    float rgbShift = 0.0f;
    float mosaicBlocks = 0.0f;
    float posterize = 0.0f;
    float noise = 0.0f;
    float grayscale = 0.0f;
    float contrast = 0.0f;       // 0 = off, 1 = neutral
    float vignette = 0.0f;
    float scanline = 0.0f;
    float flicker = 0.0f;
    float bloomIntensity = 0.0f; // 0 = off
    float bloomThreshold = 0.8f;
    float bloomSpread = 1.0f;
    // Append new fields here only.
};

namespace script_post_fx {

struct Pair {
    float ScriptPostFx::* script;
    float PostFXParams::* params;
    std::size_t offset; // of the ScriptPostFx field
};

inline const Pair* Pairs(int& count) {
#define IVY_SCRIPT_POST_FX_PAIR(name) { &ScriptPostFx::name, &PostFXParams::name, offsetof(ScriptPostFx, name) }
    static const Pair kPairs[] = {
        IVY_SCRIPT_POST_FX_PAIR(rgbShift),
        IVY_SCRIPT_POST_FX_PAIR(mosaicBlocks),
        IVY_SCRIPT_POST_FX_PAIR(posterize),
        IVY_SCRIPT_POST_FX_PAIR(noise),
        IVY_SCRIPT_POST_FX_PAIR(grayscale),
        IVY_SCRIPT_POST_FX_PAIR(contrast),
        IVY_SCRIPT_POST_FX_PAIR(vignette),
        IVY_SCRIPT_POST_FX_PAIR(scanline),
        IVY_SCRIPT_POST_FX_PAIR(flicker),
        IVY_SCRIPT_POST_FX_PAIR(bloomIntensity),
        IVY_SCRIPT_POST_FX_PAIR(bloomThreshold),
        IVY_SCRIPT_POST_FX_PAIR(bloomSpread),
    };
#undef IVY_SCRIPT_POST_FX_PAIR
    count = static_cast<int>(sizeof(kPairs) / sizeof(kPairs[0]));
    return kPairs;
}

inline bool Fits(std::uint32_t size, std::size_t offset) {
    return offset + sizeof(float) <= size;
}

// A struct too short to hold its size and one field is rejected.
inline bool IsUsable(const ScriptPostFx* fx) {
    return fx && Fits(fx->size, offsetof(ScriptPostFx, rgbShift));
}

// Overwrite the fields of `base` that the caller's struct holds; the rest keep base.
inline PostFXParams Apply(const ScriptPostFx& fx, PostFXParams base) {
    int count = 0;
    const Pair* pairs = Pairs(count);
    for (int i = 0; i < count; ++i)
        if (Fits(fx.size, pairs[i].offset))
            base.*(pairs[i].params) = fx.*(pairs[i].script);
    return base;
}

// Write the fields the caller's struct holds; its size is left as the caller set it.
inline void Fill(const PostFXParams& params, ScriptPostFx& out) {
    int count = 0;
    const Pair* pairs = Pairs(count);
    for (int i = 0; i < count; ++i)
        if (Fits(out.size, pairs[i].offset))
            out.*(pairs[i].script) = params.*(pairs[i].params);
}

} // namespace script_post_fx
