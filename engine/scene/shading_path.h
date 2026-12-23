// shading_path.h
// How a 3D scene shades its opaque Visuals (settings.render.shadingPath). Pure,
// header-only; Linux-tested by tests/shading_path_test.cpp.
//
//   "forward"  each Visual is lit as it is drawn (default; scenes without the key keep this)
//   "deferred" Visuals fill a G-buffer, then one fullscreen pass lights it
//              (engine/rendering/d3d11/deferred.h)
#pragma once

#include <string>

enum class ShadingPath {
    Forward = 0,
    Deferred = 1,
};

namespace shading_path {

inline const char* Id(ShadingPath path) {
    return path == ShadingPath::Deferred ? "deferred" : "forward";
}

inline const char* Label(ShadingPath path) {
    return path == ShadingPath::Deferred ? "Deferred (G-buffer)" : "Forward";
}

// Unknown ids fall back to forward, like an unknown shadowMode falls back to CSM.
inline ShadingPath FromId(const std::string& id) {
    return id == "deferred" ? ShadingPath::Deferred : ShadingPath::Forward;
}

}  // namespace shading_path
