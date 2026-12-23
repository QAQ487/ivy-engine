// shading_path.h
// How a 3D scene shades its opaque Visuals (settings.render.shadingPath). Pure,
// header-only; Linux-tested by tests/shading_path_test.cpp.
//
//   "forward"  each Visual is lit as it is drawn (default; scenes without the key keep this)
//   "deferred" Visuals fill a G-buffer, then one fullscreen pass lights it
//              (engine/rendering/d3d11/deferred.h)
//   "compare"  Play / runtime: the same camera twice, forward left and deferred right
//              (opaque Visuals and sky only); Edit mode shows deferred
#pragma once

#include <string>

enum class ShadingPath {
    Forward = 0,
    Deferred = 1,
    Compare = 2,
};

namespace shading_path {

inline const char* Id(ShadingPath path) {
    switch (path) {
    case ShadingPath::Deferred: return "deferred";
    case ShadingPath::Compare: return "compare";
    case ShadingPath::Forward:
    default: return "forward";
    }
}

inline const char* Label(ShadingPath path) {
    switch (path) {
    case ShadingPath::Deferred: return "Deferred (G-buffer)";
    case ShadingPath::Compare: return "Compare (Forward | Deferred)";
    case ShadingPath::Forward:
    default: return "Forward";
    }
}

// Unknown ids fall back to forward, like an unknown shadowMode falls back to CSM.
inline ShadingPath FromId(const std::string& id) {
    if (id == "deferred") return ShadingPath::Deferred;
    if (id == "compare") return ShadingPath::Compare;
    return ShadingPath::Forward;
}

}  // namespace shading_path
