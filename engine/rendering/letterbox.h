// letterbox.h
// Pure logic: the largest 16:9 (design aspect) rect centred in a back buffer.
#pragma once

#include <cmath>

namespace letterbox {

struct Rect { float x, y, width, height; };

inline Rect Fit(float bufferW, float bufferH, float aspect = 16.0f / 9.0f) {
    Rect r{ 0.0f, 0.0f, bufferW, bufferH };
    if (bufferW <= 0.0f || bufferH <= 0.0f || aspect <= 0.0f)
        return r;
    // Whole pixels, so the viewport and the bars meet without a seam.
    if (bufferW / bufferH < aspect) {
        r.height = std::floor(bufferW / aspect + 0.5f);
        r.y = std::floor((bufferH - r.height) * 0.5f);
    }
    else {
        r.width = std::floor(bufferH * aspect + 0.5f);
        r.x = std::floor((bufferW - r.width) * 0.5f);
    }
    return r;
}

} // namespace letterbox
